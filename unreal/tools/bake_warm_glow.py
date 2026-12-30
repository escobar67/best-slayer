"""Cuisson des « détails chauds » (enemies.json > materials > <id> > warm_glow) en texture d'émission, pour Unreal.

Dans Godot, painted_look.gd > apply_warm_glow calcule au lancement un masque sur la texture de couleur (laiton ambre du
Tank, veines de lave du Fissureur) et l'allume en émission. Unreal n'a pas ce calcul : le masque est cuit ici, une fois,
avec la même règle (warm_mask : poids = teinte dans [hue_min, hue_max] adoucie par hue_soft × saturation au-dessus de
saturation_min × valeur au-dessus de value_min, couleur × poids). glb_add_relief.py l'ajoute au GLB préparé
(emissiveTexture, force = energy). Écart voulu : 1024 px au lieu de 256 (Godot réduit pour le temps de calcul en jeu ;
sur un atlas Tripo à petits îlots, 256 px bave d'un îlot à l'autre).

    python3 unreal/tools/bake_warm_glow.py          (tous les modèles de models.json qui ont un warm_glow)
    python3 unreal/tools/bake_warm_glow.py fissureur
Sortie : unreal/tools/relief/<id>_warm.png (commitée). Python 3 + Pillow + numpy.
"""
import json
import os
import sys

import numpy as np
from PIL import Image

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(TOOLS, "..", ".."))
OUT = os.path.join(TOOLS, "relief")
SIZE = 1024


def hsv(rgb):
    """Teinte, saturation, valeur (Color.h / .s / .v de Godot) d'un tableau (..., 3) dans [0, 1]."""
    mx = rgb.max(-1)
    mn = rgb.min(-1)
    delta = mx - mn
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    safe = np.where(delta > 0, delta, 1.0)
    h = np.where(mx == r, ((g - b) / safe) % 6.0, np.where(mx == g, (b - r) / safe + 2.0, (r - g) / safe + 4.0)) / 6.0
    h = np.where(delta > 0, h, 0.0)
    s = np.where(mx > 0, delta / np.where(mx > 0, mx, 1.0), 0.0)
    return h, s, mx


def warm_mask(rgb, cfg):
    """painted_look.gd > warm_mask, sur un tableau (H, W, 3) sRGB dans [0, 1] ; renvoie (H, W, 3) dans [0, 1]."""
    hex_color = str(cfg.get("color", "#D9902E")).lstrip("#")
    color = np.array([int(hex_color[i:i + 2], 16) / 255.0 for i in (0, 2, 4)])
    h0 = float(cfg.get("hue_min", 0.09))
    h1 = float(cfg.get("hue_max", 0.17))
    soft = max(float(cfg.get("hue_soft", 0.02)), 0.001)
    s0 = float(cfg.get("saturation_min", 0.35))
    v0 = float(cfg.get("value_min", 0.3))
    h, s, v = hsv(rgb)
    w = np.clip((h - h0 + soft) / soft, 0, 1) * np.clip((h1 + soft - h) / soft, 0, 1)
    w = w * np.clip((s - s0) / 0.15, 0, 1) * np.clip((v - v0) / 0.15, 0, 1)
    return w[..., None] * color


def base_texture(model):
    """Texture de couleur du modèle dans le jeu (assets/models/<dossier>/<nom>_*base*)."""
    folder, name = os.path.split(model["path"])
    directory = os.path.join(ROOT, "assets", "models", folder)
    for entry in sorted(os.listdir(directory)):
        low = entry.lower()
        if low.startswith(name.lower() + "_") and ("base" in low or "albedo" in low) and not low.endswith(".import"):
            return os.path.join(directory, entry)
    raise SystemExit("texture de couleur introuvable pour " + model["id"])


def bake(model, cfg):
    img = Image.open(base_texture(model)).convert("RGB").resize((SIZE, SIZE), Image.BILINEAR)
    mask = warm_mask(np.asarray(img, dtype=np.float64) / 255.0, cfg)
    out = os.path.join(OUT, model["id"] + "_warm.png")
    Image.fromarray(np.round(mask * 255).astype(np.uint8), "RGB").save(out, optimize=True)
    lit = float((mask.max(-1) > 0.02).mean())
    print("{} : {} ({:.1%} des texels allumés)".format(model["id"], out, lit))
    return lit


def main(ids):
    models = json.load(open(os.path.join(TOOLS, "models.json"), encoding="utf-8"))["models"]
    mats = json.load(open(os.path.join(ROOT, "assets", "data", "enemies.json"), encoding="utf-8")).get("materials", {})
    for model in models:
        cfg = (mats.get(model["id"]) or {}).get("warm_glow")
        if cfg and model.get("source") != "unreal_props" and (not ids or model["id"] in ids):   # refait pour Unreal : ses lueurs sont modelées
            bake(model, cfg)


if __name__ == "__main__":
    main(sys.argv[1:])
