#!/usr/bin/env python3
"""Planches d'images successives d'un coup et silhouettes noires, sans Blender ni moteur (numpy, Pillow).

    planches.py <dossier de amplitude.sh> <planches.json> <sortie> [nom…]
Chaque planche : {"nom", "vue": "jeu"|"face"|"profil", "loin": m, "noir": bool, "rangees": [{"id","coup","avant":0|1,"marche":m/s,"saut":0|1,
"glb": chemin, "arme": chemin facultatif, "temps": [s depuis le début du geste ; négatif = repos], "titre"}]}.
Le maillage est rendu en nuage serré de points de surface, éclairé simplement : on juge la pose et le contour, pas la matière.
"""
import io
import json
import os
import struct
import subprocess
import sys

import numpy as np

try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError:            # peaux.py ne prend que les points
    Image = None
WORK, PLAN, DEST = (sys.argv[1:4] + [""] * 3)[:3]
CELL = (300, 400)
SS = 2
TYPES = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
SWAP = np.array([[1, 0, 0, 0], [0, 0, 1, 0], [0, 1, 0, 0], [0, 0, 0, 1.0]])   # glTF (y haut) <-> Unreal (z haut), sans l'échelle


def mat(t, q, s):
    x, y, z, w = q
    m = np.eye(4)
    m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                          [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * np.asarray(s, float)
    m[:3, 3] = t
    return m


class Model:
    def __init__(self, path, count=260000, painted=True):
        raw = open(path, "rb").read()
        size = struct.unpack("<I", raw[12:16])[0]
        d, self.bin = json.loads(raw[20:20 + size]), raw[28 + size:]
        self.d = d
        nodes = d["nodes"]
        parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
        local = [np.array(n["matrix"]).reshape(4, 4).T if "matrix" in n else mat(n.get("translation", [0, 0, 0]), n.get("rotation", [0, 0, 0, 1]), n.get("scale", [1, 1, 1])) for n in nodes]

        def world(i):
            return local[i] if i not in parent else world(parent[i]) @ local[i]
        self.names, self.rest = [], []
        P, N, C, J, W = [], [], [], [], []
        parts = []
        for i, n in enumerate(nodes):
            if "mesh" in n and not n.get("name", "").startswith("Icosphere"):
                parts += [(i, n, p) for p in d["meshes"][n["mesh"]]["primitives"] if p.get("mode", 4) == 4]
        tris = []
        for i, n, p in parts:
            a = p["attributes"]
            pos = self.acc(a["POSITION"]).astype(float)
            idx = self.acc(p["indices"]).reshape(-1, 3).astype(int) if "indices" in p else np.arange(len(pos)).reshape(-1, 3)
            if "skin" in n:
                skin = d["skins"][n["skin"]]
                ibm = self.acc(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
                j, w = self.acc(a["JOINTS_0"]).astype(int), self.acc(a["WEIGHTS_0"]).astype(float)
                w = w / np.maximum(w.sum(1, keepdims=True), 1e-9)
                names = [nodes[k]["name"].replace(":", "_") for k in skin["joints"]]
            else:                                      # pièce rigide : portée par le premier os au-dessus d'elle
                k = i
                while k in parent and not any(k in s["joints"] for s in d.get("skins", [])):
                    k = parent[k]
                ibm = (np.linalg.inv(world(k)) @ world(i))[None]
                j, w = np.zeros((len(pos), 4), int), np.tile([1.0, 0, 0, 0], (len(pos), 1))
                names = [nodes[k]["name"].replace(":", "_")]
            base = len(self.names)
            self.names += names
            self.rest += list(ibm)
            area = np.linalg.norm(np.cross(pos[idx[:, 1]] - pos[idx[:, 0]], pos[idx[:, 2]] - pos[idx[:, 0]]), axis=1)
            grow = np.mean([np.linalg.norm(m[:3, 0]) for m in ibm]) if "skin" in n else np.linalg.norm(world(i)[:3, 0])
            tris.append((pos, idx, area, p, a, j + base, w))
        total = sum(t[2].sum() for t in tris)
        rng = np.random.default_rng(3)
        for pos, idx, area, p, a, j, w in tris:
            n = max(int(count * area.sum() / total), 2000)
            pick = rng.choice(len(idx), n, p=area / area.sum())
            r = rng.random((n, 2))
            flip = r.sum(1) > 1
            r[flip] = 1 - r[flip]
            bary = np.stack([1 - r.sum(1), r[:, 0], r[:, 1]], 1)
            v = idx[pick]
            mix = lambda x: (x[v] * bary[:, :, None]).sum(1)
            P.append(mix(pos))
            nor = self.acc(a["NORMAL"]).astype(float) if "NORMAL" in a else np.zeros_like(pos)
            N.append(mix(nor))
            best = v[np.arange(n), bary.argmax(1)]
            J.append(j[best])
            W.append(w[best])
            if painted:
                C.append(self.color(p, mix(self.acc(a["TEXCOORD_0"]).astype(float)) if "TEXCOORD_0" in a else None, n))
        self.P, self.N, self.C, self.J, self.W = (np.concatenate(x) if x else None for x in (P, N, C, J, W))
        self.rest = np.array(self.rest)
        self.tris = [(pos, idx, area, j, w) for pos, idx, area, p, a, j, w in tris]

    def acc(self, i):
        a = self.d["accessors"][i]
        view = self.d["bufferViews"][a["bufferView"]]
        t, w = TYPES[a["componentType"]], WIDTH[a["type"]]
        off = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        step = view.get("byteStride") or w * np.dtype(t).itemsize
        rows = np.ndarray((a["count"], w), t, self.bin, off, (step, np.dtype(t).itemsize)) if a["count"] else np.zeros((0, w), t)
        out = rows.astype(np.float64) / np.iinfo(t).max if a.get("normalized") else np.array(rows)
        return out[:, 0] if w == 1 else out

    def color(self, prim, uv, n):
        m = self.d["materials"][prim["material"]] if "material" in prim else {}
        pbr = m.get("pbrMetallicRoughness", {})
        base = np.tile(np.array(pbr.get("baseColorFactor", [0.6, 0.6, 0.6, 1])[:3]), (n, 1))
        tex = pbr.get("baseColorTexture")
        if tex is not None and uv is not None:
            src = self.d["textures"][tex["index"]]
            src = src.get("source", src.get("extensions", {}).get("EXT_texture_webp", {}).get("source"))
            view = self.d["bufferViews"][self.d["images"][src]["bufferView"]]
            img = np.asarray(Image.open(io.BytesIO(self.bin[view.get("byteOffset", 0):view.get("byteOffset", 0) + view["byteLength"]])).convert("RGB")) / 255.0
            x = (np.mod(uv[:, 0], 1) * (img.shape[1] - 1)).astype(int)
            y = (np.mod(uv[:, 1], 1) * (img.shape[0] - 1)).astype(int)
            return img[y, x] * base
        return base ** (1 / 2.2)


def frames(row):
    out = subprocess.run([WORK + "/amplitude", WORK + "/pose", WORK + "/animation.flat", WORK + "/gestes.flat", WORK + "/boss_gestures.flat", WORK + "/frappes.txt", "poses",
                          row["id"], row["coup"], str(row.get("avant", 0)), str(row.get("marche", 0)), str(row.get("saut", 0))], capture_output=True, text=True, check=True).stdout.split("\n")
    names = out[0].split()[1:]
    rows = []
    for line in out[1:]:
        if line:
            a = line.split()
            v = np.array([float(x) for x in a[2:]]).reshape(-1, 8)
            rows.append((a[0], float(a[1]), dict(zip(names, v))))
    return rows


def fill(model, bones, cache={}):
    """Complète les os que le banc n'a pas (cape, robe, voile) : rigides avec leur premier parent connu."""
    if id(model) not in cache:
        nodes = model.d["nodes"]
        parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
        nm = lambda i: nodes[i].get("name", "").replace(":", "_")
        glob = {}
        for n, inv in zip(model.names, model.rest):
            glob[n] = np.linalg.inv(inv)
        index = {nm(i): i for i in range(len(nodes))}
        todo = []
        for n in dict.fromkeys(model.names):
            if n not in bones and n in index:
                i = index[n]
                while i in parent and nm(i) not in bones:
                    i = parent[i]
                if nm(i) in bones and nm(i) in glob:
                    todo.append((n, nm(i), np.linalg.inv(glob[nm(i)]) @ glob[n]))
        cache[id(model)] = todo
    return cache[id(model)]


def posed(model, bones):
    """Points (m) et normales du modèle dans cette pose, repère d'Unreal."""
    extra = {}
    for n, up, rel in fill(model, bones):
        b = bones[up]
        extra[n] = (mat(np.array(b[:3]) * 0.01, b[3:7], [b[7]] * 3) @ SWAP) @ rel
    mats = []
    for name, inv in zip(model.names, model.rest):
        if name in extra:
            mats.append(extra[name] @ inv)
            continue
        b = bones.get(name)
        b = np.array([0, 0, 0, 0, 0, 0, 1, 1.0]) if b is None else b
        mats.append(mat(np.array(b[:3]) * 0.01, b[3:7], [b[7]] * 3) @ SWAP @ inv)
    mats = np.array(mats)
    p, nor = np.zeros_like(model.P), np.zeros_like(model.P)
    for k in range(model.J.shape[1]):
        m, w = mats[model.J[:, k]], model.W[:, k:k + 1]
        p += w * (np.einsum("nij,nj->ni", m[:, :3, :3], model.P) + m[:, :3, 3])
        nor += w * np.einsum("nij,nj->ni", m[:, :3, :3], model.N)
    return p, nor / np.maximum(np.linalg.norm(nor, axis=1, keepdims=True), 1e-9)


def draw(model, bones, view, dist, black, height, shift, size):
    p, nor = posed(model, bones)
    # Repère du corps : +Y devant, −X à sa droite. Caméra du jeu : derrière, à droite et au-dessus ; ennemi : vu de face
    yaw, pitch = {"jeu": (np.radians(-22), np.radians(14)), "face": (np.radians(180 - 28), np.radians(9)), "profil": (np.radians(-90), np.radians(6)), "devant": (np.radians(180), np.radians(5))}[view]
    aim = np.array([shift[0], shift[1], height * 0.5])
    f0 = np.array([-np.sin(yaw), np.cos(yaw), 0])
    fwd = f0 * np.cos(pitch) + np.array([0, 0, -np.sin(pitch)])
    right = np.cross(f0, [0, 0, 1.0])
    up = np.cross(right, fwd)
    # Le monde d'Unreal est main gauche : la droite du corps est −X, donc l'image se lit avec −X à droite vu de derrière
    q = p.copy()
    q[:, 0] *= -1
    nq = nor.copy()
    nq[:, 0] *= -1
    aim[0] *= -1
    cam = aim - fwd * dist
    r = q - cam
    z = r @ fwd
    w, h = size[0] * SS, size[1] * SS
    span = height * 1.62
    k = h / span * dist
    x = (r @ right) / z * k + w / 2
    y = h * 0.52 - (r @ up) / z * k
    img = np.zeros((h, w, 3)) + (np.array([236, 233, 226]) if black else np.array([34, 36, 42]))
    # Sol : quadrillage d'un mètre, pour lire les appuis
    if not black:
        gy, gx = np.mgrid[0:h, 0:w]
        ray = fwd[None, None] * k + right[None, None] * (gx - w / 2)[..., None] + up[None, None] * (h * 0.52 - gy)[..., None]
        t = np.where(ray[..., 2] < -1e-6, -cam[2] / np.minimum(ray[..., 2], -1e-6), np.inf)
        hit = cam[None, None] + ray * np.where(np.isfinite(t), t, 0)[..., None]
        line = np.isfinite(t) & (np.minimum(np.abs(hit[..., 0] - np.round(hit[..., 0])), np.abs(hit[..., 1] - np.round(hit[..., 1]))) < 0.012 * height / 1.8)
        ground = np.isfinite(t) & (t * k < dist * 3)
        img[ground] = (44, 46, 52)
        img[line & ground] = (74, 77, 84)
    zb = np.full(h * w, np.inf)
    lit = np.clip(nq @ np.array([0.45, -0.35, 0.82]) * 0.75 + 0.42, 0.14, 1.25) + 0.25 * np.clip(1 + (nq @ fwd), 0, 1) ** 3
    col = np.clip((model.C * lit[:, None] * 255), 0, 255)
    buf = img.reshape(-1, 3)
    order = np.argsort(-z)
    for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1), (-1, 0), (0, -1)):
        xi, yi = (x + dx).astype(int), (y + dy).astype(int)
        ok = (xi >= 0) & (xi < w) & (yi >= 0) & (yi < h) & (z > 0.1)
        o = order[ok[order]]
        at = yi[o] * w + xi[o]
        depth = np.full(h * w, np.inf)
        np.minimum.at(depth, at, z[o])
        near = z[o] <= depth[at] + 1e-9
        a2, o2 = at[near], o[near]
        win = z[o2] < zb[a2] - (0.0 if (dx, dy) == (0, 0) else 0.02 * height)
        zb[a2[win]] = z[o2][win]
        buf[a2[win]] = 12 if black else col[o2][win]
    out = Image.fromarray(img.reshape(h, w, 3).astype(np.uint8)).resize(size, Image.LANCZOS)
    return out


def main():
    plan = json.load(open(PLAN, encoding="utf-8"))
    only = sys.argv[4:]
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 15)
    models = {}
    os.makedirs(DEST, exist_ok=True)
    for sheet in plan:
        if only and sheet["nom"] not in only:
            continue
        cell = tuple(sheet.get("case", CELL))
        cols = max(len(r["temps"]) for r in sheet["rangees"])
        page = Image.new("RGB", (cols * cell[0], len(sheet["rangees"]) * (cell[1] + 24)), (20, 21, 25))
        pen = ImageDraw.Draw(page)
        for r, row in enumerate(sheet["rangees"]):
            if row["glb"] not in models:
                models[row["glb"]] = Model(row["glb"])
            model = models[row["glb"]]
            seq = frames(row)
            for c, t in enumerate(row["temps"]):
                kind, at, bones = min(seq, key=lambda f: abs(f[1] - t))
                root = next(iter(bones.values()))
                shift = (0, 0) if not row.get("marche") else (0, row["marche"] * (at - seq[0][1]))
                img = draw(model, bones, row.get("vue", sheet.get("vue", "jeu")), sheet.get("loin", 5.0), sheet.get("noir", False), row.get("haut", sheet.get("haut", 1.9)), shift, cell)
                y = r * (cell[1] + 24)
                page.paste(img, (c * cell[0], y + 24))
                pen.text((c * cell[0] + 6, y + 3), ("%s  " % row["titre"] if c == 0 else "") + ("repos" if t < 0 else "%d ms" % round(t * 1000)), font=font, fill=(240, 236, 226))
        path = "%s/%s.jpg" % (DEST, sheet["nom"])
        page.save(path, quality=86)
        print(path, page.size, os.path.getsize(path) // 1024, "Ko")


if __name__ == "__main__":
    main()
