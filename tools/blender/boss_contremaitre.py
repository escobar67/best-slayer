"""Le Contremaître (refonte 2026-11-18) : colosse de ferraille asymétrique.

Bras droit = pilon de presse (tête à picots, bandes de danger), bras gauche = flèche de grue en treillis avec chaîne
et crochet, poitrine-fourneau à portes grillagées (point faible, lueur rouge), chaudière et trois cheminées dans le
dos, casque de chantier enfoncé dans un gorgerin. Même famille visuelle que le Tank et le Faucheur du jeu : fer
sombre riveté, cerclages de laiton, chiffons rouges.
"""
import math

from mathutils import Vector

import build_enemies as be
from boss_forge import (Boss, band, bolt, box, cable, chain, cyl, gear, grille, loft, pipe, rag, rbox, rivet_line,
                        rivet_ring, sph_plate, spike, teeth_row)

P, D, LI = "plate", "plate_dark", "plate_light"


def lattice(B, a, b, w, h, kind, bone, n=5, r=0.026):
    """Poutre en treillis de `a` à `b` : quatre membrures et des diagonales en zigzag."""
    a, b = Vector(a), Vector(b)
    axis = (b - a).normalized()
    side = axis.cross(Vector((0, 0, 1))).normalized() * (w / 2)
    up = side.cross(axis).normalized() * (h / 2)
    corners = [side + up, side - up, -side - up, -side + up]
    for c in corners:
        loft(B, [a + c, b + c * 0.7], [r, r * 0.8], kind, bone, sides=4, power=4)
    for i in range(n):
        t0, t1 = i / n, (i + 1) / n
        for k in range(4):
            c0, c1 = corners[k], corners[(k + 1) % 4]
            p0 = a.lerp(b, t0) + c0 * (1 - 0.3 * t0)
            p1 = a.lerp(b, t1) + c1 * (1 - 0.3 * t1)
            loft(B, [p0, p1], [r * 0.55, r * 0.55], kind, bone, sides=4)


def build():
    B = Boss("contremaitre", (1.0, 0.20, 0.07))
    # ------------------------------------------------------------ jambes
    for s in (1, -1):
        sfx = "_L" if s > 0 else "_R"
        shin, thigh = "shin" + sfx, "thigh" + sfx
        x = 0.42 * s
        rbox(B, (0.52, 0.74, 0.11), (x, -0.08, 0.055), D, shin, power=5)
        loft(B, [(x, 0.20, 0.13), (x, -0.02, 0.24), (x, -0.28, 0.18), (x, -0.43, 0.10)],
             [(0.20, 0.09), (0.25, 0.16), (0.25, 0.13), (0.21, 0.07)], P, shin, power=3, up=(0, 0, 1), res=2, sides=14)
        for i in (-1, 0, 1):
            loft(B, [(x + 0.155 * i, -0.38, 0.085), (x + 0.16 * i, -0.52, 0.075), (x + 0.165 * i, -0.62, 0.03)],
                 [0.075, 0.062, 0.02], "steel", shin, sides=6, up=(0, 0, 1))
        loft(B, [(x, 0.02, 0.20), (x, 0.03, 0.42), (x, 0.02, 0.64)], [(0.17, 0.19), (0.225, 0.235), (0.19, 0.21)],
             D, shin, power=3, res=3, sides=14)
        sph_plate(B, (x, -0.02, 0.42), (0.27, 0.29, 0.27), (-160, -20), (-55, 62), 0.035, LI, shin, nu=8, nv=5)
        rivet_line(B, (x - 0.17, -0.245, 0.30), (x + 0.17, -0.245, 0.30), 4, (0, -1, 0), D, shin, r=0.022)
        bolt(B, (x, 0.02, 0.66), 0.16, D, shin, depth=0.54, sides=10)
        bolt(B, (x + 0.28 * s, 0.02, 0.66), 0.075, "brass", shin, depth=0.05)
        spike(B, (x, -0.19, 0.66), (x, -0.42, 0.78), 0.085, "steel", shin, bend=(0, -0.02, 0.05), up=(0, 0, 1))
        loft(B, [(x, 0.02, 0.66), (0.40 * s, 0.03, 0.84), (0.36 * s, 0.04, 1.00)],
             [(0.19, 0.20), (0.255, 0.265), (0.22, 0.24)], P, thigh, power=3, res=3, sides=14)
        sph_plate(B, (0.43 * s, 0.03, 0.86), (0.30, 0.31, 0.26), (-60, 60) if s > 0 else (120, 240), (-50, 55), 0.03,
                  LI, thigh, nu=6, nv=4)
        band(B, (0.385 * s, 0.035, 0.94), 0.262, 0.272, 0.05, "brass", thigh, power=3)
    # ------------------------------------------------------------ bassin, ceinture, tablier
    loft(B, [(0, 0.04, 0.88), (0, 0.04, 0.98), (0, 0.04, 1.10)], [(0.50, 0.30), (0.60, 0.37), (0.52, 0.33)], D, "hips",
         power=3.5, res=2, sides=20)
    band(B, (0, 0.04, 1.075), 0.585, 0.375, 0.10, "leather", "hips", power=3.5)
    gear(B, 0.12, 10, 0.05, (0, -0.345, 1.075), "brass", "hips", rot=(90, 0, 0), hole=0.04)
    for sx in (-1, 1):
        box(B, (0.085, 0.05, 0.085), (0.36 * sx, -0.31, 1.075), "brass", "hips", bevel=0.014)
        sph_plate(B, (0.50 * sx, 0.04, 1.00), (0.20, 0.30, 0.30), (-70, 70) if sx > 0 else (110, 250), (-80, 10), 0.03,
                  P, "hips", nu=5, nv=4)
    rag(B, 0.50, 0.80, (0.02, -0.36, 1.03), "cloth_red", "sash", rot=(7, 0, 0), teeth=6, seed=4, curl=0.09)
    rag(B, 0.30, 0.50, (-0.20, -0.375, 1.03), "cloth_tan", "sash", rot=(9, 0, -6), teeth=4, seed=7)
    rag(B, 0.40, 0.66, (0.58, 0.04, 1.02), "cloth_red", "sash", rot=(0, 8, 88), teeth=4, seed=2)
    rag(B, 0.56, 0.74, (0.0, 0.40, 1.03), "cloth_red", "sash", rot=(-9, 0, 180), teeth=6, seed=3, curl=0.08)
    # soufflet de taille
    for i, z in enumerate((1.145, 1.205, 1.265, 1.325)):
        k = 1.0 if i % 2 == 0 else 0.86
        band(B, (0, 0.035, z), 0.47 * k, 0.33 * k, 0.062, "rubber", "hips" if i < 2 else "chest", power=3)
    # ------------------------------------------------------------ torse-fourneau
    loft(B, [(0, 0.03, 1.33), (0, -0.01, 1.50), (0, -0.05, 1.78), (0, -0.02, 2.00), (0, 0.02, 2.11)],
         [(0.52, 0.38), (0.78, 0.54), (0.86, 0.57), (0.68, 0.45), (0.42, 0.31)], P, "chest", power=3.0, res=3, sides=24)
    band(B, (0, 0.0, 1.43), 0.705, 0.50, 0.06, "brass", "chest", power=3, sides=24)
    band(B, (0, -0.035, 1.925), 0.80, 0.535, 0.06, "brass", "chest", power=3, sides=24)
    for sx in (-1, 1):
        rivet_line(B, (0.50 * sx, -0.50, 1.47), (0.72 * sx, -0.44, 1.86), 6, (0.3 * sx, -1, 0), D, "chest", r=0.026)
    # porte du fourneau : cadre de laiton, foyer lumineux, deux battants grillagés
    fy = -0.60
    loft(B, [(0, fy + 0.14, 1.63), (0, fy - 0.035, 1.63)], [0.385, 0.385], "brass", "chest", sides=20, up=(0, 0, 1),
         bevel=0.012)
    loft(B, [(0, fy, 1.63), (0, fy - 0.04, 1.63)], [0.32, 0.32], "soot", "chest", sides=20, up=(0, 0, 1))
    loft(B, [(0, fy - 0.03, 1.63), (0, fy - 0.046, 1.63)], [0.285, 0.285], "glow", "chest", sides=20, up=(0, 0, 1))
    rivet_ring(B, (0, fy - 0.035, 1.63), 0.352, 12, D, "chest", axis="y", r=0.022)
    for sx in (-1, 1):
        door = "door_L" if sx > 0 else "door_R"
        for bx in (0.05, 0.14, 0.23):
            h = 2 * math.sqrt(0.30 ** 2 - bx ** 2)
            box(B, (0.042, 0.035, h), (bx * sx, fy - 0.07, 1.63), D, door, bevel=0.008)
        box(B, (0.30, 0.03, 0.045), (0.155 * sx, fy - 0.075, 1.63), "steel", door, bevel=0.008)
        bolt(B, (0.33 * sx, fy - 0.06, 1.63), 0.035, "brass", door, axis="z", depth=0.24)
    # tuyaux de façade
    pipe(B, [(0.40, -0.52, 1.40), (0.58, -0.50, 1.50), (0.66, -0.42, 1.72), (0.60, -0.30, 1.96)], 0.04, "copper",
         "chest", flange="brass")
    pipe(B, [(-0.42, -0.50, 1.38), (-0.62, -0.46, 1.46), (-0.72, -0.30, 1.60)], 0.032, "copper", "chest",
         flange="brass")
    # gorgerin et col
    band(B, (0, 0.0, 2.115), 0.44, 0.36, 0.14, D, "chest", power=3)
    sph_plate(B, (0, -0.02, 2.10), (0.52, 0.45, 0.24), (-165, -15), (-12, 20), 0.035, LI, "chest", nu=10, nv=4)
    rivet_line(B, (-0.34, -0.33, 2.12), (0.34, -0.33, 2.12), 6, (0, -1, 0), D, "chest", r=0.022)
    # ------------------------------------------------------------ tête : casque de chantier, lampe frontale
    B.xf = be.mtx((0, -0.06, 0.08))
    rbox(B, (0.40, 0.42, 0.25), (0, -0.02, 2.185), D, "head", power=4)
    box(B, (0.31, 0.05, 0.075), (0, -0.215, 2.215), "soot", "head", bevel=0.0)
    for sx in (-1, 1):
        box(B, (0.085, 0.03, 0.042), (0.078 * sx, -0.238, 2.215), "glow", "head", rot=(0, 9 * sx, 0), bevel=0.0)
    grille(B, (0, -0.228, 2.115), 0.22, 0.08, "steel", "head", bars=5, depth=0.035)
    loft(B, [(0, -0.03, 2.27), (0, -0.03, 2.36), (0, -0.03, 2.46), (0, -0.03, 2.51)],
         [(0.265, 0.305), (0.255, 0.295), (0.19, 0.22), (0.05, 0.06)], "helmet", "head", res=3, sides=16)
    band(B, (0, -0.065, 2.275), 0.335, 0.40, 0.034, "helmet", "head", sides=18)
    loft(B, [(0, -0.30, 2.33), (0, -0.03, 2.525), (0, 0.24, 2.33)], [(0.035, 0.02), (0.045, 0.03), (0.035, 0.02)],
         "helmet", "head", up=(0, 0, 1), res=3, sides=6)
    cyl(B, 0.062, 0.07, (0, -0.335, 2.37), "brass", "head", rot=(90, 0, 0), sides=10)
    cyl(B, 0.045, 0.02, (0, -0.375, 2.37), "glow", "head", rot=(90, 0, 0), sides=10, bevel=0.0)
    B.xf = None
    # ------------------------------------------------------------ dos : chaudière, cheminées, treuil
    loft(B, [(-0.60, 0.52, 1.68), (-0.50, 0.52, 1.68), (0.50, 0.52, 1.68), (0.60, 0.52, 1.68)],
         [0.20, 0.32, 0.32, 0.20], D, "chest", sides=16)
    for bx in (-0.30, 0.30):
        band(B, (bx, 0.52, 1.68), 0.335, 0.335, 0.05, "brass", "chest", axis="x", sides=16)
    rivet_ring(B, (0.0, 0.52, 1.68), 0.24, 8, P, "chest", axis="x", r=0.02, front=1.0)
    for sx, top in ((-0.36, 2.74), (0.0, 2.52), (0.36, 2.34)):
        loft(B, [(sx, 0.50, 1.88), (sx, 0.56, 2.20), (sx * 1.1, 0.64, top)], [0.095, 0.082, 0.105], D, "stack",
             res=3, sides=10)
        band(B, (sx * 1.1, 0.64, top), 0.125, 0.125, 0.05, P, "stack", sides=10)
        cyl(B, 0.085, 0.012, (sx * 1.1, 0.645, top + 0.027), "soot", "stack", sides=10, bevel=0.0)
        band(B, (sx, 0.515, 1.92), 0.115, 0.115, 0.04, "brass", "stack", sides=10)
    rag(B, 0.34, 0.60, (0.0, 0.86, 1.72), "cloth_red", "sash", rot=(-6, 0, 180), teeth=5, seed=9)
    # ------------------------------------------------------------ bras droit : le pilon
    sph_plate(B, (-0.88, 0.0, 1.90), (0.42, 0.44, 0.36), (0, 360), (-8, 90), 0.04, P, "arm_R", nu=16, nv=6, lip=0.07)
    band(B, (-0.88, 0.0, 1.875), 0.445, 0.465, 0.05, "brass", "arm_R")
    rivet_ring(B, (-0.88, 0.0, 1.99), 0.36, 10, D, "arm_R", axis="z", r=0.024, front=1.0)
    for i, (dx, dy) in enumerate(((-0.20, -0.12), (-0.06, 0.10), (-0.26, 0.16))):
        spike(B, (-0.88 + dx, dy, 2.16), (-0.88 + dx * 2.1, dy * 2.2, 2.46 - 0.05 * i), 0.07, "steel", "arm_R",
              bend=(dx * 0.2, 0, 0.04))
    loft(B, [(-0.90, 0.0, 1.86), (-1.00, -0.02, 1.60), (-1.04, -0.06, 1.36)], [0.20, 0.17, 0.19], D, "arm_R",
         power=2.5, res=2, sides=12)
    bolt(B, (-1.04, -0.06, 1.34), 0.20, P, "fore_R", depth=0.40, sides=12)
    bolt(B, (-1.26, -0.06, 1.34), 0.085, "brass", "fore_R", depth=0.05)
    e0, e1 = Vector((-1.04, -0.08, 1.34)), Vector((-1.04, -0.30, 0.80))
    ax = (e1 - e0).normalized()
    loft(B, [e0, e0 + ax * 0.08, e1 - ax * 0.06, e1], [0.19, 0.265, 0.265, 0.225], LI, "fore_R", sides=16)
    for t in (0.22, 0.56, 0.90):
        c = e0.lerp(e1, t)
        loft(B, [c - ax * 0.03, c + ax * 0.03], [0.285, 0.285], "brass", "fore_R", sides=16)
    for sx in (-1, 1):
        g0 = e0.lerp(e1, 0.2) + Vector((0.30 * sx, 0, 0))
        loft(B, [g0, g0 + ax * 0.74], [0.03, 0.03], "steel", "fore_R", sides=6)
    pipe(B, [tuple(e0.lerp(e1, 0.3) + Vector((-0.27, 0.05, 0))), tuple(e0.lerp(e1, 0.5) + Vector((-0.40, 0.10, 0.02))),
             tuple(e0.lerp(e1, 0.2) + Vector((-0.44, 0.22, 0.30)))], 0.045, D, "fore_R", flange="brass")
    cable(B, (-0.96, 0.20, 1.52), tuple(e0.lerp(e1, 0.35) + Vector((0.10, 0.26, 0))), 0.035, "rubber", "fore_R",
          sag=0.05)
    # tête du pilon : tige, bloc à bandes de danger, semelle à picots
    loft(B, [e1 - ax * 0.30, e1 + ax * 0.26], [0.085, 0.085], "steel", "ram", sides=10)
    head_c = e1 + ax * 0.42
    rbox(B, (0.44, 0.44, 0.32), tuple(head_c), "hazard", "ram", rot=(-22, 0, 0), power=6)
    plate_c = e1 + ax * 0.60
    rbox(B, (0.50, 0.50, 0.06), tuple(plate_c), "steel", "ram", rot=(-22, 0, 0), power=6)
    side = Vector((1, 0, 0))
    fwd = ax.cross(side).normalized()
    teeth_row(B, [tuple(plate_c + ax * 0.03 + side * (0.15 * i) + fwd * (0.15 * j)) for i in (-1, 0, 1)
                  for j in (-1, 0, 1)], tuple(ax), 0.10, "steel", "ram", jitter=0.0)
    # ------------------------------------------------------------ bras gauche : la grue
    cyl(B, 0.30, 0.24, (0.84, 0.0, 1.99), D, "arm_L", sides=14)
    gear(B, 0.37, 16, 0.06, (0.84, 0.0, 1.87), "brass", "arm_L", hole=0.0)
    sph_plate(B, (0.84, 0.0, 1.96), (0.40, 0.42, 0.30), (-150, 60), (0, 80), 0.035, P, "arm_L", nu=10, nv=5, lip=0.05)
    rbox(B, (0.32, 0.30, 0.26), (0.80, 0.36, 2.00), "hazard", "arm_L", power=6)
    cyl(B, 0.12, 0.30, (0.50, 0.66, 2.02), "steel", "chest", rot=(0, 90, 0), sides=10)
    for bx in (0.40, 0.50, 0.60):
        band(B, (bx, 0.66, 2.02), 0.132, 0.132, 0.03, "rope", "chest", axis="x", sides=10)
    s0, elbow, tip = (0.86, -0.02, 2.10), (1.52, -0.10, 2.90), (1.82, -0.98, 2.72)
    lattice(B, s0, elbow, 0.24, 0.20, P, "arm_L", n=6, r=0.03)
    bolt(B, elbow, 0.10, "brass", "fore_L", depth=0.26)
    lattice(B, elbow, tip, 0.18, 0.15, P, "fore_L", n=6, r=0.025)
    gear(B, 0.11, 10, 0.05, tip, "brass", "fore_L", rot=(0, 90, 0), hole=0.03)
    for sx in (-1, 1):
        box(B, (0.012, 0.20, 0.22), (tip[0] + 0.045 * sx, tip[1], tip[2]), D, "fore_L", bevel=0.004)
    cable(B, (0.56, 0.60, 2.10), (1.50, -0.08, 2.99), 0.014, "rope", "arm_L", sag=0.02)
    rag(B, 0.24, 0.62, (1.66, -0.52, 2.78), "cloth_red", "fore_L", rot=(0, 0, 72), teeth=3, seed=5)
    mid, low = (tip[0], tip[1], 2.16), (tip[0], tip[1], 1.62)
    chain(B, [(tip[0], tip[1], tip[2] - 0.08), mid], "steel", "chain_a", link=0.10, wire=0.024)
    chain(B, [mid, low], "steel", "chain_b", link=0.10, wire=0.024)
    hx, hy, hz = low
    cyl(B, 0.07, 0.10, (hx, hy, hz - 0.03), D, "hook", sides=8)
    loft(B, [(hx, hy, hz - 0.06), (hx, hy, hz - 0.22), (hx, hy - 0.03, hz - 0.36), (hx, hy - 0.16, hz - 0.45),
             (hx, hy - 0.29, hz - 0.36), (hx, hy - 0.30, hz - 0.20)], [0.05, 0.058, 0.066, 0.06, 0.045, 0.012],
         "steel", "hook", res=3, sides=8, up=(1, 0, 0))

    rig = be.make_rig([
        ("root", (0, 0, 0), None), ("hips", (0, 0.04, 0.95), "root"), ("chest", (0, 0.03, 1.25), "hips"),
        ("head", (0, -0.04, 2.18), "chest"), ("stack", (0, 0.52, 1.90), "chest"), ("sash", (0, -0.36, 1.03), "hips"),
        ("door_L", (0.33, -0.66, 1.63), "chest"), ("door_R", (-0.33, -0.66, 1.63), "chest"),
        ("arm_R", (-0.86, 0.0, 1.90), "chest"), ("fore_R", (-1.04, -0.06, 1.34), "arm_R"),
        ("ram", (-1.04, -0.30, 0.80), "fore_R"),
        ("arm_L", (0.84, 0.0, 1.95), "chest"), ("fore_L", elbow, "arm_L"), ("chain_a", tip, "fore_L"),
        ("chain_b", mid, "chain_a"), ("hook", low, "chain_b"),
        ("thigh_L", (0.36, 0.04, 1.00), "hips"), ("shin_L", (0.42, 0.02, 0.66), "thigh_L"),
        ("thigh_R", (-0.36, 0.04, 1.00), "hips"), ("shin_R", (-0.42, 0.02, 0.66), "thigh_R"),
    ])
    return B, rig, clips()


def clips():
    """Poses : os -> (rx, ry, rz) en degrés ; os@loc -> (dx, avant, haut) ; os@scale."""
    REST = {"chest": (4, 0, 0), "head": (6, 0, 0), "arm_R": (0, 0, -5), "fore_R": (-8, 0, 0), "arm_L": (0, 0, 0)}

    def P_(**k):
        pose = dict(REST)
        for key, value in k.items():
            pose[key.replace("__", "@")] = value
        return pose

    def step(ph):   # ph = +1 : jambe gauche devant
        return P_(thigh_L=(-24 * ph, 0, 0), shin_L=(10 if ph > 0 else 26, 0, 0), thigh_R=(24 * ph, 0, 0),
                  shin_R=(26 if ph > 0 else 10, 0, 0), hips=(0, 6 * ph, 3 * ph), chest=(8, -9 * ph, -3 * ph),
                  arm_R=(14 * ph, 0, -5), arm_L=(-6 * ph, 0, 0), chain_a=(10 * ph, 0, 6 * ph),
                  chain_b=(12 * ph, 0, 8 * ph), sash=(-10, 0, 4 * ph), head=(4, 6 * ph, 0), hips__loc=(0, 0, -0.03))

    def step_up(ph):
        return P_(thigh_L=(-6 * ph, 0, 0), shin_L=(8, 0, 0), thigh_R=(6 * ph, 0, 0), shin_R=(8, 0, 0),
                  chest=(6, 0, 0), chain_a=(-6 * ph, 0, 0), chain_b=(-10 * ph, 0, 0), hips__loc=(0, 0, 0.03),
                  stack=(0, 0, 3 * ph))

    crouch = P_(hips__loc=(0, 0, -0.26), thigh_L=(-52, 0, 0), shin_L=(70, 0, 0), thigh_R=(-52, 0, 0),
                shin_R=(70, 0, 0), chest=(38, 0, 0), head=(26, 0, 0), arm_R=(10, 0, -10), fore_R=(-20, 0, 0),
                arm_L=(30, 0, 0), fore_L=(20, 0, 0))
    roar = P_(chest=(-16, 0, 0), head=(-26, 0, 0), arm_R=(-30, 0, -34), fore_R=(-40, 0, 0), arm_L=(-20, 0, 20),
              door_L=(0, 78, 0), door_R=(0, -78, 0), stack=(-6, 0, 0), ram__loc=(0, 0, 0.16),
              thigh_L=(-8, 0, 6), thigh_R=(-8, 0, -6), sash=(-22, 0, 0))
    pil_up = P_(chest=(-14, 14, 0), head=(-12, -10, 0), arm_R=(-150, 0, -14), fore_R=(-34, 0, 0),
                ram__loc=(0, 0, 0.20), arm_L=(18, 0, 10), chain_a=(-14, 0, 0), hips=(0, 6, 0),
                thigh_L=(-10, 0, 0), thigh_R=(8, 0, 0))
    pil_down = P_(chest=(34, -10, 0), head=(4, 6, 0), arm_R=(-58, 0, -6), fore_R=(-22, 0, 0), ram__loc=(0, 0, -0.30),
                  arm_L=(26, 0, 6), chain_a=(26, 0, 0), chain_b=(20, 0, 0), hips__loc=(0, 0, -0.10),
                  thigh_L=(-26, 0, 0), shin_L=(30, 0, 0), thigh_R=(-20, 0, 0), shin_R=(26, 0, 0), sash=(-18, 0, 0))
    hook_back = P_(chest=(2, 42, 0), head=(4, -30, 0), arm_L=(-34, 0, 20), fore_L=(-24, 0, 0), chain_a=(30, 0, 0),
                   chain_b=(20, 0, 0), arm_R=(-12, 0, -16), hips=(0, 12, 0), thigh_L=(10, 0, 0),
                   thigh_R=(-12, 0, 0))
    hook_out = P_(chest=(20, -30, 0), head=(-4, 22, 0), arm_L=(58, 0, -8), fore_L=(24, 0, 0),
                  chain_a__scale=0.01, arm_R=(18, 0, -10), hips=(0, -10, 0),
                  thigh_L=(-22, 0, 0), shin_L=(18, 0, 0), thigh_R=(14, 0, 0), hips__loc=(0, 0, -0.06))
    hook_hold = P_(chest=(24, -26, 0), head=(0, 20, 0), arm_L=(52, 0, -8), fore_L=(22, 0, 0),
                   chain_a__scale=0.01, arm_R=(10, 0, -10), hips=(0, -8, 0),
                   thigh_L=(-18, 0, 0), shin_L=(16, 0, 0), thigh_R=(10, 0, 0), hips__loc=(0, 0, -0.05))

    def spin(deg, lean=10):
        return P_(chest=(lean, deg, 0), head=(0, 0, 0), arm_L=(0, 0, -36), fore_L=(10, 0, -8), chain_a=(0, 0, 104),
                  chain_b=(0, 0, 10), arm_R=(0, 0, -44), fore_R=(-10, 0, 0), sash=(-30, 0, 0),
                  hips__loc=(0, 0, -0.06), thigh_L=(-14, 0, 8), shin_L=(16, 0, 0), thigh_R=(-14, 0, -8),
                  shin_R=(16, 0, 0))

    slam = P_(chest=(46, 0, 0), head=(10, 0, 0), arm_R=(-70, 0, -4), fore_R=(-30, 0, 0), ram__loc=(0, 0, -0.30),
              arm_L=(-40, 0, -10), fore_L=(-30, 0, 0), chain_a=(40, 0, 0), door_L=(0, 82, 0), door_R=(0, -82, 0),
              hips__loc=(0, 0, -0.16), thigh_L=(-34, 0, 4), shin_L=(40, 0, 0), thigh_R=(-34, 0, -4), shin_R=(40, 0, 0),
              stack=(-8, 0, 0))
    spent = P_(chest=(30, 0, 4), head=(24, 0, 6), arm_R=(-10, 0, -8), fore_R=(-6, 0, 0), ram__loc=(0, 0, -0.18),
               arm_L=(22, 0, 4), fore_L=(24, 0, 0), chain_a=(0, 0, 0), door_L=(0, 60, 0), door_R=(0, -66, 0),
               hips__loc=(0, 0, -0.20), thigh_L=(-44, 0, 4), shin_L=(58, 0, 0), thigh_R=(-44, 0, -4),
               shin_R=(58, 0, 0), stack=(4, 0, 4))
    kneel = P_(hips__loc=(0, 0, -0.30), thigh_L=(-60, 0, 6), shin_L=(84, 0, 0), thigh_R=(-30, 0, -6),
               shin_R=(70, 0, 0), chest=(34, 0, 8), head=(30, 0, 10), arm_R=(6, 0, -6), fore_R=(-4, 0, 0),
               ram__loc=(0, 0, -0.14), arm_L=(36, 0, 6), fore_L=(34, 0, 0), chain_a=(-20, 0, 0),
               door_L=(0, 30, 0), door_R=(0, -22, 0))
    return {
        "idle": (2.6, [
            (0.0, P_()),
            (0.5, P_(chest=(7, 0, 0), head=(3, 0, 0), arm_R=(2, 0, -7), ram__loc=(0, 0, 0.04), chain_a=(3, 0, 3),
                     chain_b=(4, 0, 4), stack=(2, 0, 0), sash=(-3, 0, 0), arm_L=(3, 0, 0), hips__loc=(0, 0, -0.015))),
            (1.0, P_())]),
        "move": (1.1, [(0.0, step(1)), (0.25, step_up(1)), (0.5, step(-1)), (0.75, step_up(-1)), (1.0, step(1))]),
        "intro": (2.0, [
            (0.0, crouch), (0.30, crouch), (0.52, P_(chest=(-6, 0, 0), arm_R=(-110, 0, -16), ram__loc=(0, 0, 0.18))),
            (0.62, pil_down), (0.74, roar), (0.90, roar), (1.0, P_())]),
        "phase": (1.5, [
            (0.0, P_()), (0.18, P_(chest=(30, 0, 0), head=(18, 0, 0), door_L=(0, 20, 0), door_R=(0, -20, 0))),
            (0.42, roar), (0.58, dict(roar, stack=(6, 0, 5))), (0.74, dict(roar, stack=(-6, 0, -5))), (1.0, P_())]),
        "hit": (0.36, [(0.0, P_()), (0.3, P_(chest=(-12, 0, 4), head=(-14, 0, 0), arm_R=(-10, 0, -12),
                                             arm_L=(10, 0, 6), chain_a=(-14, 0, 0), hips__loc=(0, 0.04, -0.02))),
                       (1.0, P_())]),
        "stunned": (1.8, [(0.0, kneel), (0.5, dict(kneel, chest=(38, 0, 4), head=(34, 0, 4), stack=(3, 0, -3))),
                          (1.0, kneel)]),
        "death": (2.3, [
            (0.0, P_()), (0.14, P_(chest=(-20, 10, 0), head=(-24, 0, 0), arm_R=(-30, 0, -30), arm_L=(-24, 0, 26),
                                   door_L=(0, 84, 0), door_R=(0, -84, 0))),
            (0.36, dict(kneel, door_L=(0, 84, 0), door_R=(0, -84, 0), arm_L=(60, 0, 10), fore_L=(40, 0, 0))),
            (0.60, P_(hips__loc=(0, -0.20, -0.52), chest=(74, 0, 6), head=(30, 0, 8), thigh_L=(-80, 0, 10),
                      shin_L=(96, 0, 0), thigh_R=(-70, 0, -10), shin_R=(92, 0, 0), arm_R=(-40, 0, -20),
                      fore_R=(-20, 0, 0), ram__loc=(0, 0, -0.30), arm_L=(84, 0, 16), fore_L=(50, 0, 0),
                      chain_a=(-70, 0, 0), door_L=(0, 88, 0), door_R=(0, -88, 0), stack=(10, 0, 8))),
            (1.0, P_(hips__loc=(0, -0.24, -0.58), chest=(82, 0, 8), head=(34, 0, 10), thigh_L=(-84, 0, 10),
                     shin_L=(98, 0, 0), thigh_R=(-74, 0, -10), shin_R=(94, 0, 0), arm_R=(-44, 0, -22),
                     fore_R=(-20, 0, 0), ram__loc=(0, 0, -0.30), arm_L=(88, 0, 18), fore_L=(54, 0, 0),
                     chain_a=(-76, 0, 0), door_L=(0, 88, 0), door_R=(0, -88, 0), stack=(12, 0, 10)))]),
        "windup_hook": (1.0, [(0.0, P_()), (0.6, hook_back), (1.0, dict(hook_back, chest=(0, 50, 0)))]),
        "attack_hook": (2.0, [(0.0, hook_back), (0.09, hook_out), (0.2, hook_hold),
                              (0.6, dict(hook_hold, chest=(27, -24, 0))), (1.0, hook_hold)]),
        "windup_pilon": (1.0, [(0.0, P_()), (0.65, pil_up), (1.0, dict(pil_up, chest=(-18, 16, 0)))]),
        "attack_pilon": (0.55, [(0.0, pil_up), (0.22, pil_down), (0.42, dict(pil_down, chest=(30, -8, 0))),
                                (1.0, pil_up)]),
        "windup_chain": (1.0, [(0.0, P_()), (0.5, spin(-50, 4)), (1.0, spin(-80, 8))]),
        "attack_chain": (0.9, [(0.0, spin(-80)), (0.25, spin(10)), (0.5, spin(100)), (0.75, spin(190)),
                               (1.0, spin(280))]),
        "windup_furnace": (1.0, [(0.0, P_()), (0.6, dict(pil_up, arm_L=(-120, 0, 16), fore_L=(-30, 0, 0),
                                                         chest=(-20, 0, 0), door_L=(0, 16, 0), door_R=(0, -16, 0))),
                                 (1.0, dict(pil_up, arm_L=(-128, 0, 16), fore_L=(-30, 0, 0), chest=(-24, 0, 0),
                                            door_L=(0, 30, 0), door_R=(0, -30, 0)))]),
        "attack_furnace": (3.6, [(0.0, dict(pil_up, arm_L=(-128, 0, 16), chest=(-24, 0, 0))), (0.05, slam),
                                 (0.30, dict(slam, chest=(42, 0, 0), stack=(-10, 0, 3))), (0.55, slam), (0.68, spent),
                                 (0.84, dict(spent, chest=(34, 0, 2), head=(28, 0, 4))), (1.0, spent)]),
    }
