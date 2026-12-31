#!/usr/bin/env python3
"""Compare l'ancien et le nouveau son : mesures, spectrogrammes, montage à écouter.

  python3 unreal/tools/sfx_aaa/comparer.py [mot…]                      tableau (médianes des prises : ancien → nouveau)
  python3 unreal/tools/sfx_aaa/comparer.py --image sortie.png mot…     formes d'onde et spectrogrammes, ancien en haut
  python3 unreal/tools/sfx_aaa/comparer.py --montage sortie.ogg mot…   pour chaque événement : ancien, puis les nouvelles prises
"""
import sys

import numpy as np
import soundfile as sf

from construire import D, RECETTES, anciens, chemin

BANDES = ((20, 90), (90, 300), (300, 1500), (1500, 5000), (5000, 20000))


def mesures(x):
    e = np.sqrt(np.convolve(x ** 2, np.ones(240) / 240, "same"))
    pic = int(np.argmax(np.convolve(D.K(x) ** 2, np.ones(480) / 480, "same")))
    f = np.abs(np.fft.rfft(x)) ** 2
    hz = np.fft.rfftfreq(len(x), 1 / D.SR)
    b = np.array([f[(hz >= lo) & (hz < hi)].sum() for lo, hi in BANDES])
    bas = np.nonzero(e[pic:] > e.max() * 0.01)[0]
    fort = x[:pic + D.n(0.25)]
    return [len(x) / D.SR, 1000 * pic / D.SR, bas[-1] / D.SR if len(bas) else 0, *(100 * b / b.sum()), D.punch(x), D.punch(D.hp(x, 200)), 20 * np.log10(np.abs(fort).max() / np.sqrt((fort ** 2).mean()))]


def lire(ev, nom, neuf):
    if neuf:
        return [D.read(chemin("ue_pro_{}_{}.ogg".format(nom, i + 1))) for i in range(RECETTES[nom]["prises"])]
    return [D.read(chemin(f)) for f in ev[nom]["files"]]


def main():
    args = sys.argv[1:]
    mode = args.pop(0) if args and args[0].startswith("--") else ""
    sortie = args.pop(0) if mode else None
    ev = anciens()
    noms = [k for k in RECETTES if (not args or any(a in k for a in args)) and chemin("ue_pro_{}_1.ogg".format(k))]
    if not mode:
        print("{:32} {:>3} {:>5} {:>5} {:>5}  {:24} {:>6} {:>6} {:>5}".format("", "pr.", "durée", "pic", "t40", "bandes sub grav méd prés air", "K", "K>200", "crête"))
        for k in noms:
            for neuf in (False, True):
                xs = lire(ev, k, neuf)
                m = np.median([mesures(x) for x in xs], 0)
                print("{:32} {:3} {:5.2f} {:5.0f} {:5.2f}  {:24} {:6.1f} {:6.1f} {:5.1f}".format(k if not neuf else "   nouveau", len(xs), *m[:3], " ".join("{:3.0f}".format(v) for v in m[3:8]), *m[8:]))
    elif mode == "--montage":
        vide = np.zeros((D.n(0.45), 2))
        out = []
        for k in noms:
            vol = D.db(ev[k].get("volume_db", 0) + 5)
            for neuf in (False, True):
                for f in ["ue_pro_{}_{}.ogg".format(k, i + 1) for i in range(min(RECETTES[k]["prises"], 3))] if neuf else ev[k]["files"][:2]:
                    x = sf.read(chemin(f), always_2d=True)[0]
                    x = np.repeat(x, 2, 1) if x.shape[1] == 1 else x      # tel qu'il est livré, largeur comprise
                    out += [x * min(vol, 1), vide[:D.n(0.25)]]
                out.append(vide)
            out.append(vide)
        y = np.concatenate(out)
        with sf.SoundFile(sortie, "w", D.SR, 2, format="OGG", subtype="VORBIS") as h:
            for i in range(0, len(y), 48000):
                h.write(y[i:i + 48000])
        print(sortie, "{:.0f} s".format(len(y) / D.SR), len(noms), "événements")
    else:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        fig, ax = plt.subplots(2, len(noms), figsize=(3.4 * len(noms), 6), squeeze=False)
        for j, k in enumerate(noms):
            a, b = lire(ev, k, False)[0], lire(ev, k, True)[0]
            d = max(len(a), len(b)) / D.SR
            for i, x in enumerate((a, b)):
                x = np.concatenate([x, np.zeros(D.n(d + 0.05) - len(x))]) + 1e-7 * np.random.default_rng(0).standard_normal(D.n(d + 0.05))
                ax[i, j].specgram(x, 1024, D.SR, noverlap=896, vmin=-130, vmax=-35, cmap="magma")
                ax[i, j].set_yscale("symlog", linthresh=200)
                ax[i, j].set_ylim(30, 20000)
                ax[i, j].set_title(("ancien " if i == 0 else "nouveau ") + k, fontsize=8)
        fig.tight_layout()
        fig.savefig(sortie, dpi=70)


if __name__ == "__main__":
    main()
