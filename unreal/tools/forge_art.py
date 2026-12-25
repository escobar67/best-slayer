#!/usr/bin/env python3
"""Illustrations des braises, de la dette et de la relance.

    python3 unreal/tools/forge_art.py [planche.jpg]

Rien de neuf n'est dessiné : chaque image monte des pièces déjà peintes du jeu (assets/ui).
Écrit unreal/BestSlayer/Data/forge/{braise_*,dette,dette_ombre,relance}.png (256 px). Les mutations de geste (mut_*) et les cartes viennent de cartes/.
Demande numpy et Pillow.
"""
import os
import sys

import numpy as np
from PIL import Image

from enchant_icons import BIG, REPO, add_light, blur, load, noise, over, polar, recolor, smooth

DATA = os.path.join(REPO, "unreal", "BestSlayer", "Data")
CLEAR = np.zeros((BIG, BIG, 4), np.float32)


def warp(im, fx, fy):
    """Relit im aux coordonnées (fractions 0..1) fx, fy ; dehors : vide."""
    x, y = fx * BIG - 0.5, fy * BIG - 0.5
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    u, v = (x - x0)[..., None], (y - y0)[..., None]
    p = im.copy()
    p[..., :3] *= p[..., 3:]

    def at(i, j):
        ok = (i >= 0) & (i < BIG) & (j >= 0) & (j < BIG)
        return p[np.clip(j, 0, BIG - 1), np.clip(i, 0, BIG - 1)] * ok[..., None]

    out = (at(x0, y0) * (1 - u) + at(x0 + 1, y0) * u) * (1 - v) + (at(x0, y0 + 1) * (1 - u) + at(x0 + 1, y0 + 1) * u) * v
    out[..., :3] /= np.maximum(out[..., 3:], 1e-4)
    return np.clip(out, 0, 1)


def place(im, x=0.5, y=0.5, size=1.0, turn=0.0, flip=False, squash=1.0, alpha=1.0, around=(0.5, 0.5)):
    """Pose im, son point `around` en (x, y), tournée de turn degrés (sens horaire)."""
    gx, gy, _, _ = polar(centre=(0, 0))
    dx, dy = gx - x, (gy - y) / squash
    a = np.deg2rad(-turn)
    ux, uy = (dx * np.cos(a) - dy * np.sin(a)) / size, (dx * np.sin(a) + dy * np.cos(a)) / size
    if flip:
        ux = -ux
    out = warp(im, ux + around[0], uy + around[1])
    out[..., 3] *= alpha
    return out


def stack(*layers):
    out = CLEAR
    for layer in layers:
        out = over(layer, out)
    return out


def forge():
    out = {}
    x, y, _, _ = polar()
    # --- Braises : l'objet de la famille, brûlé ; le feu passe par ses arêtes, le haut part en cendres
    for k, family in enumerate(("puissance", "cadence", "vitalite", "armure", "canalisation", "recharge")):
        im = place(load(f"cards/emblem_{family}.png"), 0.5, 0.54, 0.92)
        g = im[..., :3].mean(-1) * im[..., 3]
        edge = np.clip(np.hypot(*np.gradient(blur(g, 1.4))) * 9, 0, 1)
        vein = smooth(noise((BIG, BIG), 34, 40 + k) + 0.35 * noise((BIG, BIG), 11, 60 + k), 0.45, 0.95)
        hot = np.clip(edge * (0.25 + 1.5 * vein) + 0.5 * smooth(g, 0.55, 0.9) * vein, 0, 1)
        coal = np.stack([g * 0.34 + 0.035, g * 0.31 + 0.03, g * 0.30 + 0.03], -1)
        ramp = np.where(hot[..., None] < 0.5, np.array([0.85, 0.24, 0.03]) * hot[..., None] * 2, np.array([0.85, 0.24, 0.03]) + (np.array([1, 0.86, 0.55]) - np.array([0.85, 0.24, 0.03])) * (hot[..., None] * 2 - 1))
        lost = smooth(noise((BIG, BIG), 13, 80 + k) * 0.55 + noise((BIG, BIG), 5, 90 + k) * 0.2 + (y + 0.5) * 1.25, 0.42, 0.62)
        body = np.concatenate([np.clip(coal + ramp, 0, 1), (im[..., 3] * lost)[..., None]], -1).astype(np.float32)
        flakes = CLEAR.copy()
        bit = smooth(noise((BIG, BIG), 7, 120 + k), 0.80, 0.86) * smooth(blur(im[..., 3], 26), 0.15, 0.6) * (1 - lost) * smooth(y, -0.47, -0.30)
        flakes[..., :3] = np.array([0.98, 0.50, 0.16])
        flakes[..., 3] = bit
        out[f"braise_{family}"] = add_light(stack(flakes, body), blur(hot * body[..., 3], 12)[..., None] * np.array([0.95, 0.30, 0.05]) * 0.9)

    # --- Dette : la vie enfermée, mordue par la Faille
    life = recolor(load("cards/emblem_vitalite.png"), ((0.07, 0.04, 0.10), (0.46, 0.36, 0.56), (0.93, 0.88, 0.97)), sat=(0.25, 0.5))
    bite = np.hypot(x - 0.30, y + 0.30) + (noise((BIG, BIG), 22, 7) - 0.5) * 0.07
    eaten = life.copy()
    eaten[..., 3] *= smooth(bite, 0.235, 0.247)
    rim = np.exp(-(((bite - 0.243) / 0.012) ** 2)) * blur(life[..., 3], 3)
    shard = life.copy()
    shard[..., 3] *= smooth(bite, 0.215, 0.205)
    out["dette"] = add_light(stack(place(eaten, 0.47, 0.53, 0.98), place(shard, 0.57, 0.44, 0.80, 16, alpha=0.9)), place(np.concatenate([np.ones((BIG, BIG, 3), np.float32), rim[..., None].astype(np.float32)], -1), 0.47, 0.53, 0.98)[..., 3:] * np.array([0.85, 0.70, 1.0]))

    # --- Dette de l'ombre : la lame du héros, et la sienne derrière, plus grande, que la Faille tient
    blade = load("cards/emblem_puissance.png")
    ghost = recolor(blade, ((0.03, 0.02, 0.05), (0.24, 0.17, 0.33), (0.62, 0.52, 0.76)), sat=(0.25, 0.5))
    ghost[..., 3] *= smooth(noise((BIG, BIG), 16, 31) * 0.5 + (0.62 - y) * 1.1, 0.32, 0.62)
    halo = blur(place(ghost, 0.40, 0.45, 1.06, -13)[..., 3], 9)[..., None] * np.array([0.52, 0.38, 0.72]) * 0.55
    out["dette_ombre"] = stack(add_light(place(ghost, 0.40, 0.45, 1.06, -13), halo), place(blade, 0.60, 0.58, 0.72, 13))

    # --- Relance : trois cartes du jeu, la roue de la cadence les rebat
    def card(name, face):
        size = (round(BIG * 0.52), round(BIG * 0.65))
        shell = Image.open(os.path.join(REPO, "assets/ui/v3", name + ".png")).convert("RGBA").resize(size, Image.LANCZOS)
        ground = Image.open(os.path.join(REPO, "assets/ui/cards/art_bg.png")).convert("RGBA").resize(size, Image.LANCZOS)
        ground = Image.blend(ground, Image.new("RGBA", size, (30, 27, 25, 255)), 0.55)
        art = Image.fromarray((load(f"cards/emblem_{face}.png") * 255).astype(np.uint8), "RGBA").resize((size[0] * 9 // 10,) * 2, Image.LANCZOS)
        ground.alpha_composite(art, (size[0] // 20, size[1] // 12))
        ground.alpha_composite(shell)
        page = Image.new("RGBA", (BIG, BIG))
        page.paste(ground, ((BIG - size[0]) // 2, (BIG - size[1]) // 2))
        out = np.asarray(page, np.float32) / 255
        edge = np.zeros((BIG, BIG), np.float32)
        x0, y0 = (BIG - size[0]) // 2 + 5, (BIG - size[1]) // 2 + 5
        edge[y0:-y0, x0:-x0] = 1
        out[..., 3] = np.minimum(out[..., 3], blur(edge, 1.2))
        return out
    gear = load("cards/emblem_cadence.png")
    out["relance"] = stack(place(card("card_common", "armure"), 0.33, 0.44, 0.92, -20), place(card("card_epic", "canalisation"), 0.67, 0.45, 0.92, 20), place(card("card_legendary", "puissance"), 0.50, 0.40, 0.96, 0), place(gear, 0.5, 0.74, 0.52))
    return out


def save(im, path, px):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    a = np.clip(im, 0, 1).astype(np.float32).copy()
    # Rien ne touche le bord : une image coupée net se verrait dans son médaillon
    x, y, _, _ = polar()
    a[..., 3] *= smooth(np.maximum(np.abs(x), np.abs(y)), 0.498, 0.455)
    a[..., :3] *= a[..., 3:]
    planes = [np.asarray(Image.fromarray(a[..., k]).resize((px, px), Image.LANCZOS)) for k in range(4)]
    small = np.clip(np.stack(planes, -1), 0, 1)
    small[..., :3] /= np.maximum(small[..., 3:], 1e-4)
    Image.fromarray((np.clip(small, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(path, optimize=True)


def main():
    made = []
    for name, im in forge().items():
        made.append(os.path.join(DATA, "forge", name + ".png"))
        save(im, made[-1], 256)
    if len(sys.argv) > 1:
        from PIL import ImageDraw
        n, c = 8, 214
        page = Image.new("RGB", (n * c, (len(made) + n - 1) // n * (c + 16)), (24, 22, 20))
        pen = ImageDraw.Draw(page)
        for i, p in enumerate(made):
            im = Image.open(p)
            im.thumbnail((c - 8, c - 8))
            at = (i % n * c, i // n * (c + 16))
            page.paste(im, (at[0] + 4, at[1] + 4), im)
            pen.text((at[0] + 4, at[1] + c - 2), os.path.basename(p)[:-4], fill=(200, 195, 180))
        page.save(sys.argv[1], quality=90)


if __name__ == "__main__":
    main()
