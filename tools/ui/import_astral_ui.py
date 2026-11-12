"""Prépare les visuels d'interface « Cour des Astres Morts » à partir des originaux de design/art/PNG.

Recadre sur la partie visible, réduit à la taille utile en jeu et écrit dans assets/ui/astral/.
    python3 tools/ui/import_astral_ui.py
"""
import os
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "design", "art", "PNG")
OUT = os.path.join(ROOT, "assets", "ui", "astral")


def crop_visible(im, threshold=40, pad=6):
    a = np.asarray(im)[..., 3]
    box = Image.fromarray(((a > threshold) * 255).astype("uint8")).getbbox()
    box = (max(box[0] - pad, 0), max(box[1] - pad, 0), min(box[2] + pad, im.width), min(box[3] + pad, im.height))
    return im.crop(box)


def sprite(name, out, width=None, height=None):
    im = crop_visible(Image.open(os.path.join(SRC, name + ".png")).convert("RGBA"))
    if width:
        size = (width, round(im.height * width / im.width))
    else:
        size = (round(im.width * height / im.height), height)
    im = im.resize(size, Image.LANCZOS)
    im.save(os.path.join(OUT, out + ".png"))
    print(out, im.size)


def background(name, out):
    im = Image.open(os.path.join(SRC, name + ".png")).convert("RGB").resize((1920, 1080), Image.LANCZOS)
    im.save(os.path.join(OUT, out + ".jpg"), quality=88)
    print(out, im.size)


def main():
    os.makedirs(OUT, exist_ok=True)
    sprite("bouton_normal", "btn_normal", height=64)
    sprite("bouton_survol", "btn_hover", height=64)
    sprite("bouton_appuye", "btn_pressed", height=64)
    sprite("panneau_interface", "panel", width=720)
    sprite("panneau_pause_options", "panel_tall", width=480)
    sprite("carte_augment", "card", width=400)
    sprite("titre_best_slayer", "title", width=1000)
    sprite("icone_amelioration", "icon_upgrade", height=128)
    sprite("ressource_or", "res_or", height=96)
    sprite("ressource_ferrite", "res_ferrite", height=96)
    sprite("ressource_os", "res_os", height=96)
    for name in ["accueil", "defaite", "victoire", "forge", "selection_augments", "selection_heros"]:
        background("fond_" + name, "bg_" + name)
    background("hub_concept", "bg_hub")


if __name__ == "__main__":
    main()
