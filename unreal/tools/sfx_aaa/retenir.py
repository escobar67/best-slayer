#!/usr/bin/env python3
"""Range dans le dépôt les seules prises utiles (prises.json), en OGG mono 48 kHz : Audio/sources/cc0/oga_aaa_<nom>.ogg.

  python3 unreal/tools/sfx_aaa/retenir.py <cache>     après recuperer.py ; inutile si les prises sont déjà dans le dépôt

a, d : début et durée gardés (s). auto : garde cette durée autour du moment le plus fort. Écrit CREDITS_AAA.md.
"""
import json
import os
import sys

import numpy as np
import soundfile as sf
from scipy import signal

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "BestSlayer", "Audio", "sources", "cc0"))
SR = 48000


def convert(path, spec):
    x, sr = sf.read(path, dtype="float64", always_2d=True)
    # Deux micros déphasés s'annulent en mono : dans ce cas, garder le plus fort des deux
    mono = x.mean(axis=1)
    loud = x[:, np.argmax((x ** 2).sum(axis=0))]
    x = loud if (mono ** 2).sum() < 0.35 * (loud ** 2).sum() else mono
    if "auto" in spec:
        w = int(sr * 0.05)
        env = np.sqrt(np.convolve(x ** 2, np.ones(w) / w, "same"))
        a = max(int(np.argmax(env)) - int(sr * 0.6), 0)
        x = x[a:a + int(sr * spec["auto"])]
    elif "a" in spec or "d" in spec:
        a = int(sr * spec.get("a", 0))
        x = x[a:a + int(sr * spec.get("d", 60))]
    if sr != SR:
        g = np.gcd(sr, SR)
        x = signal.resample_poly(x, SR // g, sr // g)
    pk = np.abs(x).max()
    m = np.convolve(np.abs(x), np.ones(480) / 480, "same")
    live = np.nonzero(m > m.max() * 0.0012)[0]             # silences de tête et de fin
    x = x[max(live[0] - 240, 0):min(live[-1] + 2400, len(x))]
    k = min(480, len(x) // 4)
    x[-k:] *= np.linspace(1, 0, k)
    return x / pk * 0.89


def main():
    cache = sys.argv[1]
    with open(os.path.join(HERE, "prises.json"), encoding="utf-8") as h:
        takes = json.load(h)
    with open(os.path.join(cache, "index.json"), encoding="utf-8") as h:
        index = json.load(h)
    pages = {}
    for name, spec in sorted(takes.items()):
        x = convert(os.path.join(cache, spec["fichier"]), spec)
        with sf.SoundFile(os.path.join(OUT, "oga_aaa_{}.ogg".format(name)), "w", SR, 1, format="OGG", subtype="VORBIS") as h:
            for i in range(0, len(x), 48000):              # par blocs : libsndfile déborde sur une longue écriture Vorbis
                h.write(x[i:i + 48000])
        pages.setdefault(spec["page"], []).append(name)
    lines = ["# Prises CC0 de la refonte des bruitages (`unreal/tools/sfx_aaa/`)", "",
             "Fait par `retenir.py`. Licence CC0 relue sur chaque page au téléchargement (`recuperer.py`).", "",
             "| Prises (`oga_aaa_…`) | Auteur | Page |", "|---|---|---|"]
    for page, names in sorted(pages.items()):
        lines.append("| {} | {} | https://opengameart.org/content/{} |".format(", ".join(names), index[page]["auteur"], page))
    with open(os.path.join(OUT, "CREDITS_AAA.md"), "w", encoding="utf-8") as h:
        h.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
