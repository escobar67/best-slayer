#!/usr/bin/env python3
"""Planches animées des feux du hub (sans Unreal, numpy et Pillow) : brasier des vasques, étincelles, flamme de bougie.

Les planches du jeu ne vont pas à un feu calme vu à deux mètres : flame_lick est un cône à base plate, flame_tongue ne
boucle pas. Ici 64 images qui bouclent (chaque couche de bruit défile d'un nombre entier de périodes), bords fondus.
Format de M_AaaFlipAdd : R chaleur, G ordre d'effacement, B 0, A densité.

  python3 unreal/tools/hub_flames.py      -> unreal/BestSlayer/Data/hub_textures/flammes/{hub_fire,hub_candle,hub_ember}.png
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
SWAY, MID, FINE = noise(3, 64, 4), noise(7, 64, 10), noise(11, 64, 20)


# Langues du brasier : place au pied, hauteur, demi-largeur, tours par boucle de la hauteur, phase
TONGUES = ((-0.50, 0.46, 0.20, 3, 0.0), (-0.24, 0.70, 0.25, 2, 1.9), (0.03, 0.80, 0.30, 1, 3.1), (0.29, 0.66, 0.25, 2, 5.0), (0.52, 0.44, 0.19, 3, 2.4))


def fire(x, y, t):
    """Brasier : cinq langues qui montent et retombent chacune à son rythme, toujours en pointe, déchirées par l'air qui monte."""
    a = 2 * np.pi * t
    lift = y ** 0.85
    px = x + 0.46 * lift * SWAY(x * 0.5 + 9, y * 1.5 - 4 * t) + 0.30 * lift * MID(x * 1.8 + 3, y * 2.8 - 10 * t) + 0.10 * lift * FINE(x * 4 + 5, y * 6.0 - 20 * t)
    mid, fine = MID(px * 5.0 + 20, y * 3.0 - 10 * t), FINE(px * 10.0 + 20, y * 6.0 - 20 * t)
    depth = np.full_like(x, -1.0)
    for at, high, wide, turns, phase in TONGUES:
        top = high * (1 + 0.20 * np.sin(turns * a + phase) + 0.10 * np.sin((2 * turns + 1) * a + 2 * phase)) + 0.10 * mid
        s = np.clip(y / top, 0, 1)
        # Goutte : ventre au quart, flancs creux, pointe effilée ; le pied se penche vers le milieu du lit
        belly = wide * (0.78 + 0.9 * s) * (1 - s) ** 1.15
        d = (belly - np.abs(px - at * (1 - 0.30 * lift))) * 4.2
        depth = np.log(np.exp(7 * depth) + np.exp(7 * np.where(s < 1, d, -1.0))) / 7
    depth = depth + 0.34 * mid * smooth(0.1, 0.6, y) + 0.22 * fine * lift
    foot = (y - 0.02 - 0.22 * x * x - 0.10 * mid) * 2.4   # assise ronde : le lit de braises vu de trois quarts
    body = np.minimum(depth, foot)
    mass = smooth(0.0, 0.34, body)
    core = smooth(0.06, 0.88, depth + 0.35 * mid + 0.20 * fine - 0.18 * y) * smooth(0.05, 0.55, foot)
    return core, np.clip(0.4 + 0.6 * body, 0, 1), mass * (0.80 + 0.20 * smooth(-0.3, 0.3, mid))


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


def ember(x, y, t):
    """Étincelles : quinze points fins qui montent en serpentant, chacun avec sa courte traînée, et s'éteignent en route."""
    rng = np.random.default_rng(23)
    heat, mass = np.zeros_like(x), np.zeros_like(x)
    for _ in range(15):
        born, at, lean, wave, phase, top, size = rng.random(), rng.normal(0, 0.24), rng.normal(0, 0.30), rng.uniform(0.04, 0.14), rng.uniform(0, 6.28), rng.uniform(0.35, 0.95), rng.uniform(0.6, 1.1)
        life = (t * (1 if top > 0.6 else 2) + born) % 1
        power = min(1.0, life / 0.06) * (1 - life) ** 1.3
        for k in range(14):   # traînée
            u = life - 0.0032 * k
            if u < 0:
                continue
            h = 0.03 + top * (1 - (1 - u) ** 1.6)
            c = at * (1 - 0.5 * u) + lean * u + wave * np.sin(phase + 7 * u) * u
            r = 0.0066 * size * (1 - 0.05 * k)
            # La case est deux fois plus haute que large une fois posée : x compte pour moitié d'un demi-côté
            d = np.hypot((x - c) * 0.25, y - h) / r
            glow = np.exp(-d * d) * power * (1 - k / 15)
            mass = np.maximum(mass, glow)
            heat = np.maximum(heat, glow * (1 - 0.6 * life))
    return heat, np.ones_like(x), mass


sheet("hub_fire", 192, fire)
sheet("hub_ember", 256, ember)
sheet("hub_candle", 96, candle)
