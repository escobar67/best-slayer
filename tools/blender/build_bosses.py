"""Construit les quatre boss en modèles 3D riggés et animés (modèles des boss, 2026-11-18).

Usage :  python3 tools/blender/build_bosses.py [contremaitre|mere_crachat|astrarique|grand_recycleur ...]
         --preview [clip:t ...] : pas de cuisson ni d'export, rend des aperçus dans /tmp/boss_preview/ (repos + poses)
         (module `bpy` de Blender 5.3 : python3 -m pip install --break-system-packages bpy)
Sortie : assets/models/bosses/bos_<id>_rig.glb (+ texture peinte 2048 à côté, extraite par Godot à l'import)

Même procédé que les ennemis (tools/blender/build_enemies.py, dont ce script réutilise les fonctions) : pièces dures
biseautées, une pièce = un os (rig rigide), texture peinte cuite depuis des matières procédurales, un matériau émissif
« lueur » à la couleur sémantique du boss, animations écrites à la main. Références : design/art/concepts/bos_*.png
(Contremaître, Mère-Crachat, Astrarique) ; le Grand Recycleur suit la description du GDD Boss scriptés et l'ancien
boss en primitives (cuve à mâchoire sur chenilles, bras de presse, trémie).

Les boss sont modélisés à l'échelle d'un ennemi (2 m environ) et agrandis en jeu par `bosses.json` > `model.scale` :
le grain de la texture et les biseaux restent épais, lisibles depuis la caméra de jeu.

Clips (lus par src/gameplay/bosses/boss_model.gd) : idle, move, intro, hit, stunned, phase, death, puis par attaque
`windup_<attaque>` (étiré sur la durée de préparation) et `attack_<attaque>`.
Conventions de pose : voir build_enemies.py (rx > 0 penche vers l'avant un os qui monte, ry lacet, rz roulis).
"""
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(__file__))
import build_enemies as be  # noqa: E402
from build_enemies import between, box, cyl, mtx, plate_between, prism, rag, rivets, sphere, torus, tube  # noqa: E402,F401

OUT_DIR = os.path.join(be.ROOT, "assets", "models", "bosses")
PREVIEW_DIR = "/tmp/boss_preview"

# Matières en plus de celles des ennemis : [couleur sRGB, rouille, usure d'arête]
be.KINDS.update({
    "plate": ((0.25, 0.245, 0.26), 0.22, 0.9),
    "plate_dark": ((0.15, 0.145, 0.155), 0.20, 0.8),
    "helmet": ((0.74, 0.68, 0.52), 0.12, 0.5),
    "hazard_y": ((0.66, 0.52, 0.18), 0.30, 0.7),
    "brass": ((0.47, 0.36, 0.18), 0.28, 1.1),
    "stone": ((0.76, 0.72, 0.64), 0.0, 0.35),
    "stone_dark": ((0.40, 0.38, 0.40), 0.0, 0.5),
    "gold": ((0.80, 0.61, 0.24), 0.0, 1.0),
    "asteroid": ((0.15, 0.14, 0.17), 0.0, 0.7),
    "mask": ((0.74, 0.73, 0.72), 0.0, 0.2),
    "rubber": ((0.11, 0.11, 0.12), 0.10, 0.5),
    "soot": ((0.09, 0.08, 0.08), 0.0, 0.2),
    "cloth_violet": ((0.30, 0.16, 0.42), 0.0, 0.1),
    "glass": ((0.62, 0.74, 0.70), 0.0, 0.3),
})


class Boss(be.Builder):
    """Builder des boss : préfixe `bos`, texture 2048, budget 50 000 triangles, et une matrice courante `xf`
    appliquée à chaque pièce (groupes inclinés : épaulières, volets)."""
    prefix = "bos"
    tex = 2048
    max_tris = 50000
    # Éclat exporté du matériau « lueur » ; le niveau en jeu se règle dans bosses.json > model > glow, sans reconstruire.
    glow_strength = 1.0

    def __init__(self, boss_id, glow_color):
        super().__init__(boss_id, glow_color)
        self.xf = None

    def add_bm(self, bm, kind, bone, bevel=0.0, recalc=True, smooth=False):
        if self.xf is not None:
            import bmesh
            bmesh.ops.transform(bm, matrix=self.xf, verts=bm.verts)
        return super().add_bm(bm, kind, bone, bevel, recalc, smooth)


def grille(B, center, w, h, kind, bone, bars=5, depth=0.05):
    """Grille en façade (-Y) : fond sombre encastré et barreaux verticaux."""
    x, y, z = center
    box(B, (w, depth * 0.5, h), (x, y + depth * 0.2, z), "soot", bone, bevel=0.0)
    box(B, (w + 0.05, depth, 0.04), (x, y, z + h / 2 + 0.02), kind, bone, bevel=0.01)
    box(B, (w + 0.05, depth, 0.04), (x, y, z - h / 2 - 0.02), kind, bone, bevel=0.01)
    for i in range(bars):
        bx = x + (i - (bars - 1) / 2) * (w / bars)
        box(B, (w / bars * 0.45, depth, h), (bx, y - depth * 0.2, z), kind, bone, bevel=0.008)


def bolt(B, loc, r, kind, bone, axis="x", depth=None):
    rot = {"x": (0, 90, 0), "y": (90, 0, 0), "z": (0, 0, 0)}[axis]
    return cyl(B, r, depth or r * 0.8, loc, kind, bone, rot=rot, sides=8, bevel=r * 0.15)


# --- Le Contremaître : colosse de fer voûté, épaulières à grille, casque de chantier, masse à bande de danger --------

def stripe(B, center, w, h, kind, bone, slant=0.55, band=0.16, normal_y=-1.0):
    """Bande diagonale peinte à plat sur une face avant (-Y) ou arrière (+Y) : parallélogramme mince."""
    x, y, z = center
    pts = [(-w / 2, -h * slant / 2 - band / 2), (w / 2, h * slant / 2 - band / 2), (w / 2, h * slant / 2 + band / 2),
           (-w / 2, -h * slant / 2 + band / 2)]
    prism(B, pts, 0.012, kind, bone, mtx((x, y, z), (90, 0, 0 if normal_y < 0 else 180)), bevel=0.0)


def build_contremaitre():
    B = Boss("contremaitre", (1.0, 0.16, 0.08))
    P, D = "plate", "plate_dark"
    for s in (1, -1):
        L = "_L" if s > 0 else "_R"
        x = 0.44 * s
        # pied, orteils, tibia, genou, cuisse
        box(B, (0.46, 0.60, 0.21), (x, -0.06, 0.105), P, "shin" + L, bevel=0.04)
        box(B, (0.50, 0.30, 0.07), (x, 0.10, 0.035), D, "shin" + L, bevel=0.015)
        for i in (-1, 0, 1):
            box(B, (0.125, 0.16, 0.14), (x + 0.145 * i, -0.40, 0.08), D, "shin" + L, bevel=0.022)
        box(B, (0.34, 0.36, 0.32), (x, 0.03, 0.37), D, "shin" + L, bevel=0.035)
        box(B, (0.41, 0.09, 0.38), (x, -0.18, 0.41), P, "shin" + L, rot=(-8, 0, 0), bevel=0.025)
        box(B, (0.30, 0.05, 0.10), (x, -0.235, 0.33), "steel", "shin" + L, rot=(-8, 0, 0), bevel=0.012)
        rivets(B, [(x + 0.15 * i, -0.235, 0.54) for i in (-1, 1)], (0, -1, 0.1), D, "shin" + L, r=0.028)
        bolt(B, (x, 0.02, 0.60), 0.17, P, "shin" + L, depth=0.50)
        bolt(B, (x + 0.26 * s, 0.02, 0.60), 0.08, "bronze", "shin" + L, depth=0.05)
        box(B, (0.42, 0.44, 0.32), (0.42 * s, 0.03, 0.78), P, "thigh" + L, bevel=0.04)
        box(B, (0.34, 0.07, 0.26), (0.42 * s, -0.21, 0.79), "steel", "thigh" + L, bevel=0.022)
        box(B, (0.07, 0.36, 0.26), (0.65 * s, 0.03, 0.80), D, "thigh" + L, bevel=0.02)
    # bassin, ceinture, tablier, écharpe rouge sur la hanche gauche
    box(B, (0.98, 0.50, 0.24), (0, 0.03, 0.95), D, "hips", bevel=0.04)
    box(B, (1.04, 0.55, 0.09), (0, 0.03, 1.06), "leather", "hips", bevel=0.022)
    box(B, (0.18, 0.05, 0.13), (0, -0.26, 1.06), "bronze", "hips", bevel=0.016)
    for x in (-0.36, 0.36):
        box(B, (0.07, 0.04, 0.07), (x, -0.26, 1.06), "bronze", "hips", bevel=0.012)
    rag(B, 0.36, 0.52, (0, -0.275, 1.01), "cloth_tan", "sash", rot=(6, 0, 0), teeth=4, seed=4)
    rag(B, 0.42, 0.70, (0.36, -0.265, 1.02), "cloth_red", "sash", rot=(8, 0, 18), teeth=5, seed=1, curl=0.08)
    rag(B, 0.36, 0.60, (0.55, 0.02, 1.02), "cloth_red", "sash", rot=(0, 8, 88), teeth=4, seed=2)
    rag(B, 0.50, 0.56, (0.0, 0.30, 1.02), "cloth_red", "sash", rot=(-8, 0, 180), teeth=5, seed=3)
    # abdomen : tonneau de cylindres
    cyl(B, 0.31, 0.34, (0, 0.03, 1.22), "soot", "hips", sides=12, scale=(1.25, 0.9, 1))
    for i, z in enumerate((1.12, 1.22, 1.32)):
        cyl(B, 0.36, 0.078, (0, 0.03, z), P, "hips" if i < 2 else "chest", sides=14, scale=(1.25, 0.9, 1), bevel=0.016)
    # torse : caisse rivetée, plastron, chaudière et cheminées dans le dos
    box(B, (1.12, 0.66, 0.50), (0, 0.02, 1.60), P, "chest", bevel=0.05, taper=(0.92, 0.9))
    box(B, (0.70, 0.07, 0.38), (0, -0.32, 1.59), "steel", "chest", bevel=0.028)
    rivets(B, [(0.30 * a, -0.36, 1.59 + 0.14 * b) for a in (-1, 1) for b in (-1, 1)], (0, -1, 0), D, "chest", r=0.032)
    box(B, (0.26, 0.05, 0.10), (0, -0.365, 1.53), "soot", "chest", bevel=0.01)
    for s in (1, -1):
        box(B, (0.10, 0.50, 0.40), (0.52 * s, 0.02, 1.58), D, "chest", bevel=0.025)
        tube(B, [(0.30 * s, -0.33, 1.44), (0.44 * s, -0.40, 1.36), (0.50 * s, -0.30, 1.24), (0.42 * s, -0.18, 1.14)],
             0.03, D, "chest")
    box(B, (0.66, 0.22, 0.54), (0, 0.42, 1.56), D, "chest", bevel=0.045)
    grille(B, (0, 0.535, 1.56), 0.40, 0.24, "steel", "chest", bars=6, depth=-0.05)
    for s in (1, -1):
        cyl(B, 0.085, 0.50, (0.22 * s, 0.47, 1.98), D, "chest", sides=8)
        cyl(B, 0.105, 0.07, (0.22 * s, 0.47, 2.23), P, "chest", sides=8)
    box(B, (0.56, 0.48, 0.10), (0, -0.02, 1.88), D, "chest", bevel=0.03)
    # sifflet au bout d'une chaîne
    tube(B, [(-0.17, -0.24, 1.91), (-0.10, -0.39, 1.76), (0.02, -0.41, 1.66), (0.12, -0.39, 1.76), (0.18, -0.24, 1.91)],
         0.013, "bronze", "chest")
    cyl(B, 0.038, 0.12, (0.02, -0.415, 1.61), "brass", "chest", sides=8)
    # tête enfoncée entre les épaules, casque de chantier
    hz = 0.04
    box(B, (0.31, 0.30, 0.25), (0, -0.17, 1.93 + hz), D, "head", bevel=0.03)
    box(B, (0.27, 0.06, 0.11), (0, -0.325, 1.855 + hz), "steel", "head", bevel=0.012)
    for i in (-1, 0, 1):
        box(B, (0.038, 0.03, 0.08), (0.075 * i, -0.35, 1.855 + hz), "soot", "head", bevel=0.0)
    for s in (1, -1):
        box(B, (0.095, 0.03, 0.045), (0.08 * s, -0.325, 1.96 + hz), "glow", "head", rot=(0, 0, -10 * s), bevel=0.0)
    box(B, (0.33, 0.07, 0.055), (0, -0.32, 2.012 + hz), P, "head", rot=(16, 0, 0), bevel=0.012)
    sphere(B, 0.24, (0, -0.15, 2.03 + hz), "helmet", "head", scale=(1.0, 1.1, 0.86), cut=lambda c: c.z < 2.04 + hz)
    cyl(B, 0.29, 0.038, (0, -0.18, 2.05 + hz), "helmet", "head", sides=14, scale=(1.0, 1.16, 1), bevel=0.01)
    for y, z in ((-0.32, 2.155), (-0.15, 2.235), (0.02, 2.18)):
        box(B, (0.06, 0.18, 0.038), (0, y, z + hz), "helmet", "head", rot=(-28 * (y + 0.15) / 0.17, 0, 0), bevel=0.01)
    cyl(B, 0.045, 0.045, (0, -0.40, 2.12 + hz), "brass", "head", rot=(72, 0, 0), sides=8)
    # épaulières énormes à grille (plaques empilées), inclinées vers l'extérieur
    for s in (1, -1):
        L = "_L" if s > 0 else "_R"
        B.xf = mtx((0.92 * s, 0.0, 1.82), (0, 0, 0)) @ mtx(rot=(0, 13 * s, 0))
        box(B, (0.64, 0.70, 0.54), (0, 0, 0), P, "pauldron" + L, bevel=0.055, taper=(0.9, 0.92))
        box(B, (0.69, 0.75, 0.075), (0, 0, 0.29), D, "pauldron" + L, bevel=0.028)
        box(B, (0.50, 0.56, 0.06), (-0.03 * s, 0, 0.355), P, "pauldron" + L, bevel=0.02)
        box(B, (0.69, 0.75, 0.065), (0, 0, -0.27), D, "pauldron" + L, bevel=0.022)
        grille(B, (0, -0.355, 0.0), 0.40, 0.28, "steel", "pauldron" + L)
        grille(B, (0, 0.355, 0.0), 0.40, 0.28, "steel", "pauldron" + L, depth=-0.05)
        rivets(B, [(0.27 * a, -0.36, 0.20 * b) for a in (-1, 1) for b in (-1, 1)], (0, -1, 0), D, "pauldron" + L,
               r=0.03)
        box(B, (0.06, 0.46, 0.34), (0.33 * s, 0, 0), "steel", "pauldron" + L, bevel=0.018)
        rivets(B, [(0.37 * s, 0.17 * a, 0.12 * b) for a in (-1, 1) for b in (-1, 1)], (s, 0, 0), D, "pauldron" + L,
               r=0.026)
        B.xf = None
        # bras : boule d'épaule, bras blindé, coude, avant-bras massif tendu vers le manche, poing
        sh, el, wr = Vector((0.86 * s, 0.02, 1.54)), Vector((1.0 * s, -0.02, 1.08)), Vector((0.86 * s, -0.38, 0.72))
        sphere(B, 0.21, sh, D, "arm" + L, u=10, v=7)
        between(B, sh, el, 0.16, D, "arm" + L, sides=8)
        plate_between(B, sh + Vector((0.13 * s, 0, -0.10)), el + Vector((0.13 * s, 0, 0.06)), 0.30, 0.07, P, "arm" + L,
                      bevel=0.02, up=(s, 0, 0))
        bolt(B, el, 0.18, "steel", "forearm" + L, depth=0.40)
        plate_between(B, el + Vector((0, -0.04, -0.04)), wr, 0.40, 0.40, P, "forearm" + L, bevel=0.045, taper=1.18)
        plate_between(B, el + Vector((0, -0.15, -0.15)), wr + Vector((0, -0.06, 0.03)), 0.44, 0.10, "steel",
                      "forearm" + L, bevel=0.022, up=(0, -1, 0))
        torus(B, 0.25, 0.04, wr + Vector((0, 0.03, 0.03)), D, "forearm" + L, rot=(46, 0, 0), U=10, V=4, flat=1.5)
        box(B, (0.37, 0.34, 0.30), (0.85 * s, -0.45, 0.575), D, "forearm" + L, bevel=0.04)
        for i in range(4):
            box(B, (0.082, 0.14, 0.17), (0.85 * s + (i - 1.5) * 0.092, -0.60, 0.565), P, "forearm" + L, bevel=0.02)
    # masse : manche tenu à deux mains, tête massive à bande de danger du côté gauche
    hy = -0.50
    between(B, (-1.12, hy, 0.61), (1.36, hy, 0.55), 0.062, D, "hammer", sides=8)
    for x in (-0.85, -0.2, 0.3, 0.85):
        torus(B, 0.068, 0.02, (x, hy, 0.59), "leather", "hammer", rot=(0, 90, 0), U=8, V=4)
    cyl(B, 0.095, 0.11, (-1.15, hy, 0.61), "bronze", "hammer", rot=(0, 90, 0), sides=8)
    B.xf = mtx((1.60, hy, 0.54), (0, 8, 0))
    box(B, (0.56, 0.58, 0.94), (0, 0, 0), D, "hammer", bevel=0.05)
    for z in (0.44, -0.44):
        box(B, (0.61, 0.63, 0.11), (0, 0, z), "steel", "hammer", bevel=0.028)
    stripe(B, (0, -0.293, 0.0), 0.50, 0.66, "hazard_y", "hammer")
    stripe(B, (0, 0.293, 0.0), 0.50, 0.66, "hazard_y", "hammer", normal_y=1.0)
    cyl(B, 0.12, 0.05, (-0.29, 0, 0), "steel", "hammer", rot=(0, 90, 0), sides=8)
    rivets(B, [(0.20 * a, -0.31, 0.44 * b) for a in (-1, 1) for b in (-1, 1)], (0, -1, 0), P, "hammer", r=0.032)
    B.xf = None

    rig = be.make_rig([
        ("root", (0, 0, 0), None), ("hips", (0, 0.03, 0.95), "root"), ("chest", (0, 0.02, 1.28), "hips"),
        ("head", (0, -0.10, 1.90), "chest"), ("sash", (0.2, -0.22, 1.02), "hips"),
        ("pauldron_L", (0.74, 0, 1.62), "chest"), ("pauldron_R", (-0.74, 0, 1.62), "chest"),
        ("arm_L", (0.86, 0.02, 1.54), "chest"), ("forearm_L", (1.0, -0.02, 1.08), "arm_L"),
        ("arm_R", (-0.86, 0.02, 1.54), "chest"), ("forearm_R", (-1.0, -0.02, 1.08), "arm_R"),
        ("hammer", (0.85, -0.50, 0.58), "forearm_L"),
        ("thigh_L", (0.42, 0.03, 0.95), "hips"), ("shin_L", (0.44, 0.02, 0.60), "thigh_L"),
        ("thigh_R", (-0.42, 0.03, 0.95), "hips"), ("shin_R", (-0.44, 0.02, 0.60), "thigh_R"),
    ])

    def arms(a, f=0.0):
        """Les deux bras tournent ensemble autour de l'axe des épaules : le manche reste dans les deux poings."""
        return {"arm_L": (a, 0, 0), "arm_R": (a, 0, 0), "forearm_L": (f, 0, 0), "forearm_R": (f, 0, 0)}

    def pose(*parts, **extra):
        out = {}
        for p in parts:
            out.update(p)
        out.update({k.replace("__", "@"): v for k, v in extra.items()})
        return out
    rest = {}
    breathe = pose(arms(-3), chest=(3, 0, 0), head=(-4, 5, 0), hips__loc=(0, 0, -0.025),
                   pauldron_L__loc=(0, 0, 0.012), pauldron_R__loc=(0, 0, 0.012), sash=(4, 0, 0))

    def step(ph):
        return pose(arms(-4 + 5 * ph), hips__loc=(0, 0, -0.05), hips=(4, 0, 3 * ph), chest=(4, 5 * ph, -3 * ph),
                    head=(-4, -4 * ph, 0), thigh_L=(-24 * ph, 0, 0), shin_L=(8 if ph > 0 else 30, 0, 0),
                    thigh_R=(24 * ph, 0, 0), shin_R=(30 if ph > 0 else 8, 0, 0), sash=(14, 0, 0),
                    pauldron_L__loc=(0, 0, -0.02), pauldron_R__loc=(0, 0, -0.02))

    def step_up(ph):
        p = step(ph)
        p.update({"hips@loc": (0, 0, 0.04), "thigh_L": (-7 * ph, 0, 0), "thigh_R": (7 * ph, 0, 0),
                  "shin_L": (32 if ph > 0 else 12, 0, 0), "shin_R": (12 if ph > 0 else 32, 0, 0),
                  "pauldron_L@loc": (0, 0, 0.025), "pauldron_R@loc": (0, 0, 0.025), "sash": (-4, 0, 0)})
        return p
    crouch = {"thigh_L": (-48, 0, 0), "shin_L": (70, 0, 0), "thigh_R": (-48, 0, 0), "shin_R": (70, 0, 0)}
    # Coup de marteau : la masse monte au-dessus de la tête, puis s'abat devant lui
    raise_ = pose(arms(-128, -22), chest=(-14, 0, 0), head=(-16, 0, 0), hips__loc=(0, 0.04, -0.06),
                  thigh_L=(-14, 0, 0), shin_L=(22, 0, 0), thigh_R=(-14, 0, 0), shin_R=(22, 0, 0), sash=(-10, 0, 0))
    raise_hold = pose(raise_, arms(-136, -26), chest=(-17, 0, 0))
    slam = pose(crouch, arms(-34, 18), chest=(38, 0, 0), head=(-24, 0, 0), hips__loc=(0, -0.10, -0.30),
                sash=(26, 0, 0), pauldron_L__loc=(0, 0, -0.03), pauldron_R__loc=(0, 0, -0.03))
    slam_rest = pose(slam, arms(-30, 16), chest=(34, 0, 0), hips__loc=(0, -0.08, -0.27))
    # Charge : il se ramasse, épaule droite en avant, puis fonce
    charge_prep = pose(crouch, arms(8, -6), chest=(30, 22, 0), head=(-26, -14, 0), hips__loc=(0, 0.10, -0.26),
                       sash=(20, 0, 0))
    charge_prep2 = pose(charge_prep, chest=(34, 26, 0), hips__loc=(0, 0.14, -0.29), thigh_R=(-30, 0, 0),
                        shin_R=(86, 0, 0))

    def run(ph):
        return pose(arms(10, -8), chest=(40, 24, 0), head=(-30, -16, 0), hips__loc=(0, -0.05, -0.16 + 0.04 * ph),
                    hips=(6, 0, 0), thigh_L=(-44 * ph - 10, 0, 0), shin_L=(20 if ph > 0 else 78, 0, 0),
                    thigh_R=(44 * ph - 10, 0, 0), shin_R=(78 if ph > 0 else 20, 0, 0), sash=(40, 0, 0),
                    pauldron_L__loc=(0, 0, 0.02 * ph), pauldron_R__loc=(0, 0, -0.02 * ph))
    # Appel au turbin : il lève la masse à l'horizontale, tête renversée (coup de sifflet), puis frappe du pied
    call_up = pose(arms(-72, -30), chest=(-16, 0, 0), head=(-34, 0, 0), hips__loc=(0, 0.03, -0.03),
                   thigh_R=(-34, 0, 0), shin_R=(52, 0, 0), sash=(-8, 0, 0))
    call_hold = pose(call_up, arms(-78, -34), head=(-38, 0, 0), pauldron_L__loc=(0, 0, 0.03),
                     pauldron_R__loc=(0, 0, 0.03))
    call_stomp = pose(arms(-18, 6), chest=(16, 0, 0), head=(-6, 0, 0), hips__loc=(0, -0.04, -0.14),
                      thigh_L=(-22, 0, 0), shin_L=(30, 0, 0), thigh_R=(-22, 0, 0), shin_R=(30, 0, 0), sash=(18, 0, 0))
    roar = pose(arms(-100, -30), chest=(-20, 0, 0), head=(-36, 0, 0), hips__loc=(0, 0.04, 0.0), sash=(-14, 0, 0),
                thigh_L=(-8, 0, 0), thigh_R=(-8, 0, 0), pauldron_L__loc=(0, 0, 0.04), pauldron_R__loc=(0, 0, 0.04))
    roar2 = pose(roar, arms(-96, -28), chest=(-17, 5, 0), head=(-32, -8, 0))
    flinch = pose(arms(6), chest=(-10, 6, 0), head=(-14, 0, 0), hips__loc=(0, 0.06, -0.02),
                  pauldron_L__loc=(0, 0, 0.03), pauldron_R__loc=(0, 0, 0.03))
    kneel = pose(arms(-6, 14), chest=(26, 0, 0), head=(26, 0, 0), hips__loc=(0, -0.02, -0.34),
                 thigh_L=(-70, 0, 0), shin_L=(112, 0, 0), thigh_R=(-30, 0, 0), shin_R=(104, 0, 0), sash=(24, 0, 0))
    dizzy_a = pose(kneel, chest=(24, 4, 4), head=(24, 10, 8))
    dizzy_b = pose(kneel, chest=(28, -4, -4), head=(28, -10, -8))
    fallen = pose(kneel, arms(-40, 24), chest=(62, 0, 6), head=(30, 0, 0), hips__loc=(0, -0.12, -0.52),
                  thigh_L=(-84, 0, 0), shin_L=(124, 0, 0), thigh_R=(-70, 0, 0), shin_R=(128, 0, 0),
                  hammer__loc=(0.0, 0.0, -0.02), hammer=(0, 0, 0), pauldron_L__loc=(0, 0, -0.05),
                  pauldron_R__loc=(0, 0, -0.05))
    clips = {
        "idle": (2.6, [(0.0, rest), (0.5, breathe), (1.0, rest)]),
        "move": (1.1, [(0.0, step(1)), (0.25, step_up(1)), (0.5, step(-1)), (0.75, step_up(-1)), (1.0, step(1))]),
        "intro": (2.0, [(0.0, rest), (0.25, roar), (0.45, roar2), (0.62, roar), (0.74, slam), (0.86, slam_rest),
                        (1.0, rest)]),
        "windup_hammer": (0.9, [(0.0, rest), (0.6, raise_), (1.0, raise_hold)]),
        "attack_hammer": (1.3, [(0.0, raise_hold), (0.09, slam), (0.36, slam_rest), (0.66, slam_rest), (1.0, rest)]),
        "windup_charge": (1.0, [(0.0, rest), (0.55, charge_prep), (1.0, charge_prep2)]),
        "attack_charge": (0.44, [(0.0, run(1)), (0.5, run(-1)), (1.0, run(1))]),
        "windup_call": (1.0, [(0.0, rest), (0.5, call_up), (1.0, call_hold)]),
        "attack_call": (1.0, [(0.0, call_hold), (0.14, call_stomp), (0.5, call_stomp), (1.0, rest)]),
        "phase": (1.5, [(0.0, flinch), (0.3, roar), (0.5, roar2), (0.7, roar), (1.0, rest)]),
        "stunned": (1.2, [(0.0, dizzy_a), (0.5, dizzy_b), (1.0, dizzy_a)]),
        "hit": (0.32, [(0.0, rest), (0.3, flinch), (1.0, rest)]),
        "death": (2.0, [(0.0, rest), (0.12, flinch), (0.45, kneel), (0.62, kneel), (1.0, fallen)]),
    }
    return B, rig, clips


# --- La Mère-Crachat : cuve-chaudière rivetée à bouche de plaques, intérieur vert acide, vannes et quatre pattes ----

def build_mere_crachat():
    B = Boss("mere_crachat", (0.62, 1.0, 0.16))
    P, D = "plate", "plate_dark"
    C = Vector((0, 0, 0.98))                    # centre de la cuve
    A, Bq, H = 0.94, 0.82, 0.66                 # demi-axes (x, y, z)

    def on_surface(az, dz, k=1.0):
        """Point de la cuve à l'azimut `az` (0 = face avant) et à la hauteur relative `dz`."""
        f = math.sqrt(max(0.0, 1.0 - (dz / H) ** 2)) * k
        return Vector((A * f * math.sin(az), -Bq * f * math.cos(az), C.z + dz))

    # cuve (bouche découpée à l'avant), deux bosses arrière, fond
    sphere(B, 1.0, C, D, "body", scale=(A, Bq, H), u=22, v=12,
           cut=lambda c: c.y < -0.30 and abs(c.z - 0.84) < 0.235 and abs(c.x) < 0.76)
    for s in (1, -1):
        sphere(B, 0.56, (0.60 * s, 0.34, 0.92), D, "body", scale=(1, 1, 0.92), u=18, v=11)
    # gorge : fond lumineux et bourrelets verts qui s'enfoncent
    sphere(B, 1.0, C + Vector((0, 0.10, -0.10)), "glow", "body", scale=(A * 0.80, Bq * 0.74, H * 0.60), u=14, v=8)
    for j in range(3):
        torus(B, 0.40 - 0.085 * j, 0.05, (0, -0.56 + 0.15 * j, 0.84), "slime", "body", rot=(90, 0, 0),
              scale=(1.72, 0.44, 1), U=18, V=5)
    # cerclages rivetés et bande claire en diagonale
    for dz in (0.40, -0.44):
        f = math.sqrt(1 - (dz / H) ** 2)
        torus(B, f, 0.028, (0, 0, C.z + dz), P, "body", scale=(A, Bq, 1), U=26, V=4, flat=2.2)
        rivets(B, [on_surface(math.radians(a), dz + 0.05, 1.01) for a in range(0, 360, 20)],
               (0, 0, 1), "brass", "body", r=0.02)
    B.xf = mtx(on_surface(math.radians(4), 0.50), (36, 0, 0)) @ mtx(rot=(0, 0, 24))
    box(B, (0.20, 0.50, 0.03), (0, 0, 0), "helmet", "body", bevel=0.01)
    B.xf = None
    # lèvres : plaques de laiton rouillé qui se chevauchent (haut : os lip_up ; bas : os jaw)
    for i in range(-3, 4):
        az = math.radians(i * 15.5)
        for dz, bone, hgt, tilt, kind in ((0.10, "lip_up", 0.27, -16, "bronze"), (-0.36, "jaw", 0.22, 20, "bronze")):
            p = on_surface(az, dz, 1.035)
            B.xf = mtx(p, (0, 0, math.degrees(az))) @ mtx(rot=(tilt, 0, (i % 2) * 5 - 2.5))
            box(B, (0.275, 0.05, hgt + 0.03 * (i % 2)), (0, 0, 0), kind, bone, bevel=0.018)
            rivets(B, [(0.09 * a, -0.03, hgt * 0.30) for a in (-1, 1)], (0, -1, 0), D, bone, r=0.02)
            B.xf = None
    # quatre pattes de tuyau à colliers de laiton
    for name, sx, sy in (("leg_FL", 1, -1), ("leg_FR", -1, -1), ("leg_RL", 1, 1), ("leg_RR", -1, 1)):
        hip = Vector((0.60 * sx, 0.40 * sy if sy < 0 else 0.50, 0.56))
        knee = Vector((0.80 * sx, hip.y * 1.35, 0.32))
        foot = Vector((0.86 * sx, hip.y * 1.48, 0.09))
        sphere(B, 0.17, hip, D, name, u=8, v=6)
        between(B, hip, knee, 0.135, P, name, sides=10)
        torus(B, 0.15, 0.035, knee, "brass", name, rot=(0, 28 * sx, 0), U=10, V=4, flat=1.5)
        between(B, knee, foot, 0.12, D, name, sides=10)
        cyl(B, 0.19, 0.10, (foot.x, foot.y, 0.05), "brass", name, sides=10, r2=0.15)
        box(B, (0.22, 0.16, 0.09), (foot.x, foot.y - 0.14, 0.045), "brass", name, bevel=0.02)
    # tourelle centrale et volant (os valve), tourelles latérales, tuyau en arc, manomètre
    cyl(B, 0.20, 0.07, (0, 0.06, 1.63), P, "body", sides=12)
    cyl(B, 0.155, 0.26, (0, 0.06, 1.78), "brass", "body", sides=12, bevel=0.02)
    torus(B, 0.16, 0.022, (0, 0.06, 1.74), D, "body", U=12, V=4)
    cyl(B, 0.10, 0.08, (0, 0.06, 1.95), D, "body", sides=10)
    cyl(B, 0.03, 0.12, (0, 0.06, 2.03), "steel", "valve", sides=6)
    torus(B, 0.17, 0.025, (0, 0.06, 2.08), "brass", "valve", U=14, V=5)
    for a in (0, 90):
        box(B, (0.34, 0.03, 0.025), (0, 0.06, 2.08), "brass", "valve", rot=(0, 0, a), bevel=0.008)
    for s in (1, -1):
        base = Vector((0.52 * s, 0.30, 1.40))
        cyl(B, 0.14, 0.24, base + Vector((0, 0, 0.10)), "brass", "body", sides=10, bevel=0.018)
        for k in range(6):
            a = math.radians(k * 60)
            box(B, (0.035, 0.02, 0.10), base + Vector((0.14 * math.sin(a), -0.14 * math.cos(a), 0.10)), "soot",
                "body", rot=(0, 0, math.degrees(a)), bevel=0.0)
        cyl(B, 0.16, 0.05, base + Vector((0, 0, 0.245)), D, "body", sides=10)
        cyl(B, 0.07, 0.10, base + Vector((0, 0, 0.31)), P, "body", sides=8)
    torus(B, 0.10, 0.018, (-0.52, 0.30, 1.80), "brass", "body", U=10, V=4)
    cyl(B, 0.02, 0.10, (-0.52, 0.30, 1.76), "steel", "body", sides=6)
    tube(B, [(-0.18, 0.02, 1.62), (-0.34, 0.06, 1.86), (-0.52, 0.12, 1.84), (-0.62, 0.20, 1.60)], 0.05, D, "body",
         sides=8)
    tube(B, [(0.50, 0.20, 1.50), (0.74, 0.10, 1.30), (0.86, -0.05, 1.05)], 0.04, "brass", "body")
    B.xf = mtx(on_surface(math.radians(42), 0.47, 1.03), (52, 0, 42))
    cyl(B, 0.13, 0.06, (0, 0, 0), "brass", "body", sides=14, bevel=0.012)
    cyl(B, 0.105, 0.02, (0, 0, 0.035), "gauge", "body", sides=14)
    box(B, (0.018, 0.10, 0.012), (0, 0.035, 0.05), "cloth_red", "needle", bevel=0.0)
    B.xf = None
    needle_pos = on_surface(math.radians(42), 0.47, 1.06)

    rig = be.make_rig([
        ("root", (0, 0, 0), None), ("body", (0, 0, 0.60), "root"), ("lip_up", (0, -0.30, 1.20), "body"),
        ("jaw", (0, -0.25, 0.62), "body"), ("valve", (0, 0.06, 1.98), "body"), ("needle", tuple(needle_pos), "body"),
        ("leg_FL", (0.60, -0.40, 0.56), "root"), ("leg_FR", (-0.60, -0.40, 0.56), "root"),
        ("leg_RL", (0.60, 0.50, 0.56), "root"), ("leg_RR", (-0.60, 0.50, 0.56), "root"),
    ])

    def pose(*parts, **extra):
        out = {}
        for p in parts:
            out.update(p)
        out.update({k.replace("__", "@"): v for k, v in extra.items()})
        return out

    def mouth(o):
        """Bouche ouverte de 0 (repos) à 1 : les lèvres s'écartent."""
        return {"lip_up": (-16 * o, 0, 0), "lip_up@loc": (0, -0.02 * o, 0.11 * o), "jaw": (18 * o, 0, 0),
                "jaw@loc": (0, -0.03 * o, -0.09 * o)}

    def legs(fl=0, fr=0, rl=0, rr=0, splay=0.0):
        return {"leg_FL": (fl, 0, -splay), "leg_FR": (fr, 0, splay), "leg_RL": (rl, 0, -splay),
                "leg_RR": (rr, 0, splay)}
    rest = {}
    breathe = pose(mouth(0.18), body__scale=1.025, body__loc=(0, 0, 0.012), valve=(0, 25, 0), needle=(0, 0, 12))

    def waddle(ph):
        return pose(legs(-16 * ph, 16 * ph, 16 * ph, -16 * ph), body=(0, 0, 5 * ph), body__loc=(0.03 * ph, 0, 0.02),
                    valve=(0, 40 * ph, 0), needle=(0, 0, 10 * ph), **{"lip_up": (-3, 0, 0)})
    lean_back = pose(mouth(0.55), legs(10, 10, -14, -14), body=(-24, 0, 0), body__loc=(0, 0.06, 0.02),
                     needle=(0, 0, 40))
    lean_back2 = pose(lean_back, mouth(0.8), body=(-28, 0, 0), body__scale=1.05, needle=(0, 0, 70))

    def spit(o, rx):
        return pose(mouth(o), legs(6, 6, -8, -8), body=(rx, 0, 0), body__loc=(0, 0.02, 0.0), needle=(0, 0, 30))
    swell = pose(mouth(1.0), legs(4, 4, -6, -6, splay=6), body=(-10, 0, 0), body__scale=1.12, body__loc=(0, 0.04, 0.03),
                 needle=(0, 0, 85), valve=(0, 180, 0))
    swell_mid = pose(mouth(0.6), body=(-6, 0, 0), body__scale=1.06, needle=(0, 0, 50), valve=(0, 90, 0))
    lunge = pose(mouth(1.0), legs(-18, -18, -12, -12), body=(16, 0, 0), body__loc=(0, -0.16, -0.03),
                 body__scale=0.96, needle=(0, 0, -20))
    low = pose(mouth(0.7), legs(0, 0, 0, 0, splay=14), body__loc=(0, 0, -0.12), valve=(0, 120, 0), needle=(0, 0, 60))

    def churn(k):
        return pose(mouth(1.0), legs(0, 0, 0, 0, splay=14), body=(0, 0, 3 * (1 if k % 2 else -1)),
                    body__loc=(0, 0, -0.12 + 0.02 * (k % 2)), valve=(0, 90 * k, 0), needle=(0, 0, 80 - 20 * (k % 2)))
    flinch = pose(mouth(0.3), body=(-9, 5, 0), body__loc=(0, 0.06, 0), body__scale=0.97, needle=(0, 0, -30))
    sag = pose(mouth(0.9), legs(0, 0, 0, 0, splay=24), body=(12, 0, 5), body__loc=(0, 0, -0.22), needle=(0, 0, -40))
    sag2 = pose(sag, body=(13, 0, -5), jaw=(22, 0, 0))
    burst = pose(mouth(1.0), legs(8, 8, -8, -8), body=(-18, 0, 0), body__scale=1.16, body__loc=(0, 0.03, 0.10),
                 valve__loc=(0, 0, 0.10), valve=(0, 200, 0), needle=(0, 0, 95))
    dead = pose(mouth(1.0), legs(0, 0, 0, 0, splay=42), body=(8, 0, 16), body__loc=(0.05, 0, -0.34), body__scale=0.94,
                jaw=(34, 0, 0), jaw__loc=(0, -0.05, -0.14), valve=(0, 0, 0), needle=(0, 0, -60))
    clips = {
        "idle": (2.4, [(0.0, rest), (0.5, breathe), (1.0, rest)]),
        "move": (0.9, [(0.0, waddle(1)), (0.5, waddle(-1)), (1.0, waddle(1))]),
        "intro": (2.0, [(0.0, sag), (0.3, rest), (0.55, burst), (0.75, burst), (1.0, rest)]),
        "windup_rain": (1.0, [(0.0, rest), (0.6, lean_back), (1.0, lean_back2)]),
        "attack_rain": (1.0, [(0.0, lean_back2), (0.10, spit(1.0, -34)), (0.24, spit(0.5, -20)), (0.36, spit(1.0, -32)),
                              (0.52, spit(0.4, -16)), (1.0, rest)]),
        "windup_giant_orb": (1.2, [(0.0, rest), (0.5, swell_mid), (1.0, swell)]),
        "attack_giant_orb": (1.0, [(0.0, swell), (0.12, lunge), (0.4, lunge), (1.0, rest)]),
        "windup_spiral": (1.0, [(0.0, rest), (1.0, low)]),
        "attack_spiral": (0.8, [(0.0, churn(0)), (0.25, churn(1)), (0.5, churn(2)), (0.75, churn(3)), (1.0, churn(4))]),
        "phase": (1.5, [(0.0, flinch), (0.35, burst), (0.7, burst), (1.0, rest)]),
        "stunned": (1.4, [(0.0, sag), (0.5, sag2), (1.0, sag)]),
        "hit": (0.3, [(0.0, rest), (0.3, flinch), (1.0, rest)]),
        "death": (1.8, [(0.0, rest), (0.15, burst), (0.4, sag), (1.0, dead)]),
    }
    return B, rig, clips


# --- L'Astrarique : observatoire gothique flottant, coupole de pierre à pétales, masque, astres morts enchaînés ------

def _dome_point(az, t, k=1.0):
    """Point de la coupole : azimut `az` (0 = avant), hauteur t de 0 (base) à 1 (pointe). Profil en ogive."""
    r = 0.90 * (1.0 - t) ** 0.62 * k
    return Vector((r * math.sin(az), -0.74 * r * math.cos(az), 1.10 + 1.72 * t))


def petal(B, a0, a1, kind, bone, nu=5, nv=7, thick=0.055, t_top=0.97):
    """Pétale de la coupole : coque épaisse entre les azimuts a0 et a1 (degrés), bord supérieur ébréché."""
    import bmesh
    bm = bmesh.new()
    outer, inner = [], []
    for j in range(nv + 1):
        t = t_top * j / nv
        ro, ri = [], []
        for i in range(nu + 1):
            az = math.radians(a0 + (a1 - a0) * i / nu)
            tt = t - (0.05 if (j == nv and i % 2 == 1) else 0.0)          # dents du bord cassé
            p = _dome_point(az, tt)
            c = Vector((0, 0, p.z))
            n = (p - c).normalized() if (p - c).length > 1e-4 else Vector((0, -1, 0))
            ro.append(bm.verts.new(p))
            ri.append(bm.verts.new(p - n * thick))
        outer.append(ro)
        inner.append(ri)
    for j in range(nv):
        for i in range(nu):
            bm.faces.new((outer[j][i], outer[j][i + 1], outer[j + 1][i + 1], outer[j + 1][i]))
            bm.faces.new((inner[j][i], inner[j + 1][i], inner[j + 1][i + 1], inner[j][i + 1]))
    for j in range(nv):   # chants gauche et droit
        bm.faces.new((outer[j][0], outer[j + 1][0], inner[j + 1][0], inner[j][0]))
        bm.faces.new((outer[j][nu], inner[j][nu], inner[j + 1][nu], outer[j + 1][nu]))
    for i in range(nu):   # chants bas et haut
        bm.faces.new((outer[0][i], inner[0][i], inner[0][i + 1], outer[0][i + 1]))
        bm.faces.new((outer[nv][i], outer[nv][i + 1], inner[nv][i + 1], inner[nv][i]))
    B.add_bm(bm, kind, bone, 0.0, smooth=False)
    # nervures dorées : les deux bords et l'axe, puis une étoile à quatre branches
    mid = (a0 + a1) / 2
    for a, r in ((a0 + 1.5, 0.016), (a1 - 1.5, 0.016), (mid, 0.011)):
        tube(B, [_dome_point(math.radians(a), t_top * q / 5, 1.012) for q in range(6)], r, "gold", bone, sides=4)
    for tt in (0.30, 0.62):
        tube(B, [_dome_point(math.radians(a0 + (a1 - a0) * q / 4), tt, 1.012) for q in range(5)], 0.009, "gold", bone,
             sides=4)
    p = _dome_point(math.radians(mid), 0.46, 1.03)
    n = Vector((p.x, p.y, 0.45)).normalized()
    q = n.to_track_quat("Z", "Y").to_matrix().to_4x4()
    star = [(0, 0.11), (0.022, 0.022), (0.075, 0), (0.022, -0.022), (0, -0.11), (-0.022, -0.022), (-0.075, 0),
            (-0.022, 0.022)]
    prism(B, star, 0.016, "gold", bone, Matrix.Translation(p) @ q, bevel=0.0)


def rock(B, r, loc, bone, seed=0, kind="asteroid"):
    """Astre mort : icosphère cabossée, facettée."""
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=2, radius=r)
    for v in bm.verts:
        h = math.sin(v.co.x * 9.1 / r * 0.3 + seed) * math.cos(v.co.y * 7.3 / r * 0.3 + seed * 1.7) \
            + 0.6 * math.sin(v.co.z * 11.0 / r * 0.3 + seed * 2.3)
        v.co *= 1.0 + 0.16 * h
        v.co.z *= 1.25
    bmesh.ops.transform(bm, matrix=Matrix.Translation(Vector(loc)), verts=bm.verts)
    return B.add_bm(bm, kind, bone, 0.0, smooth=False)


def build_astrarique():
    B = Boss("astrarique", (0.66, 0.30, 1.0))
    # plateforme : dalle octogonale, frise d'arcades, dessous effilé, pendentifs
    cyl(B, 1.06, 0.13, (0, 0, 1.03), "stone", "platform", rot=(0, 0, 22.5), sides=8, scale=(1, 0.76, 1), bevel=0.02)
    cyl(B, 1.085, 0.035, (0, 0, 1.05), "gold", "platform", rot=(0, 0, 22.5), sides=8, scale=(1, 0.76, 1), bevel=0.008)
    cyl(B, 0.98, 0.10, (0, 0, 0.92), "stone_dark", "platform", rot=(0, 0, 22.5), sides=8, scale=(1, 0.76, 1),
        bevel=0.015)
    cyl(B, 0.90, 0.22, (0, 0, 0.78), "stone", "platform", rot=(180, 0, 22.5), sides=8, r2=0.42, scale=(1, 0.76, 1),
        bevel=0.015)
    cyl(B, 0.30, 0.10, (0, 0, 0.64), "gold", "platform", sides=8, r2=0.20, rot=(180, 0, 0))
    for k in range(16):
        a = math.radians(k * 22.5 + 11.25)
        p = Vector((0.97 * math.sin(a), -0.74 * 0.97 * math.cos(a), 0.92))
        box(B, (0.10, 0.03, 0.07), p, "soot", "platform", rot=(0, 0, math.degrees(a)), bevel=0.0)
        cyl(B, 0.035, 0.16, (p.x * 0.99, p.y * 0.99, 0.80), "stone", "platform", rot=(180, 0, 0), sides=5, r2=0.0)
    # coupole : deux pétales de face qui s'ouvrent comme des vantaux, deux pétales arrière qui basculent un peu
    petal(B, 90, 180, "stone", "shell_B")
    petal(B, 180, 270, "stone", "shell_B")
    petal(B, 0, 90, "stone", "shell_L")
    petal(B, 270, 360, "stone", "shell_R")
    # cœur : colonne de lumière violette, astrolabe de laiton (deux os qui tournent), arceaux
    cyl(B, 0.035, 1.25, (0, 0, 1.80), "glow", "core", sides=6)
    sphere(B, 0.12, (0, 0, 1.78), "glow", "core", u=8, v=6)
    cyl(B, 0.16, 0.10, (0, 0, 1.16), "brass", "platform", sides=8)
    torus(B, 0.41, 0.026, (0, 0, 1.78), "brass", "ring_a", rot=(90, 0, 0), U=22, V=5)
    torus(B, 0.41, 0.026, (0, 0, 1.78), "brass", "ring_a", rot=(90, 0, 90), U=22, V=5)
    torus(B, 0.33, 0.022, (0, 0, 1.78), "gold", "ring_b", rot=(62, 20, 0), U=20, V=5)
    torus(B, 0.25, 0.02, (0, 0, 1.78), "brass", "ring_b", rot=(20, 60, 0), U=18, V=5)
    for a in (0, 72, 144, 216, 288):
        ar = math.radians(a + 36)
        base = Vector((0.56 * math.sin(ar), -0.74 * 0.56 * math.cos(ar), 1.10))
        tube(B, [base, Vector((base.x * 0.86, base.y * 0.86, 1.62)), Vector((base.x * 0.42, base.y * 0.42, 2.26)),
                 Vector((0, 0, 2.52))], 0.022, "brass", "platform", sides=5)
    # masque dans sa niche en ogive, auréole dorée à rayons
    my, mz = -0.80, 1.34
    arch = [(-0.19, -0.20), (0.19, -0.20), (0.19, 0.06), (0.11, 0.21), (0.0, 0.30), (-0.11, 0.21), (-0.19, 0.06)]
    prism(B, arch, 0.07, "stone_dark", "mask", mtx((0, my + 0.07, mz), (90, 0, 0)), bevel=0.012)
    prism(B, [(x * 1.16, y * 1.13) for x, y in arch], 0.045, "gold", "mask", mtx((0, my + 0.10, mz + 0.005), (90, 0, 0)),
          bevel=0.01)
    cyl(B, 0.20, 0.02, (0, my + 0.03, mz + 0.03), "gold", "mask", rot=(90, 0, 0), sides=16)
    for k in range(11):
        a = math.radians(-100 + k * 20)
        d = Vector((math.sin(a), 0, math.cos(a)))
        between(B, Vector((0, my + 0.03, mz + 0.03)) + d * 0.19, Vector((0, my + 0.03, mz + 0.03)) + d * (0.31 if k % 2 == 0 else 0.25),
                0.018, "gold", "mask", sides=4, r2=0.0)
    sphere(B, 0.125, (0, my - 0.005, mz + 0.01), "mask", "mask", scale=(0.86, 0.55, 1.18), u=12, v=9)
    prism(B, [(-0.022, -0.045), (0.022, -0.045), (0.0, 0.05)], 0.05, "mask", "mask",
          mtx((0, my - 0.075, mz + 0.005), (78, 0, 0)), bevel=0.006)
    for s in (1, -1):
        box(B, (0.05, 0.012, 0.012), (0.045 * s, my - 0.066, mz + 0.045), "stone_dark", "mask", rot=(0, -8 * s, 0),
            bevel=0.0)
        box(B, (0.062, 0.015, 0.014), (0.046 * s, my - 0.064, mz + 0.072), "mask", "mask", rot=(0, 10 * s, 0),
            bevel=0.004)
    box(B, (0.05, 0.012, 0.012), (0, my - 0.062, mz - 0.062), "stone_dark", "mask", bevel=0.0)
    # bannières rouges, astres morts au bout de leurs chaînes
    for s, bone in ((1, "banner_L"), (-1, "banner_R")):
        rag(B, 0.20, 0.62, (0.50 * s, -0.79, 1.04), "cloth_red", bone, rot=(4, 0, 0), teeth=3, seed=5 + s, curl=0.04)
        box(B, (0.24, 0.04, 0.05), (0.50 * s, -0.79, 1.05), "gold", bone, bevel=0.01)
    for bone, x, y, z, r, seed in (("weight_C", 0.0, -0.05, 0.30, 0.25, 1), ("weight_L", 0.56, 0.0, 0.46, 0.17, 2),
                                   ("weight_R", -0.56, 0.0, 0.46, 0.17, 3)):
        rock(B, r, (x, y, z), bone, seed)
        top = z + r * 1.25
        tube(B, [(x, y, 0.70 if x == 0 else 0.86), (x, y, top + 0.04)], 0.016, "gold", bone, sides=4)
        torus(B, 0.045, 0.014, (x, y, top + 0.03), "gold", bone, rot=(90, 0, 0), U=8, V=4)
        cyl(B, r * 0.42, 0.05, (x, y, top - 0.02), "gold", bone, sides=8, r2=r * 0.2)
        for k in range(3):   # fissures dorées
            a = math.radians(k * 120 + seed * 40)
            p0 = Vector((x + r * 0.95 * math.sin(a), y - r * 0.95 * math.cos(a), z + r * 0.5))
            p1 = Vector((x + r * 1.02 * math.sin(a + 0.5), y - r * 1.02 * math.cos(a + 0.5), z - r * 0.2))
            between(B, p0, p1, 0.008, "gold", bone, sides=4)

    rig = be.make_rig([
        ("root", (0, 0, 0), None), ("platform", (0, 0, 1.0), "root"), ("mask", (0, -0.75, 1.30), "platform"),
        ("shell_B", (0, 0.66, 1.10), "platform"), ("shell_L", (0.62, -0.46, 1.10), "platform"),
        ("shell_R", (-0.62, -0.46, 1.10), "platform"), ("core", (0, 0, 1.78), "platform"),
        ("ring_a", (0, 0, 1.78), "platform"), ("ring_b", (0, 0, 1.78), "platform"),
        ("banner_L", (0.50, -0.79, 1.04), "platform"), ("banner_R", (-0.50, -0.79, 1.04), "platform"),
        ("weight_C", (0, -0.05, 0.72), "platform"), ("weight_L", (0.56, 0, 0.88), "platform"),
        ("weight_R", (-0.56, 0, 0.88), "platform"),
    ])

    def pose(*parts, **extra):
        out = {}
        for p in parts:
            out.update(p)
        out.update({k.replace("__", "@"): v for k, v in extra.items()})
        return out

    def shells(o):
        """Coupole ouverte de 0 à 1 : les deux pétales de face s'écartent en diagonale, l'arrière bascule un peu."""
        return {"shell_B": (-14 * o, 0, 0), "shell_L": (30 * o, 0, -40 * o), "shell_R": (30 * o, 0, 40 * o),
                "core@scale": 1.0 + 0.5 * o}

    def spin(a):
        return {"ring_a": (0, a, 0), "ring_b": (0, -a * 2, 0)}

    def sway(k):
        return {"weight_C": (4 * k, 0, 3 * k), "weight_L": (-5 * k, 0, 6 * k), "weight_R": (5 * k, 0, -6 * k),
                "banner_L": (6 * k, 0, 0), "banner_R": (-6 * k, 0, 0)}

    def hover(z, rx=0.0, rz=0.0):
        return {"root@loc": (0, 0, z), "platform": (rx, 0, rz)}
    idle = [(q / 4, pose(hover(0.05 * math.sin(q * math.pi / 2)), spin(90 * q), sway(math.sin(q * math.pi / 2))))
            for q in range(5)]
    move = [(q / 4, pose(hover(0.04 * math.sin(q * math.pi / 2), rx=7), spin(90 * q), sway(-1.5)))
            for q in range(5)]
    half = pose(shells(0.48), hover(0.10, rx=-4), spin(140), sway(-1), weight_C__loc=(0, 0, 0.06))
    opened = pose(shells(1.0), hover(0.0, rx=3), spin(240), sway(1.5))
    opened2 = pose(shells(0.94), hover(0.04, rx=2), spin(300), sway(-1))
    lift = pose(shells(0.40), hover(0.22, rx=-5), spin(120), weight_C__loc=(0, 0, 0.22), weight_L__loc=(0, 0, 0.16),
                weight_R__loc=(0, 0, 0.16), **{"weight_L": (0, 0, 14), "weight_R": (0, 0, -14)})
    drop = pose(shells(1.0), hover(-0.20, rx=5), spin(200), weight_C__loc=(0, 0, -0.06),
                **{"weight_C": (0, 0, 0), "weight_L": (0, 0, -22), "weight_R": (0, 0, 22)})
    vuln = [(q / 4, pose(shells(0.96 + 0.04 * math.cos(q * math.pi)), hover(-0.05 + 0.03 * math.sin(q * math.pi / 2), rx=3),
                         spin(90 * q), sway(1.4 * math.sin(q * math.pi / 2)))) for q in range(5)]
    dizzy = [(q / 4, pose(shells(1.0), hover(-0.16, rx=6, rz=7 * math.sin(q * math.pi / 2)), spin(45 * q),
                          sway(2.0 * math.cos(q * math.pi / 2)))) for q in range(5)]
    jolt = pose(shells(0.12), hover(-0.04, rx=-6), sway(2))
    high = pose(hover(1.6), spin(0), sway(0))
    whirl = [(0.0, pose(jolt)), (0.3, pose(shells(0.7), hover(0.25), spin(180), sway(2), root=(0, 120, 0))),
             (0.6, pose(shells(1.0), hover(0.30), spin(360), sway(-2), root=(0, 240, 0))),
             (1.0, pose(shells(0.0), hover(0.0), spin(540), sway(0), root=(0, 360, 0)))]
    dead = pose(shells(1.25), hover(-0.52, rx=10, rz=13), spin(260), mask=(24, 0, 0),
                **{"weight_C": (0, 0, 30), "weight_L": (0, 0, -40), "weight_R": (0, 0, 58), "weight_C@loc": (0, 0, 0.30),
                   "weight_L@loc": (0, 0, 0.10), "weight_R@loc": (0, 0, 0.10), "core@scale": 0.05})
    clips = {
        "idle": (4.0, idle),
        "move": (3.0, move),
        "intro": (2.0, [(0.0, high), (0.55, pose(hover(-0.06), shells(0.2), spin(200), sway(-2))),
                        (0.75, pose(hover(0.06), shells(0.75), spin(280), sway(1))), (1.0, pose(hover(0.0), spin(360)))]),
        "windup_eclipse": (1.0, [(0.0, pose(hover(0.0), spin(0))), (1.0, half)]),
        "attack_eclipse": (0.9, [(0.0, half), (0.16, opened), (0.6, opened2), (1.0, opened)]),
        "windup_retombee": (1.0, [(0.0, pose(hover(0.0), spin(0))), (1.0, lift)]),
        "attack_retombee": (0.9, [(0.0, lift), (0.13, drop), (0.45, drop), (1.0, opened)]),
        "recover": (3.0, vuln),
        "stunned": (1.6, dizzy),
        "phase": (1.5, whirl),
        "hit": (0.3, [(0.0, pose(hover(0.0))), (0.3, jolt), (1.0, pose(hover(0.0)))]),
        "death": (2.2, [(0.0, pose(hover(0.0))), (0.15, jolt), (0.5, pose(shells(1.1), hover(0.12, rz=-8), spin(200))),
                        (1.0, dead)]),
    }
    return B, rig, clips


# --- Le Grand Recycleur : broyeuse sur chenilles, gueule à dents d'acier et foyer orange, bras de presse, trémie -----

def build_grand_recycleur():
    B = Boss("grand_recycleur", (1.0, 0.45, 0.08))
    P, D = "plate", "plate_dark"
    # chenilles : bande de caoutchouc à crampons, galets, barbotins (os), garde-boue à bandes de danger
    for s in (1, -1):
        x = 0.86 * s
        box(B, (0.40, 1.84, 0.50), (x, 0.05, 0.27), "rubber", "chassis", bevel=0.13)
        for k in range(11):
            box(B, (0.44, 0.07, 0.05), (x, -0.78 + k * 0.166, 0.535), "rubber", "chassis", bevel=0.01)
        for k in range(3):
            box(B, (0.44, 0.05, 0.07), (x, -0.885, 0.14 + k * 0.13), "rubber", "chassis", bevel=0.01)
            box(B, (0.44, 0.05, 0.07), (x, 0.985, 0.14 + k * 0.13), "rubber", "chassis", bevel=0.01)
        box(B, (0.05, 1.50, 0.22), (x + 0.20 * s, 0.05, 0.28), D, "chassis", bevel=0.015)
        for y in (-0.28, 0.05, 0.38):
            bolt(B, (x + 0.235 * s, y, 0.20), 0.105, P, "chassis", depth=0.05)
        for y, bone in ((-0.62, "sprocket_F"), (0.72, "sprocket_R")):
            bn = bone + ("L" if s > 0 else "R")
            bolt(B, (x + 0.235 * s, y, 0.28), 0.20, "steel", bn, depth=0.06)
            bolt(B, (x + 0.27 * s, y, 0.28), 0.07, "bronze", bn, depth=0.05)
            for a in range(0, 360, 60):
                ar = math.radians(a)
                bolt(B, (x + 0.27 * s, y + 0.135 * math.cos(ar), 0.28 + 0.135 * math.sin(ar)), 0.028, D, bn, depth=0.03)
        box(B, (0.50, 1.96, 0.06), (x, 0.05, 0.60), P, "chassis", bevel=0.02)
        box(B, (0.50, 0.07, 0.20), (x, -0.93, 0.52), "hazard", "chassis", rot=(-14, 0, 0), bevel=0.015)
        box(B, (0.50, 0.07, 0.18), (x, 1.03, 0.53), "hazard", "chassis", rot=(14, 0, 0), bevel=0.015)
    # châssis et corps : four blindé, flancs rivetés, cheminées et réservoir dans le dos
    box(B, (1.36, 1.60, 0.42), (0, 0.06, 0.66), D, "chassis", bevel=0.05)
    box(B, (1.62, 1.36, 1.02), (0, 0.14, 1.42), P, "body", bevel=0.08, taper=(0.86, 0.90))
    for s in (1, -1):
        box(B, (0.07, 1.00, 0.62), (0.80 * s, 0.16, 1.36), D, "body", rot=(0, -5 * s, 0), bevel=0.025)
        rivets(B, [(0.845 * s, -0.26 + 0.28 * a, 1.36 + 0.24 * b) for a in range(4) for b in (-1, 1)], (s, 0, 0),
               "steel", "body", r=0.03)
        cyl(B, 0.10, 0.80, (0.46 * s, 0.80, 2.22), D, "body", sides=10)
        cyl(B, 0.125, 0.09, (0.46 * s, 0.80, 2.63), "soot", "body", sides=10)
        torus(B, 0.105, 0.022, (0.46 * s, 0.80, 2.08), "steel", "body", U=10, V=4)
        tube(B, [(0.62 * s, -0.30, 1.06), (0.74 * s, -0.10, 0.96), (0.70 * s, 0.30, 0.92)], 0.04, "brass", "body")
    cyl(B, 0.30, 1.10, (0, 0.92, 1.32), D, "body", rot=(0, 90, 0), sides=12, bevel=0.03)
    for x in (-0.36, 0.36):
        torus(B, 0.305, 0.025, (x, 0.92, 1.32), "steel", "body", rot=(0, 90, 0), U=14, V=4, flat=1.8)
    box(B, (1.30, 0.10, 0.10), (0, -0.50, 1.99), D, "body", bevel=0.02)
    # gueule : capot supérieur denté, gorge noire, foyer orange, deux rouleaux broyeurs, mâchoire mobile
    box(B, (1.36, 0.50, 0.26), (0, -0.66, 1.64), "steel", "body", rot=(-7, 0, 0), bevel=0.04)
    box(B, (1.44, 0.10, 0.12), (0, -0.90, 1.78), D, "body", rot=(-7, 0, 0), bevel=0.02)
    for i in range(6):
        tx = (i - 2.5) * 0.215
        prism(B, [(-0.085, 0.10), (0.085, 0.10), (0.0, -0.17)], 0.10, "steel", "body",
              mtx((tx, -0.86, 1.46), (90, 0, 0)), bevel=0.012)
    box(B, (1.20, 0.08, 0.66), (0, -0.50, 1.24), "soot", "body", bevel=0.0)
    box(B, (1.02, 0.04, 0.30), (0, -0.545, 1.20), "glow", "body", bevel=0.0)
    for s in (1, -1):
        box(B, (0.11, 0.42, 0.62), (0.655 * s, -0.68, 1.22), D, "body", bevel=0.025)
        box(B, (0.30, 0.05, 0.085), (0.38 * s, -0.925, 1.685), "glow", "body", rot=(-7, 0, -9 * s), bevel=0.0)
        box(B, (0.40, 0.08, 0.07), (0.38 * s, -0.94, 1.76), D, "body", rot=(-7, 0, -13 * s), bevel=0.015)
    for z, bone in ((1.33, "roller_a"), (1.09, "roller_b")):
        cyl(B, 0.105, 1.16, (0, -0.66, z), D, bone, rot=(0, 90, 0), sides=10)
        for k in range(8):
            for a in (0, 120, 240):
                ar = math.radians(a + k * 40)
                box(B, (0.07, 0.07, 0.07), ((k - 3.5) * 0.14, -0.66 + 0.125 * math.cos(ar), z + 0.125 * math.sin(ar)),
                    "steel", bone, rot=(a + k * 40, 0, 0), bevel=0.01)
    box(B, (1.40, 0.62, 0.20), (0, -0.74, 0.90), "steel", "jaw", bevel=0.04)
    box(B, (1.44, 0.10, 0.14), (0, -1.02, 0.97), D, "jaw", bevel=0.02)
    box(B, (1.44, 0.07, 0.10), (0, -1.06, 0.86), "hazard", "jaw", bevel=0.012)
    for i in range(6):
        tx = (i - 2.5) * 0.215 + 0.107
        if abs(tx) < 0.66:
            prism(B, [(-0.08, -0.08), (0.08, -0.08), (0.0, 0.16)], 0.10, "steel", "jaw",
                  mtx((tx, -0.98, 1.08), (90, 0, 0)), bevel=0.012)
    for s in (1, -1):
        between(B, (0.60 * s, -0.56, 1.42), (0.62 * s, -0.80, 0.96), 0.045, "steel", "jaw", sides=6)
        between(B, (0.60 * s, -0.56, 1.42), (0.61 * s, -0.68, 1.19), 0.065, D, "body", sides=6)
    # trémie sur le toit (os hopper), ferraille, gyrophare
    box(B, (0.80, 0.80, 0.40), (0, 0.18, 2.14), D, "hopper", bevel=0.03, taper=(1.55, 1.55))
    for a in range(4):
        ar = math.radians(a * 90)
        box(B, (1.30, 0.07, 0.09), (0.62 * math.sin(ar), 0.18 - 0.62 * math.cos(ar), 2.34), "hazard", "hopper",
            rot=(0, 0, a * 90), bevel=0.015)
    for k, (kx, ky, kz, kk) in enumerate(((-0.25, 0.05, 2.34, "steel"), (0.2, 0.3, 2.36, "bronze"), (0.05, 0.1, 2.40, P),
                                         (-0.1, 0.38, 2.38, "brass"), (0.3, -0.05, 2.33, "iron"))):
        box(B, (0.26, 0.16, 0.10), (kx, ky, kz), kk, "hopper", rot=(20 * k, 35 * k, 50 * k), bevel=0.015)
    cyl(B, 0.07, 0.09, (-0.56, -0.36, 2.0), "glow", "body", sides=8)
    cyl(B, 0.09, 0.04, (-0.56, -0.36, 1.945), D, "body", sides=8)
    # bras de presse : pivot d'épaule, poutre, vérin, coude, avant-bras, tête de presse à bandes de danger
    for s in (1, -1):
        L = "_L" if s > 0 else "_R"
        sh, el, wr = Vector((0.92 * s, -0.02, 1.74)), Vector((1.24 * s, -0.20, 1.30)), Vector((1.18 * s, -0.86, 0.98))
        bolt(B, sh, 0.25, "steel", "arm" + L, depth=0.22)
        bolt(B, sh + Vector((0.12 * s, 0, 0)), 0.10, "bronze", "arm" + L, depth=0.06)
        plate_between(B, sh, el, 0.24, 0.20, P, "arm" + L, bevel=0.03, up=(s, 0, 0))
        between(B, sh + Vector((0.0, 0.16, -0.02)), el + Vector((0, 0.10, 0.05)), 0.05, "steel", "arm" + L, sides=6)
        bolt(B, el, 0.17, D, "fore" + L, depth=0.30)
        plate_between(B, el, wr, 0.22, 0.20, P, "fore" + L, bevel=0.03, up=(s, 0, 0))
        between(B, el + Vector((0, -0.05, 0.14)), wr + Vector((0, 0.10, 0.16)), 0.045, "steel", "fore" + L, sides=6)
        box(B, (0.50, 0.50, 0.56), wr + Vector((0, -0.10, -0.26)), D, "fore" + L, bevel=0.05)
        box(B, (0.54, 0.54, 0.10), wr + Vector((0, -0.10, -0.52)), "steel", "fore" + L, bevel=0.025)
        box(B, (0.515, 0.515, 0.14), wr + Vector((0, -0.10, -0.20)), "hazard", "fore" + L, bevel=0.01)
        rivets(B, [wr + Vector((0.18 * a, -0.36, -0.02 - 0.40 * b)) for a in (-1, 1) for b in (0, 1)], (0, -1, 0),
               "steel", "fore" + L, r=0.03)

    rig = be.make_rig([
        ("root", (0, 0, 0), None), ("chassis", (0, 0, 0.45), "root"), ("body", (0, 0.14, 0.92), "chassis"),
        ("jaw", (0, -0.45, 1.0), "body"), ("hopper", (0, 0.18, 1.95), "body"),
        ("roller_a", (0, -0.66, 1.33), "body"), ("roller_b", (0, -0.66, 1.09), "body"),
        ("arm_L", (0.92, -0.02, 1.74), "body"), ("fore_L", (1.24, -0.20, 1.30), "arm_L"),
        ("arm_R", (-0.92, -0.02, 1.74), "body"), ("fore_R", (-1.24, -0.20, 1.30), "arm_R"),
        ("sprocket_FL", (1.095, -0.62, 0.28), "chassis"), ("sprocket_RL", (1.095, 0.72, 0.28), "chassis"),
        ("sprocket_FR", (-1.095, -0.62, 0.28), "chassis"), ("sprocket_RR", (-1.095, 0.72, 0.28), "chassis"),
    ])

    def pose(*parts, **extra):
        out = {}
        for p in parts:
            out.update(p)
        roll = extra.pop("roll", None)
        if roll is not None:   # rouleaux broyeurs : angle cumulé (degrés), sens opposés
            out.update({"roller_a": (roll, 0, 0), "roller_b": (-roll, 0, 0)})
        out.update({k.replace("__", "@"): v for k, v in extra.items()})
        return out

    def jaw(o):
        """Mâchoire ouverte de 0 à 1 (elle descend et bascule)."""
        return {"jaw@loc": (0, -0.04 * o, -0.30 * o), "jaw": (14 * o, 0, 0)}

    def rollers(a):
        return {"roller_a": (a, 0, 0), "roller_b": (-a, 0, 0)}

    def wheels(a):
        return {b: (a, 0, 0) for b in ("sprocket_FL", "sprocket_RL", "sprocket_FR", "sprocket_RR")}

    def arms(lift=0.0, yaw=0.0, fore=0.0, spread=0.0):
        """lift : bras levés (degrés, vers l'avant puis le haut) ; yaw : écartés vers l'arrière (+) ou refermés (−)."""
        return {"arm_L": (-lift, yaw, -spread), "arm_R": (-lift, -yaw, spread), "fore_L": (-fore, 0, 0),
                "fore_R": (-fore, 0, 0)}
    idle = [(q / 4, pose(rollers(90 * q), jaw(0.08 + 0.06 * math.sin(q * math.pi / 2)), body__loc=(0, 0, 0.012 * math.sin(q * math.pi)), hopper=(0, 0, 2 * math.sin(q * math.pi / 2)), **arms(lift=3 * math.sin(q * math.pi / 2)))) for q in range(5)]
    move = [(q / 4, pose(wheels(-90 * q), rollers(180 * q), jaw(0.1), body=(2.5 * math.cos(q * math.pi), 0, 0), body__loc=(0, 0, 0.015 * math.sin(q * math.pi)), hopper=(0, 0, 3 * math.cos(q * math.pi)), **arms(lift=4))) for q in range(5)]
    rear = pose(jaw(1.0), arms(lift=74, fore=20, spread=14), roll=200, body=(-12, 0, 0), body__loc=(0, 0.05, 0.04), hopper__loc=(0, 0, 0.06))
    rear2 = pose(rear, arms(lift=80, fore=24, spread=18), roll=420, body=(-14, 0, 0))
    # balayage : les bras s'écartent en arrière, puis se referment en ciseaux devant la gueule
    sweep_back = pose(arms(lift=18, yaw=40, fore=-10), jaw(0.3), body=(-5, 0, 0), roll=60)
    sweep_hit = pose(arms(lift=24, yaw=-30, fore=-6), jaw(0.5), body=(7, 0, 0), body__loc=(0, -0.06, 0), roll=200)
    # morsure : la mâchoire tombe, le corps recule, puis claque en avant
    bite_open = pose(jaw(1.0), arms(lift=10, yaw=14), body=(-9, 0, 0), body__loc=(0, 0.08, 0.02), roll=240)
    bite_snap = pose({"jaw@loc": (0, 0.0, 0.10), "jaw": (-6, 0, 0)}, arms(lift=6), body=(11, 0, 0), body__loc=(0, -0.16, -0.02), roll=520)
    # rejet : la trémie tremble puis saute, le corps encaisse le recul
    load = pose(jaw(0.2), arms(lift=8, yaw=10), body=(-7, 0, 0), hopper=(0, 0, 6), hopper__loc=(0, 0, -0.04), roll=160)
    load2 = pose(load, hopper=(0, 0, -6), roll=330)
    eject = pose(jaw(0.6), arms(lift=14, yaw=18), body=(5, 0, 0), body__loc=(0, 0, -0.05), hopper__loc=(0, 0, 0.22), hopper=(0, 20, 0), roll=480)
    # tapis roulants : presses plantées au sol, rouleaux à plein régime
    planted = pose(arms(lift=-8, fore=-14, spread=8), jaw(0.35), body=(6, 0, 0), body__loc=(0, 0, -0.05), roll=360)
    # laser de tri : corps cabré, bras écartés, gueule ouverte sur le foyer
    aim = pose(arms(lift=30, yaw=34, spread=10), jaw(0.9), body=(-6, 0, 0), body__loc=(0, 0.03, 0.03), roll=180)
    # grand broyage : les deux presses montent au-dessus de la trémie puis s'abattent
    crush_up = pose(arms(lift=112, fore=30, spread=6), jaw(0.6), body=(-10, 0, 0), body__loc=(0, 0.05, 0.05), roll=300)
    crush_up2 = pose(crush_up, arms(lift=120, fore=34, spread=6), roll=600)
    crush_down = pose(arms(lift=-4, fore=-18, spread=4), jaw(0.2), body=(13, 0, 0), body__loc=(0, -0.08, -0.07), hopper__loc=(0, 0, 0.08), roll=900)
    flinch = pose(arms(lift=8, yaw=10), jaw(0.4), body=(-7, 4, 0), body__loc=(0, 0.05, 0), hopper=(0, 0, 5))
    limp = pose(arms(lift=-10, fore=-22, spread=10), jaw(1.0), body=(9, 0, 5), body__loc=(0, 0, -0.06), hopper=(0, 0, 9))
    limp2 = pose(limp, body=(10, 0, -5), hopper=(0, 0, -9), jaw=(18, 0, 0))
    dead = pose({"jaw@loc": (0, -0.10, -0.42), "jaw": (30, 0, 6)}, arms(lift=-14, fore=-30, spread=26), body=(-8, 0, 12), body__loc=(0, 0.06, -0.20), hopper=(16, 0, 24), hopper__loc=(0.10, 0, -0.02), chassis=(0, 0, 3))
    clips = {
        "idle": (2.0, idle),
        "move": (1.6, move),
        "intro": (2.0, [(0.0, pose()), (0.3, rear), (0.6, rear2), (0.75, crush_down), (1.0, pose(roll=1080))]),
        "windup_sweep": (1.0, [(0.0, pose()), (1.0, sweep_back)]),
        "attack_sweep": (1.0, [(0.0, sweep_back), (0.12, sweep_hit), (0.5, sweep_hit), (1.0, pose(roll=360))]),
        "windup_bite": (1.0, [(0.0, pose()), (1.0, bite_open)]),
        "attack_bite": (0.9, [(0.0, bite_open), (0.1, bite_snap), (0.45, bite_snap), (1.0, pose(roll=720))]),
        "windup_reject": (1.0, [(0.0, pose()), (0.33, load), (0.66, load2), (1.0, load)]),
        "attack_reject": (0.9, [(0.0, load), (0.14, eject), (0.4, eject), (1.0, pose(roll=720))]),
        "windup_conveyor": (1.0, [(0.0, pose()), (1.0, planted)]),
        "attack_conveyor": (1.0, [(0.0, planted), (0.6, pose(planted, roll=1080)), (1.0, pose(roll=1440))]),
        "windup_laser": (1.0, [(0.0, pose()), (1.0, aim)]),
        "attack_laser": (1.0, [(0.0, aim), (0.5, pose(aim, body=(-5, 0, 2), roll=360)), (1.0, pose(aim, roll=540))]),
        "windup_crush": (1.0, [(0.0, pose()), (0.7, crush_up), (1.0, crush_up2)]),
        "attack_crush": (1.2, [(0.0, crush_up2), (0.1, crush_down), (0.5, crush_down), (1.0, pose(roll=1080))]),
        "phase": (1.5, [(0.0, flinch), (0.35, rear), (0.7, rear2), (1.0, pose(roll=720))]),
        "stunned": (1.4, [(0.0, limp), (0.5, limp2), (1.0, limp)]),
        "hit": (0.3, [(0.0, pose()), (0.3, flinch), (1.0, pose())]),
        "death": (2.4, [(0.0, pose()), (0.12, flinch), (0.4, rear), (0.6, limp), (1.0, dead)]),
    }
    return B, rig, clips


BUILDERS = {"contremaitre": build_contremaitre, "mere_crachat": build_mere_crachat,
            "astrarique": build_astrarique, "grand_recycleur": build_grand_recycleur}


# --- Aperçu (sans cuisson) : mêmes matières que la cuisson, rendues en émission par Cycles ---------------------------

def preview(B, rig, clips, shots):
    scene = bpy.context.scene
    bpy.ops.object.select_all(action="DESELECT")
    for ob in B.parts:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = B.parts[0]
    bpy.ops.object.join()
    body = bpy.context.view_layer.objects.active
    body.data.shade_smooth()
    body.data.set_sharp_from_angle(angle=math.radians(40))
    tris = sum(len(p.vertices) - 2 for p in body.data.polygons)
    dummy = bpy.data.images.new("dummy", 8, 8)
    for slot in body.material_slots:
        be.bake_material(slot.material, slot.material.name[2:].split(".")[0], dummy, B.glow_color)
    body.parent = rig
    body.modifiers.new("Armature", "ARMATURE").object = rig
    be.add_clips(rig, clips)
    dims = body.dimensions
    print("STATS %s tris=%d taille x=%.2f y=%.2f z=%.2f os=%d" % (B.id, tris, dims.x, dims.y, dims.z,
                                                                  len(rig.data.bones)))
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.045, 0.045, 0.055, 1)
    scene.world = world
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.lens = 60
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 10
    scene.cycles.use_denoising = False
    scene.render.resolution_x = scene.render.resolution_y = 620
    scene.view_settings.view_transform = "Standard"
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    size = max(dims.x, dims.z) * 1.15
    target = Vector((0, 0, dims.z * 0.47))
    views = {"face": Vector((0.55, -1.0, 0.28)), "dos": Vector((-0.6, 1.0, 0.3)), "cote": Vector((1.0, -0.12, 0.2))}
    for shot in shots:
        view, _, rest_ = shot.partition("@")
        clip, _, t = rest_.partition(":")
        d = views.get(view, views["face"]).normalized()
        cam.location = target + d * size * 1.9
        cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
        if clip:
            action = bpy.data.actions[clip]
            rig.animation_data.action = action
            rig.animation_data.action_slot = action.slots[0]
            frames = max(2, round(clips[clip][0] * be.FPS))
            scene.frame_set(1 + round(float(t or 0) * frames))
        else:
            rig.animation_data.action = None
            for pb in rig.pose.bones:
                pb.location, pb.scale = (0, 0, 0), (1, 1, 1)
                pb.rotation_quaternion = (1, 0, 0, 0)
        scene.render.filepath = os.path.join(PREVIEW_DIR, "%s_%s.png" % (B.id, shot.replace("@", "_").replace(":", "_")))
        bpy.ops.render.render(write_still=True)
        print("APERCU", scene.render.filepath)


def main():
    args = sys.argv[1:]
    ids = [a for a in args if a in BUILDERS] or list(BUILDERS)
    shots = [a for a in args if "@" in a] or ["face@", "dos@"]
    os.makedirs(OUT_DIR, exist_ok=True)
    for boss_id in ids:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.render.fps = be.FPS
        B, rig, clips = BUILDERS[boss_id]()
        if "--preview" in args:
            preview(B, rig, clips, shots)
        else:
            be.finish(B, rig, clips, os.path.join(OUT_DIR, "bos_%s_rig.glb" % boss_id))


if __name__ == "__main__":
    main()
