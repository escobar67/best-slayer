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


# Tourbillons du brasier, puis souffle et hachures du lit : périodes et tours entiers par boucle
SWAY, MID, FINE = noise(3, 64, 8), noise(7, 64, 24), noise(11, 64, 48)
GUST, LICK = noise(21, 64, 8), noise(23, 64, 20)


def lick(x, y, t, seed):
    """Chaque point remonte le courant (montée qui accélère, air aspiré au milieu, tourbillons portés vers le haut) jusqu'au
    lit de braises ; il brûle si le gaz parti de là, à ce moment, vit encore. C'est ce trajet qui étire les langues, les
    fourche et détache leurs pointes. x de −0,5 à 0,5 ; renvoie ce qu'il reste de vie (1 au lit, 0 au bord de la flamme)."""
    slow, fast, pull, dt, e = 2.0, 6.5, 0.25, 0.0075, 0.004
    px, py, now = x.copy(), y.copy(), t
    age, born, when, live = np.full_like(x, 9.0), x.copy(), np.full_like(x, t), np.ones(x.shape, bool)

    def bed(at):
        return 0.045 + 0.5 * at * at

    def swirl(at, up, then):
        return smooth(0.0, 0.45, up) * (0.14 * SWAY(at * 2.6 + 9 + seed, up * 1.7 - 4 * then) + 0.07 * MID(at * 6 + 3 + seed, up * 4 - 16 * then)
                                        + 0.02 * FINE(at * 14 + 5 + seed, up * 9 - 40 * then))

    for step in range(36):
        rise = slow + (fast - slow) * np.sqrt(np.clip(py, 0, 1.2))
        here = swirl(px, py, now)
        side = (swirl(px, py + e, now) - here) / e * rise * 0.55 - pull * px * (fast - slow) * 0.5 / np.sqrt(np.clip(py, 0.03, 2))
        lift = rise - (swirl(px + e, py, now) - here) / e * rise * 0.55
        nx, ny = px - dt * side, py - dt * lift
        hit = live & (ny <= bed(nx))
        part = np.clip((py - bed(nx)) / np.maximum(py - ny, 1e-6), 0, 1)
        age[hit], born[hit], when[hit] = ((step + part) * dt)[hit], (px + (nx - px) * part)[hit], (now - part * dt)[hit]
        live &= ~hit
        px, py, now = np.where(live, nx, px), np.where(live, ny, py), now - dt
    under = y < bed(x)
    age[under], born[under], when[under] = 0, x[under], t
    span = (0.100 * smooth(0.38, 0.0, np.abs(born)) + 0.030) * (1 + 1.25 * GUST(born * 8 + seed, when * 8 + 3) + 0.85 * LICK(born * 17 + seed, when * 20))
    left = 1 - age / np.maximum(span, 0.01)
    return np.minimum(left, (0.36 - np.abs(born) + 0.06 * LICK(born * 11 + 4, when * 20)) * 5)


def fire(x, y, t):
    """Brasier : une nappe vive devant, une seconde plus sombre derrière, qui se voit dans les creux."""
    front, back = lick(x * 0.5, y, t, 0.0), lick(x * 0.5, y, t, 17.3)
    foot = smooth(0.0, 0.16, y - 0.10 * x * x - 0.7 * x ** 4)   # coins arrondis ; le pied est presque transparent : les braises se voient au travers
    mass = (1 - (1 - smooth(0, 0.20, front)) * (1 - 0.75 * smooth(0, 0.30, back))) * (0.25 + 0.75 * foot)
    heat = np.maximum(smooth(0.02, 1.05, np.clip(front, 0, 1)), 0.55 * smooth(0.02, 1.0, np.clip(back, 0, 1))) * (0.45 + 0.55 * foot)
    return heat, np.ones_like(x), mass


WICK = noise(3, 64, 4)


def candle(x, y, t):
    """Bougie : goutte effilée, base bleutée presque éteinte autour de la mèche, pointe qui ondule à peine."""
    a = 2 * np.pi * t
    px = x - y ** 1.8 * (0.10 * np.sin(a) + 0.05 * np.sin(3 * a + 1.0) + 0.05 * WICK(3 + 0 * x, y * 1.2 - 4 * t))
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
