"""Met le maillage dense d'un ennemi (tools/dense/<id>.bin, fabriqué par matieres/maillages_denses.py) dans son GLB préparé (V12).

Même squelette, mêmes clips, mêmes UV et textures : seuls les sommets et les triangles changent (6 000 → 15 à 20 000). Le GLB
du jeu Godot n'est pas touché. À lancer avant glb_add_relief.py et glb_smooth_normals.py. Python 3 et sa bibliothèque standard.

Usage : py unreal/tools/glb_dense_mesh.py <id> <glb>   (modifié en place ; un second passage ne change rien)
"""
import json
import os
import struct
import sys

from glb_webp_to_png import CHUNK_BIN, CHUNK_JSON, GLB_MAGIC, pad4, read_glb

DENSE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "dense")
MARK = "bs_maillage_dense"
LAYOUT = {"POSITION": (5126, "VEC3", 12, False), "NORMAL": (5126, "VEC3", 12, False), "TEXCOORD_0": (5126, "VEC2", 8, False),
          "JOINTS_0": (5121, "VEC4", 4, False), "WEIGHTS_0": (5121, "VEC4", 4, True), "indices": (5123, "SCALAR", None, False)}


def dense_info(model_id):
    with open(os.path.join(DENSE, model_id + ".json"), encoding="utf-8") as f:
        return json.load(f)


def replace_mesh(model_id, glb):
    """Nombre de triangles posés, 0 si le GLB portait déjà le maillage dense."""
    info = dense_info(model_id)
    with open(os.path.join(DENSE, model_id + ".bin"), "rb") as f:
        blob = f.read()
    gltf, binary = read_glb(glb)
    mesh = gltf["meshes"][0]
    if (mesh.get("extras") or {}).get(MARK):
        return 0
    if len(gltf["meshes"]) != 1 or len(mesh["primitives"]) != 1:
        raise SystemExit("{} : un seul maillage attendu".format(glb))
    binary = pad4(binary)
    base = len(binary)
    binary += blob
    prim = mesh["primitives"][0]
    attributes = {}
    for key, block in info["blocs"].items():
        component, kind, stride, normalized = LAYOUT[key]
        view = {"buffer": 0, "byteOffset": base + block["debut"], "byteLength": block["octets"], "target": 34963 if key == "indices" else 34962}
        if stride:
            view["byteStride"] = stride
        gltf["bufferViews"].append(view)
        accessor = {"bufferView": len(gltf["bufferViews"]) - 1, "componentType": component, "count": block["nombre"], "type": kind}
        if normalized:
            accessor["normalized"] = True
        if key == "POSITION":
            accessor.update({"min": info["min"], "max": info["max"]})
        gltf["accessors"].append(accessor)
        if key == "indices":
            prim["indices"] = len(gltf["accessors"]) - 1
        else:
            attributes[key] = len(gltf["accessors"]) - 1
    # Les tangentes de l'ancien maillage ne valent plus rien : Unreal les recalcule (MikkTSpace)
    prim["attributes"] = attributes
    mesh.setdefault("extras", {})[MARK] = info["triangles"]
    gltf["buffers"][0]["byteLength"] = len(binary)
    js = pad4(json.dumps(gltf, separators=(",", ":")).encode("utf-8"), b" ")
    binary = pad4(binary)
    with open(glb, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, 12 + 8 + len(js) + 8 + len(binary)))
        f.write(struct.pack("<II", len(js), CHUNK_JSON) + js)
        f.write(struct.pack("<II", len(binary), CHUNK_BIN) + binary)
    return info["triangles"]


if __name__ == "__main__":
    count = replace_mesh(sys.argv[1], sys.argv[2])
    print("{} : {}".format(sys.argv[2], "{} triangles".format(count) if count else "maillage dense déjà posé"))
