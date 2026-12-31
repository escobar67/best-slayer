#!/usr/bin/env python3
"""Un coup tel que le jeu le joue : l'arme qui passe, l'arme qui touche, la matière et le volume de la cible, aux volumes du jeu.

  python3 coup.py DOSSIER                  un fichier par héros et par cible, anciens (a_) et nouveaux (n_), un seul coup chacun
  python3 coup.py --combat x.ogg [mot…]    enchaînements à écouter, anciens puis nouveaux ; mots : cibles (faucheur, contremaitre…)

On juge le mélange, pas les morceaux : trois sons réussis peuvent faire une bouillie une fois ensemble.
"""
import json
import os
import sys

import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import construire as C  # noqa: E402

D = C.D
HEROS = {"fantassin": "fantassin", "severe": "severe", "demain_9": "demain", "breche": "breche"}
ENNEMIS = ("faucheur", "tireur", "tank", "petard", "fissureur", "volant", "soigneur", "arpenteur", "bourdon", "glaneur")
BOSS = tuple(C.sys.modules["recettes_pro"].BOSS)
ELAN = 0.11                                       # de l'arme qui part à l'arme qui touche


def evenements(neuf):
    ev = C.anciens()
    if neuf:
        with open(C.TABLE, encoding="utf-8") as h:
            ev.update(json.load(h)["audio_overlay"]["events"])
    return ev


def joue(piste, ev, nom, t, k):
    """Ajoute l'événement à la piste (gauche, droite), sa prise k, à son volume."""
    e = ev[nom]
    x, _ = sf.read(C.chemin(e["files"][k % len(e["files"])]), always_2d=True)
    x = x * D.db(e.get("volume_db", 0))
    a = D.n(t)
    piste[a:a + len(x)] += x[:max(len(piste) - a, 0)]


def matiere(cible):
    return ["imp_" + cible] if cible in BOSS else ["imp_{}_claque".format(cible), "imp_{}_masse".format(cible)]


def coup(piste, ev, h, cible, t, k, arme="swing", touche="impact", crit=False):
    joue(piste, ev, "{}_{}".format(HEROS[h], arme), t, k)
    for nom in ["{}_{}".format(HEROS[h], touche)] + matiere(cible) + (["crit"] if crit else []):
        joue(piste, ev, nom, t + ELAN, k)


def console(x):
    """Le compresseur général du jeu, en gros : au-dessus de -6 dB, 2 pour 1."""
    from scipy.ndimage import maximum_filter1d
    e = np.maximum(maximum_filter1d(np.abs(x).max(1), D.n(0.008)), 1e-9)
    g = np.minimum(1, (e / 0.5) ** -0.5)
    w = np.hanning(D.n(0.01))
    return np.clip(x * np.convolve(g, w / w.sum(), "same")[:, None], -0.99, 0.99)


def combat(ev, h, cible):
    """Trois coups, un critique, le final ; un ennemi en meurt, un boss annonce et répond."""
    p = np.zeros((D.n(6.2 if cible in BOSS else 3.6), 2))
    for i, (t, crit) in enumerate(((0.05, 0), (0.45, 0), (0.85, 1))):
        coup(p, ev, h, cible, t, i, crit=crit)
    joue(p, ev, HEROS[h] + "_finisher", 1.45, 0)
    for nom in matiere(cible):
        joue(p, ev, nom, 1.45, 3)
    if cible in BOSS:
        att = {"contremaitre": ("pilon", 0.55), "grand_recycleur": ("press", 0.9), "mere_crachat": ("pounce", 0.8), "astrarique": ("dial", 1.0)}[cible]
        joue(p, ev, "bos_{}_windup_{}".format(cible, att[0]), 2.4, 0)
        joue(p, ev, "bos_{}_attack_{}".format(cible, att[0]), 2.4 + att[1], 0)
        joue(p, ev, "boss_impact_" + cible, 2.5 + att[1], 1)
    else:
        joue(p, ev, "enemy_die", 1.45, 0)
        joue(p, ev, "enemy_{}_death".format(cible), 1.47, 0)
    return console(p)


def precedent():
    """Un ancien pack décompressé (BS_PRECEDENT), au même format que evenements()."""
    dossier = os.path.join(os.environ["BS_PRECEDENT"], "Audio", "sfx")
    C.DIRS = (dossier,) + C.DIRS
    with open(os.path.join(os.environ["BS_PRECEDENT"], "Data", "audio_refonte.json"), encoding="utf-8") as h:
        vieux = {k: {**e, "files": [os.path.join(dossier, f) for f in e["files"]]} for k, e in json.load(h)["audio_overlay"]["events"].items()}
    C.DIRS = C.DIRS[1:]
    return {**C.anciens(), **vieux}


def main():
    if "--combat" in sys.argv:
        k = sys.argv.index("--combat")
        out, mots = sys.argv[k + 1], sys.argv[k + 2:]
        vieux, neuf, bouts = precedent() if os.environ.get("BS_PRECEDENT") else evenements(False), evenements(True), []
        for i, cible in enumerate(c for c in ENNEMIS + BOSS if not mots or c in mots):
            h = list(HEROS)[i % 4]
            bouts += [combat(vieux, h, cible), np.zeros((D.n(0.4), 2)), combat(neuf, h, cible), np.zeros((D.n(0.9), 2))]
            print("{:7.1f} s  {} contre {}".format(sum(map(len, bouts[:-4])) / D.SR, h, cible))
        x = np.concatenate(bouts)
        with sf.SoundFile(out, "w", D.SR, 2, format="OGG", subtype="VORBIS") as f:
            for a in range(0, len(x), 48000):
                f.write(x[a:a + 48000])
        return
    os.makedirs(sys.argv[1], exist_ok=True)
    versions = [("a", evenements(False)), ("n", evenements(True))]
    if os.environ.get("BS_PRECEDENT"):                            # un ancien pack décompressé : p_
        versions.append(("p", precedent()))
    for lettre, ev in versions:
        for h in HEROS:
            for cible in ENNEMIS + BOSS:
                for k in range(2):
                    p = np.zeros((D.n(1.5), 2))
                    coup(p, ev, h, cible, 0.0, k)
                    sf.write(os.path.join(sys.argv[1], "{}_{}_{}_{}.wav".format(lettre, h, cible, k)), console(p), D.SR)


if __name__ == "__main__":
    main()
