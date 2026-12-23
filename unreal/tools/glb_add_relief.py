"""Ajoute au GLB préparé (après glb_webp_to_png.py) les cartes cuites par bake_relief.py : normales et rugosité/métal.

Seulement pour un modèle de models.json qui a un bloc « relief » et seulement si son matériau n'a pas déjà ces cartes.
Les GLB du jeu Godot ne changent pas : le relief n'existe que dans SourceArt/ (Unreal). Python 3 + bibliothèque
standard (pas de Pillow nécessaire : les PNG sont embarqués tels quels).
Le facteur de rugosité du matériau passe à 1 : la carte porte la valeur finale (models.json > relief > roughness ; setup_materials.py la ramène à la rugosité du jeu).
Noms d'images « <id>_normal » et « <id>_rm » : import_models.py les reconnaît comme cartes linéaires.
Détails chauds (enemies.json > materials > <id> > warm_glow, cuits par bake_warm_glow.py dans relief/<id>_warm.png) :
ajoutés en emissiveTexture (sRGB, image « <id>_warm »), force = warm_glow.energy (KHR_materials_emissive_strength),
seulement sur un matériau sans émission, comme painted_look.gd > apply_warm_glow.

Un modèle qui a ses propres cartes (Fissureur) n'a pas de relief cuit : seuls les détails chauds sont ajoutés.

Usage : py unreal/tools/glb_add_relief.py <id> <glb> [--warm-only]   (le GLB est modifié en place)
"""
import json
import os
import struct
import sys

import glb_materials
import material_look
from glb_webp_to_png import CHUNK_BIN, CHUNK_JSON, GLB_MAGIC, pad4, read_glb

TOOLS = os.path.dirname(os.path.abspath(__file__))
ENEMIES = os.path.join(TOOLS, "..", "..", "assets", "data", "enemies.json")
EMISSIVE_STRENGTH = "KHR_materials_emissive_strength"


def warm_energy(model_id, mat_name):
    """warm_glow.energy visant ce matériau (material_settings, comme painted_look.gd : 0,8 par défaut), None sinon."""
    with open(ENEMIES, encoding="utf-8") as f:
        block = (json.load(f).get("materials") or {}).get(model_id) or {}
    cfg = material_look.material_settings(block, glb_materials.asset_name(mat_name)).get("warm_glow")
    return float(cfg.get("energy", 0.8)) if cfg else None


def add_image(gltf, binary, path, name):
    data = open(path, "rb").read()
    binary = pad4(binary)
    gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(data)})
    binary += data
    gltf.setdefault("images", []).append({"name": name, "mimeType": "image/png", "bufferView": len(gltf["bufferViews"]) - 1})
    sampler = gltf["textures"][0].get("sampler") if gltf.get("textures") else None
    tex = {"source": len(gltf["images"]) - 1}
    if sampler is not None:
        tex["sampler"] = sampler
    gltf.setdefault("textures", []).append(tex)
    return binary, len(gltf["textures"]) - 1


def add_relief(model_id, glb, relief=True):
    """relief=False : seulement les détails chauds (modèle qui a déjà ses cartes, sans bloc « relief »)."""
    normal = os.path.join(TOOLS, "relief", model_id + "_normal.png")
    rm = os.path.join(TOOLS, "relief", model_id + "_rm.png")
    if relief and not (os.path.exists(normal) and os.path.exists(rm)):
        raise SystemExit("cartes absentes pour {} : lancer bake_relief.py".format(model_id))
    warm = os.path.join(TOOLS, "relief", model_id + "_warm.png")
    gltf, binary = read_glb(glb)
    done = []
    added = {}  # chaque image n'est embarquée qu'une fois, même pour plusieurs matériaux
    for mat in gltf.get("materials", []):
        pbr = mat.setdefault("pbrMetallicRoughness", {})
        if relief and "normalTexture" not in mat:
            if "n" not in added:
                binary, added["n"] = add_image(gltf, binary, normal, model_id + "_normal")
            mat["normalTexture"] = {"index": added["n"]}
            done.append("normales")
        if relief and "metallicRoughnessTexture" not in pbr:
            if "rm" not in added:
                binary, added["rm"] = add_image(gltf, binary, rm, model_id + "_rm")
            pbr["metallicRoughnessTexture"] = {"index": added["rm"]}
            # La carte porte les valeurs finales : rugosité ET métal (bleu = arêtes en métal nu).
            pbr["roughnessFactor"] = 1.0
            pbr["metallicFactor"] = 1.0
            done.append("rugosité et métal")
        energy = warm_energy(model_id, mat.get("name"))
        if energy is not None and not os.path.exists(warm):
            raise SystemExit("détails chauds absents pour {} : lancer bake_warm_glow.py".format(model_id))
        if energy is not None and "emissiveTexture" not in mat:
            if "warm" not in added:
                binary, added["warm"] = add_image(gltf, binary, warm, model_id + "_warm")
            mat["emissiveTexture"] = {"index": added["warm"]}
            mat["emissiveFactor"] = [1.0, 1.0, 1.0]
            mat.setdefault("extensions", {})[EMISSIVE_STRENGTH] = {"emissiveStrength": energy}
            if EMISSIVE_STRENGTH not in gltf.setdefault("extensionsUsed", []):
                gltf["extensionsUsed"].append(EMISSIVE_STRENGTH)
            done.append("détails chauds")
    binary = pad4(binary)
    gltf["buffers"][0]["byteLength"] = len(binary)
    js = pad4(json.dumps(gltf, separators=(",", ":")).encode("utf-8"), b" ")
    with open(glb, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, 12 + 8 + len(js) + 8 + len(binary)))
        f.write(struct.pack("<II", len(js), CHUNK_JSON) + js)
        f.write(struct.pack("<II", len(binary), CHUNK_BIN) + binary)
    return done


if __name__ == "__main__":
    result = add_relief(sys.argv[1], sys.argv[2], relief="--warm-only" not in sys.argv[3:])
    print("{} : relief {}".format(sys.argv[2], ", ".join(result) if result else "déjà présent"))
