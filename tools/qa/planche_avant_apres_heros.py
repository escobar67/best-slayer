"""Planche avant / après des 4 héros depuis la caméra de jeu (audit AAA du 2026-12-09, constat 5).

Recadre chaque capture de tools/qa/capture_direction_heros.gd autour du héros (boîte de sa silhouette, masques M/B)
et les range en grille : une ligne par héros, colonnes « dos avant, dos après, trois quarts avant, trois quarts après ».

    python3 tools/qa/planche_avant_apres_heros.py <dossier des captures> <suffixe avant> <suffixe après> <sortie.jpg>
"""
import sys
import pathlib
import numpy as np
from scipy import ndimage
from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[2]
HEROES = ["fantassin", "breche", "severe", "demain_9"]
POSES = ["dos", "trois-quarts"]
TILE = (360, 420)
MARGIN = 40


def box(masks, name):
    m = np.asarray(Image.open(masks / f"{name}-M.png").convert("RGB")).astype(np.float32)
    b = np.asarray(Image.open(masks / f"{name}-B.png").convert("RGB")).astype(np.float32)
    sil = np.abs(m - b).sum(axis=2) > 76   # magenta contre rendu normal : le héros seul, sans son ombre
    lab, n = ndimage.label(ndimage.binary_opening(sil, iterations=1))
    biggest = 1 + int(np.argmax(ndimage.sum(sil, lab, range(1, n + 1))))
    ys, xs = np.nonzero(lab == biggest)
    cx, cy = (xs.min() + xs.max()) / 2, (ys.min() + ys.max()) / 2
    half = max(xs.max() - xs.min(), (ys.max() - ys.min()) * TILE[0] / TILE[1]) / 2 + MARGIN
    hh = half * TILE[1] / TILE[0]
    return (int(cx - half), int(cy - hh), int(cx + half), int(cy + hh))


def main():
    folder, before, after, out = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4]
    masks = folder / "masques"
    head = 50
    sheet = Image.new("RGB", (TILE[0] * 4, head + TILE[1] * len(HEROES)), (12, 14, 20))
    d = ImageDraw.Draw(sheet)
    f = ImageFont.truetype(str(ROOT / "assets/ui/fonts/Inter-Variable.ttf"), 22)
    for c, label in enumerate(["dos — avant", "dos — après", "trois quarts — avant", "trois quarts — après"]):
        d.text((c * TILE[0] + 12, 12), label, font=f, fill=(225, 220, 210))
    for r, hero in enumerate(HEROES):
        for p, pose in enumerate(POSES):
            # même cadrage pour l'avant et l'après : celui de l'après
            b = box(masks, f"{hero}-{pose}-{after}")
            for k, suffix in enumerate([before, after]):
                im = Image.open(folder / f"{hero}-{pose}-{suffix}.jpg").convert("RGB").crop(b).resize(TILE, Image.LANCZOS)
                sheet.paste(im, ((p * 2 + k) * TILE[0], head + r * TILE[1]))
        d.text((12, head + r * TILE[1] + TILE[1] - 34), hero, font=f, fill=(225, 220, 210))
    sheet.save(out, quality=88)


if __name__ == "__main__":
    main()
