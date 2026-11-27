#!/usr/bin/env python3
"""Colorimétrie d'une capture comparée à la planche validée du Radôme 12 (2026-11-27) : luminance moyenne, contraste
(écart type de la luminance) et saturation moyenne, par bande (ciel, milieu, sol). Sert à caler l'étalonnage
(arena_radome.json > look_aaa) et les teintes du décor sur la planche.
Usage : python3 tools/qa/mesure_colorimetrie.py [capture]   (défaut : la capture au cadrage de la planche)"""
import sys

import numpy as np
from PIL import Image

REF = "design/art/PNG/arene_radome_12_jour.png"
CAP = "production/qa/evidence/radome-decor-4-cadrage-planche-apres-2026-11-26.jpg"


def stats(im, name):
    a = np.asarray(im).astype(float) / 255
    lum = 0.2126 * a[..., 0] + 0.7152 * a[..., 1] + 0.0722 * a[..., 2]
    mx, mn = a.max(-1), a.min(-1)
    sat = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1e-6), 0)
    h = a.shape[0]
    for zone, (y0, y1) in {"ciel": (0, int(h * .38)), "milieu": (int(h * .38), int(h * .62)), "sol": (int(h * .62), h)}.items():
        print(f"{name:7} {zone:6} lum={lum[y0:y1].mean():.3f} contraste={lum[y0:y1].std():.3f} sat={sat[y0:y1].mean():.3f}")


if __name__ == "__main__":
    stats(Image.open(REF).convert("RGB").crop((0, 70, 1120, 941)), "planche")
    stats(Image.open(sys.argv[1] if len(sys.argv) > 1 else CAP).convert("RGB"), "jeu")
