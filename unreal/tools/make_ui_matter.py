"""Matières des écrans : ardoise, fer, bois, drap, cuivre, cuir, acier, laiton. Taillées dans les textures CC0 déjà au dépôt, éclairées d'en haut à
gauche, bords usés compris. BSMenuDraw::Matter part des quatre coins et fond les morceaux au milieu.

  python3 unreal/tools/make_ui_matter.py [nom …]      (demande numpy, pillow et scipy)

Écrit unreal/BestSlayer/Data/matieres/<nom>.png. Même graine, même image.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

REPO = Path(__file__).resolve().parents[2]
PBR, HUB = REPO / "assets/textures/pbr", REPO / "unreal/BestSlayer/Data/hub_textures"
OUT = REPO / "unreal/BestSlayer/Data/matieres"


def load(path, w, h, mode="RGB", scale=1.0, at=(0, 0)):
    img = Image.open(path).convert(mode)
    img = img.resize((int(img.width * scale), int(img.height * scale)), Image.LANCZOS)
    a = np.asarray(img, np.float32) / 255
    ys, xs = (np.arange(h) + at[1]) % a.shape[0], (np.arange(w) + at[0]) % a.shape[1]
    return a[np.ix_(ys, xs)]


def blur(a, r):
    """Flou doux : trois moyennes glissantes de rayon r dans chaque sens."""
    n = max(int(r), 1)
    for axis in (0, 1) * 3:
        pad = [(n + 1, n) if k == axis else (0, 0) for k in (0, 1)]
        c = np.cumsum(np.pad(a.astype(np.float64), pad, "edge"), axis=axis)
        hi, lo = [slice(None)] * 2, [slice(None)] * 2
        hi[axis], lo[axis] = slice(2 * n + 1, None), slice(None, -(2 * n + 1))
        a = ((c[tuple(hi)] - c[tuple(lo)]) / (2 * n + 1)).astype(np.float32)
    return a


def noise(rng, w, h, *sizes):
    """Bruit doux, somme de plusieurs tailles de tache (px), entre -1 et 1."""
    out = np.zeros((h, w), np.float32)
    for k, size in enumerate(sizes):
        small = rng.random((max(h // size, 1) + 3, max(w // size, 1) + 3)).astype(np.float32)
        big = np.asarray(Image.fromarray(small).resize((small.shape[1] * size, small.shape[0] * size), Image.BICUBIC))
        out += (big[size:size + h, size:size + w] - 0.5) * 2 / (k + 1)
    return out / max(np.abs(out).max(), 1e-6)


def brushed(rng, w, h, long):
    """Rayures couchées d'un métal brossé, entre -0,5 et 0,5 : chaque ligne a sa longueur de trait et son départ."""
    out = np.zeros((h, w), np.float32)
    for r in range(h):
        step_ = long * rng.uniform(0.6, 1.5)
        at = (np.arange(w) + rng.uniform(0, step_)) / step_
        out[r] = np.interp(at, np.arange(int(w / step_) + 3), rng.random(int(w / step_) + 3))
    return out - blur(out, 5)


def border(w, h):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    return np.minimum(np.minimum(x, w - 1 - x), np.minimum(y, h - 1 - y))


def lit(height, strength, ambient=0.55, gloss=0.0, power=24):
    """Lumière d'en haut à gauche sur un relief en pixels."""
    gy, gx = np.gradient(height)
    n = np.dstack([-gx * strength, -gy * strength, np.ones_like(height)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    to = np.array([-0.42, -0.62, 0.66])
    to /= np.linalg.norm(to)
    flat = to[2]
    d = np.clip(n @ to, 0, None) / flat
    half = to + np.array([0, 0, 1])
    half /= np.linalg.norm(half)
    s = np.clip(n @ half, 0, 1) ** power - half[2] ** power
    return ambient + (1 - ambient) * d, gloss * np.clip(s, 0, None)


def step(a, lo, hi):
    t = np.clip((a - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def save(name, rgb, alpha):
    OUT.mkdir(parents=True, exist_ok=True)
    rgb = np.clip(rgb, 0, 1)
    rgba = np.dstack([rgb, np.clip(alpha, 0, 1)])
    Image.fromarray((rgba * 255 + 0.5).astype(np.uint8), "RGBA").save(OUT / f"{name}.png", optimize=True)
    print(name, rgba.shape[1], rgba.shape[0], (OUT / f"{name}.png").stat().st_size // 1024, "Ko")


def ardoise(rng):
    """Dalle d'ardoise fendue : feuillets en biais, bord écaillé."""
    w, h = 1560, 1000
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    warp = noise(rng, w, h, 260, 90, 30)
    # Feuillets : de larges marches peu hautes, couchées dans le même sens
    sheet = (y * 0.93 + x * 0.16 + warp * 120) / 165
    ledge = np.floor(sheet) + step(sheet % 1, 0.93, 1.0)
    grain = load(PBR / "pierre_grain/albedo.jpg", w, h, "L", 0.7)
    grain -= blur(grain, 20)
    d = border(w, h) - 9 - 7 * noise(rng, w, h, 60, 22, 7) - 10 * np.clip(noise(rng, w, h, 150, 60) - 0.35, 0, 1) * 3
    relief = ledge * 3.8 + grain * 15 + noise(rng, w, h, 9, 4) * 0.25 + np.minimum(d, 11) * 0.75
    light, _ = lit(relief, 0.85, 0.42)
    tone = 0.175 * (1 + 0.20 * warp + 0.9 * grain + 0.05 * ((np.floor(sheet) * 7) % 3 - 1))
    # Un peu plus clair en haut : la lampe de la cour
    tone *= 1.16 - 0.36 * (y / h)
    rgb = tone[..., None] * light[..., None] * np.array([0.90, 1.0, 1.09])
    rgb += (step(d, 9, 0) * step(d, -1, 3) * 0.05)[..., None]
    save("ardoise", rgb, step(d, -0.8, 0.8) * 0.985)


def rivets(w, h, inset, r):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    out = np.zeros((h, w), np.float32)
    for cx in (inset, w - 1 - inset):
        for cy in (inset, h - 1 - inset):
            q = np.clip(1 - ((x - cx) ** 2 + (y - cy) ** 2) / (r * r), 0, 1)
            out = np.maximum(out, np.sqrt(q))
    return out


def fer(rng):
    """Tôle de forge : martelée, bord rabattu, un rivet par coin."""
    w, h = 1200, 900
    y, _ = np.mgrid[0:h, 0:w].astype(np.float32)
    steel = load(PBR / "metal_plaques_rouille/albedo.jpg", w, h, "RGB", 0.8, (300, 200))
    grey = steel.mean(2, keepdims=True)
    fine = grey[..., 0] - blur(grey[..., 0], 26)
    d = border(w, h) - 2 - 1.2 * noise(rng, w, h, 34, 9)
    head = rivets(w, h, 21, 8.5)
    dents = noise(rng, w, h, 34, 20)
    relief = dents * 2.6 + fine * 9 + np.minimum(d, 5) * 0.9 + head * 6
    light, shine = lit(relief, 0.8, 0.5, 0.5, 30)
    col = grey * 0.86 + steel * 0.14
    col = col / col.mean() * 0.135 * (1 + 0.55 * (col / col.mean() - 1))
    rgb = col * light[..., None] * np.array([0.97, 1.0, 1.05]) * (1.12 - 0.26 * (y / h))[..., None]
    rgb += (shine * (0.10 + 0.9 * head))[..., None] * np.array([0.9, 0.96, 1.0]) + (head * 0.07)[..., None]
    save("fer", rgb, step(d, -0.6, 0.6) * 0.97)


def bois(rng):
    """Planches du pupitre, sombres et cirées."""
    w, h = 1400, 1000
    y, _ = np.mgrid[0:h, 0:w].astype(np.float32)
    plank = load(HUB / "bois/albedo.jpg", w, h, "RGB", 1.37)
    ao = load(HUB / "bois/ao.jpg", w, h, "L", 1.37)
    grey = plank.mean(2)
    d = border(w, h) - 3 - 2.0 * noise(rng, w, h, 40, 11)
    relief = (grey - blur(grey, 14)) * 20 + ao * 3 + np.minimum(d, 7) * 0.7
    light, _ = lit(relief, 0.8, 0.5)
    col = plank / plank.mean() * 0.115
    rgb = col * (light * (0.35 + 0.65 * ao) * (1.12 - 0.3 * y / h))[..., None]
    save("bois", rgb, step(d, -0.6, 0.6) * 0.98)


def drape(rng, name):
    """Étendard pendu, gris clair : le jeu le teint à la couleur du joueur. Plis fins tombant de la hampe, ourlet, pointe basse."""
    w, h = 480, 900
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = (x - w / 2) / (w / 2), y / h
    cloth = load(HUB / "drap/albedo.jpg", w, h, "L", 0.62)
    pattern = cloth / cloth.mean() - 1
    weave = load(PBR / "tissu_laine_caban/albedo.jpg", w, h, "L", 0.42)
    weave = weave / weave.mean() - 1
    # Plis serrés sous la hampe, qui s'ouvrent et se perdent vers le bas ; aucun n'a la largeur de son voisin
    wander = noise(rng, w, h, 420, 200) * (0.25 + 0.75 * v)
    fold = np.zeros((h, w), np.float32)
    for _ in range(13):
        at, slope = rng.uniform(-0.95, 0.95), rng.uniform(-0.10, 0.10)
        wide, deep, end = rng.uniform(0.030, 0.075), rng.uniform(4.0, 9.0), rng.uniform(0.45, 1.25)
        line = u - at * (0.93 + 0.07 * v) - slope * v - 0.07 * wander
        spread = wide * (1 + 1.5 * v)
        fold += deep * np.exp(-(line / spread) ** 2) * step(v, end, end - 0.5) * rng.choice([1, 1, -0.8])
    fold += 3.0 * noise(rng, w, h, 170, 90)
    light, _ = lit(fold + pattern * 0.9 + weave * 1.1, 0.62, 0.30)
    half = 214 - 4 * np.sin(v * 5 + 1) - 2 * noise(rng, w, h, 120, 40)
    side = half - np.abs(x - w / 2 - 4 * np.sin(v * 3.1 + 0.6) * v)
    low = h - 34 - 86 * np.abs(u) ** 1.25 + 4 * noise(rng, w, h, 26, 6) - y
    d = np.minimum(side, low)
    hem = step(d, 13, 11) * step(d, 9, 11)
    tone = 0.62 * (1 + 0.26 * pattern + 0.22 * weave) * (1.06 - 0.42 * v)
    rgb = np.repeat((tone * np.clip(light, 0.2, 1.7) * (1 - 0.32 * hem) + 0.10 * step(d, 9, 7) * step(d, 1, 3))[..., None], 3, 2)
    save(name, rgb, step(d, -0.7, 0.9))


def etendard(rng):
    drape(rng, "etendard")


def etendard_2(rng):
    drape(rng, "etendard_2")


def cuivre(rng):
    """Plaque du bouton principal : cuivre laminé. Le ciel se reflète en bandes couchées, l'arête limée brille, le milieu reste sombre sous le mot."""
    w, h = 1120, 84
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    v = y / (h - 1)
    lines = brushed(rng, w, h, 90)
    wave = 0.035 * noise(rng, w, h, 420, 160)
    t = v + wave
    band = 0.92 * np.exp(-((t - 0.13) / 0.085) ** 2) + 0.40 * np.exp(-((t - 0.90) / 0.055) ** 2) + 0.10 * np.exp(-((t - 0.36) / 0.05) ** 2)
    d = border(w, h) - 1 - 0.7 * noise(rng, w, h, 28, 8)
    stain = step(noise(rng, w, h, 130, 34), 0.35, 0.8) * (1 - 0.7 * band)
    base = np.array([0.50, 0.255, 0.140]) * (0.88 + 0.30 * lines[..., None] - 0.10 * stain[..., None])
    rgb = base * (1.0 - 0.26 * step(v, 0.3, 0.62) * step(v, 0.95, 0.7))[..., None]
    rgb += band[..., None] * np.array([0.44, 0.285, 0.185]) * (1 + 0.7 * lines[..., None])
    rim = step(d, 0.4, 1.4) * step(d, 3.6, 2.2)
    rgb += (rim * (0.62 - 0.30 * v))[..., None] * np.array([1.0, 0.78, 0.58])
    rgb *= (1 - 0.45 * step(d, 3.0, 4.2) * step(d, 6.8, 5.0))[..., None]
    save("cuivre", rgb, step(d, -0.6, 0.6))


def cuir(rng):
    """Trousse de cuir huilé, presque noir, froid : grain serré, plis de roulage, deux coutures au bord. Seuls les bords usés tirent vers le brun."""
    w, h = 1560, 1000
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    # Grain : cellules de Voronoï serrées, comme une peau tannée
    from scipy.spatial import cKDTree
    n = w * h // 46
    pts = np.column_stack([rng.random(n) * w, rng.random(n) * h])
    near = cKDTree(pts).query(np.column_stack([x.ravel(), y.ravel()]), k=2, workers=2)[0].astype(np.float32)
    cell = np.clip((near[:, 1] - near[:, 0]).reshape(h, w), 0, 2.6) / 2.6
    wear = noise(rng, w, h, 300, 110, 40)
    d = border(w, h) - 4 - 3.2 * noise(rng, w, h, 90, 26)
    crease = np.zeros((h, w), np.float32)
    for _ in range(9):
        at, lean = rng.uniform(0.06, 0.94) * w, rng.uniform(-0.05, 0.05)
        line = x - at - lean * (y - h / 2) - 16 * noise(rng, w, h, 260, 90)
        crease += np.exp(-(line / 5.0) ** 2) * rng.uniform(0.3, 1.0) * step(noise(rng, w, h, 340), -0.4, 0.4)
    # Couture : un point tous les 15 px, au fond d'un sillon
    seam = np.exp(-((d - 17) / 2.6) ** 2)
    along = np.where(np.minimum(y, h - 1 - y) < np.minimum(x, w - 1 - x), x, y)
    stitch = step(np.abs(along % 15 - 7.5), 5.4, 4.4) * step(np.abs(d - 17), 2.3, 1.3)
    relief = cell * 1.5 + np.minimum(d, 9) * 0.8 - seam * 3.0 + stitch * 3.4 - crease * 2.2 + wear * 7
    light, shine = lit(relief, 0.62, 0.40, 0.30, 14)
    tone = 0.084 * (1 + 0.24 * wear + 0.10 * cell - 0.30 * crease) * (1.14 - 0.30 * y / h)
    rgb = tone[..., None] * light[..., None] * np.array([0.88, 0.97, 1.12])
    rgb += (shine * 0.10)[..., None] * np.array([0.74, 0.88, 1.0])
    rgb = rgb * (1 - 0.35 * step(d, 9, 0))[..., None] + (step(d, 4, 0) * 0.085)[..., None] * np.array([1.0, 0.82, 0.64])
    rgb = np.where(stitch[..., None] > 0.02, rgb * (1 - stitch[..., None]) + stitch[..., None] * np.array([0.27, 0.29, 0.31]) * np.clip(light, 0.6, 1.3)[..., None], rgb)
    save("trousse", rgb, step(d, -0.8, 0.8) * 0.99)


def acier(rng):
    """Quatre plaques d'épreuve en acier brut, l'une sous l'autre : coins abattus, arêtes limées, un trou de vis, couleurs de revenu au bout."""
    w, h, gap = 640, 152, 8
    sheet = np.zeros((4 * (h + gap), w, 4), np.float32)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    for k in range(4):
        lines = brushed(rng, w, h, 60)
        steel = load(PBR / "metal_plaques_rouille/albedo.jpg", w, h, "L", 0.55, (150 + 340 * k, 90 + 210 * k))
        fine = steel - blur(steel, 30)
        corner = np.minimum(np.minimum(x + y, (w - 1 - x) + y), np.minimum(x + (h - 1 - y), (w - 1 - x) + (h - 1 - y)))
        d = np.minimum(border(w, h) - 1, (corner - 20) * 0.707) - 0.9 * noise(rng, w, h, 40, 11)
        hole = np.hypot(x - (w - 20), y - h / 2) - 6.5
        d = np.minimum(d, hole)
        scratch = np.zeros((h, w), np.float32)
        for _ in range(11):
            sx, sy, a, n = rng.uniform(0, w), rng.uniform(0, h), rng.normal(0, 0.5), rng.uniform(30, 190)
            p, q = (x - sx) * np.cos(a) + (y - sy) * np.sin(a), -(x - sx) * np.sin(a) + (y - sy) * np.cos(a)
            scratch += np.exp(-(q / 0.8) ** 2) * step(np.abs(p), n / 2, n / 2 - 16) * rng.uniform(0.2, 0.7)
        relief = fine * 5 + lines * 0.8 + np.minimum(d, 5) * 1.3 - scratch * 0.9 + noise(rng, w, h, 60, 24) * 1.4
        light, shine = lit(relief, 0.8, 0.45, 0.5, 26)
        tone = 0.205 * (1 + 0.34 * lines + 0.8 * fine) * (1.18 - 0.42 * y / h)
        rgb = tone[..., None] * light[..., None] * np.array([0.93, 1.0, 1.08])
        # Revenu : paille, gorge de pigeon, bleu, au bout chauffé
        heat = np.clip((x + 20 * noise(rng, w, h, 120, 40) - (w - 150 - 26 * k)) / 150, 0, 1) * step(d, 0, 6)
        for at, col in ((0.30, (0.155, 0.110, 0.030)), (0.55, (0.120, 0.055, 0.075)), (0.86, (0.030, 0.065, 0.130))):
            rgb += (np.exp(-((heat - at) / 0.13) ** 2) * step(heat, 0.02, 0.2) * 0.62)[..., None] * np.array(col)
        rgb += (shine * 0.16 + scratch * 0.045)[..., None] * np.array([0.9, 0.97, 1.0])
        rgb += (step(d, 0.2, 1.4) * step(d, 4.6, 2.6) * (0.36 - 0.24 * y / h))[..., None] * np.array([0.88, 0.96, 1.0])
        top = k * (h + gap)
        sheet[top:top + h] = np.dstack([rgb, step(d, -0.6, 0.6) * 0.985])
    save("acier", sheet[..., :3], sheet[..., 3])


def brut(rng):
    """Grande tôle d'acier brut, limée et graissée : la règle du Banc d'épreuve."""
    w, h = 1100, 820
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    lines = brushed(rng, w, h, 110)
    age = noise(rng, w, h, 280, 90, 30)
    steel = load(PBR / "metal_plaques_rouille/albedo.jpg", w, h, "L", 0.55, (420, 60))
    fine = steel - blur(steel, 30)
    corner = np.minimum(np.minimum(x + y, (w - 1 - x) + y), np.minimum(x + (h - 1 - y), (w - 1 - x) + (h - 1 - y)))
    d = np.minimum(border(w, h) - 1, (corner - 20) * 0.707) - 0.9 * noise(rng, w, h, 40, 11)
    relief = fine * 4 + lines * 0.8 + np.minimum(d, 5) * 1.3 + age * 2
    light, shine = lit(relief, 0.8, 0.48, 0.5, 26)
    tone = 0.084 * (1 + 0.30 * lines + 0.6 * fine + 0.16 * age) * (1.16 - 0.34 * y / h)
    rgb = tone[..., None] * light[..., None] * np.array([0.93, 1.0, 1.08])
    rgb += (shine * 0.12)[..., None] * np.array([0.9, 0.97, 1.0])
    rgb += (step(d, 0.2, 1.4) * step(d, 4.6, 2.6) * (0.34 - 0.22 * y / h))[..., None] * np.array([0.88, 0.96, 1.0])
    save("brut", rgb, step(d, -0.6, 0.6) * 0.97)


def laiton(rng):
    """Platine d'instrument en laiton noirci : grain circulaire, double filet gravé, vis fendues dans les coins."""
    w, h = 1400, 1000
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    age = noise(rng, w, h, 320, 110, 36)
    lines = brushed(rng, w, h, 130)
    d = border(w, h) - 2 - 0.8 * noise(rng, w, h, 60, 16)
    cut = np.exp(-((d - 13) / 1.5) ** 2) + 0.7 * np.exp(-((d - 18.5) / 1.1) ** 2)
    head = rivets(w, h, 34, 8.5)
    slot = np.zeros((h, w), np.float32)
    for cx, cy, a in ((34, 34, 0.5), (w - 35, 34, 2.1), (34, h - 35, 1.2), (w - 35, h - 35, 0.1)):
        q = np.abs(-(x - cx) * np.sin(a) + (y - cy) * np.cos(a))
        slot = np.maximum(slot, step(q, 1.9, 0.9) * step(np.hypot(x - cx, y - cy), 8.5, 7.5))
    relief = lines * 0.7 + np.minimum(d, 4) * 1.0 - cut * 1.8 + np.minimum(head, 0.55) * 7 - slot * 2.5 + age * 2.5
    light, shine = lit(relief, 0.75, 0.48, 0.5, 24)
    tone = 0.142 * (1 + 0.24 * age + 0.26 * lines) * (1.20 - 0.40 * y / h)
    rgb = tone[..., None] * light[..., None] * np.array([1.22, 0.96, 0.62])
    rgb += (shine * (0.12 + 0.55 * (head > 0)))[..., None] * np.array([1.0, 0.86, 0.55])
    rgb += (step(d, 0.2, 1.4) * step(d, 4.4, 2.4) * (0.30 - 0.18 * y / h))[..., None] * np.array([1.0, 0.84, 0.52])
    rgb *= (1 - 0.7 * slot)[..., None]
    save("laiton", rgb, step(d, -0.6, 0.6) * 0.975)


if __name__ == "__main__":
    MAKERS = {"ardoise": ardoise, "fer": fer, "bois": bois, "etendard": etendard, "etendard_2": etendard_2, "cuivre": cuivre, "trousse": cuir, "acier": acier, "laiton": laiton, "brut": brut}
    for key in sys.argv[1:] or MAKERS:
        MAKERS[key](np.random.default_rng(1207 + len(key)))
