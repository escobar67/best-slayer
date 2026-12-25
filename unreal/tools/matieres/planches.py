"""Planches de détail des corps (V5, V12) : douze matières carrelables de 1024 px, une signature par famille d'ennemi ou de boss.

Une planche = un JPEG linéaire à trois canaux, un seul échantillon par lecture :
  R, G  pente du relief (dh/du, dh/dv ; 0,5 = plat, 0 et 1 = 45°), v vers le bas de l'image ;
  B     « ton » : 0,5 = matière ordinaire, vers 1 = matière mise à nu (rayure, arête, écaille), vers 0 = creux encrassé.
Le grain vient de photos CC0 (assets/textures/pbr et ambientCG) ; les marques propres à chaque corps sont dessinées ici.

Usage : python planches.py <dossier ambientCG 1K> [nom…]      (numpy, scipy, pillow ; au cloud, une fois)
Dossiers attendus : PaintedMetal004, PaintedMetal007, Leather026, Rock030 (voir CREDITS.md).
"""
import os
import sys

import numpy as np
from PIL import Image, ImageFile
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
PBR = os.path.normpath(os.path.join(HERE, "..", "..", "..", "assets", "textures", "pbr"))
OUT = os.path.join(HERE, "planches")
N = 1024
ImageFile.MAXBLOCK = 2 ** 23   # un JPEG 4:4:4 optimisé s'écrit en un seul bloc
V, U = np.meshgrid((np.arange(N) + 0.5) / N, (np.arange(N) + 0.5) / N, indexing="ij")
ACG = ""


# --- Outils : tout se répète sans couture ------------------------------------------------------------------------

def rng(seed):
    return np.random.default_rng(seed)


def norm(a):
    return (a - a.min()) / max(np.ptp(a), 1e-9)


def noise(seed, cells, octaves=4, stretch=(1.0, 1.0)):
    """Bruit fractal carrelable [0, 1], `cells` motifs par planche ; stretch étire en u et v."""
    out, amp = np.zeros((N, N)), 1.0
    fu, fv = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N)
    white = rng(seed)
    for o in range(octaves):
        f = cells * 2 ** o
        radius = np.hypot(fu * stretch[0], fv * stretch[1])
        band = np.exp(-((radius - f) / (0.45 * f)) ** 2)
        layer = np.fft.ifft2(np.fft.fft2(white.standard_normal((N, N))) * band).real
        out += amp * layer / max(layer.std(), 1e-9)
        amp *= 0.55
    return np.clip(0.5 + out / (5.5 * np.sqrt(1.45)), 0, 1)


def worley(seed, count, warp=0.0, k=2, stretch=1.0):
    """(distances aux k points les plus proches, en fraction de planche ; numéro du plus proche ; vecteur vers lui)."""
    pts = rng(seed).random((count, 2))
    u, v = U, V
    if warp:
        u, v = U + warp * (noise(seed + 1, 5) - 0.5), V + warp * (noise(seed + 2, 5) - 0.5)
    tiles = np.array([(i, j) for i in (-1, 0, 1) for j in (-1, 0, 1)])
    allp = (pts[None] + tiles[:, None]).reshape(-1, 2) * (1.0, stretch)
    q = np.stack([u.ravel(), v.ravel() * stretch], 1)
    d, i = cKDTree(allp).query(q, k=k)
    shape = (N, N)
    return d.T.reshape((k,) + shape), (i[:, 0] % count).reshape(shape), (q - allp[i[:, 0]]).T.reshape((2,) + shape)


def slopes(height):
    """Pentes d'une hauteur donnée en fraction de planche (la dérivée est sans unité)."""
    return ((np.roll(height, -1, 1) - np.roll(height, 1, 1)) * N / 2, (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * N / 2)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def photo(path, repeat=1, turn=0):
    img = Image.open(path).convert("RGB")
    size = N // repeat
    a = np.asarray(img.resize((size, size), Image.LANCZOS), dtype=np.float64) / 255.0
    return np.tile(np.rot90(a, turn), (repeat, repeat, 1))


def photo_slopes(path, repeat=1):
    """Pentes d'une carte de normales OpenGL (Y vers le haut)."""
    n = photo(path, repeat) * 2 - 1
    z = np.maximum(n[..., 2], 0.25)
    sx, sy = -n[..., 0] / z, n[..., 1] / z
    return sx - sx.mean(), sy - sy.mean()


def acg(name, kind):
    return os.path.join(ACG, name, "{}_1K-JPG_{}.jpg".format(name, kind))


def grey(a):
    return a @ np.array([0.2126, 0.7152, 0.0722])


def centred(a, spread=0.12):
    """Variation d'une photo, recentrée sur 0, sans la dérive à grande échelle (c'est elle qui trahit la répétition)."""
    a = a - gaussian_filter(a, N / 10, mode="wrap")
    return np.clip(a / max(a.std(), 1e-6), -2.5, 2.5) * spread


def scratches(seed, count, length=(0.08, 0.35), angle=None, jitter=0.12, width=0.9, bow=0.03):
    """Rayures : traits fins légèrement arqués. Renvoie la couverture [0, 1]."""
    r, out = rng(seed), np.zeros((N, N))
    for _ in range(count):
        a = r.uniform(0, np.pi) if angle is None else angle + r.normal(0, jitter)
        size, start, curve, force = r.uniform(*length), r.random(2), r.normal(0, bow), r.uniform(0.35, 1.0)
        t = np.linspace(0, 1, int(size * N * 1.5) + 2)
        x = start[0] + size * t * np.cos(a) - curve * np.sin(np.pi * t) * np.sin(a)
        y = start[1] + size * t * np.sin(a) + curve * np.sin(np.pi * t) * np.cos(a)
        ink = force * np.sin(np.pi * np.clip(t * 1.02, 0, 1)) ** 0.4
        np.maximum.at(out, ((y * N).astype(int) % N, (x * N).astype(int) % N), ink)
    return np.clip(gaussian_filter(out, width, mode="wrap") * width * 2.4, 0, 1)


def stamp(height, tone, cx, cy, radius, profile, shape=None):
    """Pose un motif rond (ou de contour `shape`) au centre donné, en bouclant sur les bords."""
    du, dv = (U - cx + 0.5) % 1 - 0.5, (V - cy + 0.5) % 1 - 0.5
    d = (np.hypot(du, dv) if shape is None else shape(du, dv)) / radius
    near = d < 2.2
    h, t = profile(d[near])
    height[near] += h * radius
    tone[near] += t


def rivet(d):
    """Tête bombée, cuvette tout autour, crasse au pied."""
    dome = np.where(d < 1, 0.55 * np.sqrt(np.clip(1 - d ** 2, 0, 1)), 0.0)
    dish = -0.10 * np.exp(-((d - 1.25) / 0.28) ** 2)
    return dome + dish, 0.22 * np.exp(-(d / 0.7) ** 2) - 0.38 * np.exp(-((d - 1.12) / 0.16) ** 2)


# --- Les planches ------------------------------------------------------------------------------------------------

def fer_martele():
    """Contremaître : fer battu à la main. Coups de marteau qui se recouvrent, grain de forge. Pas de couture ici : une droite
    répétée tourne en arc sur une pièce ronde ; les cordons et rivets sont posés à la main (pieces.py)."""
    d, who, _ = worley(11, 230, warp=0.012)
    depth = rng(12).uniform(0.4, 1.0, 230)[who]
    # Fond de coup = cuvette ronde ; deux coups voisins se coupent en une arête vive, polie par l'usage
    height = gaussian_filter(2.4 * depth * d[0] ** 2, 0.9, mode="wrap") + 0.0030 * (noise(13, 5, 3) - 0.5)
    ridge = step(0.0045, 0.0, d[1] - d[0])
    tone = 0.5 + 0.13 * ridge * step(0.35, 0.65, noise(15, 6, 3)) - 0.07 * step(0.022, 0.0, d[0]) * depth
    cut = scratches(14, 90, (0.05, 0.25), width=0.8)
    sx, sy = slopes(height - 0.0007 * cut)
    gx, gy = photo_slopes(os.path.join(PBR, "porte_fer_forge", "normal.jpg"), 2)
    tone += 0.32 * cut + centred(photo(os.path.join(PBR, "porte_fer_forge", "rough.jpg"), 2)[..., 0], 0.05)
    return sx + 0.7 * gx, sy + 0.7 * gy, tone


def email_ecaille():
    """Émail de carrosserie cuit : écailles franches jusqu'au métal, réseau de craquelures fin comme de la porcelaine."""
    chip = photo(acg("PaintedMetal004", "Metalness"))[..., 0]
    d, _, _ = worley(21, 900, warp=0.02)
    craze = step(0.0016, 0.0, d[1] - d[0]) * step(0.42, 0.62, noise(22, 3, 3))
    chip = np.clip(chip, 0, 1)
    height = -0.0016 * gaussian_filter(chip, 1.0, mode="wrap") - 0.0006 * gaussian_filter(craze, 0.7, mode="wrap") + 0.0016 * (noise(23, 7, 2) - 0.5)
    sx, sy = slopes(height)
    gx, gy = photo_slopes(acg("PaintedMetal004", "NormalGL"))
    rim = np.clip(gaussian_filter(chip, 3, mode="wrap") - chip, 0, 1)
    tone = 0.5 + 0.48 * chip - 0.55 * rim - 0.20 * craze + 0.05 * (noise(24, 20, 4) - 0.5)
    return sx + 0.5 * gx, sy + 0.5 * gy, tone


def drap_brule():
    """Drap épais de forge : armure de laine, fil usé clair, trous d'escarbilles cernés de croûte."""
    sx, sy = photo_slopes(os.path.join(PBR, "tissu_laine_caban", "normal.jpg"), 2)
    weave = centred(grey(photo(os.path.join(PBR, "tissu_laine_caban", "albedo.jpg"), 2)), 0.13)
    height = 0.010 * (noise(31, 3, 3, (1.0, 0.45)) - 0.5)
    burn = np.zeros((N, N))
    r = rng(32)
    for _ in range(13):
        size = r.uniform(0.003, 0.011) * r.uniform(0.5, 1.0)
        ragged = noise(33, 60, 2) * 0.6 + 0.7
        du, dv = (U - r.random() + 0.5) % 1 - 0.5, (V - r.random() + 0.5) % 1 - 0.5
        burn = np.maximum(burn, np.exp(-(np.hypot(du, dv) / size * ragged) ** 4))
    ring = np.clip(gaussian_filter(burn, 3.5, mode="wrap") * 2.2 - burn * 1.6, 0, 1)
    height += 0.0022 * ring - 0.0032 * burn
    hx, hy = slopes(height)
    pilled = step(0.56, 0.74, noise(34, 26, 4))
    return 0.9 * sx + hx, 0.9 * sy + hy, 0.5 + weave + 0.13 * pilled - 0.42 * burn - 0.22 * ring


def ferraille_compactee():
    """Grand Recycleur : tôle écrasée puis repassée au rouleau. Pans froissés, plis vifs, raclures parallèles, boulons incrustés."""
    d, who, vec = worley(41, 34, warp=0.10)
    tilt = rng(42).normal(0, 0.075, (34, 2))[who]
    height = (vec[0] * tilt[..., 0] + vec[1] * tilt[..., 1]) * 0.9
    crease = step(0.012, 0.0, d[1] - d[0])
    d2, who2, vec2 = worley(43, 130, warp=0.06)
    tilt2 = rng(44).normal(0, 0.11, (130, 2))[who2]
    height += (vec2[0] * tilt2[..., 0] + vec2[1] * tilt2[..., 1]) * 0.55
    height = gaussian_filter(height, 1.6, mode="wrap")
    tone = 0.5 + 0.20 * crease * step(0.35, 0.7, noise(45, 9)) - 0.12 * step(0.010, 0.0, d2[1] - d2[0]) + 0.09 * (rng(46).random(34)[who] - 0.5)
    hexagon = lambda du, dv: np.maximum(np.abs(du), np.maximum(np.abs(0.5 * du + 0.866 * dv), np.abs(0.5 * du - 0.866 * dv)))
    r = rng(47)
    for _ in range(9):
        flat = lambda q: (np.where(q < 1, -0.16, 0.0) + 0.10 * np.exp(-((q - 1.12) / 0.12) ** 2), 0.18 * np.exp(-((q - 1.1) / 0.12) ** 2) - 0.2 * (q < 0.95))
        stamp(height, tone, r.random(), r.random(), r.uniform(0.011, 0.017), flat, hexagon)
    drag = scratches(48, 420, (0.10, 0.55), angle=0.0, jitter=0.05, width=0.8, bow=0.004)
    gouge = scratches(49, 26, (0.15, 0.6), angle=0.03, jitter=0.07, width=2.2, bow=0.006)
    height -= 0.0008 * drag + 0.0022 * gouge
    sx, sy = slopes(height)
    gx, gy = photo_slopes(os.path.join(PBR, "porte_fer_rouille", "normal.jpg"), 2)
    tone += 0.24 * drag + 0.34 * gouge + centred(photo(os.path.join(PBR, "porte_fer_rouille", "rough.jpg"), 2)[..., 0], 0.05)
    return sx + 0.6 * gx, sy + 0.6 * gy, tone


def peinture_chantier():
    """Peinture d'engin : grosses plaques levées par la rouille, éraflures de frottement toutes dans le même sens."""
    lost = photo(acg("PaintedMetal007", "Color"))
    lost = step(-0.02, 0.10, lost[..., 0] - lost[..., 2])          # peinture bleue de la photo, rouille orangée
    lost = gaussian_filter(lost, 0.7, mode="wrap")
    rim = np.clip(gaussian_filter(lost, 3.0, mode="wrap") - lost, 0, 1)
    rub = scratches(51, 260, (0.06, 0.4), angle=0.0, jitter=0.09, width=1.0, bow=0.01) * step(0.35, 0.6, noise(52, 4, 3))
    height = -0.0022 * lost + 0.0012 * rim - 0.0006 * rub + 0.0035 * (noise(53, 5, 2) - 0.5)
    sx, sy = slopes(height)
    gx, gy = photo_slopes(acg("PaintedMetal007", "NormalGL"))
    return sx + 0.6 * gx, sy + 0.6 * gy, 0.5 + 0.46 * lost + 0.28 * rub - 0.40 * rim + 0.06 * (noise(54, 24, 4) - 0.5)


def peau_pustules():
    """Mère-Crachat : verrues de trois tailles, chacune percée d'un pore, sur une peau plissée."""
    gx, gy = photo_slopes(acg("Leather026", "NormalGL"), 2)
    # Plis couchés, comme au cou d'un crapaud ; debout, la gorge tendue les étire en écorce
    fold, _, _ = worley(61, 230, warp=0.05, stretch=2.4)
    height = -0.0018 * step(0.018, 0.0, fold[1] - fold[0]) + 0.004 * (noise(62, 5, 3) - 0.5)
    tone = 0.5 - 0.17 * step(0.014, 0.0, fold[1] - fold[0]) + 0.10 * (noise(63, 4, 3) - 0.5)
    for seed, count, size, force in ((64, 40, 0.034, 1.2), (65, 130, 0.016, 1.0), (66, 420, 0.0062, 0.7)):
        d, who, _ = worley(seed, count, warp=0.012)
        grow = rng(seed + 100).uniform(0.45, 1.0, count)[who] * step(0.25, 0.55, noise(67, 3, 2) + 0.25)
        q = d[0] / (size * np.maximum(grow, 0.05))
        dome = np.sqrt(np.clip(1 - np.clip(q, 0, 1) ** 2.4, 0, 1))
        pore = np.exp(-(q / 0.20) ** 2)
        height += force * size * grow * (0.42 * dome - 0.34 * pore)
        tone += force * (0.16 * dome - 0.40 * pore - 0.14 * np.exp(-((q - 1.08) / 0.16) ** 2)) * step(0.1, 0.5, grow)
    sx, sy = slopes(gaussian_filter(height, 0.8, mode="wrap"))
    return sx + 0.55 * gx, sy + 0.55 * gy, tone


def cuivre_ronge():
    """Écailles de toit de la Mère-Crachat : vert-de-gris en croûte, coulées d'acide qui l'ont décapé, piqûres."""
    gx, gy = photo_slopes(os.path.join(PBR, "cuivre_patine", "normal.jpg"))
    run = noise(71, 6, 4, (1.0, 5.0))
    bare = step(0.60, 0.68, run + 0.10 * (noise(72, 40, 3) - 0.5))
    crust = noise(73, 30, 5)
    d, who, _ = worley(74, 700, warp=0.01)
    size = rng(75).uniform(0.002, 0.0085, 700)[who]
    pit = np.clip(1 - (d[0] / size) ** 2, 0, 1) * step(0.45, 0.62, noise(76, 6, 3))
    height = 0.0035 * (1 - bare) * (0.5 + crust) - 0.0030 * pit + 0.002 * (noise(77, 6, 2) - 0.5)
    sx, sy = slopes(gaussian_filter(height, 0.7, mode="wrap"))
    edge = np.clip(gaussian_filter(bare, 4, mode="wrap") - bare, 0, 1)
    tone = 0.44 + 0.40 * bare - 0.30 * edge - 0.30 * pit + 0.16 * (crust - 0.5)
    return sx + 0.5 * gx, sy + 0.5 * gy, tone


def roche_astre():
    """Astrarique : fer de météorite. Figures de Widmanstätten (lamelles croisées à 60°) sous une croûte à empreintes de pouce."""
    d, who, _ = worley(81, 9, warp=0.10)
    choice = rng(82).permuted(np.tile(np.arange(3), (9, 1)), axis=1)[who]
    lam, ridge = np.full((N, N), 0.5), np.zeros((N, N))
    # Directions exactement carrelables, proches de 0, 60 et 120 degrés
    for i, (a, b) in enumerate(((0, 38), (33, 19), (-33, 19))):
        phase = a * U + b * V + 0.9 * (noise(83 + i, 3, 1) - 0.5)
        size = noise(86 + i, 9, 3, (1.0, 1.0))
        wave = np.abs((phase % 1) - 0.5) * 2
        band = step(0.30 + 0.35 * size, 0.42 + 0.35 * size, 1 - wave)
        line = np.exp(-((1 - wave - 0.36 - 0.35 * size) / 0.07) ** 2)
        weight = np.where(choice[..., i] == 0, 1.0, np.where(choice[..., i] == 1, step(0.52, 0.6, noise(90 + i, 7, 3)), 0.0))
        lam = lam * (1 - weight) + (0.45 + 0.17 * band) * weight
        ridge = np.maximum(ridge, line * weight)
    etched = step(0.40, 0.56, noise(93, 4, 4))
    thumb, _, _ = worley(94, 42, warp=0.05)
    height = -0.020 * np.clip(1 - (thumb[0] / 0.085) ** 2, 0, 1) * (1 - 0.65 * etched) + 0.0009 * ridge * etched + 0.0010 * (lam - 0.5) * etched
    crater_tone = np.zeros((N, N))
    r = rng(95)
    bowl = lambda q: (np.where(q < 1, -0.34 * (1 - q ** 2), 0.0) + 0.12 * np.exp(-((q - 1.05) / 0.18) ** 2), 0.12 * np.exp(-((q - 1.05) / 0.16) ** 2) - 0.20 * np.exp(-(q / 0.6) ** 2))
    for _ in range(30):
        stamp(height, crater_tone, r.random(), r.random(), r.uniform(0.004, 0.016), bowl)
    sx, sy = slopes(height)
    gx, gy = photo_slopes(os.path.join(PBR, "pierre_grain", "normal.jpg"), 1)
    tone = 0.5 + (lam - 0.5) * etched - 0.22 * ridge * etched + crater_tone + centred(grey(photo(os.path.join(PBR, "pierre_grain", "albedo.jpg"))), 0.07) * (1.2 - etched)
    return sx + 0.45 * gx * (1.2 - etched), sy + 0.45 * gy * (1.2 - etched), tone


def laiton_gradue():
    """Astrarique : laiton d'instrument. Limbes gradués, filets et guillochis gravés au burin, poli par l'usage."""
    height, tone = np.zeros((N, N)), np.full((N, N), 0.54)
    cut = np.zeros((N, N))
    for row, (centre, side) in enumerate(((0.10, 1), (0.43, -1), (0.76, 1))):
        v = (V - centre + 0.5) % 1 - 0.5
        for line in (-0.034, 0.034, 0.041):
            cut = np.maximum(cut, np.exp(-((v - line) / 0.0013) ** 2))
        for count, long, wide in ((200, 0.016, 0.0009), (40, 0.027, 0.0012), (20, 0.040, 0.0015)):
            near = np.abs(((U * count) % 1) - 0.5) / count
            near = 0.5 / count - near
            foot = v * side + 0.034
            cut = np.maximum(cut, np.exp(-(near / wide) ** 2) * (foot > 0) * (foot < long))
        g = (V - centre - 0.165 + 0.5) % 1 - 0.5
        band = step(0.090, 0.082, np.abs(g))
        for k in range(8):
            wave = 0.020 * np.sin(2 * np.pi * (24 * U + k / 8.0)) * (1 + 0.3 * np.cos(2 * np.pi * 3 * U))
            for shift in (-0.05, 0.0, 0.05):
                cut = np.maximum(cut, 0.55 * band * np.exp(-((g - shift - wave) / 0.0011) ** 2))
    worn = step(0.66, 0.42, noise(101, 5, 4))
    cut *= 0.30 + 0.70 * worn
    fine = scratches(102, 260, (0.03, 0.22), width=0.7, bow=0.02)
    height -= 0.0021 * cut + 0.0003 * fine + 0.003 * (noise(103, 5, 2) - 0.5)
    sx, sy = slopes(height)
    tone += -0.40 * cut + 0.16 * fine + 0.12 * (noise(104, 16, 5) - 0.5) + 0.10 * (1 - worn)
    return sx, sy, tone


def cristal_astral():
    """Astrarique : quartz fumé. Grandes facettes planes à arêtes vives, voiles de fracture dedans, bulles et aiguilles prises dans la masse."""
    d, who, vec = worley(141, 26, warp=0.0)
    tilt = rng(142).normal(0, 0.16, (26, 2))[who]
    height = gaussian_filter((vec[0] * tilt[..., 0] + vec[1] * tilt[..., 1]), 0.8, mode="wrap")
    edge = step(0.007, 0.0, d[1] - d[0])
    d2, who2, vec2 = worley(143, 90, warp=0.01)
    tilt2 = rng(144).normal(0, 0.05, (90, 2))[who2]
    height += vec2[0] * tilt2[..., 0] + vec2[1] * tilt2[..., 1]
    veil = np.exp(-((noise(145, 5, 4) - 0.5) / 0.018) ** 2) * step(0.45, 0.65, noise(146, 3, 2))
    needle = scratches(147, 70, (0.03, 0.12), width=0.8, bow=0.0)
    bubble, _, _ = worley(148, 420)
    bubble = np.exp(-(bubble[0] / 0.0045) ** 2) * step(0.5, 0.62, noise(149, 6, 2))
    shade = rng(150).uniform(-1, 1, 26)[who]
    sx, sy = slopes(height)
    return sx, sy, 0.5 + 0.10 * shade + 0.34 * edge + 0.16 * veil + 0.14 * needle + 0.20 * bubble - 0.10 * step(0.02, 0.0, d2[1] - d2[0])


def acier_affute():
    """Faucheur : lame passée à la meule. Traits serrés d'un seul sens, morfil, brèches, bleui de chauffe."""
    grind = noise(111, 6, 5, (0.05, 1.0))
    fine = noise(112, 60, 3, (0.03, 1.0))
    nick = scratches(113, 40, (0.02, 0.09), angle=np.pi / 2, jitter=0.5, width=1.4)
    stray = scratches(114, 160, (0.1, 0.5), angle=0.0, jitter=0.16, width=0.7)
    height = 0.0026 * (grind - 0.5) + 0.0009 * (fine - 0.5) - 0.0016 * nick - 0.0005 * stray
    sx, sy = slopes(height)
    return sx, sy, 0.5 + 0.34 * (fine - 0.5) + 0.22 * (grind - 0.5) + 0.38 * nick + 0.24 * stray - 0.16 * step(0.50, 0.85, noise(115, 5, 5))


def basalte():
    """Fissureur : coulée figée. Prismes de retrait, bulles de gaz crevées, cassure mate."""
    d, who, _ = worley(121, 48, warp=0.05)
    level = rng(122).uniform(0, 1, 48)[who]
    crack = step(0.013, 0.0, d[1] - d[0])
    d2, _, _ = worley(123, 1100, warp=0.004)
    size = 0.0068 * noise(124, 9, 3)
    bubble = np.clip(1 - (d2[0] / np.maximum(size, 1e-4)) ** 2, 0, 1) * step(0.45, 0.58, noise(125, 5, 3))
    height = gaussian_filter(0.007 * level, 2, mode="wrap") - 0.008 * crack - 0.0035 * bubble
    sx, sy = slopes(gaussian_filter(height, 0.8, mode="wrap"))
    gx, gy = photo_slopes(acg("Rock030", "NormalGL"))
    lip = np.clip(gaussian_filter(crack, 5, mode="wrap") * 1.6 - crack, 0, 1)
    return sx + 0.55 * gx, sy + 0.55 * gy, 0.5 + 0.16 * lip - 0.42 * crack - 0.26 * bubble + centred(grey(photo(acg("Rock030", "Color"))), 0.08)


SHEETS = (fer_martele, email_ecaille, drap_brule, ferraille_compactee, peinture_chantier, peau_pustules, cuivre_ronge, roche_astre,
          laiton_gradue, cristal_astral, acier_affute, basalte)


def seam_error(a):
    """Saut au bord rapporté au saut courant entre deux pixels : 1 = aucune couture."""
    edge = (np.abs(a[:, 0] - a[:, -1]).mean() + np.abs(a[0] - a[-1]).mean()) / 2
    inside = (np.abs(np.diff(a, axis=1)).mean() + np.abs(np.diff(a, axis=0)).mean()) / 2
    return edge / inside


def bruit():
    """Bruit lent de toutes les matières : quatre motifs par carreau, valeurs étalées de 0 à 1. Remplace trois bruits calculés par pixel."""
    a = noise(171, 4, 3)
    rank = np.argsort(np.argsort(a.ravel())).reshape(N, N) / float(N * N)
    small = np.asarray(Image.fromarray(np.float32(0.5 * rank + 0.5 * norm(a))).resize((256, 256), Image.BOX))
    Image.fromarray(np.round(norm(small) * 255).astype(np.uint8), "L").save(os.path.join(HERE, "bruit.png"), optimize=True)


def main(names):
    os.makedirs(OUT, exist_ok=True)
    if not names or "bruit" in names:
        bruit()
    for make in SHEETS:
        if names and make.__name__ not in names:
            continue
        sx, sy, tone = make()
        # Ton centré : une planche ne doit ni éclaircir ni assombrir le corps vu de loin
        tone = tone - np.median(tone) + 0.5
        rgb = np.stack([0.5 + 0.5 * np.clip(sx - sx.mean(), -1, 1), 0.5 + 0.5 * np.clip(sy - sy.mean(), -1, 1), np.clip(tone, 0, 1)], -1)
        path = os.path.join(OUT, make.__name__ + ".jpg")
        Image.fromarray(np.round(rgb * 255).astype(np.uint8)).save(path, quality=88, subsampling=0, optimize=True)
        print("{:22s} pente moyenne {:.3f}, ton {:.3f} ± {:.3f}, couture {:.2f}, {:.0f} Ko".format(
            make.__name__, np.hypot(sx, sy).mean(), tone.mean(), tone.std(), seam_error(rgb), os.path.getsize(path) / 1024))


if __name__ == "__main__":
    ACG = sys.argv[1]
    main(sys.argv[2:])
