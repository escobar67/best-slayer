#!/usr/bin/env python3
"""Fiche de mesure d'un son : durée, attaque, bandes, brillance, queue. Sert à choisir les prises et à juger la banque du jeu.

  python3 unreal/tools/sfx_aaa/analyser.py <dossier ou fichier>…     une ligne par son
"""
import concurrent.futures as cf
import os
import sys

import numpy as np
import soundfile as sf

BANDS = ((20, 90), (90, 300), (300, 1500), (1500, 5000), (5000, 20000))


def fiche(path):
    try:
        x, sr = sf.read(path, dtype="float32", always_2d=True, frames=48000 * 20)
    except Exception as e:
        return path, None
    wide = 0.0
    if x.shape[1] > 1:
        wide = float(np.abs(x[:, 0] - x[:, 1]).mean() / (np.abs(x).mean() + 1e-9))
    x = x.mean(axis=1)
    pk = float(np.abs(x).max()) if len(x) else 0
    if pk <= 1e-5:
        return path, None
    e = np.abs(x) / pk
    start = int(np.argmax(e > 0.02))
    w = max(sr // 200, 1)
    env = np.sqrt(np.convolve(x[start:] ** 2, np.ones(w) / w, "same")) if len(x) < sr * 25 else np.abs(x[start:])
    top = int(np.argmax(env))
    after = env[top:] / (env[top] + 1e-9)
    live = np.nonzero(after > 0.1)[0]                       # encore à −20 dB
    tail = np.nonzero(after > 0.01)[0]                      # encore à −40 dB
    p = np.abs(np.fft.rfft(x)) ** 2
    f = np.fft.rfftfreq(len(x), 1 / sr)
    tot = p[f > 20].sum() + 1e-12
    share = [float(p[(f >= a) & (f < b)].sum() / tot) for a, b in BANDS]
    cs = np.cumsum(p)
    return path, {"sr": sr, "dur": len(x) / sr, "att": top / sr, "t20": live[-1] / sr if len(live) else 0,
                  "t40": tail[-1] / sr if len(tail) else 0, "bandes": share, "large": wide,
                  "haut": float(f[np.searchsorted(cs, 0.999 * cs[-1])]), "centre": float((f * p).sum() / p.sum()),
                  "n": int((np.diff((env > 0.35 * env.max()).astype(int)) == 1).sum())}


def liste(paths):
    out = []
    for p in paths:
        if os.path.isdir(p):
            out += [os.path.join(d, n) for d, _, ns in os.walk(p) for n in ns if n.lower().endswith((".wav", ".ogg", ".flac", ".mp3", ".aif", ".aiff"))]
        else:
            out.append(p)
    return sorted(out)


if __name__ == "__main__":
    files = liste(sys.argv[1:])
    with cf.ProcessPoolExecutor() as pool:
        for path, m in pool.map(fiche, files, chunksize=8):
            if m:
                print("{:<62} {:5.0f}k {:5.2f}s att{:5.0f}ms t20 {:4.2f} t40 {:4.2f} | {} | {:5.0f}Hz n{} l{:.2f}".format(
                    "/".join(path.split("/")[-2:])[-62:], m["sr"] / 1000, m["dur"], m["att"] * 1000, m["t20"], m["t40"],
                    " ".join("{:2.0f}".format(100 * b) for b in m["bandes"]), m["centre"], m["n"], m["large"]))
