"""Lecture des données d'un maillage skinné dans un GLB (positions, UV, os, poids) sans Blender.
Complète glb_edit.py (Python pur : json, struct, numpy). Sert aux retouches de texture guidées par le squelette
(ex. masque du visage = triangles portés par l'os de la tête).
Exemple :
    glb = Glb.load("chr_breche_rig.glb")
    mesh = skinned_mesh(glb, "geometry_0.002")
    mesh["uv"], mesh["joints"], mesh["weights"], mesh["indices"], mesh["joint_names"]
"""
import io

import numpy as np

DTYPES = {5126: np.float32, 5125: np.uint32, 5123: np.uint16, 5121: np.uint8, 5122: np.int16, 5120: np.int8}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def accessor(glb, index):
    """Tableau numpy d'un accessor (vues entrelacées gérées, valeurs normalisées converties en flottants)."""
    acc = glb.json["accessors"][index]
    view = glb.json["bufferViews"][acc["bufferView"]]
    data = glb.views[acc["bufferView"]]
    dtype = np.dtype(DTYPES[acc["componentType"]])
    width = WIDTH[acc["type"]]
    stride = view.get("byteStride", dtype.itemsize * width)
    offset = acc.get("byteOffset", 0)
    rows = np.ndarray((acc["count"], width), dtype=dtype, buffer=data, offset=offset,
                      strides=(stride, dtype.itemsize)).copy()
    if acc.get("normalized") and dtype.kind in "ui":
        rows = rows.astype(np.float32) / float(np.iinfo(dtype).max)
    return rows


def skinned_mesh(glb, mesh_name=None, primitive=0):
    """Données du premier maillage skinné (ou de `mesh_name`) : positions, uv, joints, weights, indices, joint_names."""
    meshes = glb.json["meshes"]
    mi = next(i for i, m in enumerate(meshes) if mesh_name is None or m.get("name") == mesh_name)
    prim = meshes[mi]["primitives"][primitive]
    attrs = prim["attributes"]
    node = next(n for n in glb.json["nodes"] if n.get("mesh") == mi and "skin" in n)
    skin = glb.json["skins"][node["skin"]]
    names = [glb.json["nodes"][j].get("name", str(j)) for j in skin["joints"]]
    return {
        "positions": accessor(glb, attrs["POSITION"]),
        "uv": accessor(glb, attrs["TEXCOORD_0"]),
        "joints": accessor(glb, attrs["JOINTS_0"]).astype(np.int32),
        "weights": accessor(glb, attrs["WEIGHTS_0"]).astype(np.float32),
        "indices": accessor(glb, prim["indices"]).reshape(-1, 3).astype(np.int64),
        "joint_names": names,
        "material": prim.get("material", 0),
    }


def image_of(glb, material_index, slot="baseColor"):
    """Image (numpy RGB/RGBA uint8) d'une texture d'un matériau."""
    from PIL import Image
    mat = glb.json["materials"][material_index]
    tex = (mat.get("pbrMetallicRoughness", {}).get("baseColorTexture") if slot == "baseColor"
           else mat.get(slot + "Texture"))
    texture = glb.json["textures"][tex["index"]]
    source = texture.get("source", texture.get("extensions", {}).get("EXT_texture_webp", {}).get("source"))
    view = glb.json["images"][source]["bufferView"]
    return np.array(Image.open(io.BytesIO(glb.views[view])))


def joint_weight(mesh, names):
    """Poids total de chaque sommet sur les os dont le nom contient l'un de `names` (insensible à la casse)."""
    wanted = [i for i, n in enumerate(mesh["joint_names"]) if any(k.lower() in n.lower() for k in names)]
    total = np.zeros(len(mesh["weights"]), np.float32)
    for k in range(mesh["joints"].shape[1]):
        total += np.where(np.isin(mesh["joints"][:, k], wanted), mesh["weights"][:, k], 0.0)
    return total
