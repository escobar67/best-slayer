"""Planche d'un film de filmer_ennemis.ps1 : chaque attaque (annonce, frappe), un coup reçu, la mort, vues de la caméra du jeu, recadrées.

  python planches_ennemis.py <dossier du film> <sortie.jpg> [<clip de début>:<numéro de l'occurrence> ...]
Chaque case dit le temps, le geste joué, la part d'annonce et les PV. Sans argument, chaque annonce différente est prise une fois, à la distance la plus proche de 3,5 m.
"""
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFont

W, H, COLS = 426, 240, 8
PART = float(os.environ.get("BS_PLANCHE_CADRE", 0.5))      # part de la largeur montrée, autour de l'ennemi


def struck(rows, i):
    """L'annonce qui commence à l'image i va-t-elle jusqu'à sa frappe ?"""
    after = next((r for r in rows[i:] if not r["phase"].startswith("WIND")), None)
    return after is not None and after["phase"] in ("ACTIVE", "RECOVER") and after["pv"] > 0


def moments(rows, wanted):
    starts = [i for i, r in enumerate(rows) if i == 0 or (r["geste"], r["phase"]) != (rows[i - 1]["geste"], rows[i - 1]["phase"])]
    found, seen = [], {}
    for i in starts:
        seen.setdefault((rows[i]["attaque"], rows[i]["geste"]), []).append(i)
    for (attack, clip), at in seen.items():
        if "windup" in clip and rows[at[0]]["phase"].startswith("WIND"):
            whole = [i for i in at if struck(rows, i)] or at      # une annonce coupée par la mort ne montre pas la frappe
            pick = min(whole, key=lambda i: abs(rows[i]["loin"] - 350))
            for w in wanted:
                if w.split(":")[0] == clip:
                    pick = at[int(w.split(":")[1])]
            hit = next((i for i in range(pick, len(rows)) if not rows[i]["phase"].startswith("WIND")), pick)
            n = COLS - 1
            found.append(("%s %s" % (attack, clip), sorted({pick + round(k * (hit - 1 - pick) / n) for k in range(n + 1)}), False))
            found.append(("frappe", [hit + k for k in (0, 1, 2, 4, 7, 11, 16, 22)], False))
    blow = next((i for i in starts if rows[i]["geste"] == "hit"), None)
    if blow is not None:
        found.append(("coup reçu", [blow + k for k in range(-1, COLS - 1)], False))
    dead = next((i for i, r in enumerate(rows) if r["phase"] == "DEAD" or r["pv"] <= 0), None)
    if dead is not None:
        found.append(("mort", [dead + k for k in (-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 13, 18, 26, 40, 70)], True))
    return found


def frame(rows, i, size):
    """Cadre autour du milieu entre l'ennemi et le centre de l'image (le héros) ; corps retiré : le dernier cadre connu."""
    spot = next((r["ecran"] for r in reversed(rows[:i + 1]) if r.get("ecran")), None) or [size[0] / 2, size[1] / 2]
    w, h = size[0] * PART, size[1] * PART
    x = min(max((spot[0] * 0.7 + size[0] * 0.15) - w / 2, 0), size[0] - w)
    y = min(max((spot[1] * 0.7 + size[1] * 0.15) - h / 2, 0), size[1] - h)
    return [round(v) for v in (x, y, x + w, y + h)]


def main(folder, out, *wanted):
    with open(os.path.join(folder, "journal.json"), encoding="utf-8") as handle:
        data = json.load(handle)
    rows, count = data["images"], len(os.listdir(os.path.join(folder, "images")))
    lines, petard = [], "petard" in os.path.basename(folder.rstrip("/\\"))      # son annonce en jeu est le clignotement de la mèche, pas un avancement
    for title, picks, _ in moments(rows, wanted):
        for k in range(0, len(picks), COLS):
            lines.append((title, picks[k:k + COLS]))
    sheet = Image.new("RGB", (W * COLS, (H + 16) * len(lines)), (18, 18, 20))
    pen = ImageDraw.Draw(sheet)
    pen.font = ImageFont.load_default(12)      # accents compris
    for y, (title, picks) in enumerate(lines):
        for x, i in enumerate(picks):
            if not 0 <= i < count:
                continue
            with Image.open(os.path.join(folder, "images", "%05d.png" % i)) as shot:
                sheet.paste(shot.convert("RGB").crop(frame(rows, i, shot.size)).resize((W, H), Image.LANCZOS), (x * W, y * (H + 16) + 16))
            r = rows[i] if i < len(rows) else None
            pen.text((x * W + 3, y * (H + 16) + 2), "%s %.2f s %s" % (title if x == 0 else "", i / 30, "%s %s pv %d" % (r["geste"], ("mèche allumée" if r["annonce"] > 0.5 else "mèche éteinte") if petard and r["phase"] == "WINDUP" else "%d%%" % (r["annonce"] * 100), r["pv"]) if r else "corps retiré"), fill=(235, 220, 170))
    sheet.save(out, quality=82)
    print(out, sheet.size)


if __name__ == "__main__":
    main(*sys.argv[1:])
