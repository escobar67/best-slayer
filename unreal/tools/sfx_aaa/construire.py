#!/usr/bin/env python3
"""Fabrique les bruitages de la refonte (ue_aaa_<événement>_<n>.ogg) et leur table (Data/audio_refonte.json).

  python3 unreal/tools/sfx_aaa/construire.py              tout
  python3 unreal/tools/sfx_aaa/construire.py impact pas_  seulement les événements dont le nom contient un de ces mots
  python3 unreal/tools/sfx_aaa/construire.py --table      la table seule, d'après les fichiers présents

Chaque nouveau son garde de l'ancien événement le niveau entendu (à l'écart écrit dans la recette près), le volume, la priorité, le bus et
l'instant du temps fort : le mixage du jeu et le calage sur les animations restent valables. Seuls les fichiers changent.
"""
import json
import os
import re
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import banc  # noqa: E402
import profils  # noqa: E402
from atelier import RECETTES  # noqa: E402
import recettes_heros  # noqa: E402,F401
for _m in ("recettes_ennemis", "recettes_boss", "recettes_monde"):
    if os.path.exists(os.path.join(HERE, _m + ".py")):
        __import__(_m)

D = banc.D
UE = os.path.join(D.ROOT, "unreal", "BestSlayer")
DIRS = (os.path.join(D.ROOT, "assets", "audio", "sfx"), os.path.join(UE, "Audio", "sfx"))
TABLE = os.path.join(UE, "Data", "audio_refonte.json")


def anciens():
    """Événements tels qu'avant la refonte : Godot, puis les ajouts d'Unreal."""
    with open(os.path.join(D.ROOT, "assets", "data", "audio.json"), encoding="utf-8") as h:
        ev = dict(json.load(h)["events"])
    with open(os.path.join(UE, "Data", "audio_cues.json"), encoding="utf-8") as h:
        ev.update(json.load(h)["audio_overlay"]["events"])
    return ev


def chemin(f):
    return next((os.path.join(d, f) for d in DIRS if os.path.exists(os.path.join(d, f))), None)


def repere(ev):
    """(niveau entendu, instant du temps fort, durée) de l'ancien événement."""
    lv, tp, du = [], [], []
    for f in ev["files"]:
        x = D.read(chemin(f))
        e = np.convolve(D.K(x) ** 2, np.ones(480) / 480, "same")
        lv.append(D.punch(x))
        tp.append(np.argmax(e) / D.SR)
        du.append(len(x) / D.SR)
    # deux anciennes prises en désaccord : la plus prompte fait foi, le jeu lance le son à l'instant du coup
    return float(np.mean(lv)), float(min(tp) if max(tp) - min(tp) > 0.06 and len(tp) == 2 else np.median(tp)), float(np.median(du))


def elargit(x, graine):
    """Version stéréo d'un son d'interface : le centre reste identique, la salle seule s'ouvre sur les côtés."""
    w = banc.hp(banc.signal.fftconvolve(x, banc.nef(0.9, graine, 0.2))[:len(x)], 250)
    w *= 0.35 * np.sqrt((x ** 2).mean() / ((w ** 2).mean() + 1e-12))
    y = np.stack([x + w, x - w], 1)
    pk = np.abs(y).max(axis=1)
    k = D.n(0.003)
    fen = np.hanning(k + 2)[1:-1]
    gain = np.convolve(np.minimum(1, 0.86 / np.maximum(D.maxf(pk, k), 1e-9)), fen / fen.sum(), "same")
    y = np.clip(y * gain[:, None], -0.88, 0.88)
    y[-D.n(0.006):] *= np.linspace(1, 0, D.n(0.006))[:, None]
    return y


def fabrique(nom):
    f, prises, ecart, stereo = RECETTES[nom]
    ev = anciens()[nom]
    niveau, temps, duree = repere(ev)
    vieux = [D.read(chemin(k)) for k in ev["files"]]
    faits = []
    for i in range(prises):
        banc.COIN[0] = i + 1
        x = f(banc.Geste(nom, i, temps, duree, vieux))
        c = profils.cible(nom)
        x = x if c is None else banc.equilibre(x, c, 7.0 if '_attack_' in nom or '_strike_' in nom else 9.0 if nom == 'demain_saut' else 9.0 if nom.startswith(('bos_', 'enemy_')) else 16.0)
        for motif, marge in profils.DEVANT:
            if re.search(motif, nom):
                x = banc.devant(x, max(temps, 0.006), marge)
                break
        x = banc.dense(x, niveau + ecart)
        tete = max(int(np.argmax(np.abs(x) > np.abs(x).max() * D.db(-45))) - 48, 0)
        x = D.master(x, niveau + ecart, -2.0)
        if temps > 0.02:         # master coupe le silence de tête ; on le rend, sinon le coup part avant l'animation
            x = np.concatenate([np.zeros(tete), x])
        for motif, marge in profils.DEVANT:      # le limiteur a pu remonter la suite : on repasse après lui
            if re.search(motif, nom):
                x = banc.devant(x, max(temps, 0.006), marge)
                manque = min(niveau + ecart - D.punch(x), -1.4 - 20 * np.log10(np.abs(x).max()))
                x = x * D.db(max(manque, 0))
                break
        if stereo:
            x = elargit(x, i + 3)
        out = os.path.join(UE, "Audio", "sfx", "ue_aaa_{}_{}.ogg".format(nom, i + 1))
        with sf.SoundFile(out, "w", D.SR, 2 if stereo else 1, format="OGG", subtype="VORBIS", compression_level=0.3) as h:
            for k in range(0, len(x), 48000):
                h.write(x[k:k + 48000])
        faits.append(os.path.basename(out))
    return nom, faits


def table():
    ev, out = anciens(), {}
    for nom in sorted(RECETTES):
        files = ["ue_aaa_{}_{}.ogg".format(nom, i + 1) for i in range(RECETTES[nom][1])]
        if all(chemin(f) for f in files):
            out[nom] = {**ev[nom], "files": files}
    doc = ("Refonte des bruitages. Écrit par unreal/tools/sfx_aaa/construire.py, ne pas modifier à la main : mêmes événements que audio.json et "
           "audio_cues.json (volume, bus, priorité inchangés), seuls les fichiers changent. Lu après audio_cues.json ; vider « events » rend les anciens sons.")
    with open(TABLE, "w", encoding="utf-8") as h:
        json.dump({"_doc": doc, "audio_overlay": {"events": out}}, h, indent=1, ensure_ascii=False)
        h.write("\n")
    return len(out), sum(len(e["files"]) for e in out.values())


def main():
    mots = [a for a in sys.argv[1:] if not a.startswith("--")]
    if "--table" not in sys.argv:
        noms = [k for k in RECETTES if not mots or any(m in k for m in mots)]
        absents = [k for k in noms if k not in anciens()]
        assert not absents, absents
        with ProcessPoolExecutor() as pool:
            for nom, faits in pool.map(fabrique, noms):
                print("{:36} {}".format(nom, len(faits)))
    print("table : {} événements, {} fichiers".format(*table()))


if __name__ == "__main__":
    main()
