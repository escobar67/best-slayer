"""Épave du Convoi Écrasé (GDD Événements aléatoires, R2) : remplace les cubes de `event_director.convoy_visual()`
(audit visuel 2026-12-03, lot 7 : « les caisses du convoi sont des cubes »).

Chariot de ferraille et de bois couché sur un essieu cassé, ridelles arrachées, roues cerclées de fer (une tombée),
caisses en planches à cornières de fer (une éventrée, son couvercle à terre), tonneau cerclé, bâche déchirée, corde.
Même atelier que les boss (formes, texture peinte, cartes rugosité/métal et normale de `pbr_bake.py`) : grandes
surfaces désaturées (bois gris-brun, fer sombre, rouille), aucune couleur réservée (l'or reste à la colonne de
récompense posée par le jeu).

Usage :  python3 tools/blender/convoy_wreck.py [--preview]   (module `bpy` : python3 -m pip install bpy)
Sortie : assets/models/props/prp_convoi_epave.glb, à l'échelle réelle (mètres).
Repères Godot : origine au sol, au centre du chariot ; le timon pointe vers +Z (Blender -Y), sens de la route du
convoi (`event_director._setup_convoy_route` tourne le convoi vers sa destination). Emprise ≈ 3,6 × 4,2 m, comme les
anciennes primitives : la zone d'interaction (`events.json > convoi_ecrase`) ne change pas.
"""
import math
import os
import random
import sys

import bpy

sys.path.insert(0, os.path.dirname(__file__))
import boss_forge as forge  # noqa: E402
import build_enemies as be  # noqa: E402
from boss_forge import band, bolt, cable, loft  # noqa: E402
from build_enemies import between, box, cyl, rag  # noqa: E402

OUT = os.path.join(be.ROOT, "assets", "models", "props")

# Bois gris-brun délavé, bois sombre des montants, toile de bâche : désaturés (art bible, couleurs réservées)
be.KINDS.update({
    "wood": ((0.36, 0.30, 0.24), 0.0, 0.5),
    "wood_dark": ((0.22, 0.18, 0.15), 0.0, 0.5),
    "canvas": ((0.29, 0.27, 0.23), 0.0, 0.1),
})


class Wreck(forge.Boss):
    prefix = "prp"
    tex = 2048
    max_tris = 14000


def wheel(B, loc, rot, broken=False, seed=0):
    """Roue de chariot : bandage de fer, jante de bois, moyeu, 10 rayons (axe X avant rotation)."""
    keep = B.xf
    m = be.mtx(loc, rot)
    B.xf = m if keep is None else keep @ m
    be.torus(B, 0.46, 0.035, (0, 0, 0), "iron_dark", "root", rot=(0, 90, 0), U=18, V=4, flat=1.6)
    be.torus(B, 0.41, 0.045, (0, 0, 0), "wood_dark", "root", rot=(0, 90, 0), U=18, V=4, flat=1.2)
    cyl(B, 0.10, 0.22, (0, 0, 0), "wood_dark", "root", rot=(0, 90, 0), sides=10)
    band(B, (0, 0, 0), 0.105, 0.105, 0.04, "iron", "root", axis="x", sides=10)
    rnd = random.Random(seed)
    for i in range(10):
        if broken and i in (2, 3):
            continue
        a = math.radians(i * 36 + rnd.uniform(-2, 2))
        between(B, (0, math.cos(a) * 0.09, math.sin(a) * 0.09), (0, math.cos(a) * 0.38, math.sin(a) * 0.38), 0.022,
                "wood", "root", sides=5, flat=(1.0, 0.7), bevel=0.0)
    if broken:   # moignon d'un rayon cassé
        a = math.radians(2 * 36)
        between(B, (0, math.cos(a) * 0.09, math.sin(a) * 0.09), (0, math.cos(a) * 0.2, math.sin(a) * 0.22), 0.022,
                "wood", "root", sides=6)
    B.xf = keep


def crate(B, size, loc, rot, seed=0, open_top=False):
    """Caisse en planches : âme en planches, tasseaux sur les arêtes, cornières de fer aux coins, écharpe en diagonale."""
    sx, sy, sz = size
    keep = B.xf
    m = be.mtx(loc, rot)
    B.xf = m if keep is None else keep @ m
    rnd = random.Random(seed)
    t = 0.05   # épaisseur des tasseaux
    planks = 4
    # Planches des quatre côtés (petits jours entre elles), fond, couvercle sauf si éventrée
    for side in (-1, 1):
        for i in range(planks):
            z = -sz / 2 + (i + 0.5) * sz / planks
            box(B, (sx - 2 * t, 0.03, sz / planks - 0.012), (0, side * (sy / 2 - 0.02), z), "wood", "root",
                rot=(rnd.uniform(-1, 1), 0, 0), bevel=0.0)
            box(B, (0.03, sy - 2 * t, sz / planks - 0.012), (side * (sx / 2 - 0.02), 0, z), "wood", "root",
                rot=(0, rnd.uniform(-1, 1), 0), bevel=0.0)
    box(B, (sx - 0.02, sy - 0.02, 0.03), (0, 0, -sz / 2 + 0.015), "wood_dark", "root", bevel=0.0)
    if not open_top:
        for i in range(planks):
            y = -sy / 2 + (i + 0.5) * sy / planks
            box(B, (sx - 0.02, sy / planks - 0.012, 0.03), (0, y, sz / 2 - 0.015), "wood", "root", bevel=0.0)
    # Tasseaux des 12 arêtes
    for a in (-1, 1):
        for b in (-1, 1):
            box(B, (t, t, sz), (a * (sx / 2 - t / 2), b * (sy / 2 - t / 2), 0), "wood_dark", "root", bevel=0.008)
            box(B, (sx, t, t), (0, a * (sy / 2 - t / 2), b * (sz / 2 - t / 2)), "wood_dark", "root", bevel=0.008)
            box(B, (t, sy, t), (a * (sx / 2 - t / 2), 0, b * (sz / 2 - t / 2)), "wood_dark", "root", bevel=0.008)
    # Écharpe en diagonale sur les deux grandes faces
    for side in (-1, 1):
        ang = math.degrees(math.atan2(sz - 2 * t, sx - 2 * t))
        box(B, (math.hypot(sx, sz) - 3 * t, 0.035, t * 0.9), (0, side * (sy / 2 + 0.005), 0), "wood_dark", "root",
            rot=(0, -ang * side, 0), bevel=0.006)
    # Cornières de fer aux 8 coins, avec un rivet
    c = 0.11
    for a in (-1, 1):
        for b in (-1, 1):
            for z in (-1, 1):
                p = (a * (sx / 2 + 0.006), b * (sy / 2 + 0.006), z * (sz / 2 - c / 2 + 0.006))
                box(B, (0.012, c, c), (p[0], b * (sy / 2 - c / 2 + 0.006), p[2]), "iron_dark", "root", bevel=0.0)
                box(B, (c, 0.012, c), (a * (sx / 2 - c / 2 + 0.006), p[1], p[2]), "iron_dark", "root", bevel=0.0)
                bolt(B, (p[0] + a * 0.006, b * (sy / 2 - c / 2), p[2]), 0.012, "steel", "root", axis="x", sides=5)
    B.xf = keep


def barrel(B, loc, rot):
    """Tonneau couché : douelles bombées, trois cercles de fer."""
    keep = B.xf
    m = be.mtx(loc, rot)
    B.xf = m if keep is None else keep @ m
    loft(B, [(0, 0, -0.42), (0, 0, -0.2), (0, 0, 0.0), (0, 0, 0.2), (0, 0, 0.42)], [0.25, 0.30, 0.31, 0.30, 0.25],
         "wood", "root", sides=16, res=2)
    for z, r in ((-0.33, 0.28), (0.0, 0.315), (0.33, 0.28)):
        band(B, (0, 0, z), r, r, 0.04, "iron", "root", sides=16)
    cyl(B, 0.235, 0.02, (0, 0, 0.42), "wood_dark", "root", sides=16)
    B.xf = keep


def build():
    B = Wreck("convoi_epave", (1.0, 0.6, 0.2))
    rnd = random.Random(11)
    # --- Chariot : roulé de 9° sur le flanc (essieu avant droit cassé), nez piqué vers le sol
    B.xf = be.mtx((0, 0, 0.0), (3.0, -9.0, 0))
    for sx in (-1, 1):   # longerons de fer
        box(B, (0.12, 3.1, 0.16), (0.78 * sx, 0, 0.48), "iron_dark", "root", bevel=0.012)
    for y in (-1.25, -0.4, 0.45, 1.3):   # traverses
        box(B, (1.66, 0.12, 0.10), (0, y, 0.43), "iron", "root", bevel=0.01)
    deck_x = [-0.70, -0.465, -0.23, 0.005, 0.24, 0.475, 0.71]
    for i, x in enumerate(deck_x):   # plancher : une planche arrachée, une autre cassée court
        if i == 4:
            continue
        length = 3.0 if i != 2 else 1.9
        y = 0.0 if i != 2 else -0.55
        box(B, (0.22, length, 0.05), (x, y, 0.585), "wood", "root", rot=(0, rnd.uniform(-1.5, 1.5), 0), bevel=0.008)
    for sx in (-1, 1):   # ridelles : montants et deux lisses ; côté droit à moitié arraché
        for k, y in enumerate((-1.45, -0.72, 0.0, 0.72, 1.45)):
            if sx > 0 and k in (2, 3):
                continue
            box(B, (0.08, 0.08, 0.62), (0.84 * sx, y, 0.88), "wood_dark", "root", bevel=0.01)
            box(B, (0.02, 0.10, 0.10), (0.885 * sx, y, 0.62), "iron_dark", "root", bevel=0.004)
        for z in (0.80, 1.08):
            if sx > 0 and z > 1.0:
                box(B, (0.05, 1.2, 0.16), (0.86 * sx, -0.95, z), "wood", "root", bevel=0.008)
                continue
            box(B, (0.05, 3.0, 0.16), (0.86 * sx, 0, z), "wood", "root", bevel=0.008)
    # essieux et timon
    between(B, (-0.95, 1.0, 0.36), (0.95, 1.0, 0.36), 0.045, "iron_dark", "root", sides=8)
    between(B, (-0.95, -1.0, 0.36), (0.30, -1.0, 0.33), 0.045, "iron_dark", "root", sides=8)
    between(B, (0, -1.55, 0.42), (0.10, -2.55, 0.20), 0.06, "wood_dark", "root", sides=8, flat=(1.0, 0.8))
    between(B, (-0.25, -1.55, 0.42), (0.0, -2.1, 0.25), 0.03, "iron", "root", sides=6)
    between(B, (0.25, -1.55, 0.42), (0.04, -2.1, 0.25), 0.03, "iron", "root", sides=6)
    # chargement resté sur le plateau : deux caisses et la bâche par-dessus
    crate(B, (0.62, 0.62, 0.56), (0.15, 0.55, 0.89), (0, 0, 12), seed=1)
    crate(B, (0.56, 0.56, 0.50), (-0.35, -0.55, 0.86), (0, 0, -20), seed=2)
    rag(B, 1.5, 0.75, (0.0, 0.25, 1.24), "canvas", "root", rot=(78, 0, 8), teeth=5, curl=0.18, thick=0.012, seed=3,
        rows=4)
    cable(B, (-0.84, 0.9, 1.12), (0.3, 0.75, 1.20), 0.018, "rope", "root", sag=0.08)
    B.xf = None
    # --- Roues : trois en place (la quatrième s'est détachée et gît à plat)
    wheel(B, (-1.0, 1.0, 0.50), (0, 0, 0), seed=1)
    wheel(B, (1.0, 1.0, 0.50), (0, 0, 0), seed=2)
    wheel(B, (-1.0, -1.0, 0.50), (0, 0, 0), seed=3, broken=True)
    wheel(B, (1.55, -1.55, 0.09), (0, 90, 25), seed=4)
    # --- Débris au sol : caisses renversées, une éventrée et son couvercle, tonneau couché
    crate(B, (0.55, 0.55, 0.5), (-1.75, 0.35, 0.25), (0, 0, 35), seed=5)
    crate(B, (0.48, 0.48, 0.44), (1.30, 1.90, 0.20), (0, -14, -8), seed=6, open_top=True)
    box(B, (0.48, 0.48, 0.03), (1.75, 1.45, 0.03), "wood", "root", rot=(4, 0, 30), bevel=0.006)
    crate(B, (0.42, 0.42, 0.38), (-1.40, -1.65, 0.19), (0, 0, 50), seed=7)
    barrel(B, (-1.55, 1.55, 0.31), (90, 0, 70))
    return B


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = be.FPS
    B = build()
    rig = be.make_rig([("root", (0, 0, 0), None)])
    if "--preview" in sys.argv:
        forge.preview(B, rig, {}, ["face@"])
    else:
        be.finish(B, rig, {}, os.path.join(OUT, "prp_convoi_epave.glb"))


if __name__ == "__main__":
    main()
