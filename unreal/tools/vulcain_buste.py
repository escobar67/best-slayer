"""Buste de Vulcain au hub : détoure la peinture source, la fond dans l'ombre et sépare sa lueur.

  python3 unreal/tools/vulcain_buste.py        (demande pillow, numpy, scipy, rembg, onnxruntime)

Lit design/art/concepts/vulcain-veilleur-source.jpg. Écrit dans unreal/BestSlayer/Data/lieux :
  vulcain.png         le buste, fond transparent, bas et côté gauche fondus
  vulcain_lueur.png   œil aveugle, corne brisée, entailles et éclat d'âme, que BSMenuHub.cpp fait respirer
  vulcain_encre.png   lavis d'encre blanc, teinté par le jeu, derrière le buste et la phrase
"""
from pathlib import Path

import numpy as np
from PIL import Image
from rembg import new_session, remove
from scipy.ndimage import gaussian_filter, label, median_filter

REPO = Path(__file__).resolve().parents[2]
SOURCE = REPO / "design/art/concepts/vulcain-veilleur-source.jpg"
OUT = REPO / "unreal/BestSlayer/Data/lieux"
CROP = (0, 20, 1328, 1640)   # coupé net en bas : le buste s'appuie sur le bord de l'écran
HEIGHT = 1000                # deux fois la taille à l'écran en 1080p
MOON = np.array([0.86, 0.93, 1.0])   # blanc lunaire : le turquoise reste au Fantassin (Q-89)
# Foyers de lumière dans la source (x, y, rayon en px)
LIGHTS = [(925, 608, 95), (1055, 255, 110), (802, 1105, 150), (530, 990, 60), (710, 438, 50), (925, 1310, 45), (790, 1515, 50), (680, 1415, 45)]


def smooth(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def save(rgb, alpha, name):
    # Réduction en alpha prémultiplié : aucun liseré gris du fond d'origine
    k = np.dstack([rgb * alpha[..., None], alpha])
    size = (round(k.shape[1] * HEIGHT / k.shape[0]), HEIGHT)
    k = np.dstack([np.asarray(Image.fromarray(k[..., i].astype(np.float32)).resize(size, Image.LANCZOS)) for i in range(4)])
    a = np.clip(k[..., 3:], 0, 1)
    out = np.dstack([np.clip(k[..., :3] / np.maximum(a, 1e-3), 0, 1), a])
    Image.fromarray((out * 255 + 0.5).astype(np.uint8), "RGBA").save(OUT / name, optimize=True)


def ink():
    """Une seule ombre, du buste à la phrase, posée sur le bord bas de l'écran et étirée à la largeur du texte."""
    w, h = 1024, 256
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    rng = np.random.default_rng(31)
    def grain(sy, sx):
        g = gaussian_filter(rng.normal(size=(h, w)), (sy, sx))
        return g / np.abs(g).max()
    wave = 0.05 * grain(16, 60) + 0.03 * grain(5, 34)
    v, u = y / h + wave, x / w + 0.4 * wave
    top = 0.02 + 0.30 * smooth(0.16, 0.42, u)          # haute derrière le buste, basse au-dessus de la phrase
    a = smooth(top, top + 0.30, v) * smooth(0.0, 0.16, u) * (1 - smooth(0.52, 0.96, u)) * (1 - 0.12 * smooth(0.2, 0.5, u))
    a *= smooth(0, 14, np.minimum(np.minimum(x, w - 1 - x), y))
    rgb = np.broadcast_to(np.array([255, 255, 255], np.uint8), (h, w, 3))
    Image.fromarray(np.dstack([rgb, (a * 255 + 0.5).astype(np.uint8)]), "RGBA").save(OUT / "vulcain_encre.png", optimize=True)


def main():
    src = Image.open(SOURCE).convert("RGB")
    rgb = np.asarray(src).astype(np.float32) / 255
    hair = np.asarray(remove(src, session=new_session("isnet-general-use"), only_mask=True)).astype(np.float32) / 255
    # Le réseau prend visage et cheveux mais perd le manteau sombre : le fond uni, relié au haut de l'image, donne le reste
    ground = np.median(rgb[:60].reshape(-1, 3), axis=0)
    side = np.median(rgb[300:900, -60:].reshape(-1, 3), axis=0)
    far = np.minimum(np.abs(rgb - ground).max(axis=2), np.abs(rgb - side).max(axis=2))
    zones, _ = label(median_filter(far, 3) < 0.075)
    behind = np.isin(zones, [z for z in np.unique(np.concatenate([zones[0], zones[:500, 0], zones[:, -1]])) if z > 0])
    body = 1 - gaussian_filter(behind.astype(np.float32), 1.1)
    alpha = np.maximum(smooth(0.35, 0.85, body), behind * smooth(0.5, 0.95, hair) * smooth(0.03, 0.12, far))
    # Halos peints sur le fond (corne brisée) : fondus, jamais découpés net ; le filet de l'œil, pris pour un poil, est ôté
    dy, dx = np.mgrid[0:rgb.shape[0], 0:rgb.shape[1]]
    air = (np.hypot(dx - 1085, dy - 215) < 130) & (hair < 0.5)
    alpha = np.where(air, alpha * smooth(0.08, 0.45, far), alpha)
    alpha = alpha * (1 - smooth(954, 966, dx) * smooth(585, 595, dy) * (1 - smooth(660, 670, dy)) * (dx < 1060))
    # Bord : on retire la part de gris du fond
    edge = (alpha > 0.02) & (alpha < 0.98)
    clean = (rgb - (1 - alpha[..., None]) * ground) / np.maximum(alpha[..., None], 0.25)
    rgb = np.where(edge[..., None], np.clip(clean, 0, 1), rgb)
    h, w = alpha.shape
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)

    near = np.zeros((h, w), np.float32)
    for cx, cy, r in LIGHTS:
        near = np.maximum(near, 1 - smooth(0.55, 1.0, np.hypot(x - cx, y - cy) / r))
    luma = rgb @ np.array([0.2126, 0.7152, 0.0722], np.float32)
    cold = near * smooth(-0.02, 0.05, rgb[..., 2] - rgb[..., 0])
    rgb = rgb * (1 - cold[..., None]) + (luma[..., None] * MOON * 1.04) * cold[..., None]

    # Le buste sort de l'ombre : le bord gauche s'éteint avant la coupe
    fade = smooth(0, 1, (x - 0.10 * np.maximum(y - 850, 0)) / (150 + 0.22 * np.maximum(y - 850, 0))) * (1 - smooth(1200, 1326, x) * smooth(900, 1200, y))
    alpha = alpha * fade
    # Lune : elle détache la corne, la tête et l'épaule du sol sombre ; les bleus de nuit gardent leur couleur à petite taille
    blue = smooth(0.02, 0.10, rgb[..., 2] - rgb[..., 0])[..., None]
    rgb = rgb ** 0.80
    grey = (rgb @ np.array([0.2126, 0.7152, 0.0722], np.float32))[..., None]
    warm = np.maximum(0.62 * smooth(0.05, 0.16, rgb[..., 0] - rgb[..., 2]), np.exp(-(np.hypot(x - 737, y - 562) / 34) ** 4))[..., None]   # l'or reste aux récompenses : œil et reflets chauds pâlissent
    rgb = grey + (rgb - grey) * (1.05 + 0.45 * blue - 1.0 * warm)
    rgb = rgb + 0.16 * (smooth(0, 1, rgb) - rgb)
    lit = np.exp(-(np.hypot(x - 802, y - 1105) / 230) ** 2)[..., None]
    core = np.exp(-(np.hypot(x - 802, y - 1090) / 78) ** 4)[..., None]   # le cristal garde ses facettes, sa lumière va sur la main et la barbe
    rgb = rgb * (1 + 0.6 * lit * (1 - core) * MOON)
    rgb = rgb * (1 - core) + core * (np.clip((luma[..., None] - 0.18) / 0.66, 0, 1) ** 1.4 * np.array([0.90, 0.95, 1.0]) + np.array([0.03, 0.05, 0.10]))
    back = np.exp(-(((x - 800) / 260) ** 2 + ((y - 1370) / 230) ** 2) ** 2)[..., None]   # le dos de la main ne vole pas la lumière au visage
    rgb = rgb * (1 - 0.24 * back)
    solid = gaussian_filter(alpha, 2)
    rim = np.clip(solid - np.roll(gaussian_filter(alpha, 7), (14, 12), (0, 1)), 0, 1) * smooth(0.5, 1.0, solid)
    rgb = np.clip(rgb + 0.70 * rim[..., None] * MOON * (0.40 + rgb), 0, 1)

    calm = 1 - 0.5 * core[..., 0]
    share = 1 + 0.9 * np.exp(-(np.hypot(x - 1055, y - 255) / 160) ** 4) - 0.45 * np.exp(-(np.hypot(x - 925, y - 608) / 120) ** 4)   # corne plus vive, œil plus calme
    glow = share * near * smooth(0.5, 0.85, luma) * smooth(-0.03, 0.04, rgb[..., 2] - rgb[..., 0]) * alpha
    halo = np.clip(calm * (0.3 * glow + 0.6 * gaussian_filter(glow, 14) + 1.7 * gaussian_filter(glow, 46)) + calm * 1.2 * gaussian_filter(glow, 95), 0, 1) * fade
    x0, y0, x1, y1 = CROP
    # Ombre douce autour de la tête et des cornes : le buste se détache du décor sans avoir l'air collé
    room = smooth(0, 90, np.minimum(np.minimum(x - x0, x1 - 1 - x), y - y0))
    dim = 0.62 * np.clip(1.25 * gaussian_filter(alpha, 34), 0, 1) * room * (1 - alpha)
    full = alpha + dim
    rgb = (rgb * alpha[..., None] + np.array([0.027, 0.043, 0.078]) * dim[..., None]) / np.maximum(full, 1e-3)[..., None]
    save(rgb[y0:y1, x0:x1], full[y0:y1, x0:x1], "vulcain.png")
    save(np.broadcast_to(MOON, rgb.shape).astype(np.float32)[y0:y1, x0:x1], 0.85 * halo[y0:y1, x0:x1], "vulcain_lueur.png")
    ink()


if __name__ == "__main__":
    main()
