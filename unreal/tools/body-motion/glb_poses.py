#!/usr/bin/env python3
"""Squelette et clips d'un GLB du jeu, en texte simple, dans le repère du maillage d'Unreal (cm, devant +Y, haut +Z).

Usage : glb_poses.py <modele.glb> <sortie.txt> [clip,clip…] [os,os…]   (rien ou « - » : tout)
Lu par preview.cpp et par le test cloud BestSlayer.Body.* : la logique du jeu tourne ainsi sur les vrais os, sans moteur.
Bibliothèque standard seule. Pas de quantification : les GLB du dépôt stockent les clips en flottants.

Format : « OS n » puis n lignes « nom parent px py pz qx qy qz qw échelle » (repos, parent avant enfant) ;
« CLIP nom durée images » puis images × n groupes « px py pz qx qy qz qw » à 30 images/s.
"""
import json
import math
import struct
import sys

FPS = 30.0


def load(path):
    raw = open(path, "rb").read()
    size = struct.unpack("<I", raw[12:16])[0]
    return json.loads(raw[20:20 + size]), raw[20 + size + 8:]


def accessor(doc, data, index):
    a = doc["accessors"][index]
    if a["componentType"] != 5126:
        raise SystemExit("accesseur non flottant : %d" % index)
    width = {"SCALAR": 1, "VEC3": 3, "VEC4": 4, "MAT4": 16}[a["type"]]
    view = doc["bufferViews"][a["bufferView"]]
    start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = view.get("byteStride") or width * 4
    return [struct.unpack_from("<%df" % width, data, start + i * stride) for i in range(a["count"])]


def slerp(a, b, t):
    d = sum(x * y for x, y in zip(a, b))
    if d < 0:
        b, d = [-x for x in b], -d
    if d > 0.9995:
        q = [x + (y - x) * t for x, y in zip(a, b)]
    else:
        w = math.acos(d)
        q = [(x * math.sin(w * (1 - t)) + y * math.sin(w * t)) / math.sin(w) for x, y in zip(a, b)]
    n = math.sqrt(sum(x * x for x in q)) or 1.0
    return [x / n for x in q]


def mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return [aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz]


def rotate(q, v):
    x, y, z, w = q
    t = [2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])]
    return [v[0] + w * t[0] + y * t[2] - z * t[1], v[1] + w * t[1] + z * t[0] - x * t[2], v[2] + w * t[2] + x * t[1] - y * t[0]]


def sample(times, values, t, turn):
    if t <= times[0]:
        return list(values[0])
    if t >= times[-1]:
        return list(values[-1])
    hi = next(i for i, v in enumerate(times) if v > t)
    k = (t - times[hi - 1]) / max(times[hi] - times[hi - 1], 1e-9)
    a, b = values[hi - 1], values[hi]
    return slerp(a, b, k) if turn else [x + (y - x) * k for x, y in zip(a, b)]


def to_unreal(p, q):
    """glTF (devant +Z, haut +Y, m) vers le maillage d'Unreal (devant +Y, haut +Z, cm) : Y et Z échangés."""
    return [p[0] * 100, p[2] * 100, p[1] * 100], [-q[0], -q[2], -q[1], q[3]]


def main():
    doc, data = load(sys.argv[1])
    only = set(sys.argv[3].split(",")) if len(sys.argv) > 3 and sys.argv[3] != "-" else None
    nodes = doc["nodes"]
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    joints = doc["skins"][0]["joints"]
    order = []

    def depth(i):
        d = 0
        while i in parent:
            i, d = parent[i], d + 1
        return d
    order = sorted(joints, key=depth)
    names = [nodes[j]["name"].replace(":", "_") for j in order]
    keep = set(range(len(order)))
    if len(sys.argv) > 4 and sys.argv[4] != "-":
        wanted = set(sys.argv[4].split(","))
        keep = {i for i, n in enumerate(names) if n in wanted}
    order = [order[i] for i in sorted(keep)]
    names = [names[i] for i in sorted(keep)]
    place = {j: i for i, j in enumerate(order)}

    def base(i):
        """Nœuds au-dessus de la racine du squelette : cuits dans la racine."""
        p, q, s = [0, 0, 0], [0, 0, 0, 1], 1.0
        chain = []
        i = parent.get(i)
        while i is not None:
            chain.append(nodes[i])
            i = parent.get(i)
        for n in reversed(chain):
            t = n.get("translation", [0, 0, 0])
            p = [a + b for a, b in zip(p, rotate(q, [x * s for x in t]))]
            q = mul(q, n.get("rotation", [0, 0, 0, 1]))
            s *= n.get("scale", [1, 1, 1])[0]
        return p, q, s
    roots = {j: base(j) for j in order if parent.get(j) not in place}

    def bake(j, p, q):
        if j in roots:
            bp, bq, bs = roots[j]
            p = [a + b for a, b in zip(bp, rotate(bq, [x * bs for x in p]))]
            q = mul(bq, q)
        return to_unreal(p, q)

    out = ["OS %d" % len(order)]
    for j, name in zip(order, names):
        n = nodes[j]
        p, q = bake(j, n.get("translation", [0, 0, 0]), n.get("rotation", [0, 0, 0, 1]))
        s = n.get("scale", [1, 1, 1])[0] * (roots[j][2] if j in roots else 1.0)
        out.append("%s %d %s %.6g" % (name, place.get(parent.get(j), -1), " ".join("%.6g" % v for v in p + q), s))
    cache = {}

    def read(i):
        if i not in cache:
            cache[i] = accessor(doc, data, i)
        return cache[i]
    for clip in doc.get("animations", []):
        if only is not None and clip["name"] not in only:
            continue
        tracks = {}
        length = 0.0
        for c in clip["channels"]:
            j, path = c["target"].get("node"), c["target"]["path"]
            s = clip["samplers"][c["sampler"]]
            times = [t[0] for t in read(s["input"])]
            length = max(length, times[-1])
            if j in place and path in ("translation", "rotation"):
                tracks[(j, path)] = (times, read(s["output"]))
        frames = max(int(round(length * FPS)), 1) + 1
        out.append("CLIP %s %.6g %d" % (clip["name"].replace(" ", "_"), length, frames))
        for f in range(frames):
            t = length * f / (frames - 1)
            row = []
            for j in order:
                n = nodes[j]
                p = sample(*tracks[(j, "translation")], t, False) if (j, "translation") in tracks else n.get("translation", [0, 0, 0])
                q = sample(*tracks[(j, "rotation")], t, True) if (j, "rotation") in tracks else n.get("rotation", [0, 0, 0, 1])
                p, q = bake(j, p, q)
                row += ["%.5g" % v for v in p + q]
            out.append(" ".join(row))
    open(sys.argv[2], "w", encoding="utf-8").write("\n".join(out) + "\n")


main()
