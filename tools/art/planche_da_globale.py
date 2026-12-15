#!/usr/bin/env python3
"""Planche de la direction artistique globale (2026-12-14, design/art/direction-artistique.md).

Assemble : palette des 3 couches, paires de lumière par arène, puis l'avant / après de la horde à La Fonderie
(captures de tools/qa/capture_da_horde.gd).
    python3 tools/art/planche_da_globale.py production/qa/evidence/da-globale-2026-12-14 <sortie.jpg>
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

W = 1920
BG = (16, 19, 26)
TXT = (226, 222, 214)
SUB = (150, 156, 166)

LAYERS = [
    ("1. Monde  ~70 %  sombre, mat, désaturé", ["#1E2633", "#3A3F4A", "#8B848A", "#2E2B2A", "#6E4A2E", "#9AA4AE"]),
    ("2. Lueurs  ~20 %  petites touches fortes, au bord", ["#E8A25A", "#D8E4F0", "#FFB366", "#7FE3DA", "#F2D29A", "#7C8CC4"]),
    ("3. Jeu  ~10 %  réservé (dangers, récompenses)", ["#E0331F", "#6CFF4F", "#FF8A1F", "#3FA8FF", "#9B4DFF", "#FFC93C"]),
]
PAIRS = [
    ("La Fonderie", "#E8A25A", "cuivre ambré", "#D8E4F0", "blanc lunaire"),
    ("Cour des Astres Morts", "#FFB366", "brasero", "#7FE3DA", "cyan pâle"),
    ("Radôme", "#F2D29A", "soleil doré", "#7C8CC4", "contre-jour froid"),
]


def font(size, bold=False):
    for name in (["DejaVuSans-Bold.ttf"] if bold else ["DejaVuSans.ttf"]):
        for base in ("/usr/share/fonts/truetype/dejavu/", ""):
            try:
                return ImageFont.truetype(base + name, size)
            except OSError:
                pass
    return ImageFont.load_default()


def hexc(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def main():
    src = Path(sys.argv[1])
    out = Path(sys.argv[2])
    avant = Image.open(src / "horde-fonderie-vue-avant.jpg").convert("RGB")
    apres = Image.open(src / "horde-fonderie-vue-apres.jpg").convert("RGB")
    ga = Image.open(src / "horde-fonderie-gros-plan-avant.jpg").convert("RGB")
    gp = Image.open(src / "horde-fonderie-gros-plan-apres.jpg").convert("RGB")
    half = W // 2 - 30
    vh = int(half * avant.height / avant.width)
    gh = int(half * ga.height / ga.width)
    H = 130 + 3 * 70 + 40 + 110 + 50 + vh + 30 + gh + 40
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)
    d.text((40, 30), "Best Slayer — direction artistique globale (proposition 2026-12-14)", fill=TXT, font=font(38, True))
    d.text((40, 82), "« Un vieux monde gothique éteint, que la magie et les machines rallument par endroits. »",
           fill=SUB, font=font(24))
    y = 130
    for label, cols in LAYERS:
        d.text((40, y + 18), label, fill=TXT, font=font(24, True))
        for i, c in enumerate(cols):
            x = 760 + i * 190
            d.rectangle([x, y, x + 170, y + 56], fill=hexc(c))
            d.text((x + 6, y + 58 - 20), c, fill=(255, 255, 255) if sum(hexc(c)) < 380 else (20, 20, 20), font=font(16))
        y += 70
    y += 20
    d.text((40, y), "Une paire chaude (vieux monde) / froide (étrange, tech) par arène :", fill=TXT, font=font(24, True))
    y += 40
    for i, (name, c1, n1, c2, n2) in enumerate(PAIRS):
        x = 40 + i * 620
        d.rectangle([x, y, x + 90, y + 50], fill=hexc(c1))
        d.rectangle([x + 95, y, x + 185, y + 50], fill=hexc(c2))
        d.text((x + 200, y), name, fill=TXT, font=font(22, True))
        d.text((x + 200, y + 27), f"{n1} / {n2}", fill=SUB, font=font(18))
    y += 90
    d.text((40, y), "AVANT : textures Tripo telles quelles", fill=TXT, font=font(26, True))
    d.text((W // 2 + 10, y), "APRÈS : matière commune « machines de la Fonderie »", fill=TXT, font=font(26, True))
    y += 45
    img.paste(avant.resize((half, vh)), (20, y))
    img.paste(apres.resize((half, vh)), (W // 2 + 10, y))
    y += vh + 30
    img.paste(ga.resize((half, gh)), (20, y))
    img.paste(gp.resize((half, gh)), (W // 2 + 10, y))
    img.save(out, quality=88)
    print(out)


if __name__ == "__main__":
    main()
