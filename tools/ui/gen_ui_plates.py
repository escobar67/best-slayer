"""Génère les plaques de métal peint de l'interface (art bible §3 et §7).

Rectangles aux coins coupés à 45°, peinture usée avec éclats de rouille sur les bords, rivets dans les coins.
Sorties : assets/ui/theme/*.png (utilisées en 9-patch étiré par src/ui/ui_theme.gd : les rivets restent dans les coins,
le grain étiré donne un aspect de métal brossé).

    python3 tools/ui/gen_ui_plates.py
"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "assets", "ui", "theme")
SS = 4  # suréchantillonnage pour des diagonales nettes

RUST = np.array([140, 90, 60], float)
BARE = np.array([120, 130, 140], float)
ORANGE = np.array([255, 138, 31], float)


def chamfer_poly(w, h, c, inset=0.0):
    i = inset
    return [(c + i, i), (w - c - i, i), (w - i, c + i), (w - i, h - c - i), (w - c - i, h - i),
            (c + i, h - i), (i, h - c - i), (i, c + i)]


def mask(w, h, c, inset=0.0):
    img = Image.new("L", (w * SS, h * SS), 0)
    ImageDraw.Draw(img).polygon([(x * SS, y * SS) for x, y in chamfer_poly(w, h, c, inset)], fill=255)
    return np.asarray(img.resize((w, h), Image.LANCZOS), float) / 255.0


def noise(w, h, scale, rng):
    small = rng.random((max(h // scale, 2), max(w // scale, 2)))
    return np.asarray(Image.fromarray((small * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC), float) / 255.0


def plate(w, h, c, base, alpha=0.92, seed=1, wear=1.0, rivets=True, pressed=False, rim=None, grain=7.0):
    rng = np.random.default_rng(seed)
    outer = mask(w, h, c)
    inner = mask(w, h, c, 2.0)
    y = np.linspace(0.0, 1.0, h)[:, None] * np.ones((1, w))
    shade = (-0.10 + 0.16 * y) if pressed else (0.10 - 0.16 * y)
    col = np.ones((h, w, 3)) * np.array(base, float)
    col *= (1.0 + shade)[..., None]
    # Grain de peinture et taches larges de peinture usée
    col += (rng.normal(0.0, grain, (h, w)) + (noise(w, h, 9, rng) - 0.5) * 18.0)[..., None]
    # Usure des bords : la peinture saute, rouille et métal nu apparaissent
    edge = inner - mask(w, h, c, 7.0)
    chips = noise(w, h, 3, rng)
    spots = (chips > 1.0 - 0.38 * wear) * edge
    rustmix = noise(w, h, 5, rng)[..., None]
    wear_col = RUST * rustmix + BARE * (1.0 - rustmix)
    col = col * (1.0 - spots[..., None] * 0.85) + wear_col * (spots[..., None] * 0.85)
    # Quelques rayures fines
    sc = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(sc)
    for _ in range(int(3 * wear)):
        x0, y0 = rng.uniform(c, w - c), rng.uniform(c * 0.6, h - c * 0.6)
        ln = rng.uniform(6, 18)
        d.line([(x0, y0), (x0 + ln, y0 + rng.uniform(-3, 3))], fill=int(rng.uniform(40, 90)), width=1)
    col += (np.asarray(sc, float) / 255.0)[..., None] * 60.0
    # Biseau : arête haute claire, arête basse sombre (inversé si enfoncé)
    top = np.clip(mask(w, h, c, 2.0) - mask(w, h, c, 4.0), 0, 1) * (y < 0.5)
    bot = np.clip(mask(w, h, c, 2.0) - mask(w, h, c, 4.0), 0, 1) * (y >= 0.5)
    hi, lo = (bot, top) if pressed else (top, bot)
    col += hi[..., None] * 38.0
    col -= lo[..., None] * 30.0
    # Liseré extérieur sombre
    border = outer - inner
    col = col * (1.0 - border[..., None]) + np.array([14, 16, 19], float) * border[..., None]
    if rim is not None:
        ring = np.clip(mask(w, h, c, 2.0) - mask(w, h, c, 3.6), 0, 1)
        col = col * (1.0 - ring[..., None]) + np.array(rim, float) * ring[..., None]
    rgba = np.zeros((h, w, 4))
    rgba[..., :3] = np.clip(col, 0, 255)
    rgba[..., 3] = outer * 255.0 * alpha
    img = Image.fromarray(rgba.astype(np.uint8), "RGBA")
    if rivets:
        d = ImageDraw.Draw(img)
        r = max(1.6, c * 0.18)
        m = c * 0.55 + 4
        for px, py in [(m, m), (w - m, m), (m, h - m), (w - m, h - m)]:
            d.ellipse([px - r, py - r, px + r, py + r], fill=(62, 68, 76, 255), outline=(10, 12, 14, 255))
            d.point((px - r * 0.35, py - r * 0.35), fill=(170, 176, 184, 255))
    return img


def outline(w, h, c, color, width=2.5):
    o = mask(w, h, c) - mask(w, h, c, width)
    rgba = np.zeros((h, w, 4))
    rgba[..., :3] = color
    rgba[..., 3] = np.clip(o, 0, 1) * 255.0
    return Image.fromarray(rgba.astype(np.uint8), "RGBA")


def main():
    os.makedirs(OUT, exist_ok=True)
    out = {
        "btn_normal": plate(320, 64, 12, (43, 50, 58), seed=11),
        "btn_hover": plate(320, 64, 12, (55, 63, 73), seed=11, rim=ORANGE),
        "btn_pressed": plate(320, 64, 12, (30, 35, 41), seed=11, pressed=True, rim=(200, 110, 30)),
        "btn_disabled": plate(320, 64, 12, (36, 39, 43), alpha=0.6, seed=11, wear=0.4),
        "btn_focus": outline(320, 64, 12, ORANGE),
        "panel": plate(480, 320, 18, (27, 32, 38), alpha=0.9, seed=23, wear=1.3),
        "card": plate(270, 340, 18, (24, 28, 34), alpha=0.96, seed=61, wear=1.0),
        "card_hover": plate(270, 340, 18, (38, 44, 52), alpha=0.98, seed=61, wear=1.0),
        "card_frame": outline(270, 340, 18, (255, 255, 255), width=4.0),
        "plate_small": plate(160, 64, 8, (30, 35, 41), alpha=0.82, seed=31, wear=0.8, rivets=False),
        "bar_bg": plate(160, 24, 6, (14, 16, 19), alpha=0.9, seed=41, wear=0.3, rivets=False, pressed=True, grain=3.0),
        "bar_fill": plate(160, 24, 6, (225, 225, 225), alpha=1.0, seed=43, wear=0.0, rivets=False, grain=4.0),
        "field": plate(320, 40, 6, (16, 19, 23), alpha=0.95, seed=51, wear=0.2, rivets=False, pressed=True, grain=3.0),
    }
    for name, img in out.items():
        img.save(os.path.join(OUT, name + ".png"))
        print(name, img.size)


if __name__ == "__main__":
    main()
