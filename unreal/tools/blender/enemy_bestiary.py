"""Arpenteur, Bourdon et Glaneur : trois ennemis fabriqués par script (Blender, sans service payant), os et clips compris.

Partis pris, un volume par ennemi, lisible en noir à 15 m :
- Arpenteur : un compas à pointes sèches de trois mètres. Pas de torse ni de bras : deux aiguilles, une charnière, un arc
  gradué, une loupe pour tête et un fil à plomb. Il marche en pivotant d'une pointe sur l'autre.
- Bourdon : une cloche de fonderie sur deux jambes courtes. Son joug lui fait des épaules, une roue de clocher pend d'un
  côté, de l'autre un seul bras tient le battant. Cinq fêlures (os Crack1 à Crack5) s'allument une à une ; pour sa note
  il bascule et montre sa gueule.
- Glaneur : une silhouette pliée sous une hotte de fer plus grosse que lui. Cinq débris (os Scrap1 à Scrap5) dépassent du
  bord à mesure qu'il ramasse.
Matières : scans CC0 de la Fonderie (assets/textures/pbr) et atelier peint des ennemis, comme event_props.py.

Usage :  python3 unreal/tools/blender/enemy_bestiary.py [arpenteur|bourdon|glaneur ...] [--preview vue@clip:t ...]
Sortie : unreal/tools/props/enm_<id>.glb (mètres, pieds au sol, avant vers +Z glTF = Blender -Y).
"""
import math
import os
import random
import sys

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import event_props as ep  # noqa: E402  (branche les matières scannées)
from event_props import be, forge  # noqa: E402
from boss_forge import band, bolt, chain, gear, loft, rivet_ring, sph_plate, shell, spike  # noqa: E402
from build_enemies import between, box, cyl, mirror, prism, rag, rivets, sphere, torus  # noqa: E402

OUT = ep.OUT
be.KINDS.update({
    "needle": ((0.50, 0.50, 0.52), 0.06, 1.1),
    "blackened": ((0.13, 0.125, 0.13), 0.10, 1.2),
    "bell": ((0.215, 0.165, 0.135), 0.16, 1.2),
    "bell_edge": ((0.31, 0.235, 0.17), 0.06, 1.2),
    "bell_in": ((0.10, 0.07, 0.06), 0.0, 0.2),
    "beam": ((0.20, 0.145, 0.11), 0.0, 0.7),
    "rag_dark": ((0.12, 0.105, 0.10), 0.0, 0.1),
    "rag_red": ((0.27, 0.075, 0.06), 0.0, 0.1),
})
ep.pbr_bake.SURF.update({
    "needle": (0.34, 0.95, "metal"), "blackened": (0.55, 0.8, "metal"), "bell": (0.55, 0.85, "metal"), "bell_edge": (0.42, 0.9, "metal"),
    "bell_in": (0.92, 0.2, "metal"), "beam": (0.86, 0.0, "leather"), "rag_dark": (0.93, 0.0, "cloth"), "rag_red": (0.92, 0.0, "cloth"),
})


class Foe(forge.Boss):
    prefix = "enm"
    tex = 2048
    max_tris = 9000
    glow_strength = 3.0
    samples = 4   # arêtes et creux font déjà 8 à 12 tirages par échantillon


def turned(rows, sides, kind, bone, B, thick=0.0, at=(0, 0, 0)):
    """Pièce tournée autour de Z : rows = [(z, rayon)] ; thick > 0 : tôle ouverte."""
    n = len(rows) - 1

    def fn(u, v):
        k = v * n
        i = min(int(k), n - 1)
        z = rows[i][0] + (rows[i + 1][0] - rows[i][0]) * (k - i)
        r = rows[i][1] + (rows[i + 1][1] - rows[i][1]) * (k - i)
        a = 2 * math.pi * u
        return (at[0] + math.cos(a) * r, at[1] + math.sin(a) * r, at[2] + z)
    return shell(B, fn, sides, n, thick, kind, bone)


def mixed(*poses):
    out = {}
    for p in poses:
        out.update(p)
    return out


# --- Arpenteur --------------------------------------------------------------------------------------------------------

HINGE = 2.30


def build_arpenteur():
    B = Foe("arpenteur", (0.61, 0.30, 1.0))
    feet = {1: Vector((0.62, -0.10, 0.0)), -1: Vector((-0.62, 0.10, 0.0))}

    def leg(s):
        bone = "leg_L" if s > 0 else "leg_R"
        top, foot = Vector((0.07 * s, 0, HINGE)), feet[int(s)]
        at = lambda t: top.lerp(foot, t)  # noqa: E731
        # fourche plate, serrée par un manchon : la branche d'un compas, pas une jambe
        for side in (-1, 1):
            off = Vector((0, 0.055 * side, 0))
            loft(B, [at(0.02) + off, at(0.12) + off, at(0.47) + off * 0.8], [(0.10, 0.022), (0.085, 0.022), (0.058, 0.02)], "f_fer", bone, sides=8, power=6)
        for t in (0.16, 0.30):
            bolt(B, at(t), 0.034, "needle", bone, axis="y", depth=0.17)
        loft(B, [at(0.42), at(0.45), at(0.53), at(0.56)], [0.075, 0.105, 0.105, 0.07], "blackened", bone, sides=10)
        k = at(0.49)
        cyl(B, 0.028, 0.20, tuple(k + Vector((0.13 * s, 0, 0))), "needle", bone, rot=(0, 90, 0), sides=8)
        box(B, (0.03, 0.17, 0.075), tuple(k + Vector((0.235 * s, 0, 0))), "blackened", bone, bevel=0.012)
        # pointe sèche : claire, elle dit où il pose le pied
        loft(B, [at(0.53), at(0.60), at(0.86), at(1.0)], [0.052, 0.062, 0.036, 0.004], "needle", bone, sides=8)
        band(B, tuple(at(0.66)), 0.066, 0.066, 0.035, "blackened", bone, sides=8)
    mirror(leg)

    # charnière : deux joues et la vis, dents d'arrêt derrière
    H = (0, 0, HINGE)
    cyl(B, 0.225, 0.20, H, "f_fer", "hips", rot=(90, 0, 0), sides=20, bevel=0.02)
    cyl(B, 0.13, 0.28, H, "blackened", "hips", rot=(90, 0, 0), sides=12, bevel=0.02)
    cyl(B, 0.055, 0.34, H, "needle", "hips", rot=(90, 0, 0), sides=8)
    gear(B, 0.30, 14, 0.05, (0, 0.10, HINGE), "f_rouille", "hips", rot=(90, 0, 0), depth=0.14)
    rivet_ring(B, (0, -0.105, HINGE), 0.18, 8, "needle", "hips", r=0.018)
    # arc gradué : la troisième barre du A, il dépasse les deux branches
    R, n = 1.02, 14
    arc = [(math.sin(a) * R, 0.0, HINGE - math.cos(a) * R) for a in (math.radians(-47 + 94 * i / n) for i in range(n + 1))]
    loft(B, arc, [(0.018, 0.05)] * (n + 1), "f_fer", "hips", sides=6, power=6, up=(0, 0, 1))
    for i in range(0, n + 1):
        a = math.radians(-47 + 94 * i / n)
        d = Vector((math.sin(a), 0, -math.cos(a)))
        long = i % 7 == 0
        between(B, Vector(H) + d * (R + 0.03), Vector(H) + d * (R + (0.17 if long else 0.09)), 0.012, "needle", "hips", sides=4, bevel=0.0)
    for s in (-1, 1):   # bouts de l'arc : contrepoids
        sphere(B, 0.065, arc[0 if s < 0 else -1], "blackened", "hips", u=8, v=6)

    # tête : une loupe au bout d'un col, capuchon de tôle derrière, poignée moletée du compas au sommet
    between(B, (0, 0, HINGE + 0.18), (0, -0.05, HINGE + 0.42), 0.045, "blackened", "hips", sides=8)
    E = (0, -0.10, HINGE + 0.55)
    torus(B, 0.165, 0.03, E, "needle", "Head", rot=(78, 0, 0), U=16, V=5)
    cyl(B, 0.14, 0.03, (0, -0.095, HINGE + 0.55), "bell_in", "Head", rot=(78, 0, 0), sides=14)
    sphere(B, 0.062, (0, -0.125, HINGE + 0.55), "glow", "Head", u=8, v=6, scale=(1, 0.5, 1))
    sph_plate(B, (0, -0.02, HINGE + 0.53), (0.24, 0.27, 0.27), (-25, 205), (-25, 88), 0.02, "f_fer", "Head", nu=10, nv=5, lip=0.12)
    loft(B, [(0, 0.02, HINGE + 0.76), (0, 0.03, HINGE + 0.80), (0, 0.05, HINGE + 1.00), (0, 0.05, HINGE + 1.04)], [0.03, 0.05, 0.05, 0.025], "blackened", "Head", sides=8)

    # fil à plomb : la seule chose qui pende, violet au bout
    chain(B, [(0, -0.17, HINGE - 0.12), (0, -0.17, 1.42)], "needle", "Chain", link=0.075, wire=0.012, sides=(6, 3))
    loft(B, [(0, -0.17, 1.43), (0, -0.17, 1.38), (0, -0.17, 1.28), (0, -0.17, 1.20)], [0.03, 0.075, 0.085, 0.045], "blackened", "Plumb", sides=10)
    loft(B, [(0, -0.17, 1.20), (0, -0.17, 1.14), (0, -0.17, 1.00)], [0.05, 0.042, 0.004], "glow", "Plumb", sides=8)
    # manteau de relevés : deux bandes de toile qui traînent derrière la charnière
    rag(B, 0.34, 1.05, (0, 0.15, HINGE + 0.02), "rag_dark", "Rag", rot=(8, 0, 0), teeth=4, curl=0.10, seed=3)

    rig = be.make_rig([("root", (0, 0, 0), None), ("hips", H, "root"), ("Head", (0, -0.03, HINGE + 0.36), "hips"),
                       ("leg_L", H, "hips"), ("leg_R", H, "hips"), ("Chain", (0, -0.17, HINGE - 0.12), "hips"),
                       ("Plumb", (0, -0.17, 1.42), "Chain"), ("Rag", (0, 0.15, HINGE + 0.02), "hips")])
    rest = {}
    idle = {"hips@loc": (0, 0, -0.02), "hips": (1, 3, 0), "Head": (2, -10, 6), "Chain": (3, 0, 3), "Plumb": (2, 0, 2), "Rag": (-3, 0, 0)}
    idle2 = {"hips": (0, -2, 0), "Head": (-3, 12, -4), "Chain": (-3, 0, -2), "Plumb": (-2, 0, -2)}

    def pivot(ph):   # une pointe plantée, le corps tourne dessus et pose l'autre devant
        return {"hips": (5, -16 * ph, 2 * ph), "hips@loc": (0, 0, -0.10), "leg_L": (-20 * ph, 0, 2), "leg_R": (20 * ph, 0, -2),
                "Head": (-3, 13 * ph, 0), "Chain": (12, 0, 5 * ph), "Plumb": (6, 0, 0), "Rag": (-14, 0, 5 * ph)}

    def passing(ph):
        return {"hips": (6, 0, -5 * ph), "hips@loc": (0, 0, 0.05), "leg_L": (0, 0, -6), "leg_R": (0, 0, 6),
                ("leg_R@loc" if ph > 0 else "leg_L@loc"): (0, 0, 0.20), "Chain": (-6, 0, -4 * ph), "Plumb": (-4, 0, 0), "Rag": (-10, 0, 0)}
    # Trace : il se referme et se hisse, puis s'ouvre d'un coup sec
    shut = {"hips@loc": (0, -0.05, 0.07), "hips": (-6, 0, 0), "leg_L": (2, 0, -14.5), "leg_R": (-2, 0, 14.5), "Head": (24, 0, 0), "Chain": (10, 0, 0), "Rag": (4, 0, 0)}
    shut2 = mixed(shut, {"hips@loc": (0, -0.07, 0.10), "hips": (-9, 0, 0), "Head": (30, 0, 0)})
    split = {"hips@loc": (0, 0.08, -0.46), "hips": (14, 0, 0), "leg_L": (-14, 0, 24), "leg_R": (-14, 0, -24), "Head": (12, 0, 0), "Chain": (-30, 0, 0), "Plumb": (-24, 0, 0), "Rag": (-34, 0, 0)}
    settle = {"hips@loc": (0, 0.04, -0.34), "hips": (9, 0, 0), "leg_L": (-9, 0, 18), "leg_R": (-9, 0, -18), "Head": (4, 0, 0), "Chain": (8, 0, 0), "Rag": (-6, 0, 0)}
    # Pointe : il lève une branche en arrière, puis la darde droit devant
    cock = {"hips@loc": (0.12, -0.12, -0.04), "hips": (-12, -10, -7), "leg_L": (10, 0, 4), "leg_R": (58, 0, -10), "Head": (14, 8, 0), "Chain": (12, 0, 6), "Rag": (10, 0, 0)}
    cock2 = mixed(cock, {"leg_R": (66, 0, -12), "hips": (-15, -12, -8)})
    lunge = {"hips@loc": (0.05, 0.34, -0.26), "hips": (16, 8, 0), "leg_L": (12, 0, 4), "leg_R": (-88, 0, -4), "Head": (-8, 0, 0), "Chain": (-22, 0, 0), "Rag": (-30, 0, 0)}
    hit = {"hips": (-12, 8, 6), "hips@loc": (0, -0.06, -0.05), "leg_L": (10, 0, 3), "leg_R": (12, 0, -4), "Head": (-20, 0, 12), "Chain": (26, 0, 10), "Plumb": (18, 0, 0)}
    # Mort : la charnière lâche, les deux branches s'ouvrent à plat
    slack = {"hips": (34, 6, 3), "hips@loc": (0, 0.30, -0.5), "leg_L": (6, 0, 26), "leg_R": (2, 0, -24), "Head": (26, 0, 0), "Chain": (-30, 0, 20), "Rag": (-20, 0, 0)}
    flat = {"hips": (84, 10, 0), "hips@loc": (0, 0.70, -2.0), "leg_L": (-2, 0, 44), "leg_R": (-1, 0, -40), "Head": (-30, 26, 0),
            "Chain": (4, 0, 34), "Plumb": (0, 0, 20), "Rag": (4, 0, 0)}
    clips = {
        "idle": (2.6, [(0, rest), (0.35, idle), (0.7, idle2), (1, rest)]),
        "move": (1.05, [(0, pivot(1)), (0.25, passing(1)), (0.5, pivot(-1)), (0.75, passing(-1)), (1, pivot(1))]),
        "attack_windup": (0.7, [(0, rest), (0.45, shut), (1, shut2)]),
        "attack": (0.8, [(0, shut2), (0.10, split), (0.32, split), (0.5, settle), (1, rest)]),
        "point_windup": (0.8, [(0, rest), (0.6, cock), (1, cock2)]),
        "point": (0.9, [(0, cock2), (0.12, lunge), (0.4, lunge), (1, rest)]),
        "hit": (0.34, [(0, rest), (0.3, hit), (1, rest)]),
        "death": (1.2, [(0, rest), (0.14, hit), (0.42, slack), (0.72, flat), (0.80, mixed(flat, {"hips": (80, 10, 0)})), (1, flat)]),
    }
    return B, rig, clips


# --- Bourdon ----------------------------------------------------------------------------------------------------------

BELL = [(0.60, 0.80), (0.68, 0.78), (0.84, 0.66), (1.06, 0.565), (1.36, 0.50), (1.64, 0.465), (1.80, 0.41), (1.90, 0.28), (1.93, 0.08)]


def bell_r(z):
    for (z0, r0), (z1, r1) in zip(BELL, BELL[1:]):
        if z <= z1:
            return r0 + (r1 - r0) * max(0.0, z - z0) / (z1 - z0)
    return BELL[-1][1]


def build_bourdon():
    B = Foe("bourdon", (1.0, 0.13, 0.06))
    turned(BELL, 26, "bell", "torso", B)
    turned([(0.60, 0.795), (0.64, 0.70), (0.95, 0.52), (1.60, 0.40), (1.78, 0.05)], 20, "bell_in", "torso", B)
    # filets et bourrelet : la moulure d'une vraie cloche
    for z, w in ((0.665, 0.040), (0.95, 0.018), (1.02, 0.018), (1.58, 0.018), (1.66, 0.026)):
        torus(B, bell_r(z) + 0.004, w, (0, 0, z), "bell_edge", "torso", U=26, V=5)
    # frise de fonte : des clous de coffrage tout autour
    for i in range(18):
        a = 2 * math.pi * i / 18
        box(B, (0.035, 0.05, 0.13), (math.cos(a) * (bell_r(1.50) + 0.012), math.sin(a) * (bell_r(1.50) + 0.012), 1.50), "bell_edge", "torso", rot=(0, 0, math.degrees(a)), bevel=0.0)
    # gueule : braise au fond, battant court
    cyl(B, 0.25, 0.03, (0, 0, 1.52), "glow", "torso", sides=12)
    between(B, (0, 0, 1.55), (0, 0, 0.98), 0.05, "f_fer", "Clapper", sides=6)
    sphere(B, 0.15, (0, 0, 0.92), "f_fer", "Clapper", u=10, v=7)
    # joug : la poutre qui lui fait des épaules, sanglée de fer
    box(B, (1.86, 0.30, 0.30), (0, 0.02, 2.10), "beam", "torso", bevel=0.045)
    box(B, (0.86, 0.24, 0.16), (0, 0.02, 2.31), "beam", "torso", bevel=0.05)
    for x in (-0.80, -0.34, 0.34, 0.80):
        box(B, (0.085, 0.35, 0.36), (x, 0.02, 2.10), "f_fer", "torso", bevel=0.012)
        rivets(B, [(x, -0.16, 2.18), (x, -0.16, 2.02)], (0, -1, 0), "needle", "torso", r=0.022)
    for s in (-1, 1):   # anses de la couronne
        torus(B, 0.12, 0.038, (0.15 * s, 0, 1.96), "f_fer", "torso", rot=(90, 0, 0), U=10, V=5)
    # œil : une seule fente rouge dans la moulure haute, basse sous le joug
    box(B, (0.40, 0.05, 0.05), (0, -bell_r(1.74) - 0.01, 1.74), "glow", "torso", bevel=0.0)
    sph_plate(B, (0, -0.02, 1.72), (0.50, 0.52, 0.20), (-140, -40), (18, 60), 0.035, "f_fer", "torso", nu=8, nv=3)
    # fêlures : elles s'allument une à une, de la gueule vers l'épaule
    paths = [(-96, [(0, .72), (5, .90), (-4, 1.02), (3, 1.20)]), (-62, [(0, .72), (-6, .88), (4, 1.05), (-2, 1.30), (5, 1.46)]),
             (-128, [(0, .72), (6, .92), (-3, 1.10), (5, 1.34), (-2, 1.52)]), (-84, [(0, 1.18), (-7, 1.32), (4, 1.45), (-3, 1.62)]),
             (-108, [(0, 1.14), (5, 1.30), (-6, 1.44), (2, 1.64)])]
    rng = random.Random(7)

    def vein(bone, az, pts, wide):
        """Une fente dans la fonte : bord cassé, largeur irrégulière, extrémités en pointe."""
        line, radii = [], []
        for k, (da, z) in enumerate(pts):
            a, r = math.radians(az + da), bell_r(z) + 0.004
            line.append((math.cos(a) * r, math.sin(a) * r, z))
            radii.append((max(0.004, wide * (1 - k / (len(pts) - 1)) ** 0.6 * rng.uniform(0.55, 1.25)), 0.012))
        loft(B, line, radii, "glow", bone, sides=4, up=(math.cos(math.radians(az)), math.sin(math.radians(az)), 0))

    for i, (az, pts) in enumerate(paths, 1):
        fine = []
        for (d0, z0), (d1, z1) in zip(pts, pts[1:]):
            for k in range(3):
                t = k / 3
                fine.append((d0 + (d1 - d0) * t + (rng.uniform(-1.6, 1.6) if k else 0), z0 + (z1 - z0) * t))
        fine.append(pts[-1])
        vein("Crack%d" % i, az, fine, 0.030)
        for k in (2, 5):   # deux éclats partent de la fente
            d0, z0 = fine[k]
            side = 1 if (k + i) % 2 else -1
            vein("Crack%d" % i, az, [(d0, z0), (d0 + side * 4, z0 + 0.035), (d0 + side * 6.5, z0 + 0.10), (d0 + side * 10, z0 + 0.12)], 0.013)
    # roue de clocher, côté gauche
    W = (1.06, 0.04, 2.02)
    torus(B, 0.56, 0.045, W, "f_rouille", "Wheel", rot=(0, 90, 0), U=20, V=5)
    for k in range(3):
        a = math.radians(60 * k + 15)
        d = Vector((0, math.cos(a), math.sin(a))) * 0.55
        between(B, Vector(W) - d, Vector(W) + d, 0.032, "f_fer", "Wheel", sides=5)
    cyl(B, 0.10, 0.20, W, "f_fer", "Wheel", rot=(0, 90, 0), sides=10)
    chain(B, [(1.06, -0.52, 1.95), (1.06, -0.54, 1.00)], "f_fer", "Rope", link=0.10, wire=0.02, sides=(6, 3))
    # bras droit : il tient le battant de la grande cloche
    between(B, (-0.96, 0.02, 2.08), (-1.06, -0.06, 1.44), 0.095, "f_fer", "arm_R", sides=8, r2=0.075)
    sphere(B, 0.17, (-0.97, 0.02, 2.08), "f_rouille", "arm_R", u=10, v=7)
    sphere(B, 0.10, (-1.06, -0.06, 1.44), "blackened", "forearm_R", u=8, v=6)
    between(B, (-1.06, -0.06, 1.44), (-1.08, -0.30, 0.86), 0.075, "f_fer", "forearm_R", sides=8, r2=0.10)
    box(B, (0.20, 0.22, 0.18), (-1.08, -0.33, 0.82), "blackened", "forearm_R", rot=(-20, 0, 0), bevel=0.04)
    between(B, (-1.08, -0.16, 1.10), (-1.08, -0.52, 0.42), 0.042, "needle", "forearm_R", sides=6)
    loft(B, [(-1.08, -0.48, 0.50), (-1.08, -0.52, 0.42), (-1.08, -0.60, 0.27), (-1.08, -0.68, 0.12), (-1.08, -0.71, 0.05)], [0.07, 0.17, 0.225, 0.16, 0.05], "f_rouille", "forearm_R", sides=12, up=(1, 0, 0))
    # jambes courtes et lourdes : elles sortent de la gueule

    def leg(s):
        th, sn = ("thigh_L", "shin_L") if s > 0 else ("thigh_R", "shin_R")
        between(B, (0.27 * s, 0.03, 0.86), (0.31 * s, 0.0, 0.46), 0.135, "blackened", th, sides=9, r2=0.115)
        cyl(B, 0.12, 0.26, (0.31 * s, 0.0, 0.44), "f_rouille", sn, rot=(0, 90, 0), sides=10)
        loft(B, [(0.31 * s, 0.02, 0.44), (0.32 * s, 0.01, 0.14)], [(0.13, 0.13), (0.17, 0.17)], "f_fer", sn, sides=10, power=4)
        box(B, (0.36, 0.52, 0.14), (0.33 * s, -0.06, 0.07), "blackened", sn, bevel=0.04)
        for k in (-1, 1):
            box(B, (0.12, 0.12, 0.10), (0.33 * s + 0.09 * k, -0.34, 0.05), "f_fer", sn, bevel=0.025)
    mirror(leg)

    T = (0, 0, 1.22)
    bones = [("root", (0, 0, 0), None), ("hips", (0, 0.02, 0.86), "root"), ("torso", T, "hips"),
             ("Clapper", (0, 0, 1.55), "torso"), ("Wheel", W, "torso"), ("Rope", (1.06, -0.52, 1.95), "torso"),
             ("arm_R", (-0.97, 0.02, 2.08), "torso"), ("forearm_R", (-1.06, -0.06, 1.44), "arm_R"),
             ("thigh_L", (0.27, 0.03, 0.86), "hips"), ("shin_L", (0.31, 0, 0.45), "thigh_L"),
             ("thigh_R", (-0.27, 0.03, 0.86), "hips"), ("shin_R", (-0.31, 0, 0.45), "thigh_R")]
    bones += [("Crack%d" % i, T, "torso") for i in range(1, 6)]
    rig = be.make_rig(bones)
    rest = {}
    idle = {"torso": (3, 0, 3), "hips@loc": (0, 0, -0.02), "arm_R": (-4, 0, -2), "Clapper": (0, 0, -8), "Rope": (0, 0, -4)}
    idle2 = {"torso": (-1, 0, -3), "hips@loc": (0, 0, -0.01), "arm_R": (3, 0, 2), "Clapper": (0, 0, 8), "Rope": (0, 0, 4)}

    def waddle(ph):   # la cloche balance, les jambes suivent
        return {"hips": (3, 6 * ph, 0), "hips@loc": (0.03 * ph, 0, -0.05), "torso": (5, 0, 8 * ph), "Clapper": (6, 0, -26 * ph), "Wheel": (24 * ph, 0, 0), "Rope": (8, 0, -9 * ph),
                "arm_R": (-16 * ph, 0, -3), "forearm_R": (-10, 0, 0), "thigh_L": (-26 * ph, 0, 0), "shin_L": (10 if ph > 0 else 30, 0, 0),
                "thigh_R": (26 * ph, 0, 0), "shin_R": (30 if ph > 0 else 10, 0, 0)}

    def waddle_up(ph):
        return mixed(waddle(ph), {"hips@loc": (0.05 * ph, 0, 0.03), "torso": (3, 0, -2 * ph), "Clapper": (0, 0, 14 * ph), "thigh_L": (-8 * ph, 0, 0), "thigh_R": (8 * ph, 0, 0),
                                  "shin_L": (34 if ph < 0 else 10, 0, 0), "shin_R": (34 if ph > 0 else 10, 0, 0)})
    brace = {"thigh_L": (-20, 0, 6), "shin_L": (30, 0, 0), "thigh_R": (-8, 0, -6), "shin_R": (26, 0, 0)}
    # Balancement : le battant part de loin derrière et fauche devant
    back = mixed(brace, {"hips@loc": (0, -0.05, -0.08), "hips": (0, -14, 0), "torso": (-4, -44, 6), "arm_R": (26, 0, -52), "forearm_R": (-16, 0, -16), "Clapper": (10, 0, 20), "Wheel": (-60, 0, 0)})
    back2 = mixed(back, {"torso": (-6, -52, 7), "arm_R": (34, 0, -60)})
    sweep = mixed(brace, {"hips@loc": (0, 0.10, -0.12), "hips": (4, 12, 0), "torso": (12, 46, -6), "arm_R": (-82, 0, -26), "forearm_R": (-2, 0, 0), "Clapper": (-14, 0, -30), "Wheel": (70, 0, 0), "Rope": (-20, 0, 24)})
    thru = mixed(brace, {"hips@loc": (0, 0.06, -0.10), "hips": (4, 20, 0), "torso": (10, 66, -4), "arm_R": (-52, 0, -14), "forearm_R": (-24, 0, 0), "Clapper": (0, 0, 22), "Wheel": (110, 0, 0), "Rope": (0, 0, -16)})
    # Note de trop : il bascule en arrière et braque la gueule
    rear = mixed(brace, {"hips@loc": (0, -0.12, -0.10), "torso": (26, 0, 0), "torso@loc": (0, -0.05, 0.0), "arm_R": (10, 0, -30), "Clapper": (-20, 0, 0)})
    aim = mixed(brace, {"hips@loc": (0, -0.16, -0.16), "torso": (-72, 0, 0), "torso@loc": (0, -0.18, 0.16), "arm_R": (40, 0, -40), "forearm_R": (-20, 0, 0), "Clapper": (62, 0, 0), "Wheel": (-120, 0, 0), "Rope": (70, 0, 0)})
    aim2 = mixed(aim, {"torso": (-78, 0, 0), "torso@loc": (0, -0.24, 0.18), "Clapper": (70, 0, 0)})
    toll = mixed(brace, {"hips@loc": (0, 0.10, -0.12), "torso": (-66, 0, 0), "torso@loc": (0, 0.22, 0.12), "arm_R": (40, 0, -64), "forearm_R": (30, 0, -30), "Clapper": (112, 0, 0), "Wheel": (60, 0, 0), "Rope": (66, 0, 0)})
    ring = mixed(toll, {"torso": (-70, 0, 4), "Clapper": (76, 0, 20), "torso@loc": (0, 0.10, 0.14)})
    hit = {"torso": (-13, 6, 6), "hips@loc": (0, -0.05, -0.02), "Clapper": (34, 0, -20), "arm_R": (18, 0, -22), "forearm_R": (-20, 0, 0), "Rope": (20, 0, 0)}
    knee = {"hips@loc": (0, 0.04, -0.30), "torso": (16, 0, 14), "thigh_L": (-58, 0, 0), "shin_L": (104, 0, 0), "thigh_R": (-50, 0, 0), "shin_R": (100, 0, 0), "arm_R": (-40, 0, -34), "forearm_R": (-34, 0, 0), "Clapper": (-20, 0, -30)}
    # Mort : la cloche verse sur le flanc et roule d'un quart
    down = {"hips@loc": (0.25, 0.05, -0.36), "hips": (0, 0, 44), "torso": (4, 24, 38), "thigh_L": (-34, 0, 24), "shin_L": (50, 0, 0), "thigh_R": (-10, 0, 62), "shin_R": (30, 0, 0),
            "arm_R": (-20, 0, -168), "forearm_R": (0, 0, 0), "Clapper": (0, 0, -70), "Wheel": (80, 0, 0), "Rope": (0, 0, -90)}
    clips = {
        "idle": (2.4, [(0, rest), (0.3, idle), (0.7, idle2), (1, rest)]),
        "move": (1.0, [(0, waddle(1)), (0.25, waddle_up(1)), (0.5, waddle(-1)), (0.75, waddle_up(-1)), (1, waddle(1))]),
        "attack_windup": (0.75, [(0, rest), (0.65, back), (1, back2)]),
        "attack": (0.95, [(0, back2), (0.12, sweep), (0.24, thru), (0.5, thru), (1, rest)]),
        "overload_windup": (0.95, [(0, rest), (0.22, rear), (0.62, aim), (1, aim2)]),
        "overload": (1.1, [(0, aim2), (0.08, toll), (0.2, ring), (0.32, toll), (0.45, ring), (0.6, ring), (1, rest)]),
        "hit": (0.32, [(0, rest), (0.3, hit), (1, rest)]),
        "death": (1.3, [(0, rest), (0.15, hit), (0.42, knee), (0.72, down), (0.82, mixed(down, {"torso": (4, 24, 32)})), (1, down)]),
    }
    return B, rig, clips


# --- Glaneur ----------------------------------------------------------------------------------------------------------

def build_glaneur():
    B = Foe("glaneur", (1.0, 0.20, 0.08))
    # buste plié à angle droit sous la charge
    loft(B, [(0, 0.10, 0.86), (0, 0.04, 1.04), (0, -0.12, 1.26), (0, -0.30, 1.36)], [(0.19, 0.15), (0.23, 0.17), (0.27, 0.17), (0.13, 0.12)], "rag_dark", "torso", sides=10, res=2)
    for z, y in ((1.02, -0.12), (1.14, -0.20)):
        band(B, (0, y + 0.13, z), 0.245, 0.19, 0.045, "f_fer", "torso", sides=12, rot=(24, 0, 0))
    # tête : une pelle à charbon renversée, la lame en visière
    loft(B, [(0, -0.22, 1.47), (0, -0.40, 1.52), (0, -0.62, 1.45), (0, -0.84, 1.29)], [(0.13, 0.12), (0.20, 0.13), (0.255, 0.055), (0.24, 0.012)], "f_fer", "head", sides=12, power=4, up=(0, 0, 1))
    between(B, (0, -0.26, 1.50), (0, -0.05, 1.66), 0.035, "beam", "head", sides=6)
    loft(B, [(0, -0.34, 1.42), (0, -0.44, 1.34), (0, -0.46, 1.22)], [(0.13, 0.12), (0.12, 0.10), (0.06, 0.05)], "bell_in", "head", sides=8)
    for s in (-1, 1):
        sphere(B, 0.026, (0.065 * s, -0.545, 1.345), "glow", "head", u=6, v=4)
    rivets(B, [(x, -0.60, 1.505) for x in (-0.13, 0, 0.13)], (0, -0.2, 1), "needle", "head", r=0.018)

    # hotte de fer : lames verticales, cercles, fond plein ; plus large que lui
    lean = math.radians(17)
    base = Vector((0, 0.30, 0.86))
    ax = Vector((0, math.sin(lean), math.cos(lean)))
    side_y = Vector((0, math.cos(lean), -math.sin(lean)))
    top_h = 1.42

    def rr(t):
        return 0.27 + 0.35 * t ** 0.8

    def hp(a, t, k=1.0):
        return base + ax * (top_h * t) + Vector((math.cos(a), 0, 0)) * (rr(t) * k) + side_y * (math.sin(a) * rr(t) * 0.82 * k)
    shell(B, lambda u, v: hp(2 * math.pi * u, v * 0.80, 0.93), 14, 3, 0.0, "bell_in", "Hotte")
    prism(B, [(math.cos(2 * math.pi * i / 12) * 0.27, math.sin(2 * math.pi * i / 12) * 0.22) for i in range(12)], 0.04, "f_fer", "Hotte", be.mtx(tuple(base), (-17, 0, 0)))
    for i in range(12):
        a = 2 * math.pi * (i + 0.5) / 12
        loft(B, [hp(a, 0.0), hp(a, 0.5), hp(a, 1.0 + (0.05 if i % 3 else 0.12))], [(0.052, 0.014), (0.062, 0.014), (0.056, 0.012)], "f_rouille" if i % 2 else "f_fer", "Hotte", sides=4, power=6,
             up=tuple(Vector((math.cos(a), 0, 0)) + side_y * math.sin(a)))
    for t, w in ((0.16, 0.05), (0.52, 0.05), (0.93, 0.075)):
        c = base + ax * (top_h * t)
        band(B, tuple(c), rr(t) + 0.03, rr(t) * 0.82 + 0.03, w, "blackened", "Hotte", sides=16, rot=(-17, 0, 0))
    for s in (-1, 1):   # bretelles de chaîne
        chain(B, [(0.20 * s, 0.20, 1.52), (0.23 * s, -0.10, 1.44), (0.20 * s, -0.20, 1.20), (0.18 * s, 0.10, 1.00)], "f_fer", "torso", link=0.085, wire=0.018, sides=(6, 3))

    # débris : chacun change la silhouette du bord
    top = base + ax * top_h
    # 1 lame brisée plantée de travers
    d = (ax + Vector((0.42, 0, 0))).normalized()
    p = top + Vector((0.20, -0.05, 0))
    loft(B, [p - d * 0.35, p + d * 0.25, p + d * 0.52, p + d * 0.60], [(0.075, 0.016), (0.07, 0.016), (0.05, 0.014), (0.004, 0.004)], "needle", "Scrap1", sides=4, up=(0, -1, 0))
    # 2 roue dentée
    gear(B, 0.30, 10, 0.07, tuple(top + Vector((-0.24, 0.05, 0.10))), "f_rouille", "Scrap2", rot=(72, 20, 14), depth=0.2, hole=0.09)
    # 3 tuyau coudé
    q = top + Vector((-0.05, 0.22, -0.2))
    forge.pipe(B, [q, q + Vector((-0.05, 0.05, 0.46)), q + Vector((-0.16, 0.05, 0.66)), q + Vector((-0.40, 0.02, 0.70))], 0.062, "f_fer", "Scrap3", sides=8, flange="blackened", res=2)
    # 4 faux d'un Faucheur, la pointe en l'air
    f = top + Vector((0.22, 0.20, -0.1))
    loft(B, [f, f + Vector((0.05, 0.02, 0.42)), f + Vector((0.22, 0.0, 0.76)), f + Vector((0.52, -0.02, 0.90))], [(0.06, 0.018), (0.095, 0.018), (0.075, 0.016), (0.006, 0.006)], "f_fer", "Scrap4", sides=4, res=3, up=(0, -1, 0))
    # 5 plaque de Tank dressée derrière tout le reste
    m = be.mtx(tuple(top + Vector((-0.10, 0.26, 0.30))), (80, 6, 0))
    prism(B, [(-0.34, -0.5), (0.34, -0.5), (0.42, 0.10), (0.24, 0.52), (-0.20, 0.60), (-0.42, 0.18)], 0.06, "f_rouille", "Scrap5", m, bevel=0.015)

    # bras : long, l'un sur la bretelle, l'autre au croc
    sphere(B, 0.12, (0.27, -0.10, 1.34), "f_rouille", "arm_L", u=9, v=6)
    between(B, (0.27, -0.10, 1.34), (0.40, -0.18, 1.00), 0.065, "rag_dark", "arm_L", sides=7, r2=0.055)
    between(B, (0.40, -0.18, 1.00), (0.24, -0.36, 1.18), 0.06, "f_fer", "forearm_L", sides=7, r2=0.045)
    sphere(B, 0.075, (0.23, -0.37, 1.19), "blackened", "forearm_L", u=8, v=5)
    sphere(B, 0.12, (-0.27, -0.10, 1.34), "f_rouille", "arm_R", u=9, v=6)
    between(B, (-0.27, -0.10, 1.34), (-0.44, -0.16, 0.98), 0.065, "rag_dark", "arm_R", sides=7, r2=0.055)
    between(B, (-0.44, -0.16, 0.98), (-0.50, -0.50, 0.92), 0.06, "f_fer", "forearm_R", sides=7, r2=0.045)
    box(B, (0.12, 0.13, 0.13), (-0.50, -0.53, 0.92), "blackened", "forearm_R", bevel=0.03)
    # croc de chiffonnier : manche de bois, grand crochet de fer
    between(B, (-0.50, -0.42, 0.10), (-0.50, -0.60, 1.52), 0.030, "beam", "Croc", sides=6)
    loft(B, [(-0.50, -0.59, 1.45), (-0.50, -0.62, 1.66), (-0.50, -0.78, 1.82), (-0.50, -0.98, 1.76), (-0.50, -1.04, 1.58), (-0.50, -0.95, 1.46)], [0.045, 0.05, 0.052, 0.048, 0.034, 0.004], "needle", "Croc", sides=6, res=2, up=(1, 0, 0))
    # jambes maigres, haillons
    def leg(s):
        th, sn = ("thigh_L", "shin_L") if s > 0 else ("thigh_R", "shin_R")
        between(B, (0.13 * s, 0.10, 0.86), (0.18 * s, -0.02, 0.46), 0.085, "rag_dark", th, sides=8, r2=0.065)
        sphere(B, 0.08, (0.18 * s, -0.02, 0.46), "f_fer", sn, u=8, v=5)
        between(B, (0.18 * s, -0.02, 0.46), (0.19 * s, 0.07, 0.10), 0.060, "f_fer", sn, sides=8, r2=0.055)
        box(B, (0.16, 0.34, 0.11), (0.19 * s, -0.02, 0.055), "blackened", sn, bevel=0.03)
    mirror(leg)
    rag(B, 0.40, 0.46, (0, -0.07, 0.98), "rag_red", "rag", rot=(-6, 0, 0), teeth=4, curl=0.05, seed=5)
    rag(B, 0.46, 0.52, (0, 0.22, 0.98), "rag_dark", "hips", rot=(10, 0, 180), teeth=5, curl=0.05, seed=9)

    HB = tuple(base + ax * 0.55)
    bones = [("root", (0, 0, 0), None), ("hips", (0, 0.08, 0.88), "root"), ("torso", (0, 0.06, 0.98), "hips"), ("head", (0, -0.26, 1.42), "torso"),
             ("Hotte", HB, "torso"), ("arm_L", (0.27, -0.10, 1.34), "torso"), ("forearm_L", (0.40, -0.18, 1.00), "arm_L"),
             ("arm_R", (-0.27, -0.10, 1.34), "torso"), ("forearm_R", (-0.44, -0.16, 0.98), "arm_R"), ("Croc", (-0.50, -0.53, 0.92), "forearm_R"),
             ("rag", (0, -0.07, 0.98), "hips"), ("thigh_L", (0.13, 0.10, 0.86), "hips"), ("shin_L", (0.18, -0.02, 0.46), "thigh_L"),
             ("thigh_R", (-0.13, 0.10, 0.86), "hips"), ("shin_R", (-0.18, -0.02, 0.46), "thigh_R")]
    bones += [("Scrap%d" % i, tuple(top), "Hotte") for i in range(1, 6)]
    rig = be.make_rig(bones)
    rest = {}
    idle = {"torso": (4, 0, 0), "hips@loc": (0, 0, -0.03), "head": (-6, 16, 0), "Hotte": (-2, 0, 2), "arm_R": (4, 0, 0), "rag": (3, 0, 0)}
    idle2 = {"torso": (1, 4, 0), "head": (4, -18, 0), "Hotte": (1, 0, -2), "arm_R": (-3, 0, 0)}

    def trudge(ph):
        return {"hips@loc": (0.02 * ph, 0, -0.05), "hips": (4, 7 * ph, 0), "torso": (6, -5 * ph, 4 * ph), "head": (-6, 0, 0), "Hotte": (3, 0, -5 * ph), "rag": (-14, 0, 0),
                "thigh_L": (-32 * ph, 0, 0), "shin_L": (12 if ph > 0 else 34, 0, 0), "thigh_R": (32 * ph, 0, 0), "shin_R": (34 if ph > 0 else 12, 0, 0),
                "arm_R": (12 * ph, 0, 0), "forearm_R": (-16, 0, 0), "Croc": (-10 * ph, 0, 0)}

    def trudge_up(ph):
        return mixed(trudge(ph), {"hips@loc": (0.03 * ph, 0, 0.02), "Hotte": (-3, 0, 3 * ph), "thigh_L": (-8 * ph, 0, 0), "thigh_R": (8 * ph, 0, 0),
                                  "shin_L": (44 if ph < 0 else 14, 0, 0), "shin_R": (44 if ph > 0 else 14, 0, 0)})
    brace = {"thigh_L": (-30, 0, 0), "shin_L": (34, 0, 0), "thigh_R": (14, 0, 0), "shin_R": (22, 0, 0)}
    raise_ = mixed(brace, {"hips@loc": (0, -0.06, -0.08), "hips": (0, -16, 0), "torso": (-14, -26, 0), "head": (6, 30, 0), "arm_R": (-70, 0, -50), "forearm_R": (-10, 0, -20), "Croc": (46, 0, 0), "Hotte": (6, 0, 4)})
    raise2 = mixed(raise_, {"torso": (-18, -32, 0), "arm_R": (-84, 0, -58), "Croc": (56, 0, 0)})
    rake = mixed(brace, {"hips@loc": (0, 0.16, -0.14), "hips": (6, 4, 0), "torso": (16, 12, 0), "head": (-16, -10, 0), "arm_R": (-66, 0, -6), "forearm_R": (-6, 0, 0), "Croc": (102, 0, 0), "Hotte": (-8, 0, -4)})
    drag = mixed(brace, {"hips@loc": (0, 0.04, -0.12), "hips": (4, 20, 0), "torso": (12, 40, 0), "head": (-12, -28, 0), "arm_R": (-16, 0, 14), "forearm_R": (-30, 0, 0), "Croc": (84, 0, 0)})
    # Déverse : il ploie, puis plonge en avant ; la hotte lui passe par-dessus la tête
    sink = mixed(brace, {"hips@loc": (0, -0.10, -0.16), "torso": (-22, 0, 0), "head": (14, 0, 0), "Hotte": (-10, 0, 0), "arm_L": (-24, 0, 0), "arm_R": (30, 0, -14)})
    sink2 = mixed(sink, {"hips@loc": (0, -0.13, -0.20), "torso": (-27, 0, 0), "Hotte": (-13, 0, 0)})
    dump = mixed(brace, {"hips@loc": (0, 0.14, -0.14), "torso": (46, 0, 0), "head": (-26, 0, 0), "Hotte": (52, 0, 0), "Hotte@loc": (0, 0.10, 0.22), "arm_L": (-50, 0, -10), "arm_R": (30, 0, -30)})
    dump2 = mixed(dump, {"torso": (42, 0, 0), "Hotte": (58, 0, 5)})
    hit = {"torso": (-12, 8, 0), "hips@loc": (0, -0.05, -0.02), "head": (-18, 0, 8), "Hotte": (-9, 0, 6), "arm_R": (16, 0, -12)}
    knee = {"hips@loc": (0, 0.04, -0.36), "torso": (14, 0, 0), "head": (20, 0, 0), "thigh_L": (-60, 0, 0), "shin_L": (112, 0, 0), "thigh_R": (-54, 0, 0), "shin_R": (108, 0, 0), "arm_R": (-20, 0, -20), "Hotte": (8, 0, 0)}
    # Mort : écrasé par sa charge
    crushed = {"hips@loc": (0, 0.10, -0.62), "hips": (50, 0, 0), "torso": (34, 0, 5), "head": (-78, 16, 0), "thigh_L": (-104, 0, 12), "shin_L": (126, 0, 0), "thigh_R": (-96, 0, -16), "shin_R": (128, 0, 0),
               "arm_L": (-128, 0, 34), "arm_R": (-140, 0, -20), "Croc": (-34, 0, 0), "Hotte": (-8, 10, -14), "rag": (4, 0, 0)}
    clips = {
        "idle": (2.4, [(0, rest), (0.35, idle), (0.7, idle2), (1, rest)]),
        "move": (0.86, [(0, trudge(1)), (0.25, trudge_up(1)), (0.5, trudge(-1)), (0.75, trudge_up(-1)), (1, trudge(1))]),
        "attack_windup": (0.7, [(0, rest), (0.6, raise_), (1, raise2)]),
        "attack": (0.85, [(0, raise2), (0.12, rake), (0.3, rake), (0.5, drag), (1, rest)]),
        "dump_windup": (1.0, [(0, rest), (0.6, sink), (1, sink2)]),
        "dump": (1.2, [(0, sink2), (0.14, dump), (0.22, dump2), (0.30, dump), (0.38, dump2), (0.6, dump), (1, rest)]),
        "hit": (0.32, [(0, rest), (0.3, hit), (1, rest)]),
        "death": (1.2, [(0, rest), (0.16, hit), (0.42, knee), (0.74, crushed), (0.82, mixed(crushed, {"Hotte": (-14, 10, -10)})), (1, crushed)]),
    }
    return B, rig, clips


BUILDS = {"arpenteur": build_arpenteur, "bourdon": build_bourdon, "glaneur": build_glaneur}


def grounded(add_clips):
    """Remonte ou descend le bassin de chaque pose clé pour que le corps touche le sol sans y entrer. Les bras, le croc et
    ce qui pend ne comptent pas : c'est leur pose qu'il faut corriger, elle est signalée."""
    def lowest(rig, pose, free):
        for pb in rig.pose.bones:
            pb.rotation_mode, pb.location, pb.rotation_quaternion = "QUATERNION", (0, 0, 0), (1, 0, 0, 0)
        for key, v in pose.items():
            bone, _, chan = key.partition("@")
            if chan == "loc":
                rig.pose.bones[bone].location = (v[0], v[2], v[1])
            elif not chan:
                rig.pose.bones[bone].rotation_quaternion = be.local_quat(*v)
        bpy.context.view_layer.update()
        body = next(o for o in rig.children if o.type == "MESH")
        names = [g.name for g in body.vertex_groups]
        posed = body.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
        z, tips = {}, {}
        for v, flat in zip(posed.vertices, body.data.vertices):
            bone, at = names[flat.groups[0].group], body.matrix_world @ v.co
            if at.z < z.get(bone, 9.0):
                z[bone], tips[bone] = at.z, at.x
        return min(h for b, h in z.items() if b not in free), min((h, b) for b, h in z.items()), tips

    def halfway(a, b):
        return {k: tuple((p + q) / 2 for p, q in zip(a.get(k, (0, 0, 0)), b.get(k, (0, 0, 0)))) for k in {*a, *b}}

    def add(rig, clips, interp=None):
        rest = lowest(rig, {}, ())[2]
        for name, (length, keys) in clips.items():
            free = ("arm_L", "arm_R", "forearm_L", "forearm_R", "Croc", "Clapper", "Rope", "Wheel", "Rag", "Chain", "Plumb")
            out = []
            if name == "move":   # la jambe tourne d'une pose à l'autre : son bout décrit un arc, le bassin doit le suivre
                keys = [k for (t0, a), (t1, b) in zip(keys, keys[1:]) for k in ((t0, a), ((t0 + t1) / 2, halfway(a, b)))] + keys[-1:]
            for t, pose in keys:
                low, worst, tips = lowest(rig, pose, free)
                x, y, z = pose.get("hips@loc", (0, 0, 0))
                if name == "move" and "leg_L" in tips:   # il pivote autour de la pointe plantée, pas autour de lui-même
                    held = [b for b, on in (("leg_L", t <= 0.5 or t == 1), ("leg_R", t >= 0.5 or t == 0)) if on]
                    x -= sum(tips[b] - rest[b] for b in held) / len(held)
                out.append((t, {**pose, "hips@loc": (x, y, z - low)}))
                if worst[0] - min(low, 0) < -0.06:
                    print("SOUS LE SOL %s %.2f : %s à %.2f m" % (name, t, worst[1], worst[0] - low))
            clips[name] = (length, out)
        for pb in rig.pose.bones:
            pb.location, pb.rotation_quaternion = (0, 0, 0), (1, 0, 0, 0)
        # Le compas marche comme un métronome : la pointe plantée recule à vitesse constante, sinon elle patine
        add_clips(rig, clips, interp or ({"move": {"*": "LINEAR"}} if "leg_L" in rig.pose.bones else None))
    return add


def light_up(path):
    """Le maître d'Unreal multiplie la lueur par une texture (noire par défaut) : la matière « lueur » reçoit une image
    blanche, sa couleur reste dans les facteurs."""
    import json
    import struct
    import tempfile
    from glb_add_relief import CHUNK_BIN, CHUNK_JSON, GLB_MAGIC, add_image, pad4, read_glb
    gltf, binary = read_glb(path)
    white = bpy.data.images.new("blanc", 8, 8, alpha=False)
    white.generated_color = (1, 1, 1, 1)
    with tempfile.TemporaryDirectory() as folder:
        white.filepath_raw, white.file_format = os.path.join(folder, "blanc.png"), "PNG"
        white.save()
        binary, index = add_image(gltf, binary, white.filepath_raw, "blanc")
    for mat in gltf["materials"]:
        if mat["name"].endswith("_lueur"):
            mat["emissiveTexture"] = {"index": index}
            mat["pbrMetallicRoughness"]["baseColorTexture"] = {"index": index}
    binary = pad4(binary)
    gltf["buffers"][0]["byteLength"] = len(binary)
    js = pad4(json.dumps(gltf, separators=(",", ":")).encode("utf-8"), b" ")
    with open(path, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, 28 + len(js) + len(binary)))
        f.write(struct.pack("<II", len(js), CHUNK_JSON) + js + struct.pack("<II", len(binary), CHUNK_BIN) + binary)


def main():
    args = sys.argv[1:]
    shots = args[args.index("--preview") + 1:] if "--preview" in args else None
    wanted = [a for a in args if a in BUILDS] or list(BUILDS)
    be.add_clips = grounded(be.add_clips)
    for key in wanted:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        ep._IMAGES.clear()
        bpy.context.scene.render.fps = be.FPS
        B, rig, clips = BUILDS[key]()
        if shots is not None:
            forge.preview(B, rig, clips, shots or ["face@", "dos@"], size_px=560, samples=8)
        else:
            path = os.path.join(OUT, "enm_%s.glb" % key)
            be.finish(B, rig, clips, path)
            light_up(path)


if __name__ == "__main__":
    main()
