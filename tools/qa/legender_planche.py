"""Ajoute des légendes lisibles à une planche (bandeau des colonnes en haut, des lignes à gauche).

    python3 tools/qa/legender_planche.py planche.jpg sortie.jpg --cols "a|b|c" --rows "x|y"

Audit AAA 2026-12-09, constat 9 (planches d'animation du Fantassin).
"""
import argparse
from PIL import Image, ImageDraw, ImageFont

p = argparse.ArgumentParser()
p.add_argument("src")
p.add_argument("out")
p.add_argument("--cols", default="")
p.add_argument("--rows", default="")
a = p.parse_args()
im = Image.open(a.src).convert("RGB")
cols = [c for c in a.cols.split("|") if c] if a.cols else []
rows = [r for r in a.rows.split("|") if r] if a.rows else []
font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 22)
top = 40 if cols else 0
left = 260 if rows else 0
sheet = Image.new("RGB", (im.width + left, im.height + top), (24, 25, 30))
sheet.paste(im, (left, top))
d = ImageDraw.Draw(sheet)
for i, c in enumerate(cols):
    w = im.width / len(cols)
    d.text((left + i * w + 8, 8), c, fill=(235, 235, 235), font=font)
for i, r in enumerate(rows):
    h = im.height / len(rows)
    d.text((10, top + i * h + h / 2 - 12), r, fill=(235, 235, 235), font=font)
sheet.save(a.out, quality=85)
