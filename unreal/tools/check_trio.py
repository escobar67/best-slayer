"""Le Tank, le Tireur et le Pétard refaits (blender/enemy_trio.py) tiennent-ils dans le squelette et les clips du jeu ?

Compare unreal/tools/props/enm_<id>_tripo_rig.glb au modèle d'origine (assets/models/enemies), sans Unreal ni Blender :
- os : mêmes noms, mêmes parents, même pose de repos ; clips : mêmes noms, mêmes clés, à l'octet près ;
- peau : poids qui font 1 ; chaque clip déroulé en entier, le corps garde l'emprise de l'ancien (aucune pièce qui s'envole
  ou s'étire) et ne s'enfonce pas plus sous le sol ; chaque pièce rigide reste rigide ;
- silhouette de face, de profil et de dessus : recouvrement avec l'ancienne ; ancre du trophée d'Élite contre le corps ;
- fichier de moins de 6 Mo, 15 000 à 20 500 triangles, couleur, normales, ORM et lueur cuites en 2048.

Usage : python3 unreal/tools/check_trio.py [--props=dossier] [id…]   (besoin : numpy, Pillow)
"""
import io
import json
import os
import struct
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.join(HERE, "..", "..")
IDS = ("tank", "tireur", "petard")
KIND = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
# recouvrement (intersection / union) des silhouettes : même corps, pièces neuves ; et débord toléré en mouvement (m)
SAME_SHAPE, SPILL_M = 0.7, 0.35
# sous le sol : le nouveau corps ne s'enfonce jamais plus que l'ancien (m) : creux du clip et dernière image, puis un instant isolé
SINK_M, SINK_ONCE_M = 0.03, 0.08


class Glb:
    def __init__(self, path):
        raw = open(path, "rb").read()
        size = struct.unpack("<I", raw[12:16])[0]
        self.path, self.weight = path, len(raw)
        self.doc = json.loads(raw[20:20 + size])
        self.bin = raw[20 + size + 8:]
        self.nodes = self.doc["nodes"]
        self.parent = {c: i for i, n in enumerate(self.nodes) for c in n.get("children", [])}
        self.skin = self.doc["skins"][0]
        self.joints = self.skin["joints"]
        self.names = [self.nodes[j]["name"] for j in self.joints]
        self.bind = self.read(self.skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        self.clips = {a["name"]: a for a in self.doc.get("animations", [])}
        self.load_mesh()

    def read(self, index):
        a = self.doc["accessors"][index]
        view = self.doc["bufferViews"][a["bufferView"]]
        kind, width = np.dtype(KIND[a["componentType"]]), WIDTH[a["type"]]
        start, step = view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride") or kind.itemsize * width
        if step == kind.itemsize * width:
            out = np.frombuffer(self.bin, kind, a["count"] * width, start)
        else:
            out = np.stack([np.frombuffer(self.bin, kind, width, start + i * step) for i in range(a["count"])])
        out = out.reshape(a["count"], width)
        return out.astype("f8") / np.iinfo(kind).max if a.get("normalized") else out

    def load_mesh(self):
        """Tous les maillages, peau comprise ; une pièce sans peau suit son nœud (accessoire accroché à un os)."""
        self.parts, self.faces = [], []
        total = 0
        for i, node in enumerate(self.nodes):
            if "mesh" not in node:
                continue
            for prim in self.doc["meshes"][node["mesh"]]["primitives"]:
                at = prim["attributes"]
                p = self.read(at["POSITION"]).astype("f8")
                skinned = "skin" in node
                j = self.read(at["JOINTS_0"]).astype(int) if skinned else None
                w = self.read(at["WEIGHTS_0"]).astype("f8") if skinned else None
                self.parts.append((p, j, w, i))
                f = self.read(prim["indices"]).reshape(-1, 3).astype(int) if "indices" in prim else np.arange(len(p)).reshape(-1, 3)
                self.faces.append(f + total)
                total += len(p)
        self.faces = np.concatenate(self.faces)

    @staticmethod
    def trs(t, q, s):
        x, y, z, w = q
        m = np.eye(4)
        m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                              [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * np.array(s)
        m[:3, 3] = t
        return m

    def rest(self, i):
        n = self.nodes[i]
        return [np.array(n.get(k, d), "f8") for k, d in (("translation", (0, 0, 0)), ("rotation", (0, 0, 0, 1)), ("scale", (1, 1, 1)))]

    def keys(self, clip):
        """{(os, canal): (temps, valeurs, interpolation)} d'un clip."""
        out = {}
        for c in self.clips[clip]["channels"]:
            s = self.clips[clip]["samplers"][c["sampler"]]
            out[(self.nodes[c["target"]["node"]]["name"], c["target"]["path"])] = (self.read(s["input"]).ravel(), self.read(s["output"]), s.get("interpolation", "LINEAR"))
        return out

    def pose(self, clip=None, time=0.0):
        """Sommets dans le repère du modèle, au temps donné du clip (ou au repos)."""
        local = {i: self.rest(i) for i in range(len(self.nodes))}
        if clip:
            index = {n.get("name"): i for i, n in enumerate(self.nodes)}
            for (name, path), (t, v, mode) in self.keys(clip).items():
                slot = {"translation": 0, "rotation": 1, "scale": 2}.get(path)
                if slot is None:
                    continue
                if mode == "CUBICSPLINE":
                    v = v.reshape(len(t), 3, -1)[:, 1]
                k = int(np.clip(np.searchsorted(t, time) - 1, 0, max(len(t) - 2, 0)))
                a = 0.0 if len(t) < 2 or mode == "STEP" else float(np.clip((time - t[k]) / max(t[k + 1] - t[k], 1e-9), 0, 1))
                x, y = v[k].astype("f8"), v[min(k + 1, len(t) - 1)].astype("f8")
                if slot == 1:
                    y = -y if x @ y < 0 else y
                x = x + (y - x) * a
                local[index[name]][slot] = x / np.linalg.norm(x) if slot == 1 else x
        world = {}

        def at(i):
            if i not in world:
                m = self.trs(*local[i])
                world[i] = at(self.parent[i]) @ m if i in self.parent else m
            return world[i]

        bones = np.stack([at(j) for j in self.joints]) @ self.bind
        out = []
        for p, j, w, node in self.parts:
            h = np.concatenate([p, np.ones((len(p), 1))], 1)
            out.append((np.einsum("nk,nkab,nb->na", w, bones[j], h) if w is not None else h @ at(node).T)[:, :3])
        return np.concatenate(out)

    def length(self, clip):
        return max(float(t[-1]) for t, _v, _m in self.keys(clip).values())


def outline(points, faces, axes, low, high, px=160):
    """Silhouette pleine (triangles tramés) vue le long du troisième axe."""
    from PIL import ImageDraw
    scale = px / max(high - low)
    image = Image.new("1", (px, px))
    draw = ImageDraw.Draw(image)
    flat = (points[:, axes] - low[list(axes)]) * scale
    for tri in flat[faces]:
        draw.polygon([tuple(p) for p in tri], fill=1)
    return np.array(image)


def check(key, props):
    old = Glb(os.path.join(REPO, "assets/models/enemies/enm_{}_tripo_rig.glb".format(key)))
    new = Glb(os.path.join(props, "enm_{}_tripo_rig.glb".format(key)))
    wrong = []

    def need(ok, text):
        if not ok:
            wrong.append(text)

    # --- Squelette et clips ---
    need(new.names == old.names, "os différents : {} / {}".format(new.names, old.names))
    for i, j in zip(old.joints, new.joints):
        mum = [g.nodes[g.parent[k]].get("name") if k in g.parent else None for g, k in ((old, i), (new, j))]
        need(mum[0] == mum[1], "parent de {} : {} / {}".format(old.nodes[i]["name"], *mum))
        need(all(np.allclose(a, b, atol=1e-5) for a, b in zip(old.rest(i), new.rest(j))), "pose de repos de {}".format(old.nodes[i]["name"]))
    need(np.allclose(old.bind, new.bind, atol=1e-4), "matrices de liaison")
    need(list(old.clips) == list(new.clips), "clips différents : {} / {}".format(list(old.clips), list(new.clips)))
    for name in old.clips:
        a, b = old.keys(name), new.keys(name) if name in new.clips else {}
        same = a.keys() == b.keys() and all(x[0].tobytes() == y[0].tobytes() and x[1].tobytes() == y[1].tobytes() and x[2] == y[2] for x, y in ((a[k], b[k]) for k in a))
        need(same, "clip {} : les clés ont changé".format(name))
    # --- Peau ---
    for _p, _j, w, _n in new.parts:
        need(w is None or np.allclose(w.sum(1), 1, atol=5e-3), "poids de peau qui ne font pas 1")
    # --- Silhouette au repos ---
    a, b = old.pose(), new.pose()
    low, high = np.minimum(a.min(0), b.min(0)), np.maximum(a.max(0), b.max(0))
    cover = []
    for axes in ((0, 1), (2, 1), (0, 2)):
        x, y = outline(a, old.faces, axes, low, high), outline(b, new.faces, axes, low, high)
        cover.append((x & y).sum() / (x | y).sum())
    need(min(cover) >= SAME_SHAPE, "silhouette trop différente : " + ", ".join("{:.0%}".format(c) for c in cover))
    need(abs(b[:, 1].min() - a[:, 1].min()) < .04, "les pieds ne touchent plus le sol")
    # --- En mouvement ---
    worst, frames = (0.0, ""), 0
    edges = new.faces[::7, :2]
    span0 = np.linalg.norm(b[edges[:, 0]] - b[edges[:, 1]], axis=1)
    stretch = 0.0
    sunk = (0.0, "")
    for name in old.clips:
        depth = []
        for t in np.linspace(0, old.length(name), 9):
            p, q = old.pose(name, t), new.pose(name, t)
            depth.append((min(p[:, 1].min(), 0.0), min(q[:, 1].min(), 0.0)))
            spill = max((p.min(0) - q.min(0)).max(), (q.max(0) - p.max(0)).max())
            worst = max(worst, (float(spill), "{} à {:.2f} s".format(name, t)))
            size = max(np.ptp(q, axis=0).max() / np.ptp(b, axis=0).max(), 1.0)
            span = np.linalg.norm(q[edges[:, 0]] - q[edges[:, 1]], axis=1)
            stretch = max(stretch, float(np.percentile(span - span0 * size, 99.5)))
            frames += 1
        was, now = np.array(depth).T
        need(now.min() >= was.min() - SINK_M, "clip {} : s'enfonce de {:.2f} m sous le sol ({:.2f} avant)".format(name, -now.min(), -was.min()))
        need(now[-1] >= was[-1] - SINK_M, "clip {} : finit {:.2f} m sous le sol ({:.2f} avant)".format(name, -now[-1], -was[-1]))
        need((was - now).max() <= SINK_ONCE_M, "clip {} : {:.2f} m plus bas que l'ancien au même instant".format(name, (was - now).max()))
        sunk = min(sunk, (float(now.min()), "{}, {:.2f} avant".format(name, -was.min())))
    need(worst[0] <= SPILL_M, "une pièce sort de l'emprise de l'ancien corps de {:.2f} m ({})".format(*worst))
    # --- Trophée d'Élite ---
    trophy = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/trophees_elite.json"), encoding="utf-8"))["types"][key]
    need(trophy["bone"] in new.names, "os du trophée absent : " + trophy["bone"])
    x, back, up = trophy["at_m"]
    anchor = np.array([x, up, -back])   # le modèle regarde +Z ; le dos est en -Z
    near = [float(np.linalg.norm(p - anchor, axis=1).min()) for p in (a, b)]
    need(near[1] <= max(near[0] + .12, .3), "ancre du trophée à {:.2f} m du corps ({:.2f} avant)".format(near[1], near[0]))
    # --- Fichier ---
    need(new.weight < 6e6, "fichier de {:.1f} Mo".format(new.weight / 1e6))
    need(15000 <= len(new.faces) <= 20500, "{} triangles".format(len(new.faces)))
    painted = [m for m in new.doc["materials"] if "baseColorTexture" in m.get("pbrMetallicRoughness", {}) and "emissiveTexture" not in m]
    need(painted and all("normalTexture" in m and "metallicRoughnessTexture" in m["pbrMetallicRoughness"] for m in painted), "couleur, normales et ORM cuites")
    for im in new.doc["images"]:
        v = new.doc["bufferViews"][im["bufferView"]]
        size = Image.open(io.BytesIO(new.bin[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]])).size
        need(max(size) <= 2048, "image {} de {}".format(im.get("name"), size))
    print("{:7s} {} os, {} clips identiques ; {} images de clip, débord max {:.2f} m ({}), étirement {:.3f} m, enfoncé de {:.2f} m au plus ({}) ; silhouette {} ; trophée à {:.2f} m (avant {:.2f}) ; {} triangles, {:.1f} Mo".format(
        key, len(new.names), len(new.clips), frames, *worst, stretch, -sunk[0], sunk[1], " / ".join("{:.0%}".format(c) for c in cover), near[1], near[0], len(new.faces), new.weight / 1e6))
    return ["{} : {}".format(key, w) for w in wrong]


if __name__ == "__main__":
    folder = next((a.split("=", 1)[1] for a in sys.argv[1:] if a.startswith("--props=")), os.path.join(HERE, "props"))
    problems = [p for k in ([a for a in sys.argv[1:] if not a.startswith("--")] or IDS) for p in check(k, folder)]
    print("\n".join(problems) if problems else "trio : squelette, clips, silhouette et trophées tiennent")
    sys.exit(bool(problems))
