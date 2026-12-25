#!/usr/bin/env python3
"""Illustrations des mutations, des braises, de la dette, de la relance et des douze cartes croisées.

    python3 unreal/tools/forge_art.py [planche.jpg]

Rien de neuf n'est dessiné : chaque image monte des pièces déjà peintes du jeu (assets/ui) et leur fait FAIRE le geste
(la lame se fend, le rempart cogne trois fois, le sceau aspire). Une carte croisée soude les deux objets de ses familles.
Écrit unreal/BestSlayer/Data/forge/{mut_*,braise_*,dette,relance}.png (256 px) et Data/cards/emblem_*.png (320 px).
Demande numpy et Pillow.
"""
import os
import sys

import numpy as np
from PIL import Image

from enchant_icons import BIG, REPO, add_light, blur, hsv, load, noise, over, polar, recolor, smooth

DATA = os.path.join(REPO, "unreal", "BestSlayer", "Data")
CLEAR = np.zeros((BIG, BIG, 4), np.float32)
CYAN = ((0.01, 0.10, 0.14), (0.10, 0.72, 0.86), (0.86, 1.0, 1.0))
FIRE = ((0.16, 0.03, 0.0), (0.98, 0.42, 0.08), (1.0, 0.93, 0.70))
RIFT = ((0.09, 0.02, 0.20), (0.55, 0.22, 0.95), (0.95, 0.84, 1.0))
ASH = ((0.05, 0.05, 0.06), (0.42, 0.41, 0.42), (0.86, 0.84, 0.82))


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


def side(im, nx, ny, off, soft=0.006):
    """Garde ce qui est du côté (nx, ny) d'une droite : une coupe nette dans la matière peinte."""
    x, y, _, _ = polar()
    n = np.hypot(nx, ny)
    out = im.copy()
    out[..., 3] *= smooth((x * nx + y * ny) / n - off, -soft, soft)
    return out


def swirl(im, turns, reach=0.52, centre=(0.5, 0.5)):
    x, y, r, a = polar(centre=centre)
    b = a + turns * 2 * np.pi * np.clip(1 - r / reach, 0, 1) ** 2
    return warp(im, np.cos(b) * r + centre[0], np.sin(b) * r + centre[1])


def trail(im, dx, dy, n=4, fade=0.5, shrink=0.0):
    """L'élan : copies de plus en plus éteintes derrière l'objet."""
    out = CLEAR
    for k in range(n, 0, -1):
        out = over(place(im, 0.5 + dx * k, 0.5 + dy * k, 1 - shrink * k, alpha=fade ** k), out)
    return over(im, out)


def gray(im, gain=1.0):
    out = im.copy()
    out[..., :3] = np.clip(im[..., :3].mean(-1, keepdims=True) * gain, 0, 1)
    return out


def light_of(im, tint, px, gain):
    """Halo de la matière lumineuse de l'image, jamais un disque posé derrière."""
    _, s, v = hsv(im[..., :3])
    hot = smooth(v, 0.55, 0.95) * smooth(s, 0.2, 0.5) * im[..., 3]
    return blur(hot, px)[..., None] * np.array(tint, np.float32) * gain


def seam(nx, ny, off, tint, seed, width=0.012, reach=0.40):
    """Fil de lumière irrégulier le long d'une coupe."""
    x, y, _, _ = polar()
    n = np.hypot(nx, ny)
    along, across = (-x * ny + y * nx) / n, (x * nx + y * ny) / n - off
    jag = (noise((BIG, BIG), 26, seed) - 0.5) * 0.045 + (noise((BIG, BIG), 9, seed + 1) - 0.5) * 0.014
    core = np.exp(-(((across + jag) / width) ** 2)) * smooth(np.abs(along), reach, reach * 0.55)
    wide = np.exp(-(((across + jag) / (width * 4)) ** 2)) * smooth(np.abs(along), reach, reach * 0.4)
    return (core[..., None] * np.array([1.0, 0.98, 0.94]) + wide[..., None] * np.array(tint)).astype(np.float32)


def weld(a, b, tint, seed, nx=1.0, ny=0.55, a_at=(0.45, 0.5), b_at=(0.55, 0.5), size=0.98):
    """Deux objets pleins coupés en biais et soudés l'un à l'autre."""
    left = side(place(a, *a_at, size), -nx, -ny, 0.0)
    right = side(place(b, *b_at, size), nx, ny, 0.0)
    both = stack(left, right)
    line = seam(nx, ny, 0.0, tint, seed) * blur(both[..., 3], 5)[..., None]
    return add_light(both, line)


def forge():
    v3 = lambda n: load(f"v3/{n}.png")
    out = {}
    # --- Fantassin : la croix de lames et la foudre
    cross, sword, blade, storm, recall = v3("forge_fantassin_lame"), v3("forge_fantassin_rallonge"), v3("icon_boomerang"), v3("icon_tempest"), v3("forge_fantassin_rappel")
    dash = v3("icon_dash")
    rift = place(storm, 0.5, 0.74, 1.12, 12, squash=0.34)
    out["mut_faille_ouverte"] = stack(rift, side(place(sword, 0.47, 0.36, 0.95, 135), 0, -1, -0.24, 0.02), place(rift, 0.5, 0.53, 0.8, 0, alpha=0.75))
    out["mut_taille_croix"] = add_light(stack(place(sword, 0.5, 0.5, 1.12), place(sword, 0.5, 0.5, 1.12, flip=True)), light_of(sword, (0.1, 0.55, 0.65), 22, 0.5))
    vortex = swirl(place(storm, size=1.12), 0.30)
    out["mut_lame_aimant"] = stack(vortex, place(cross, size=0.62, turn=20))
    a, b = side(blade, 0.7, -0.7, 0.0), side(blade, -0.7, 0.7, 0.0)
    split = stack(place(a, 0.565, 0.415, 0.98, 9), place(b, 0.435, 0.585, 0.98, -7))
    out["mut_lame_fendue"] = add_light(split, seam(0.7, -0.7, 0.0, (0.05, 0.5, 0.7), 11, 0.010, 0.46))
    slash = recolor(v3("forge_mut_tranchant"), CYAN, sat=(0.12, 0.3))
    out["mut_contre_pied"] = stack(place(dash, 0.56, 0.68, 0.92), place(slash, 0.42, 0.42, 0.84, 52))
    lance = place(sword, 0.60, 0.5, 1.06, 45)
    out["mut_estoc_vide"] = stack(place(dash, 0.30, 0.50, 0.9, alpha=0.55, squash=0.7), trail(lance, -0.13, 0.0, 2, 0.34))
    # --- Brèche : le rempart de pierre
    wall, plate, guard, arch, tower = v3("icon_breche_skill"), v3("forge_breche_blindage"), v3("forge_breche_garde"), v3("forge_breche_arches"), v3("icon_breche_ult")
    quake = place(swirl(guard, 0.0), 0.5, 0.80, 1.15, 0, squash=0.36)
    out["mut_marteau"] = stack(place(wall, 0.36, 0.20, 0.72, 78, alpha=0.30), place(wall, 0.43, 0.33, 0.80, 84, alpha=0.55), quake, place(wall, 0.52, 0.50, 0.90, 92))
    out["mut_mur_roulant"] = stack(place(plate, 0.27, 0.34, 0.46, alpha=0.55), place(plate, 0.40, 0.44, 0.64, alpha=0.82), place(plate, 0.60, 0.57, 0.92))
    x, y, r, _ = polar()
    heart = place(guard, 0.5, 0.5, 1.12)
    broken = stack(place(side(plate, -0.9, 0.35, 0.03), 0.43, 0.52, 0.98, -6), place(side(plate, 0.9, -0.35, -0.03), 0.57, 0.48, 0.98, 6))
    out["mut_dette_de_fer"] = add_light(stack(place(heart, size=0.8), broken), seam(0.9, -0.35, 0.0, (0.40, 0.10, 0.80), 5, 0.018, 0.44))
    spike = gray(place(v3("forge_severe_tessons"), 0.5, 0.5, 1.0), 1.05)
    spikes = stack(*[place(recolor(v3("forge_severe_tessons"), RIFT, sat=(0.2, 0.45)), 0.5 + 0.20 * np.cos(np.deg2rad(t)), 0.5 + 0.20 * np.sin(np.deg2rad(t)), 0.62, t + 33) for t in (-90, -18, 54, 126, 198)])
    out["mut_epines"] = stack(spikes, place(plate, size=0.70))
    pull = recolor(swirl(place(dash, size=1.0), 0.0), RIFT, sat=(0.2, 0.45))
    out["mut_harpon"] = stack(place(pull, 0.34, 0.55, 0.78, -28, alpha=0.8), place(arch, 0.58, 0.44, 0.88, 0), place(guard, 0.24, 0.76, 0.42))
    out["mut_socle"] = stack(place(guard, 0.5, 0.86, 1.05, squash=0.32), place(tower, 0.5, 0.47, 0.96))
    # --- Sévère : obsidienne et braise
    ring, crescent, core, shards, crown = v3("icon_severe_skill"), v3("forge_severe_croissant"), v3("forge_severe_braise"), v3("forge_severe_tessons"), v3("icon_severe_ult")
    pale = recolor(core, ((0.10, 0.10, 0.13), (0.62, 0.66, 0.74), (1, 1, 1)), sat=(0.2, 0.45))
    out["mut_soleil_froid"] = stack(trail(place(ring, 0.60, 0.42, 0.80), -0.075, 0.065, 4, 0.55, 0.05), place(pale, 0.60, 0.42, 0.46))
    out["mut_nid"] = stack(place(crescent, 0.5, 0.62, 1.10, 0, squash=0.62), place(core, 0.36, 0.52, 0.40), place(core, 0.63, 0.53, 0.42, 70), place(core, 0.50, 0.42, 0.50, 25), side(place(crescent, 0.5, 0.62, 1.10, 0, squash=0.62), 0, 1, 0.16, 0.02))
    out["mut_sceau_jumeau"] = stack(place(core, 0.35, 0.36, 0.70, 40, alpha=0.62), place(core, 0.60, 0.60, 0.90))
    out["mut_sceau_prede"] = stack(swirl(place(shards, size=1.05), 0.55), swirl(place(crescent, size=1.02), 0.12), place(load("../../unreal/BestSlayer/Data/forge/enchant_braise.png"), size=0.50))
    flame = place(crown, 0.5, 0.5, 1.0)
    way = stack(place(flame, 0.20, 0.66, 0.34), place(flame, 0.38, 0.60, 0.44), place(flame, 0.57, 0.55, 0.56))
    out["mut_trainee"] = stack(way, place(recolor(dash, FIRE, sat=(0.15, 0.4)), 0.60, 0.46, 0.92, -12))
    out["mut_pas_de_cendre"] = stack(place(core, 0.32, 0.52, 0.74), place(gray(dash, 0.9), 0.33, 0.52, 0.72), place(recolor(dash, FIRE, sat=(0.15, 0.4)), 0.68, 0.46, 0.80))
    # --- Demain-9 : les talons et l'horloge
    echo, tempo, land, clock, combo = v3("forge_demain_9_echo"), v3("forge_demain_9_tempo"), v3("forge_demain_9_appui"), v3("icon_demain_9_skill"), v3("icon_demain_9_ult")
    out["mut_deuxieme_passage"] = stack(place(gray(echo, 0.9), 0.42, 0.34, 0.80, -14, alpha=0.7), place(echo, 0.55, 0.62, 0.98))
    still = clock.copy()
    cut = smooth(x * 0.75 - y * 0.66, -0.01, 0.01)[..., None]
    still[..., :3] = still[..., :3] * cut + gray(clock, 1.05)[..., :3] * (1 - cut)
    out["mut_point_mort"] = add_light(place(still, size=1.0), seam(0.75, -0.66, 0.0, (0.35, 0.10, 0.70), 21, 0.009, 0.46))
    out["mut_couloir"] = stack(place(land, 0.24, 0.30, 0.44, alpha=0.8), place(recolor(dash, RIFT, sat=(0.15, 0.4)), 0.44, 0.47, 0.78, 38, alpha=0.95), place(land, 0.66, 0.64, 0.80))
    out["mut_paradoxe"] = stack(place(combo, size=0.70, alpha=0.75), place(echo, 0.32, 0.40, 0.66, 18), place(echo, 0.68, 0.62, 0.66, 198))
    out["mut_avance_rapide"] = stack(place(clock, 0.28, 0.5, 0.58, alpha=0.35), place(clock, 0.40, 0.5, 0.68, alpha=0.6), place(clock, 0.60, 0.5, 0.84))
    out["mut_temps_mort"] = stack(place(land, 0.5, 0.80, 1.10, squash=0.42), place(gray(tempo, 0.95), 0.5, 0.42, 0.84))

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


def cards():
    f = {n: load(f"cards/emblem_{n}.png") for n in ("puissance", "cadence", "vitalite", "armure", "canalisation", "recharge")}
    x, y, r, ang = polar()
    blade = load("v3/forge_mut_tranchant.png")
    out = {}
    swords = stack(*[place(load("../../unreal/BestSlayer/Data/forge/enchant_fil_astre.png"), 0.5 + 0.27 * np.sin(np.deg2rad(t)), 0.5 - 0.27 * np.cos(np.deg2rad(t)), 0.42, t - 42) for t in range(0, 360, 45)])
    out["cadence_de_guerre"] = stack(swords, place(f["cadence"], size=0.64))
    out["faim_rouge"] = weld(f["puissance"], f["vitalite"], (0.8, 0.12, 0.02), 31)
    out["poing_de_plomb"] = stack(place(f["armure"], 0.38, 0.36, 0.80), place(f["puissance"], 0.60, 0.62, 0.78))
    ring = f["canalisation"].copy()
    out["brise_sceau"] = stack(side(place(ring, 0.44, 0.52, 0.95, -6), -0.72, -0.69, 0.02), side(place(ring, 0.57, 0.48, 0.95, 6), 0.72, 0.69, 0.02), place(blade, 0.5, 0.5, 0.98, 0))
    out["lame_pressee"] = stack(place(f["recharge"], 0.44, 0.54, 0.86), place(load("../../unreal/BestSlayer/Data/forge/enchant_fil_astre.png"), 0.60, 0.44, 0.92))
    out["coeur_battant"] = stack(place(f["cadence"], size=1.0), place(f["vitalite"], size=0.60))
    out["grele_d_acier"] = stack(place(f["armure"], 0.30, 0.26, 0.42, -18, alpha=0.65), place(f["armure"], 0.68, 0.36, 0.54, 14, alpha=0.88), place(f["armure"], 0.46, 0.66, 0.72, -4))
    hot = recolor(f["canalisation"], FIRE, sat=(0.15, 0.38))
    out["surchauffe"] = stack(place(hot, size=1.0), place(recolor(f["cadence"], FIRE, sat=(0.3, 0.5)), 0.44, 0.56, 0.52))
    fan = stack(*[place(load("../../unreal/BestSlayer/Data/forge/enchant_fil_astre.png"), 0.42 + 0.22 * np.sin(np.deg2rad(t)), 0.62 - 0.22 * np.cos(np.deg2rad(t)), 0.70, t - 42) for t in (12, 45, 78)])
    out["courant_d_air"] = stack(place(load("v3/icon_dash.png"), 0.42, 0.66, 0.92, -10, alpha=0.85), fan)
    out["cuirasse_vive"] = stack(place(f["armure"], size=1.0), place(recolor(f["vitalite"], ((0.0, 0.12, 0.08), (0.10, 0.80, 0.52), (0.88, 1.0, 0.94)), sat=(0.25, 0.5)), 0.44, 0.46, 0.44))
    gauge = f["recharge"]
    out["boucle_courte"] = stack(place(gauge, size=1.0), place(f["canalisation"], 0.5, 0.5, 0.60, 90))
    # Deux cartes maudites ou uniques en leur genre, qui portaient toutes les deux le poing de la famille Puissance
    core = load("v3/forge_severe_braise.png")
    left, right = side(f["vitalite"], -1, 0.28, 0.0), side(f["vitalite"], 1, -0.28, 0.0)
    out["coeur_reacteur_maudit"] = add_light(stack(place(core, 0.5, 0.5, 0.92), place(left, 0.42, 0.52, 0.96, -9), place(right, 0.58, 0.48, 0.96, 9)), seam(1, -0.28, 0.0, (0.95, 0.30, 0.05), 77, 0.020, 0.40))
    out["oeil_chasseur"] = stack(place(load("../../unreal/BestSlayer/Data/forge/enchant_oeil_faille.png"), 0.47, 0.53, 0.98), place(load("../../unreal/BestSlayer/Data/forge/enchant_fil_astre.png"), 0.62, 0.36, 0.60))
    out["egide_renversee"] = stack(place(f["canalisation"], 0.60, 0.42, 0.94), place(f["armure"], 0.40, 0.60, 0.72, flip=True))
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
    for name, im in cards().items():
        made.append(os.path.join(DATA, "cards", f"emblem_{name}.png"))
        save(im, made[-1], 320)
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
