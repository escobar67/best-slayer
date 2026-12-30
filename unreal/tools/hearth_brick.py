#!/usr/bin/env python3
"""Matière du Foyer : la brique réfractaire qui s'ouvre au hub, la pierre des conduits et ses fissures.

    python3 unreal/tools/hearth_brick.py

La face de la brique est découpée en éclats ; ceux de gauche sont tombés, l'image gagnée se voit derrière. Les fissures sont
les bords des éclats encore en place. Écrit dans unreal/BestSlayer/Data/forge/ :
  brique.png       face de pierre, trou compris (l'image se dessine dessous)
  brique_feu.png   ce qui rougeoie, en blanc : le jeu y met la couleur de l'ouvrage
  brique_coeur.png le milieu des fissures, plus fin et presque blanc
  pierre.png       pierre nue, qui se répète
  fissures.png     fissures seules, en blanc, qui se répètent
Demande numpy et Pillow. Même graine, mêmes images.
"""
import os

import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "BestSlayer", "Data", "forge")
W, H = 1024, 448


def noise(h, w, slope, seed, low=0.0):
    """Bruit qui se répète, moyenne 0, écart type 1. slope : plus il est grand, plus les taches sont larges."""
    rng = np.random.default_rng(seed)
    f = np.hypot(np.fft.fftfreq(h)[:, None] * h, np.fft.fftfreq(w)[None, :] * w)
    amp = np.where(f > low, 1.0 / np.maximum(f, 1.0) ** slope, 0.0)
    out = np.real(np.fft.ifft2(np.fft.fft2(rng.standard_normal((h, w))) * amp))
    return (out - out.mean()) / out.std()


def smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blur(a, r):
    """Flou gaussien, bords prolongés."""
    n = max(int(r * 3), 1)
    k = np.exp(-0.5 * (np.arange(-n, n + 1) / r) ** 2)
    k /= k.sum()
    for axis in (0, 1):
        pad = [(n, n) if i == axis else (0, 0) for i in (0, 1)]
        a = np.apply_along_axis(lambda v: np.convolve(v, k, "valid"), axis, np.pad(a, pad, "edge"))
    return a


def shards(h, w, cells, seed, wrap, warp=13.0):
    """Éclats : numéro de l'éclat, du voisin, et distance au bord (px), bords tordus par le grain."""
    rng = np.random.default_rng(seed)
    pts = rng.uniform(0, 1, (cells, 2)) * [h, w]
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    y = y + noise(h, w, 2.0, seed + 1, 2) * warp
    x = x + noise(h, w, 2.0, seed + 2, 2) * warp
    best = np.full((2, h, w), 1e9, np.float32)
    who = np.zeros((2, h, w), np.int32)
    for i, (py, px) in enumerate(pts):
        dy, dx = np.abs(y - py), np.abs(x - px)
        if wrap:
            dy, dx = np.minimum(dy, np.abs(h - dy)), np.minimum(dx, np.abs(w - dx))
        d = np.hypot(dy, dx)
        near = d < best[0]
        best[1] = np.where(near, best[0], np.minimum(best[1], d))
        who[1] = np.where(near, who[0], np.where(d <= best[1], i, who[1]))
        best[0] = np.where(near, d, best[0])
        who[0] = np.where(near, i, who[0])
    return pts, who, (best[1] - best[0]) * 0.5


def cracks(who, edge, cells, seed, keep, size):
    """Fissures : certains bords seulement, chacun sa largeur, plus fines par endroits."""
    rng = np.random.default_rng(seed)
    wide = rng.uniform(0.35, 1.0, (cells, cells)) * (rng.uniform(0, 1, (cells, cells)) < keep)
    wide = np.maximum(wide, wide.T)[who[0], who[1]]
    local = np.clip(1.0 + 0.45 * noise(*edge.shape, 1.7, seed + 5, 3), 0.15, 2.0)
    half = size * wide * local
    return np.where(half > 0.2, 1 - smooth(edge, half * 0.35, half + 0.8), 0.0)


def stone(h, w, seed):
    """Relief et teinte d'une brique réfractaire : grain fin, gravillons, trous de cuisson."""
    big, mid, fine = noise(h, w, 1.6, seed, 1), noise(h, w, 0.9, seed + 1, 6), noise(h, w, 0.25, seed + 2, 40)
    grit = smooth(noise(h, w, 0.6, seed + 3, 24), 1.5, 2.3)
    pits = smooth(noise(h, w, 0.75, seed + 4, 14), 1.7, 2.4)
    height = 0.5 * big + 0.55 * mid + 0.35 * fine + 1.2 * grit - 2.6 * pits
    tone = 0.215 + 0.022 * big + 0.018 * mid + 0.014 * fine + 0.06 * grit - 0.08 * pits
    return height, tone


def lit(height, tone, power):
    """Éclairage rasant venu d'en haut à gauche."""
    gy, gx = np.gradient(height)
    return tone * np.clip(1.0 + power * (gx * 0.6 + gy), 0.35, 2.1)


def tint(tone, warm):
    """Gris de cendre, un peu plus chaud dans les clairs."""
    c = np.stack([tone * (1.04 + 0.10 * warm), tone * 1.0, tone * (0.97 - 0.10 * warm)], -1)
    return np.clip(c, 0, 1)


def save(name, rgb, alpha=None):
    a = np.dstack([rgb, alpha]) if alpha is not None else rgb
    im = Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8))
    im.save(os.path.join(OUT, name), optimize=True)
    print(name, im.size, os.path.getsize(os.path.join(OUT, name)) // 1024, "Ko")


def white(alpha):
    """Blanc transparent, en quelques niveaux : léger sur le disque, et sans marche visible."""
    return np.ones(alpha.shape + (3,)), alpha


def face():
    cells = 46
    pts, who, edge = shards(H, W, cells, 11, False)
    height, tone = stone(H, W, 3)
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    # Bord de la brique : usé, mangé aux coins
    worn = 9 + 4.5 * noise(H, W, 1.75, 21, 2)
    corner = np.minimum(np.minimum(x, W - 1 - x), np.minimum(y, H - 1 - y))
    round_ = np.minimum(np.minimum(x, W - 1 - x) + np.minimum(y, H - 1 - y) - 26, corner)
    body = smooth(round_ - worn, -1.2, 1.2)
    bevel = smooth(round_ - worn, 0, 16)
    # Les éclats tombés : ceux dont le milieu est dans l'ouverture, à gauche
    open_ = np.zeros(cells, bool)
    for i, (py, px) in enumerate(pts):
        open_[i] = ((px - 236) / 196) ** 2 + ((py - H * 0.5) / 196) ** 2 < 1.0
    hole = blur(open_[who[0]].astype(np.float64), 1.0)
    hole *= smooth(round_ - worn, 16, 24)
    crack = cracks(who, edge, cells, 31, 0.62, 3.0) * (1 - hole)
    # Loin de l'ouverture, les fissures meurent : la face de droite porte le texte
    reach = 1 - smooth(x + 40 * noise(H, W, 1.6, 41, 1), 360, 560)
    crack *= np.maximum(reach, 0.0)
    height = height + 9 * bevel - 5 * blur(hole, 5) - 3.2 * crack
    tone = lit(height, tone * (0.72 + 0.28 * bevel), 0.16)
    # Épaisseur de la face, visible en haut et à gauche du trou
    shift = np.roll(np.roll(hole, 15, 0), 8, 1)
    side = np.clip(hole - shift, 0, 1)
    tone = tone * (1 - side) + side * (0.10 + 0.02 * noise(H, W, 0.6, 51, 8))
    # Cendre : posée sur le bord du haut et sur la lèvre basse de l'ouverture
    drift = noise(H, W, 1.3, 61, 3)
    top = (1 - smooth(y - worn - 8 * drift, 8, 34)) * body
    lip = np.clip(np.roll(hole, 13, 0) - hole, 0, 1) * smooth(y, H * 0.45, H * 0.7)
    ash = np.clip(0.75 * top + 0.7 * lip, 0, 1) * smooth(noise(H, W, 0.45, 71, 20), -1.1, 0.5)
    tone = tone * (1 - ash) + ash * (0.50 + 0.05 * noise(H, W, 0.3, 81, 30))
    # Suie autour de l'ouverture
    tone *= 1 - 0.42 * blur(hole, 22) * (1 - hole)
    alpha = body * np.clip(1 - hole + side, 0, 1)
    save("brique.png", tint(tone, 0.5 + 0.5 * bevel), alpha)
    rim = np.clip(blur(hole, 2.2) * 2.2, 0, 1) * (1 - hole) + side * smooth(noise(H, W, 0.9, 91, 5), -0.9, 0.9)
    halo = blur(np.clip(crack + 0.5 * rim, 0, 1), 8) * 0.8 * (1 - hole)
    fire = np.clip(crack * (0.55 + 0.45 * reach) + 0.85 * rim + halo, 0, 1) * body
    save("brique_feu.png", *white(np.round(fire * 40) / 40))
    heart = cracks(who, edge, cells, 31, 0.62, 1.5) * (1 - hole) * np.maximum(reach, 0) ** 1.5
    lip_ = np.clip(1 - np.abs(blur(hole, 1.4) - 0.3) / 0.22, 0, 1) * smooth(noise(H, W, 1.1, 95, 3), -0.8, 0.6)
    save("brique_coeur.png", *white(np.round(np.clip(np.maximum(heart, lip_), 0, 1) * body * 20) / 20))


def tiles():
    n = 512
    height, tone = stone(n, n, 103)
    save("pierre.png", tint(lit(height, tone, 0.15), 0.4))
    cells = 34
    _, who, edge = shards(n, n, cells, 111, True)
    crack = cracks(who, edge, cells, 131, 0.5, 2.2)
    pad = np.tile(crack, (3, 3))[n - 32:2 * n + 32, n - 32:2 * n + 32]
    halo = blur(pad, 5)[32:-32, 32:-32]
    save("fissures.png", *white(np.round(np.clip(crack + 0.5 * halo, 0, 1) * 40) / 40))


if __name__ == "__main__":
    face()
    tiles()
