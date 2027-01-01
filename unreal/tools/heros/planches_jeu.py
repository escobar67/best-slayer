"""Planches tirées des deux prises de filmer_heros.ps1 : en haut les gestes des packs, en bas ceux du modèle, même instant.

python unreal/tools/heros/planches_jeu.py <dossier des prises> <dossier de sortie>
python unreal/tools/heros/planches_jeu.py <dossier des prises> <dossier de sortie> <prise> <préfixe>     une seule prise, images consécutives
python unreal/tools/heros/planches_jeu.py <dossier des prises> <dossier de sortie> <prise> <préfixe> courte     prise courte d'un autre héros, serrée sur lui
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


# planche d'une seule prise : [(moment, premier instant, nombre d'images, pas)], cadre
WIDE = (60, 0, 1220, 720)
SINGLE = [("attente", [("attente", 0.0, 16, 3)], BOX), ("saut", [("saut", 0.07, 32, 1)], BOX), ("lancer", [("lancer", 0.07, 24, 1)], BOX), ("dash", [("dash", 0.03, 16, 1)], BOX), ("course-arret", [("course", 0.4, 16, 2), ("arrêt", 0.0, 16, 1)], BOX), ("combo", [("combo", 0.13, 32, 1)], BOX), ("coup-montant", [("coup montant", 0.4, 32, 1)], BOX),
          ("charge", [("charge", 1.67, 24, 1)], BOX), ("dash-attaque", [("attaque après dash", 0.03, 24, 1)], BOX), ("vrille", [("vrille", 0.9, 32, 1)], WIDE),
          ("plongee", [("plongée", 0.4, 24, 1)], WIDE), ("ultime", [("ultime dégagé", 0.1, 32, 1)], WIDE),
          ("touche-mort", [("touché lourd", 0.07, 16, 1), ("mort", 0.07, 24, 2)], LATE_BOX), ("touche", [("touché léger", 0.07, 16, 1)], BOX)]


# gros plan : planche -> (moment, premier instant, nombre d'images, cadre), cases de 450 x 300
CLOSE = {"plongee": ("plongée", 0.4, 30, (200, 170, 830, 590)), "vrille": ("vrille", 1.07, 30, (230, 170, 830, 570)), "ultime": ("ultime dégagé", 0.1, 42, (190, 110, 850, 550))}


def single(source, target, take, prefix):
    font = ImageFont.truetype("arial.ttf", 15)
    with open(os.path.join(source, take, "journal.json"), encoding="utf-8") as handle:
        log = json.load(handle)["images"]
    for name, parts, box in SINGLE:
        cols, wide = COLS, W
        if name in CLOSE:
            moment, start, count, box = CLOSE[name]
            parts, cols, wide = [(moment, start, count, 1)], 6, 450
        picks = []          # une planche dont un moment manque dans la prise n'est pas refaite
        if not all(any(row["moment"] == part[0] for row in log) for part in parts):
            continue
        for moment, start, count, step in parts:
            here = [i for i, row in enumerate(log) if row["moment"] == moment and row["t"] >= start - 0.01]
            picks += [here[min(k * step, len(here) - 1)] for k in range(count)] if here else []
        if not picks:
            continue
        high = wide * (box[3] - box[1]) // (box[2] - box[0])
        sheet = Image.new("RGB", (cols * wide, -(-len(picks) // cols) * high))
        for n, i in enumerate(picks):
            with Image.open(os.path.join(source, take, "images", "%05d.png" % i)) as shot:
                cell = shot.convert("RGB").crop(box).resize((wide, high), Image.LANCZOS)
            draw = ImageDraw.Draw(cell)
            draw.rectangle((0, 0, wide, 18), fill=(20, 60, 50))
            draw.text((4, 1), "%s  %.2f s  %s" % (log[i]["moment"], log[i]["t"], log[i]["geste"].split("__")[-1]), font=font, fill="white")
            sheet.paste(cell, (n % cols * wide, n // cols * high))
        path = os.path.join(target, "%s-%s.jpg" % (prefix, name))
        for quality in range(88, 30, -6):
            sheet.save(path, quality=quality)
            if os.path.getsize(path) < (950000 if name in CLOSE else 590000):
                break
        print(path, os.path.getsize(path) // 1000, "Ko, qualité", quality)


# prise courte (filmer_heros.py > COURTE) : une ligne de 8 images par suite, partie du geste nommé quand il y en a un
TIGHT = (290, 190, 750, 604)
FALL = (300, 0, 1100, 720)       # mort : la caméra recule et le corps roule, cadre large
SHORT = [("attente", [("attente", None, 0, 16, 4)]), ("attente-vol", [("attente", None, 0, 8, 7), ("course", None, 0.1, 16, 3), ("arrêt", None, 0.1, 8, 3)]), ("combo", [("combo", "kit__combo_1", 0, 32, 1)]),
         ("charge", [("charge", None, 0.37, 8, 5), ("charge", "kit__charge_release", -0.1, 24, 1)]),
         ("competence-dash", [("compétence", None, 0.1, 16, 1), ("dash", None, 0.07, 16, 2), ("attaque après dash", None, 0.07, 24, 1)]),
         ("saut-plongee", [("saut", None, 0.1, 16, 3), ("plongée", None, 0.4, 24, 1)]), ("ultime", [("ultime dégagé", None, 0.1, 40, 1)]),
         ("touche-mort", [("touché léger", None, 0.07, 16, 1), ("touché lourd", None, 0.07, 16, 1), ("mort", None, 0.03, 16, 4)])]


def short(source, target, take, prefix):
    font = ImageFont.truetype("arial.ttf", 13)
    with open(os.path.join(source, take, "journal.json"), encoding="utf-8") as handle:
        log = json.load(handle)["images"]
    wide, high = 230, 207
    for name, rows in SHORT:
        picks = []
        for moment, clip, start, count, step in rows:
            here = [i for i, row in enumerate(log) if row["moment"] == moment]
            if not here:
                continue
            first = next((i for i in here if clip and log[i]["geste"] == clip), here[0])
            first = max(min(first + int(round(start * 30)), here[-1]), here[0])
            picks += [min(first + k * step, here[-1]) for k in range(count)]
        if not picks:
            continue
        sheet = Image.new("RGB", (COLS * wide, -(-len(picks) // COLS) * high))
        for n, i in enumerate(picks):
            with Image.open(os.path.join(source, take, "images", "%05d.png" % i)) as shot:
                cell = shot.convert("RGB").crop(FALL if log[i]["moment"] == "mort" else TIGHT).resize((wide, high), Image.LANCZOS)
            draw = ImageDraw.Draw(cell)
            draw.rectangle((0, 0, wide, 15), fill=(20, 60, 50))
            draw.text((3, 0), "%s %.2f  %s" % (log[i]["moment"], log[i]["t"], log[i]["geste"].split("__")[-1]), font=font, fill="white")
            sheet.paste(cell, (n % COLS * wide, n // COLS * high))
        path = os.path.join(target, "%s-%s.jpg" % (prefix, name))
        sheet.save(path, quality=85)
        print(path, os.path.getsize(path) // 1000, "Ko")


def scenes(source, target, take, prefix, *wanted):
    """Image entière du jeu, 6 par ligne : « moment:début:nombre:pas » par planche."""
    font = ImageFont.truetype("arial.ttf", 15)
    with open(os.path.join(source, take, "journal.json"), encoding="utf-8") as handle:
        log = json.load(handle)["images"]
    for want in wanted:
        moment, start, count, step = want.split(":")
        here = [i for i, row in enumerate(log) if row["moment"] == moment and row["t"] >= float(start) - 0.01]
        picks = here[:: int(step)][: int(count)]
        sheet = Image.new("RGB", (6 * 450, -(-len(picks) // 6) * 253))
        for n, i in enumerate(picks):
            with Image.open(os.path.join(source, take, "images", "%05d.png" % i)) as shot:
                cell = shot.convert("RGB").resize((450, 253), Image.LANCZOS)
            draw = ImageDraw.Draw(cell)
            draw.rectangle((0, 0, 450, 18), fill=(20, 60, 50))
            draw.text((4, 1), "%s  %.2f s  %s" % (moment, log[i]["t"], str(log[i]["geste"]).split("__")[-1]), font=font, fill="white")
            sheet.paste(cell, (n % 6 * 450, n // 6 * 253))
        name = moment.translate(str.maketrans("éèêà ", "eeea-"))
        sheet.save(os.path.join(target, "%s-%s.jpg" % (prefix, name)), quality=82)


if len(sys.argv) > 5 and ":" in sys.argv[5]:
    scenes(*sys.argv[1:])
else:
    short(*sys.argv[1:5]) if len(sys.argv) > 5 else single(*sys.argv[1:5]) if len(sys.argv) > 3 else main(*sys.argv[1:3])
