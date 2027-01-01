"""Kit de décor de la Fonderie : modules détaillés (Blender, sans interface) → unreal/BestSlayer/SourceAssets/Fonderie/kit_fonderie.glb.gz.

  pip install bpy numpy            # Blender en module Python
  python3 unreal/tools/arena/fonderie/build_kit.py [module ...]     # tout, ou seulement les modules nommés (essai, sans export)

Un nœud du GLB = un module = un StaticMesh SM_Fonderie_<module> (build_fonderie.py), posé par FBSFonderieKit (C++). Une matière
Blender = un emplacement de matière = une instance MI_Fonderie_<matière>. Les cotes viennent des mêmes sources que le jeu :
assets/data/arena_fonderie.json et les constantes de BSArenaDecor (relues dans BSArenaLayout.h). Relancer après un changement
de `half`, des socles, des îlots ou du haut-fourneau. Déterministe : même entrée, même fichier.
"""
import gzip
import json
import math
import os
import random
import re
import struct
import sys

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fonderie_look as look  # noqa: E402
from kit_mesh import Kit, V  # noqa: E402

REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
OUT_DIR = os.path.join(REPO, "unreal", "BestSlayer", "SourceAssets", "Fonderie")
GAME_PROPS = os.path.join(REPO, "assets", "models", "environment", "fonderie")
ARENA = json.load(open(os.path.join(REPO, "assets", "data", "arena_fonderie.json"), encoding="utf-8"))
COURT = json.load(open(os.path.join(REPO, "assets", "data", "arena_debordement.json"), encoding="utf-8"))   # même cour, agrandie pour le PvP
SLAB = json.load(open(os.path.join(REPO, "assets", "data", "arena_waves.json"), encoding="utf-8"))["gate_slabs"]

_h = open(os.path.join(REPO, "unreal", "BestSlayer", "Source", "BestSlayer", "Public", "Arena", "BSArenaLayout.h"), encoding="utf-8").read()
_h = _h[_h.index("namespace BSArenaDecor"):]


def cpp(name):
    return float(re.search(r"constexpr \w+ {} = ([\d.]+)f?;".format(name), _h).group(1))


PIER, PIER_DEPTH, PIER_Z, SPRING, TOP, ALCOVE = (cpp(n) for n in ("Pier", "PierDepth", "PierZ", "Spring", "WallTop", "Alcove"))
HALF = ARENA["half"]
BAYS = int(max(cpp("WantedBays"), 1))
BAY = 2 * HALF / BAYS
SPAN = BAY - PIER
W = SPAN / 2
R = SPAN * 0.85
KEY = math.sqrt(R * R - (R - W) ** 2)
FACE = PIER_Z - PIER_DEPTH / 2
BACK = PIER_Z + PIER_DEPTH / 2
LAMP_Z = 2.75   # BSFonderieKitImpl::LampZ
H = BAY / 2

MODULES = {}
TWO_SIDED = ("Flamme", "Vapeur", "Cendres", "Escarbilles")


def module(name, **finish):
    def wrap(fn):
        MODULES[name] = (fn, finish)
        return fn
    return wrap


def arch(t, grow=0.0):
    """Point de l'ogive, t de -1 (naissance gauche) à 1 (droite), 0 = clé ; grow = décalage vers l'extérieur."""
    a1 = math.acos((R - W) / R)            # angle de la clé vu du centre de l'arc
    a = a1 * (1 - abs(t))
    r = R + grow
    x = (R - W) - r * math.cos(a)
    y = r * math.sin(a)
    if x > 0 or abs(t) < 1e-9:              # les deux arcs se coupent sur l'axe
        x = 0.0
        y = math.sqrt(max(r * r - (R - W) ** 2, 0))
    return (x if t <= 0 else -x), SPRING + y


# =====================================================================================================================
# Arcades
# =====================================================================================================================
def spandrel(k, z0, z1, top, mat="Pierre", n=14):
    """Mur au-dessus de l'ogive : face, dos, intrados."""
    bm = k.bm
    pts = [arch(-1 + 2 * i / (2 * n)) for i in range(2 * n + 1)]
    F = [bm.verts.new(V(x, y, z0)) for x, y in pts]
    B = [bm.verts.new(V(x, y, z1)) for x, y in pts]
    Ft = [bm.verts.new(V(x, top, z0)) for x, _ in pts]
    Bt = [bm.verts.new(V(x, top, z1)) for x, _ in pts]
    faces = []
    for i in range(2 * n):
        faces.append(bm.faces.new((F[i], F[i + 1], Ft[i + 1], Ft[i])))
        faces.append(bm.faces.new((B[i + 1], B[i], Bt[i], Bt[i + 1])))
        faces.append(bm.faces.new((F[i + 1], F[i], B[i], B[i + 1])))
    # normales : face avant vers la cour (-z), dos vers +z, intrados vers le bas
    for f in faces:
        f.normal_update()
    for i, f in enumerate(faces):
        want = (V(0, 0, -1), V(0, 0, 1), None)[i % 3]
        c = f.calc_center_median()
        if want is None:
            want = V(0, SPRING + 1, 1.6) - c
        if f.normal.dot(want) < 0:
            f.normal_flip()
    k._close(faces, mat, fixed=2)


def voussoirs(k, z0, z1, g0, g1, count, mat="PierreTaille", bevel=0.025, gap=0.012, skip=()):
    """Claveaux : count par demi-ogive, entre les décalages g0 et g1."""
    for side in (-1, 1):
        for i in range(count):
            if (side, i) in skip:
                continue
            ta, tb = 1 - i / count, 1 - (i + 1) / count
            e = gap / (KEY * 1.2)
            ta, tb = side * (ta - e), side * (tb + (e if i < count - 1 else 0))
            j = k.rng.uniform(-0.018, 0.018)
            quad = [arch(ta, g0), arch(tb, g0), arch(tb, g1 + j), arch(ta, g1 + j)]
            if side > 0:
                quad = quad[::-1]
            k.hull(mat, [V(x, y, z0 + j) for x, y in quad], [V(x, y, z1) for x, y in quad], bevel)


def rail(k, x0, x1, z=0.2):
    k.cyl("Rouille", (x0, 1.18, z), (x1, 1.18, z), 0.034, 10, 0.0)
    k.cyl("Rouille", (x0, 0.88, z), (x1, 0.88, z), 0.024, 8, 0.0)
    n = max(int((x1 - x0) / 1.55), 1)
    for i in range(n + 1):
        x = x0 + (x1 - x0) * i / n
        k.cyl("Rouille", (x, 0.55, z), (x, 1.22, z), 0.036, 10, 0.0)
        k.lathe("Rouille", (x, 0.55, z), (0, 1, 0), [(0.085, 0), (0.085, 0.025), (0.045, 0.05)], 10)
        k.lathe("Rouille", (x, 1.21, z), (0, 1, 0), [(0.048, 0), (0.05, 0.03), (0.02, 0.06)], 10)


def parapet(k, x0, x1):
    """Muret bas à blocs et chaperon."""
    n = max(round((x1 - x0) / 1.15), 1)
    w = (x1 - x0) / n
    for i in range(n):
        x = x0 + (i + 0.5) * w
        k.box("PierreTaille", (x, 0.2, 0.36), (w - 0.014, 0.4, 0.62), 0.022, jitter=0.005)
    n = max(round((x1 - x0) / 0.95), 1)
    w = (x1 - x0) / n
    for i in range(n):
        x = x0 + (i + 0.5) * w
        k.box("PierreTaille", (x, 0.47, 0.35), (w - 0.012, 0.15, 0.72), 0.026, jitter=0.005)


def crown(k, broken):
    """Cordon, corniche, corbeaux et créneaux d'une travée."""
    band = SPRING + KEY
    for i in range(8):
        x = -H + BAY * (i + 0.5) / 8
        k.box("PierreTaille", (x, band + 0.33, FACE - 0.07), (BAY / 8 - 0.012, 0.2, 0.34), 0.03, jitter=0.004)
        k.box("PierreTaille", (x, TOP - 0.17, PIER_Z - 0.18), (BAY / 8 - 0.012, 0.34, PIER_DEPTH + 0.6), 0.045, jitter=0.006)
    n = 8
    for i in range(n):
        x = -H + BAY * (i + 0.5) / n
        k.hull("PierreTaille", [V(x - 0.15, TOP - 0.92, FACE - 0.04), V(x + 0.15, TOP - 0.92, FACE - 0.04), V(x + 0.15, TOP - 0.92, FACE + 0.2), V(x - 0.15, TOP - 0.92, FACE + 0.2)],
               [V(x - 0.15, TOP - 0.34, FACE - 0.4), V(x + 0.15, TOP - 0.34, FACE - 0.4), V(x + 0.15, TOP - 0.34, FACE + 0.2), V(x - 0.15, TOP - 0.34, FACE + 0.2)], 0.03)
        # petit arc aveugle entre deux corbeaux : linteau creusé
        if i < n - 1:
            k.box("PierreTaille", (x + BAY / n / 2, TOP - 0.44, FACE - 0.1), (BAY / n - 0.3, 0.2, 0.26), 0.05)
    for i in range(3):
        x = -H + BAY * (i + 0.5) / 3
        if broken == i:
            k.box("PierreTaille", (x - 0.3, TOP + 0.2, PIER_Z), (0.8, 0.4, PIER_DEPTH - 0.3), 0.07, (0, 3, 4), jitter=0.07)
            k.box("PierreTaille", (x + 0.42, TOP + 0.13, PIER_Z + 0.2), (0.5, 0.26, 0.7), 0.06, (8, 24, -6), jitter=0.06)
            continue
        for row in range(2):
            for c in range(2):
                k.box("PierreTaille", (x + (c - 0.5) * 0.76, TOP + 0.27 + row * 0.52, PIER_Z), (0.75, 0.51, PIER_DEPTH - 0.25), 0.035, jitter=0.01)
        k.hull("PierreTaille", [V(x - 0.88, TOP + 1.05, PIER_Z - 0.95), V(x + 0.88, TOP + 1.05, PIER_Z - 0.95), V(x + 0.88, TOP + 1.05, PIER_Z + 0.95), V(x - 0.88, TOP + 1.05, PIER_Z + 0.95)],
               [V(x - 0.62, TOP + 1.32, PIER_Z - 0.3), V(x + 0.62, TOP + 1.32, PIER_Z - 0.3), V(x + 0.62, TOP + 1.32, PIER_Z + 0.3), V(x - 0.62, TOP + 1.32, PIER_Z + 0.3)], 0.035)
    k.box("PierreTaille", (0, TOP + 0.02, PIER_Z), (BAY, 0.05, PIER_DEPTH + 0.1), 0.0)


def bay_wall(k, broken, seed):
    spandrel(k, FACE, BACK, TOP - 0.3)
    voussoirs(k, FACE - 0.12, FACE + 0.35, 0.0, 0.58, 13)
    voussoirs(k, FACE - 0.2, FACE + 0.1, 0.6, 0.76, 9, bevel=0.05)
    voussoirs(k, FACE + 0.36, BACK + 0.06, -0.16, 0.3, 11)
    # clé d'arc à écu de fer, tirant de fer d'une naissance à l'autre
    k.box("PierreTaille", (0, SPRING + KEY + 0.3, FACE - 0.16), (0.62, 0.95, 0.4), 0.05, taper=1.18)
    k.hull("Rouille", [V(-0.2, SPRING + KEY + 0.5, FACE - 0.36), V(0.2, SPRING + KEY + 0.5, FACE - 0.36), V(0.2, SPRING + KEY + 0.16, FACE - 0.36), V(0, SPRING + KEY - 0.06, FACE - 0.36), V(-0.2, SPRING + KEY + 0.16, FACE - 0.36)],
           [V(-0.2, SPRING + KEY + 0.5, FACE - 0.44), V(0.2, SPRING + KEY + 0.5, FACE - 0.44), V(0.2, SPRING + KEY + 0.16, FACE - 0.44), V(0, SPRING + KEY - 0.06, FACE - 0.44), V(-0.2, SPRING + KEY + 0.16, FACE - 0.44)], 0.018)
    crown(k, broken)
    # médaillons quadrilobes percés dans les écoinçons
    for s in (-1, 1):
        cx, cy = s * 2.72, SPRING + 4.45
        k.lathe("PierreTaille", (cx, cy, FACE - 0.1), (0, 0, 1), [(0.5, 0), (0.55, 0.04), (0.55, 0.14)], 22, 0.0)
        for q in range(4):
            a = math.pi / 4 + q * math.pi / 2
            k.lathe("PierreSombre", (cx + 0.2 * math.cos(a), cy + 0.2 * math.sin(a), FACE - 0.115), (0, 0, 1), [(0.17, 0), (0.17, 0.02)], 14)
    k.cyl("Rouille", (-W + 0.02, SPRING - 0.28, PIER_Z), (W - 0.02, SPRING - 0.28, PIER_Z), 0.045, 10, 0.0)
    for x in (-1.6, 0, 1.6):
        k.lathe("Rouille", (x - 0.09, SPRING - 0.28, PIER_Z), (1, 0, 0), [(0.05, 0), (0.085, 0.04), (0.085, 0.14), (0.05, 0.18)], 10)


@module("travee_a", moss=0.75, moss_top=1.6, cut=0.8)
def travee_a(k):
    bay_wall(k, 9, 1)


@module("travee_b", moss=0.95, moss_top=1.6, cut=0.8)
def travee_b(k):
    bay_wall(k, 1, 2)


@module("garde_corps", moss=1.0, moss_top=0.8, cut=0.6)
def garde_corps(k):
    parapet(k, -H, H)
    rail(k, -W + 0.15, W - 0.15)


@module("pilier", moss=0.9, moss_top=2.4, cut=0.7)
def pilier(k):
    """Pilier appareillé, pilastre de fer en croix de Saint-André rivetée (référence), couronné d'une cheminée de tôle."""
    y = 0.0
    k.box("PierreTaille", (0, 0.35, PIER_Z - 0.03), (PIER + 0.5, 0.7, PIER_DEPTH + 0.5), 0.05)
    k.hull("PierreTaille", [V(s[0] * (PIER / 2 + 0.25), 0.7, PIER_Z + s[1] * (PIER_DEPTH / 2 + 0.22)) for s in ((-1, -1), (1, -1), (1, 1), (-1, 1))],
           [V(s[0] * (PIER / 2 + 0.06), 0.98, PIER_Z + s[1] * (PIER_DEPTH / 2 + 0.05)) for s in ((-1, -1), (1, -1), (1, 1), (-1, 1))], 0.03)
    y = 0.98
    row = 0
    while y < TOP - 0.36:
        h = min(k.rng.choice((0.52, 0.6, 0.68)), TOP - 0.35 - y)
        if h < 0.12:
            break
        cut = (-0.18, 0.2)[row % 2]
        for a, b in ((-PIER / 2, cut), (cut, PIER / 2)):
            k.box("PierreTaille", ((a + b) / 2, y + h / 2, PIER_Z), (b - a - 0.012, h - 0.012, PIER_DEPTH), 0.024, jitter=0.007)
        y += h
        row += 1
    # imposte moulurée à la naissance des ogives, colonnettes engagées
    for dy, g, hh in ((-0.24, 0.1, 0.16), (-0.06, 0.2, 0.18), (0.13, 0.28, 0.14)):
        k.box("PierreTaille", (0, SPRING + dy, PIER_Z), (PIER + g, hh, PIER_DEPTH + g), 0.04)
    for s in (-1, 1):
        x = s * (PIER / 2 + 0.02)
        k.lathe("PierreTaille", (x, 1.0, PIER_Z - 0.35), (0, 1, 0), [(0.2, 0), (0.2, 0.12), (0.13, 0.24), (0.12, SPRING - 1.6), (0.13, SPRING - 1.56), (0.21, SPRING - 1.3)], 14)
        k.lathe("PierreTaille", (x, 1.0, PIER_Z + 0.45), (0, 1, 0), [(0.2, 0), (0.2, 0.12), (0.13, 0.24), (0.12, SPRING - 1.6), (0.13, SPRING - 1.56), (0.21, SPRING - 1.3)], 14)
    # pilastre d'acier : deux cornières en U, croix, goussets, traverses boulonnées
    z = FACE - 0.16
    y0, y1 = 1.05, TOP + 0.55
    for s in (-1, 1):
        k.box("Rouille", (s * 0.56, (y0 + y1) / 2, z), (0.17, y1 - y0, 0.05), 0.008)
        k.box("Rouille", (s * 0.635, (y0 + y1) / 2, z + 0.08), (0.03, y1 - y0, 0.2), 0.006)
        k.box("Rouille", (s * 0.485, (y0 + y1) / 2, z + 0.06), (0.025, y1 - y0, 0.14), 0.006)
        k.rivets("Rouille", (s * 0.56, y0 + 0.12, z - 0.025), (s * 0.56, y1 - 0.1, z - 0.025), (0, 0, -1), 0.24, 0.02)
    n = 7
    step = (y1 - y0) / n
    for i in range(n):
        a, b = y0 + i * step, y0 + (i + 1) * step
        k.beam("Rouille", (-0.5, a + 0.1, z + 0.02), (0.5, b - 0.1, z + 0.02), 0.03, 0.11, 0.006, (0, 0, 1))
        k.beam("Rouille", (0.5, a + 0.1, z + 0.055), (-0.5, b - 0.1, z + 0.055), 0.03, 0.11, 0.006, (0, 0, 1))
        k.box("Rouille", (0, (a + b) / 2, z - 0.005), (0.24, 0.24, 0.03), 0.01, (0, 0, 45))
        k.bolt("Rouille", (0, (a + b) / 2, z - 0.02), (0, 0, -1), 0.04)
        k.box("Rouille", (0, a, z - 0.02), (1.3, 0.16, 0.06), 0.012)
        for x in (-0.42, -0.14, 0.14, 0.42):
            k.bolt("Rouille", (x, a, z - 0.05), (0, 0, -1), 0.028)
    # deux colliers massifs qui serrent la pierre
    for yy in (SPRING - 0.75, TOP - 1.2):
        k.box("Rouille", (0, yy, PIER_Z - 0.06), (PIER + 0.16, 0.26, PIER_DEPTH + 0.2), 0.02)
        for s in (-1, 1):
            k.box("Rouille", (s * 0.72, yy, z - 0.03), (0.3, 0.38, 0.12), 0.02)
            for dy in (-0.11, 0.11):
                k.bolt("Rouille", (s * 0.72, yy + dy, z - 0.09), (0, 0, -1), 0.045)
    # sabot de fonte sur le socle
    k.hull("Rouille", [V(-0.78, 0.72, z - 0.2), V(0.78, 0.72, z - 0.2), V(0.78, 0.72, z + 0.25), V(-0.78, 0.72, z + 0.25)],
           [V(-0.68, 1.12, z - 0.07), V(0.68, 1.12, z - 0.07), V(0.68, 1.12, z + 0.2), V(-0.68, 1.12, z + 0.2)], 0.02)
    # pinacle gothique
    k.box("PierreTaille", (0, TOP + 0.55, PIER_Z + 0.25), (1.0, 1.1, 1.0), 0.05)
    k.box("PierreTaille", (0, TOP + 1.16, PIER_Z + 0.25), (1.24, 0.16, 1.24), 0.04)
    k.hull("PierreTaille", [V(a * 0.44, TOP + 1.24, PIER_Z + 0.25 + b * 0.44) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))],
           [V(a * 0.05, TOP + 3.0, PIER_Z + 0.25 + b * 0.05) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))], 0.02)
    for i in range(3):   # crochets
        for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            q = 0.44 - 0.39 * (i + 0.6) / 3.6
            k.box("PierreTaille", (a * (q + 0.05), TOP + 1.24 + 1.76 * (i + 0.6) / 3.6, PIER_Z + 0.25 + b * (q + 0.05)), (0.15, 0.13, 0.15), 0.03, (0, 45, 0))
    k.lathe("PierreTaille", (0, TOP + 2.95, PIER_Z + 0.25), (0, 1, 0), [(0.06, 0), (0.15, 0.1), (0.15, 0.17), (0.03, 0.34)], 8)


@module("tour_angle", moss=0.8, moss_top=2.5, cut=0.9)
def tour_angle(k):
    """Tour octogonale d'angle (origine au centre de la tour, au sol) : talus, bandeaux, archères, couronne et flèche basse."""
    def octo(r0, y0, r1, y1, mat="Pierre", b=0.04):
        k.lathe(mat, (0, y0, 0), (0, 1, 0), [(r0, 0), (r1, y1 - y0)], 8, b, start=math.pi / 8)
    octo(2.75, 0, 2.35, 1.4, "PierreTaille")
    octo(2.2, 1.4, 2.1, TOP + 2.2, "PierreAppareil")
    for y, r, h in ((1.4, 2.42, 0.2), (SPRING - 0.2, 2.28, 0.18), (SPRING, 2.36, 0.24), (8.2, 2.24, 0.16), (TOP - 0.3, 2.32, 0.3)):
        octo(r, y, r, y + h, "PierreTaille")
    # chaînes d'angle : blocs alternés sur les arêtes, cerclages de fer rivetés
    for i in range(8):
        a = math.pi / 8 + 2 * math.pi * i / 8
        y, row = 1.66, 0
        while y < TOP - 0.5:
            if not (SPRING - 0.3 < y + 0.2 < SPRING + 0.4 or 8.0 < y + 0.2 < 8.5):
                k.box("PierreTaille", (2.1 * math.cos(a), y + 0.22, 2.1 * math.sin(a)), ((0.66, 0.42)[row % 2], 0.42, 0.2), 0.03, (0, -math.degrees(a) + 90, 0), jitter=0.008)
            y += 0.44
            row += 1
    for y in (2.9, 6.9, 10.3):
        octo(2.27, y, 2.27, y + 0.16, "Rouille", 0.01)
        for i in range(8):
            a = 2 * math.pi * i / 8
            for s in (-0.45, 0.0, 0.45):
                k.bolt("Rouille", (2.1 * math.cos(a) - s * math.sin(a), y + 0.08, 2.1 * math.sin(a) + s * math.cos(a)), (math.cos(a), 0, math.sin(a)), 0.035)
    # face tournée vers la cour (−x, −z) : écu de fer à la clé, deux conduites qui descendent du chemin de ronde
    d = (-math.sqrt(0.5), -math.sqrt(0.5))
    t = (-d[1], d[0])
    def face(u, y, out):
        return (d[0] * out + t[0] * u, y, d[1] * out + t[1] * u)
    for u, r, m, low in ((0.62, 0.11, "Cuivre", 1.9), (0.36, 0.07, "Rouille", 3.4)):
        k.pipe(m, [face(u, TOP + 1.4, 2.24), face(u, low, 2.24), face(u, low - 0.3, 1.9)], r, 14)
        for y in (2.4, 5.6, 8.9, 11.2):
            if y > low:
                k.box("Rouille", face(u, y, 2.2), (r * 3.0, 0.09, 0.3), 0.01, (0, 45, 0))
    for i in range(16):
        a = 2 * math.pi * i / 16
        k.box("PierreTaille", (2.18 * math.cos(a), TOP + 1.85, 2.18 * math.sin(a)), (0.3, 0.62, 0.42), 0.04, (0, -math.degrees(a) + 90, 0))
    octo(2.6, TOP + 2.1, 2.6, TOP + 2.55, "PierreTaille")
    for i in range(8):
        a = 2 * math.pi * (i + 0.5) / 8
        k.box("PierreTaille", (2.24 * math.cos(a), TOP + 3.05, 2.24 * math.sin(a)), (0.95, 1.0, 0.46), 0.05, (0, -math.degrees(a) + 90, 0), jitter=0.02)
        # archère : fente sombre et encadrement
        for y in (3.2, 9.0):
            k.box("PierreTaille", (2.02 * math.cos(a), y, 2.02 * math.sin(a)), (0.62, 1.9, 0.12), 0.03, (0, -math.degrees(a) + 90, 0))
            k.box("Vide", (2.06 * math.cos(a), y, 2.06 * math.sin(a)), (0.16, 1.45, 0.1), 0.0, (0, -math.degrees(a) + 90, 0))


    # joues : ferment l'angle des deux alcôves voisines (sinon le ciel se voit par la dernière arcade)
    far = ALCOVE - PIER_Z + 0.3
    for turn in (0, 1):
        for x, w, d0 in ((0.25, 0.7, 0.9), ):
            c, sz = (x, TOP / 2, (d0 + far) / 2), (w, TOP, far - d0)
            k.box("PierreSombre", c if not turn else (c[2], c[1], c[0]), sz if not turn else (sz[2], sz[1], sz[0]), 0.0, fixed=2)
        for c, sz in (((-0.7, TOP / 2, far - 0.3), (2.2, TOP, 0.6)), ((-0.7, TOP - 0.35, (0.6 + far) / 2), (2.2, 0.7, far - 0.6))):   # fond et plafond jusqu'à la joue
            k.box("PierreSombre", c if not turn else (c[2], c[1], c[0]), sz if not turn else (sz[2], sz[1], sz[0]), 0.0, fixed=2)
        for t, w in ((1.5, 0.5), (3.3, 0.6)):
            for y, h in ((SPRING / 2, SPRING), (SPRING + 0.2, 0.4)):
                e = 0.0 if h > 1 else 0.12
                p, q = (-0.2 - e / 2, y, t), (0.36 + e, h, w + e)
                k.box("PierreTaille", p if not turn else (p[2], p[1], p[0]), q if not turn else (q[2], q[1], q[0]), 0.04)
        for y, r in ((2.8, 0.3), (4.1, 0.17)):
            p0, p1 = (-1.7, y, far - 1.0), (0.0, y, far - 1.0)
            k.cyl("Rouille", p0 if not turn else (p0[2], p0[1], p0[0]), p1 if not turn else (p1[2], p1[1], p1[0]), r, 18, 0.0)


@module("fond_a", moss=0.5, moss_top=1.8, cut=0.8)
def fond_a(k):
    alcove(k, 0)


@module("fond_b", moss=0.6, moss_top=1.8, cut=0.8)
def fond_b(k):
    alcove(k, 1)


def alcove(k, kind):
    """Fond d'arcade : mur appareillé, baie gothique aveugle, nervures, collecteurs, sol de tôle, palan."""
    z = ALCOVE - 0.3
    k.box("PierreSombre", (0, TOP / 2, z + 0.3), (BAY, TOP, 0.6), 0.0, fixed=2)
    k.box("PierreSombre", (0, TOP - 0.35, (BACK + z) / 2), (BAY, 0.7, z - BACK + 0.2), 0.0, fixed=2)
    # demi-piliers contre le fond et nervures en arc vers la cour
    for s in (-1, 1):
        x = s * (H - 0.35)
        k.box("PierreTaille", (x, SPRING / 2, z - 0.2), (0.7, SPRING, 0.55), 0.04)
        k.box("PierreTaille", (x, SPRING + 0.1, z - 0.24), (0.84, 0.3, 0.7), 0.04)
        pts = [(z - 0.1 - (z - BACK) * t, SPRING + 0.2 + (TOP - 1.2 - SPRING) * math.sin(t * math.pi / 2) ** 0.8) for t in [i / 8 for i in range(9)]]
        for (za, ya), (zb, yb) in zip(pts, pts[1:]):
            k.beam("PierreTaille", (x, ya, za), (x, yb, zb), 0.34, 0.3, 0.03, (1, 0, 0))
    # baie aveugle : deux lancettes et un oculus en creux
    for s in (-1, 1):
        for i in range(5):
            y = 6.6 + i * 0.52
            k.box("PierreTaille", (s * 1.72, y, z - 0.06), (0.34, 0.5, 0.26), 0.03, jitter=0.006)
            if i < 4:
                k.box("PierreTaille", (0, y, z - 0.06), (0.2, 0.5, 0.22), 0.03)
        for i in range(6):   # arcs des lancettes
            a0, a1 = math.pi * i / 6, math.pi * (i + 1) / 6
            c = s * 0.86
            k.beam("PierreTaille", (c + 0.8 * math.cos(a0), 8.8 + 1.0 * math.sin(a0), z - 0.06), (c + 0.8 * math.cos(a1), 8.8 + 1.0 * math.sin(a1), z - 0.06), 0.22, 0.2, 0.02, (0, 0, 1))
        k.box("Vide", (s * 0.86, 7.7, z - 0.004), (1.4, 2.4, 0.02), 0.0)
    k.box("PierreTaille", (0, 6.32, z - 0.12), (4.0, 0.22, 0.4), 0.04)
    # collecteur de vapeur et conduites, brides, consoles
    pz = z - 0.55
    k.cyl("Cuivre", (-H, 5.35, pz), (H, 5.35, pz), 0.3, 20, 0.0)
    for x in (-H + 0.06, -1.3, 1.3, H - 0.06):
        k.flange("Rouille", (x, 5.35, pz), (1, 0, 0), 0.4, 0.09, 10)
    k.cyl("Rouille", (-H, 4.72, z - 0.35), (H, 4.72, z - 0.35), 0.13, 14, 0.0)
    k.cyl("Acier", (-H, 4.45, z - 0.3), (H, 4.45, z - 0.3), 0.07, 10, 0.0)
    for x in (-2.6, 0.0, 2.6):
        k.beam("Rouille", (x, 4.2, z), (x, 4.95, pz), 0.07, 0.1, 0.008)
        k.box("Rouille", (x, 4.96, z - 0.42), (0.1, 0.1, 0.9), 0.01)
        k.lathe("Rouille", (x - 0.04, 5.35, pz), (1, 0, 0), [(0.335, 0), (0.335, 0.08)], 20, 0.01)
    # plancher de tôle larmée sur solives, plus bas que le muret
    k.box("PierreTaille", (0, 0.06, (BACK + z) / 2 - 0.6), (BAY, 0.12, z - BACK + 2.2), 0.0)
    for i in range(5):
        x = -H + BAY * (i + 0.5) / 5
        k.box("Acier", (x, 0.15, 3.9), (BAY / 5 - 0.02, 0.05, 2.7), 0.008)
        for sx in (-1, 1):
            for sz in (-1, 1):
                k.bolt("Acier", (x + sx * 0.68, 0.17, 3.9 + sz * 1.22), (0, 1, 0), 0.03)
    # poutre roulante en I sous la voûte ; palan à chaîne d'un côté, câbles de l'autre
    k.ibeam("Rouille", (-H, 9.6, 3.6), (H, 9.6, 3.6), 0.3, 0.42, 0.04)
    k.rivets("Rouille", (-H + 0.2, 9.45, 3.44), (H - 0.2, 9.45, 3.44), (0, -1, 0), 0.4, 0.022)
    sgn = 1 if kind == 0 else -1
    cx = sgn * 2.55
    k.box("Acier", (cx, 9.25, 3.6), (0.42, 0.34, 0.36), 0.03)
    for s in (-1, 1):
        k.lathe("Acier", (cx + s * 0.16 - 0.03, 9.4, 3.6), (1, 0, 0), [(0.1, 0), (0.1, 0.06)], 12)
    links = 26 if kind == 0 else 38
    for i in range(links):
        y = 9.05 - i * 0.085
        k.box("Acier", (cx, y, 3.6), (0.055, 0.1, 0.018) if i % 2 else (0.018, 0.1, 0.055), 0.005)
    y = 9.05 - links * 0.085
    k.lathe("Rouille", (cx, y - 0.16, 3.6), (0, 1, 0), [(0.06, 0), (0.1, 0.05), (0.1, 0.14), (0.05, 0.2)], 12)
    hook = [(0.0, -0.16), (0.02, -0.28), (0.12, -0.36), (0.13, -0.5), (0.02, -0.6), (-0.12, -0.54), (-0.15, -0.42)]
    for (xa, ya), (xb, yb) in zip(hook, hook[1:]):
        k.beam("Rouille", (cx + xa, y + ya, 3.6), (cx + xb, y + yb, 3.6), 0.05, 0.06, 0.008, (0, 0, 1))
    for j in range(3):   # câbles en chaînette
        x0, x1, sag, zz = -sgn * 3.9, -sgn * 0.6, 0.6 + 0.35 * j, 4.4 + 0.12 * j
        pts = [(x0 + (x1 - x0) * t, 9.3 - sag * 4 * t * (1 - t), zz) for t in [i / 10 for i in range(11)]]
        for a, b in zip(pts, pts[1:]):
            k.cyl("Acier", a, b, 0.022, 6, 0.0)
    if kind == 1:   # échelle de service et coffret de manœuvre
        for s in (-1, 1):
            k.cyl("Rouille", (-3.1 + s * 0.24, 0.2, z - 0.5), (-3.1 + s * 0.24, 5.0, z - 0.5), 0.028, 8, 0.0)
        for i in range(16):
            k.cyl("Rouille", (-3.34, 0.45 + i * 0.29, z - 0.5), (-2.86, 0.45 + i * 0.29, z - 0.5), 0.018, 6, 0.0)
        k.box("Acier", (3.0, 1.7, z - 0.2), (0.8, 1.15, 0.3), 0.03)
        k.box("Rouille", (3.0, 1.7, z - 0.36), (0.68, 1.0, 0.04), 0.02)
        for i in range(3):
            k.lathe("Acier", (2.8 + i * 0.2, 1.9, z - 0.38), (0, 0, -1), [(0.07, 0), (0.07, 0.03), (0.03, 0.05)], 12)
        k.beam("Rouille", (3.0, 1.5, z - 0.4), (3.12, 1.24, z - 0.62), 0.035, 0.05)


def tube_lamp(k, a, b, glass="Tube"):
    """Réglette industrielle : carter de tôle, tube, colliers."""
    a, b = [list(map(float, p)) for p in (a, b)]
    k.beam("Acier", (a[0], a[1] + 0.09, a[2]), (b[0], b[1] + 0.09, b[2]), 0.2, 0.07, 0.015)
    k.cyl(glass, a, b, 0.045, 10, 0.0)
    d = [(b[i] - a[i]) for i in range(3)]
    for t in (0.02, 0.98):
        p = [a[i] + d[i] * t for i in range(3)]
        k.box("Acier", (p[0], p[1] + 0.02, p[2]), (0.08, 0.16, 0.14), 0.015)


def lamp_gantry(k, x):
    """Potence rivetée du mur du fond à l'aplomb du tube, boîtier électrique et gaine : la lampe tient à quelque chose de visible."""
    far = ALCOVE - 0.45 - LAMP_Z
    k.beam("Rouille", (x, 1.35, -0.2), (x, 1.35, far), 0.12, 0.16, 0.015)
    k.beam("Rouille", (x, 0.55, far), (x, 1.3, far - 1.0), 0.09, 0.09, 0.01)
    k.box("Rouille", (x, 1.0, far + 0.05), (0.4, 1.3, 0.08), 0.015)
    k.box("Acier", (x, 1.36, 0.0), (0.34, 0.26, 0.28), 0.025)
    k.pipe("Fonte", [(x + 0.1, 1.5, 0.05), (x + 0.1, 1.52, far * 0.5), (x + 0.1, 1.5, far)], 0.03, 8)


def hanger(k, a, b):
    """Suspente : tige, ridoir et manchons."""
    k.cyl("Fonte", a, b, 0.02, 8, 0.0)
    m = [(a[i] + b[i]) / 2 for i in range(3)]
    k.box("Acier", m, (0.06, 0.2, 0.06), 0.01)


def straight_lamp(k, glass):
    tube_lamp(k, (-1.05, 0, 0), (1.05, 0, 0), glass)
    lamp_gantry(k, 0.0)
    k.beam("Rouille", (-0.95, 1.2, 0), (0.95, 1.2, 0), 0.08, 0.1, 0.01)
    for x in (-0.75, 0.75):
        hanger(k, (x, 0.12, 0), (x, 1.2, 0))
    k.pipe("Fonte", [(0.95, 0.12, 0.02), (1.0, 0.7, 0.04), (0.5, 0.95, 0.05), (0.17, 1.3, 0.03)], 0.016, 6)


@module("lampe_droite", ground=False)
def lampe_droite(k):
    """Origine : milieu du tube."""
    straight_lamp(k, "Tube")


@module("lampe_eteinte", ground=False)
def lampe_eteinte(k):
    """Même réglette, tube mort."""
    straight_lamp(k, "TubeMort")


@module("lampe_pendante", ground=False)
def lampe_pendante(k):
    """Une suspente a lâché : le tube pend de travers à l'autre et à son câble (référence)."""
    tube_lamp(k, (-0.35, 0.85, 0), (0.35, -0.85, 0))
    lamp_gantry(k, -0.1)
    hanger(k, (-0.3, 0.9, 0), (-0.24, 1.3, 0))
    pts = [(0.36, -0.75, 0.02), (0.62, -0.5, 0.05), (0.66, 0.2, 0.08), (0.4, 0.9, 0.06), (0.05, 1.28, 0.03)]   # câble d'alimentation resté accroché au bas du tube
    k.pipe("Fonte", pts, 0.02, 7)
    k.cyl("Fonte", (0.55, 1.3, 0), (0.6, 0.72, 0.03), 0.02, 7, 0.0)   # suspente rompue
    k.beam("Rouille", (-0.2, 1.32, 0), (0.62, 1.32, 0), 0.08, 0.1, 0.01)


# =====================================================================================================================
# Machines (origine : axe de la travée, au sol, face avant vers z = 0 ; elles tiennent entre z = -1,5 et 1,5)
# =====================================================================================================================
def bed(k, w, d, h=0.42):
    """Massif de pierre et semelle de fonte boulonnée."""
    n = max(round(w / 0.9), 1)
    for i in range(n):
        k.box("PierreTaille", (-w / 2 + w * (i + 0.5) / n, h / 2, 0), (w / n - 0.012, h, d), 0.03, jitter=0.006)
    k.box("Acier", (0, h + 0.05, 0), (w - 0.16, 0.1, d - 0.16), 0.02)
    for x in (-1, 1):
        for i in range(4):
            k.bolt("Acier", (x * (w / 2 - 0.18), h + 0.1, -d / 2 + 0.25 + (d - 0.5) * i / 3), (0, 1, 0), 0.05)
    return h + 0.1


def gauge(k, p, r=0.16):
    x, y, z = p
    k.lathe("Cuivre", p, (0, 0, -1), [(r, -0.06), (r, 0.03), (r * 0.9, 0.05)], 20)
    k.lathe("Cadran", (x, y, z - 0.03), (0, 0, -1), [(r * 0.8, 0), (r * 0.8, 0.024)], 20)
    for i in range(9):   # graduations, puis aiguille
        a = math.radians(-40 + 32.5 * i)
        k.beam("Charbon", (x + math.cos(a) * r * 0.56, y + math.sin(a) * r * 0.56, z - 0.058), (x + math.cos(a) * r * 0.74, y + math.sin(a) * r * 0.74, z - 0.058), r * 0.1, 0.006, 0.0, (0, 0, 1))
    k.beam("Charbon", (x, y, z - 0.062), (x + r * 0.5, y + r * 0.42, z - 0.062), 0.012, 0.014, 0.0, (0, 0, 1))


def wheel_valve(k, p, d, r):
    """Volant de vanne à 5 rayons."""
    import numpy as np
    p, d = np.array(p, float), np.array(d, float)
    d /= np.linalg.norm(d)
    ref = np.array([0, 1.0, 0]) if abs(d[1]) < 0.9 else np.array([1.0, 0, 0])
    e1 = np.cross(d, ref)
    e1 /= np.linalg.norm(e1)
    e2 = np.cross(d, e1)
    k.cyl("Acier", p - d * r * 0.8, p, r * 0.12, 8, 0.0)
    ring = [p + (e1 * math.cos(a) + e2 * math.sin(a)) * r for a in [2 * math.pi * i / 16 for i in range(17)]]
    for a, b in zip(ring, ring[1:]):
        k.cyl("Rouille", a, b, r * 0.11, 7, 0.0)
    for i in range(5):
        a = 2 * math.pi * i / 5
        k.cyl("Rouille", p, p + (e1 * math.cos(a) + e2 * math.sin(a)) * r, r * 0.07, 6, 0.0)
    k.lathe("Rouille", p - d * r * 0.12, d, [(r * 0.24, 0), (r * 0.24, r * 0.24)], 10)


@module("presse", moss=0.5, moss_top=0.7)
def presse(k):
    """Presse hydraulique : colonne centrale, deux traverses boulonnées, tirants, vérin qui monte sous la voûte (référence)."""
    y = bed(k, 4.7, 2.7)
    # enclume et matrice, lingot en place
    k.box("Acier", (0, y + 0.28, 0), (2.5, 0.56, 1.7), 0.04, taper=0.9)
    k.box("Acier", (0, y + 0.68, 0), (1.7, 0.26, 1.25), 0.03)
    for i in range(5):
        k.box("Rouille", (-0.6 + 0.3 * i, y + 0.83, 0), (0.12, 0.05, 1.2), 0.01)
    k.box("Acier", (0, y + 0.93, 0), (0.95, 0.2, 0.42), 0.05, taper=0.86)
    # pieds à contreforts
    for s in (-1, 1):
        k.hull("Rouille", [V(s * 1.35, y, -1.0), V(s * 2.2, y, -1.0), V(s * 2.2, y, 1.0), V(s * 1.35, y, 1.0)],
               [V(s * 1.5, y + 1.15, -0.62), V(s * 1.95, y + 1.15, -0.62), V(s * 1.95, y + 1.15, 0.62), V(s * 1.5, y + 1.15, 0.62)], 0.05)
        for z in (-0.92, 0.92):
            k.bolt("Rouille", (s * 1.75, y + 0.2, z * 1.02), (0, 0, z), 0.07)
        # tirants d'acier poli, écrous
        for z in (-0.38, 0.38):
            k.cyl("Acier", (s * 1.72, y + 1.1, z), (s * 1.72, 8.3, z), 0.13, 16, 0.0)
            for yy in (y + 1.16, 3.05, 4.02, 6.1, 7.12):
                k.lathe("Rouille", (s * 1.72, yy, z), (0, 1, 0), [(0.23, 0), (0.23, 0.16), (0.19, 0.2)], 6)
    # traverse basse mobile (mouton)
    def crosshead(y0, h, w, d):
        k.box("Rouille", (0, y0 + h / 2, 0), (w, h, d), 0.06)
        k.box("Rouille", (0, y0 + h / 2, -d / 2 - 0.03), (w - 0.5, h - 0.24, 0.08), 0.03)
        for s in (-1, 1):
            k.box("Rouille", (s * (w / 2 - 0.36), y0 + h / 2, 0), (0.8, h + 0.14, d + 0.14), 0.05)
            for dy in (-0.28, 0.28):
                for dx in (-0.2, 0.2):
                    k.bolt("Acier", (s * (w / 2 - 0.36) + dx, y0 + h / 2 + dy * h, -d / 2 - 0.07), (0, 0, -1), 0.06)
        k.rivets("Rouille", (-w / 2 + 0.95, y0 + 0.1, -d / 2), (w / 2 - 0.95, y0 + 0.1, -d / 2), (0, 0, -1), 0.17, 0.024)
        k.rivets("Rouille", (-w / 2 + 0.95, y0 + h - 0.1, -d / 2), (w / 2 - 0.95, y0 + h - 0.1, -d / 2), (0, 0, -1), 0.17, 0.024)
    crosshead(3.22, 0.78, 4.3, 1.35)
    k.lathe("Acier", (0, 2.2, 0), (0, 1, 0), [(0.62, 0), (0.66, 0.05), (0.66, 0.3), (0.5, 0.45), (0.5, 0.8), (0.6, 0.9), (0.6, 1.05)], 28)
    # vérin : tige polie, presse-étoupe, corps nervuré
    k.lathe("Acier", (0, 4.0, 0), (0, 1, 0), [(0.36, 0), (0.36, 1.4)], 28)
    k.lathe("Rouille", (0, 5.1, 0), (0, 1, 0), [(0.5, 0), (0.72, 0.08), (0.72, 0.3), (0.55, 0.4), (0.55, 1.1)], 28)
    k.bolt_ring("Acier", (0, 5.38, 0), (0, 1, 0), 0.63, 10, 0.05)
    crosshead(6.26, 0.86, 4.5, 1.45)
    k.lathe("Rouille", (0, 7.1, 0), (0, 1, 0), [(0.78, 0), (0.78, 0.16), (0.6, 0.24), (0.6, 0.9), (0.68, 0.95), (0.68, 1.12), (0.6, 1.17), (0.6, 1.9), (0.72, 1.98), (0.72, 2.2), (0.3, 2.45), (0.3, 3.6)], 28)
    k.bolt_ring("Acier", (0, 7.26, 0), (0, 1, 0), 0.7, 12, 0.045)
    k.bolt_ring("Acier", (0, 9.28, 0), (0, 1, 0), 0.62, 10, 0.045)
    # alimentation : conduites de cuivre, accumulateur, vanne, manomètre
    k.pipe("Cuivre", [(0.62, 8.0, 0), (1.35, 8.0, 0.1), (1.35, 9.0, 0.1), (2.5, 9.0, 0.6), (2.5, 0.6, 0.9)], 0.1, 12)
    k.pipe("Cuivre", [(-0.55, 5.9, -0.1), (-1.2, 5.9, -0.5), (-1.2, 4.4, -0.72)], 0.06, 10)
    k.lathe("Rouille", (2.5, 0.42, 0.9), (0, 1, 0), [(0.36, 0), (0.36, 0.1), (0.3, 0.14), (0.3, 1.5), (0.24, 1.68), (0.1, 1.74)], 18)
    wheel_valve(k, (2.5, 2.7, 0.55), (0, 0, -1), 0.26)
    gauge(k, (0.0, 5.75, -0.6), 0.17)
    k.box("Acier", (-2.42, 1.3, -0.7), (0.34, 1.7, 0.3), 0.03)   # pupitre à leviers
    for i in range(3):
        k.beam("Rouille", (-2.52 + 0.1 * i, 2.1, -0.72), (-2.52 + 0.1 * i, 2.5 + 0.06 * (i % 2), -0.9 + 0.12 * i), 0.025, 0.03)
        k.lathe("Rouille", (-2.52 + 0.1 * i, 2.48 + 0.06 * (i % 2), -0.9 + 0.12 * i), (0, 1, 0), [(0.02, 0), (0.04, 0.04), (0.02, 0.09)], 8)


@module("chaudiere", moss=0.5, moss_top=0.7)
def chaudiere(k):
    """Chaudière à deux foyers vue de face : façade ronde rivetée, portes de foyer, orgue de tubes, cheminée."""
    y = bed(k, 4.8, 2.9, 0.36)
    cy, r = 2.55, 1.72
    # virole en trois anneaux à recouvrement, façade bombée
    for i, (za, zb) in enumerate(((-1.15, -0.1), (-0.12, 0.85), (0.83, 1.7))):
        rr = r + (0.03 if i % 2 == 0 else 0.0)
        k.lathe("Rouille", (0, cy, za), (0, 0, 1), [(rr, 0), (rr, zb - za)], 48, 0.012, caps=False)
        k.bolt_ring("Rouille", (0, cy, za + 0.07), (0, 1, 0.0001), 0.0, 0, 0.02)
        for a in range(44):
            t = 2 * math.pi * a / 44
            k.bolt("Rouille", (math.cos(t) * rr, cy + math.sin(t) * rr, za + 0.08), (math.cos(t), math.sin(t), 0), 0.03, False)
    k.lathe("Rouille", (0, cy, -1.12), (0, 0, -1), [(r + 0.02, -0.04), (r + 0.08, 0.0), (r + 0.08, 0.1), (r - 0.06, 0.13), (r - 0.4, 0.2), (0.01, 0.24)], 48)
    k.bolt_ring("Rouille", (0, cy, -1.23), (0, 0, -1), r + 0.0, 36, 0.034, False)
    # deux foyers : bouche, porte entrouverte sur un filet de braise, charnières
    for s in (-1, 1):
        x, yy = s * 0.74, cy - 0.62
        k.lathe("Acier", (x, yy, -1.3), (0, 0, -1), [(0.6, 0), (0.6, 0.12), (0.5, 0.17)], 28)
        k.bolt_ring("Acier", (x, yy, -1.42), (0, 0, -1), 0.545, 12, 0.03)
        k.box("Braise", (x, yy, -1.465), (0.6, 0.66, 0.02), 0.0)
        if s < 0:   # foyer de gauche ouvert : porte rabattue, grille devant la braise
            k.box("Acier", (x - 0.52, yy, -1.78), (0.08, 0.7, 0.58), 0.03, (0, 14, 0))
            k.box("Acier", (x, y + 0.18, -1.5), (0.8, 0.3, 0.35), 0.03)
            k.box("Braise", (x, y + 0.2, -1.68), (0.56, 0.09, 0.02), 0.0)
            for i in range(5):
                k.box("Fonte", (x - 0.24 + 0.12 * i, yy, -1.485), (0.035, 0.62, 0.03), 0.0)
            continue
        k.box("Acier", (x + s * 0.06, yy, -1.52), (0.62, 0.7, 0.08), 0.03, (0, 0, 0))
        for i in range(3):
            k.box("Vide", (x + s * 0.06, yy - 0.16 + 0.16 * i, -1.563), (0.36, 0.035, 0.02), 0.0)
        for dy in (-0.2, 0.2):
            k.box("Rouille", (x + s * 0.22, yy + dy, -1.57), (0.5, 0.07, 0.03), 0.01)
            k.cyl("Rouille", (x + s * 0.46, yy + dy - 0.07, -1.55), (x + s * 0.46, yy + dy + 0.07, -1.55), 0.035, 8, 0.0)
        k.beam("Rouille", (x - s * 0.24, yy - 0.08, -1.58), (x - s * 0.24, yy + 0.12, -1.66), 0.03, 0.04)
        k.box("Acier", (x, y + 0.18, -1.5), (0.8, 0.3, 0.35), 0.03)   # cendrier
        k.box("Braise", (x, y + 0.2, -1.68), (0.56, 0.09, 0.02), 0.0)
    # trou d'homme ovale et ses deux arcades de serrage
    k.lathe("Rouille", (0, cy + 0.78, -1.3), (0, 0, -1), [(0.4, 0), (0.4, 0.1), (0.3, 0.14), (0.3, 0.17), (0.01, 0.2)], 26)
    k.bolt_ring("Acier", (0, cy + 0.78, -1.4), (0, 0, -1), 0.35, 10, 0.032)
    gauge(k, (-0.62, cy + 0.95, -1.36), 0.17)
    # plaque de timbre et sifflet à droite : la façade ne doit pas faire visage
    k.box("Cuivre", (0.78, cy + 0.72, -1.38), (0.42, 0.26, 0.03), 0.01, (0, 0, -4))
    k.pipe("Cuivre", [(0.3, cy + 1.35, -1.3), (0.3, cy + 1.35, -1.55), (0.98, cy + 1.05, -1.55), (0.98, cy + 1.05, -1.2)], 0.045, 10)
    for s in (-1, 1):   # niveaux d'eau
        k.cyl("Cuivre", (s * 1.12, cy + 0.2, -1.42), (s * 1.12, cy + 0.85, -1.42), 0.04, 10, 0.0)
        for yy in (cy + 0.2, cy + 0.85):
            k.lathe("Cuivre", (s * 1.12, yy, -1.24), (0, 0, -1), [(0.05, 0), (0.05, 0.2), (0.075, 0.2), (0.075, 0.26)], 10)
    k.pipe("Cuivre", [(-1.95, 4.6, -1.0), (-1.95, 3.5, -1.62), (-0.42, 2.75, -1.66), (-0.05, 2.35, -1.66), (-0.05, 0.75, -1.62)], 0.1, 14, collar=0.15)
    # berceaux
    for z in (-0.6, 1.0):
        k.box("Acier", (0, y + 0.22, z), (3.0, 0.44, 0.3), 0.03)
        for s in (-1, 1):
            k.hull("Acier", [V(s * 0.9, y + 0.4, z - 0.15), V(s * 1.7, y + 0.4, z - 0.15), V(s * 1.7, y + 0.4, z + 0.15), V(s * 0.9, y + 0.4, z + 0.15)],
                   [V(s * 1.42, cy - 0.72, z - 0.15), V(s * 1.78, cy - 0.72, z - 0.15), V(s * 1.78, cy - 0.72, z + 0.15), V(s * 1.42, cy - 0.72, z + 0.15)], 0.02)
    # dôme de vapeur, soupapes, orgue de tubes gothique et cheminée
    k.lathe("Rouille", (0, cy + 1.6, 0.0), (0, 1, 0), [(0.62, 0), (0.62, 0.16), (0.52, 0.2), (0.52, 0.8), (0.42, 1.05), (0.2, 1.16), (0.01, 1.2)], 28)
    k.bolt_ring("Rouille", (0, cy + 1.78, 0.0), (0, 1, 0), 0.57, 14, 0.03)
    for i in range(7):
        x = -1.5 + 0.5 * i
        if abs(x) < 0.3:
            continue
        top = 7.2 + 1.5 * (1 - abs(x) / 1.6)
        k.pipe("Cuivre", [(x, cy + 1.2, 0.7), (x, top, 0.7), (x * 1.02, top, 1.6)], 0.13, 14)
        k.lathe("Rouille", (x, 5.3, 0.7), (0, 1, 0), [(0.17, 0), (0.19, 0.05), (0.19, 0.12), (0.17, 0.17)], 14)
    k.box("Rouille", (0, 6.1, 0.72), (3.5, 0.14, 0.12), 0.02)
    k.lathe("Acier", (0, cy + 2.6, 0.9), (0, 1, 0), [(0.46, 0), (0.46, 5.4)], 24)
    for yy in (6.4, 8.2, 9.8):
        k.lathe("Rouille", (0, yy, 0.9), (0, 1, 0), [(0.5, 0), (0.5, 0.1)], 24)
    k.pipe("Cuivre", [(0.5, cy + 2.2, 0), (2.2, cy + 2.2, 0), (2.2, 1.0, -0.4), (2.2, 0.5, -0.4)], 0.09, 12)
    wheel_valve(k, (2.2, 2.6, -0.62), (0, 0, -1), 0.24)
    for i in range(16):   # tas de charbon et pelle
        a, q = k.rng.uniform(0, 6.28), k.rng.uniform(0, 0.42)
        k.blob("Charbon", (-2.15 + math.cos(a) * q, y + 0.1 + (0.42 - q) * 0.5, -1.0 + math.sin(a) * q), k.rng.uniform(0.1, 0.17))


@module("cuves", moss=0.9, moss_top=2.6)
def cuves(k):
    """Grande cuve rivetée à trappe ronde, petite cuve verdie, tuyauterie coudée (référence, à droite)."""
    y = bed(k, 4.8, 2.7, 0.36)
    # grande cuve
    x, r = 0.75, 1.3
    for a in range(4):
        t = math.pi / 4 + a * math.pi / 2
        k.box("Acier", (x + math.cos(t) * r * 0.82, y + 0.25, math.sin(t) * r * 0.82), (0.24, 0.5, 0.24), 0.02)
    k.lathe("Rouille", (x, y + 0.42, 0), (0, 1, 0), [(0.3, -0.1), (0.95, 0.02), (r, 0.3), (r, 1.65)], 40)
    k.lathe("Rouille", (x, y + 2.05, 0), (0, 1, 0), [(r + 0.025, 0), (r + 0.025, 1.6)], 40, 0.01, caps=False)
    k.lathe("Rouille", (x, y + 3.63, 0), (0, 1, 0), [(r, 0), (r, 0.35), (r * 0.92, 0.72), (r * 0.68, 1.05), (r * 0.36, 1.24), (0.3, 1.28), (0.3, 1.5), (0.2, 1.52)], 40)
    for yy in (y + 0.75, y + 2.06, y + 3.62):
        k.lathe("Rouille", (x, yy, 0), (0, 1, 0), [(r + 0.05, 0), (r + 0.07, 0.02), (r + 0.07, 0.17), (r + 0.05, 0.19)], 40)
        for a in range(36):
            t = 2 * math.pi * a / 36
            k.bolt("Rouille", (x + math.cos(t) * (r + 0.07), yy + 0.095, math.sin(t) * (r + 0.07)), (math.cos(t), 0, math.sin(t)), 0.03, False)
    k.lathe("Acier", (x - 0.12, y + 2.75, -r + 0.02), (0, 0, -1), [(0.52, 0), (0.52, 0.14), (0.43, 0.18), (0.43, 0.22), (0.3, 0.27), (0.01, 0.3)], 30)
    k.bolt_ring("Rouille", (x - 0.12, y + 2.75, -r - 0.12), (0, 0, -1), 0.475, 12, 0.036)
    k.box("Rouille", (x - 0.12, y + 2.75, -r - 0.3), (0.9, 0.09, 0.05), 0.015)
    gauge(k, (x + 0.72, y + 3.1, -r + 0.12), 0.15)
    k.pipe("Rouille", [(x, 5.4, 0), (x, 7.0, 0), (x, 7.0, 1.4)], 0.2, 16)
    k.pipe("Cuivre", [(x + r - 0.1, 1.5, 0), (x + r + 0.5, 1.5, 0), (x + r + 0.5, 8.6, 0.2), (x + r + 0.5, 8.6, 1.5)], 0.13, 14)
    wheel_valve(k, (x + r + 0.5, 3.0, -0.28), (0, 0, -1), 0.28)
    # petite cuve élancée verdie
    x2, r2 = -1.62, 0.62
    k.lathe("Verdi", (x2, y, -0.2), (0, 1, 0), [(0.72, 0), (0.72, 0.12), (r2, 0.2), (r2, 2.9), (r2 * 0.86, 3.2), (r2 * 0.5, 3.42), (0.18, 3.5), (0.18, 3.75)], 28)
    for yy in (y + 0.7, y + 1.8, y + 2.8):
        k.lathe("Rouille", (x2, yy, -0.2), (0, 1, 0), [(r2 + 0.035, 0), (r2 + 0.035, 0.1)], 28, 0.01)
        k.box("Rouille", (x2, yy + 0.05, -0.2 - r2 - 0.06), (0.14, 0.14, 0.08), 0.015)
        k.bolt("Rouille", (x2, yy + 0.05, -0.2 - r2 - 0.1), (0, 0, -1), 0.03)
    k.pipe("Rouille", [(x2, 4.2, -0.2), (x2, 5.6, -0.2), (x2 + 1.0, 5.6, 0.0), (x2 + 1.35, 5.6, 0.0)], 0.13, 14)
    k.pipe("Cuivre", [(x2 + 0.4, 1.0, -0.5), (x2 + 1.1, 1.0, -0.95), (0.35, 1.0, -0.95)], 0.09, 12)
    wheel_valve(k, (x2 + 1.1, 1.0, -1.2), (0, 0, -1), 0.2)
    # échelle à crinoline de la grande cuve
    lx = x + 0.95
    for s in (-1, 1):
        k.cyl("Acier", (lx + s * 0.2, y, -r + 0.15), (lx + s * 0.2, 5.0, -r + 0.15), 0.025, 8, 0.0)
    for i in range(14):
        k.cyl("Acier", (lx - 0.2, y + 0.25 + i * 0.3, -r + 0.15), (lx + 0.2, y + 0.25 + i * 0.3, -r + 0.15), 0.016, 6, 0.0)


@module("machine_volant", moss=0.4, moss_top=0.7)
def machine_volant(k):
    """Machine à vapeur à balancier : grand volant à rayons, bielle, cylindre, fronton à lancettes."""
    import numpy as np
    y = bed(k, 4.8, 2.7, 0.36)
    cx, cy, r = -0.75, 2.55, 1.95
    # jante en segments, moyeu, huit rayons galbés
    k.lathe("Rouille", (cx, cy, -0.72), (0, 0, 1), [(r - 0.26, 0), (r, 0), (r + 0.03, 0.05), (r + 0.03, 0.29), (r, 0.34), (r - 0.26, 0.34), (r - 0.26, 0)], 56, 0.0, caps=False)
    for i in range(28):
        a = 2 * math.pi * i / 28
        k.bolt("Acier", (cx + math.cos(a) * (r - 0.13), cy + math.sin(a) * (r - 0.13), -0.72), (0, 0, -1), 0.04)
    for i in range(8):
        a = 2 * math.pi * i / 8 + 0.2
        d = np.array([math.cos(a), math.sin(a), 0])
        c = np.array([cx, cy, -0.55])
        k.beam("Rouille", c + d * 0.3, c + d * (r - 0.2), 0.12, 0.2, 0.03, (-d[1], d[0], 0))
        k.beam("Rouille", c + d * (r - 0.5), c + d * (r - 0.22), 0.14, 0.34, 0.04, (-d[1], d[0], 0))
    k.lathe("Acier", (cx, cy, -0.95), (0, 0, 1), [(0.2, 0), (0.2, 0.12), (0.42, 0.18), (0.42, 0.62), (0.2, 0.7), (0.2, 2.3)], 24)
    k.bolt_ring("Rouille", (cx, cy, -0.78), (0, 0, -1), 0.32, 8, 0.045)
    # paliers en A
    for z in (0.25, 1.1):
        for s in (-1, 1):
            k.beam("Acier", (cx + s * 1.05, y, z), (cx + s * 0.16, cy - 0.1, z), 0.16, 0.24, 0.02, (0, 0, 1))
        k.box("Acier", (cx, cy, z), (0.62, 0.5, 0.26), 0.05)
        k.box("Acier", (cx, y + 0.95, z), (1.3, 0.14, 0.14), 0.02)
        for s in (-1, 1):
            k.bolt("Acier", (cx + s * 0.22, cy + 0.25, z), (0, 1, 0), 0.05)
    # engrenage secondaire
    gx, gy, gr = cx + 1.55, 1.15, 0.62
    k.lathe("Acier", (gx, gy, 0.0), (0, 0, 1), [(gr, 0), (gr, 0.2)], 36, 0.0)
    for i in range(22):
        a = 2 * math.pi * i / 22
        k.box("Acier", (gx + math.cos(a) * (gr + 0.05), gy + math.sin(a) * (gr + 0.05), 0.1), (0.09, 0.16, 0.2), 0.012, (0, 0, math.degrees(a) - 90 + 90))
    # cylindre vertical à droite, bielle vers le balancier
    px = 1.62
    k.lathe("Rouille", (px, y, 0.0), (0, 1, 0), [(0.78, 0), (0.78, 0.14), (0.6, 0.2), (0.6, 1.9), (0.74, 1.96), (0.74, 2.14), (0.4, 2.26), (0.2, 2.4)], 30)
    k.bolt_ring("Acier", (px, y + 2.14, 0), (0, 1, 0), 0.66, 12, 0.05)
    for i in range(18):   # lattes de bois cerclées d'un cylindre isolé : ici cuivre
        a = 2 * math.pi * i / 18
        k.box("Cuivre", (px + math.cos(a) * 0.61, y + 1.05, math.sin(a) * 0.61), (0.2, 1.5, 0.05), 0.012, (0, -math.degrees(a) + 90, 0))
    for yy in (y + 0.5, y + 1.55):
        k.lathe("Rouille", (px, yy, 0), (0, 1, 0), [(0.665, 0), (0.665, 0.09)], 30, 0.01)
    k.cyl("Acier", (px, y + 2.3, 0), (px, 5.5, 0), 0.08, 14, 0.0)
    # colonnes cannelées et balancier
    for z in (-0.35, 0.75):
        k.lathe("Rouille", (0.55, y, z), (0, 1, 0), [(0.24, 0), (0.24, 0.2), (0.15, 0.32), (0.13, 4.6), (0.2, 4.75), (0.26, 4.8), (0.26, 4.95)], 14)
    k.box("Rouille", (0.55, 5.55, 0.2), (0.62, 0.36, 1.6), 0.04)
    def lever(z):
        prof = [(-2.0, 0.16), (-1.1, 0.34), (0.0, 0.46), (0.75, 0.34), (1.35, 0.16)]
        bx, by, tilt = 0.55, 5.98, -0.09
        for (xa, ha), (xb, hb) in zip(prof, prof[1:]):
            ya, yb = by + tilt * xa, by + tilt * xb
            k.hull("Rouille", [V(bx + xa, ya - ha, z - 0.05), V(bx + xb, yb - hb, z - 0.05), V(bx + xb, yb + hb, z - 0.05), V(bx + xa, ya + ha, z - 0.05)],
                   [V(bx + xa, ya - ha, z + 0.05), V(bx + xb, yb - hb, z + 0.05), V(bx + xb, yb + hb, z + 0.05), V(bx + xa, ya + ha, z + 0.05)], 0.012)
        for xa in (-1.9, 0.0, 1.07):
            k.lathe("Acier", (bx + xa, by + tilt * xa, z - 0.1), (0, 0, 1), [(0.13, 0), (0.13, 0.2)], 14)
    lever(-0.12)
    lever(0.16)
    k.cyl("Acier", (0.55 + 1.07, 5.88, -0.2), (0.55 + 1.07, 5.88, 0.24), 0.09, 12, 0.0)
    a = 0.9
    crank = (cx + 0.75 * math.cos(a + 2.2), cy + 0.75 * math.sin(a + 2.2))
    k.beam("Acier", (0.55 - 1.9, 6.15, -0.98), (crank[0], crank[1], -0.98), 0.1, 0.17, 0.02, (0, 0, 1))
    k.cyl("Acier", (0.55 - 1.9, 6.15, -1.05), (0.55 - 1.9, 6.15, 0.24), 0.08, 12, 0.0)
    k.beam("Rouille", (cx, cy, -0.9), (crank[0], crank[1], -0.9), 0.1, 0.24, 0.03, (0, 0, 1))
    k.lathe("Acier", (crank[0], crank[1], -1.08), (0, 0, 1), [(0.14, 0), (0.14, 0.2)], 14)
    # régulateur à boules
    k.cyl("Cuivre", (2.35, y, -0.8), (2.35, 3.4, -0.8), 0.05, 10, 0.0)
    for s in (-1, 1):
        k.beam("Cuivre", (2.35, 3.3, -0.8), (2.35 + s * 0.3, 2.85, -0.8), 0.03, 0.04)
        k.lathe("Cuivre", (2.35 + s * 0.3, 2.68, -0.8), (0, 1, 0), [(0.02, 0), (0.09, 0.03), (0.12, 0.11), (0.09, 0.19), (0.02, 0.22)], 14)
    k.pipe("Cuivre", [(px + 0.4, 2.2, 0.5), (px + 0.9, 2.2, 0.9), (px + 0.9, 7.6, 1.0), (px + 0.9, 7.6, 1.8)], 0.12, 14)
    k.box("Rouille", (0.35, 7.6, 1.2), (4.6, 0.2, 0.2), 0.02)


# --- haut-fourneau ---------------------------------------------------------------------------------------------------
FUR = ARENA["forges"]["furnace"]
MOUTH = (0.30, 1.32)   # gueule modélisée : demi-largeur (part de la largeur du four), hauteur (× mouth_height du jeu)


@module("haut_fourneau", moss=0.0)
def haut_fourneau(k):
    """Haut-fourneau : origine sur l'axe de la travée, au sol, z = 0 à l'axe du four."""
    w, h, mh = FUR["width"], FUR["height"], FUR["mouth_height"] * MOUTH[1]
    rb = w / 2
    front = -rb * math.cos(math.pi / 8)
    k.box("PierreTaille", (0, 0.2, 0.1), (w + 0.9, 0.4, 3.9), 0.05)
    # cuve octogonale en assises de pierre, cerclages boulonnés
    n = 9
    for i in range(n):
        y0, y1 = 0.4 + (h - 0.4) * i / n, 0.4 + (h - 0.4) * (i + 1) / n
        r0, r1 = rb * (1 - 0.3 * i / n), rb * (1 - 0.3 * (i + 1) / n)
        for f in range(8):
            a0, a1 = math.pi / 8 + f * math.pi / 4, math.pi / 8 + (f + 1) * math.pi / 4
            mid = (a0 + a1) / 2
            if math.sin(mid) < -0.9 and y0 < 0.4 + mh:      # face avant : place de la gueule
                continue
            for j in range(2):
                b0 = a0 + (a1 - a0) * j / 2
                b1 = a0 + (a1 - a0) * (j + 1) / 2

                def at(a, r, q=0.0):
                    # point sur la corde de la face, pas sur le cercle
                    k2 = math.cos(math.pi / 8) / math.cos(a - mid)
                    return r * k2 * math.cos(a) * (1 - q), r * k2 * math.sin(a) * (1 - q)
                g = 0.004
                bot = [at(b0 + g, r0), at(b1 - g, r0), at(b1 - g, r0, 0.3), at(b0 + g, r0, 0.3)]
                top = [at(b0 + g, r1), at(b1 - g, r1), at(b1 - g, r1, 0.3), at(b0 + g, r1, 0.3)]
                off = 0.5 * (i % 2)
                k.hull("PierreTaille", [V(x, y0 + 0.006, z) for x, z in bot], [V(x, y1 - 0.006, z) for x, z in top], 0.025)
                del off
    for yy in (mh + 0.95, 4.75):
        rr = rb * (1 - 0.3 * (yy - 0.4) / (h - 0.4)) + 0.05
        k.lathe("Rouille", (0, yy, 0), (0, 1, 0), [(rr / 1.0, 0), (rr, 0.26)], 8, 0.02, start=math.pi / 8)
        for f in range(8):
            m = f * math.pi / 4
            c = rr * math.cos(math.pi / 8)
            for s in (-0.5, -0.17, 0.17, 0.5):
                k.bolt("Rouille", (c * math.cos(m) - s * rr * 0.62 * math.sin(m), yy + 0.13, c * math.sin(m) + s * rr * 0.62 * math.cos(m)), (math.cos(m), 0, math.sin(m)), 0.045)
    # gueulard, cheminée de tôle rivetée jusqu'à la voûte
    k.lathe("Rouille", (0, h, 0), (0, 1, 0), [(rb * 0.74, 0), (rb * 0.78, 0.06), (rb * 0.78, 0.36), (rb * 0.6, 0.44), (rb * 0.52, 1.1), (rb * 0.4, 1.5), (rb * 0.4, TOP - h - 0.4)], 28)
    for yy in (h + 1.6, h + 3.2, h + 4.8):
        k.lathe("Rouille", (0, yy, 0), (0, 1, 0), [(rb * 0.44, 0), (rb * 0.44, 0.14)], 28, 0.012)
    k.bolt_ring("Acier", (0, h + 0.36, 0), (0, 1, 0), rb * 0.7, 20, 0.05)
    # évents : fentes de braise cerclées de fonte sur les trois faces visibles, la cuve se lit en entier
    yy = 4.12
    rr = rb * (1 - 0.3 * (yy - 0.4) / (h - 0.4)) * math.cos(math.pi / 8)
    for f in (5, 6, 7):
        m = f * math.pi / 4
        n, t = (math.cos(m), 0, math.sin(m)), (-math.sin(m), 0, math.cos(m))
        for s in (-0.42, 0.0, 0.42):
            c = [n[j] * (rr + 0.01) + t[j] * s for j in range(3)]
            k.beam("Braise", (c[0], yy - 0.17, c[2]), (c[0], yy + 0.17, c[2]), 0.1, 0.03, 0.0, n)
            for e in (-0.09, 0.09):
                k.beam("Acier", (c[0] + t[0] * e, yy - 0.24, c[2] + t[2] * e), (c[0] + t[0] * e, yy + 0.24, c[2] + t[2] * e), 0.06, 0.14, 0.01, n)
        for q in (-0.23, 0.23):
            k.beam("Acier", [n[j] * rr + t[j] * -0.6 + (yy + q if j == 1 else 0) for j in range(3)], [n[j] * rr + t[j] * 0.6 + (yy + q if j == 1 else 0) for j in range(3)], 0.07, 0.16, 0.012, (0, 1, 0))
    # tour de gueule : arc gothique de fonte, jambages, linteau, rivets
    gw = w * MOUTH[0]
    for s in (-1, 1):
        k.box("Acier", (s * (gw + 0.2), 0.4 + mh * 0.5, front + 0.12), (0.42, mh + 0.05, 0.94), 0.04)
        for i in range(4):
            k.bolt("Rouille", (s * (gw + 0.2), 0.66 + i * mh * 0.27, front - 0.35), (0, 0, -1), 0.05)
        k.beam("Acier", (s * (gw + 0.3), 0.36 + mh, front - 0.12), (0, mh + 1.35, front - 0.12), 0.5, 0.34, 0.04, (0, 0, 1))
        k.beam("Rouille", (s * (gw + 0.22), 0.52 + mh, front - 0.38), (0, mh + 1.38, front - 0.38), 0.05, 0.16, 0.012, (0, 0, 1))
        # manche à vent : tuyères de cuivre qui entrent dans le ventre
        k.pipe("Cuivre", [(s * 3.1, 2.6, 1.0), (s * 3.1, 2.6, -1.1), (s * 1.75, 1.7, -1.3), (s * 1.6, 1.5, -1.0)], 0.2, 16)
        k.pipe("Rouille", [(s * 3.1, 2.6, 0.6), (s * 3.1, 7.4, 0.6), (s * 1.0, 7.4, 0.3)], 0.17, 16)
    k.box("Acier", (0, 0.4 + mh + 0.12, front - 0.1), (gw * 2 + 0.7, 0.3, 0.5), 0.04)
    k.lathe("Rouille", (0, 0.4 + mh + 0.62, front - 0.2), (0, 0, -1), [(0.24, 0), (0.24, 0.08), (0.15, 0.12)], 20)
    # creuset derrière la gueule, sole
    k.box("Charbon", (0, 0.4 + mh / 2, front + 0.42), (gw * 2 + 0.3, mh + 0.2, 0.1), 0.0)
    k.box("Acier", (0, 0.42, front - 0.4), (gw * 2 + 0.9, 0.12, 0.8), 0.03)
    # scories autour de la rigole
    for i in range(22):
        k.blob("Charbon", (k.rng.choice((-1, 1)) * k.rng.uniform(0.45, 1.5), 0.45 + k.rng.uniform(0, 0.05), front - k.rng.uniform(0.2, 0.75)), k.rng.uniform(0.05, 0.13))


@module("gueule", ground=False, plain=True)
def gueule(k):
    """Bain de métal vu par la gueule : uv 0-1, bas = 0 (M_ArenaMolten). Origine : milieu du bas."""
    w, h = FUR["width"] * MOUTH[0], FUR["mouth_height"] * MOUTH[1]
    n = 8
    for i in range(n):   # légèrement creusé, pour que la lueur tourne avec la caméra
        a, b = i / n, (i + 1) / n
        za, zb = 0.3 * math.sin(math.pi * a), 0.3 * math.sin(math.pi * b)
        k.quad("Gueule", [(-w + 2 * w * b, 0, zb), (-w + 2 * w * a, 0, za), (-w + 2 * w * a, h, za), (-w + 2 * w * b, h, zb)], [(b, 0), (a, 0), (a, 1), (b, 1)], True)


@module("coulee", ground=False, plain=True)
def coulee(k):
    """Rigole de fonte et métal qui coule vers la cour (origine : au sol, sous la gueule ; longueur 1 m, étirée en z)."""
    w = FUR["run_width"]
    k.quad("Coulee", [(-w / 2, 0.06, 0), (w / 2, 0.06, 0), (w / 2, 0.06, -1), (-w / 2, 0.06, -1)], [(0, 0), (1, 0), (1, 5), (0, 5)])
    for s in (-1, 1):
        k.box("Acier", (s * (w / 2 + 0.07), 0.06, -0.5), (0.14, 0.13, 1.0), 0.02)


@module("forge", moss=0.5, moss_top=0.6)
def forge(k):
    """Feu de forge : socle octogonal, vasque de fonte à griffes, braises amoncelées."""
    bh = ARENA["forges"]["base_height"]
    def octo(r0, y0, r1, y1, mat="PierreTaille", b=0.03):
        k.lathe(mat, (0, y0, 0), (0, 1, 0), [(r0, 0), (r1, y1 - y0)], 8, b, start=math.pi / 8)
    octo(0.86, 0, 0.82, 0.2)
    octo(0.68, 0.2, 0.6, bh - 0.16)
    octo(0.74, bh - 0.16, 0.8, bh)
    k.lathe("Acier", (0, bh, 0), (0, 1, 0), [(0.3, 0), (0.24, 0.08), (0.34, 0.16), (0.6, 0.38), (0.68, 0.55), (0.74, 0.56), (0.74, 0.64), (0.66, 0.64), (0.58, 0.46)], 28, caps=False)
    for i in range(6):
        a = 2 * math.pi * i / 6
        pts = [(0.3, 0.06), (0.52, 0.26), (0.76, 0.5), (0.86, 0.82), (0.78, 0.96)]
        for (ra, ya), (rb, yb) in zip(pts, pts[1:]):
            k.beam("Rouille", (math.cos(a) * ra, bh + ya, math.sin(a) * ra), (math.cos(a) * rb, bh + yb, math.sin(a) * rb), 0.07, 0.06, 0.012, (-math.sin(a), 0, math.cos(a)))
    k.lathe("Charbon", (0, bh + 0.44, 0), (0, 1, 0), [(0.58, 0), (0.4, 0.1), (0.05, 0.16)], 16)
    for i in range(46):
        a, q = k.rng.uniform(0, 6.28), 0.55 * math.sqrt(k.rng.random())
        k.blob("Braise" if i % 5 < 2 else "Charbon", (math.cos(a) * q, bh + 0.47 + 0.16 * (1 - q / 0.6), math.sin(a) * q), k.rng.uniform(0.05, 0.1))


@module("flamme", ground=False, plain=True)
def flamme(k):
    """Trois nappes croisées, uv 0-1 (M_FonderieFlamme) ; origine à la base."""
    for i in range(3):
        a = math.pi * i / 3
        c, s = math.cos(a), math.sin(a)
        k.quad("Flamme", [(-0.55 * c, 0, -0.55 * s), (0.55 * c, 0, 0.55 * s), (0.55 * c, 1.7, 0.55 * s), (-0.55 * c, 1.7, -0.55 * s)], [(0, 0), (1, 0), (1, 1), (0, 1)])


@module("vapeur", ground=False, plain=True)
def vapeur(k):
    """Panache : deux nappes bombées face à la cour, uv 0-1 (M_FonderieVapeur) ; origine à la base."""
    for z, w, h, o in ((0.0, 0.95, 3.4, 0.0), (0.45, 1.2, 4.2, 0.5)):
        n = 6
        for i in range(n):
            a, b = i / n, (i + 1) / n
            za, zb = z + 0.35 * (2 * a - 1) ** 2, z + 0.35 * (2 * b - 1) ** 2
            k.quad("Vapeur", [(-w + 2 * w * a, 0, za), (-w + 2 * w * b, 0, zb), (-w + 2 * w * b, h, zb), (-w + 2 * w * a, h, za)], [(a + o * 2, 0), (b + o * 2, 0), (b + o * 2, 1), (a + o * 2, 1)], True)


@module("conduite", moss=0.3)
def conduite(k):
    """Grosse conduite qui descend du chemin de ronde contre un pilier et file vers le fond le long du pilier (référence, à gauche). x = 0 : axe du pilier."""
    for s, r, m in ((1, 0.24, "Rouille"),):
        x = s * 1.05
        k.pipe(m, [(x, TOP + 0.9, 1.9), (x, TOP + 0.9, 0.12), (x, 2.4, 0.12), (x, 2.4, 3.4)], r, 20, collar=r * 1.4)
        for yy in (4.2, 7.2, 10.2):
            k.lathe(m, (x, yy, 0.12), (0, 1, 0), [(r + 0.05, 0), (r + 0.05, 0.16)], 20, 0.012)
            k.box(m, (x, yy + 0.08, 0.42), (0.34, 0.12, 0.36), 0.015)
            k.bolt(m, (x - 0.1, yy + 0.08, 0.12 - r - 0.05), (0, 0, -1), 0.035)
    k.pipe("Cuivre", [(-1.0, TOP - 0.9, 0.42), (-1.0, 3.2, 0.42), (-1.0, 3.2, 3.4)], 0.09, 12)
    wheel_valve(k, (-1.0, 3.9, 0.12), (0, 0, -1), 0.2)
    k.box("Rouille", (-1.0, 3.9, 0.42), (0.26, 0.34, 0.26), 0.03)


# =====================================================================================================================
# Cour
# =====================================================================================================================
@module("socle", moss=1.0, moss_top=0.45, cut=0.45)
def socle(k):
    """Socle octogonal : plinthe, dé, corniche en blocs, pavage rayonnant, huit équerres rivetées (référence). Rayon 1 = 2,6 m."""
    p = ARENA["plinths"][0]
    r, h = p["radius"], p["height"]
    c8 = math.cos(math.pi / 8)

    def course(ro, ri, y0, y1, per, mat="PierreSale", b=0.028, batter=0.0):
        for f in range(8):
            a0 = math.pi / 8 + f * math.pi / 4
            P0, P1 = (math.cos(a0), math.sin(a0)), (math.cos(a0 + math.pi / 4), math.sin(a0 + math.pi / 4))
            for j in range(per):
                t0, t1 = j / per + 0.004, (j + 1) / per - 0.004
                def q(t, rr):
                    return ((P0[0] + (P1[0] - P0[0]) * t) * rr, (P0[1] + (P1[1] - P0[1]) * t) * rr)
                o = k.rng.uniform(-0.006, 0.006)
                k.hull(mat, [V(x, y0, z) for x, z in (q(t0, ro + o), q(t1, ro + o), q(t1, ri), q(t0, ri))],
                       [V(x, y1, z) for x, z in (q(t0, ro + o - batter), q(t1, ro + o - batter), q(t1, ri), q(t0, ri))], b)
    top = r / 1.0
    course(top + 0.12, top - 0.6, 0.0, 0.17, 3)
    course(top - 0.05, top - 0.6, 0.17, h - 0.15, 3)
    course(top + 0.03, top - 0.62, h - 0.15, h, 3, b=0.035)
    # pavage : deux couronnes et une rose centrale de fonte
    course(top - 0.63, top - 1.45, h - 0.1, h - 0.006, 2, "Dalle", 0.018)
    course(top - 1.47, 0.62, h - 0.1, h - 0.006, 1, "Dalle", 0.018)
    k.lathe("Rouille", (0, h - 0.1, 0), (0, 1, 0), [(0.58, 0), (0.58, 0.092)], 8, 0.012, start=math.pi / 8)
    for i in range(8):
        a = i * math.pi / 4
        k.box("Vide", (0.33 * math.cos(a), h - 0.0085, 0.33 * math.sin(a)), (0.06, 0.004, 0.26), 0.0, (0, 90 - math.degrees(a), 0))
        k.bolt("Rouille", (0.5 * math.cos(a + 0.39), h - 0.01, 0.5 * math.sin(a + 0.39)), (0, 1, 0), 0.025, False)
    # équerres de fer aux huit angles
    for i in range(8):
        a = math.pi / 8 + i * math.pi / 4
        ca, sa = math.cos(a), math.sin(a)
        yaw = 90 - math.degrees(a)
        def at(rad, y):
            return (ca * rad, y, sa * rad)
        tx, tz = -sa, ca
        for prof_a, prof_b, w in (((top + 0.17, 0.0), (top + 0.05, h - 0.14), 0.25), ((top + 0.05, h - 0.14), (top + 0.06, h - 0.005), 0.25)):
            (ra, ya), (rb, yb) = prof_a, prof_b
            k.hull("Rouille", [V(ca * ra + tx * w, ya, sa * ra + tz * w), V(ca * ra - tx * w, ya, sa * ra - tz * w), V(ca * (ra - 0.24) - tx * w * 1.5, ya, sa * (ra - 0.24) - tz * w * 1.5), V(ca * (ra - 0.24) + tx * w * 1.5, ya, sa * (ra - 0.24) + tz * w * 1.5)],
                   [V(ca * rb + tx * w * 0.8, yb, sa * rb + tz * w * 0.8), V(ca * rb - tx * w * 0.8, yb, sa * rb - tz * w * 0.8), V(ca * (rb - 0.24) - tx * w * 1.5, yb, sa * (rb - 0.24) - tz * w * 1.5), V(ca * (rb - 0.24) + tx * w * 1.5, yb, sa * (rb - 0.24) + tz * w * 1.5)], 0.014)
        k.box("Rouille", (ca * (top - 0.2), h + 0.004, sa * (top - 0.2)), (0.44, 0.02, 0.5), 0.006, (0, yaw, 0))
        for s in (-1, 1):
            k.bolt("Rouille", (ca * (top + 0.135) + tx * s * 0.11, 0.14, sa * (top + 0.135) + tz * s * 0.11), (ca, 0.3, sa), 0.04, False)
            k.bolt("Rouille", (ca * (top + 0.075) + tx * s * 0.1, 0.37, sa * (top + 0.075) + tz * s * 0.1), (ca, 0.3, sa), 0.04, False)
            k.bolt("Rouille", (ca * (top - 0.12) + tx * s * 0.12, h + 0.012, sa * (top - 0.12) + tz * s * 0.12), (0, 1, 0), 0.028, False)


def game_prop(kind):
    """Îlot du jeu Godot (env_fonderie_<kind>.glb, tools/blender/fonderie/build_props.py) : même modèle, matières du kit."""
    def rename(name):
        low = name.lower()
        for key, mat in (("rouille", "Rouille"), ("acier", "Acier"), ("metal", "Fonte"), ("pierre", "PierreTaille"), ("scorie", "Charbon")):
            if key in low:
                return mat
        return "Rouille"

    def build(k):
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=os.path.join(GAME_PROPS, "env_fonderie_{}.glb".format(kind)))
        new = [o for o in bpy.data.objects if o not in before]
        bpy.context.view_layer.update()
        for o in sorted((o for o in new if o.type == "MESH"), key=lambda o: o.name):
            part = o.name.lower()
            k.join(o, lambda n, part=part: rename(part if any(x in part for x in ("rouille", "acier", "metal", "pierre", "scorie")) else n))
        for o in new:
            bpy.data.objects.remove(o)
        # gravats et rouille tombée au pied : l'îlot appartient au sol (bas : ≤ 9 cm, sans effet sur la collision)
        lx, _, lz = next(i["size"] for i in ARENA["islands"]["items"] if i["kind"] == kind)
        for i in range(34):
            a = k.rng.uniform(0, 2 * math.pi)
            c, s = math.cos(a), math.sin(a)
            q = 1.0 / max(abs(c) / (lx / 2), abs(s) / (lz / 2)) + min(abs(k.rng.gauss(0, 0.07)), 0.09)
            k.blob("PierreSombre" if i % 3 else "Rouille", (c * q, 0.015, s * q), k.rng.uniform(0.025, 0.075), 0.6, 0.3)
    return build


for _kind in ("lingots", "creuset", "caisses", "poutrelles"):
    MODULES["ilot_" + _kind] = (game_prop(_kind), {})

# grilles de caniveau : (x, z de Godot, longueur, largeur, dans le sens x ?) ; hors du centre (inlay_clear_half) et des socles
GRATES = [(-14.0, 9.0, 4.0, 1.6, True), (14.5, 8.0, 4.0, 1.6, False), (15.0, -3.5, 1.6, 4.0, True), (-15.5, -2.0, 1.6, 4.0, True), (0.0, -16.0, 4.8, 1.6, True),
          (0.0, 16.5, 4.8, 1.6, True), (-10.6, -18.2, 4.0, 1.6, True), (10.8, -17.6, 4.0, 1.6, True), (-11.0, 18.6, 4.0, 1.6, True), (11.2, 18.2, 4.0, 1.6, True)]
GATES = json.load(open(os.path.join(REPO, "assets", "data", "arena_maps.json"), encoding="utf-8"))["maps"]["fonderie"]["arena_overrides"]["gate_points"]
for _x, _z, _lx, _lz, _ in GRATES:      # une dalle de porte ne recouvre jamais une grille
    for _gx, _gz in GATES:
        _far = math.hypot(max(abs(_gx - _x) - _lx / 2, 0), max(abs(_gz - _z) - _lz / 2, 0))
        assert math.hypot(_gx, _gz) < SLAB["min_radius"] or _far > math.hypot(SLAB["width"], SLAB["depth"]) / 2, "grille sous une dalle de porte"


# cour du PvP : grilles seulement dans l'anneau du bord (floor.inlay_clear_half), en miroir, loin des Fanaux et des rails
COURT_GRATES = [(s * x, z, lx, lz, lx > lz) for s in (-1, 1) for x, z, lx, lz in
                ((35.5, 9.0, 1.6, 4.0), (35.5, -9.0, 1.6, 4.0), (8.5, 36.0, 4.0, 1.6), (8.5, -36.0, 4.0, 1.6), (31.0, 35.5, 4.0, 1.6), (33.0, -35.0, 4.0, 1.6))]


@module("sol", moss=0.0, ground=False, ao_dist=0.25, rays=10)
def sol(k):
    """Dallage de la cour."""
    paving(k, HALF, 13.5, GRATES, "Dalle", "Joint")
    moule(k)
    raser(k)


@module("sol_debordement", moss=0.0, ground=False, ao_dist=0.25, rays=10)
def sol_debordement(k):
    """Dallage de la grande cour du PvP : mêmes dalles, posées jusqu'à ses murs."""
    paving(k, COURT["half"], COURT["floor"]["inlay_clear_half"], COURT_GRATES, "DalleCour", "JointCour")
    raser(k)


def raser(k, top=0.0195):
    """Rien ne dépasse la collision de plus de 2 cm : une pointe d'éclat ou un boulon plus haut est émoussé."""
    for v in k.bm.verts:
        v.co.z = min(v.co.z, top)


def moule(k):
    """Moule du Contremaître : vraies plaques de fonte posées sur le dallage (fonderie_look.MOULD), chanfrein, boulons bombés et grilles à cadre.
    Dessus à 2 cm au plus, boulons compris : rien n'accroche le pied, et l'arête prend la lumière."""
    m = look.MOULD
    joints = random.Random(41)   # tirage à part

    def piece(x, y, hx, hy, deg, r, flare, side, top, bolts):
        c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))

        def at(lx, ly):   # repère de la pièce → module (x de la cour = y du moule, z = -x du moule)
            return side * (y + lx * s + ly * c), -(x + lx * c - ly * s)

        ring = []
        for ex, ey, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
            wy = hy * (1.0 + ex * flare)
            for q in (0, 30, 60, 90):
                a = math.radians(a0 + q)
                ring.append((ex * (hx - r) + r * math.cos(a), ey * (wy - r) + r * math.sin(a)))
        # une plaque ne se coule pas d'un seul tenant : tronçons de 1,2 à 2 m, jeu franc entre eux, chacun à sa hauteur et avec ses boulons
        n = max(1, round(2 * hx / 1.55))
        cuts = [-hx - 1.0] + [-hx + 2 * hx * (i + joints.uniform(-0.16, 0.16)) / n for i in range(1, n)] + [hx + 1.0]
        for lo, hi in zip(cuts, cuts[1:]):
            part = coupe(coupe(ring, 1, lo + 0.007), -1, -(hi - 0.007))
            if len(part) < 3:
                continue
            high = top - joints.choice((0.0, 0.0, 0.002, 0.004)) if n > 1 else top
            lean = joints.uniform(-0.0006, 0.0006)
            k.hull("FonteSol", [V(*flat(at(*q), -0.05)) for q in part], [V(*flat(at(*q), high + lean * q[1])) for q in part], 0.008, 2)
            k.posees.add(k.count)
            if bolts:
                boulons(part, at, high)

    def flat(p, y):
        return p[0], y, p[1]

    def coupe(ring, sign, lim):
        """Contour convexe gardé du côté sign·x ≥ lim."""
        out = []
        for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
            da, db = sign * ax - lim, sign * bx - lim
            if da >= 0:
                out.append((ax, ay))
            if (da >= 0) != (db >= 0):
                t = da / (da - db)
                out.append((ax + (bx - ax) * t, ay + (by - ay) * t))
        return out

    def boulons(part, at, top):
        pitch, inset, radius = m["bolt"]
        x0, x1 = min(q[0] for q in part), max(q[0] for q in part)
        for q0, q1 in zip(part, part[1:] + part[:1]):
            long = math.hypot(q1[0] - q0[0], q1[1] - q0[1])
            if long < 0.5:
                continue
            nx, ny = -(q1[1] - q0[1]) / long, (q1[0] - q0[0]) / long   # vers l'intérieur : contour dans le sens direct
            n = max(2, round((long - 2 * inset) / pitch) + 1)
            for i in range(n):
                t = (inset + (long - 2 * inset) * i / (n - 1)) / long
                a, b = at(q0[0] + (q1[0] - q0[0]) * t + nx * inset, q0[1] + (q1[1] - q0[1]) * t + ny * inset)
                if joints.random() < 0.12:   # boulon perdu : il reste son trou
                    k.lathe("Vide", (a, top - 0.002, b), (0, 1, 0), [(radius * 0.8, 0), (radius * 0.8, 0.003)], 10)
                else:
                    k.lathe("Vide", (a, top - 0.002, b), (0, 1, 0), [(radius * 1.55, 0), (radius * 1.55, 0.0028)], 12)   # crasse tassée autour de la tête
                    k.posees.add(k.count)
                    k.lathe("Acier", (a, top - 0.001, b), (0, 1, 0), [(radius * 1.15, 0), (radius * 1.15, 0.0045), (radius * 0.9, 0.0075), (radius * 0.35, 0.0085)], 10)
                k.posees.add(k.count)

    piece(*m["runner"], 1, 0.004, False)
    tops = {}
    for i, part in enumerate(m["parts"]):
        tops[i] = 0.007 + 0.005 * (i % 2)   # deux épaisseurs : une pièce qui en recouvre une autre garde son bord
        for side in ((1,) if part[1] == 0.0 else (1, -1)):
            piece(*part, side, tops[i], min(part[2], part[3]) > 0.5)
    for x, y, hx, hy, deg in m["slots"]:   # fentes : fond noir et cadre en relief
        top = min(((math.hypot(x - p[0], y - p[1]), tops[i]) for i, p in enumerate(m["parts"])))[1]
        c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
        for side in ((1,) if y == 0.0 else (1, -1)):
            def at(lx, ly):
                return side * (y + lx * s + ly * c), -(x + lx * c - ly * s)
            def bar(mat, lx, ly, wx, wy, low, high, bevel):
                pts = [at(lx + a * wx, ly + b * wy) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                k.hull(mat, [V(a, low, b) for a, b in pts], [V(a, high, b) for a, b in pts], bevel)
                k.posees.add(k.count)
            bar("Vide", 0, 0, hx, hy, top - 0.01, top + 0.001, 0.0)
            for e in (-1, 1):
                bar("FonteSol", 0, e * (hy + 0.014), hx + 0.028, 0.014, top - 0.01, top + 0.007, 0.004)
                bar("FonteSol", e * (hx + 0.014), 0, 0.014, hy, top - 0.01, top + 0.007, 0.004)
            n = int(max(hx, hy) * 2 / 0.42)
            for i in range(1, n):
                t = -1 + 2 * i / n
                bar("FonteSol", *((t * hx, 0, 0.014, hy) if hx > hy else (0, t * hy, hx, 0.014)), top - 0.01, top + 0.006, 0.003)


def eclat(k, x, z, r, y=0.0, mat="PierreSombre"):
    """Éclat de pierre anguleux, posé à plat."""
    k.box(mat, (x, y + r * 0.28, z), (r * 2.0, r * 0.8, r * 1.3), 0.0, (k.rng.uniform(-16, 16), k.rng.uniform(0, 180), k.rng.uniform(-16, 16)), taper=0.7, jitter=r * 0.22)


def miettes(k, tas):
    """Éclats tombés du mur sur une travée : tas serrés au pied du muret, trois tailles, quelques cailloux qui ont roulé. Sous la cheville (≤ 9 cm)."""
    for t, big in tas:
        for _ in range(int(14 + 44 * big)):
            out = 0.07 + abs(k.rng.gauss(0, 0.16 + 0.34 * big))
            x = t + k.rng.gauss(0, 0.25 + 0.55 * big)
            if abs(x) < H - 0.1 and out < 1.7:
                u = k.rng.random()
                r = 0.014 + 0.016 * k.rng.random() if u < 0.62 else 0.030 + 0.022 * k.rng.random() if u < 0.92 else 0.055 + 0.022 * k.rng.random()
                eclat(k, x, -out, r * (1.0 if out < 0.7 else 0.6), -0.006, "PierreSale" if k.rng.random() < 0.35 else "PierreSombre")


@module("eclats_a", moss=0.0, ground=False)
def eclats_a(k):
    miettes(k, ((-2.9, 0.35), (-0.4, 1.0), (2.6, 0.15)))


@module("eclats_b", moss=0.0, ground=False)
def eclats_b(k):
    miettes(k, ((-3.3, 0.1), (1.3, 0.55), (3.1, 0.8)))


def paving(k, half, clear, grates, stone, gap):
    """Grandes dalles posées une à une (référence), joints creux, grilles de caniveau. x, z de la cour ; dessus à y ≤ 0. clear : pierre seule en deçà."""
    lim = half + 0.05
    k.box(gap, (0, -0.13, 0), (2 * (half + 8), 0.1, 2 * (half + 8)), 0.0, fixed=2)
    casse = random.Random(int(half * 10))   # tirage à part : le dessin du dallage ne bouge pas
    rects = [(x - lx / 2 - 0.02, z - lz / 2 - 0.02, x + lx / 2 + 0.02, z + lz / 2 + 0.02) for x, z, lx, lz, _ in grates]

    def slab(x0, z0, x1, z1):
        """Dalle, découpée autour des grilles."""
        for a, b, c, d in rects:
            if x0 < c - 1e-4 and x1 > a + 1e-4 and z0 < d - 1e-4 and z1 > b + 1e-4:
                for part in ((x0, z0, min(x1, a), z1), (max(x0, c), z0, x1, z1), (max(x0, a), z0, min(x1, c), min(z1, b)), (max(x0, a), max(z0, d), min(x1, c), z1)):
                    if part[2] - part[0] > 0.03 and part[3] - part[1] > 0.03:
                        slab(*part)
                return
        g = 0.009
        sink = -0.002 - 0.012 * k.rng.random() ** 2
        tilt = [k.rng.uniform(-0.003, 0.0) for _ in range(4)]
        pts = [(x0 + g, z0 + g), (x1 - g, z0 + g), (x1 - g, z1 - g), (x0 + g, z1 - g)]
        ts = list(tilt)
        # un coin cassé de temps en temps
        if k.rng.random() < 0.0 and min(x1 - x0, z1 - z0) > 0.7:
            i = k.rng.randrange(4)
            c, d = 0.1 + 0.16 * k.rng.random(), 0.1 + 0.16 * k.rng.random()
            sx, sz = (1, -1, -1, 1)[i], (1, 1, -1, -1)[i]
            px, pz = pts[i]
            two = [(px, pz + sz * d), (px + sx * c, pz)]
            if i in (1, 3):
                two = two[::-1]
            pts[i:i + 1] = two
            ts[i:i + 1] = [ts[i] - 0.004, ts[i] - 0.004]
        far = max(abs(x0 + x1), abs(z0 + z1)) / 2
        plate = far > clear and min(x1 - x0, z1 - z0) > 0.9 and k.rng.random() < 0.07
        if plate:   # tôle rivetée qui remplace une dalle, en bordure seulement (centre de pierre, mat)
            cx, cz = (x0 + x1) / 2, (z0 + z1) / 2
            k.box("Tole", (cx, -0.03, cz), (x1 - x0 - 0.02, 0.05, z1 - z0 - 0.02), 0.008)
            for sx in (-1, 1):
                for sz in (-1, 0, 1):
                    k.bolt("Tole", (cx + sx * ((x1 - x0) / 2 - 0.09), -0.008, cz + sz * ((z1 - z0) / 2 - 0.09)), (0, 1, 0), 0.022, False)
            return
        if far > clear * 0.62 and min(x1 - x0, z1 - z0) > 0.9 and casse.random() < 0.085:
            pave, k.rng = k.rng, casse
            brisee(x0 + g, z0 + g, x1 - g, z1 - g)
            k.rng = pave
            return
        k.hull(stone, [V(x, -0.09, z) for x, z in pts], [V(x, sink + t, z) for (x, z), t in zip(pts, ts)], 0.013)

    def brisee(x0, z0, x1, z1):
        """Dalle éclatée pour de vrai : morceaux affaissés et basculés, un ou deux partis en gravats. Creux de 5 cm au plus, rien ne dépasse de 2 cm."""
        nx, nz = max(2, round((x1 - x0) / 0.62)), 2
        xs = [x0 + (x1 - x0) * i / nx for i in range(nx + 1)]
        grid = {}
        for i in range(nx + 1):
            for j in range(nz + 1):
                edge_x, edge_z = i in (0, nx), j in (0, nz)
                grid[i, j] = (xs[i] + (0 if edge_x else k.rng.uniform(-0.17, 0.17)), z0 + (z1 - z0) * j / nz + (0 if edge_z else k.rng.uniform(-0.17, 0.17)))
        gone = {(k.rng.randrange(nx), k.rng.randrange(nz))} | ({(k.rng.randrange(nx), k.rng.randrange(nz))} if nx > 2 else set())
        for i in range(nx):
            for j in range(nz):
                quad = [grid[i, j], grid[i + 1, j], grid[i + 1, j + 1], grid[i, j + 1]]
                cx, cz = sum(p[0] for p in quad) / 4, sum(p[1] for p in quad) / 4
                if (i, j) in gone:
                    for _ in range(26):
                        u, v = k.rng.random(), k.rng.random()
                        px = (quad[0][0] * (1 - u) + quad[1][0] * u) * (1 - v) + (quad[3][0] * (1 - u) + quad[2][0] * u) * v
                        pz = (quad[0][1] * (1 - u) + quad[1][1] * u) * (1 - v) + (quad[3][1] * (1 - u) + quad[2][1] * u) * v
                        eclat(k, px, pz, 0.022 + 0.055 * k.rng.random() ** 2, -0.062)
                    continue
                low = 0.004 + 0.026 * k.rng.random() ** 1.5
                ax, az = k.rng.uniform(-0.035, 0.035), k.rng.uniform(-0.035, 0.035)
                shrink = [(cx + (px - cx) * 0.975, cz + (pz - cz) * 0.975) for px, pz in quad]
                k.hull(stone, [V(px, -0.09, pz) for px, pz in shrink], [V(px, min(-low + ax * (px - cx) + az * (pz - cz), 0.016), pz) for px, pz in shrink], 0.012)
        for _ in range(9):   # éclats projetés autour
            eclat(k, k.rng.uniform(x0 - 0.35, x1 + 0.35), k.rng.uniform(z0 - 0.35, z1 + 0.35), 0.010 + 0.011 * k.rng.random(), -0.004)

    # rangs de hauteurs inégales, joints décalés, quelques dalles doubles : même dessin que la référence
    z = -lim
    row = 0
    while z < lim - 0.05:
        dz = k.rng.choice((1.05, 1.2, 1.2, 1.4))
        z1 = z + dz if lim - (z + dz) > 0.7 else lim
        x = -lim - k.rng.uniform(0.0, 1.6)
        while x < lim - 0.05:
            dx = k.rng.choice((1.1, 1.5, 1.8, 2.1, 2.5))
            x1 = x + dx if lim - (x + dx) > 0.6 else lim
            a, b = max(x, -lim), min(x1, lim)
            if b - a > 0.15:
                if k.rng.random() < 0.12 and z1 - z > 1.1:
                    m = (z + z1) / 2
                    slab(a, z, b, m)
                    slab(a, m, b, z1)
                else:
                    slab(a, z, b, z1)
            x = x1
        z = z1
        row += 1
    # grilles : cadre, traverses, barreaux au-dessus d'une fosse
    for gx, gz, lx, lz, _ in grates:
        k.box("Vide", (gx, -0.075, gz), (lx, 0.005, lz), 0.0)
        for s in (-1, 1):
            k.box("Rouille", (gx + s * (lx / 2 - 0.05), -0.03, gz), (0.1, 0.052, lz), 0.008)
            k.box("Rouille", (gx, -0.03, gz + s * (lz / 2 - 0.05)), (lx - 0.2, 0.052, 0.1), 0.008)
        along = lx >= lz
        long_, short = (lx, lz) if along else (lz, lx)
        n = int((long_ - 0.2) / 0.105)
        for i in range(n):
            t = -long_ / 2 + 0.15 + (long_ - 0.3) * i / (n - 1)
            c = (gx + t, -0.034, gz) if along else (gx, -0.034, gz + t)
            k.box("Fonte", c, (0.032, 0.04, short - 0.18) if along else (short - 0.18, 0.04, 0.032), 0.005)
        for q in (-0.25, 0.25):
            c = (gx, -0.03, gz + q * short) if along else (gx + q * short, -0.03, gz)
            k.box("Fonte", c, (long_ - 0.2, 0.03, 0.05) if along else (0.05, 0.03, long_ - 0.2), 0.005)
        for sx in (-1, 1):
            for sz in (-1, 1):
                k.lathe("Fonte", (gx + sx * (lx / 2 - 0.05), -0.006, gz + sz * (lz / 2 - 0.05)), (0, 1, 0), [(0.026, 0), (0.02, 0.005)], 8)


# =====================================================================================================================
# Forteresse au loin (origine au sol, au centre du volume ; face décorée vers -z, donc vers la cour)
# =====================================================================================================================
def lancet(k, x, y, w, h, z, lit=False, deep=0.35):
    """Lancette : encadrement et vide (ou vitre éclairée)."""
    pts = [(-w / 2, 0), (w / 2, 0), (w / 2, h * 0.66), (w * 0.32, h * 0.86), (0, h), (-w * 0.32, h * 0.86), (-w / 2, h * 0.66)]
    k.hull("Fenetre" if lit else "Vide", [V(x + a, y + b, z - 0.03) for a, b in pts], [V(x + a, y + b, z + 0.1) for a, b in pts])
    fr = [(a * 1.0, b) for a, b in pts] + [pts[0]]
    for (xa, ya), (xb, yb) in zip(fr, fr[1:]):
        k.beam("TailleLointaine", (x + xa * 1.12, y + ya, z - 0.08), (x + xb * 1.12, y + yb, z - 0.08), 0.24, w * 0.16, 0.0, (0, 0, 1))


def crenels(k, x0, x1, y, z, d, w=1.1, h=1.2):
    n = max(int((x1 - x0) / (w * 1.9)), 1)
    for i in range(n + 1):
        x = x0 + (x1 - x0) * i / n
        k.box("TailleLointaine", (x, y + h / 2, z), (w, h, d), 0.06, jitter=0.03)


def tower(k, x, z, r, h, seg=8, spire=0.0, lit=()):
    k.lathe("PierreLointaine", (x, 0, z), (0, 1, 0), [(r * 1.12, 0), (r, 4), (r * 0.97, h)], seg, start=math.pi / seg)
    for f in (0.45, 0.78):
        k.lathe("TailleLointaine", (x, h * f, z), (0, 1, 0), [(r * 1.05, 0), (r * 1.05, 0.5)], seg, 0.05, start=math.pi / seg)
    for i in range(seg * 2):
        a = 2 * math.pi * i / (seg * 2)
        k.box("TailleLointaine", (x + r * 1.06 * math.cos(a), h - 0.5, z + r * 1.06 * math.sin(a)), (0.5, 1.2, 0.7), 0.06, (0, 90 - math.degrees(a), 0))
    k.lathe("TailleLointaine", (x, h, z), (0, 1, 0), [(r * 1.22, 0), (r * 1.22, 0.7)], seg, 0.08, start=math.pi / seg)
    for i in range(seg):
        a = 2 * math.pi * (i + 0.5) / seg
        up = 1.3 if spire > 0 else 1.3 * k.rng.choice((0.0, 0.35, 0.8, 1.0, 1.0, 1.0))   # merlons tombés sur les tours sans toit
        if up > 0:
            k.box("TailleLointaine", (x + r * 1.1 * math.cos(a), h + 0.6 + up / 2, z + r * 1.1 * math.sin(a)), (r * 0.46, up, 0.5), 0.06, (0, 90 - math.degrees(a), 0), jitter=0.06)
    if spire > 0:
        k.lathe("Ardoise", (x, h + 0.9, z), (0, 1, 0), [(r * 0.98, 0), (r * 0.86, 0.5), (r * 0.5, spire * 0.45), (0.05, spire)], seg, start=math.pi / seg)
        k.lathe("Fonte", (x, h + 0.85 + spire, z), (0, 1, 0), [(0.05, 0), (0.22, 0.3), (0.05, 0.6), (0.04, 2.0)], 8)
    # mâchicoulis : corbeaux inclinés sous la couronne ; contreforts d'angle ; éclats dans l'arête
    for i in range(seg):
        a = 2 * math.pi * i / seg + math.pi / seg
        ca, sa = math.cos(a), math.sin(a)
        k.hull("TailleLointaine", [V(x + ca * r * 0.9 + s0 * -sa * 0.3, 0, z + sa * r * 0.9 + s0 * ca * 0.3) for s0 in (-1, 1)] + [V(x + ca * r * 1.34 + s0 * -sa * 0.3, 0, z + sa * r * 1.34 + s0 * ca * 0.3) for s0 in (1, -1)],
               [V(x + ca * r * 0.9 + s0 * -sa * 0.24, h * 0.62, z + sa * r * 0.9 + s0 * ca * 0.24) for s0 in (-1, 1)] + [V(x + ca * r * 1.07 + s0 * -sa * 0.24, h * 0.62, z + sa * r * 1.07 + s0 * ca * 0.24) for s0 in (1, -1)], 0.04)
        for q in range(3):
            yy = h * k.rng.uniform(0.64, 0.93)
            k.box("Vide", (x + ca * r * 0.985, yy, z + sa * r * 0.985), (k.rng.uniform(0.2, 0.42), k.rng.uniform(0.25, 0.9), 0.24), 0.0, (0, 90 - math.degrees(a), k.rng.uniform(-25, 25)))
    for i, y in enumerate((h * 0.3, h * 0.6, h * 0.88)):
        for a in (-math.pi / 2 - math.pi / 4, -math.pi / 2, -math.pi / 2 + math.pi / 4):
            c = r * math.cos(math.pi / seg) * (1.02 if seg == 8 else 1.0)
            on = (i, round(math.degrees(a))) in lit
            turn = (0, 90 - math.degrees(a), 0)
            k.box("Fenetre" if on else "Vide", (x + c * math.cos(a), y, z + c * math.sin(a)), (r * 0.13, r * 0.5, 0.1), 0.0, turn)
            d = c + 0.07   # meneau, traverses, appui et linteau : la vitre n'est jamais un rectangle nu
            k.box("TailleLointaine", (x + d * math.cos(a), y, z + d * math.sin(a)), (r * 0.026, r * 0.52, 0.12), 0.0, turn)
            for q in (-0.3, -0.02, 0.26):
                k.box("TailleLointaine", (x + d * math.cos(a), y + r * q, z + d * math.sin(a)), (r * (0.24 if q == -0.3 else 0.14), r * (0.07 if q == -0.3 else 0.022), 0.16), 0.0, turn)
            k.hull("TailleLointaine", [V(x + (d - 0.1) * math.cos(a) - s0 * r * 0.13 * math.sin(a), y + r * 0.23, z + (d - 0.1) * math.sin(a) + s0 * r * 0.13 * math.cos(a)) for s0 in (-1, 1)] + [V(x + (d + 0.12) * math.cos(a) - s0 * r * 0.13 * math.sin(a), y + r * 0.23, z + (d + 0.12) * math.sin(a) + s0 * r * 0.13 * math.cos(a)) for s0 in (1, -1)],
                   [V(x + (d - 0.1) * math.cos(a) - s0 * 0.03 * math.sin(a), y + r * 0.42, z + (d - 0.1) * math.sin(a) + s0 * 0.03 * math.cos(a)) for s0 in (-1, 1)] + [V(x + (d + 0.12) * math.cos(a) - s0 * 0.03 * math.sin(a), y + r * 0.42, z + (d + 0.12) * math.sin(a) + s0 * 0.03 * math.cos(a)) for s0 in (1, -1)], 0.0)


@module("chateau_donjon", cut=2.0, ao_dist=5.0, rays=14)
def chateau_donjon(k):
    """Donjon : corps massif à contreforts, grandes lancettes, quatre tourelles dont une coiffée."""
    k.box("PierreLointaine", (0, 13, 0), (17, 26, 13), 0.1, fixed=2)
    k.box("TailleLointaine", (0, 25.6, 0), (18, 0.9, 14), 0.1)
    crenels(k, -8.6, 8.6, 26, -6.6, 0.8)
    for x in (-5.6, 0, 5.6):
        k.hull("TailleLointaine", [V(x - 2.9, 0, -8.0), V(x - 1.7, 0, -8.0), V(x - 1.7, 0, -6.3), V(x - 2.9, 0, -6.3)], [V(x - 2.7, 22, -6.9), V(x - 1.9, 22, -6.9), V(x - 1.9, 22, -6.3), V(x - 2.7, 22, -6.3)], 0.08)
        lancet(k, x, 14.5, 1.7, 6.2, -6.5, x == 0)
        lancet(k, x, 9.2, 0.8, 3.0, -6.5)
    for y in (7.8, 13.3, 21.6):
        k.box("TailleLointaine", (0, y, 0), (17.5, 0.42, 13.5), 0.08)
    for i in range(7):
        k.box("Vide", (-7.2 + 2.4 * i, 23.6, -6.52), (0.5, 1.5, 0.1), 0.0)
        k.hull("TailleLointaine", [V(-7.6 + 2.4 * i, 24.6, -6.5), V(-6.8 + 2.4 * i, 24.6, -6.5), V(-6.8 + 2.4 * i, 24.6, -6.2), V(-7.6 + 2.4 * i, 24.6, -6.2)],
               [V(-7.6 + 2.4 * i, 25.2, -7.0), V(-6.8 + 2.4 * i, 25.2, -7.0), V(-6.8 + 2.4 * i, 25.2, -6.2), V(-7.6 + 2.4 * i, 25.2, -6.2)], 0.04)
    tower(k, -8.6, -5.5, 2.7, 32, 8, 0.0, {(2, -90)})
    tower(k, 8.6, -5.5, 2.9, 35, 8, 13.0, {(1, -90)})
    tower(k, -7.5, 5.5, 2.2, 37, 8, 10.0)
    tower(k, 3.0, 1.0, 3.2, 40, 8, 0.0, {(2, -90)})


@module("chateau_ruine", cut=2.0, ao_dist=5.0, rays=14)
def chateau_ruine(k):
    """Nef en ruine : mur percé de trois baies gothiques ouvertes sur le ciel, arasement brisé (référence, à droite)."""
    z = 0.0
    def wall(x0, x1, y0, y1):
        k.box("PierreLointaine", ((x0 + x1) / 2, (y0 + y1) / 2, z), (x1 - x0, y1 - y0, 1.8), 0.05, fixed=2)
    xs = [-14, -10.4, -7.2, -3.2, 0.0 + 1.2, 5.2, 8.4, 13]
    tops = [25.5, 0, 28.5, 0, 26.0, 0, 21.0]
    for i, (a, b) in enumerate(zip(xs, xs[1:])):
        if i % 2 == 0:
            wall(a, b, 0, tops[i])
            # arases dentelées
            n = 6
            for j in range(n):
                rows = int(k.rng.uniform(0, 3.2) + 3.2 * (1 - abs(2 * (j + 0.5) / n - 1.0)))
                for q in range(rows):
                    k.box("TailleLointaine", (a + (b - a) * (j + 0.5) / n + k.rng.uniform(-0.07, 0.07), tops[i] + 0.38 + q * 0.78, z), ((b - a) / n * k.rng.uniform(0.86, 1.1), 0.79, 1.7), 0.16, (k.rng.uniform(-5, 5), k.rng.uniform(-7, 7), k.rng.uniform(-9, 9) * (q + 1) / max(rows, 1)), jitter=0.24)
        else:
            w = b - a
            wall(a, b, 0, 14.0)
            n = 9   # ogive de la baie : claveaux libres, vide au-dessus du remplage
            rr = w * 0.95
            pts = []
            for s in (-1, 1):
                for j in range(n + 1):
                    amax = math.acos((rr - w / 2) / rr)
                    t = amax * j / n
                    pts.append((s, j, (rr - w / 2 - rr * math.cos(t)) * -s * -1, 19.6 + rr * math.sin(t)))
            for s in (-1, 1):
                side = [(p[2], p[3]) for p in pts if p[0] == s]
                for (xa, ya), (xb, yb) in zip(side, side[1:]):
                    sx = 1 if s < 0 else -1
                    k.beam("TailleLointaine", ((a + b) / 2 + sx * xa, ya, z), ((a + b) / 2 + sx * xb, yb, z), 1.5, 0.8, 0.05, (0, 0, 1))
            # assise de couronnement brisée au-dessus de l'ogive : l'arc porte encore un pan de mur
            crown_y = 19.6 + math.sqrt(max(rr * rr - (rr - w / 2) ** 2, 0.0))
            for j in range(7):
                x = a + w * (j + 0.5) / 7
                off = abs(x - (a + b) / 2)
                under = 19.6 + math.sqrt(max(rr * rr - (rr - w / 2 + off) ** 2, 0.0)) + 0.25
                over = crown_y + 0.9 + k.rng.uniform(-0.2, 1.3) + 1.2 * off / w
                k.box("PierreLointaine", (x, (under + over) / 2, z), (w / 7 * 1.03, over - under, 1.6), 0.08, jitter=0.1)
            # remplage : meneau, deux petites lancettes
            if i != 5:
                k.box("TailleLointaine", ((a + b) / 2, 17.0, z), (0.34, 6.2, 0.5), 0.05)
                for s in (-1, 1):
                    c = (a + b) / 2 + s * w / 4
                    for j in range(6):
                        a0, a1 = math.pi * j / 6, math.pi * (j + 1) / 6
                        k.beam("TailleLointaine", (c + w * 0.22 * math.cos(a0), 19.2 + 1.3 * math.sin(a0), z), (c + w * 0.22 * math.cos(a1), 19.2 + 1.3 * math.sin(a1), z), 0.45, 0.3, 0.03, (0, 0, 1))
    k.box("TailleLointaine", (-0.5, 14.1, -0.1), (27, 0.5, 2.4), 0.08)
    for x in (-13.6, -9.0, -1.0, 6.8, 12.6):
        k.hull("TailleLointaine", [V(x - 0.8, 0, -3.6), V(x + 0.8, 0, -3.6), V(x + 0.8, 0, -0.8), V(x - 0.8, 0, -0.8)], [V(x - 0.7, 19, -1.5), V(x + 0.7, 19, -1.5), V(x + 0.7, 19, -0.8), V(x - 0.7, 19, -0.8)], 0.08)
    tower(k, -15.5, 0.5, 2.3, 30, 8, 0.0)


@module("chateau_tours", cut=2.0, ao_dist=5.0, rays=14)
def chateau_tours(k):
    """Trois tours reliées par une courtine et un pont."""
    k.box("PierreLointaine", (0, 10.5, 1), (24, 21, 3), 0.1, fixed=2)
    k.box("TailleLointaine", (0, 20.8, 1), (24, 0.7, 3.8), 0.08)
    crenels(k, -11, 11, 21.1, -0.4, 0.7)
    tower(k, -9.5, 0, 3.0, 29, 8, 12.0, {(1, -90)})
    tower(k, -1.0, 2.0, 2.3, 36, 8, 14.0)
    tower(k, 9.5, -0.5, 3.4, 26, 8, 0.0, {(2, -90), (1, -45)})
    k.box("TailleLointaine", (-5.5, 25.0, 1), (6, 0.9, 1.6), 0.08)


@module("cheminee", cut=2.0, ao_dist=4.0, rays=14)
def cheminee(k):
    """Cheminée d'usine : souche, fût cerclé de fer, couronne ; échelle."""
    k.box("PierreLointaine", (0, 5, 0), (6.4, 10, 6.4), 0.1, fixed=2)
    k.box("TailleLointaine", (0, 10.2, 0), (7.2, 0.6, 7.2), 0.08)
    k.lathe("Brique", (0, 10.4, 0), (0, 1, 0), [(2.6, 0), (2.4, 2), (1.75, 27), (2.1, 28.2), (2.2, 30.0), (1.9, 30.2), (1.5, 30.2), (1.5, 28)], 20, caps=False)
    for y in (15, 20, 25, 30, 35):
        r = 2.4 - 0.65 * (y - 12.4) / 25 + 0.04
        k.lathe("Rouille", (0, y, 0), (0, 1, 0), [(r, 0), (r + 0.03, 0.03), (r - 0.0, 0.34)], 20)
    for s in (-0.3, 0.3):
        k.beam("Rouille", (s, 10.5, -2.75), (s, 38, -1.95), 0.08, 0.08, 0.0)
    for i in range(38):
        t = i / 38
        k.box("Rouille", (0, 10.8 + 27 * t, -2.74 + 0.8 * t), (0.6, 0.07, 0.07), 0.0)


@module("banniere", ground=False)
def banniere(k):
    """Longue toile déchirée pendue à une hampe de fer contre un pilier : enclume et flamme de la Fonderie, délavées. x = 0 : axe du pilier."""
    top, z0 = 9.1, FACE - 0.42
    k.cyl("Rouille", (-0.82, top, z0), (0.82, top, z0), 0.045, 12)
    for s in (-1, 1):
        k.lathe("Rouille", (s * 0.82, top, z0), (s, 0, 0), [(0.045, 0), (0.09, 0.03), (0.09, 0.08), (0.01, 0.2)], 10)
        k.beam("Rouille", (s * 0.6, top, z0), (s * 0.6, top + 0.1, FACE + 0.02), 0.05, 0.05)
        k.beam("Rouille", (s * 0.6, top - 0.35, FACE + 0.02), (s * 0.6, top - 0.02, z0 + 0.04), 0.035, 0.035)
    nx, ny, w, long = 12, 26, 1.24, 4.5
    tear = [k.rng.uniform(0.0, 0.34) + (0.55 if i in (3, 4) else 0.0) + 0.3 * abs(i / nx - 0.5) for i in range(nx + 1)]
    def cloth(i, j, back):
        t = j / ny
        x = (i / nx - 0.5) * w * (1.0 - 0.05 * t)
        fold = 0.055 * math.sin(i / nx * 2 * math.pi * 2.5 + 0.6 * t) * (0.35 + 0.9 * t) + 0.05 * math.sin(t * 5.0) * t
        return x, top - 0.02 - t * (long - tear[i]), z0 - fold + (0.012 if back else 0.0)
    for back in (0, 1):
        for i in range(nx):
            for j in range(ny):
                q = [cloth(i, j, back), cloth(i + 1, j, back), cloth(i + 1, j + 1, back), cloth(i, j + 1, back)]
                if back:
                    q = q[::-1]
                uv = [(p[0], p[1]) for p in q]
                k.quad("Toile", q, uv, True)
    # emblème cousu : enclume sous une flamme, toile plus claire (gris acier, aucune couleur réservée)
    def patch(pts):
        front = [(x, top - 1.75 + y, z0 - 0.125) for x, y in pts]
        k.hull("Acier", [V(*p) for p in front], [V(p[0], p[1], p[2] + 0.02) for p in front], 0.0)
    patch([(-0.34, -0.1), (0.3, -0.1), (0.42, 0.02), (0.3, 0.06), (-0.34, 0.06)])
    patch([(-0.12, -0.34), (0.12, -0.34), (0.09, -0.1), (-0.09, -0.1)])
    patch([(-0.24, -0.46), (0.24, -0.46), (0.2, -0.34), (-0.2, -0.34)])
    patch([(-0.13, 0.16), (0.13, 0.16), (0.17, 0.36), (0.04, 0.72), (-0.02, 0.5), (-0.17, 0.4)])


def gear(k, c, r, teeth, w=0.34, spokes=6, turn=0.0):
    """Roue dentée face à la cour : couronne, dents, rayons ajourés, moyeu boulonné."""
    x, y, z = c
    k.lathe("Fonte", (x, y, z - w / 2), (0, 0, 1), [(r - 0.34, 0), (r - 0.06, 0), (r - 0.06, w), (r - 0.34, w), (r - 0.34, 0)], teeth * 2, 0.012, caps=False)
    for i in range(teeth):
        a = turn + 2 * math.pi * i / teeth
        k.box("Fonte", (x + math.cos(a) * (r + 0.05), y + math.sin(a) * (r + 0.05), z), (0.26, 2 * math.pi * r / teeth * 0.46, w), 0.025, (0, 0, math.degrees(a)))
    for i in range(spokes):
        a = turn + 2 * math.pi * (i + 0.5) / spokes
        k.beam("Fonte", (x + math.cos(a) * 0.2, y + math.sin(a) * 0.2, z), (x + math.cos(a) * (r - 0.28), y + math.sin(a) * (r - 0.28), z), 0.16, w * 0.55, 0.03, (0, 0, 1))
    k.lathe("Rouille", (x, y, z - w * 0.8), (0, 0, 1), [(r * 0.17 + 0.1, 0), (r * 0.17 + 0.14, 0.05), (r * 0.17 + 0.14, w * 1.5), (r * 0.17 + 0.1, w * 1.6)], 24)
    k.bolt_ring("Acier", (x, y, z - w * 0.8), (0, 0, -1), r * 0.17 + 0.04, 8, 0.035)


@module("seuil", ground=False)
def seuil(k):
    """Fente incandescente sous la porte du boss : la lueur du seuil a une source visible (x = 0 : axe de la porte ; z = 0 : ses battants)."""
    k.box("Braise", (0, 0.03, 0), (2 * W - 0.5, 0.05, 0.10), 0.0)
    for s in (-1, 1):
        k.box("Fonte", (0, 0.035, s * 0.11), (2 * W - 0.4, 0.07, 0.10), 0.015)
    for i in range(9):
        k.box("Fonte", (-W + 0.5 + (2 * W - 1.0) * i / 8, 0.055, 0), (0.07, 0.05, 0.24), 0.01)


@module("engrenages", moss=0.4, moss_top=0.7)
def engrenages(k):
    """Pièce unique : train de roues dentées de cinq mètres qui entraîne la soufflerie (origine au centre, dos à +z)."""
    y = bed(k, 5.4, 2.8, 0.36)
    for s in (-1, 1):
        k.ibeam("Rouille", (s * 2.5, y, 0.9), (s * 2.5, 8.4, 0.9), 0.36, 0.34)
        k.beam("Rouille", (s * 2.5, y + 0.1, -0.9), (s * 2.5, 4.6, 0.8), 0.16, 0.2)
        for yy in (2.2, 4.4, 6.6):
            k.box("Acier", (s * 2.5, yy, 0.86), (0.6, 0.4, 0.44), 0.03)
    for yy in (3.3, 6.35, 8.3):
        k.ibeam("Rouille", (-2.7, yy, 0.95), (2.7, yy, 0.95), 0.32, 0.26)
    gear(k, (-0.55, 3.3, -0.1), 2.25, 34, 0.42, 6)
    gear(k, (1.62, 5.55, -0.1), 0.98, 15, 0.38, 5, 0.1)
    gear(k, (-0.35, 6.75, 0.25), 1.12, 17, 0.3, 5, 0.05)
    gear(k, (1.9, 1.75, -0.35), 0.62, 10, 0.3, 4, 0.2)
    for x, yy in ((-0.55, 3.3), (1.62, 5.55), (-0.35, 6.75), (1.9, 1.75)):
        k.cyl("Acier", (x, yy, -0.75), (x, yy, 1.15), 0.13, 18)
        k.box("Rouille", (x, yy, 0.75), (0.62, 0.62, 0.3), 0.05)
        k.lathe("Cuivre", (x, yy, -0.75), (0, 0, -1), [(0.15, 0), (0.15, 0.05), (0.06, 0.12)], 16)
    # bielle, volant de manœuvre, graisseurs et garde-chaîne
    k.beam("Acier", (-1.55, 4.5, -0.55), (1.9, 1.75, -0.6), 0.1, 0.22, 0.02)
    k.lathe("Acier", (-1.55, 4.5, -0.68), (0, 0, 1), [(0.24, 0), (0.24, 0.26)], 20)
    k.lathe("Acier", (1.9, 1.75, -0.73), (0, 0, 1), [(0.24, 0), (0.24, 0.26)], 20)
    wheel_valve(k, (-2.5, 1.9, -0.98), (0, 0, -1), 0.34)
    k.pipe("Cuivre", [(2.2, 8.0, 0.6), (2.2, 6.9, 0.6), (1.62, 6.9, 0.2), (1.62, 6.6, 0.1)], 0.05, 10)
    k.pipe("Cuivre", [(-2.1, 8.0, 0.6), (-2.1, 5.9, 0.6), (-0.55, 5.9, 0.4), (-0.55, 5.75, 0.0)], 0.05, 10)
    for i in range(7):
        k.box("Rouille", (-2.0 + 0.62 * i, y + 0.42, -1.3), (0.05, 0.84, 0.05), 0.0)
    k.cyl("Rouille", (-2.05, y + 0.84, -1.3), (1.8, y + 0.84, -1.3), 0.03, 8)


@module("effondrement", moss=0.12, moss_top=1.0)
def effondrement(k):
    """Pièce unique : voûte effondrée sur une machine, blocs, fers tordus, chaînes et conduite rompue (reste derrière le muret)."""
    rng = k.rng
    def heap(x, z):
        return max(0.0, 3.1 * (1 - (abs(x - 0.5) / 3.1) ** 1.6)) * (0.45 + 0.55 * min(max((z + 1.5) / 2.2, 0), 1))
    for i in range(230):
        x, z = rng.uniform(-2.6, 2.6), rng.uniform(-1.35, 1.5)
        h = heap(x, z)
        s = rng.uniform(0.3, 0.85) if i < 46 else rng.uniform(0.14, 0.32)
        yy = h * rng.uniform(0.55, 1.0) if i < 46 else h
        k.box("PierreSale" if i % 3 == 0 else "PierreSombre", (x, max(yy, s * 0.3), z), (s * 1.35, s * 0.72, s * 0.8), 0.05, (rng.uniform(-32, 32), rng.uniform(0, 180), rng.uniform(-28, 28)), jitter=0.05)
    k.hull("PierreSombre", [V(x, 0, z) for x, z in ((-2.7, -1.2), (2.7, -1.2), (2.7, 1.6), (-2.7, 1.6))], [V(x, 1.05, z) for x, z in ((-0.9, 0.2), (1.9, 0.2), (1.9, 1.4), (-0.9, 1.4))], 0.1)
    # claveaux encore soudés en arc couché, fers tordus
    for i in range(5):
        a = 0.25 + i * 0.24
        k.box("PierreSale", (-2.3 + 2.2 * math.sin(a), 0.5 + 2.1 * (1 - math.cos(a)) + 0.3, -0.75), (0.62, 0.56, 0.7), 0.04, (0, 0, math.degrees(a)), jitter=0.015)
    k.ibeam("Rouille", (-2.4, 0.4, 0.2), (1.2, 5.6, 1.0), 0.32, 0.26)
    k.ibeam("Rouille", (2.5, 0.6, -0.7), (0.3, 4.3, 1.1), 0.26, 0.2)
    k.beam("Rouille", (-1.4, 2.0, -0.9), (2.4, 3.2, -0.2), 0.12, 0.16)
    k.pipe("Rouille", [(1.9, 9.6, 1.0), (1.9, 6.4, 1.0), (1.45, 5.5, 0.6)], 0.26, 18, collar=0.36)
    k.pipe("Cuivre", [(-2.2, 9.6, 0.9), (-2.2, 5.2, 0.9), (-1.7, 4.5, 0.4), (-1.5, 3.6, 0.2)], 0.1, 12)
    for x, z, low in ((-0.7, 0.3, 4.6), (0.5, -0.2, 5.6)):
        n = int((9.6 - low) / 0.17)
        for i in range(n):
            k.box("Rouille", (x, 9.6 - 0.17 * i, z), (0.085, 0.2, 0.035) if i % 2 else (0.035, 0.2, 0.085), 0.01)
        k.lathe("Rouille", (x, low - 0.16, z), (0, 1, 0), [(0.02, 0), (0.13, 0.07), (0.13, 0.15), (0.03, 0.2)], 12)


@module("herse", ground=False)
def herse(k):
    """Pièce unique : herse de fer à demi levée dans l'arcade, plaques rivetées et pointes (x = 0 : axe de la travée)."""
    z, low = PIER_Z + 0.1, 3.7
    n = 13
    for i in range(n):
        x = -W + 0.24 + (2 * W - 0.48) * i / (n - 1)
        t = 1 - abs(x) / W
        top = min(arch(-(1 - q / 60))[1] for q in range(60) if arch(-(1 - q / 60))[0] >= -abs(x) - 0.02) if abs(x) > 0.05 else SPRING + KEY
        k.box("Fonte", (x, (low + top) / 2, z), (0.12, top - low, 0.09), 0.012)
        k.hull("Acier", [V(x - 0.085, low, z - 0.07), V(x + 0.085, low, z - 0.07), V(x + 0.085, low, z + 0.07), V(x - 0.085, low, z + 0.07)],
               [V(x - 0.01, low - 0.42, z - 0.01), V(x + 0.01, low - 0.42, z - 0.01), V(x + 0.01, low - 0.42, z + 0.01), V(x - 0.01, low - 0.42, z + 0.01)], 0.0)
        for yy in (low + 0.25, low + 1.15, low + 2.05):
            if yy < top - 0.1:
                k.bolt("Rouille", (x, yy, z - 0.12), (0, 0, -1), 0.045)
    for yy in (low + 0.25, low + 1.15, low + 2.05, low + 2.95, low + 3.85):
        half = max([-arch(-(1 - q / 60))[0] for q in range(60) if arch(-(1 - q / 60))[1] >= yy] or [0]) if yy > SPRING else W - 0.1
        if half > 0.4:
            k.box("Rouille", (0, yy, z - 0.07), (2 * half - 0.1, 0.17, 0.05), 0.01)
    k.box("Acier", (0, low + 0.7, z - 0.09), (1.5, 1.0, 0.05), 0.02)
    k.rivets("Rouille", (-0.66, low + 0.28, z - 0.12), (0.66, low + 0.28, z - 0.12), (0, 0, -1), 0.16, 0.022)
    k.rivets("Rouille", (-0.66, low + 1.1, z - 0.12), (0.66, low + 1.1, z - 0.12), (0, 0, -1), 0.16, 0.022)


# =====================================================================================================================
# Repères des quatre murs : portail de forge (nord), brèche (ouest), grue (est)
# =====================================================================================================================
SUN_Y, SUN_R = 6.15, 2.2


def leaf(k, s):
    """Ferrures d'un battant de la porte du boss : demi-soleil de fer, moitié roue dentée, moitié foyer. Les rayons sont des fentes
    où l'on voit rougir la forge. x = 0 : joint de la porte ; z = 0 : plan des battants ; attaché au battant, il suit ses mouvements."""
    z = -0.66
    n = 14
    def at(r, a):
        return s * (0.05 + r * math.sin(a)), SUN_Y + r * math.cos(a)
    def sector(mat, r0, r1, a0, a1, zf, zb, bevel=0.02):
        q = [at(r0, a0), at(r1, a0), at(r1, a1), at(r0, a1)]
        k.hull(mat, [V(x, y, zf) for x, y in q], [V(x, y, zb) for x, y in q], bevel)
    for i in range(n):
        a0, a1 = math.pi * i / n, math.pi * (i + 1) / n
        sector("Fonte", SUN_R - 0.36, SUN_R, a0 + 0.004, a1 - 0.004, z, z + 0.34, 0.03)
        sector("Acier", SUN_R - 0.27, SUN_R - 0.09, a0, a1, z - 0.05, z + 0.02, 0.012)
        x, y = at(SUN_R - 0.18, (a0 + a1) / 2)
        k.bolt("Rouille", (x, y, z - 0.05), (0, 0, -1), 0.055)
        sector("Lueur", 0.9, SUN_R - 0.5, a0, a1, z + 0.3, z + 0.33, 0.0)
        sector("Fonte", SUN_R - 0.62, SUN_R - 0.3, a0, a1, z + 0.12, z + 0.34, 0.02)   # lèvre intérieure
    # barreaux : entre deux fentes, larges vers la couronne
    for i in range(n // 2 + 1):
        a = math.pi * i / (n // 2)
        w0 = w1 = 0.135
        if i in (0, n // 2):
            sector("Fonte", 0.6, SUN_R - 0.3, max(a - w1, 0.0), min(a + w1, math.pi), z + 0.02, z + 0.26, 0.02)
        else:
            sector("Fonte", 0.6, SUN_R - 0.3, a - w1, a + w0, z + 0.02, z + 0.26, 0.02)
    # moyeu : demi-enclume sur demi-disque
    for i in range(7):
        sector("Acier", 0.0 if i else 0.0, 0.74, math.pi * i / 7, math.pi * (i + 1) / 7, z - 0.1, z + 0.26, 0.0)
    for i in range(7):
        sector("Fonte", 0.6, 0.98, math.pi * i / 7, math.pi * (i + 1) / 7, z - 0.16, z + 0.1, 0.02)
    # dards : six pênes forgés, de la couronne vers le cadre
    for i in range(7):
        a = math.pi * (i + 0.5) / 7
        far = {0: 3.0, 1: 3.05, 2: 3.0, 3: 2.95, 4: 3.0, 5: 3.25, 6: 3.6}[i]
        (xa, ya), (xb, yb) = at(SUN_R - 0.05, a), at(far, a)
        if abs(xb) > W - 0.12:
            t = (W - 0.12 - abs(xa)) / max(abs(xb) - abs(xa), 1e-3)
            xb, yb = xa + (xb - xa) * t, ya + (yb - ya) * t
        p, q = V(xa, ya, z + 0.12), V(xb, yb, z + 0.12)
        d = (q - p).normalized()
        side = V(0, 0, 1).cross(d).normalized()
        dz = V(0, 0, 0.09)
        k.hull("Acier", [p + side * 0.2 - dz, p - side * 0.2 - dz, p - side * 0.2 + dz, p + side * 0.2 + dz],
               [q + side * 0.05 - dz * 0.4, q - side * 0.05 - dz * 0.4, q - side * 0.05 + dz * 0.4, q + side * 0.05 + dz * 0.4], 0.02)
    # plaque de bas de porte et cornière du joint, rivetées
    x0, x1 = s * 0.12, s * (W - 0.16)
    k.box("Fonte", ((x0 + x1) / 2, 1.0, z + 0.2), (abs(x1 - x0), 1.5, 0.1), 0.02)
    for yy in (0.36, 1.0, 1.64):
        k.box("Acier", ((x0 + x1) / 2, yy, z + 0.12), (abs(x1 - x0), 0.16, 0.1), 0.02)
        k.rivets("Rouille", (min(x0, x1) + 0.12, yy, z + 0.07), (max(x0, x1) - 0.12, yy, z + 0.07), (0, 0, -1), 0.3, 0.035)
    for a, b in ((0.25, SUN_Y - SUN_R - 0.05), (SUN_Y + SUN_R + 0.05, 10.0)):
        k.box("Acier", (s * 0.14, (a + b) / 2, z + 0.24), (0.16, b - a, 0.12), 0.015)
        k.box("Lueur", (s * 0.03, (a + b) / 2, z + 0.34), (0.03, b - a, 0.03), 0.0)   # la forge brûle derrière : joint incandescent


@module("vantail_g", ground=False)
def vantail_g(k):
    leaf(k, 1)


@module("vantail_d", ground=False)
def vantail_d(k):
    leaf(k, -1)


@module("portail", moss=0.5, moss_top=2.0, cut=0.8)
def portail(k):
    """Gâble du portail de forge, au-dessus de la crête : grande roue de fer découpée sur le ciel, archivolte de fer cloutée."""
    # archivolte : bande de fer et pointes le long de l'ogive
    n = 18
    for i in range(n):
        ta, tb = -1 + 2 * i / n, -1 + 2 * (i + 1) / n
        q = [arch(ta, 0.1), arch(tb, 0.1), arch(tb, 0.44), arch(ta, 0.44)]
        k.hull("Fonte", [V(x, y, FACE - 0.34) for x, y in q], [V(x, y, FACE - 0.1) for x, y in q], 0.02)
        x, y = arch((ta + tb) / 2, 0.27)
        k.lathe("Acier", (x, y, FACE - 0.33), (0, 0, -1), [(0.12, 0), (0.12, 0.04), (0.02, 0.2)], 4)
    # gâble : rampants de pierre à crochets, oculus portant une roue dentée
    z0, z1 = FACE + 0.1, FACE + 1.1
    base, tip, half = TOP + 0.25, TOP + 7.3, 4.1
    for s in (-1, 1):
        m = 11
        for i in range(m):
            t0, t1 = i / m, (i + 1) / m
            xa, xb = s * half * (1 - t0), s * half * (1 - t1)
            ya, yb = base + (tip - base) * t0, base + (tip - base) * t1
            q = [(xa, ya), (xb, yb), (xb - s * 0.62 if i < m - 1 else 0.0, yb - (0.0 if i < m - 1 else 0.8)), (xa - s * 0.62, ya)]
            j = k.rng.uniform(-0.015, 0.015)
            k.hull("PierreTaille", [V(x, y, z0 + j) for x, y in q], [V(x, y, z1 + j) for x, y in q], 0.035)
            if 0 < i < m:
                k.box("PierreTaille", (xa + s * 0.12, ya + 0.12, (z0 + z1) / 2), (0.34, 0.3, 0.36), 0.06, (0, 45, s * 40), jitter=0.02)
        # tourillon de rive, coiffé de fer
        x = s * (half + 0.15)
        k.box("PierreTaille", (x, base + 1.3, (z0 + z1) / 2), (0.95, 2.6, 1.15), 0.05)
        k.box("PierreTaille", (x, base + 2.7, (z0 + z1) / 2), (1.2, 0.22, 1.4), 0.04)
        k.hull("Rouille", [V(x + a * 0.5, base + 2.8, (z0 + z1) / 2 + b * 0.58) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))],
               [V(x + a * 0.04, base + 5.4, (z0 + z1) / 2 + b * 0.04) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))], 0.02)
    k.box("PierreTaille", (0, base + 0.22, (z0 + z1) / 2), (2 * half - 0.4, 0.5, 1.1), 0.05)
    gear(k, (0, base + 2.62, (z0 + z1) / 2), 1.72, 20, 0.4, 8)
    for a, b in (((-2.6, base + 0.5), (-1.45, base + 1.7)), ((2.6, base + 0.5), (1.45, base + 1.7)), ((0, base + 4.35), (0, base + 5.9)), ((0, base + 0.4), (0, base + 0.95))):
        k.beam("Rouille", (*a, (z0 + z1) / 2), (*b, (z0 + z1) / 2), 0.2, 0.24, 0.02, (0, 0, 1))
    k.lathe("Rouille", (0, tip - 0.25, (z0 + z1) / 2), (0, 1, 0), [(0.2, 0), (0.24, 0.12), (0.1, 0.3), (0.07, 1.3), (0.17, 1.4), (0.02, 1.95)], 10)


def breach(k, s):
    """Travée effondrée : l'arc et la crête s'arrêtent net, l'arrachement descend vers le pilier brisé (côté +s)."""
    def edge(y):   # abscisse de l'arrachement, du pilier intact (-H) vers la brèche
        return -2.5 + (TOP - y) * 0.62
    rows = 12
    hh = (TOP - 0.02 - SPRING) / rows
    for r in range(rows):
        y = SPRING + hh * (r + 0.5)
        inner = 0.0
        for q in range(41):
            ax, ay = arch(-1 + q / 40)
            if ay <= y + hh * 0.5:
                inner = ax
        stop = min(inner - 0.02, edge(y)) + k.rng.uniform(-0.12, 0.2)
        x = -H
        while x < stop - 0.12:
            w = min(k.rng.uniform(0.62, 1.0), stop - x)
            last = x + w > stop - 0.15
            for zz in (0, 1):
                k.box("PierreTaille" if zz == 0 else "PierreSombre", (s * (x + w / 2), y, FACE + 0.45 + 0.9 * zz), (w - 0.014, hh - 0.012, 0.888), 0.03 if not last else 0.09,
                      (0, 0, s * k.rng.uniform(-3, 5)) if last else (0, 0, 0), jitter=0.006 if not last else 0.05)
            x += w
    voussoirs(k, FACE - 0.12, FACE + 0.35, 0.0, 0.58, 13, skip={(s, i) for i in range(13)} | {(-s, i) for i in range(8, 13)})
    voussoirs(k, FACE + 0.36, BACK + 0.06, -0.16, 0.3, 11, skip={(s, i) for i in range(11)} | {(-s, i) for i in range(6, 11)})
    # crête : ce qui tient encore
    for i in range(2):
        x = -H + BAY * (i + 0.5) / 8
        k.box("PierreTaille", (s * x, TOP - 0.17, PIER_Z - 0.18), (BAY / 8 - 0.012, 0.34, PIER_DEPTH + 0.6), 0.045, (0, 0, s * -2.0 * i), jitter=0.02)
    k.box("PierreTaille", (s * (-H + 0.72), TOP + 0.5, PIER_Z), (1.3, 0.98, PIER_DEPTH - 0.3), 0.07, (0, 4, s * -2), jitter=0.05)
    # fers arrachés du tirant et une lisse tordue
    k.pipe("Rouille", [(-s * W, SPRING - 0.28, PIER_Z), (-s * 1.7, SPRING - 0.4, PIER_Z), (-s * 0.9, SPRING - 1.5, PIER_Z - 0.2)], 0.045, 8, collar=0.0)
    for y, l in ((8.7, 0.9), (10.1, 0.7), (11.2, 1.0)):
        x = edge(y) if y > 9.4 else -2.0
        k.pipe("Rouille", [(s * (x - 0.4), y, PIER_Z + 0.2), (s * (x + l * 0.6), y - 0.06, PIER_Z + 0.2), (s * (x + l), y - 0.5, PIER_Z + 0.1)], 0.028, 6, collar=0.0)


@module("verriere", moss=0.9, moss_top=2.2, cut=0.7)
def verriere(k):
    """Repère du mur sud : arcade fermée par une verrière gothique (soubassement, meneaux, rose), carreaux crevés, clair de lune sale derrière."""
    rng, z, sill = k.rng, PIER_Z + 0.2, 2.5
    curve = [arch(-(1 - q / 60)) for q in range(61)]

    def half(y):
        return W if y <= SPRING else max([-x for x, yy in curve if yy >= y] or [0.0])
    # soubassement appareillé, appui saillant
    y = 0.0
    for row in range(5):
        x = -W - (0.35 if row % 2 else 0.0)
        while x < W:
            w = rng.uniform(0.85, 1.35)
            a, b = max(x, -W), min(x + w, W)
            if b - a > 0.12:
                k.box("PierreSale" if rng.random() < 0.3 else "Pierre", ((a + b) / 2, y + 0.24, z + 0.1), (b - a - 0.015, 0.465, 0.7), 0.03, jitter=0.012)
            x += w
        y += 0.48
    k.box("PierreTaille", (0, sill, z - 0.08), (2 * W, 0.2, 0.95), 0.05)
    # verre au plomb : losanges serrés, clair de lune en dégradé (haut, côté lune), deux grandes déchirures aux bords francs
    cw, ch = 0.30, 0.42
    holes = [(rng.uniform(-W * 0.7, -W * 0.3), rng.uniform(3.4, 4.6), 0.62), (rng.uniform(W * 0.25, W * 0.7), rng.uniform(5.2, 6.4), 0.5)]
    rows = int((SPRING + KEY - sill) / (ch / 2))
    for r in range(rows):
        yy = sill + 0.1 + ch / 2 * (r + 1)
        n = int(half(yy - ch * 0.5) / cw) + 1
        for i in range(-n, n + (r % 2)):
            x = (i + (0.0 if r % 2 else 0.5)) * cw
            if abs(x) > half(yy - ch * 0.4) or any(math.hypot(x - hx, (yy - hy) * 0.8) < hr + rng.uniform(-0.12, 0.12) for hx, hy, hr in holes):
                continue
            light = 0.55 * r / rows + 0.30 * (x / W) + 0.35 + rng.uniform(-0.08, 0.08)
            d = [(x, yy - ch / 2 + 0.012), (x + cw / 2 - 0.01, yy), (x, yy + ch / 2 - 0.012), (x - cw / 2 + 0.01, yy)]
            k.hull("Vitre" if light > 0.72 else "VitreMi" if light > 0.45 else "VitreSale", [V(a, b, z + 0.11) for a, b in d], [V(a, b, z + 0.13) for a, b in d], 0.0)
    k.box("Vide", (0, (sill + SPRING) / 2, z + 0.9), (2 * W, SPRING - sill, 0.04), 0.0)
    # meneaux et arcs brisés de pierre : quatre lancettes, deux arcs, une rose
    rose_y, rose_r = SPRING + KEY * 0.50, 0.92
    spring = SPRING - 0.75
    for x in (-W / 2, 0.0, W / 2):
        k.box("PierreTaille", (x, (sill + spring) / 2, z), (0.26 if x == 0 else 0.18, spring - sill, 0.42), 0.05)

    def ogive(cx, w, y0, s, mat="PierreTaille"):
        rad = w * 1.15
        a1 = math.acos((rad - w) / rad)
        for m in (-1, 1):
            pts = [(cx + m * ((rad - w) - rad * math.cos(a1 * q / 7)), y0 + rad * math.sin(a1 * q / 7)) for q in range(8)]
            for (xa, ya), (xb, yb) in zip(pts, pts[1:]):
                k.beam(mat, (xa, ya, z), (xb, yb, z), s, 0.38, 0.02, (0, 0, 1))
    for cx in (-W / 2, W / 2):
        ogive(cx, W / 2 - 0.02, spring, 0.24)
        for m in (-1, 1):
            ogive(cx + m * W / 4, W / 4, spring - 0.5, 0.13)
    n = 20
    for rr, s in ((rose_r, 0.22), (0.3, 0.13)):
        for i in range(n):
            a, b = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
            k.beam("PierreTaille", (rr * math.cos(a), rose_y + rr * math.sin(a), z), (rr * math.cos(b), rose_y + rr * math.sin(b), z), s, 0.4, 0.02, (0, 0, 1))
    for i in range(8):
        a = math.pi * (i + 0.5) / 4
        k.beam("PierreTaille", (0.3 * math.cos(a), rose_y + 0.3 * math.sin(a), z), (rose_r * math.cos(a), rose_y + rose_r * math.sin(a), z), 0.1, 0.3, 0.02, (0, 0, 1))
    # barlotières de fer
    for yy in (3.7, 4.9):
        k.box("Fonte", (0, yy, z + 0.02), (2 * W, 0.06, 0.08), 0.0)


@module("breche_g", moss=0.9, moss_top=1.6, cut=0.8)
def breche_g(k):
    breach(k, 1)


@module("breche_d", moss=0.9, moss_top=1.6, cut=0.8)
def breche_d(k):
    breach(k, -1)


@module("pilier_brise", moss=0.9, moss_top=2.4, cut=0.7)
def pilier_brise(k):
    """Pilier du milieu de la brèche : rompu à mi-hauteur, son pilastre de fer plié vers la cour voisine (z ≥ 0)."""
    k.box("PierreTaille", (0, 0.35, PIER_Z - 0.03), (PIER + 0.5, 0.7, PIER_DEPTH + 0.5), 0.05)
    y, row = 0.7, 0
    while y < 5.6:
        h = k.rng.choice((0.52, 0.6, 0.68))
        cut = (-0.18, 0.2)[row % 2]
        tilt = max(0.0, y - 4.2) * 2.2
        for a, b in ((-PIER / 2, cut), (cut, PIER / 2)):
            if y > 4.7 and a < 0 and row % 2 == 0:
                continue
            k.box("PierreTaille", ((a + b) / 2 + tilt * 0.02, y + h / 2, PIER_Z), (b - a - 0.012, h - 0.012, PIER_DEPTH), 0.03 + 0.012 * tilt, (0, tilt, -tilt), jitter=0.007 + 0.008 * tilt)
        y += h
        row += 1
    z = FACE - 0.16
    for s in (-1, 1):
        k.box("Rouille", (s * 0.56, 2.9, z), (0.17, 3.9, 0.05), 0.008)
        k.beam("Rouille", (s * 0.56, 4.8, z), (s * 0.56 + 0.35, 6.6, z + 0.7), 0.17, 0.06, 0.008)
        k.beam("Rouille", (s * 0.56 + 0.35, 6.6, z + 0.7), (s * 0.56 + 1.3, 7.7, z + 1.5), 0.17, 0.06, 0.008)
        k.rivets("Rouille", (s * 0.56, 1.1, z - 0.025), (s * 0.56, 4.7, z - 0.025), (0, 0, -1), 0.24, 0.02)
    for i in range(4):
        a, b = 1.05 + i * 0.95, 2.0 + i * 0.95
        k.beam("Rouille", (-0.5, a + 0.1, z + 0.02), (0.5, b - 0.1, z + 0.02), 0.03, 0.11, 0.006, (0, 0, 1))
        k.beam("Rouille", (0.5, a + 0.1, z + 0.055), (-0.5, b - 0.1, z + 0.055), 0.03, 0.11, 0.006, (0, 0, 1))
        k.box("Rouille", (0, a, z - 0.02), (1.3, 0.16, 0.06), 0.012)


@module("fond_brise", moss=0.12, moss_top=1.2, cut=0.8)
def fond_brise(k):
    """Fond d'une travée de la brèche : mur du fond arasé en dents, baie crevée, gravats en pente ; plus de voûte."""
    z = ALCOVE - 0.3
    k.box("PierreBreche", (0, 0.06, (BACK + z) / 2 - 0.6), (BAY, 0.12, z - BACK + 2.2), 0.0)
    n = 10
    for i in range(n):
        x = -H + BAY * (i + 0.5) / n
        top = 4.3 + 1.9 * abs(math.sin(i * 1.9 + 0.6)) + k.rng.uniform(-0.3, 0.5)
        y, r = 0.0, 0
        while y < top:
            h = k.rng.uniform(0.5, 0.68)
            if not (3 <= i <= 5 and 2.4 < y < 9.0):   # trou de la baie
                k.box("PierreBreche" if (i + r) % 3 else "PierreBreche", (x + 0.12 * (r % 2), y + h / 2, z + 0.3), (BAY / n * 1.02, h - 0.015, 0.8), 0.05,
                      (0, 0, k.rng.uniform(-5, 5) if y + h > top else 0), jitter=0.02)
            y += h
            r += 1
    rng = k.rng
    def heap(x, zz):
        return 2.9 * max(0.0, 1 - (abs(x) / 4.4) ** 2.2) * min(max((zz - 1.2) / 3.2, 0.12), 1.0)
    for i in range(290):
        x, zz = rng.uniform(-3.9, 3.9), rng.uniform(1.9, z - 0.1)
        big = i < 60
        s = rng.uniform(0.35, 0.95) if big else rng.uniform(0.14, 0.34)
        h = heap(x, zz) * (rng.uniform(0.5, 1.0) if big else 1.0)
        k.box("PierreBreche" if i % 3 == 0 else "PierreBreche", (x, max(h, s * 0.3), zz), (s * 1.35, s * 0.72, s * 0.85), 0.05, (rng.uniform(-30, 30), rng.uniform(0, 180), rng.uniform(-26, 26)), jitter=0.05)
    k.hull("PierreBreche", [V(x, 0, q) for x, q in ((-3.8, 2.4), (3.8, 2.4), (3.8, z), (-3.8, z))], [V(x, 1.3, q) for x, q in ((-2.2, 4.4), (2.2, 4.4), (2.2, z), (-2.2, z))], 0.1)
    k.ibeam("Rouille", (-3.0, 0.7, 2.9), (1.4, 5.0, 5.0), 0.32, 0.28)
    k.ibeam("Rouille", (3.3, 0.5, 3.4), (0.6, 3.6, 5.6), 0.26, 0.22)
    k.pipe("Cuivre", [(-H + 0.1, 5.35, z - 0.55), (-2.4, 5.35, z - 0.55), (-1.5, 4.3, z - 0.9), (-1.2, 2.9, z - 1.1)], 0.3, 18, collar=0.4, collar_mat="Rouille")


@module("grue", cut=1.6)
def grue(k):
    """Grue de coulée sur la crête : mât en treillis, flèche le long du mur, câbles, poche pendue. Silhouette du mur est (z = PIER_Z)."""
    z, y0 = PIER_Z + 0.2, TOP - 0.1
    def lattice(a, b, w0, w1, n, up, rail_w=0.13):
        a, b = np.array(a, float), np.array(b, float)
        d = (b - a) / np.linalg.norm(b - a)
        u = np.array(up, float)
        v = np.cross(d, u)
        def node(i, su, sv):
            t = i / n
            w = w0 + (w1 - w0) * t
            return a + (b - a) * t + (u * su + v * sv) * w / 2
        c = ((-1, -1), (1, -1), (1, 1), (-1, 1))
        for su, sv in c:
            k.beam("Rouille", node(0, su, sv), node(n, su, sv), rail_w, rail_w, 0.01)
        for i in range(n):
            for (ua, va), (ub, vb) in zip(c, c[1:] + c[:1]):
                p, q = (node(i, ua, va), node(i + 1, ub, vb)) if i % 2 else (node(i, ub, vb), node(i + 1, ua, va))
                k.beam("Rouille", p, q, 0.07, 0.07, 0.0)
                k.beam("Rouille", node(i + 1, ua, va), node(i + 1, ub, vb), 0.07, 0.07, 0.0)
    k.box("Fonte", (0, y0 + 0.25, z), (2.6, 0.5, 1.7), 0.04)
    for s in (-1, 1):
        k.beam("Rouille", (s * 1.9, y0 + 0.2, z), (s * 0.35, y0 + 2.8, z), 0.2, 0.2, 0.015)
        for zz in (-0.6, 0.6):
            k.bolt("Rouille", (s * 1.05, y0 + 0.5, z + zz), (0, 1, 0), 0.08)
    lattice((0, y0 + 0.5, z), (0, y0 + 4.0, z), 1.05, 0.95, 4, (1, 0, 0), 0.15)
    top = y0 + 4.0
    # cabine, contrepoids, flèche relevée
    k.box("Tole", (-1.25, top + 0.55, z), (1.7, 1.5, 1.4), 0.04)
    k.box("Rouille", (-1.25, top + 1.36, z), (1.95, 0.14, 1.65), 0.03)
    k.box("Fenetre", (-1.25, top + 0.72, z - 0.71), (0.9, 0.5, 0.03), 0.0)
    for x in (-1.25,):
        k.beam("Acier", (x, top + 0.45, z - 0.73), (x, top + 1.0, z - 0.73), 0.05, 0.04, 0.0)
    k.ibeam("Rouille", (-4.2, top + 0.1, z), (0.6, top + 0.1, z), 0.4, 0.4)
    k.box("Fonte", (-3.9, top - 0.5, z), (1.2, 1.5, 1.3), 0.06)
    tip = (9.4, top + 1.2, z)
    lattice((0.3, top + 0.3, z), tip, 0.95, 0.4, 11, (0, 0, 1), 0.12)
    apex = (0.0, top + 2.6, z)
    for s in (-1, 1):
        k.beam("Rouille", (s * 0.5, top, z), apex, 0.15, 0.15, 0.01)
    k.cyl("Acier", apex, tip, 0.045, 6, 0.0)
    k.cyl("Acier", apex, (-4.1, top + 0.3, z), 0.045, 6, 0.0)
    k.cyl("Acier", apex, (4.9, top + 0.95, z), 0.035, 6, 0.0)
    k.lathe("Fonte", (tip[0], tip[1], z - 0.12), (0, 0, 1), [(0.36, 0), (0.36, 0.05), (0.26, 0.09), (0.26, 0.15), (0.36, 0.19), (0.36, 0.24)], 18)
    # poche de coulée au bout des câbles, au-dessus de la crête
    px, py = tip[0], y0 + 2.0
    for dx in (-0.09, 0.09):
        k.cyl("Acier", (px + dx, tip[1], z), (px + dx, py + 2.3, z), 0.03, 6, 0.0)
    k.box("Fonte", (px, py + 2.1, z), (0.5, 0.6, 0.3), 0.05)
    for s in (-1, 1):
        k.beam("Rouille", (px, py + 1.9, z), (px + s * 0.95, py + 1.0, z), 0.12, 0.12, 0.01)
        k.beam("Rouille", (px + s * 0.95, py + 1.05, z), (px + s * 0.95, py - 0.1, z), 0.12, 0.16, 0.01)
    k.lathe("Fonte", (px, py - 1.0, z), (0, 1, 0), [(0.5, 0), (0.72, 0.1), (0.86, 1.4), (0.94, 1.45), (0.94, 1.6), (0.8, 1.6), (0.7, 0.6)], 22, caps=False)
    k.lathe("Rouille", (px, py - 0.3, z), (0, 1, 0), [(0.83, 0), (0.88, 0.03), (0.88, 0.2), (0.83, 0.23)], 22)


@module("poche", ground=False)
def poche(k):
    """Poche de coulée géante pendue aux consoles de la crête, basculée vers la cour (x = 0 : axe du pilier ; z < 0 : au-dessus de la cour, bas
    à 6 m). Repère du mur est à hauteur d'arche : un grand disque de laitier encore chaud sous son étrier, reconnaissable caméra baissée."""
    z, tilt = -1.8, math.radians(50)
    ax = np.array([0.0, math.cos(tilt), -math.sin(tilt)])      # du fond vers la bouche
    low = np.array([0.0, -math.sin(tilt), -math.cos(tilt)])    # vers le bec, point bas de la lèvre
    e = np.array([1.0, 0.0, 0.0])
    piv = np.array([0.0, 8.25, z])                              # axe des tourillons
    at = lambda s, h, d=0.0: tuple(piv + e * s + ax * h + low * d)
    ray = lambda a: e * math.cos(a) + low * math.sin(a)
    # cuve : fond bombé, flancs évasés, lèvre épaisse, garnissage de briques à l'intérieur
    k.lathe("Fonte", at(0, -1.95), tuple(ax), [(0.55, 0.0), (1.25, 0.12), (1.52, 0.42), (1.74, 3.0), (1.95, 3.05), (1.95, 3.38), (1.72, 3.38)], 36, 0.02, caps=False)
    k.lathe("Brique", at(0, 0.7), tuple(ax), [(1.52, 0.0), (1.60, 0.68), (1.72, 0.73)], 36, caps=False)
    for h, r in ((0.95, 1.58), (1.75, 1.65)):
        k.lathe("Rouille", at(0, h - 1.95), tuple(ax), [(r, 0), (r + 0.08, 0.03), (r + 0.08, 0.23), (r, 0.26)], 36)
        for i in range(20):
            d = ray(2 * math.pi * i / 20)
            k.bolt("Rouille", tuple(piv + ax * (h - 1.82) + d * (r + 0.08)), tuple(d), 0.045)
    for i in range(12):
        d = ray(2 * math.pi * (i + 0.5) / 12)
        k.bolt("Acier", tuple(piv + ax * 1.43 + d * 1.84), tuple(ax), 0.05)
        k.beam("Fonte", tuple(piv + ax * -1.5 + d * 1.56), tuple(piv + ax * 1.05 + d * 1.74), 0.16, 0.12, 0.02, tuple(d))
    # laitier : croûte noire en plaques sur le métal encore chaud, visible par les fentes
    k.cyl("Tube", at(0, 0.86), at(0, 0.92), 1.56, 36, 0.0)
    rings = ((0.0, 0.40, 4, 0.3), (0.47, 0.94, 9, 0.0), (1.01, 1.47, 14, 0.17))
    for r0, r1, n, turn in rings:
        for i in range(n):
            a0, a1 = [turn + 2 * math.pi * (i + f) / n for f in (0.0, 1.0)]
            gap = 0.022 + 0.022 * k.rng.random()
            a0, a1 = a0 + gap / max(r0, 0.25), a1 - gap / max(r0, 0.25)
            wob = [k.rng.uniform(-0.025, 0.025) for _ in range(4)]
            if r0 < 0.01:
                outline = [(0.07, (a0 + a1) / 2), (r1 + wob[1], a0), (r1 + wob[2], a1)]
            else:
                outline = [(r0 + abs(wob[0]) * 0.6, a0), (r1 + wob[1], a0), (r1 + 0.03, (a0 + a1) / 2), (r1 + wob[2], a1), (r0 + abs(wob[3]) * 0.6, a1)]
            lift = 0.98 + k.rng.uniform(0.0, 0.07)
            k.hull("Charbon", [V(*(piv + ax * 0.90 + ray(a) * r)) for r, a in outline], [V(*(piv + ax * lift + ray(a) * r * 0.985)) for r, a in outline], 0.012)
    # bec au point bas, bavures de fonte refroidie
    k.hull("Fonte", [V(*at(s * 0.7, 1.0, 1.66)) for s in (-1, 1)] + [V(*at(s * 0.3, 1.25, 2.4)) for s in (1, -1)],
           [V(*at(s * 0.7, 1.43, 1.66)) for s in (-1, 1)] + [V(*at(s * 0.36, 1.5, 2.45)) for s in (1, -1)], 0.03)
    tip = np.array(at(0, 1.42, 2.34))
    for dx, dz, r, n in ((0.0, 0.0, 0.15, 1.05), (-0.18, 0.12, 0.09, 0.62), (0.17, 0.08, 0.11, 0.8), (0.05, 0.3, 0.08, 0.42)):
        k.cyl("Charbon", tuple(tip + [dx, 0.05, dz]), tuple(tip + [dx * 1.05, -n, dz]), r, 9, 0.0, r2=r * 0.22)
    # tourillons, étrier de face et traverse
    top = 11.05
    for s in (-1, 1):
        x = s * 2.2
        k.cyl("Acier", (s * 1.6, piv[1], z), (s * 2.5, piv[1], z), 0.24, 18, 0.02)
        k.beam("Rouille", (x, piv[1] - 0.5, z), (x, top, z), 0.24, 0.66, 0.03, (0, 0, 1))
        k.lathe("Fonte", (x + s * 0.12, piv[1], z), (s, 0, 0), [(0.5, 0), (0.5, 0.1), (0.3, 0.16)], 20)
        k.bolt_ring("Acier", (x + s * 0.22, piv[1], z), (s, 0, 0), 0.4, 8, 0.04)
        k.beam("Rouille", (x, top - 0.9, z), (s * 1.3, top - 0.1, z), 0.2, 0.2, 0.02, (0, 0, 1))
        for yy in (9.6, 10.3):
            k.bolt("Acier", (x, yy, z - 0.33), (0, 0, -1), 0.06)
    k.ibeam("Rouille", (-2.55, top, z), (2.55, top, z), 0.6, 0.6, 0.07)
    wheel_valve(k, (2.75, piv[1], z), (1, 0, 0), 0.7)      # volant de basculement
    # consoles sur la crête, poulies et chaînes plates
    for s in (-1, 1):
        x = s * 1.7
        k.ibeam("Rouille", (x, TOP + 1.2, z - 0.55), (x, TOP + 1.2, 2.6), 0.36, 0.5, 0.05)
        k.beam("Rouille", (x, TOP + 1.0, z + 0.5), (x, TOP - 1.2, FACE - 0.05), 0.24, 0.24, 0.02)
        k.box("Fonte", (x, TOP - 1.25, FACE - 0.04), (0.6, 0.8, 0.16), 0.03)
        k.box("Fonte", (x, TOP + 0.55, 2.3), (0.6, 0.9, 0.6), 0.04)
        a, b = np.array([x, TOP + 0.95, z]), np.array([x, top + 0.25, z])
        n = 7
        for i in range(n):
            p, q = a + (b - a) * (i / n), a + (b - a) * ((i + 1.12) / n)
            k.beam("Acier", tuple(p), tuple(q), 0.09 if i % 2 else 0.26, 0.26 if i % 2 else 0.09, 0.015, (0, 0, 1))
        k.lathe("Fonte", (x - 0.2, TOP + 1.0, z), (1, 0, 0), [(0.34, 0), (0.34, 0.08), (0.24, 0.13), (0.24, 0.27), (0.34, 0.32), (0.34, 0.4)], 18)
    k.ibeam("Rouille", (-2.3, TOP + 1.55, z), (2.3, TOP + 1.55, z), 0.4, 0.44, 0.05)


@module("grande_roue", ground=False)
def grande_roue(k):
    """Repère du mur sud : l'ancienne grande roue de la soufflerie, arrêtée, à demi au-dessus de la crête (x = 0 : axe du pilier ; z < 0 : cour ;
    roue à 5,7 m du sol, sabots à 4,5 m contre le pilier). Neuf mètres de fonte ajourée qui découpent le ciel ; un quart de la denture a sauté, un rayon pend, sa chaîne aussi."""
    x0, y0, z, r = 0.0, 10.6, -1.05, 4.5
    c = np.array([x0, y0, z])
    ray = lambda a: np.array([math.cos(a), math.sin(a), 0.0])
    gone = lambda a: 0.45 < (a % (2 * math.pi)) < 1.25          # denture arrachée, en haut à droite (vue de la cour : en haut à gauche)
    # couronne en segments boulonnés, dents trapues, brèche nette
    seg, teeth = 48, 40
    for i in range(seg):
        a, b = 2 * math.pi * i / seg, 2 * math.pi * (i + 1) / seg
        out = r - 0.10 if not gone((a + b) / 2) else r - 0.10 - k.rng.uniform(0.10, 0.34)
        for mat, ri, ro, zf, zb in (("Fonte", r - 0.80, out, -0.24, 0.24), ("Rouille", r - 0.92, r - 0.70, -0.40, 0.40), ("Acier", r - 0.30, out + 0.02, -0.34, 0.34)):
            q = [ray(a) * ri, ray(b) * ri, ray(b) * ro, ray(a) * ro]
            k.hull(mat, [V(*(c + p + [0, 0, zf])) for p in q], [V(*(c + p + [0, 0, zb])) for p in q], 0.015)
        if i % 2 == 0:
            k.bolt("Acier", tuple(c + ray((a + b) / 2) * (r - 0.48) + [0, 0, -0.24]), (0, 0, -1), 0.07)
    for i in range(teeth):
        a = 2 * math.pi * (i + 0.5) / teeth
        if gone(a) or i == 17:
            continue
        t, n = 0.40, ray(a)
        s = np.array([-n[1], n[0], 0.0])
        lo, hi = c + n * (r - 0.14), c + n * (r + 0.38)
        k.hull("Acier", [V(*(p + s * w + [0, 0, -0.25])) for p, w in ((lo, -t / 2), (lo, t / 2), (hi, t * 0.29), (hi, -t * 0.29))],
               [V(*(p + s * w + [0, 0, 0.25])) for p, w in ((lo, -t / 2), (lo, t / 2), (hi, t * 0.29), (hi, -t * 0.29))], 0.03)
    # joints de couronne : éclisses de fer au bout de chaque rayon
    spokes = 6
    for i in range(spokes):
        a = 2 * math.pi * i / spokes + 0.16
        n = ray(a)
        s = np.array([-n[1], n[0], 0.0])
        if i == 1:      # rayon rompu : un moignon au moyeu, l'autre bout pend de la couronne
            k.beam("Fonte", tuple(c + n * 0.8), tuple(c + n * 1.9 + s * 0.1), 0.42, 0.22, 0.04, tuple(s))
            k.beam("Fonte", tuple(c + n * (r - 0.75)), tuple(c + n * 3.05 - s * 0.5), 0.34, 0.2, 0.04, tuple(s))
            continue
        # rayon galbé en deux nervures qui s'écartent vers la couronne
        prev = None
        for q in range(9):
            t = q / 8
            rad = 0.85 + (r - 1.55) * t
            bow = 0.42 * math.sin(math.pi * t)
            half = 0.26 + 0.32 * t * t
            pts = [c + n * rad + s * (bow + m * half) for m in (-1, 1)]
            if prev:
                for p0, p1 in zip(prev, pts):
                    k.beam("Rouille", tuple(p0), tuple(p1 + (p1 - p0) * 0.06), 0.20, 0.36, 0.02, (0, 0, 1))
                k.beam("Fonte", tuple((prev[0] + prev[1]) / 2), tuple((pts[0] + pts[1]) / 2 + (pts[0] - prev[0]) * 0.05), half * 1.7, 0.07, 0.0, (0, 0, 1))
            prev = pts
        k.box("Rouille", tuple(c + n * (r - 0.42) + [0, 0, -0.30]), (0.62, 0.95, 0.08), 0.02, (0, 0, math.degrees(a)))
        for u in (-0.32, 0.32):
            k.bolt("Acier", tuple(c + n * (r - 0.42) + s * u + [0, 0, -0.34]), (0, 0, -1), 0.075)
    # moyeu, arbre et chapeau de bronze
    k.lathe("Fonte", (x0, y0, z - 0.5), (0, 0, 1), [(0.62, 0), (0.95, 0.12), (1.02, 0.3), (1.02, 0.75), (0.8, 1.0)], 32, 0.02)
    k.bolt_ring("Acier", (x0, y0, z - 0.42), (0, 0, -1), 0.8, 12, 0.07)
    k.lathe("Bronze", (x0, y0, z - 0.5), (0, 0, -1), [(0.46, 0), (0.46, 0.08), (0.34, 0.2), (0.12, 0.26)], 28)
    k.cyl("Acier", (x0, y0, z), (x0, y0, 2.4), 0.3, 24, 0.02)
    # palier scellé dans le pilier et deux jambes de force sur la face du mur
    k.box("Fonte", (x0, y0, 0.45), (1.5, 1.3, 0.7), 0.06)
    k.box("Rouille", (x0, y0, FACE - 0.06), (2.6, 2.4, 0.18), 0.03)
    # chevalet : deux jambes de fer qui descendent du moyeu devant le pilier et se plantent sous la roue dans un collier de fonte qui le serre
    foot, zf = 4.95, -0.35
    for s in (-1, 1):
        k.ibeam("Rouille", (s * 0.34, y0 - 0.2, zf), (s * 0.78, foot, zf), 0.40, 0.42, 0.06, (0, 0, 1))
        k.box("Fonte", (s * 1.04, foot, PIER_Z - 0.45), (0.22, 0.7, 2.3), 0.03)      # joues du collier le long du pilier
        for u in (-0.2, 0.2):
            k.bolt("Rouille", (s * 0.78 + u, foot + 0.22, zf - 0.3), (0, 0, -1), 0.09)
            k.bolt("Rouille", (s * 0.78 + u, foot - 0.22, zf - 0.3), (0, 0, -1), 0.09)
        for yy in (-0.95, 0.95):
            k.bolt("Acier", (s * 1.05, y0 + yy, FACE - 0.15), (0, 0, -1), 0.09)
    k.box("PierreTaille", (0, foot, zf + 0.35), (2.4, 0.8, 1.3), 0.06)
    for yy in (6.7, 8.2):
        k.ibeam("Rouille", (-0.6, yy, zf), (0.6, yy, zf), 0.26, 0.3, 0.05, (0, 0, 1))
    # pignon d'entraînement en haut à l'opposé de la brèche des dents, scellé dans le mur plein au-dessus de l'arc
    gx, gy = c[0] - 5.03, c[1] + 2.03
    gear(k, (gx, gy, z), 0.92, 12, 0.5, 5, 0.12)
    k.cyl("Acier", (gx, gy, z - 0.45), (gx, gy, 2.0), 0.16, 18)
    k.box("Fonte", (gx, gy - 0.1, 0.35), (0.8, 0.9, 0.9), 0.05)
    for s in (-1, 1):
        k.beam("Rouille", (gx + s * 0.25, gy - 0.3, -0.1), (gx + s * 0.6, gy - 1.35, FACE + 0.1), 0.2, 0.22, 0.015, (0, 0, 1))
    # chaîne rompue accrochée à la couronne
    p = c + ray(math.radians(208)) * (r - 0.75) + [0, 0, -0.45]
    k.beam("Acier", tuple(p + [0, 0.5, 0.1]), tuple(p), 0.12, 0.12, 0.01)
    for i in range(6):
        a, b = p - [0, 0.30 * i, 0], p - [0, 0.30 * i + 0.36, 0]
        k.beam("Acier", tuple(a), tuple(b), 0.07 if i % 2 else 0.20, 0.20 if i % 2 else 0.07, 0.012, (0, 0, 1))


@module("dalle_porte", moss=0.3, moss_top=0.1)
def dalle_porte(k):
    """Dalle gravée d'un point de porte (wave_gate_slab.gd) : rainure de bronze dans l'axe de la déchirure, deux encoches, liseré côté cour (z < 0)."""
    w, d, h = SLAB["width"], SLAB["depth"], min(max(SLAB["height"], 0.01), 0.09)
    top = h - 0.01
    k.box("PierreBreche", (0, top - 0.05, 0), (w, 0.10, d), 0.018, jitter=0.004)      # à peine plus claire que les dalles de la cour
    def inlay(x, z, lx, lz, turn=0.0):
        k.box("Vide", (x, top - 0.001, z), (lx + 0.05, 0.004, lz + 0.05), 0.0, (0, turn, 0))      # rainure creusée autour du métal
        k.box("Bronze", (x, top - 0.001, z), (lx, 0.012, lz), 0.003, (0, turn, 0))
    inlay(0, 0, w * 0.72, 0.07)
    for s in (-1, 1):
        inlay(s * w * 0.42, 0, 0.22, 0.22, 45)
    inlay(0, -d * 0.38, w * 0.9, 0.04)


@module("eboulis", moss=0.6, moss_top=0.4)
def eboulis(k):
    """Gravats tombés du mur, au pied du muret côté cour (z ≤ 0) : bas et étroits."""
    for i in range(26):
        x = k.rng.gauss(0, 0.75)
        z = -abs(k.rng.gauss(0, 0.26)) - 0.03
        r = k.rng.uniform(0.05, 0.17) * (1.0 if z > -0.35 else 0.55)
        if i < 7:
            k.box("PierreSale", (x, r * 0.45, z - 0.06), (r * 2.2, r * 1.0, r * 1.5), 0.03, (k.rng.uniform(-14, 14), k.rng.uniform(0, 180), k.rng.uniform(-14, 14)), jitter=0.02)
        else:
            k.blob("PierreSale", (x, r * 0.3, z), r, 0.65, 0.3)
    k.beam("Rouille", (-0.9, 0.06, -0.12), (0.7, 0.13, -0.3), 0.09, 0.05, 0.008)


def motes(k, mat, n, size, place):
    """Particules sans système : chaque grain est un quadrilatère réduit à son centre ; M_FonderieGrains le déplie face à la
    caméra et l'anime. uv = coin (0 ou 1) ; couleur = hasard propre au grain (phase, vitesse, taille)."""
    bm = k.bm
    grain = bm.loops.layers.float_color.new("Color")
    i = k.mat(mat)
    for _ in range(n):
        x, y, z = place()
        rnd = (k.rng.random(), k.rng.random(), k.rng.random(), k.rng.random())
        e = 0.0005   # non dégénéré : l'import garde le triangle
        f = bm.faces.new([bm.verts.new(V(x + a * e, y + b * e, z)) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
        f.material_index = i
        f[k.fixed] = 1
        for loop, uv in zip(f.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
            loop[k.uv].uv = uv
            loop[grain] = rnd


@module("cendres", raw=True)
def cendres(k):
    """Cendres qui tombent sur la cour (arena_fonderie.json > atmosphere > Cendres)."""
    a = next(x for x in ARENA["lighting_peint"]["atmosphere"] if x["node"] == "Cendres")
    c, e = a["center"], a["extents"]
    motes(k, "Cendres", a["amount"], a["size"], lambda: tuple(c[i] + k.rng.uniform(-e[i], e[i]) for i in range(3)))


@module("escarbilles", raw=True)
def escarbilles(k):
    """Escarbilles d'un feu (part d'un huitième du total du JSON) ; origine au lit de braises."""
    a = next(x for x in ARENA["lighting_peint"]["atmosphere"] if x["node"] == "Escarbilles")
    motes(k, "Escarbilles", a["amount"] // 8, a["size"], lambda: (k.rng.uniform(-0.35, 0.35), 0.0, k.rng.uniform(-0.35, 0.35)))


@module("ciel", ground=False, plain=True)
def ciel(k):
    """Dôme du ciel, vu de l'intérieur (rayon 1 m, mis à l'échelle par le jeu)."""
    n, m = 48, 20
    bm = k.bm
    rows = []
    for j in range(m + 1):
        e = -0.35 + (math.pi / 2 + 0.35) * j / m
        rows.append([bm.verts.new(V(math.cos(e) * math.cos(2 * math.pi * i / n), math.sin(e), math.cos(e) * math.sin(2 * math.pi * i / n))) for i in range(n)] if j < m else [bm.verts.new(V(0, 1, 0))])
    faces = []
    for j in range(m):
        for i in range(n):
            a, b = rows[j][i], rows[j][(i + 1) % n]
            f = bm.faces.new((a, b, rows[m][0])) if j == m - 1 else bm.faces.new((a, b, rows[j + 1][(i + 1) % n], rows[j + 1][i]))
            f.normal_update()
            if f.normal.dot(f.calc_center_median()) > 0:
                f.normal_flip()
            faces.append(f)
    k._close(faces, "Ciel", fixed=1)


# =====================================================================================================================
def build(names=None):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    out = {}
    for name, (fn, opts) in MODULES.items():
        if names and name not in names:
            continue
        opts = dict(opts)
        k = Kit(name)
        fn(k)
        if opts.pop("raw", False):
            opts = {"raw": True}
        cut = opts.pop("cut", None)
        if cut:
            k.grid_cut(cut, ("Pierre", "PierreTaille", "PierreSale", "PierreSombre", "PierreAppareil", "PierreLointaine", "TailleLointaine"))
        if opts.pop("plain", False):
            opts["rays"] = 1
        ob = k.finish(**opts)
        me = ob.data
        out[name] = ob
        lo = [min(v.co[a] for v in me.vertices) for a in range(3)]
        hi = [max(v.co[a] for v in me.vertices) for a in range(3)]
        print("{:18s} {:7d} tri  x {:6.2f}..{:5.2f}  y {:6.2f}..{:5.2f}  z {:6.2f}..{:5.2f}  {}".format(
            name, sum(len(p.vertices) - 2 for p in me.polygons), lo[0], hi[0], lo[2], hi[2], -hi[1], -lo[1], ",".join(m.name for m in me.materials)), flush=True)
    return out


def box(ob):
    """Boîte dans le repère du module (x, y vers le haut, z vers l'extérieur), m."""
    co = np.empty(len(ob.data.vertices) * 3, np.float32)
    ob.data.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3) * (1, -1, 1)
    lo, hi = co.min(0), co.max(0)
    return [[round(float(v[i]), 3) for i in (0, 2, 1)] for v in (lo, hi)]


def write_glb(path, objects):
    """GLB compressé (gzip) : positions au 1/4096 m, uv0 en mètres, uv1 = (occlusion, usure), uv2 = (mousse, ton de la pièce).

    Les masques passent par des uv et pas par les couleurs de sommet : l'import d'Unreal applique sRGB aux couleurs, pas aux uv.
    Valeurs arrondies à des puissances de deux : le fichier compressé pèse trois fois moins que celui de l'export de Blender."""
    names, buf, views, acc, meshes, nodes, used = [], bytearray(), [], [], [], [], {}

    def view(arr, target, **a):
        while len(buf) % 4:
            buf.append(0)
        views.append({"buffer": 0, "byteOffset": len(buf), "byteLength": arr.nbytes, "target": target})
        buf.extend(arr.tobytes())
        acc.append(dict(a, bufferView=len(views) - 1))
        return len(acc) - 1

    for name, ob in objects.items():
        me = ob.data
        me.calc_loop_triangles()
        nl, nt = len(me.loops), len(me.loop_triangles)
        vi, tri, mi = np.empty(nl, np.int32), np.empty(nt * 3, np.int32), np.empty(nt, np.int32)
        co, no, uv, col = np.empty(len(me.vertices) * 3, np.float32), np.empty(nl * 3, np.float32), np.empty(nl * 2, np.float32), np.empty(nl * 4, np.float32)
        me.loops.foreach_get("vertex_index", vi)
        me.loop_triangles.foreach_get("loops", tri)
        me.loop_triangles.foreach_get("material_index", mi)
        me.vertices.foreach_get("co", co)
        me.corner_normals.foreach_get("vector", no)
        me.uv_layers[0].data.foreach_get("uv", uv)
        me.color_attributes["Color"].data.foreach_get("color", col)
        swap = lambda a: np.stack((a[:, 0], a[:, 2], -a[:, 1]), 1)   # Blender → glTF
        q = 65536.0 if name in ("cendres", "escarbilles") else 4096.0
        P = np.round(swap(co.reshape(-1, 3)[vi]) * q)
        N = np.round(swap(no.reshape(-1, 3)) * 256.0)
        U = uv.reshape(-1, 2)
        U = np.round(np.stack((U[:, 0], 1.0 - U[:, 1]), 1) * 2048.0)
        C = np.round(np.clip(col.reshape(-1, 4), 0, 1) * 255.0)
        rows = np.concatenate((P, N, U, C), 1).astype(np.int32)
        tri = tri.reshape(-1, 3)
        prims, used[name] = [], []
        for m in range(len(me.materials)):
            t = tri[mi == m].ravel()
            if not len(t):
                continue
            uniq, first, inv = np.unique(rows[t], axis=0, return_index=True, return_inverse=True)
            order = np.argsort(np.argsort(first))   # ordre de première apparition : voisins proches, meilleure compression
            uniq, idx = uniq[np.argsort(first)], order[inv.ravel()]
            p, n = (uniq[:, :3] / q).astype(np.float32), (uniq[:, 3:6] / 256.0).astype(np.float32)
            n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
            n = np.round(n * 8192.0) / np.float32(8192.0)
            aux = np.zeros((len(uniq), 8), np.uint8)
            aux[:, 0:2], aux[:, 4:6] = uniq[:, 8:10], uniq[:, 10:12]
            mat = me.materials[m].name
            if mat not in names:
                names.append(mat)
            used[name].append(mat)
            count = len(uniq)
            f3 = {"componentType": 5126, "count": count, "type": "VEC3"}
            attrs = {"POSITION": view(p, 34962, min=[float(v) for v in p.min(0)], max=[float(v) for v in p.max(0)], **f3),
                     "NORMAL": view(n.astype(np.float32), 34962, **f3),
                     "TEXCOORD_0": view((uniq[:, 6:8] / 2048.0).astype(np.float32), 34962, componentType=5126, count=count, type="VEC2")}
            for j in (0, 4):   # octets normalisés, alignés sur 4
                k = view(aux[:, j:j + 4].copy(), 34962, componentType=5121, normalized=True, count=count, type="VEC2")
                views[acc[k]["bufferView"]]["byteStride"] = 4
                attrs["TEXCOORD_{}".format(1 + j // 4)] = k
            wide = count > 65535
            prims.append({"attributes": attrs, "material": names.index(mat), "mode": 4,
                          "indices": view(idx.astype(np.uint32 if wide else np.uint16), 34963, componentType=5125 if wide else 5123, count=len(idx), type="SCALAR")})
        meshes.append({"name": name, "primitives": prims})
        nodes.append({"name": name, "mesh": len(meshes) - 1})
    while len(buf) % 4:
        buf.append(0)
    doc = {"asset": {"version": "2.0", "generator": "build_kit.py"}, "scene": 0, "scenes": [{"nodes": list(range(len(nodes)))}], "nodes": nodes,
           "meshes": meshes, "materials": [{"name": n, "doubleSided": n in TWO_SIDED} for n in names], "accessors": acc, "bufferViews": views,
           "buffers": [{"byteLength": len(buf)}]}
    js = json.dumps(doc, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    data = struct.pack("<4sII", b"glTF", 2, 28 + len(js) + len(buf)) + struct.pack("<I4s", len(js), b"JSON") + js + struct.pack("<I4s", len(buf), b"BIN\0") + bytes(buf)
    with open(path, "wb") as f:   # date nulle : même kit, même fichier
        f.write(gzip.compress(data, 9, mtime=0))
    print("GLB : {} Ko, compressé {} Ko".format(len(data) // 1024, os.path.getsize(path) // 1024))
    return used


def main():
    names = sys.argv[1:]
    objects = build(names)
    if names:
        return
    os.makedirs(OUT_DIR, exist_ok=True)
    path = os.path.join(OUT_DIR, "kit_fonderie.glb.gz")
    used = write_glb(path, objects)
    meta = {"_doc": "Écrit par unreal/tools/arena/fonderie/build_kit.py : cotes du jeu au moment de l'export (relues par les tests cloud) et modules.",
            "half": HALF, "bays": BAYS, "plinths": ARENA["plinths"], "furnace": {k: FUR[k] for k in ("width", "height", "mouth_height", "run_width")},
            "islands": [{"kind": i["kind"], "size": i["size"]} for i in ARENA["islands"]["items"]],
            "modules": {n: {"materials": used[n], "box": box(o)} for n, o in objects.items()}}
    with open(os.path.join(OUT_DIR, "kit_fonderie.json"), "w", encoding="utf-8") as f:
        json.dump(meta, f, ensure_ascii=False, indent=1)
    print("écrit", path, os.path.getsize(path) // 1024, "Ko")


if __name__ == "__main__":
    main()
