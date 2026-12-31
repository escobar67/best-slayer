#!/usr/bin/env python3
"""Relance les contrôles du projet avec la refonte par-dessus (le jeu lit audio_cues.json puis audio_refonte.json).

  python3 unreal/tools/sfx_aaa/controle.py check_sounds.py [options]
  python3 unreal/tools/sfx_aaa/controle.py check_melee_mix.py [options]
  python3 unreal/tools/sfx_aaa/controle.py --prises      contrôles propres à la refonte : crêtes, fins, attaque, jumeaux, petites enceintes
"""
import contextlib
import io
import itertools
import json
import os
import re
import runpy
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path[:0] = [TOOLS, HERE]
_load = json.load
DING_MAX = 22          # dB ; l'ancien coup critique : 74, l'ancienne frappe au rebond : 70


def charge(handle, **kw):
    v = _load(handle, **kw)
    if isinstance(v, dict) and "cues" in v and "audio_overlay" in v:
        with open(os.path.join(TOOLS, "..", "BestSlayer", "Data", "audio_refonte.json"), encoding="utf-8") as h:
            v["audio_overlay"]["events"].update(_load(h)["audio_overlay"]["events"])
    return v


def prises():
    from concurrent.futures import ProcessPoolExecutor
    from construire import RECETTES
    with ProcessPoolExecutor() as pool:
        out = [t for r in pool.map(_un, sorted(RECETTES)) for t in r]
    print("\n".join("  MANQUE " + t for t in out) if out else "{} événements : tout passe".format(len(RECETTES)))
    sys.exit(1 if out else 0)


def _un(nom):
    from scipy import signal
    import soundfile as sf
    from construire import D, RECETTES, SANS_DING, anciens, chemin, repere
    from pro import tinte
    r = []
    ev = anciens()[nom]
    niveau, temps, _ = repere(ev)
    temps = temps if RECETTES[nom]["T"] is None else RECETTES[nom]["T"]
    xs, niveaux = [], []
    for i in range(RECETTES[nom]["prises"]):
        f = chemin("ue_pro_{}_{}.ogg".format(nom, i + 1))
        y, sr = sf.read(f, always_2d=True)
        x = y.mean(axis=1)
        xs.append(x)
        tag = os.path.basename(f)
        if sr != 48000 or np.abs(y).max() > 0.99:
            r.append(tag + " : crête {:.2f}".format(np.abs(y).max()))
        if np.abs(x[-96:]).max() > 0.004 or np.abs(x[:24]).max() > 0.25:
            r.append(tag + " : bord non nul (clic)")
        if len(x) / sr > 6.0:
            r.append(tag + " : {:.1f} s, trop long".format(len(x) / sr))
        k, k200 = D.punch(x), D.punch(D.hp(x, 200))
        if RECETTES[nom]["coup"] is not None:            # coup entier : c'est le volume de l'événement qui fait son niveau
            niveaux.append(k)
        elif not -3.2 < k - niveau - RECETTES[nom]["niveau"] < 2:
            r.append(tag + " : niveau {:.1f} au lieu de {:.1f}".format(k, niveau + RECETTES[nom]["niveau"]))
        if k - k200 > 4.5:
            r.append(tag + " : {:.1f} dB perdus sur petites enceintes".format(k - k200))
        # calage : le choc posé par la recette tombe à l'instant de l'ancien (événements qui frappent après un élan)
        if (temps > 0.03 or "_attack_" in nom) and re.search(r"_(thrust|echo|retour|saut|lance|garde|finisher)$|grappin|tank_masse|bos_.*_attack_", nom):
            w = np.convolve(D.K(x) ** 2, np.ones(480) / 480, "same")
            zone = w[max(D.n(temps - 0.03), 0):D.n(temps + 0.05)].max()
            if 10 * np.log10(zone / w.max()) < -5:
                r.append(tag + " : rien de fort à {:.0f} ms, l'instant du coup ({:.0f} ms)".format(1000 * temps, 1000 * np.argmax(w) / sr))
        # montée d'ultime : finie au départ du coup, ni avant, ni après
        if nom.endswith("_ult_windup"):
            from recettes_pro import elan
            fin = np.nonzero(np.abs(x) > np.abs(x).max() * 0.1)[0][-1] / sr
            if abs(fin - elan(nom.split("_")[0])) > 0.05:
                r.append(tag + " : montée finie à {:.2f} s, l'ultime part à {:.2f} s".format(fin, elan(nom.split("_")[0])))
        # faux second coup : une remontée de plus de 6 dB qui revient à moins de 3 dB du choc
        if re.search(r"_impact$|_claque$|_masse$|^hit$|^crit$|_coup$|^impact_", nom):
            v = 20 * np.log10(np.sqrt(np.convolve(x ** 2, np.ones(384) / 384, "same")) + 1e-9)
            k0 = int(np.argmax(v[:D.n(max(0.06, temps + 0.05))]))
            for q in range(k0 + D.n(0.06), len(v), 240):
                if v[q] > v[k0] - 3 and v[q] - v[k0:q].min() > 6:
                    r.append(tag + " : second coup à {:.0f} ms ({:+.1f} dB)".format(1000 * q / sr, v[q] - v[k0]))
                    break
        # aucun « ding » : une note qui reste après le coup, répétée à chaque frappe, est insupportable
        if SANS_DING.search(nom) and tinte(x) > DING_MAX:
            r.append(tag + " : tinte, une note dépasse de {:.0f} dB après le choc".format(tinte(x)))
        # réactivité : un coup sans élan s'entend dès les 20 premières ms
        e = np.sqrt(np.convolve(D.K(x) ** 2, np.ones(96) / 96, "same"))
        if temps < 0.02 and np.argmax(e > 0.35 * e.max()) / sr > 0.02:
            r.append(tag + " : attaque à {:.0f} ms".format(1000 * np.argmax(e > 0.35 * e.max()) / sr))
    if niveaux and max(niveaux) - min(niveaux) > 3:
        r.append("{} : {:.1f} dB d'écart entre ses prises".format(nom, max(niveaux) - min(niveaux)))
    for (i, a), (j, b) in itertools.combinations(enumerate(xs), 2):
        c = signal.fftconvolve(a, b[::-1])
        c = np.abs(c).max() / np.sqrt((a ** 2).sum() * (b ** 2).sum())
        if c > 0.75:
            r.append("{} : prises {} et {} jumelles ({:.2f})".format(nom, i + 1, j + 1, c))
    return r


if __name__ == "__main__":
    if sys.argv[1] == "--prises":
        prises()
    json.load = charge
    sys.argv = sys.argv[1:]
    # Les fichiers remplacés restent cités par audio_cues.json (retour arrière possible) : ce ne sont pas des sons perdus
    from construire import anciens
    json.load = _load
    vieux = {f for e in anciens().values() if isinstance(e, dict) for f in e.get("files", [])}
    json.load = charge
    fin, sortie = 0, io.StringIO()
    try:
        with contextlib.redirect_stdout(sortie):
            runpy.run_path(os.path.join(TOOLS, sys.argv[0]), run_name="__main__")
    except SystemExit as e:
        fin = e.code or 0
    lignes = [x for x in sortie.getvalue().splitlines() if not (x.startswith("  MANQUE sons sans événement") and set(re.findall(r"'([^']+)'", x)) <= vieux)]
    manque = any("MANQUE" in x for x in lignes)
    print("\n".join(lignes))
    if fin and "check_sounds" in sys.argv[0] and not manque:
        print("tout passe (fichiers d'avant la refonte gardés pour le retour arrière)")
        fin = 0
    sys.exit(fin)
