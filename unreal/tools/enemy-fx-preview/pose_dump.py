"""Pose un modèle GLB à un instant d'un clip et l'écrit en triangles colorés pour preview.cpp.
Usage : pose_dump.py <modele.glb> <clip> <temps s> <sortie.tri> [type]   (cm, pieds à l'origine, regard vers −X)
type : écrit aussi <sortie.tri>.plaques, ses plaques d'armure (Data/plaques_armure.json) portées par la même pose."""
import io
import json
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from glb_webp_to_png import read_glb  # noqa: E402

TYPES = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
SIZES = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def accessor(g, b, i):
    a = g["accessors"][i]
    view = g["bufferViews"][a["bufferView"]]
    kind, n = np.dtype(TYPES[a["componentType"]]), SIZES[a["type"]]
    start, step = view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride", 0) or kind.itemsize * n
    out = np.stack([np.frombuffer(b, kind, a["count"], start + k * kind.itemsize) if step == kind.itemsize else
                    np.ndarray(a["count"], kind, b, start + k * kind.itemsize, step) for k in range(n)], 1).astype("f8")
    if a.get("normalized"):
        out /= {"u1": 255, "i1": 127, "<u2": 65535, "<i2": 32767}[TYPES[a["componentType"]]]
    return out


def matrix(t, q, s):
    x, y, z, w = q
    m = np.eye(4)
    m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                          [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                          [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * np.array(s)
    m[:3, 3] = t
    return m


def main(path, clip, t, out, kind=""):
    g, b = read_glb(path)
    nodes = g["nodes"]
    rest = pose = [[n.get("translation", [0, 0, 0]), n.get("rotation", [0, 0, 0, 1]), n.get("scale", [1, 1, 1])] for n in nodes]
    pose = [list(p) for p in rest]
    for anim in g.get("animations", []):
        if anim.get("name") != clip:
            continue
        for ch in anim["channels"]:
            slot = {"translation": 0, "rotation": 1, "scale": 2}.get(ch["target"]["path"])
            if slot is None:
                continue
            sampler = anim["samplers"][ch["sampler"]]
            times, keys = accessor(g, b, sampler["input"])[:, 0], accessor(g, b, sampler["output"])
            v = np.array([np.interp(t, times, keys[:, k]) for k in range(keys.shape[1])])
            pose[ch["target"]["node"]][slot] = v / np.linalg.norm(v) if slot == 1 else v
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}

    def world(i, held=pose):
        own = np.array(nodes[i]["matrix"], "f8").reshape(4, 4).T if "matrix" in nodes[i] else matrix(*held[i])
        return world(parent[i], held) @ own if i in parent else own

    if kind:
        here = os.path.dirname(os.path.abspath(__file__))
        with open(os.path.join(here, "../../BestSlayer/Data/plaques_armure.json"), encoding="utf-8") as f:
            spot = json.load(f)["types"][kind]
        joint = next(i for i, n in enumerate(nodes) if n.get("name", "").replace("_", ":") == spot["bone"].replace("_", ":"))
        moved = world(joint) @ np.linalg.inv(world(joint, rest))
        turn = lambda v: (-v[2], v[0], v[1])   # glTF vers le repère de l'aperçu
        with open(out + ".plaques", "w", encoding="utf-8") as f:
            f.write("{}\n".format(spot["size"] * 100))
            for x, back, up, nx, nback, nup in spot["at"]:
                at, n = moved @ np.array([x, up, -back, 1]) * 100, moved[:3, :3] @ np.array([nx, nup, -nback])
                f.write(" ".join("{:.3f}".format(v) for v in (*turn(at), *turn(n / np.linalg.norm(n)))) + "\n")

    rows = []
    for i, n in enumerate(nodes):
        if "mesh" not in n:
            continue
        joints = None
        if "skin" in n:
            skin = g["skins"][n["skin"]]
            bind = accessor(g, b, skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
            joints = np.stack([world(j) @ bind[k] for k, j in enumerate(skin["joints"])])
        for prim in g["meshes"][n["mesh"]]["primitives"]:
            at = prim["attributes"]
            p = np.c_[accessor(g, b, at["POSITION"]), np.ones(g["accessors"][at["POSITION"]]["count"])]
            if joints is not None:
                w = accessor(g, b, at["WEIGHTS_0"])
                w /= np.maximum(w.sum(1, keepdims=True), 1e-9)
                mats = np.einsum("vk,vkab->vab", w, joints[accessor(g, b, at["JOINTS_0"]).astype(int)])
                p = np.einsum("vab,vb->va", mats, p)
            else:
                p = p @ world(i).T
            color = np.full((len(p), 3), 0.2)
            mat = g["materials"][prim["material"]] if "material" in prim else {}
            tex = mat.get("pbrMetallicRoughness", {}).get("baseColorTexture")
            if tex:
                info = g["textures"][tex["index"]]
                view = g["bufferViews"][g["images"][info.get("source", info.get("extensions", {}).get("EXT_texture_webp", {}).get("source"))]["bufferView"]]
                start = view.get("byteOffset", 0)
                img = np.asarray(Image.open(io.BytesIO(bytes(b[start:start + view["byteLength"]]))).convert("RGB"), "f8") / 255
                uv = accessor(g, b, at["TEXCOORD_0"]) % 1.0
                color = img[(uv[:, 1] * (img.shape[0] - 1)).astype(int), (uv[:, 0] * (img.shape[1] - 1)).astype(int)] ** 2.2
            v = np.c_[-p[:, 2] * 100, p[:, 0] * 100, p[:, 1] * 100, color]
            rows.append(v[accessor(g, b, prim["indices"])[:, 0].astype(int)])
    np.concatenate(rows).astype("<f4").tofile(out)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], float(sys.argv[3]), *sys.argv[4:6])
