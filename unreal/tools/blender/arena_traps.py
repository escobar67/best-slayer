"""Pièges que les boss laissent dans l'arène (« L'arène se transforme après chaque boss »), en géométrie procédurale.

Matières CC0 de la Fonderie et ateliers repris d'event_props. Règles du jeu : unreal/BestSlayer/Data/arena_mue.json.

Partis pris (pas la presse d'usine qui monte et descend, ni la flaque plate, ni la bobine de savant fou) :
- Marteau du Contremaître : un martinet de forge à bascule. Un seul bras de fonte sur deux jumelles de pierre, tête
  coiffée des dents de sa masse, contrepoids à chaîne : on voit où il va tomber parce que le bras y pointe déjà.
- Fosse de la Mère-Crachat : le dallage crevé par-dessous, dalles relevées comme une gencive, crocs de travers, acide
  épais croûté. Contour irrégulier, jamais un rond.
- Pylône de l'Astrarique : un diapason. Deux lames de fer inégales sorties du sol, trois roues d'horloge embrochées
  entre elles, l'éclair part de la fourche.

Usage :  python3 unreal/tools/blender/arena_traps.py [socle|bras|fosse|pylone ...] [--preview]   (« peindre » : la lueur seule)
Sortie : unreal/tools/props/prp_mue_<id>.glb (mètres, avant vers +Z glTF = Blender -Y).
Origine au sol, sauf le bras : son origine est l'axe de bascule (PIVOT_M au-dessus du sol), bras tendu vers l'avant.
"""
import math
import os
import random
import sys

import bpy  # noqa: F401  (à charger avant bmesh)
import bmesh

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import event_props as ep  # noqa: E402
from event_props import be, bolt, box, chain, cyl, forge, gear, loft, prism, spike, sphere, band, between  # noqa: E402

PIVOT_M = 1.45   # même valeur dans ABSArenaShift (hauteur de l'axe de bascule)
ARM_M = 3.7      # arena_mue.json > contremaitre > arm_m
PIT_M = 2.1      # arena_mue.json > mere_crachat > radius_m

be.KINDS.update({"acide_epais": ((0.10, 0.16, 0.05), 0.0, 0.0), "acide_croute": ((0.115, 0.125, 0.085), 0.0, 0.5),
                 "croc": ((0.40, 0.37, 0.29), 0.0, 0.6), "os": ((0.62, 0.53, 0.38), 0.0, 0.3), "cuivre": ((0.36, 0.25, 0.18), 0.10, 1.0)})
ep.pbr_bake.SURF.update({"acide_epais": (0.22, 0.0, "smooth"), "acide_croute": (0.85, 0.0, "leather"),
                         "croc": (0.60, 0.0, "smooth"), "os": (0.70, 0.0, "smooth"), "cuivre": (0.45, 0.9, "metal")})


def slab(B, x, y, size, yaw, tilt, z, seed, kind="f_pierre", thick=0.16):
    """Dalle de sol cassée : polygone irrégulier épais, basculé autour de son bord."""
    rnd = random.Random(seed)
    n = rnd.choice((5, 6, 6, 7))
    pts = [(math.cos(math.tau * i / n) * size * rnd.uniform(0.72, 1.12),
            math.sin(math.tau * i / n) * size * rnd.uniform(0.60, 1.0)) for i in range(n)]
    prism(B, pts, thick, kind, "root", be.mtx((x, y, z), (tilt, 0, yaw)), bevel=0.02)


# --- Marteau du Contremaître ------------------------------------------------------------------------------------------
def build_socle():
    """Deux jumelles de pierre cerclées, axe de fonte, cliquet, enclume de blocage à l'arrière et sol soulevé."""
    B = ep.Prop("mue_marteau_socle", (1.0, 0.35, 0.1))
    B.tex = 2048
    rnd = random.Random(11)
    for i in range(9):   # le socle a poussé au travers du dallage
        a = math.tau * (i + 0.3) / 9
        slab(B, math.cos(a) * 1.0, math.sin(a) * 1.02, rnd.uniform(0.30, 0.44), math.degrees(a) + 90,
             rnd.uniform(16, 34), rnd.uniform(0.06, 0.14), 40 + i, "f_pierre")
    box(B, (1.55, 1.35, 0.26), (0, 0.05, 0.17), "f_pierre", "root", bevel=0.05, taper=(0.92, 0.92))
    for s in (-1, 1):
        # jumelle : massive en bas, inclinée vers l'arrière, taillée en épaule sous l'axe
        prof = [(-0.52, 0.0), (0.62, 0.0), (0.50, 0.62), (0.34, 1.16), (0.24, 1.62), (-0.02, 1.80), (-0.26, 1.62),
                (-0.30, 1.12), (-0.40, 0.55)]
        prism(B, prof, 0.34, "f_pierre", "root", be.mtx((s * 0.53, 0.0, 0.24), (90, 0, 90)), bevel=0.035)
        # joue de fonte rivetée et palier
        plate = [(-0.22, 0.72), (0.26, 0.72), (0.24, 1.44), (0.0, 1.62), (-0.22, 1.44)]
        prism(B, plate, 0.07, "f_fer", "root", be.mtx((s * 0.725, 0.0, 0.10), (90, 0, 90)), bevel=0.012)
        for y, z in ((-0.15, 0.92), (0.17, 0.92), (-0.15, 1.20), (0.17, 1.20)):
            bolt(B, (s * 0.775, y, z), 0.035, "f_rouille", "root", axis="x")
        cyl(B, 0.235, 0.16, (s * 0.78, 0, PIVOT_M), "f_fer", "root", rot=(0, 90, 0), sides=10, bevel=0.02)
        cyl(B, 0.13, 0.24, (s * 0.84, 0, PIVOT_M), "f_rouille", "root", rot=(0, 90, 0), sides=6, bevel=0.015)
        for z, d in ((0.52, 1.06), (0.86, 0.90)):   # cerclages
            box(B, (0.42, d, 0.075), (s * 0.53, 0.06, z), "f_rouille", "root", bevel=0.012)
    cyl(B, 0.10, 1.5, (0, 0, PIVOT_M), "f_fer", "root", rot=(0, 90, 0), sides=12, bevel=0.0)
    # grand cliquet sur le flanc droit, dents couchées : la machine qui remonte le bras
    gear(B, 0.40, 13, 0.09, (0.90, 0.0, PIVOT_M), "f_rouille", "root", rot=(0, 90, 0), depth=0.18)
    between(B, (0.92, 0.60, 0.62), (0.92, 0.30, 1.62), 0.05, "f_fer", "root", sides=6)
    # tas de charge entre les jumelles, chaîne lâche
    box(B, (0.62, 0.42, 0.42), (0, 0.42, 0.50), "f_fer", "root", bevel=0.05, taper=(0.8, 0.7))
    chain(B, [(-0.80, 0.45, 1.05), (-0.95, 0.62, 0.55), (-1.02, 0.50, 0.16), (-1.10, 0.05, 0.12)], "f_fer", "root",
          link=0.13, wire=0.026)
    return B


def build_bras():
    """Bras de bascule : fût de fonte nervuré, tête de masse dentée à l'avant, contrepoids à l'arrière."""
    B = ep.Prop("mue_marteau_bras", (1.0, 0.35, 0.1))
    head = -ARM_M   # avant = -Y
    # fût : section haute près de l'axe, qui s'affine vers la tête
    loft(B, [(0, 1.05, 0.02), (0, 0.0, 0.0), (0, -1.6, 0.02), (0, head + 0.45, 0.0)],
         [(0.15, 0.19), (0.20, 0.30), (0.15, 0.22), (0.17, 0.21)], "f_fer", "root", sides=16, power=5, res=3,
         up=(0, 0, 1))
    for y, r in ((-0.42, (0.225, 0.32)), (-1.25, (0.195, 0.27)), (-2.1, (0.18, 0.25)), (-2.75, (0.19, 0.25))):
        band(B, (0, y, 0.01), r[0], r[1], 0.13, "f_rouille", "root", axis="y", power=5, sides=16)
    cyl(B, 0.33, 0.52, (0, 0, 0), "f_fer", "root", rot=(0, 90, 0), sides=14, bevel=0.03)
    for s in (-1, 1):   # tirants de part et d'autre
        between(B, (s * 0.24, -0.25, 0.22), (s * 0.24, head + 0.55, 0.12), 0.035, "f_rouille", "root", sides=6)
    # tête : bloc de fonte entaillé, panne large et dents (la masse du Contremaître), bas à hauteur du sol
    drop = -PIVOT_M
    box(B, (0.98, 0.86, 0.72), (0, head, -0.22), "f_fer", "root", bevel=0.09, taper=(0.82, 0.80))
    box(B, (1.20, 1.02, 0.34), (0, head, -0.72), "f_rouille", "root", bevel=0.06)
    box(B, (1.08, 0.92, 0.36), (0, head, drop + 0.38), "f_fer", "root", bevel=0.05)
    for ix in (-1, 0, 1):
        for iy in (-1, 1):
            spike(B, (ix * 0.36, head + iy * 0.25, drop + 0.26), (ix * 0.40, head + iy * 0.29, drop), 0.17, "f_fer",
                  "root", sides=4, power=8)
    # arêtes d'os : la pierre claire des pièges, pour que la tête noire se découpe sur la nuit et la Fonderie
    for z, wide, deep, t in ((-0.54, 1.20, 1.02, 0.085), (drop + 0.215, 1.09, 0.93, 0.075)):
        for s in (-1, 1):
            box(B, (wide + t, t, t), (0, head + s * deep / 2, z), "os", "root", bevel=0.018)
            box(B, (t, deep, t), (s * wide / 2, head, z), "os", "root", bevel=0.018)
    for s in (-1, 1):
        for y in (-0.33, 0.33):
            bolt(B, (s * 0.61, head + y, -0.72), 0.055, "f_fer", "root", axis="x")
        # cornes de fonte de la tête : la silhouette pointe, on lit le sens de chute à 15 m
        spike(B, (s * 0.36, head - 0.05, 0.10), (s * 0.72, head - 0.18, 0.56), 0.13, "os", "root", sides=6,
              bend=(s * 0.09, 0, -0.03))
    # contrepoids : trois disques de fonte dépareillés
    for y, r in ((0.78, 0.36), (0.96, 0.46), (1.16, 0.40)):
        cyl(B, r, 0.15, (0, y, -0.06), "f_rouille" if r > 0.42 else "f_fer", "root", rot=(90, 0, 0), sides=9, bevel=0.02)
    bolt(B, (0, 1.27, -0.02), 0.10, "f_fer", "root", axis="y")
    chain(B, [(0, 1.10, -0.44), (0.05, 1.16, -0.80), (0.02, 1.12, -1.02)], "f_fer", "root", link=0.13, wire=0.026)
    return B


# --- Fosse de la Mère-Crachat -----------------------------------------------------------------------------------------
def pit_edge(a):
    """Rayon du trou selon l'angle : irrégulier, toujours dans ce qui blesse (0,86 à 1,0 fois le rayon)."""
    return PIT_M * (0.93 + 0.045 * math.sin(3 * a + 0.7) + 0.025 * math.sin(5 * a + 2.1))


def build_fosse():
    """Dallage crevé : gencive de dalles relevées vers l'extérieur, crocs, acide croûté et bulles."""
    B = ep.Prop("mue_fosse", (0.42, 0.86, 0.10))
    B.glow_strength = 1.6
    rnd = random.Random(23)
    # acide : nappe bosselée, bord irrégulier (jamais un disque plat), plus basse que les dalles
    bm = bmesh.new()
    rings, seg = 9, 40
    grid = []
    for r in range(rings + 1):
        row = []
        for s in range(seg):
            a = math.tau * s / seg
            k = r / rings
            rad = pit_edge(a) * k
            x, y = math.cos(a) * rad, math.sin(a) * rad
            z = 0.055 + 0.030 * math.sin(3.1 * x + 1.3 * y) * math.cos(2.3 * y) + 0.02 * math.sin(6.0 * y - x)
            row.append(bm.verts.new((x, y, z)))
        grid.append(row)
    for r in range(rings):
        for s in range(seg):
            t = (s + 1) % seg
            if r == 0:
                if s == 0:
                    continue
                if s < seg - 1:
                    bm.faces.new((grid[0][0], grid[1][s], grid[1][t]))
                else:
                    bm.faces.new((grid[0][0], grid[1][s], grid[1][0]))
            else:
                bm.faces.new((grid[r][s], grid[r + 1][s], grid[r + 1][t], grid[r][t]))
    bm.faces.new((grid[0][0], grid[1][0], grid[1][1]))
    bmesh.ops.delete(bm, geom=[v for v in grid[0][1:]], context="VERTS")
    B.add_bm(bm, "acide_epais", "root", smooth=True)
    # croûtes qui flottent et filets clairs entre elles
    for i in range(26):
        a, k = rnd.uniform(0, math.tau), math.sqrt(rnd.uniform(0.02, 0.80))
        rad = pit_edge(a) * k
        slab(B, math.cos(a) * rad, math.sin(a) * rad, rnd.uniform(0.16, 0.40), rnd.uniform(0, 360), rnd.uniform(-4, 4),
             0.085, 300 + i, "acide_croute", thick=0.05)
    for i in range(16):   # bulles : grosses et mates, quelques-unes crevées et vives
        a, k = rnd.uniform(0, math.tau), math.sqrt(rnd.uniform(0.0, 0.75))
        rad, r = pit_edge(a) * k, rnd.uniform(0.05, 0.17)
        sphere(B, r * (0.55 if i % 3 == 0 else 1.0), (math.cos(a) * rad, math.sin(a) * rad, 0.07), "glow" if i % 3 == 0 else "acide_epais", "root",
               scale=(1, 1, 0.6), u=12, v=7)
    # gencive : deux rangs de dalles, relevées vers l'extérieur
    n = 15
    for i in range(n):
        a = math.tau * (i + rnd.uniform(-0.18, 0.18)) / n
        rad = pit_edge(a) + 0.14
        slab(B, math.cos(a) * rad, math.sin(a) * rad, rnd.uniform(0.36, 0.52), math.degrees(a) + 90,
             rnd.uniform(18, 36), rnd.uniform(0.08, 0.15), 100 + i, "f_pierre", 0.15)
    for i in range(12):
        a = math.tau * (i + 0.5 + rnd.uniform(-0.3, 0.3)) / 12
        rad = pit_edge(a) + rnd.uniform(0.38, 0.52)
        slab(B, math.cos(a) * rad, math.sin(a) * rad, rnd.uniform(0.18, 0.28), rnd.uniform(0, 360), rnd.uniform(4, 12),
             0.02, 200 + i, "f_pierre", 0.12)
    # crocs : penchés vers le centre, tailles inégales, groupés en trois mâchées
    for start in (0.4, 2.35, 4.6):
        for j in range(5):
            a = start + j * 0.20
            base, tip = pit_edge(a) + 0.02, pit_edge(a) - rnd.uniform(0.18, 0.34)
            h = (0.42, 0.62, 0.78, 0.55, 0.36)[j]
            spike(B, (math.cos(a) * base, math.sin(a) * base, 0.02), (math.cos(a) * tip, math.sin(a) * tip, h),
                  0.05 + h * 0.09, "croc", "root", sides=7, bend=(math.cos(a) * 0.09, math.sin(a) * 0.09, 0))
    return B


# --- Pylône de l'Astrarique -------------------------------------------------------------------------------------------
def build_pylone():
    """Diapason d'horloge : deux lames inégales, trois roues embrochées, collier de cuivre, sol fendu."""
    B = ep.Prop("mue_pylone", (0.42, 0.72, 1.0))
    B.glow_strength = 2.0
    rnd = random.Random(31)
    for i in range(7):
        a = math.tau * (i + 0.2) / 7
        slab(B, math.cos(a) * 0.62, math.sin(a) * 0.60, rnd.uniform(0.22, 0.34), math.degrees(a) + 90,
             rnd.uniform(18, 40), rnd.uniform(0.04, 0.10), 500 + i, "f_pierre", 0.13)
    loft(B, [(0, 0, 0.0), (0, 0, 0.34), (0, 0, 0.70), (0, 0, 0.92)], [(0.44, 0.36), (0.36, 0.29), (0.25, 0.20),
         (0.30, 0.22)], "f_pierre", "root", sides=16, power=5, res=2)
    band(B, (0, 0, 0.30), 0.40, 0.33, 0.09, "f_fer", "root", power=5, sides=16)
    band(B, (0, 0, 0.74), 0.28, 0.225, 0.10, "f_rouille", "root", power=5, sides=16)
    # les deux lames : sections de lame (minces), la gauche plus haute et brisée
    for s, top in ((-1, 3.35), (1, 2.85)):
        loft(B, [(s * 0.10, 0, 0.84), (s * 0.34, 0, 1.12), (s * 0.40, 0, 1.75), (s * 0.35, 0, top - 0.35),
                 (s * 0.27, 0, top)], [(0.10, 0.17), (0.085, 0.19), (0.075, 0.17), (0.06, 0.12), (0.015, 0.03)],
             "f_fer", "root", sides=10, power=3, res=3)
        for z in (1.25, 1.95):
            band(B, (s * (0.36 if z < 1.5 else 0.39), 0, z), 0.10, 0.205, 0.07, "cuivre", "root", power=3, sides=12)
    # roues embrochées entre les lames : tailles et inclinaisons différentes
    for z, r, teeth, tilt, kind in ((1.32, 0.27, 11, 8, "f_rouille"), (1.72, 0.33, 15, -11, "cuivre"),
                                    (2.10, 0.24, 9, 14, "f_rouille")):
        gear(B, r, teeth, 0.07, (0, 0, z), kind, "root", rot=(tilt, tilt * 0.6, 0), depth=0.16, hole=0.10)
    between(B, (0, 0, 0.90), (0, 0, 2.36), 0.045, "f_fer", "root", sides=8)
    # l'âme : fuseau vif au creux de la fourche, là où l'éclair s'accroche (ARC_Z_M dans ABSArenaShift)
    loft(B, [(0, 0, 2.30), (0, 0, 2.46), (0, 0, 2.62)], [0.02, 0.075, 0.012], "glow", "root", sides=8)
    return B


# --- Porte des vagues -------------------------------------------------------------------------------------------------
GATE_X = 1.76     # axe d'un pilier (ABSMatchMarker : 176 cm)
GATE_SPRING = 2.25


def ogive(half, spring, rise, n):
    """Moitié droite d'un arc brisé, de la naissance (half, spring) à la pointe (0, spring + rise)."""
    r = (half * half + rise * rise) / (2 * half)
    a1 = math.asin(min(rise / r, 1.0))
    return [(half - r + r * math.cos(a1 * i / n), spring + r * math.sin(a1 * i / n)) for i in range(n + 1)]


def build_porte():
    """Porte de fonderie gothique que les vagues forcent : piliers appareillés, arc brisé dont la clé a sauté, ferrures
    de forge et rails de fer où court la lumière. L'ouverture (3 m) reste vide : le jeu y tend son rideau."""
    B = ep.Prop("porte_vague", (0.62, 0.78, 0.81))
    B.tex = 2048
    rnd = random.Random(31)
    for s in (-1, 1):
        x = s * GATE_X
        box(B, (0.98, 1.06, 0.20), (x, 0, 0.10), "f_pierre", "root", bevel=0.035)
        box(B, (0.80, 0.88, 0.24), (x, 0, 0.31), "f_pierre", "root", bevel=0.04, taper=(0.86, 0.86))
        z = 0.42
        for i, h in enumerate((0.44, 0.38, 0.46, 0.36, 0.25)):   # assises de hauteurs inégales, joints ouverts
            w = 0.60 + rnd.uniform(-0.02, 0.025)
            box(B, (w, 0.66 + rnd.uniform(-0.02, 0.03), h - 0.014), (x + s * rnd.uniform(-0.006, 0.014), rnd.uniform(-0.012, 0.012), z + h / 2),
                "f_pierre", "root", bevel=0.028, rot=(0, 0, rnd.uniform(-1.2, 1.2)))
            z += h
        # contrefort à deux ressauts sur le flanc extérieur
        box(B, (0.34, 0.46, 1.30), (x + s * 0.42, 0, 0.85), "f_pierre", "root", bevel=0.03, taper=(0.72, 0.86))
        box(B, (0.26, 0.38, 0.62), (x + s * 0.36, 0, 1.76), "f_pierre", "root", bevel=0.03, taper=(0.5, 0.8))
        # imposte moulurée
        box(B, (0.80, 0.84, 0.10), (x, 0, z + 0.05), "f_pierre", "root", bevel=0.03)
        box(B, (0.72, 0.76, 0.08), (x, 0, z + 0.14), "f_pierre", "root", bevel=0.02)
        # pinacle : fût, gable et flèche ; celui de droite est cassé
        box(B, (0.40, 0.42, 0.62), (s * 1.98, 0, z + 0.48), "f_pierre", "root", bevel=0.025, taper=(0.9, 0.9))
        box(B, (0.50, 0.52, 0.07), (s * 1.98, 0, z + 0.80), "f_pierre", "root", bevel=0.02)
        if s < 0:
            spike(B, (s * 1.98, 0, z + 0.82), (s * 1.99, 0.01, z + 1.62), 0.20, "f_pierre", "root", sides=4, power=3)
            for k in range(3):   # crochets de la flèche
                for f in (-1, 1):
                    spike(B, (s * 1.98 + f * (0.15 - 0.035 * k), 0, z + 0.95 + 0.18 * k),
                          (s * 1.98 + f * (0.25 - 0.04 * k), 0, z + 1.03 + 0.18 * k), 0.035, "f_pierre", "root", sides=5)
        else:
            box(B, (0.30, 0.30, 0.26), (s * 1.97, 0.02, z + 0.94), "f_pierre", "root", bevel=0.05, taper=(0.55, 0.8), rot=(7, -9, 12))
        # rails de fer devant et derrière : la lumière du jeu passe dans la rainure (x = 172 cm)
        for f in (-1, 1):
            for dx in (-0.075, 0.075):
                box(B, (0.045, 0.055, 1.86), (s * 1.72 + dx, f * 0.36, 1.36), "f_fer", "root", bevel=0.010)
            for zz in (0.50, 1.02, 1.70, 2.22):
                box(B, (0.34, 0.05, 0.085), (s * 1.72, f * 0.385, zz), "f_rouille", "root", bevel=0.012)
                for dx in (-0.12, 0.12):
                    bolt(B, (s * 1.72 + dx, f * 0.415, zz), 0.022, "f_fer", "root", axis="y")
        # frettes de forge qui ceinturent le pilier
        for zz in (0.86, 1.92):
            box(B, (0.67, 0.73, 0.06), (x, 0, zz), "f_rouille", "root", bevel=0.010)
        # arc : claveaux taillés, un vide à la clé
        inner = ogive(1.47, GATE_SPRING + 0.12, 1.12, 6)
        outer = ogive(1.98, GATE_SPRING + 0.12, 1.66, 6)
        for i in range(6):
            a, b, c, d = inner[i], inner[i + 1], outer[i + 1], outer[i]
            if i == 5:   # la clé a sauté : dernier claveau rogné
                b = (a[0] + (b[0] - a[0]) * 0.72, a[1] + (b[1] - a[1]) * 0.72)
                c = (d[0] + (c[0] - d[0]) * (0.55 if s < 0 else 0.80), d[1] + (c[1] - d[1]) * (0.55 if s < 0 else 0.80))
            m = ((a[0] + b[0] + c[0] + d[0]) / 4, (a[1] + b[1] + c[1] + d[1]) / 4)
            pts = [((p[0] - m[0]) * 0.975, (p[1] - m[1]) * 0.975) for p in (a, d, c, b)]
            pts = [(s * px, py) for px, py in pts]
            if s < 0:
                pts.reverse()
            deep = 0.60 + rnd.uniform(-0.03, 0.04)
            prism(B, pts, deep, "f_pierre", "root", be.mtx((s * m[0], deep / 2 + rnd.uniform(-0.015, 0.015), m[1]), (90, 0, 0)), bevel=0.022)
        # nervure de fer sous l'arc, rivetée
        rib = ogive(1.40, GATE_SPRING + 0.10, 1.06, 7)
        for i, (p, q) in enumerate(zip(rib[:-1], rib[1:])):
            if i < 6:
                between(B, (s * p[0], 0, p[1]), (s * q[0], 0, q[1]), 0.045, "f_fer", "root", sides=6)
        spike(B, (s * rib[6][0], 0, rib[6][1]), (s * (rib[6][0] - 0.05), 0, rib[6][1] - 0.20), 0.045, "f_fer", "root", sides=6)
    # agrafe tordue qui tient encore les deux moitiés, chaînes rompues
    chain(B, [(-0.80, -0.35, 3.44), (-0.44, -0.37, 3.17), (0.02, -0.37, 3.06), (0.46, -0.37, 3.18), (0.80, -0.35, 3.46)], "f_rouille", "root", link=0.13, wire=0.024)
    chain(B, [(1.16, -0.35, 3.08), (1.14, -0.37, 2.74), (1.17, -0.37, 2.44)], "f_rouille", "root", link=0.12, wire=0.022)
    for px, pz in ((-0.80, 3.46), (0.80, 3.48), (1.16, 3.10)):   # pitons plantés dans les claveaux
        bolt(B, (px, -0.34, pz), 0.055, "f_fer", "root", axis="y")
    # éclats de la clé tombés de part et d'autre du passage
    for i, (px, py, sz) in enumerate(((-1.22, -0.62, 0.17), (1.16, 0.58, 0.20), (1.30, -0.74, 0.12), (-1.10, 0.70, 0.13))):
        slab(B, px, py, sz, 40 * i, rnd.uniform(-14, 18), 0.05, 70 + i, "f_pierre", sz * 0.75)
    return B


BUILDS = {"socle": ("prp_mue_marteau_socle", build_socle), "bras": ("prp_mue_marteau_bras", build_bras),
          "fosse": ("prp_mue_fosse", build_fosse), "pylone": ("prp_mue_pylone", build_pylone),
          "porte": ("prp_porte_vague", build_porte)}

def paint_glow(path, cold, hot, seed):
    """Peint la lueur : froide par plaques, vive par veines. Sans carte, Unreal l'éteint (check_models.py)."""
    import io
    import json
    import struct
    import numpy as np
    from PIL import Image
    raw = open(path, "rb").read()
    size = struct.unpack("<I", raw[12:16])[0]
    doc, blob = json.loads(raw[20:20 + size]), bytearray(raw[28 + size:])
    index = next(i for i, m in enumerate(doc["materials"]) if m["name"].endswith("_lueur"))
    mat = doc["materials"][index]
    if "emissiveTexture" in mat:
        return
    # dépliage posé sur la forme : la carte se répète, les veines courent d'une bulle à l'autre
    for prim in (p for mesh in doc["meshes"] for p in mesh["primitives"] if p["material"] == index):
        def view(key, width):
            acc = doc["accessors"][prim["attributes"][key]]
            bv = doc["bufferViews"][acc["bufferView"]]
            assert acc["componentType"] == 5126 and bv.get("byteStride", width * 4) == width * 4
            return np.frombuffer(blob, "<f4", acc["count"] * width, bv.get("byteOffset", 0) + acc.get("byteOffset", 0)).reshape(-1, width)
        pos, uv = view("POSITION", 3), view("TEXCOORD_0", 2)
        uv[:] = np.stack([pos[:, 0] * 2.1 + pos[:, 1] * 1.3, pos[:, 2] * 2.1 - pos[:, 1] * 1.7], 1)
    n, rng = 256, np.random.default_rng(seed)
    del pos, uv
    blob = bytearray(blob)   # copie : numpy tient encore l'ancienne
    y, x = np.mgrid[0:n, 0:n] / n * math.tau
    wave = sum(np.sin(a * x + b * y + rng.uniform(0, math.tau)) / math.hypot(a, b)
               for a, b in ((1, 2), (3, -1), (2, 5), (-5, 3), (7, 4), (4, -9)))   # entiers : la carte se raccorde
    vein = np.clip(1.0 - np.abs(wave) * 1.5, 0, 1)[..., None] ** 1.6
    lin = np.array(cold) * (1 - vein) + np.array(hot) * vein
    image = Image.fromarray((np.clip(lin, 0, 1) ** (1 / 2.2) * 255).astype("uint8"))
    data = io.BytesIO()
    image.save(data, "PNG")
    blob += b"\0" * (-len(blob) % 4)
    doc["bufferViews"].append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data.getvalue())})
    blob += data.getvalue()
    blob += b"\0" * (-len(blob) % 4)
    doc["images"].append({"name": mat["name"], "mimeType": "image/png", "bufferView": len(doc["bufferViews"]) - 1})
    doc["textures"].append({"source": len(doc["images"]) - 1, "sampler": 0})
    ref = {"index": len(doc["textures"]) - 1}
    mat["pbrMetallicRoughness"].update(baseColorTexture=ref, baseColorFactor=[1, 1, 1, 1])
    mat.update(emissiveTexture=ref, emissiveFactor=[1, 1, 1])
    doc["buffers"][0]["byteLength"] = len(blob)
    text = json.dumps(doc, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 28 + len(text) + len(blob)))
        f.write(struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(blob), 0x004E4942) + blob)


GLOWS = {"prp_mue_fosse": ((0.030, 0.140, 0.004), (0.34, 0.95, 0.03), 3),
         "prp_mue_pylone": ((0.020, 0.090, 0.42), (0.45, 0.80, 1.0), 5)}


def paint_all():
    for name, glow in GLOWS.items():
        path = os.path.join(HERE, "..", "props", name + ".glb")
        if os.path.exists(path):
            paint_glow(path, *glow)


if __name__ == "__main__":
    ep.BUILDS = BUILDS
    if "peindre" not in sys.argv:
        ep.main()
    paint_all()
