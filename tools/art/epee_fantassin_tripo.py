"""Épée du Fantassin générée par Tripo (2026-12-07, envoyée par Juan David) : textures de jeu.

Source non retouchée : `assets/models/weapons/source/wpn_epee_fantassin_tripo_raw.glb` (1 maillage, 9 662 tris,
1 matériau, couleur de base JPEG 4096 seule, pas d'émission ni de métal ; hauteur 1, pointe en y = 0).
Sorties (2048, `assets/models/weapons/`) :
- `wpn_epee_fantassin_tripo_albedo.webp` : couleur de base ;
- `wpn_epee_fantassin_tripo_emission.webp` : lueur cyan, veines de la lame à 100 %, plages cyan à `--plage` ;
- `wpn_epee_fantassin_tripo_orm.webp` : G = rugosité, B = métal (or et acier métalliques, cuir mat, lame cristal).
Le maillage (pointe vers +Y, poignée à l'origine) et le matériau se font ensuite dans Godot :
`tools/art/epee_fantassin_tripo.gd`. Procédure : design/art/pipeline-tripo.md.

Usage : python3 tools/art/epee_fantassin_tripo.py [--size 2048] [--plage 0.12]   (numpy, Pillow)
"""
import argparse
import io
import json
import os
import struct
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from patch_fantassin_tripo_glb import _smooth, cyan_mask  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "assets/models/weapons/source/wpn_epee_fantassin_tripo_raw.glb")
OUT = os.path.join(ROOT, "assets/models/weapons/wpn_epee_fantassin_tripo_%s.webp")


def base_color(path: str) -> Image.Image:
    data = open(path, "rb").read()
    jlen = struct.unpack("<I", data[12:16])[0]
    gltf = json.loads(data[20:20 + jlen])
    b0 = 20 + jlen
    blen = struct.unpack("<I", data[b0:b0 + 4])[0]
    binary = data[b0 + 8:b0 + 8 + blen]
    view = gltf["bufferViews"][gltf["images"][0]["bufferView"]]
    start = view.get("byteOffset", 0)
    return Image.open(io.BytesIO(binary[start:start + view["byteLength"]])).convert("RGB")


def emission_map(base: Image.Image, size: int, plage: float) -> Image.Image:
    """Lueur de la lame : teinte cyan (bleu et vert nettement au-dessus du rouge, saturation même faible, car les
    veines peintes tirent vers le blanc), intensité suivant la clarté du texel : veines claires à 100 %, corps de la
    lame à `plage`. Garde, poignée et pommeau (or, acier, cuir) restent éteints."""
    im = np.asarray(base.resize((size, size), Image.LANCZOS)).astype(np.float32) / 255.0
    r, g, b = im[..., 0], im[..., 1], im[..., 2]
    mx = im.max(-1)
    hue = _smooth(0.06, 0.16, b - r) * _smooth(0.04, 0.12, g - r) * _smooth(0.25, 0.4, mx)
    w = hue * np.clip(plage + (1.0 - plage) * _smooth(0.62, 0.92, mx), 0.0, 1.0)
    col = np.stack([r * 0.5, g, b], -1)
    col = col / np.maximum(col.max(-1, keepdims=True), 1e-3)
    return Image.fromarray((np.clip(col * w[..., None], 0, 1) * 255 + 0.5).astype(np.uint8))


def orm_map(base: Image.Image, size: int) -> Image.Image:
    """Rugosité (G) et métal (B) lus dans la couleur : or (jaune saturé) et acier (gris clair) métalliques et assez
    lisses, cuir (brun sombre) mat, lame cyan à mi-chemin (cristal poli)."""
    im = np.asarray(base.resize((size, size), Image.LANCZOS)).astype(np.float32) / 255.0
    r, g, b = im[..., 0], im[..., 1], im[..., 2]
    mx = im.max(-1)
    sat = (mx - im.min(-1)) / (mx + 1e-6)
    gold = _smooth(0.05, 0.15, r - b) * _smooth(0.0, 0.08, g - b) * _smooth(0.35, 0.55, mx)
    steel = (1.0 - _smooth(0.12, 0.25, sat)) * _smooth(0.3, 0.5, mx)
    leather = _smooth(0.05, 0.15, r - b) * (1.0 - _smooth(0.25, 0.4, mx))
    cyan = cyan_mask(im)
    metal = np.clip(0.9 * gold + 0.85 * steel + 0.3 * cyan, 0.0, 1.0) * (1.0 - leather)
    rough = np.clip(0.75 - 0.3 * gold - 0.25 * steel - 0.35 * cyan + 0.1 * leather, 0.25, 0.9)
    out = np.stack([np.ones_like(r), rough, metal], -1)
    return Image.fromarray((out * 255 + 0.5).astype(np.uint8))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--size", type=int, default=2048)
    ap.add_argument("--plage", type=float, default=0.12, help="éclat des grandes plages cyan de la lame, 0 à 1")
    args = ap.parse_args()
    base = base_color(SRC)
    base.resize((args.size, args.size), Image.LANCZOS).save(OUT % "albedo", "WEBP", quality=90)
    emission_map(base, args.size, args.plage).save(OUT % "emission", "WEBP", quality=90)
    orm_map(base, args.size).save(OUT % "orm", "WEBP", quality=90)
    for kind in ("albedo", "emission", "orm"):
        print(OUT % kind, os.path.getsize(OUT % kind))


if __name__ == "__main__":
    main()
