"""Accessoires des attaques de boss (refonte 2026-11-18) : grappin, œuf-cuve, cube de ferraille, scie, poids.

Usage :  python3 tools/blender/boss_props.py [hook|egg|cube|saw|weight ...]
Sortie : assets/models/bosses/props/bos_prop_<nom>.glb, à l'échelle réelle (mètres), chargés par les scripts des boss
via `bosses.json > <boss> > props` (repli sur une primitive si le fichier manque).
Repères Godot visés : le grappin pointe vers -Z (donc +Y ici), origine à l'anneau ; œuf et cube posés au sol ;
scie debout, axe de rotation X, origine au centre ; poids centré.
"""
import math
import os
import sys

import bpy

sys.path.insert(0, os.path.dirname(__file__))
import boss_forge as forge  # noqa: E402
import build_enemies as be  # noqa: E402
from boss_forge import (band, bolt, box, cable, cyl, gear, loft, pipe, rbox, rivet_line, rivet_ring, rock, sphere,
                        stripes, teeth_row, torus)  # noqa: E402

OUT = os.path.join(forge.OUT_DIR, "props")


class Prop(forge.Boss):
    prefix = "bos_prop"
    tex = 512
    max_tris = 4000


def hook():
    B = Prop("hook", (1.0, 0.2, 0.07))
    torus(B, 0.16, 0.05, (0, 0, 0), "steel", "root", rot=(0, 90, 0), U=12, V=6)
    cyl(B, 0.11, 0.16, (0, 0.20, 0), "plate_dark", "root", rot=(90, 0, 0), sides=8)
    loft(B, [(0, 0.26, 0), (0, 0.62, 0), (0, 0.92, -0.06), (0, 1.14, -0.26), (0, 1.02, -0.52), (0, 0.80, -0.50)],
         [0.085, 0.095, 0.10, 0.09, 0.065, 0.015], "steel", "root", res=3, sides=8, up=(1, 0, 0))
    band(B, (0, 0.40, 0), 0.115, 0.115, 0.06, "brass", "root", axis="y", sides=8)
    return B


def egg():
    B = Prop("egg", (0.55, 1.0, 0.16))
    loft(B, [(0, 0, 0.10), (0, 0, 0.36), (0, 0, 0.86), (0, 0, 1.22), (0, 0, 1.30)], [0.30, 0.52, 0.46, 0.20, 0.05],
         "copper", "root", sides=14, res=3)
    band(B, (0, 0, 0.42), 0.535, 0.535, 0.06, "brass", "root", sides=14)
    band(B, (0, 0, 0.92), 0.445, 0.445, 0.05, "brass", "root", sides=14)
    cyl(B, 0.20, 0.05, (0, -0.47, 0.66), "glow", "root", rot=(80, 0, 0), sides=12, bevel=0.0)
    torus(B, 0.21, 0.035, (0, -0.475, 0.66), "brass", "root", rot=(80, 0, 0), U=12, V=5)
    for a in (30, 150, 270):
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        loft(B, [(ca * 0.26, sa * 0.26, 0.16), (ca * 0.42, sa * 0.42, 0.0)], [0.06, 0.045], "plate_dark", "root", sides=6)
    pipe(B, [(0.30, 0.20, 1.0), (0.42, 0.28, 0.80), (0.40, 0.26, 0.56)], 0.04, "plate_dark", "root", flange="brass")
    return B


def cube():
    B = Prop("cube", (1.0, 0.5, 0.1))
    rbox(B, (2.0, 2.0, 2.0), (0, 0, 1.0), "plate_dark", "root", power=9, sides=20)
    for sx in (-1, 1):   # sangles de compactage
        band(B, (0.55 * sx, 0, 1.0), 1.03, 1.03, 0.16, "plate_light", "root", axis="x", sides=20, power=9)
    stripes(B, (0, -1.012, 1.45), 1.5, 0.34, "hazard_y", "root", count=5)
    gear(B, 0.42, 10, 0.10, (-0.45, -1.0, 0.62), "brass", "root", rot=(90, 0, 0), hole=0.12)
    gear(B, 0.30, 8, 0.10, (1.0, 0.35, 1.30), "steel", "root", rot=(0, 90, 0), hole=0.08)
    pipe(B, [(0.2, -1.02, 0.30), (0.75, -1.06, 0.55), (0.90, -1.02, 1.05)], 0.07, "copper", "root", flange="brass")
    pipe(B, [(-1.02, -0.5, 1.6), (-1.07, 0.1, 1.4), (-1.02, 0.6, 1.7)], 0.06, "copper", "root", flange="brass")
    rbox(B, (0.7, 0.5, 0.12), (0.3, 0.2, 2.02), "plate", "root", rot=(0, 0, 25), power=6)
    rbox(B, (0.5, 0.6, 0.10), (-0.45, -0.3, 2.02), "bronze", "root", rot=(0, 0, -15), power=6)
    rivet_ring(B, (0.45, 1.01, 1.0), 0.5, 8, "steel", "root", axis="y", r=0.05, front=1.0)
    teeth_row(B, [(-0.6 + i * 0.4, 0.2 + 0.1 * (i % 2), 2.05) for i in range(4)], (0.1, 0, 1), 0.26, "steel", "root",
              jitter=0.4, seed=3)
    return B


def saw():
    B = Prop("saw", (1.0, 0.5, 0.1))
    gear(B, 1.2, 22, 0.10, (0, 0, 0), "steel", "root", rot=(0, 90, 0), depth=0.14)
    for sx in (-1, 1):
        cyl(B, 0.80, 0.05, (0.07 * sx, 0, 0), "plate_dark", "root", rot=(0, 90, 0), sides=20)
        cyl(B, 0.28, 0.10, (0.11 * sx, 0, 0), "brass", "root", rot=(0, 90, 0), sides=10)
        rivet_ring(B, (0.10 * sx, 0, 0), 0.62, 8, "brass", "root", axis="x", r=0.05, front=float(sx))
    cyl(B, 0.99, 0.03, (0, 0, 0), "glow", "root", rot=(0, 90, 0), sides=24, bevel=0.0)
    return B


def weight():
    B = Prop("weight", (0.64, 0.36, 1.0))
    rock(B, 1.05, (0, 0, 0), "root", seed=7, detail=2, rough=0.26)
    for a, tilt in ((0, 20), (60, -35), (120, 50)):
        m = be.mtx((0, 0, 0), (tilt, 0, a))
        B.xf = m
        torus(B, 1.07, 0.035, (0, 0, 0), "gold", "root", U=22, V=4)
    B.xf = None
    cyl(B, 0.20, 0.22, (0, 0, 1.10), "plate_dark", "root", sides=8)
    torus(B, 0.17, 0.045, (0, 0, 1.30), "steel", "root", rot=(90, 0, 0), U=10, V=5)
    for i, (x, y, z) in enumerate(((0.75, -0.55, 0.30), (-0.60, -0.70, -0.30), (0.10, -0.95, 0.45), (-0.85, 0.30, 0.45))):
        sphere(B, 0.10 + 0.03 * (i % 2), (x, y, z), "glow", "root", u=6, v=4)
    return B


# ------------------------------------------------------------ morceaux du Grand Recycleur (apparition R1, 2026-12-11)
# Épaves posées à plat dans l'arène : on monte dessus (dessus plat, ≤ 1 m), on y projette les ennemis. Mêmes matières
# que le Recycleur (acier sombre, plaques ambre, laiton). Origine au sol, au centre ; taille réelle en mètres.
RO = (1.0, 0.45, 0.12)


def scrap_four():
    """Cœur du four : caisson trapu 2,2 × 2,2 × 1,0 m, grille de foyer qui rougeoie faiblement."""
    B = Prop("scrap_four", RO)
    rbox(B, (2.2, 2.2, 0.86), (0, 0, 0.43), "plate_dark", "root", power=7, sides=20, taper=0.94)
    band(B, (0, 0, 0.30), 1.13, 1.13, 0.10, "hazard_y", "root", sides=20, power=7)
    band(B, (0, 0, 0.74), 1.06, 1.06, 0.07, "brass", "root", sides=20, power=7)
    rbox(B, (1.3, 1.3, 0.10), (0, 0, 0.90), "plate", "root", power=8)   # couvercle plat : on y monte
    rbox(B, (0.9, 0.06, 0.42), (0, -1.08, 0.44), "soot", "root", power=6)
    cyl(B, 0.34, 0.04, (0, -1.11, 0.44), "glow", "root", rot=(90, 0, 0), sides=16, bevel=0.0)
    for i in range(5):
        box(B, (0.84, 0.05, 0.035), (0, -1.13, 0.28 + i * 0.08), "steel", "root", bevel=0.006)
    for sx in (-1, 1):
        pipe(B, [(0.85 * sx, 0.6, 0.86), (0.95 * sx, 0.75, 1.0), (1.05 * sx, 0.95, 0.85)], 0.07, "copper", "root",
             flange="brass")
        rivet_line(B, (1.11 * sx, -0.8, 0.55), (1.11 * sx, 0.8, 0.55), 7, (sx, 0, 0), "steel", "root", r=0.03)
    gear(B, 0.40, 10, 0.08, (0.55, 0.45, 0.97), "steel", "root", hole=0.10)
    stripes(B, (0.5, 1.12, 0.52), 0.9, 0.22, "hazard_y", "root", count=4, normal=(0, 1, 0))
    return B


def scrap_jaw():
    """Mâchoire arrachée : poutre dentée 3,0 × 1,6 × 0,8 m, couchée."""
    B = Prop("scrap_jaw", RO)
    rbox(B, (3.0, 1.2, 0.62), (0, 0.15, 0.31), "plate_dark", "root", power=6, sides=18)
    rbox(B, (2.8, 0.30, 0.74), (0, -0.55, 0.37), "hazard", "root", power=6)
    stripes(B, (0, -0.71, 0.42), 2.5, 0.24, "hazard_y", "root", count=8)
    teeth_row(B, [(-1.25 + i * 0.36, -0.62, 0.74) for i in range(8)], (0, -0.15, 1), 0.30, "steel", "root",
              jitter=0.35, seed=11)
    for sx in (-1, 1):
        cyl(B, 0.26, 0.20, (1.42 * sx, 0.35, 0.34), "steel", "root", rot=(0, 90, 0), sides=14)
        bolt(B, (1.55 * sx, 0.35, 0.34), 0.10, "brass", "root", depth=0.06)
    rbox(B, (2.2, 0.9, 0.10), (0, 0.25, 0.66), "plate", "root", power=8)
    rivet_line(B, (-1.3, 0.72, 0.45), (1.3, 0.72, 0.45), 10, (0, 1, 0), "steel", "root", r=0.03)
    cable(B, (-0.9, 0.7, 0.6), (-0.4, 1.0, 0.05), 0.04, "rubber", "root")
    return B


def scrap_claw():
    """Griffe de grue : avant-bras et trois doigts crochus, 2,4 × 1,2 × 0,7 m, couchée."""
    B = Prop("scrap_claw", RO)
    loft(B, [(-1.15, 0, 0.30), (-0.4, 0, 0.32), (0.25, 0, 0.32)], [(0.30, 0.26), (0.34, 0.30), (0.30, 0.28)],
         "plate_dark", "root", sides=14, power=4, up=(0, 0, 1))
    band(B, (-0.55, 0, 0.32), 0.10, 0.36, 0.08, "hazard_y", "root", axis="x", sides=14, power=4)
    cyl(B, 0.30, 0.50, (0.40, 0, 0.32), "brass", "root", rot=(90, 0, 0), sides=16)
    for i, a in enumerate((-35, 0, 35)):
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        loft(B, [(0.55, sa * 0.2, 0.30), (0.55 + ca * 0.45, sa * 0.42, 0.26), (0.62 + ca * 0.75, sa * 0.55, 0.12),
                 (0.50 + ca * 0.85, sa * 0.52, 0.04)], [0.12, 0.10, 0.07, 0.02], "steel", "root", sides=8, res=2,
             up=(0, 0, 1))
    pipe(B, [(-1.0, 0.22, 0.55), (-0.5, 0.30, 0.62), (0.1, 0.24, 0.55)], 0.05, "copper", "root", flange="brass")
    rbox(B, (1.0, 0.45, 0.08), (-0.55, 0, 0.64), "plate", "root", power=8)
    return B


def scrap_roller():
    """Rouleau à scies : tambour 2,6 m de long, quatre lames ébréchées, berceau d'acier ; 0,9 m de haut."""
    B = Prop("scrap_roller", RO)
    rbox(B, (2.6, 0.9, 0.22), (0, 0, 0.11), "plate_dark", "root", power=6)
    cyl(B, 0.32, 2.2, (0, 0, 0.48), "plate", "root", rot=(0, 90, 0), sides=18)
    for x in (-0.75, -0.25, 0.25, 0.75):
        gear(B, 0.44, 14, 0.06, (x, 0, 0.48), "steel", "root", rot=(0, 90, 0), depth=0.18)
    for sx in (-1, 1):
        rbox(B, (0.18, 0.86, 0.66), (1.20 * sx, 0, 0.36), "hazard", "root", power=6)
        cyl(B, 0.14, 0.22, (1.22 * sx, 0, 0.48), "brass", "root", rot=(0, 90, 0), sides=10)
    stripes(B, (0, -0.451, 0.12), 2.2, 0.12, "hazard_y", "root", count=9)
    return B


SCRAPS = {"scrap_four": scrap_four, "scrap_jaw": scrap_jaw, "scrap_claw": scrap_claw, "scrap_roller": scrap_roller}


PROPS = {"hook": hook, "egg": egg, "cube": cube, "saw": saw, "weight": weight, **SCRAPS}


def main():
    names = [a for a in sys.argv[1:] if a in PROPS] or list(PROPS)
    os.makedirs(OUT, exist_ok=True)
    for name in names:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.render.fps = be.FPS
        B = PROPS[name]()
        rig = be.make_rig([("root", (0, 0, 0), None)])
        if "--preview" in sys.argv:
            forge.preview(B, rig, {}, ["face@"])
        else:
            be.finish(B, rig, {}, os.path.join(OUT, "bos_prop_%s.glb" % name))


if __name__ == "__main__":
    main()
