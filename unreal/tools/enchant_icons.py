#!/usr/bin/env python3
"""Icônes des dix bonus d'enchantement de la forge : une par bonus, peinte, à la couleur de ce qu'elle dit.

    python3 unreal/tools/enchant_icons.py [planche.jpg]

Les dégâts, la cadence et la vitesse sont modelés (render_enchant_icons.py) ; les autres partent des icônes peintes du jeu (assets/ui),
teintes changées, et une paire « critique » montée sur le même anneau de fer (l'œil violet : plus fréquents ; l'œil
embrasé : plus forts). Écrit unreal/BestSlayer/Data/forge/enchant_<id>.png, 256 px.
Le rouge reste au corps à corps, l'or aux récompenses. Demande numpy et Pillow.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
UI = os.path.join(REPO, "assets", "ui")
OUT = os.path.join(REPO, "unreal", "BestSlayer", "Data", "forge")
SIZE = 256
BIG = 512


def load(name, size=BIG):
    im = Image.open(os.path.join(UI, *name.split("/"))).convert("RGBA")
    # Prémultiplié : l'agrandissement ne ramène pas le noir du fond transparent dans les bords
    a = np.asarray(im, np.float32) / 255.0
    a[..., :3] *= a[..., 3:]
    planes = [np.asarray(Image.fromarray(a[..., k]).resize((size, size), Image.LANCZOS)) for k in range(4)]
    out = np.clip(np.stack(planes, -1), 0, 1)
    out[..., :3] /= np.maximum(out[..., 3:], 1e-4)
    return np.clip(out, 0, 1)


def hsv(rgb):
    hi, lo = rgb.max(-1), rgb.min(-1)
    d = np.maximum(hi - lo, 1e-6)
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    h = np.where(hi == r, (g - b) / d % 6, np.where(hi == g, (b - r) / d + 2, (r - g) / d + 4)) / 6
    return h, np.where(hi > 1e-6, d / np.maximum(hi, 1e-6), 0), hi


def smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def recolor(im, tint, keep=0.0, sat=(0.28, 0.5), gain=1.0, hue=None, pale=0.0):
    """Remplace la teinte des parties colorées par tint (sombre, plein, clair) ; le métal gris garde la sienne."""
    rgb = im[..., :3]
    h, s, v = hsv(rgb)
    # Les reflets clairs d'une lueur sont pâles : leur seuil baisse avec la clarté, pas celui du métal
    mask = smooth(s, sat[0] * (1 - pale * smooth(v, 0.55, 0.85)), sat[1] * (1 - pale * smooth(v, 0.55, 0.85)))
    if hue is not None:
        away = np.abs((h - hue[0] + 0.5) % 1 - 0.5)
        mask *= 1 - smooth(away, hue[1], hue[1] * 1.5)
    dark, full, light = (np.array(c, np.float32) for c in tint)
    # Clarté perçue du trait : le cœur blanc reste blanc, la braise sombre reste sombre
    heat = np.clip((0.55 * v + 0.45 * rgb.mean(-1)) * gain, 0, 1)[..., None]
    ramp = np.where(heat < 0.5, dark + (full - dark) * heat * 2, full + (light - full) * (heat * 2 - 1))
    out = im.copy()
    m = (mask * (1 - keep))[..., None]
    out[..., :3] = rgb * (1 - m) + np.clip(ramp, 0, 1) * m
    return out


def over(top, under):
    a = top[..., 3:] + under[..., 3:] * (1 - top[..., 3:])
    rgb = (top[..., :3] * top[..., 3:] + under[..., :3] * under[..., 3:] * (1 - top[..., 3:])) / np.maximum(a, 1e-4)
    return np.concatenate([rgb, a], -1)


def add_light(im, light):
    """Lumière additive : elle éclaire aussi ce qui était transparent."""
    glow = light.max(-1, keepdims=True)
    a = np.clip(im[..., 3:] + glow * (1 - im[..., 3:]), 0, 1)
    rgb = (im[..., :3] * im[..., 3:] + light) / np.maximum(a, 1e-4)
    return np.concatenate([np.clip(rgb, 0, 1), a], -1)


def blur(x, px):
    """Flou d'un calque 0..1."""
    return np.asarray(Image.fromarray((np.clip(x, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(px)), np.float32) / 255.0


def polar(size=BIG, centre=(0.5, 0.5)):
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) / size
    x, y = x - centre[0], y - centre[1]
    return x, y, np.hypot(x, y), np.arctan2(y, x)


def noise(shape, cell, seed):
    rng = np.random.default_rng(seed)
    small = rng.random((max(2, shape[0] // cell), max(2, shape[1] // cell))).astype(np.float32)
    return np.asarray(Image.fromarray(small).resize((shape[1], shape[0]), Image.BICUBIC))


def shifted(im, dx, dy):
    return np.roll(np.roll(im, int(dy * BIG), 0), int(dx * BIG), 1)


def fit(im, share):
    """Même image réduite au centre."""
    n = int(BIG * share)
    a = im.copy()
    a[..., :3] *= a[..., 3:]
    small = np.stack([np.asarray(Image.fromarray(a[..., k]).resize((n, n), Image.LANCZOS)) for k in range(4)], -1)
    out = np.zeros_like(im)
    o = (BIG - n) // 2
    out[o:o + n, o:o + n] = np.clip(small, 0, 1)
    out[..., :3] /= np.maximum(out[..., 3:], 1e-4)
    return np.clip(out, 0, 1)


def iron_ring():
    """Anneau du cadran de recharge sans son aiguille ni son éclair : la moitié gauche, saine, sert aussi à droite."""
    im = load("cards/emblem_recharge.png")
    half = BIG // 2
    im[:, half:] = im[:, :half][:, ::-1]
    _, _, r, _ = polar()
    im[..., 3] *= smooth(r, 0.292, 0.306)
    # Le reste de l'éclair au sommet redevient du fer
    h, s, v = hsv(im[..., :3])
    im[..., :3] = im[..., :3] * (1 - smooth(s, 0.2, 0.35))[..., None] + (0.62 * v * smooth(s, 0.2, 0.35))[..., None]
    return im


def eye(tint=((0.10, 0.02, 0.22), (0.52, 0.16, 0.95), (0.95, 0.82, 1.0)), rim=(0.30, 0.09, 0.55), halo_tint=(0.42, 0.12, 0.80)):
    x, y, r, ang = polar()
    # Iris : fibres rayonnantes, pupille en fente, cœur clair
    fibre = np.zeros_like(r)
    for k, (n, seed) in enumerate(((46, 1), (91, 2), (173, 3))):
        ring = np.random.default_rng(seed).random(n).astype(np.float32)
        t = (ang + np.pi + 0.35 * np.sin(r * 40 + k)) / (2 * np.pi) * n
        i = np.floor(t).astype(int)
        f = t - i
        fibre += (ring[i % n] * (1 - f) + ring[(i + 1) % n] * f) / 3
    iris_r = 0.205
    iris = smooth(r, iris_r, iris_r - 0.012)
    depth = np.clip(r / iris_r, 0, 1)
    heat = np.clip((1.15 - depth) * (0.45 + 0.95 * fibre) + 0.5 * smooth(depth, 0.72, 0.8) * smooth(depth, 0.92, 0.82), 0, 1)[..., None]
    dark, full, light = (np.array(c) for c in tint)
    rgb = np.where(heat < 0.5, dark + (full - dark) * heat * 2, full + (light - full) * (heat * 2 - 1))
    slit = smooth(np.abs(x) / 0.030 + (np.abs(y) / 0.150) ** 2, 1.12, 0.9)
    rgb = rgb * (1 - slit[..., None]) + np.array([0.03, 0.0, 0.06]) * slit[..., None]
    white = np.array([0.11, 0.08, 0.15]) * (0.7 + 0.5 * noise(r.shape, 22, 5)[..., None])
    rgb = rgb * iris[..., None] + white * (1 - iris[..., None])
    # Paupières de fer : amande ouverte dans un disque martelé
    lid = 0.215 - 1.55 * x ** 2 - 0.6 * np.abs(x) ** 3
    gap = np.abs(y + 0.008) - lid
    shut = smooth(gap, -0.004, 0.004)
    hammered = 0.30 + 0.16 * noise(r.shape, 26, 7) + 0.07 * noise(r.shape, 9, 8) + 0.05 * noise(r.shape, 4, 9)
    edge = smooth(gap, 0.034, 0.004)
    steel = hammered * (0.75 - 0.9 * y) + edge * np.where(y < 0, 0.10, 0.42)
    steel *= 1 - 0.75 * smooth(gap, 0.046, 0.038) * smooth(gap, 0.030, 0.038)
    metal = np.clip(steel, 0, 1)[..., None] * np.array([1.0, 0.98, 0.95])
    metal = metal + np.array(rim) * (smooth(gap, 0.10, 0.0) * 0.55)[..., None]
    rgb = rgb * (1 - 0.6 * smooth(gap, -0.05, 0.0))[..., None] * (1 - shut[..., None]) + metal * shut[..., None]
    alpha = smooth(r, 0.318, 0.310)
    im = np.concatenate([np.clip(rgb, 0, 1), alpha[..., None]], -1).astype(np.float32)
    im = over(iron_ring(), im)
    glint = np.exp(-(((x + 0.055) / 0.020) ** 2 + ((y + 0.075) / 0.014) ** 2))[..., None] * np.array([0.9, 0.85, 1.0])
    halo = blur((iris * (1 - shut)).astype(np.float32), 26)[..., None] * np.array(halo_tint)
    return add_light(im, (glint + halo * 0.8).astype(np.float32))


def burning_eye():
    """L'œil du critique porté à l'éclatement : « plus fréquents » est un anneau entier et violet, « plus forts » un anneau
    qui saute en quatre quartiers, le feu dans les brèches. La forme les sépare, pas seulement la couleur."""
    whole = eye(((0.20, 0.03, 0.0), (1.0, 0.36, 0.03), (1.0, 0.92, 0.62)), (0.62, 0.20, 0.03), (0.85, 0.28, 0.03))
    # Un peu réduit d'abord : les quartiers ont la place de sauter sans sortir de la case
    room = 0.86
    whole[..., :3] *= whole[..., 3:]
    n = round(BIG * room)
    small = np.stack([np.asarray(Image.fromarray(whole[..., k].astype(np.float32)).resize((n, n), Image.LANCZOS)) for k in range(4)], -1)
    whole, at = np.zeros_like(whole), (BIG - n) // 2
    whole[at:at + n, at:at + n] = np.clip(small, 0, 1)
    whole[..., :3] = np.clip(whole[..., :3] / np.maximum(whole[..., 3:], 1e-4), 0, 1)
    x, y, r, ang = polar()
    r = r / room
    jag = 0.09 * (noise(r.shape, 34, 21) - 0.5) + 0.05 * (noise(r.shape, 12, 22) - 0.5)
    core = whole.copy()
    core[..., 3] *= smooth(r + 0.35 * jag, 0.300, 0.288)   # l'œil et ses paupières restent d'un bloc
    out = np.zeros_like(whole)
    for k, (turn, away) in enumerate(((7, 0.060), (-9, 0.050), (6, 0.056), (-7, 0.062))):
        mid = -2.25 + k * np.pi / 2
        gap = np.abs((ang - mid + np.pi) % (2 * np.pi) - np.pi) + jag * 1.6
        part = whole.copy()
        cut = smooth(gap, 0.70, 0.66)
        part[..., 3] *= cut * smooth(r + 0.3 * jag, 0.292, 0.304)
        ember = smooth(gap, 0.50, 0.68) + 0.7 * smooth(r, 0.335, 0.300)   # tranche chauffée
        part = add_light(part, (ember[..., None] * part[..., 3:] * np.array([1.0, 0.38, 0.06]) * 0.9).astype(np.float32))
        part = turned(part, turn, (0.5 + 0.38 * np.cos(mid), 0.5 + 0.38 * np.sin(mid)))
        dx, dy = int(round(away * np.cos(mid) * BIG)), int(round(away * np.sin(mid) * BIG))
        out = over(np.roll(part, (dy, dx), (0, 1)), out)
    # Feu qui sort par les quatre brèches, en pointes
    rays, tip = np.zeros_like(r), np.zeros_like(r)
    for k in range(4):
        mid = -2.25 + np.pi / 4 + k * np.pi / 2
        for lean, reach, wide in ((0.0, 0.54, 0.17), (-0.15, 0.45, 0.13), (0.14, 0.47, 0.13)):
            span = np.clip((reach - r) / (reach - 0.27), 0, 1)
            sway = 0.10 * np.sin(r * 26 + k * 1.7 + lean * 20) * (1 - span)
            t = np.abs((ang - mid - lean + sway + np.pi) % (2 * np.pi) - np.pi)
            one = smooth(t / (wide * span ** 0.8 + 1e-3), 1.0, 0.15) * smooth(r, 0.25, 0.29) * (span > 0)
            tip = np.where(one > rays, span * one, tip)
            rays = np.maximum(rays, one)
    k = smooth(tip, 0.0, 0.85)[..., None]
    fire = np.concatenate([np.array([0.80, 0.13, 0.01]) * (1 - k) + np.array([1.0, 0.66, 0.22]) * k, smooth(rays, 0.02, 0.6)[..., None]], -1).astype(np.float32)
    return over(core, over(out, fire))


def modeled(name):
    """Image de render_enchant_icons.py."""
    im = np.asarray(Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "icons", name + ".png")).convert("RGBA").resize((BIG, BIG), Image.LANCZOS)).astype(np.float32) / 255
    return im.copy()


def star_edge():
    """Lame dont le fil accroche une étoile : éclat à quatre branches près de la pointe, halo froid."""
    im = modeled("fil_astre")
    halo = blur(im[..., 3].astype(np.float32), 22)[..., None] * np.array([0.10, 0.17, 0.30], np.float32)
    x, y, _, _ = polar(centre=(0.735, 0.235))
    a, b = (x + y) * 0.7071, (x - y) * 0.7071
    ray = lambda u, v, reach, thin: np.exp(-np.abs(u) / reach) * np.exp(-(v / (thin * np.exp(-np.abs(u) / reach) + 1e-3)) ** 2)
    glint = ray(x, y, 0.085, 0.011) + ray(y, x, 0.105, 0.011) + 0.45 * ray(a, b, 0.035, 0.008) + 0.45 * ray(b, a, 0.035, 0.008)
    glint += 1.1 * np.exp(-(x * x + y * y) / 0.020 ** 2) + 0.35 * np.exp(-(x * x + y * y) / 0.075 ** 2)
    return add_light(im, (halo + glint[..., None] * np.array([0.86, 0.94, 1.0])).astype(np.float32))


def turned(im, angle, pivot):
    """Image tournée autour d'un point (part de l'image), en alpha prémultiplié."""
    a = im.copy()
    a[..., :3] *= a[..., 3:]
    out = np.stack([np.asarray(Image.fromarray(a[..., k]).rotate(angle, Image.BICUBIC, center=(pivot[0] * BIG, pivot[1] * BIG))) for k in range(4)], -1)
    out = np.clip(out, 0, 1)
    out[..., :3] /= np.maximum(out[..., 3:], 1e-4)
    return np.clip(out, 0, 1)


def flurry():
    """Trois coups d'affilée : la même lame à trois instants, et le sillage que sa pointe laisse."""
    sword = fit(modeled("fil_astre"), 0.86)
    pivot = (0.24, 0.80)   # le poignet
    sword = shifted(sword, -0.075, 0.065)
    x, y, r, ang = polar(centre=pivot)
    full = turned(sword, -34, pivot)
    out = np.zeros_like(full)
    # Sillages : un arc par coup, plein derrière la lame, qui s'effile en remontant
    turn = np.degrees(-ang)   # 0 à droite, 90 en haut
    for k, (lead, power) in enumerate(((66, 0.42), (39, 0.66), (12, 1.0))):
        behind = (turn - lead) / 25.0
        run = np.clip(behind, 0, 1)
        on = smooth(behind, -0.03, 0.03) * (1 - run) ** 1.3
        band = smooth(r, 0.36 + 0.16 * run, 0.56 + 0.03 * run) * smooth(r, 0.685, 0.665 - 0.02 * run)
        rim = np.exp(-((r - 0.665 + 0.015 * run) / 0.009) ** 2)
        light = power * on * (1.1 * band ** 2 + 1.3 * rim)
        out = add_light(out, (light[..., None] * np.array([0.42, 0.80, 0.98])).astype(np.float32))
        if k < 2:
            ghost = turned(sword, lead - 46, pivot)
            tone = (0.25 + 0.75 * ghost[..., :3].mean(-1, keepdims=True)) * np.array([0.50, 0.82, 1.0])
            ghost = np.concatenate([tone, ghost[..., 3:] * (0.30 if k == 0 else 0.52)], -1).astype(np.float32)
            out = over(ghost, out)
    halo = blur(full[..., 3].astype(np.float32), 18)[..., None] * np.array([0.08, 0.16, 0.24], np.float32)
    return over(full, add_light(out, halo))


def dial():
    """Cadran de recharge : la part pleine avance avec l'aiguille ; ni éclair ni bleu de foudre."""
    im = load("cards/emblem_recharge.png")
    x, y, r, ang = polar()
    h, s, v = hsv(im[..., :3])
    lit = blur((smooth(s, 0.22, 0.42) * im[..., 3]).astype(np.float32), 1.2)
    wedge = smooth(x, 0.004, 0.012) * smooth(-y, 0.004, 0.012) * smooth(r, 0.418, 0.408)
    hand = (1 - smooth(s, 0.16, 0.34)) * im[..., 3] * smooth(np.abs(x + y), 0.062, 0.045) * smooth(r, 0.45, 0.44)   # l'aiguille d'acier, sur la diagonale
    hub = smooth(r, 0.098, 0.088)
    keep = np.clip(hand + hub, 0, 1)
    out = im.copy()
    out[..., :3] = out[..., :3] * (1 - lit)[..., None] + (v * lit * 0.8)[..., None] * np.array([0.62, 0.72, 0.74])
    out[..., 3] *= 1 - smooth(x, 0.0, 0.01) * smooth(-y, 0.0, 0.01) * (1 - keep)
    glow = (0.30 + 0.70 * smooth(r, 0.10, 0.41)) * (0.80 + 0.35 * noise(r.shape, 40, 31))
    edge = np.exp(-((r - 0.405) / 0.007) ** 2) + np.exp(-((x - 0.008) / 0.006) ** 2) + np.exp(-((y + 0.008) / 0.006) ** 2)
    face = np.zeros_like(im)
    face[..., :3] = np.clip(np.array([0.03, 0.50, 0.58]) * glow[..., None] + np.clip(edge, 0, 1)[..., None] * np.array([0.60, 0.95, 0.95]), 0, 1)
    face[..., 3] = wedge
    halo = blur(wedge.astype(np.float32), 16)[..., None] * np.array([0.02, 0.26, 0.30], np.float32)
    return add_light(over(out, face), halo * (1 - keep)[..., None])


def quicksilver():
    """Grève ailée lancée vers la gauche : filets d'argent derrière elle."""
    im = modeled("vif_argent")
    x, y, _, _ = polar()
    trail = np.zeros_like(x)
    for at, start, reach, thin, power in ((0.33, 0.12, 0.34, 0.009, 1.0), (0.26, 0.17, 0.30, 0.005, 0.8), (0.185, 0.21, 0.26, 0.006, 0.7), (0.385, 0.02, 0.42, 0.005, 0.7)):
        u = (x - start) / reach
        curve = at - 0.05 * np.clip(u, 0, 1) ** 1.6
        body = np.clip(u / 0.12, 0, 1) * np.clip(1 - u, 0, 1) ** 1.4
        trail += power * body * np.exp(-((y - curve) / thin) ** 2) + 0.22 * power * body * np.exp(-((y - curve) / (thin * 4)) ** 2)
    trail *= 1 - 0.9 * im[..., 3]
    halo = blur(im[..., 3].astype(np.float32), 20)[..., None] * np.array([0.13, 0.15, 0.18], np.float32)
    return add_light(im, (halo + trail[..., None] * np.array([0.80, 0.88, 0.98])).astype(np.float32))


CYAN = ((0.0, 0.07, 0.10), (0.05, 0.68, 0.82), (0.88, 1.0, 1.0))
SAP = ((0.0, 0.09, 0.07), (0.05, 0.72, 0.50), (0.86, 1.0, 0.93))
RUST = ((0.10, 0.05, 0.02), (0.60, 0.33, 0.16), (1.0, 0.88, 0.72))

ICONS = {
    "fil_astre": star_edge,
    "foudre": flurry,
    "vif_argent": quicksilver,
    "oeil_faille": eye,
    "braise": burning_eye,
    "acier_rouille": lambda: recolor(load("cards/emblem_armure.png"), RUST, sat=(0.3, 0.5), gain=1.0),
    "seve_vive": lambda: recolor(load("cards/emblem_vitalite.png"), SAP, sat=(0.42, 0.62), gain=1.0, pale=0.8),
    "echo": dial,
    "dash_vif": lambda: recolor(load("v3/icon_dash.png"), CYAN, sat=(0.2, 0.4), gain=1.15),
    "competence_forte": lambda: load("cards/emblem_canalisation.png"),
}


def main():
    os.makedirs(OUT, exist_ok=True)
    tiles = []
    for name, make in ICONS.items():
        im = np.clip(make(), 0, 1)
        im[..., :3] *= im[..., 3:]
        small = np.stack([np.asarray(Image.fromarray(im[..., k].astype(np.float32)).resize((SIZE, SIZE), Image.LANCZOS)) for k in range(4)], -1)
        small = np.clip(small, 0, 1)
        small[..., :3] = np.clip(small[..., :3] / np.maximum(small[..., 3:], 1e-3), 0, 1)
        done = Image.fromarray((small * 255 + 0.5).astype(np.uint8), "RGBA")
        done.save(os.path.join(OUT, "enchant_" + name + ".png"), optimize=True)
        tiles.append(done)
    if len(sys.argv) > 1:
        sheet = Image.new("RGB", (5 * SIZE, 2 * SIZE + 90), (30, 28, 26))
        for i, im in enumerate(tiles):
            sheet.paste(im, (i % 5 * SIZE, i // 5 * SIZE), im)
            tiny = im.resize((72, 72), Image.LANCZOS)
            sheet.paste(tiny, (i * 124 + 20, 2 * SIZE + 9), tiny)
        sheet.save(sys.argv[1], quality=92)


main()
