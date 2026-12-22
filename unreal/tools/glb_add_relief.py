"""Ajoute au GLB préparé (après glb_webp_to_png.py) les cartes cuites par bake_relief.py : normales et rugosité/métal.

Seulement pour un modèle de models.json qui a un bloc « relief » et seulement si son matériau n'a pas déjà ces cartes.
Les GLB du jeu Godot ne changent pas : le relief n'existe que dans SourceArt/ (Unreal). Python 3 + bibliothèque
standard (pas de Pillow nécessaire : les PNG sont embarqués tels quels).
Le facteur de rugosité du matériau passe à 1 : la carte porte la valeur finale (base 0,9 dans models.json > relief).
Noms d'images « <id>_normal » et « <id>_rm » : import_models.py les reconnaît comme cartes linéaires.

Usage : py unreal/tools/glb_add_relief.py <id> <glb>   (le GLB est modifié en place)
"""
import json
import os
import struct
import sys

from glb_webp_to_png import CHUNK_BIN, CHUNK_JSON, GLB_MAGIC, pad4, read_glb

TOOLS = os.path.dirname(os.path.abspath(__file__))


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


def add_relief(model_id, glb):
    normal = os.path.join(TOOLS, "relief", model_id + "_normal.png")
    rm = os.path.join(TOOLS, "relief", model_id + "_rm.png")
    if not (os.path.exists(normal) and os.path.exists(rm)):
        raise SystemExit("cartes absentes pour {} : lancer bake_relief.py".format(model_id))
    gltf, binary = read_glb(glb)
    done = []
    added = {}  # chaque image n'est embarquée qu'une fois, même pour plusieurs matériaux
    for mat in gltf.get("materials", []):
        pbr = mat.setdefault("pbrMetallicRoughness", {})
        if "normalTexture" not in mat:
            if "n" not in added:
                binary, added["n"] = add_image(gltf, binary, normal, model_id + "_normal")
            mat["normalTexture"] = {"index": added["n"]}
            done.append("normales")
        if "metallicRoughnessTexture" not in pbr:
            if "rm" not in added:
                binary, added["rm"] = add_image(gltf, binary, rm, model_id + "_rm")
            pbr["metallicRoughnessTexture"] = {"index": added["rm"]}
            # La carte porte les valeurs finales : rugosité ET métal (bleu = arêtes en métal nu).
            pbr["roughnessFactor"] = 1.0
            pbr["metallicFactor"] = 1.0
            done.append("rugosité et métal")
    binary = pad4(binary)
    gltf["buffers"][0]["byteLength"] = len(binary)
    js = pad4(json.dumps(gltf, separators=(",", ":")).encode("utf-8"), b" ")
    with open(glb, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, 12 + 8 + len(js) + 8 + len(binary)))
        f.write(struct.pack("<II", len(js), CHUNK_JSON) + js)
        f.write(struct.pack("<II", len(binary), CHUNK_BIN) + binary)
    return done


if __name__ == "__main__":
    result = add_relief(sys.argv[1], sys.argv[2])
    print("{} : relief {}".format(sys.argv[2], ", ".join(result) if result else "déjà présent"))
