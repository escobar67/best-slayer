#!/usr/bin/env python3
"""Vignettes illustrées des cartes pour l'écran de préparation (audit visuel du 2026-12-03, axe 8).

Recadre les illustrations validées du dépôt (design/art/PNG, design/art/concepts, assets/ui/astral) et leur applique un
étalonnage commun « Cour des Astres Morts » : saturation un peu baissée, ombres tirées vers le bleu nuit, vignette, fondu
sombre en bas pour le nom de la carte. Aucune IA : simple traitement d'image (Pillow).

Usage : python3 tools/art/gen_map_art.py   (écrit assets/ui/maps/<carte>.jpg, 960×400)
"""
from pathlib import Path
from PIL import Image, ImageEnhance, ImageChops, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "assets/ui/maps"
W, H = 960, 400
# carte -> (source, boîte de recadrage en fraction de l'image : gauche, haut, droite, bas)
SOURCES = {
    "cour": ("assets/ui/astral/bg_selection_heros.jpg", (0.20, 0.06, 0.80, 0.50)),
    "cour_jour": ("design/art/concepts/ambiance_jour_v1.png", (0.545, 0.60, 0.92, 0.875)),
    "radome": ("design/art/PNG/arene_radome_12_jour.png", (0.10, 0.14, 0.67, 0.555)),
    "fonderie": ("moodboard/arene-industrielle.png", (0.0, 0.0, 1.0, 0.70)),
    "defaut": ("assets/ui/astral/bg_accueil.jpg", (0.25, 0.04, 0.95, 0.56)),
}
NIGHT = (11, 18, 32)


def grade(img: Image.Image) -> Image.Image:
    img = img.convert("RGB")
    img = ImageEnhance.Color(img).enhance(0.82)
    img = ImageEnhance.Contrast(img).enhance(1.06)
    # ombres tirées vers le bleu nuit (écran sur une couche sombre teintée, pondéré par l'obscurité)
    lum = img.convert("L")
    dark = lum.point(lambda v: int(max(0, 150 - v) * 1.1))
    tint = Image.new("RGB", img.size, NIGHT)
    img = Image.composite(ImageChops.screen(img, tint), img, dark)
    # vignette ovale
    mask = Image.new("L", img.size, 0)
    d = ImageDraw.Draw(mask)
    d.ellipse((-W * 0.15, -H * 0.35, W * 1.15, H * 1.25), fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(70))
    img = Image.composite(img, Image.new("RGB", img.size, (4, 6, 10)), mask.point(lambda v: int(90 + v * 165 / 255)))
    # fondu sombre en bas (nom et description de la carte par-dessus)
    fade = Image.new("L", img.size, 0)
    fd = ImageDraw.Draw(fade)
    for y in range(H):
        t = max(0.0, (y - H * 0.40) / (H * 0.60))
        fd.line([(0, y), (W, y)], fill=int(240 * t ** 1.2))
    # voile à gauche, sous le texte (les cartes de jour sont claires)
    side = Image.new("L", img.size, 0)
    sd = ImageDraw.Draw(side)
    for x in range(W):
        k = max(0.0, 1.0 - x / (W * 0.62)) ** 1.5
        for y in range(0, H, 2):
            sd.line([(x, y), (x, y + 1)], fill=int(130 * k * (0.35 + 0.65 * y / H)))
    side = side.filter(ImageFilter.GaussianBlur(6))
    fade = ImageChops.lighter(fade, side)
    return Image.composite(Image.new("RGB", img.size, (5, 8, 13)), img, fade)


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    for name, (src, box) in SOURCES.items():
        im = Image.open(ROOT / src)
        w, h = im.size
        crop = im.crop((int(box[0] * w), int(box[1] * h), int(box[2] * w), int(box[3] * h)))
        crop = crop.resize((W, H), Image.LANCZOS)
        grade(crop).save(OUT / f"{name}.jpg", quality=88)
        print(name, crop.size, "<-", src)


if __name__ == "__main__":
    main()
