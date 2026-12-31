"""Cape du Fantassin d'Unreal, modelée par-dessus le corps sans cape (fantassin_sans_cape.py) : tissu, os, poids et cartes.

Un demi-pan de laine lourde qui sort de sous l'épaulière gauche et tombe au mollet. Le côté droit reste nu : les lames du dos
et le bras de cristal se lisent. Noirci comme les plaques en haut, turquoise à l'ourlet, il se déchire en langues le long
des mêmes fissures lumineuses que le tissu de sa cuisse ; une ancienne déchirure est recousue au fil de bronze. Doublure prune. Une sangle de cuir
cloutée, à broche de bronze, le fronce sous la plaque de pierre.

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
S0, S1, T1 = -0.05, 1.05, 1.22      # patron : s de cape_d à cape_e, t de l'attache (0) au bout des os (1), l'ourlet dépasse
SIDE = 2048                         # carte : dehors à gauche, doublure à droite
GRAIN_M = 0.0145                    # maille
THICK_M = 0.005
EMISSIVE = 2.2                      # comme le corps
# Fentes : (s, t du fond, demi-largeur à l'ourlet) ; langues : t des bouts entre deux fentes
SLITS = ((0.17, 0.66, 0.018), (0.37, 0.83, 0.014), (0.56, 0.52, 0.026), (0.75, 0.79, 0.015), (0.89, 0.62, 0.022))
TONGUES = (0.86, 1.06, 0.95, 1.11, 1.0, 0.80)
HOLES = ((0.27, 0.60, 0.012, 0.030, 0.3), (0.47, 0.74, 0.010, 0.022, -0.4), (0.68, 0.63, 0.013, 0.034, 0.2), (0.82, 0.47, 0.008, 0.018, -0.2))
BAND = (0.100, 0.140)               # sangle de cuir qui fronce la laine sous l'épaulière : t du haut et du bas
STRIP = (1.145, 1.21)               # bas de la carte, sous l'ourlet : cuir à gauche, bronze à droite
STUDS = ((0.10, 0.0085), (0.30, 0.0085), (0.50, 0.021), (0.70, 0.0085), (0.90, 0.0085))      # (s, rayon en m) : clous et broche
THREADS = 150
# Pointe basse de la lame de gauche : repères rigides, pour que la laine passe dessus (etoffes.json > colliders)
BLADES = {"bs_lame_haut": (0.080, 0.135, 1.10), "bs_lame_bas": (0.115, 0.105, 0.93)}
SCAR = (0.37, 0.40, 0.80)           # déchirure recousue, au-dessus de la fente du même s


def field(shape, size, seed):
    """Bruit doux, moyenne 0, écart 1."""
    out = gaussian_filter(np.random.default_rng(seed).standard_normal(shape), size, mode="wrap")
    return (out - out.mean()) / out.std()


# --- Patron ----------------------------------------------------------------------------------------------------------
def outline(rng):
    """Contour (s, t) : bords usés, ourlet en langues, fentes."""
    def worn(a, b, count, rough):
        way = np.linspace(0, 1, count + 1)[:-1, None]
        line = np.array(a) + (np.array(b) - a) * way
        line[1:] += rng.normal(0, 1, (count - 1, 2)) * rough
        return line
    edges = [S0] + [s for s, _, _ in SLITS] + [S1]
    out = [worn((S0, 0.0), (S0 + 0.015, TONGUES[0] - 0.12), 46, (0.006, 0.0))]
    for k, tip in enumerate(TONGUES):
        left = edges[k] + (SLITS[k - 1][2] if k else 0.0)
        right = edges[k + 1] - (SLITS[k][2] if k < len(SLITS) else 0.0)
        wide = right - left
        teeth = max(3, int(wide / 0.035))
        top_l = tip - 0.10 - 0.04 * rng.random()
        top_r = tip - 0.07 - 0.05 * rng.random()
        peak = 0.35 + 0.35 * rng.random()
        points = [(left, top_l)]
        for i in range(teeth):
            f = (i + 0.5 + 0.25 * rng.normal()) / teeth
            hang = np.interp(f, [0, peak, 1], [top_l, tip, top_r])
            points.append((left + wide * np.clip(f, 0.04, 0.96), hang + 0.018 * rng.random()))
            if i < teeth - 1:
                f = (i + 1.0) / teeth
                hang = np.interp(f, [0, peak, 1], [top_l, tip, top_r])
                points.append((left + wide * f, hang - 0.02 - 0.035 * rng.random()))
        points.append((right, top_r))
        for a, b in zip(points[:-1], points[1:]):
            size = np.hypot((b[0] - a[0]) * 0.5, b[1] - a[1])
            out.append(worn(a, b, max(2, int(size / 0.012)), (0.0025, 0.002)))
        if k < len(SLITS):
            s, bottom, half = SLITS[k]
            count = max(4, int((top_r - bottom) / 0.016))
            nxt = TONGUES[k + 1] - 0.10
            wave = lambda t: 0.012 * np.sin(t * 23 + 5 * s)  # noqa: E731
            down = np.linspace(top_r, bottom, count)
            out.append(np.stack([s - half * ((down - bottom) / (top_r - bottom)) ** 0.7 + wave(down) - wave(top_r) * (down - bottom) / (top_r - bottom)
                                 + rng.normal(0, 0.0015, count), down], 1))
            up = np.linspace(bottom, nxt, count)[1:]
            out.append(np.stack([s + half * ((up - bottom) / (nxt - bottom)) ** 0.7 + wave(up) - wave(nxt) * (up - bottom) / (nxt - bottom)
                                 + rng.normal(0, 0.0015, count - 1), up], 1))
    out.append(worn((S1, TONGUES[-1] - 0.10), (S1, 0.0), 44, (0.006, 0.0)))
    out.append(worn((S1, 0.0), (S0, 0.0), 40, (0.0, 0.0)))
    line = np.concatenate(out)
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
    pen.polygon(at(line), fill=255)
    for one in others:
        pen.polygon(at(one), fill=0)
    return np.asarray(image) > 127


def pattern(rng):
    """Mailles du patron : points (s, t), triangles, arêtes de bord orientées."""
    line, gaps = outline(rng), holes(rng)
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


def fold(p):
    """Hauteur d'un pli (-1 à 1) : froncés à l'attache, ils se fondent en plis plus larges et inégaux vers l'ourlet."""
    s, t = p[:, 0], p[:, 1]
    lean = 0.10 * np.sin(2.3 * t + 0.7) + 0.06 * np.sin(6.1 * t + 9 * s) + 0.10 * np.sin(5 * s + 1.3)
    turn = 2 * np.pi * ((s - 0.35) * (6.6 - 3.0 * np.clip(t, 0, 1)) + lean)      # froncé en haut, large en bas
    big = np.sin(turn) + 0.32 * np.sin(2 * turn + 0.9)
    thin = 0.35 * np.sin(2 * np.pi * (11.5 * s - 0.5 * t) + 1.7) * np.exp(-((t - 0.12) / 0.2) ** 2)
    crease = 0.30 * np.sin(2 * np.pi * (3.4 * t + 2.6 * s) + 2 * np.sin(5 * s)) * np.sin(2 * np.pi * (1.3 * t - 3.7 * s) + 0.6) * np.clip((t - 0.25) / 0.5, 0, 1)
    return (crease + big * (0.68 + 0.32 * np.sin(8.5 * s + 3.4 * t)) + thin) / 1.3


def volume(p, at):
    base = at(p)
    e = 2e-3
    ds = at(p + [e, 0]) - at(p - [e, 0])
    dt = at(p + [0, e]) - at(np.maximum(p - [0, e], 0))
    out = np.cross(dt, ds)
    out /= np.linalg.norm(out, axis=1)[:, None]
    out[out[:, 1] < 0] *= -1                                             # vers l'arrière
    t = p[:, 1]
    deep = 0.009 + 0.029 * np.clip(t / 0.8, 0, 1) ** 0.8
    deep *= 1 - 0.75 * np.exp(-((t - np.mean(BAND)) / 0.035) ** 2)          # la sangle serre les plis
    curl = 0.02 * np.clip((t - 0.86) / 0.22, 0, 1) ** 2 * np.sin(17 * p[:, 0] + 1)
    return base + out * (deep * fold(p) + curl)[:, None], out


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


def tack():
    """Sangle, clous et broche : points du patron, hauteur au-dessus du tissu (m), triangles, cartes."""
    p, lift, tri, uv = [], [], [], []
    across = ((BAND[0], -0.004), (BAND[0], 0.006), (np.mean(BAND), 0.0095), (BAND[1], 0.006), (BAND[1], -0.004))
    along = np.linspace(-0.035, 1.035, 90)
    mid = lambda f: STRIP[0] + (STRIP[1] - STRIP[0]) * f  # noqa: E731
    for i, s in enumerate(along):
        for k, (t, h) in enumerate(across):
            p.append((s, t + 0.004 * np.sin(11 * s)))
            lift.append(h)
            uv.append((0.01 + 0.47 * i / (len(along) - 1), mid(0.1 + 0.2 * k)))
            if i and k:
                n = len(p) - 1
                tri += [(n, n - 1, n - 6), (n, n - 6, n - 5)]
    for s, size in STUDS:
        rings = ((1.0, 0.0), (1.0, 0.35), (0.72, 0.55), (0.62, 0.38), (0.34, 0.75), (0.0, 0.85)) if size > 0.015 else ((1.0, 0.0), (0.8, 0.6), (0.0, 0.95))
        base, side = len(p), 18 if size > 0.015 else 8
        for n, (reach, high) in enumerate(rings):
            for a in np.linspace(0, 2 * np.pi, side, endpoint=False):
                p.append((s + reach * size * np.cos(a) / 0.24, np.mean(BAND) + 0.004 * np.sin(11 * s) + reach * size * np.sin(a) / 1.05))
                lift.append(0.007 + high * size * 0.55)
                uv.append((0.75 + 0.2 * reach * np.cos(a), mid(0.5 + 0.4 * reach * np.sin(a))))
        for n in range(len(rings) - 1):
            for k in range(side):
                a, b, c, d = (base + (n + i) * side + (k + j) % side for i, j in ((0, 0), (0, 1), (1, 0), (1, 1)))
                tri += [(a, b, c), (b, d, c)]
    return np.array(p), np.array(lift), np.array(tri), np.array(uv)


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
    """Fissures : du fond de chaque fente vers le haut, avec des branches. Renvoie l'image des traits."""
    wide, high = size
    image = Image.new("L", size, 0)
    pen = ImageDraw.Draw(image)

    def run(s, t, way, length, width, depth):
        drift = 0.0
        while length > 0:
            step = 0.005 + 0.007 * rng.random()
            drift = 0.72 * drift + rng.normal(0, 0.24)
            if rng.random() < 0.10:
                drift += rng.choice([-1, 1]) * 0.8                        # cassure franche, entre deux passages souples
            turn = way + drift
            s2, t2 = s + np.sin(turn) * step * 1.7, t - np.cos(turn) * step
            pen.line([((s - S0) / (S1 - S0) * wide, t / T1 * high), ((s2 - S0) / (S1 - S0) * wide, t2 / T1 * high)], fill=255, width=max(1, int(round(width))))
            s, t, length = s2, t2, length - step
            if depth and rng.random() < 0.10:
                run(s, t, way + rng.choice([-1, 1]) * (0.7 + 0.5 * rng.random()), 0.05 + 0.10 * rng.random(), width * 0.6, depth - 1)
            width *= 0.975
    for (s, t, _), length in zip(SLITS, (0.12, 0.0, 0.30, 0.0, 0.10)):
        if length:
            run(s + 0.012 * np.sin(t * 23 + 5 * s) * 0, t + 0.012, rng.normal(0, 0.12), length, 3.6, 1)
    for s, t in ((0.29, 1.0), (0.66, 1.06)):
        run(s, t, rng.normal(0, 0.3), 0.08 + 0.05 * rng.random(), 2.6, 1)
    return np.asarray(image) > 127


def stitched(size, rng):
    """Couture de bronze sur l'ancienne déchirure : points en travers, inégaux."""
    wide, high = size
    image = Image.new("L", size, 0)
    seam = Image.new("L", size, 0)
    pen, line = ImageDraw.Draw(image), ImageDraw.Draw(seam)
    s, top, bottom = SCAR
    place = lambda a, b: ((a - S0) / (S1 - S0) * wide, b / T1 * high)  # noqa: E731
    mid = lambda t: s + 0.010 * np.sin(t * 19)  # noqa: E731
    ts = np.linspace(top, bottom, 60)
    line.line([place(mid(t), t) for t in ts], fill=255, width=6)
    t = top + 0.008
    while t < bottom:
        reach = 0.020 + 0.007 * rng.random()
        lean = 0.006 * rng.normal() + 0.007
        pen.line([place(mid(t) - reach, t - lean), place(mid(t) + reach, t + lean)], fill=255, width=9)
        t += 0.021 + 0.008 * rng.random()
    return np.asarray(image) / 255.0, np.asarray(seam) / 255.0


def paint(line, gaps, rng):
    """Couleur, relief, rugosité et lueur : (dehors, doublure) côte à côte."""
    wide, high = SIDE // 2, SIDE
    shape = (high, wide)
    px_m = high / (T1 * 0.92)
    cloth = drawn((wide, high), line, gaps)
    inside = distance_transform_edt(cloth) / px_m                         # m jusqu'au bord ou à la déchirure
    v, u = np.mgrid[0:high, 0:wide]
    t, s = v / high * T1, S0 + u / wide * (S1 - S0)
    inside_top = np.minimum(inside, 1.0)
    inside_top = np.where(t < 0.05, 0.05, inside_top)
    crack = lightning((wide, high), rng)
    far = distance_transform_edt(~crack) / px_m
    thread, seam = stitched((wide, high), rng)
    thread, seam = gaussian_filter(thread, 1.0), gaussian_filter(seam, 1.6)
    big, mid, fine = field(shape, 90, 1), field(shape, 22, 2), field(shape, 1.1, 3)
    streak = gaussian_filter(np.random.default_rng(4).standard_normal(shape), (60, 2.2))
    streak /= streak.std()
    pile = gaussian_filter(np.random.default_rng(5).standard_normal(shape), (4.0, 0.8))
    pile /= pile.std()
    # Froissé : petites cassures couchées en travers des plis
    crumple = np.random.default_rng(6).standard_normal(shape)
    crumple = 1 - np.abs(gaussian_filter(crumple, (15, 11)) / 0.022).clip(0, 1.6) + 0.5 * field(shape, 12, 7)
    crumple = gaussian_filter(crumple, 2.5) * np.clip(t / 0.35, 0.25, 1)
    height = fold(np.stack([s.ravel(), t.ravel()], 1)).reshape(shape)
    # Sergé : côtes en biais, fil irrégulier
    bend = 0.9 * mid + 0.5 * big
    twill = np.sin(2 * np.pi * (u + v * 0.8) / 7.0 + bend)
    weft = np.sin(2 * np.pi * (v - u * 0.15) / 5.0 + bend)
    weave = 0.65 * twill + 0.35 * weft

    sides = []
    for lining in (False, True):
        ramp = np.clip((t + 0.05 * big + 0.03 * mid + 0.02 * streak - 0.40) / 0.60, 0, 1)
        ramp = ramp * ramp * (3 - 2 * ramp)
        if lining:
            colour = np.array([50, 18, 40.0]) * (1 - ramp[..., None]) + np.array([82, 26, 60.0]) * ramp[..., None]
        else:
            soot, deep, sea = np.array([58, 57, 63.0]), np.array([22, 60, 71.0]), np.array([28, 84, 95.0])
            low = np.clip(ramp * 2, 0, 1)[..., None]
            top = np.clip(ramp * 2 - 1, 0, 1)[..., None]
            colour = (soot * (1 - low) + deep * low) * (1 - top) + sea * top
        colour = colour * (1 + 0.09 * big + 0.07 * mid + 0.05 * streak + 0.045 * fine + 0.07 * weave)[..., None]
        # Creux des plis plus sombres, crêtes usées
        lift = height * (-1 if lining else 1)
        colour *= (0.80 + 0.30 * np.clip(lift, -1, 1))[..., None]
        worn = np.clip(lift - 0.55 + 0.25 * mid, 0, 1)[..., None] * 0.45
        colour = colour * (1 - worn) + (colour * 0.7 + np.array([66, 74, 76.0])) * worn
        # Bord brûlé puis effiloché : liseré noir irrégulier, brins clairs tout au bout
        burnt = np.clip(1 - (inside_top - 0.004 - 0.0035 * mid) / 0.012, 0, 1)
        fray = np.clip(1 - inside_top / 0.0035, 0, 1) * np.clip(0.6 + 0.6 * pile, 0, 1)
        colour *= (1 - 0.62 * burnt)[..., None]
        colour = colour * (1 - 0.55 * fray[..., None]) + np.array([78, 132, 138.0] if not lining else [112, 70, 92.0]) * 0.55 * fray[..., None]
        # Cendre et boue séchées sur le bas, par plaques
        mud = np.clip((t - 0.62) / 0.4, 0, 1) * np.clip(0.55 + 0.8 * mid + 0.5 * streak - 0.4 * lift, 0, 1) * 0.55
        colour = colour * (1 - mud[..., None]) + np.array([64, 60, 57.0]) * (1 + 0.12 * fine + 0.1 * pile)[..., None] * mud[..., None]
        # Fissure : laine noircie autour, filament au cœur
        near = np.exp(-(far / 0.006) ** 2)
        colour *= (1 - 0.70 * near)[..., None]
        core = np.exp(-(far / 0.0012) ** 2) * (0.55 if lining else 1.0)
        halo = np.exp(-far / 0.007) * (0.05 if lining else 0.12)
        rise = np.clip((t - 0.18) / 0.3, 0.25, 1)
        ember = np.exp(-inside_top / 0.0045) * np.clip(mid - 0.25, 0, 1) * (t > 0.6) * 0.5      # le bord des déchirures couve
        glow = np.clip(ember + core * (0.8 + 0.25 * mid) + halo, 0, 1) * rise
        colour = colour * (1 - core[..., None] * 0.8) + np.array([120, 232, 238.0]) * core[..., None] * 0.8
        relief = 4.0 * crumple + 0.55 * weave + 0.7 * pile + 0.5 * fine - 5.0 * np.exp(-(far / 0.0022) ** 2) - 3.5 * burnt
        rough = 0.84 + 0.05 * mid + 0.05 * burnt + 0.10 * mud - 0.08 * np.clip(lift, 0, 1)
        metal = np.zeros(shape)
        if not lining:
            colour = colour * (1 - 0.75 * seam[..., None])
            bronze = np.array([176, 124, 58.0]) * (0.85 + 0.2 * np.sin(u * 0.9 + v * 0.5))[..., None]
            colour = colour * (1 - thread[..., None]) + bronze * thread[..., None]
            relief = relief * (1 - thread) + 7.0 * thread - 4.0 * seam * (1 - thread)
            rough = rough * (1 - thread) + 0.42 * thread
            metal = 0.8 * thread
        shade = np.clip(0.80 + 0.32 * lift, 0.35, 1.0)
        gx = np.gradient(gaussian_filter(relief, 0.6), axis=1) * 0.34
        gy = np.gradient(gaussian_filter(relief, 0.6), axis=0) * 0.34
        n = np.stack([-gx, gy, np.ones(shape)], -1)
        n /= np.linalg.norm(n, axis=-1)[..., None]
        sides.append((colour, n * 127.5 + 127.5, np.stack([shade, rough, metal], -1) * 255, np.array([92, 236, 246.0]) * glow[..., None]))
    out = []
    # Hors du tissu : la couleur du bord le plus proche, pas de noir qui bave de loin
    _, (row, col) = distance_transform_edt(~cloth, return_indices=True)
    for one, two in zip(*sides):
        out.append(np.clip(np.concatenate([one[row, col], two[row, col]], 1), 0, 255).astype(np.uint8))
    # Cuir et bronze, sous l'ourlet
    a = int((STRIP[0] - 0.008) / T1 * high)
    grain, wear = field((high - a, 2 * wide), 1.6, 8), field((high - a, 2 * wide), 9, 9)
    cross = np.linspace(-1, 1, high - a)[:, None]
    leather = np.array([58, 42, 32.0]) * (1 + 0.10 * grain + 0.16 * wear - 0.25 * np.abs(cross) ** 3)[..., None]
    row_u = np.arange(2 * wide)[None, :]
    sewn = (np.abs(np.abs(cross) - 0.55) < 0.06) & (row_u % 22 < 13)
    leather[np.broadcast_to(sewn, grain.shape)] = (112, 92, 66)
    bronze = np.array([168, 122, 62.0]) * (1 + 0.05 * grain + 0.20 * wear)[..., None]
    left = np.arange(2 * wide)[None, :, None] < wide
    out[0][a:] = np.clip(np.where(left, leather, bronze), 0, 255)
    bump = 0.5 * grain + 0.8 * wear + 3.0 * sewn
    n = np.stack([-0.22 * np.gradient(bump, axis=1), 0.22 * np.gradient(bump, axis=0), np.ones(bump.shape)], -1)
    out[1][a:] = n / np.linalg.norm(n, axis=-1)[..., None] * 127.5 + 127.5
    orm = np.where(left, np.array([1.0, 0.66, 0.0]), np.array([1.0, 0.40, 1.0])) + np.array([0, 0.07, 0]) * wear[..., None]
    out[2][a:] = np.clip(orm, 0, 1) * 255
    out[3][a:] = 0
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
    p, tri, rim, line, gaps = pattern(rng)
    outer, way = volume(p, cut(sheet))
    # Deux faces, à demi-épaisseur ; l'épaisseur meurt au bord, qui est cousu
    edge = np.zeros(len(p), bool)
    edge[rim.ravel()] = True
    half = np.where(edge, 0.0012, THICK_M / 2)[:, None]
    points = np.concatenate([outer + way * half, outer - way * half])
    count = len(p)
    faces = np.concatenate([tri, tri[:, ::-1] + count])
    if (normals(points, tri)[:count] * way).sum() < 0:
        faces = faces[:, ::-1]
        rim = rim[:, ::-1]
    n = normals(points, faces)
    strips = np.concatenate([np.stack([rim[:, 1], rim[:, 0], rim[:, 0] + count], 1), np.stack([rim[:, 1], rim[:, 0] + count, rim[:, 1] + count], 1)])
    faces = np.concatenate([faces, strips])
    u = (p[:, 0] - S0) / (S1 - S0) * 0.5
    uv = np.concatenate([np.stack([u, p[:, 1] / T1], 1), np.stack([u + 0.5, p[:, 1] / T1], 1)])
    places = [p, p]
    n = n[:2 * count]
    at = cut(sheet)
    loose, root, thin = threads(p, rim, rng)                                  # fils : sans relief, couleur de leur bord
    hung = (loose, np.zeros(len(loose)), thin, np.stack([(root[:, 0] - S0) / (S1 - S0) * 0.5, root[:, 1]], 1))
    for q, lift, more, card in (tack(), hung):
        card = np.stack([card[:, 0], card[:, 1] / T1], 1)
        spot, out_way = volume(q, at)
        spot = spot + out_way * lift[:, None]
        if (np.cross(spot[more[:, 1]] - spot[more[:, 0]], spot[more[:, 2]] - spot[more[:, 0]]) * out_way[more[:, 0]]).sum() < 0:
            more = more[:, ::-1]
        faces = np.concatenate([faces, more + len(points)])
        points, uv = np.concatenate([points, spot]), np.concatenate([uv, card])
        n = np.concatenate([n, normals(spot, more)])
        places.append(q)
    joints, held = weights(np.concatenate(places), sheet, index)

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
    for name, art, quality in zip(("couleur", "relief", "orm", "lueur"), paint(line, gaps, rng), (92, 93, 90, 90)):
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
    return "{} os, {} points, {} triangles".format(len(index), len(points), len(faces))


if __name__ == "__main__":
    print("cape : " + main(*sys.argv[1:]))
