"""Cape du Fantassin d'Unreal, modelée par-dessus le corps sans cape (fantassin_sans_cape.py) : tissu, os, poids et cartes.

D'après le splash art (design/art/concepts/fantassin_refs_2026-11-25/ : splash_art_final, corps_4_vues_cape_lames) : une toile fine, usée,
qui sort de sous l'épaulière gauche et descend en biais, courte près de la colonne, longue derrière le bras gauche. Noir prune en haut,
turquoise vers les pointes déchirées, trois éclairs. Deux pièces la complètent : la doublure prune, qui dépasse dessous près des
jambes, et le pan de devant, court, entre le torse et le bras. Le côté droit reste nu : les lames et le bras de cristal se lisent.

La cape est une pièce séparée du corps (matière FANTASSIN_CAPE, deux faces cousues bord à bord) : rien n'est soudé au bras ni au
dos, aucun triangle ne peut se tendre entre les deux. Ses os sont les chaînes d'etoffes.json (points = coupe au repos) ; les poids
sont calculés dans le patron, de part et d'autre d'une fente aussi : les pans partent ensemble.
Relancer après un changement de points dans etoffes.json, puis cloth-preview/bake_clips.py. Une cape déjà posée est d'abord retirée.

Usage : python3 fantassin_cape.py [<entrée.glb> [<sortie.glb>]]     (numpy, scipy, Pillow ; défaut : props/chr_fantassin_tripo_jeu.glb)
"""
import io
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw
from scipy.interpolate import CubicSpline
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates
from scipy.spatial import Delaunay

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path[:0] = [TOOLS]
import glb_cloth  # noqa: E402
from glb_rest_pose import USHORT, Glb  # noqa: E402
from glb_webp_to_png import read_glb  # noqa: E402

GLB = os.path.join(TOOLS, "props", "chr_fantassin_tripo_jeu.glb")
MATERIAL = "FANTASSIN_CAPE"
MARK = "cape"                       # asset.extras : tailles d'avant la cape, pour la retirer
S0, S1, T1 = -0.06, 1.08, 1.12      # patron : s de cape_d à cape_e, t de l'attache (0) au bout des os (1)
SIDE = 2048                         # carte : dehors à gauche, doublure à droite
GRAIN_M = 0.0205                    # maille
THICK_M = 0.0016
EMISSIVE = 2.2                      # comme le corps
# Contours (s, t), une pointe puis un creux : l'ourlet descend en biais de la colonne vers le bras
MAIN = ((-0.05, 0.0), (-0.035, 0.16), (-0.055, 0.31), (-0.05, 0.36), (-0.015, 0.46), (0.03, 0.37), (0.075, 0.54), (0.105, 0.44), (0.15, 0.64), (0.18, 0.46), (0.235, 0.78),
        (0.265, 0.69), (0.30, 0.82), (0.325, 0.50), (0.385, 0.87), (0.425, 0.78), (0.465, 0.94), (0.50, 0.82), (0.53, 0.91), (0.56, 0.64), (0.615, 0.97), (0.65, 0.87),
        (0.705, 1.03), (0.735, 0.92), (0.765, 0.97), (0.79, 0.76), (0.86, 1.07), (0.90, 0.87), (0.935, 0.94), (0.965, 0.74), (1.00, 0.86), (1.02, 0.70), (1.06, 0.69),
        (1.025, 0.55), (1.065, 0.52), (1.03, 0.40), (1.055, 0.33), (1.035, 0.18), (1.04, 0.0))
OVER = ((0.02, 0.04), (0.03, 0.30), (0.075, 0.44), (0.12, 0.31), (0.17, 0.50), (0.235, 0.36), (0.30, 0.58), (0.37, 0.38), (0.44, 0.63), (0.49, 0.47), (0.53, 0.56), (0.60, 0.36), (0.68, 0.70),
        (0.74, 0.48), (0.79, 0.60), (0.84, 0.36), (1.03, 0.68), (1.045, 0.45), (1.07, 0.40), (1.03, 0.22), (1.04, 0.04))
UNDER = ((-0.05, 0.28), (-0.045, 0.60), (-0.02, 0.76), (0.02, 0.67), (0.06, 0.85), (0.10, 0.75), (0.15, 0.92), (0.20, 0.79), (0.25, 0.88), (0.30, 0.77), (0.35, 0.82), (0.40, 0.62), (0.40, 0.28))
FRONT = ((0.0, 0.0), (0.05, 0.30), (-0.02, 0.46), (0.10, 0.62), (0.16, 0.54), (0.27, 0.80), (0.36, 0.66), (0.48, 0.93), (0.58, 0.76), (0.70, 1.0), (0.80, 0.80), (0.92, 0.88), (0.96, 0.55), (1.03, 0.45), (1.0, 0.0))
FRONT_UNDER = ((0.22, 0.25), (0.20, 0.80), (0.32, 1.10), (0.40, 0.98), (0.52, 1.26), (0.62, 1.08), (0.74, 1.20), (0.84, 0.95), (0.95, 1.0), (0.95, 0.25))
HOLES = ((0.27, 0.56, 0.010, 0.022, 0.3), (0.47, 0.70, 0.013, 0.026, -0.4), (0.69, 0.72, 0.010, 0.020, 0.2), (0.88, 0.62, 0.014, 0.026, -0.2), (0.96, 0.42, 0.008, 0.016, 0.1))
BOLTS = ((0.70, 1.0, -0.05, 0.29, 13), (0.465, 0.90, 0.1, 0.20, 11), (1.02, 0.62, -0.25, 0.20, 12), (0.40, 0.56, -0.3, 0.13, 8))    # (s, t, sens, longueur, largeur en px)
THREADS = 70
# Pan de devant : colonnes de haut en bas (gauche, derrière, haut), du sternum vers le bras
FRONT_CUT = (((0.095, -0.122, 1.32), (0.085, -0.142, 1.18), (0.095, -0.150, 1.04), (0.110, -0.152, 0.90)),
             ((0.150, -0.118, 1.32), (0.150, -0.136, 1.18), (0.160, -0.145, 1.04), (0.170, -0.146, 0.90)),
             ((0.205, -0.092, 1.31), (0.215, -0.096, 1.18), (0.220, -0.104, 1.04), (0.225, -0.108, 0.90)))
FRONT_BONES = ("bs_epauliere", "mixamorig_Spine1", "mixamorig_Spine", "mixamorig_Hips")
# Pointe basse de la lame de gauche : repères rigides, pour que la toile passe dessus (etoffes.json > colliders)
BLADES = {"bs_lame_haut": (0.080, 0.135, 1.10), "bs_lame_bas": (0.115, 0.105, 0.93)}


def field(shape, size, seed):
    """Bruit doux, moyenne 0, écart 1."""
    out = gaussian_filter(np.random.default_rng(seed).standard_normal(shape), size, mode="wrap")
    return (out - out.mean()) / out.std()


# --- Patron ----------------------------------------------------------------------------------------------------------
def outline(rng, shape):
    """Contour déchiré : chaque côté se casse en deux, plusieurs fois, d'autant moins qu'il est court."""
    def broken(a, b, depth):
        size = np.hypot((b[0] - a[0]) * 0.5, b[1] - a[1])
        if not depth or size < 0.012:
            return [a]
        mid = (a + b) / 2 + rng.normal(0, 0.065, 2) * size * [2, 1]
        return broken(a, mid, depth - 1) + broken(mid, b, depth - 1)
    corners = [np.array(p, float) for p in shape]
    line = []
    for a, b in zip(corners[:-1], corners[1:]):
        line += broken(a, b, 4)
    line = np.array(line + [corners[-1]])
    top = np.linspace(corners[-1], corners[0], 40)[1:-1]
    line = np.concatenate([line, top])
    keep = np.r_[True, np.hypot(*np.diff(line, axis=0).T) > 0.003]
    return line[keep]


def holes(rng):
    out = []
    for s, t, a, b, lean in HOLES:
        turn = np.linspace(0, 2 * np.pi, 13)[:-1]
        size = 1 + rng.normal(0, 0.16, len(turn))
        x, y = a * np.cos(turn) * size, b * np.sin(turn) * size
        out.append(np.stack([s + x + lean * y, t + y], 1))
    return out


def drawn(size, line, others):
    """Masque du tissu dans le patron (1 = tissu)."""
    wide, high = size
    image = Image.new("L", size, 0)
    pen = ImageDraw.Draw(image)
    at = lambda p: [tuple(v) for v in (p - [S0, 0]) / [S1 - S0, T1] * [wide, high]]  # noqa: E731
    line = np.clip(line, [S0, 0], [S1, T1 - 1e-6])
    pen.polygon(at(line), fill=255)
    for one in others:
        pen.polygon(at(one), fill=0)
    return np.asarray(image) > 127


def pattern(rng, shape, torn=()):
    """Mailles du patron : points (s, t), triangles, arêtes de bord orientées."""
    line, gaps = outline(rng, shape), list(torn)
    size = (1100, 2200)
    cloth = drawn(size, line, gaps)
    room = distance_transform_edt(np.pad(cloth, 1))[1:-1, 1:-1] / size[1] * T1    # en t, comme en s × 0,5
    rows = []
    step_t, step_s = GRAIN_M / 0.92, GRAIN_M / 0.5
    for i, t in enumerate(np.arange(step_t / 2, T1, step_t * 0.866)):
        row = np.arange(S0 + (i % 2) * step_s / 2, S1, step_s)
        rows.append(np.stack([row, np.full(len(row), t)], 1))
    inner = np.concatenate(rows)
    inner += rng.normal(0, 0.12, inner.shape) * [step_s, step_t]
    col = np.clip(((inner[:, 0] - S0) / (S1 - S0) * size[0]).astype(int), 0, size[0] - 1)
    lin = np.clip((inner[:, 1] / T1 * size[1]).astype(int), 0, size[1] - 1)
    inner = inner[room[lin, col] > step_t * 0.55]
    points = np.concatenate([line] + gaps + [inner])
    tri = Delaunay(points * [0.5, 0.92]).simplices
    # Dedans : le milieu et les milieux des arêtes touchent le tissu
    fits = np.zeros(len(tri))
    for mix in ((1 / 3, 1 / 3, 1 / 3), (0.6, 0.2, 0.2), (0.2, 0.6, 0.2), (0.2, 0.2, 0.6)):
        c = np.einsum("ijk,j->ik", points[tri], mix)
        fits += cloth[np.clip((c[:, 1] / T1 * size[1]).astype(int), 0, size[1] - 1),
                      np.clip(((c[:, 0] - S0) / (S1 - S0) * size[0]).astype(int), 0, size[0] - 1)]
    tri = tri[fits >= 3]
    a, b, c = (points[tri[:, k]] for k in range(3))
    turn = (b - a)[:, 0] * (c - a)[:, 1] - (b - a)[:, 1] * (c - a)[:, 0]
    tri = tri[abs(turn) > 1e-7]
    turn = turn[abs(turn) > 1e-7]
    tri[turn < 0] = tri[turn < 0][:, ::-1]
    # Le plus grand morceau seulement : pas de miette flottante
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    pairs = np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]]])
    _, label = connected_components(coo_matrix((np.ones(len(pairs)), pairs.T), (len(points),) * 2), False)
    tri = tri[label[tri[:, 0]] == np.bincount(label[tri[:, 0]]).argmax()]
    used, back = np.unique(tri, return_inverse=True)
    points, tri = points[used], back.reshape(-1, 3)
    edge = np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]])
    known = {tuple(e) for e in edge.tolist()}
    rim = np.array([e for e in edge.tolist() if (e[1], e[0]) not in known])
    return points, tri, rim, line, gaps


# --- Volume ----------------------------------------------------------------------------------------------------------
def cut(sheet):
    grid = np.array([c["points"] for c in sheet["chains"]], float)      # chaînes × points × (gauche, derrière, haut)
    across = CubicSpline(np.linspace(0, 1, len(grid)), grid, axis=0, bc_type="natural")

    def at(p):
        rows = across(p[:, 0])                                            # n × points × 3
        t = np.clip(p[:, 1], 0, None) * (grid.shape[1] - 1)
        k = np.minimum(t.astype(int), grid.shape[1] - 2)
        n = np.arange(len(p))
        f = (t - k)[:, None]
        return rows[n, k] * (1 - f) + rows[n, k + 1] * f
    return at


def pleat(turn):
    """Pli net : deux pans presque plats, arête vive."""
    return np.arcsin(0.965 * np.sin(turn)) / np.arcsin(0.965)


def fold(p):
    """Hauteur d'un pli (-1 à 1) : plis droits en éventail depuis l'attache, inégaux, de moins en moins nombreux vers le bas."""
    s, t = p[:, 0], p[:, 1]
    lean = 0.05 * np.sin(2.3 * t + 0.7) + 0.14 * np.sin(5 * s + 1.3) + 0.07 * np.sin(13 * s)
    big = pleat(2 * np.pi * (4.1 * s + lean))
    thin = pleat(2 * np.pi * (11.3 * s + 0.4 * t + 2 * lean) + 1.1) * np.clip(1.05 - 0.9 * t, 0.15, 1)
    slack = pleat(2 * np.pi * (2.2 * t + 1.6 * s) + 1.5 * np.sin(6 * s)) * np.clip((t - 0.3) / 0.5, 0, 1)     # cassures en travers
    return (big * (0.75 + 0.25 * np.sin(8.5 * s + 3.4 * t)) + 0.26 * thin + 0.30 * slack) / 1.3


def volume(p, at, deep=1.0):
    base = at(p)
    e = 2e-3
    ds = at(p + [e, 0]) - at(p - [e, 0])
    dt = at(p + [0, e]) - at(np.maximum(p - [0, e], 0))
    out = np.cross(dt, ds)
    out /= np.linalg.norm(out, axis=1)[:, None]
    out[(out * base)[:, 1] < 0] *= -1                                    # vers l'extérieur : derrière pour la cape, devant pour le pan court
    t = p[:, 1]
    high = 0.005 + 0.007 * np.clip(t / 0.9, 0, 1)
    return base + out * (deep * high * fold(p))[:, None], out


def weights(p, sheet, index):
    """Quatre os par point : deux chaînes voisines, deux os de chacune."""
    chains = sheet["chains"]
    s = np.clip(p[:, 0], 0, 1) * (len(chains) - 1)
    left = np.minimum(s.astype(int), len(chains) - 2)
    share = s - left
    joints, held = [], []
    for side, part in ((0, 1 - share), (1, share)):
        for step in (0, 1):
            js, ws = [], []
            for n in range(len(p)):
                names = glb_cloth.bone_names(chains[left[n] + side])
                u = np.clip(p[n, 1] * len(names) - 0.5, 0, len(names) - 1)
                k = min(int(u), len(names) - 1)
                f = u - k
                f = f * f * (3 - 2 * f)
                js.append(index[names[min(k + step, len(names) - 1)]])
                ws.append(part[n] * (f if step else 1 - f))
            joints.append(js)
            held.append(ws)
    return np.array(joints).T, np.array(held).T


def normals(points, tri):
    face = np.cross(points[tri[:, 1]] - points[tri[:, 0]], points[tri[:, 2]] - points[tri[:, 0]])
    out = np.zeros_like(points)
    for k in range(3):
        np.add.at(out, tri[:, k], face)
    return out / (np.linalg.norm(out, axis=1)[:, None] + 1e-12)


def front_weights(p, index):
    """Le pan court suit l'épaulière en haut, le torse puis le bassin en bas."""
    u = np.clip(p[:, 1] * 1.15, 0, 1) * (len(FRONT_BONES) - 1)
    k = np.minimum(u.astype(int), len(FRONT_BONES) - 2)
    f = u - k
    f = f * f * (3 - 2 * f)
    bones = np.array([index[b] for b in FRONT_BONES])
    none = np.zeros(len(p))
    return np.stack([bones[k], bones[k + 1], 0 * k, 0 * k], 1), np.stack([1 - f, f, none, none], 1)


def skin_of(p, tri, rim, spot, way, over):
    """Deux faces cousues bord à bord. over : décalage vers l'extérieur (m)."""
    edge = np.zeros(len(p), bool)
    edge[rim.ravel()] = True
    half = np.where(edge, 0.0005, THICK_M / 2)[:, None]
    spot = spot + way * np.reshape(over, (-1, 1))
    points = np.concatenate([spot + way * half, spot - way * half])
    count = len(p)
    faces = np.concatenate([tri, tri[:, ::-1] + count])
    if (normals(points, tri)[:count] * way).sum() < 0:
        faces, rim = faces[:, ::-1], rim[:, ::-1]
    n = normals(points, faces)
    seam = np.concatenate([np.stack([rim[:, 1], rim[:, 0], rim[:, 0] + count], 1), np.stack([rim[:, 1], rim[:, 0] + count, rim[:, 1] + count], 1)])
    return points, n, np.concatenate([faces, seam])


def threads(p, rim, rng):
    """Fils tirés qui pendent des déchirures : base, coude, bout dans le patron."""
    low = [e for e in rim.tolist() if p[e, 1].min() > 0.55]
    base, tri, root = [], [], []
    for n in rng.choice(len(low), THREADS, replace=False):
        a, b = p[low[n][0]], p[low[n][1]]
        long, sway = 0.012 + 0.035 * rng.random() ** 2, rng.normal(0, 0.012)
        k = len(base)
        thin = np.array([0.0032, 0.0])
        base += [a - thin, a + thin, a + [sway * 0.4, long * 0.55] - thin * 0.6, a + [sway * 0.4, long * 0.55] + thin * 0.6, a + [sway + (b - a)[0] * 0.2, long]]
        root += [a] * 5
        tri += [(k, k + 1, k + 2), (k + 1, k + 3, k + 2), (k + 2, k + 3, k + 4)]
    return np.array(base), np.array(root), np.array(tri)


# --- Cartes ----------------------------------------------------------------------------------------------------------
def lightning(size, rng):
    """Éclairs : larges au départ, effilés, cassés net, avec quelques branches. Renvoie l'image des traits."""
    wide, high = size
    image = Image.new("L", size, 0)
    pen = ImageDraw.Draw(image)

    def run(s, t, way, length, width, depth):
        drift = 0.0
        while length > 0:
            step = 0.007 + 0.012 * rng.random()
            drift = 0.25 * drift + rng.normal(0, 0.45)
            if rng.random() < 0.10:
                drift += rng.choice([-1, 1]) * 0.8                        # cassure franche, entre deux passages souples
            turn = way + drift
            s2, t2 = s + np.sin(turn) * step * 1.7, t - np.cos(turn) * step
            pen.line([((s - S0) / (S1 - S0) * wide, t / T1 * high), ((s2 - S0) / (S1 - S0) * wide, t2 / T1 * high)], fill=255, width=max(1, int(round(width))))
            s, t, length = s2, t2, length - step
            if depth and rng.random() < 0.10:
                run(s, t, way + rng.choice([-1, 1]) * (0.7 + 0.5 * rng.random()), 0.03 + 0.05 * rng.random(), width * 0.5, depth - 1)
            width *= 0.945
    for s, t, way, length, width in BOLTS:
        run(s, t, way, length, width, 1)
    return np.asarray(image) > 127


def paint(line, gaps, under, rng):
    """Couleur, relief, rugosité et lueur : (dehors, doublure) côte à côte."""
    wide, high = SIDE // 2, SIDE
    shape = (high, wide)
    px_m = high / (T1 * 0.92)
    cloth = drawn((wide, high), line, gaps)
    inside = distance_transform_edt(cloth) / px_m                         # m jusqu'au bord ou à la déchirure
    v, u = np.mgrid[0:high, 0:wide]
    t, s = v / high * T1, S0 + u / wide * (S1 - S0)
    wine = cloth | drawn((wide, high), under, [])                         # la doublure descend aussi sous le pan court
    inside_wine = distance_transform_edt(wine) / px_m
    crack = lightning((wide, high), rng)
    far = distance_transform_edt(~crack) / px_m
    big, mid, fine = field(shape, 90, 1), field(shape, 22, 2), field(shape, 1.1, 3)
    streak = gaussian_filter(np.random.default_rng(4).standard_normal(shape), (60, 2.2))
    streak /= streak.std()
    pile = gaussian_filter(np.random.default_rng(5).standard_normal(shape), (4.0, 0.8))
    pile /= pile.std()
    # Froissé : petites cassures couchées en travers des plis
    crumple = np.random.default_rng(6).standard_normal(shape)
    crumple = 1 - np.abs(gaussian_filter(crumple, (26, 17)) / 0.013).clip(0, 1.6) + 0.5 * field(shape, 12, 7)
    crumple = gaussian_filter(crumple, 1.6) * np.clip(t / 0.35, 0.25, 1)
    dry = np.clip(field(shape, 4.5, 11), -1.2, 2.2) * np.clip(0.6 + 0.5 * mid, 0, 1)      # touches sèches, comme peintes
    height = fold(np.stack([s.ravel(), t.ravel()], 1)).reshape(shape)
    # Sergé : côtes en biais, fil irrégulier
    bend = 0.9 * mid + 0.5 * big
    twill = np.sin(2 * np.pi * (u + v * 0.8) / 7.0 + bend)
    weft = np.sin(2 * np.pi * (v - u * 0.15) / 5.0 + bend)
    weave = 0.65 * twill + 0.35 * weft

    sides = []
    speck = np.clip(field(shape, 1.9, 10) - 2.6, 0, 1)                    # éclats de rouille, comme sur ses plaques
    for lining in (False, True):
        inside_top = np.where(t < 0.05, 0.05, inside_wine if lining else inside)
        ramp = np.clip((t + 0.05 * big + 0.03 * mid + 0.03 * streak + 0.02 * dry + 0.05 * height - 0.26) / 0.44, 0, 1)
        ramp = ramp * ramp * (3 - 2 * ramp)
        if lining:
            ramp = ramp * np.clip((0.68 - s) / 0.2, 0.06, 1)                # prune vif près des jambes seulement
            colour = np.array([46, 20, 36.0]) * (1 - ramp[..., None]) + np.array([76, 30, 50.0]) * ramp[..., None]
        else:
            soot, deep, sea = np.array([50, 43, 52.0]), np.array([19, 66, 79.0]), np.array([22, 108, 120.0])
            low = np.clip(ramp * 2, 0, 1)[..., None]
            top = np.clip(ramp * 2 - 1, 0, 1)[..., None]
            colour = (soot * (1 - low) + deep * low) * (1 - top) + sea * top
        colour = colour * (1 + 0.07 * big + 0.09 * mid + 0.05 * streak + 0.10 * fine + 0.05 * weave + 0.16 * dry)[..., None]
        # Creux des plis plus sombres, crêtes usées
        lift = height * (-1 if lining else 1)
        colour *= (0.76 + 0.38 * np.clip(lift, -1, 1))[..., None]
        worn = np.clip(lift - 0.55 + 0.25 * mid, 0, 1)[..., None] * 0.45
        colour = colour * (1 - worn) + (colour * 0.7 + np.array([66, 74, 76.0])) * worn
        colour = colour * (1 - speck[..., None]) + np.array([132, 84, 58.0]) * speck[..., None]
        # Bord brûlé puis effiloché : liseré noir irrégulier, brins clairs tout au bout
        burnt = np.clip(1 - (inside_top - 0.004 - 0.0035 * mid) / 0.012, 0, 1)
        fray = np.clip(1 - inside_top / 0.0035, 0, 1) * np.clip(0.6 + 0.6 * pile, 0, 1)
        colour *= (1 - 0.62 * burnt)[..., None]
        colour = colour * (1 - 0.55 * fray[..., None]) + np.array([78, 132, 138.0] if not lining else [112, 70, 92.0]) * 0.55 * fray[..., None]
        # Cendre et boue séchées sur le bas, par plaques
        mud = np.clip((t - 0.62) / 0.4, 0, 1) * np.clip(0.55 + 0.8 * mid + 0.5 * streak - 0.4 * lift, 0, 1) * 0.30
        colour = colour * (1 - mud[..., None]) + np.array([64, 60, 57.0]) * (1 + 0.12 * fine + 0.1 * pile)[..., None] * mud[..., None]
        # Fissure : toile noircie autour, filament au cœur
        near = np.exp(-(far / 0.006) ** 2)
        colour *= (1 - 0.70 * near)[..., None]
        core = np.exp(-(far / 0.0012) ** 2) * (0.55 if lining else 1.0)
        halo = np.exp(-far / 0.007) * (0.05 if lining else 0.12)
        rise = np.clip((t - 0.18) / 0.3, 0.25, 1)
        ember = np.exp(-inside_top / 0.0045) * np.clip(mid - 0.25, 0, 1) * (t > 0.6) * 0.5      # le bord des déchirures couve
        glow = np.clip(ember + core * (0.8 + 0.25 * mid) + halo, 0, 1) * rise
        colour = colour * (1 - core[..., None] * 0.8) + np.array([46, 200, 214.0]) * core[..., None] * 0.8
        relief = 9.0 * crumple + 1.2 * dry + 0.55 * weave + 0.7 * pile + 0.5 * fine - 5.0 * np.exp(-(far / 0.0022) ** 2) - 3.5 * burnt
        rough = 0.84 + 0.05 * mid + 0.05 * burnt + 0.10 * mud - 0.08 * np.clip(lift, 0, 1)
        metal = np.zeros(shape)
        shade = np.clip(0.80 + 0.32 * lift, 0.35, 1.0)
        gx = np.gradient(gaussian_filter(relief, 0.6), axis=1) * 0.34
        gy = np.gradient(gaussian_filter(relief, 0.6), axis=0) * 0.34
        n = np.stack([-gx, gy, np.ones(shape)], -1)
        n /= np.linalg.norm(n, axis=-1)[..., None]
        sides.append((colour, n * 127.5 + 127.5, np.stack([shade, rough, metal], -1) * 255, np.array([44, 222, 240.0]) * glow[..., None]))
    # Hors du tissu : la couleur du bord le plus proche, pas de noir qui bave de loin
    near_by = [distance_transform_edt(~mask, return_distances=False, return_indices=True) for mask in (cloth, wine)]
    out = [np.clip(np.concatenate([one[tuple(near_by[0])], two[tuple(near_by[1])]], 1), 0, 255).astype(np.uint8) for one, two in zip(*sides)]
    return out


# --- Fichier ---------------------------------------------------------------------------------------------------------
LISTS = ("nodes", "meshes", "materials", "textures", "images", "accessors", "bufferViews")


def strip(glb):
    """Retire une cape posée par ce script."""
    was = (glb.gltf["asset"].get("extras") or {}).get(MARK)
    if not was:
        return
    for name in LISTS:
        del glb.gltf[name][was[name]:]
    for node in glb.gltf["nodes"]:
        node["children"] = [c for c in node.get("children", []) if c < was["nodes"]]
        if not node["children"]:
            del node["children"]
    for scene in glb.gltf["scenes"]:
        scene["nodes"] = [n for n in scene["nodes"] if n < was["nodes"]]
    skin = glb.gltf["skins"][0]
    del skin["joints"][was["joints"]:]
    skin["inverseBindMatrices"] = was["binds"]
    glb.bin = glb.bin[:was["bin"]]
    del glb.gltf["asset"]["extras"][MARK]


def main(source=GLB, target=None):
    spec = json.load(open(glb_cloth.SPEC, encoding="utf-8"))
    sheet = glb_cloth.hero_sheets(spec, "fantassin")[0]
    glb = Glb(*read_glb(source))
    glb.bin = bytearray(glb.bin)
    strip(glb)
    skin = glb.gltf["skins"][0]
    was = {name: len(glb.gltf[name]) for name in LISTS}
    was.update(joints=len(skin["joints"]), binds=skin["inverseBindMatrices"], bin=len(glb.bin))
    glb.gltf["asset"].setdefault("extras", {})[MARK] = was

    cloth = glb_cloth.Cloth(glb, [sheet], None)
    body = next(i for i, n in enumerate(cloth.nodes) if n.get("name") == "Fantassin")
    marks = [{"parent": "mixamorig_Spine2", "chains": [{"name": name, "points": [at, at]} for name, at in BLADES.items()]}]
    sheets, cloth.sheets = cloth.sheets, marks
    cloth.add_bones(cloth.world(body))
    for name in BLADES:
        next(n for n in cloth.nodes if n.get("name") == name + "_1")["name"] = name
    cloth.sheets = sheets
    index = cloth.add_bones(cloth.world(body))
    rng = np.random.default_rng(31)
    index.update({cloth.nodes[n].get("name"): k for k, n in enumerate(skin["joints"])})
    at, before = cut(sheet), cut({"chains": [{"points": c} for c in FRONT_CUT]})
    plum = lambda q: q  # noqa: E731
    pale = lambda q: np.stack([0.36 + 0.34 * q[:, 0], 0.30 + 0.50 * q[:, 1]], 1)     # pan court : pris au milieu de la carte  # noqa: E731
    tier = lambda q: np.stack([q[:, 0], 0.66 * (1 - np.clip(1 - q[:, 1] / 0.72, 0, 1) ** 1.5)], 1)      # étage du haut : ses pointes virent déjà au turquoise  # noqa: E731
    pieces = []
    torn = holes(rng)
    for shape, gaps, form, card, over, deep, faces_out in (
            (MAIN, torn, at, plum, 0.0, 1.0, True), (OVER, [], at, tier, 0.007, 1.0, True), (UNDER, [], at, plum, -0.011, 0.9, False),
            (FRONT, [], before, pale, 0.0, 0.6, True), (FRONT_UNDER, [], before, pale, -0.009, 0.5, False)):
        scaled = np.array(shape, float) * [1, 1 / 1.3] if form is before else shape               # le pan court dépasse sa coupe d'un tiers
        p, tri, rim, line, _ = pattern(rng, scaled, gaps)
        if form is before:
            p = p * [1, 1.3]
        pieces.append((p, tri, rim, line, form, card, over, deep, faces_out))
    points, n, uv, faces, joints, held = [], [], [], [], [], []
    low = 0

    def put(spot, turned_n, card, side, more, held_by):
        nonlocal low
        points.append(spot)
        n.append(turned_n)
        uv.append(np.stack([(np.clip(card[:, 0], S0, S1) - S0) / (S1 - S0) * 0.5 + 0.5 * side, card[:, 1] / T1], 1))
        faces.append(more + low)
        joints.append(held_by[0])
        held.append(held_by[1])
        low += len(spot)

    for p, tri, rim, line, form, card, over, deep, faces_out in pieces:
        spot, way = volume(p, form, deep)
        if card is tier:                                                      # le grand lambeau de gauche se détache de la toile
            over = over + 0.045 * np.clip((p[:, 0] - 0.75) / 0.25, 0, 1) * np.clip(p[:, 1] / 0.65, 0, 1) ** 2
        spot, turned_n, more = skin_of(p, tri, rim, spot, way, over)
        both = np.concatenate([p, p])
        side = np.r_[np.full(len(p), 0 if faces_out else 1), np.ones(len(p))]
        put(spot, turned_n, np.concatenate([card(p), card(p)]), side, more, weights(both, sheet, index) if form is at else front_weights(both, index))
    p, _, rim, line = pieces[0][:4]
    loose, root, thin = threads(p, rim, rng)                                  # fils : sans relief, couleur de leur bord
    spot, way = volume(loose, at)
    if (np.cross(spot[thin[:, 1]] - spot[thin[:, 0]], spot[thin[:, 2]] - spot[thin[:, 0]]) * way[thin[:, 0]]).sum() < 0:
        thin = thin[:, ::-1]
    put(spot, normals(spot, thin), root, np.zeros(len(root)), thin, weights(loose, sheet, index))
    points, n, uv, faces, joints, held = (np.concatenate(v) for v in (points, n, uv, faces, joints, held))
    gaps, under = torn, pieces[2][3]

    to_raw = lambda a: np.stack([a[:, 0], a[:, 2], -a[:, 1]], 1).tolist()  # noqa: E731
    inverse = glb_cloth.mat_inverse_affine(cloth.world(body))
    place = [glb_cloth.transform(inverse, v, 1.0) for v in to_raw(points)]
    turned = np.array([glb_cloth.transform(inverse, v, 0.0) for v in to_raw(n)])
    turned /= np.linalg.norm(turned, axis=1)[:, None]
    attributes = {"POSITION": glb.add(place, "VEC3"), "NORMAL": glb.add(turned.tolist(), "VEC3"), "TEXCOORD_0": glb.add(uv.tolist(), "VEC2"),
                  "JOINTS_0": glb.add(joints.tolist(), "VEC4", component=USHORT), "WEIGHTS_0": glb.add(held.tolist(), "VEC4")}
    span = np.array(place)
    glb.gltf["accessors"][attributes["POSITION"]].update(min=span.min(0).tolist(), max=span.max(0).tolist())
    indices = cloth.write_indices([int(i) for i in faces.ravel()])
    images = []
    for name, art, quality in zip(("couleur", "relief", "orm", "lueur"), paint(line, gaps, under, rng), (92, 93, 90, 90)):
        while len(glb.bin) % 4:
            glb.bin.append(0)
        data = io.BytesIO()
        Image.fromarray(art).save(data, "JPEG", quality=quality, subsampling=0)
        glb.gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(glb.bin), "byteLength": len(data.getvalue())})
        glb.bin += data.getvalue()
        glb.gltf["images"].append({"name": "fantassin_cape_" + name, "mimeType": "image/jpeg", "bufferView": len(glb.gltf["bufferViews"]) - 1})
        glb.gltf["textures"].append({"source": len(glb.gltf["images"]) - 1, "sampler": 0})
        images.append({"index": len(glb.gltf["textures"]) - 1})
    glb.gltf["materials"].append({
        "name": MATERIAL, "doubleSided": True, "normalTexture": images[1],
        "pbrMetallicRoughness": {"baseColorTexture": images[0], "metallicRoughnessTexture": images[2]},
        "emissiveFactor": [1, 1, 1], "emissiveTexture": images[3], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": EMISSIVE}}})
    glb.gltf["meshes"].append({"name": "Cape", "primitives": [{"attributes": attributes, "indices": indices, "material": len(glb.gltf["materials"]) - 1}]})
    node = {k: v for k, v in glb.gltf["nodes"][body].items() if k in ("translation", "rotation", "scale", "matrix")}
    node.update(name="Cape", mesh=len(glb.gltf["meshes"]) - 1, skin=0)
    glb.gltf["nodes"].append(node)
    new = len(glb.gltf["nodes"]) - 1
    if body in cloth.parent:
        glb.gltf["nodes"][cloth.parent[body]]["children"].append(new)
    else:
        glb.gltf["scenes"][0]["nodes"].append(new)
    glb.write(target or source)
    return "{} os, {} points, {} triangles".format(sum(len(glb_cloth.bone_names(c)) for c in sheet["chains"]), len(points), len(faces))


if __name__ == "__main__":
    print("cape : " + main(*sys.argv[1:]))
