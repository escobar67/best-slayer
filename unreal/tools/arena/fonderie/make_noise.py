"""Bruit répétable des matières de la Fonderie : SourceAssets/Fonderie/bruit_fonderie.png (1024 px = 16 cellules).

  python3 make_noise.py

R : 5 octaves, rudesse 0,55 (grandes variations) ; G : 6 octaves, rudesse 0,65 (salissures) ; B : 4 octaves, rudesse 0,55.
Bruit de Perlin 3D (12 directions) coupé par un plan, même normalisation que le nœud Noise de Blender : les seuils réglés
dans preview.py valent tels quels dans build_fonderie_kit.py.
"""
import os

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "..", "BestSlayer", "SourceAssets", "Fonderie", "bruit_fonderie.png"))
SIZE, CELLS = 1024, 16
DIRS = np.array([(1, 1, 0), (-1, 1, 0), (1, -1, 0), (-1, -1, 0), (1, 0, 1), (-1, 0, 1), (1, 0, -1), (-1, 0, -1), (0, 1, 1), (0, -1, 1), (0, 1, -1), (0, -1, -1)], float)


def perlin(rng, cells):
    t = (np.arange(SIZE) + 0.5) / SIZE * cells
    i, f = np.floor(t).astype(int), t - np.floor(t)
    z = rng.uniform(0.3, 0.7)
    g = DIRS[rng.integers(0, 12, (2, cells, cells))]
    fade = lambda x: x * x * x * (x * (x * 6 - 15) + 10)
    X, Y = np.meshgrid(f, f)
    out = 0.0
    for c in (0, 1):
        for b in (0, 1):
            for a in (0, 1):
                d = g[c][np.ix_((i + b) % cells, (i + a) % cells)]
                w = (fade(X) if a else 1 - fade(X)) * (fade(Y) if b else 1 - fade(Y)) * (fade(z) if c else 1 - fade(z))
                out = out + w * (d[..., 0] * (X - a) + d[..., 1] * (Y - b) + d[..., 2] * (z - c))
    return out * 0.88   # même écart type que le nœud Noise (mesuré : 0,071 en R)


def fbm(seed, octaves, rough):
    rng = np.random.default_rng(seed)
    total = sum(perlin(rng, CELLS << o) * rough ** o for o in range(octaves))
    return total / sum(rough ** o for o in range(octaves)) * 0.5 + 0.5


def main():
    img = np.stack((fbm(11, 5, 0.55), fbm(23, 6, 0.65), fbm(37, 4, 0.55)), -1)
    print("moyennes", img.mean((0, 1)).round(3), "écarts types", img.std((0, 1)).round(3), "bornes", img.min().round(2), img.max().round(2))
    Image.fromarray((np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)).save(OUT, optimize=True)
    print("écrit", OUT, os.path.getsize(OUT) // 1024, "Ko")


if __name__ == "__main__":
    main()
