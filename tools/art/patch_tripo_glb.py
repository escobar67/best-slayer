#!/usr/bin/env python3
"""Retouche un GLB Tripo de héros pour le jeu, sans Blender (2026-12-07, intégration de Sévère, Demain-9 et Brèche).

Généralise `patch_fantassin_tripo_glb.py` (Fantassin, réglages figés) : un bloc de réglages par héros (`HEROES`).
  1. Textures : couleur de base, normales et rugosité/métal ramenées à `--size` (2048 : un héros fait ~250 px de haut à
     l'écran), en JPEG (la carte rugosité/métal Tripo est un PNG 4K de 16 à 27 Mo).
  2. Double face : tissus d'une seule épaisseur (robe, manches, écharpe), sinon des trous selon l'angle de vue.
  3. Lueur (facultative, par héros) : carte d'émission tirée des texels de la couleur choisie (`glow`), traits fins à
     100 %, grandes plages à `plage` ; `PaintedLook.stylize` la traite comme « détail lumineux peint ».

  4. Tissus (facultatif, par héros, `cloth`) : les pans peints par l'auto-rig sur les bras et les jambes, loin de l'os,
     passent au tronc (`fix_cape_weights` du Fantassin) : sinon la robe s'ouvre sur les jambes et les manches font voile.

Ne touche ni au squelette, ni aux nœuds, ni aux positions des sommets. Les poids changent la pose déformée : après
une retouche des tissus, relancer `tools/art/cuire_heros_tripo.gd -- <hero>` (calage au sol sur le maillage).
Rejouable : la source est toujours le GLB brut envoyé par Juan David (gardé dans les fichiers du projet, `--src`).

Usage : python3 tools/art/patch_tripo_glb.py --hero severe --src "/mnt/project-files/severe modele.glb"
Sortie : assets/models/characters/chr_<hero>_tripo.glb (demande numpy et Pillow)
"""
import argparse
import io
import json
import os
import struct

import sys

import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

## Réglages par héros. glow : None ou (teinte min, teinte max en degrés, saturation min, valeur min) ; plage : éclat
## des grandes plages de cette couleur (0 à 1) ; strength : intensité d'émission.
HEROES = {
    # Robe rouge et broderies or : les broderies rougeoient comme des braises (orange = feu, sa couleur), sans
    # allumer le tissu.
    # Robe longue et manches évasées (2026-12-07, « problèmes visuels avec les capes ») : la jupe était peinte sur les
    # cuisses (la robe s'ouvrait sur les jambes écartées) et les grandes manches sur les bras (une voile du bras levé
    # jusqu'au sol) : les pans passent au bassin et au rachis, fondu sur `fade` (unités du GLB, hauteur 1).
    "severe": {"glow": (28.0, 52.0, 0.45, 0.55), "plage": 0.0, "strength": 0.9, "cloth": {"fade": 0.06}},
    # Combinaison lime et lavande, aucune lueur peinte : rien à allumer.
    "demain_9": {"glow": None},
    # Plastron ivoire et tissu bleu nuit : les violets des remparts (pièces à part) portent sa couleur.
    "breche": {"glow": None},
}


def read_glb(path):
    data = open(path, "rb").read()
    jlen = struct.unpack("<I", data[12:16])[0]
    gltf = json.loads(data[20:20 + jlen])
    off = 20 + jlen
    blen = struct.unpack("<I", data[off:off + 4])[0]
    return gltf, bytearray(data[off + 8:off + 8 + blen])


def write_glb(path, gltf, views):
    """Réécrit le GLB : chaque bufferView reçoit ses octets (liste `views`), alignés sur 4 octets."""
    blob = bytearray()
    for i, raw in enumerate(views):
        while len(blob) % 4:
            blob.append(0)
        gltf["bufferViews"][i]["byteOffset"] = len(blob)
        gltf["bufferViews"][i]["byteLength"] = len(raw)
        blob += raw
    while len(blob) % 4:
        blob.append(0)
    gltf["buffers"] = [{"byteLength": len(blob)}]
    js = json.dumps(gltf, separators=(",", ":")).encode()
    js += b" " * ((4 - len(js) % 4) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(blob)))
        f.write(struct.pack("<II", len(js), 0x4E4F534A))
        f.write(js)
        f.write(struct.pack("<II", len(blob), 0x004E4942))
        f.write(blob)


def jpeg(img, quality=90):
    out = io.BytesIO()
    img.save(out, "JPEG", quality=quality, optimize=True)
    return out.getvalue()


def _smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def glow_mask(im, glow):
    """Part de chaque texel (0 à 1) dans la couleur de lueur : teinte entre h0 et h1, saturée et claire."""
    h0, h1, s_min, v_min = glow
    hsv = np.asarray(Image.fromarray((im * 255).astype(np.uint8)).convert("HSV")).astype(np.float32) / 255.0
    h = hsv[..., 0] * 360.0
    in_hue = _smooth(h0 - 6.0, h0, h) * (1.0 - _smooth(h1, h1 + 6.0, h))
    return in_hue * _smooth(s_min - 0.1, s_min, hsv[..., 1]) * _smooth(v_min - 0.1, v_min, hsv[..., 2])


def emission_map(base, size, cfg):
    im = np.asarray(base.convert("RGB").resize((size, size), Image.LANCZOS)).astype(np.float32) / 255.0
    e = glow_mask(im, cfg["glow"])
    k = int(round(5 * size / 2048)) * 2 + 1   # ouverture morphologique : ce qui survit est une « plage »
    mask = Image.fromarray((e * 255).astype(np.uint8))
    opened = np.asarray(mask.filter(ImageFilter.MinFilter(k)).filter(ImageFilter.MaxFilter(k))).astype(np.float32) / 255
    w = np.clip(np.clip(e - opened, 0, 1) + cfg["plage"] * opened, 0, 1)
    col = im / np.maximum(im.max(-1, keepdims=True), 1e-3)
    return Image.fromarray((np.clip(col * w[..., None], 0, 1) * 255).astype(np.uint8)), float(w.mean())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--hero", required=True, choices=sorted(HEROES))
    ap.add_argument("--src", required=True, help="GLB brut envoyé par Juan David")
    ap.add_argument("--size", type=int, default=2048)
    args = ap.parse_args()
    cfg = HEROES[args.hero]
    gltf, binary = read_glb(args.src)
    views = []
    for bv in gltf["bufferViews"]:
        o = bv.get("byteOffset", 0)
        views.append(bytes(binary[o:o + bv["byteLength"]]))
    mat = gltf["materials"][0]
    pbr = mat["pbrMetallicRoughness"]
    src_of = lambda t: gltf["textures"][t["index"]]["source"]
    slots = [("base", pbr["baseColorTexture"]), ("normal", mat["normalTexture"])]
    if "metallicRoughnessTexture" in pbr:
        slots.append(("rm", pbr["metallicRoughnessTexture"]))
    base = None
    for key, t in slots:
        i = src_of(t)
        img = gltf["images"][i]
        im = Image.open(io.BytesIO(views[img["bufferView"]])).convert("RGB")
        if key == "base":
            base = im
        if im.width > args.size:
            im = im.resize((args.size, args.size), Image.LANCZOS)
        views[img["bufferView"]] = jpeg(im, 92 if key != "base" else 90)
        img["mimeType"] = "image/jpeg"
        img["name"] = "%s_tripo_%s" % (args.hero, key)
        print("texture %s : %d px" % (key, im.width))
    if cfg.get("glow"):
        glow, cover = emission_map(base, args.size, cfg)
        views.append(jpeg(glow, 92))
        gltf["bufferViews"].append({"buffer": 0, "byteLength": 0})
        gltf["images"].append({"name": "%s_tripo_emission" % args.hero, "bufferView": len(views) - 1,
                               "mimeType": "image/jpeg"})
        tex = {"source": len(gltf["images"]) - 1}
        sampler = gltf["textures"][pbr["baseColorTexture"]["index"]].get("sampler")
        if sampler is not None:
            tex["sampler"] = sampler
        gltf["textures"].append(tex)
        mat["emissiveTexture"] = {"index": len(gltf["textures"]) - 1}
        mat["emissiveFactor"] = [1.0, 1.0, 1.0]
        mat.setdefault("extensions", {})["KHR_materials_emissive_strength"] = {"emissiveStrength": cfg["strength"]}
        used = gltf.setdefault("extensionsUsed", [])
        if "KHR_materials_emissive_strength" not in used:
            used.append("KHR_materials_emissive_strength")
        print("lueur : %.2f %% des texels" % (cover * 100.0))
    mat["doubleSided"] = True
    if cfg.get("cloth"):
        from patch_fantassin_tripo_glb import fix_cape_weights
        for prim in gltf["meshes"][0]["primitives"]:
            fix_cape_weights(gltf, views, prim, argparse.Namespace(fade=cfg["cloth"]["fade"]))
    # Animation d'essai livrée par Tripo (Brèche : « walk.001 ») : les clips du jeu sont cuits à part
    gltf.pop("animations", None)
    out = os.path.join(ROOT, "assets/models/characters/chr_%s_tripo.glb" % args.hero)
    write_glb(out, gltf, views)
    print("écrit", out, os.path.getsize(out) // 1024, "Ko")


if __name__ == "__main__":
    main()
