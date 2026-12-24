"""Assemble les images brutes de preview.cpp en planches (bloom et courbe de tons approchés).
Usage : sheet.py <dossier des .raw> <dossier de sortie> [effets par planche]"""
import glob
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

H = int(os.environ.get("BS_LINES", 540))
W = H * 16 // 9
CELL = (W, H) if os.environ.get("BS_FULL") else (480, 270)  # BS_FULL=1 : taille entière, pour juger un trait fin


def blur(a, r):
    for axis in (0, 1, 0, 1):
        pad = [(0, 0)] * 3
        pad[axis] = (r + 1, r)
        c = np.cumsum(np.pad(a, pad, mode="edge"), axis=axis)
        n = a.shape[axis]
        hi, lo = np.arange(2 * r + 1, n + 2 * r + 1), np.arange(0, n)
        a = (np.take(c, hi, axis=axis) - np.take(c, lo, axis=axis)) / (2 * r + 1)
    return a


def tone(path):
    x = np.fromfile(path, np.float32).reshape(H, W, 3)
    glow = np.clip(x - 1.0, 0, 6)
    bloom = np.zeros_like(x)
    for radius, k in ((4, 0.25), (14, 0.14), (36, 0.06)):
        bloom += k * blur(glow, radius)
    x = x + bloom
    y = np.clip((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0, 1)  # ACES approché
    out8 = (np.power(y, 1 / 2.2) * 255).astype(np.uint8)
    # Pixels brûlés en pleine taille : les trois canaux à 226 ou plus (seuil du contrôle AAA)
    print(os.path.basename(path)[:-4], int((out8.min(axis=2) >= 226).sum()), "pixels brûlés")
    return Image.fromarray(out8)


src, out = sys.argv[1], sys.argv[2]
per = int(sys.argv[3]) if len(sys.argv) > 3 else 4
os.makedirs(out, exist_ok=True)
names = [os.path.basename(p)[:-6] for p in sorted(glob.glob(os.path.join(src, "*_0.raw")), key=os.path.basename)]
for s in range(0, len(names), per):
    part = names[s:s + per]
    sheet = Image.new("RGB", (CELL[0] * 4, CELL[1] * len(part)))
    for r, n in enumerate(part):
        for k in range(4):
            sheet.paste(tone(os.path.join(src, "%s_%d.raw" % (n, k))).resize(CELL, Image.LANCZOS), (k * CELL[0], r * CELL[1]))
        ImageDraw.Draw(sheet).text((8, r * CELL[1] + 6), n[3:], fill=(255, 255, 255))
    path = os.path.join(out, "planche_%02d.png" % (s // per))
    sheet.save(path)
    print(path)
