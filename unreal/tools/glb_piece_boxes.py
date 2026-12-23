#!/usr/bin/env python3
"""Boîtes des morceaux qu'un boss perd à sa mort, écrites dans unreal/BestSlayer/Data/depouilles.json.

Un morceau = un os de `bosses.json > <boss> > model > shatter > pieces` et ses descendants, sauf un autre morceau. Sa boîte
(centre et demi-tailles) et son articulation sont mesurées sur le maillage en pose de repos, dans le repère d'Unreal (cm,
x / z / y de glTF), à l'échelle 1 du modèle. BSBossRemains s'en sert pour faire tourner et coucher chaque morceau.

  python3 unreal/tools/glb_piece_boxes.py            (réécrit le fichier)
  python3 unreal/tools/glb_piece_boxes.py --verifier (échoue si le fichier n'est plus à jour)
"""
import json
import os
import struct
import sys

import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "unreal", "BestSlayer", "Data", "depouilles.json")
MODELS = {"astrarique": "bos_astrarique_tripo.glb", "grand_recycleur": "bos_grand_recycleur_tripo.glb"}
TYPES = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def load(path):
    with open(path, "rb") as f:
        data = f.read()
    size = struct.unpack("<I", data[12:16])[0]
    return json.loads(data[20:20 + size]), data[28 + size:]


def accessor(doc, blob, index):
    acc = doc["accessors"][index]
    view = doc["bufferViews"][acc["bufferView"]]
    kind, width = np.dtype(TYPES[acc["componentType"]]), WIDTH[acc["type"]]
    start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = view.get("byteStride", kind.itemsize * width)
    rows = np.lib.stride_tricks.as_strided(np.frombuffer(blob, np.uint8, offset=start), (acc["count"], kind.itemsize * width), (stride, 1))
    out = np.frombuffer(rows.tobytes(), kind).reshape(acc["count"], width)
    if acc.get("normalized"):
        out = out / np.iinfo(kind).max
    return out.astype(np.float64) if kind == np.float32 or acc.get("normalized") else out


def local(node):
    if "matrix" in node:
        return np.array(node["matrix"], float).reshape(4, 4).T
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    turn = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
    out = np.eye(4)
    out[:3, :3] = turn * np.array(node.get("scale", [1, 1, 1]))
    out[:3, 3] = node.get("translation", [0, 0, 0])
    return out


def to_unreal(p):
    return [round(float(p[0]) * 100, 2), round(float(p[2]) * 100, 2), round(float(p[1]) * 100, 2)]


def measure(path, pieces, body):
    doc, blob = load(path)
    nodes = doc["nodes"]
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    names = [n.get("name", "") for n in nodes]

    def world(i):
        m = local(nodes[i])
        return world(parent[i]) @ m if i in parent else m

    def piece_of(i):
        while i is not None:
            if names[i] in pieces:
                return names[i]
            i = parent.get(i)
        return "corps"

    clouds = {}
    for node in nodes:
        if "mesh" not in node or "skin" not in node:
            continue
        skin = doc["skins"][node["skin"]]
        joints = skin["joints"]
        binds = accessor(doc, blob, skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        pose = np.array([world(j) for j in joints]) @ binds
        owner = np.array([piece_of(j) for j in joints])
        for prim in doc["meshes"][node["mesh"]]["primitives"]:
            attrs = prim["attributes"]
            v = accessor(doc, blob, attrs["POSITION"])
            v = np.hstack([v, np.ones((len(v), 1))])
            j, w = accessor(doc, blob, attrs["JOINTS_0"]).astype(int), accessor(doc, blob, attrs["WEIGHTS_0"])
            placed = np.einsum("vk,vkab,vb->va", w, pose[j], v)[:, :3]
            owners = owner[j[np.arange(len(v)), w.argmax(axis=1)]]
            for name in set(owners):
                clouds.setdefault(name, []).append(placed[owners == name])
    out = {}
    for name in ["corps"] + pieces:
        if name not in clouds:
            print(f"{os.path.basename(path)} : aucun sommet pour {name}", file=sys.stderr)
            continue
        cloud = np.vstack(clouds[name])
        # Quelques sommets mal attachés ne doivent pas gonfler la boîte
        low, high = np.percentile(cloud, 0.5, axis=0), np.percentile(cloud, 99.5, axis=0)
        joint = world(names.index(body if name == "corps" else name))[:3, 3]
        out[name] = {"joint": to_unreal(joint), "center": to_unreal((low + high) / 2), "half": to_unreal((high - low) / 2)}
    return out


def main():
    with open(os.path.join(ROOT, "assets", "data", "bosses.json"), encoding="utf-8") as f:
        bosses = json.load(f)
    doc = {"_doc": "Morceaux perdus par les boss à leur mort : articulation, centre et demi-tailles de la boîte (cm, repère Unreal, pose de repos, échelle 1). Écrit par unreal/tools/glb_piece_boxes.py."}
    for boss, model in MODELS.items():
        cfg = bosses[boss]["model"]["shatter"]
        doc[boss] = measure(os.path.join(ROOT, "assets", "models", "bosses", model), cfg["pieces"], cfg["body_bone"])
    text = json.dumps(doc, ensure_ascii=False, indent="\t") + "\n"
    if "--verifier" in sys.argv:
        with open(OUT, encoding="utf-8") as f:
            if f.read() != text:
                sys.exit("depouilles.json n'est plus à jour : relancer glb_piece_boxes.py")
        return
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


if __name__ == "__main__":
    main()
