"""Lecture d'un GLB en tableaux numpy (outils de fabrication au cloud, jamais lancés dans l'éditeur ni sur le PC)."""
import io
import json
import os
import struct

import numpy as np
from PIL import Image

TYPES = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def load(path):
    """(glTF, octets du tampon) d'un fichier .glb."""
    raw = open(path, "rb").read()
    size = struct.unpack("<I", raw[12:16])[0]
    return json.loads(raw[20:20 + size]), raw[20 + size + 8:]


def accessor(gltf, binary, index):
    """Accesseur en tableau (n, largeur) ; les entiers normalisés deviennent des réels [0, 1]."""
    a = gltf["accessors"][index]
    view = gltf["bufferViews"][a["bufferView"]]
    kind, width = TYPES[a["componentType"]], WIDTH[a["type"]]
    item = kind().itemsize * width
    start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = view.get("byteStride") or item
    raw = np.frombuffer(binary, np.uint8, count=stride * (a["count"] - 1) + item, offset=start)
    rows = np.lib.stride_tricks.as_strided(raw, (a["count"], item), (stride, 1)).copy()
    out = rows.view(kind).reshape(-1, width)
    if a.get("normalized"):
        return out / np.iinfo(kind).max
    return out.astype(np.float64) if kind == np.float32 else out.astype(np.int64)


def image(gltf, binary, path, ref):
    """Image RGB d'une référence de texture du matériau (WebP, PNG ou JPEG, embarquée ou à côté), ou None."""
    if ref is None:
        return None
    tex = gltf["textures"][ref["index"]]
    source = tex.get("source", (tex.get("extensions", {}).get("EXT_texture_webp") or {}).get("source"))
    img = gltf["images"][source]
    if "bufferView" in img:
        view = gltf["bufferViews"][img["bufferView"]]
        start = view.get("byteOffset", 0)
        return Image.open(io.BytesIO(binary[start:start + view["byteLength"]])).convert("RGB")
    return Image.open(os.path.join(os.path.dirname(path), img["uri"])).convert("RGB")


def body(gltf, binary, primitive=0):
    """Premier maillage : dict positions, normales, uv, faces, os, poids (ce qui existe)."""
    prim = gltf["meshes"][0]["primitives"][primitive]
    names = {"POSITION": "p", "NORMAL": "n", "TEXCOORD_0": "uv", "JOINTS_0": "os", "WEIGHTS_0": "poids"}
    out = {short: accessor(gltf, binary, prim["attributes"][long]) for long, short in names.items() if long in prim["attributes"]}
    out["faces"] = accessor(gltf, binary, prim["indices"]).reshape(-1, 3)
    out["materiau"] = gltf["materials"][prim["material"]]
    return out
