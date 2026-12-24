#!/usr/bin/env python3
"""Planches animées des feux du hub (sans Unreal, numpy et Pillow) : brasier des vasques, flamme de bougie.

Les planches du jeu ne vont pas à un feu calme vu à deux mètres : flame_lick est un cône à base plate, flame_tongue ne
boucle pas. Ici 64 images qui bouclent (chaque couche de bruit défile d'un nombre entier de périodes), bords fondus.
Format de M_AaaFlipAdd : R chaleur, G ordre d'effacement, B 0, A densité.

  python3 unreal/tools/hub_flames.py      -> unreal/BestSlayer/Data/hub_textures/flammes/{hub_fire,hub_candle}.png
"""
import pathlib

import numpy as np
from PIL import Image

OUT = pathlib.Path(__file__).resolve().parents[1] / "BestSlayer/Data/hub_textures/flammes"
FRAMES = 64


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(seed, px, py):
    """Bruit de valeurs périodique (px × py mailles), lu en coordonnées réelles."""
    grid = np.random.default_rng(seed).random((py, px))

    def read(x, y):
        ix, iy = np.floor(x).astype(int), np.floor(y).astype(int)
        fx, fy = x - ix, y - iy
        fx, fy = (f * f * f * (f * (f * 6 - 15) + 10) for f in (fx, fy))
        a, b = grid[iy % py, ix % px], grid[iy % py, (ix + 1) % px]
        c, d = grid[(iy + 1) % py, ix % px], grid[(iy + 1) % py, (ix + 1) % px]
        return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy - 0.5

    return read


def sheet(name, cell, draw):
    big = np.zeros((8 * cell, 8 * cell, 4))
    v, u = np.mgrid[0:cell, 0:cell]
    x, y = (u + 0.5) / cell * 2 - 1, 1 - (v + 0.5) / cell   # x −1 à 1, y 0 en bas à 1 en haut
    for i in range(FRAMES):
        heat, order, mass = draw(x, y, i / FRAMES)
        edge = smooth(1.0, 0.9, np.abs(x)) * smooth(1.0, 0.94, y) * smooth(0.0, 0.03, y)
        r, c = i // 8, i % 8
        big[r * cell:(r + 1) * cell, c * cell:(c + 1) * cell] = np.stack([heat, order, heat * 0, mass * edge], -1)
    OUT.mkdir(parents=True, exist_ok=True)
    Image.fromarray((np.clip(big, 0, 1) * 255 + 0.5).astype(np.uint8)).save(OUT / (name + ".png"), optimize=True)


# périodes en y et tours par boucle : les petites couches montent plus vite que les grandes
SWAY, BIG, MID, FINE = noise(3, 64, 4), noise(5, 64, 6), noise(7, 64, 10), noise(11, 64, 20)


def fire(x, y, t):
    """Brasier : langues qui naissent sur toute la largeur, se rejoignent et se détachent en pointe."""
    lift = y ** 0.85
    px = x + 0.50 * lift * SWAY(x * 0.8 + 9, y * 1.6 - 4 * t) + 0.26 * lift * MID(x * 2.2 + 3, y * 3.4 - 10 * t)
    big = BIG(px * 3.4 + 20, y * 2.0 - 6 * t)
    mid = MID(px * 6.5 + 20, y * 3.4 - 10 * t)
    fine = FINE(px * 12.0 + 20, y * 7.0 - 20 * t)
    # Hauteur propre à chaque colonne : trois ou quatre langues, la plus haute au milieu
    crest = 0.66 - 0.80 * np.abs(px) ** 1.8 + 0.72 * big + 0.34 * mid + 0.14 * fine
    width = (0.80 - 0.34 * y + 0.26 * big + 0.10 * mid) * (0.66 + 0.34 * smooth(0.02, 0.34, y))   # pied resserré sur les charbons
    body = (crest - y * 0.86) * 2.3
    side = (width - np.abs(px)) * 2.2
    foot = (y - 0.02 - 0.24 * px * px - 0.16 * mid - 0.06 * big) * 2.1   # assise ronde : le lit de braises vu de trois quarts
    depth = np.minimum(np.minimum(body, side), foot)
    mass = smooth(0.0, 0.50, depth)
    core = smooth(0.20, 1.20, np.minimum(body, side * 1.2) + 0.9 * mid + 0.4 * fine - 0.60 * y) * smooth(0.05, 0.9, foot)
    return core, np.clip(0.4 + 0.6 * depth, 0, 1), mass * (0.72 + 0.28 * smooth(-0.3, 0.3, mid))


def candle(x, y, t):
    """Bougie : goutte effilée, base bleutée presque éteinte autour de la mèche, pointe qui ondule à peine."""
    a = 2 * np.pi * t
    px = x - y ** 1.8 * (0.10 * np.sin(a) + 0.05 * np.sin(3 * a + 1.0) + 0.05 * SWAY(3 + 0 * x, y * 1.2 - 4 * t))
    top = 0.90 + 0.035 * np.sin(2 * a + 0.6)
    s = np.clip(y / top, 0, 1)
    width = 0.36 * np.clip(s, 1e-4, 1) ** 0.42 * np.clip(1 - s, 0, 1) ** 0.72 * 1.25
    d = 1 - np.abs(px) / np.maximum(width, 1e-3)
    mass = smooth(0.0, 0.55, d) * (y < top) * (0.35 + 0.65 * smooth(0.10, 0.34, y))
    heat = smooth(0.05, 0.8, d) * smooth(0.10, 0.38, y) * (1 - 0.45 * smooth(0.6, 1.0, s))
    return heat, np.clip(d, 0, 1), mass


sheet("hub_fire", 192, fire)
sheet("hub_candle", 96, candle)
