"""Matériaux d'un GLB lus dans son JSON (sans Unreal) : images et facteurs de chaque matériau.

Sert à setup_materials.py : les instances importées par Interchange peuvent ne pas se recharger (réimport du
2026-12-22 : 8 sur 8 perdues, personnages gris argile) ; le GLB, lui, dit toujours quelle image va sur quel matériau.
Test : python3 -I unreal/tools/glb_materials.py assets/models/enemies/enm_tank_tripo_rig.glb
"""
import fnmatch
import json
import os
import re
import struct
import sys


def asset_name(name):
    """Nom d'asset Unreal d'une image ou d'un matériau glTF."""
    return re.sub(r"[^A-Za-z0-9_]", "_", name or "")


def repo_glb(model):
    """GLB d'une entrée de models.json dans le dépôt : unreal/tools/props pour `source` = unreal_props, sinon assets/models."""
    tools = os.path.dirname(os.path.abspath(__file__))
    if model.get("source") == "unreal_props":
        return os.path.join(tools, "props", model["path"].split("/")[-1] + ".glb")
    return os.path.join(tools, "..", "..", "assets", "models", *model["path"].split("/")) + ".glb"


def read_materials(path):
    """[{name, double_sided, textures: {BaseColor…: nom d'image}, scalars, vectors}] dans l'ordre du GLB."""
    with open(path, "rb") as f:
        magic, _version, _length = struct.unpack("<4sII", f.read(12))
        if magic != b"glTF":
            raise ValueError("pas un GLB : " + path)
        size, _kind = struct.unpack("<I4s", f.read(8))
        doc = json.loads(f.read(size).decode("utf-8"))
    images = doc.get("images", [])
    textures = doc.get("textures", [])

    def image_of(info):
        if not info or info.get("index") is None:
            return None
        tex = textures[info["index"]]
        source = tex.get("source")
        if source is None:
            for ext in (tex.get("extensions") or {}).values():
                source = ext.get("source", source)
        if source is None:
            return None
        image = images[source]
        raw = image.get("name") or image.get("uri") or ""
        return asset_name(re.sub(r"\.(png|jpe?g|webp)$", "", raw, flags=re.IGNORECASE)) or None

    out = []
    for mat in doc.get("materials", []):
        pbr = mat.get("pbrMetallicRoughness", {})
        found = {"BaseColor": image_of(pbr.get("baseColorTexture")),
                 "MetallicRoughness": image_of(pbr.get("metallicRoughnessTexture")),
                 "Normal": image_of(mat.get("normalTexture")), "Emissive": image_of(mat.get("emissiveTexture"))}
        strength = ((mat.get("extensions") or {}).get("KHR_materials_emissive_strength") or {}).get("emissiveStrength", 1.0)
        out.append({
            "name": asset_name(mat.get("name")), "double_sided": bool(mat.get("doubleSided", False)),
            "textures": {k: v for k, v in found.items() if v},
            "scalars": {"metallicfactor": pbr.get("metallicFactor", 1.0), "roughnessfactor": pbr.get("roughnessFactor", 1.0),
                        "gltfemissivestrength": strength},
            "vectors": {"basecolorfactor": pbr.get("baseColorFactor", [1, 1, 1, 1]), "emissivefactor": mat.get("emissiveFactor", [0, 0, 0])},
        })
    return out


def material_for_slot(materials, slot_name, all_slots):
    """Matériau du GLB pour un emplacement : même nom, sinon le seul restant (emplacement renommé « corps »)."""
    by_name = {m["name"]: m for m in materials}
    if slot_name in by_name:
        return by_name[slot_name]
    left = [m for m in materials if m["name"] not in all_slots]
    renamed = [s for s in all_slots if s not in by_name]
    if len(left) >= 1 and slot_name in renamed and renamed.index(slot_name) < len(left):
        return left[renamed.index(slot_name)]
    return None


def bare_expected(model, name):
    """Emplacement sans texture de couleur déclaré voulu (models.json > bare_slots) : le jeu y pose sa matière."""
    return any(fnmatch.fnmatchcase(asset_name(name), pattern) for pattern in model.get("bare_slots", []))


if __name__ == "__main__":
    for arg in sys.argv[1:]:
        print(json.dumps(read_materials(arg), ensure_ascii=False, indent=1))
