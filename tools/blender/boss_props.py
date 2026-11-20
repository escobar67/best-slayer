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
from boss_forge import band, bolt, cyl, gear, loft, pipe, rbox, rivet_ring, rock, sphere, stripes, teeth_row, torus  # noqa: E402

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


PROPS = {"hook": hook, "egg": egg, "cube": cube, "saw": saw, "weight": weight}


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
