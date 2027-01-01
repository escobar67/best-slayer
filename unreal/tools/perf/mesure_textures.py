"""Mémoire graphique des textures d'une partie dans la Cour (calcul, pas une mesure sur une carte).

Usage : python3 unreal/tools/perf/mesure_textures.py
Lit la taille des images dans les GLB et les dossiers, applique le plafond d'import (2048 pixels), puis compte
la place d'une texture compressée avec ses réductions (× 4/3) : 1 octet par pixel, 0,5 pour une couleur sans transparence.
Tout est compté en pleine taille : c'est un plafond. En jeu, le moteur ne charge que les tailles utiles à la distance.
"""
import io
import json
import os
import re
import struct
import sys

from PIL import Image

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.normpath(os.path.join(TOOLS, "..", ".."))
CAP = 2048   # import_models.py > BUDGETS


def size_of(data):
    with Image.open(io.BytesIO(data)) as image:
        return max(image.size), image.size[0] * image.size[1]


def megabytes(pixels, per_pixel):
    return pixels * per_pixel * 4 / 3 / 1048576


def glb_images(path):
    """(rôle, grand côté, pixels) de chaque image d'un GLB."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"glTF":
        return None   # fichier LFS non téléchargé
    length = struct.unpack("<I", data[12:16])[0]
    doc = json.loads(data[20:20 + length])
    start = 20 + length + 8
    roles = {}
    for m in doc.get("materials", []):
        pbr = m.get("pbrMetallicRoughness", {})
        for role, ref in (("couleur", pbr.get("baseColorTexture")), ("matière", pbr.get("metallicRoughnessTexture")),
                          ("relief", m.get("normalTexture")), ("lueur", m.get("emissiveTexture"))):
            if ref:
                texture = doc["textures"][ref["index"]]
                source = texture.get("source", texture.get("extensions", {}).get("EXT_texture_webp", {}).get("source"))
                roles.setdefault(source, role)
    out = []
    for i, image in enumerate(doc.get("images", [])):
        if "bufferView" in image:
            view = doc["bufferViews"][image["bufferView"]]
            at = start + view.get("byteOffset", 0)
            out.append((roles.get(i, "?"),) + size_of(data[at:at + view["byteLength"]]))
    return out


def main():
    with open(os.path.join(TOOLS, "models.json"), encoding="utf-8") as f:
        models = json.load(f)["models"]
    total, missing = {}, []
    for model in models:
        group = model["path"].split("/")[0]
        group = "pièces de boss" if "/props/" in model["path"] or "maillon" in model["path"] or "pieces" in model["path"] else group
        for suffix in ("", "_jeu"):
            source = os.path.join(REPO, "assets", "models", model["path"][:-4] if suffix and model["path"].endswith("_jeu") else model["path"]) + ".glb"
            if os.path.exists(source):
                break
        images = glb_images(source) if os.path.exists(source) else None
        if images is None:
            missing.append(model["id"])
            continue
        weight = 0.0
        for role, side, pixels in images:
            pixels *= min(1.0, CAP / side) ** 2
            weight += megabytes(pixels, 0.5 if role in ("couleur", "lueur") else 1.0)
        total.setdefault(group, []).append((weight, model["id"], "/".join(str(s) for _, s, _ in images)))
    for group, rows in total.items():
        print("{:16s} {:6.1f} Mo pour {} modèles".format(group, sum(r[0] for r in rows), len(rows)))
        for weight, name, sides in sorted(rows, reverse=True)[:12]:
            print("    {:6.1f} Mo  {:22s} {}".format(weight, name, sides))
    cour = re.findall(r'"(\w+)": \("([^"]+\.(?:jpg|png))", "(\w+)"\)', open(os.path.join(TOOLS, "arena", "cour", "build_cour.py"), encoding="utf-8").read())
    weight = 0.0
    for name, path, kind in cour:
        full = os.path.join(REPO, "assets", "textures", path)
        if not os.path.exists(full):
            missing.append(path)
            continue
        with open(full, "rb") as f:
            side, pixels = size_of(f.read())
        part = megabytes(pixels, {"color": 0.5, "linear": 0.5}.get(kind, 1.0))
        weight += part
        print("    {:6.1f} Mo  T_Cour_{:15s} {} ({})".format(part, name, side, kind))
    print("décor de la Cour {:6.1f} Mo pour {} textures".format(weight, len(cour)))
    # une partie : tous les ennemis, le héros et le boss les plus lourds ; un ennemi non compté vaut le plus lourd
    unknown = sum(1 for m in models if m["id"] in missing and m["path"].startswith("enemies/"))
    heaviest = {group: max(r[0] for r in rows) for group, rows in total.items()}
    wave = weight + sum(r[0] for r in total["enemies"]) + unknown * heaviest["enemies"] + heaviest["characters"] + heaviest["bosses"]
    print("une partie dans la Cour, au plus : {:.0f} Mo (décor, tous les ennemis, un héros, un boss ; {} ennemis estimés au plus lourd)".format(wave, unknown))
    if missing:
        print("non comptés (fichier généré sur le PC ou absent) :", ", ".join(missing))


if __name__ == "__main__":
    sys.exit(main())
