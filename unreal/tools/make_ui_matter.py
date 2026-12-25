"""Matières des écrans : ardoise, fer, bois, drap, cuivre. Taillées dans les textures CC0 déjà au dépôt, éclairées d'en haut à
gauche, bords usés compris. BSMenuDraw::Matter les pose en neuf morceaux : le bord garde sa taille, le milieu se coupe.

  python3 unreal/tools/make_ui_matter.py [nom …]      (demande numpy et pillow)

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


def etendard(rng):
    """Étendard pendu, gris clair : le jeu le teint à la couleur du joueur. Plis, ourlet, pointe basse, franges."""
    w, h = 480, 900
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = (x - w / 2) / (w / 2), y / h
    drape = load(HUB / "drap/albedo.jpg", w, h, "L", 0.62)
    pattern = drape / drape.mean() - 1
    weave = load(PBR / "tissu_laine_caban/albedo.jpg", w, h, "L", 0.6)
    weave = weave / weave.mean() - 1
    sway = 14 * np.sin(v * 3.1 + 0.6) * v
    fold = 0
    for k, (f, p, a) in enumerate(((2.1, 0.4, 9), (3.7, 1.9, 6), (6.3, 4.1, 2.6))):
        fold = fold + a * np.sin(np.pi * f * (u + sway / w) + p + 0.5 * np.sin(v * 2.2 + k)) * (0.35 + 0.65 * v)
    light, _ = lit(fold + pattern * 1.6 + weave * 2, 0.9, 0.35)
    half = 214 - 5 * np.sin(v * 5 + 1) - 3 * noise(rng, w, h, 120, 40)
    side = half - np.abs(x - w / 2 - sway * 0.35)
    # Bas en pointe douce, légèrement effiloché
    low = h - 34 - 86 * np.abs(u) ** 1.25 + 4 * noise(rng, w, h, 26, 6) - y
    d = np.minimum(side, low)
    hem = step(d, 13, 11) * step(d, 9, 11)
    tone = 0.62 * (1 + 0.42 * pattern + 0.30 * weave) * (1.06 - 0.42 * v)
    rgb = np.repeat((tone * light * (1 - 0.32 * hem) + 0.10 * step(d, 9, 7) * step(d, 1, 3))[..., None], 3, 2)
    save("etendard", rgb, step(d, -0.7, 0.9))


def cuivre(rng):
    """Plaque du bouton principal : cuivre brossé, bord limé clair."""
    w, h = 1120, 84
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    metal = load(PBR / "cuivre_patine/albedo.jpg", w, h, "RGB", 0.5, (120, 300))
    grey = blur(metal.mean(2), 1.2)
    lines = np.repeat(rng.random((h, w // 14 + 2)).astype(np.float32), 14, axis=1)[:h, :w]
    lines = blur(lines, 2)
    lines = lines - blur(lines, 9)
    d = border(w, h) - 1 - 0.8 * noise(rng, w, h, 28, 8)
    relief = (grey - blur(grey, 12)) * 5 + noise(rng, w, h, 40, 9) * 0.7 + np.minimum(d, 4) * 0.9
    light, shine = lit(relief, 0.8, 0.5, 0.5, 26)
    patina = step(blur(metal.mean(2), 9), 0.36, 0.22)
    base = np.array([0.55, 0.33, 0.205]) * (1 - 0.28 * patina[..., None]) * (1 + 0.55 * lines[..., None])
    rgb = base * (light * (1.12 - 0.42 * y / h))[..., None] + (shine * 0.35)[..., None] * np.array([1, 0.82, 0.62])
    save("cuivre", rgb, step(d, -0.6, 0.6))


if __name__ == "__main__":
    MAKERS = {"ardoise": ardoise, "fer": fer, "bois": bois, "etendard": etendard, "cuivre": cuivre}
    for key in sys.argv[1:] or MAKERS:
        MAKERS[key](np.random.default_rng(1207 + len(key)))
