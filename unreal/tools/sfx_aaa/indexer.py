#!/usr/bin/env python3
"""Range une banque de prises pour les recettes : chaque fichier, et chaque coup trouvé dedans (début, durée, instant du sommet, crête, balance).

  python3 unreal/tools/sfx_aaa/indexer.py BANQUE      lit BANQUE/sn et BANQUE/pc (48 kHz ; Sonniss préfixé « 0042__ »), écrit BANQUE/index.json
"""
import glob
import json
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
import soundfile as sf

SR = 48000


def coups(m):
    """Zones à moins de 38 dB du sommet ; un silence de 250 ms sépare deux coups."""
    h = 240
    n = len(m) // h
    if n < 4:
        return []
    e = 10 * np.log10((m[:n * h].reshape(n, h) ** 2).mean(1) + 1e-12)
    forts = np.nonzero(e > e.max() - 38)[0]
    bouts = np.split(forts, np.nonzero(np.diff(forts) >= 50)[0] + 1)
    return [(int(b[0]) * h, int(b[-1] + 1) * h) for b in bouts if len(b)]


def balance(m):
    n = max(len(m), 4096)
    p = np.abs(np.fft.rfft(m * np.hanning(len(m)), n)) ** 2
    f = np.fft.rfftfreq(n, 1 / SR)
    return [int(round(100 * p[(f >= a) & (f < b)].sum() / (p.sum() + 1e-12))) for a, b in ((0, 90), (90, 300), (300, 1500), (1500, 5000), (5000, 24000))]


def fiche(p):
    x, sr = sf.read(p, always_2d=True, dtype="float32", frames=SR * 60)
    assert sr == SR, p + " : convertir en 48 kHz"
    m = x.mean(1)
    if np.abs(m).max() < 0.3 * np.abs(x).max():
        m = x[:, 0]
    r = []
    for a, b in coups(m)[:24]:
        s = m[a:b]
        k = int(np.argmax(np.convolve(s ** 2, np.ones(480) / 480, "same")))
        r.append([round(a / SR, 2), round((b - a) / SR, 2), round(k / SR, 2), round(20 * float(np.log10(np.abs(s).max() + 1e-9))), balance(s)])
    return os.path.basename(p), r


if __name__ == "__main__":
    fichiers = sorted(f for d in ("sn", "pc") for f in glob.glob(os.path.join(sys.argv[1], d, "*.flac")))
    with ProcessPoolExecutor() as pool:
        r = dict(pool.map(fiche, fichiers, chunksize=4))
    with open(os.path.join(sys.argv[1], "index.json"), "w", encoding="utf-8") as h:
        json.dump(r, h)
    print(len(r), "prises")
