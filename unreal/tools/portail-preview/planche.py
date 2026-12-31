"""Planche avant / après : planche.py <dossier de preview.sh> <captures> <sortie.jpg>"""
import sys

from PIL import Image, ImageDraw, ImageFont

out, shots, dest = sys.argv[1:4]
import scenes  # noqa: E402

FONT = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 26)
ROWS = [("1_cour_ouverte", (560, 90, 1520, 630), "La Cour"), ("2_radome", (0, 90, 960, 630), "Le Radôme"),
        ("3_fonderie", (0, 190, 960, 730), "La Fonderie"), ("4_faille", (330, 100, 1290, 640), "La Faille"), ("5_hub", (449, 40, 1409, 580), "Porte de l'Arène")]
board = Image.new("RGB", (1940, 556 * len(ROWS) + 380), (12, 12, 14))
draw = ImageDraw.Draw(board)


def label(x, y, text):
    draw.rectangle((x, y, x + draw.textlength(text, FONT) + 24, y + 42), fill=(12, 12, 14))
    draw.text((x + 12, y + 6), text, font=FONT, fill=(240, 236, 228))


for i, (name, box, title) in enumerate(ROWS):
    for k, path in enumerate((f"{shots}/{scenes.SCENES[name][0]}.png", f"{out}/{name}.png")):
        board.paste(Image.open(path).convert("RGB").crop(box), (k * 980, i * 556))
        label(k * 980 + 10, i * 556 + 10, title + (" : avant" if k == 0 else " : après"))
y = 556 * len(ROWS)
for k, (name, title) in enumerate((("1_cour_annonce", "1 s avant : l'éclair tombe"), ("1_cour_claque", "l'air s'ouvre"), ("1_cour_sortie", "un monstre sort"), ("1_cour_ferme", "elle se referme"))):
    board.paste(Image.open(f"{out}/{name}.png").convert("RGB").crop((760, 180, 1240, 540)), (k * 487, y + 10))
    label(k * 487 + 8, y + 18, title)
board.save(dest, quality=90)
