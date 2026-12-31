"""Planches tirées des deux prises de filmer_heros.ps1 : en haut les gestes des packs, en bas ceux du modèle, même instant.

python unreal/tools/heros/planches_jeu.py <dossier des prises> <dossier de sortie>
"""
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFont

COLS, W, H = 8, 300, 240
BOX = (150, 170, 790, 682)          # le héros à l'épaule, dans l'image 1280 x 720
# planche, moment, premier instant (s), nombre d'images, pas (1 = 30 images/s)
SHEETS = [("combo", "combo", 0.13, 32, 1), ("course-arret", [("course", 0.0), ("arrêt", 0.1)], 0, 16, 2), ("charge", "charge", 1.67, 16, 1),
          ("coup-montant", "coup montant", 0.4, 16, 1), ("dash-attaque", "attaque après dash", 0.03, 16, 1), ("plongee", "plongée", 0.4, 16, 1),
          ("ultime", "ultime", 0.1, 24, 1), ("touche-mort", [("touché lourd", 0.07), ("mort", 0.1)], 0, 16, 3)]
LATE = ("touché lourd", "mort")       # tirés des prises « -fin » (-Moments), cadre plus large : le corps tombe loin
LATE_BOX = (100, 100, 875, 720)


def main(source, target):
    font = ImageFont.truetype("arial.ttf", 15)
    takes = {}
    for take in ("pack", "modele", "pack-fin", "modele-fin"):
        with open(os.path.join(source, take, "journal.json"), encoding="utf-8") as handle:
            takes[take] = json.load(handle)["images"]
    for name, moment, start, count, step in SHEETS:
        parts = moment if isinstance(moment, list) else [(moment, start)]
        rows = [(m, s, k) for m, s in parts for k in range(0, count, COLS)]
        sheet = Image.new("RGB", (COLS * W, len(rows) * 2 * H))
        for r, (m, s, k) in enumerate(rows):
            for t, take in enumerate(("pack", "modele")):
                shots = take + ("-fin" if m in LATE else "")
                log = takes[shots]
                first = next(i for i, row in enumerate(log) if row["moment"] == m and row["t"] >= s - 0.01)
                for c in range(COLS):
                    i = min(first + (k + c) * step, len(log) - 1)
                    with Image.open(os.path.join(source, shots, "images", "%05d.png" % i)) as shot:
                        cell = shot.convert("RGB").crop(LATE_BOX if m in LATE else BOX).resize((W, H), Image.LANCZOS)
                    draw = ImageDraw.Draw(cell)
                    draw.rectangle((0, 0, W, 18), fill=(20, 60, 50) if take == "pack" else (70, 45, 20))
                    draw.text((4, 1), "%s  %.2f s  %s" % ("PACK" if take == "pack" else "ANCIEN", log[i]["t"], log[i]["geste"].split("__")[-1]), font=font, fill="white")
                    sheet.paste(cell, (c * W, (2 * r + t) * H))
        path = os.path.join(target, "jeu-%s.jpg" % name)
        for quality in range(88, 30, -6):
            sheet.save(path, quality=quality)
            if os.path.getsize(path) < 590000:
                break
        print(path, os.path.getsize(path) // 1000, "Ko, qualité", quality)


main(*sys.argv[1:3])
