"""Triangles étirés d'un corps articulé : un maillage dense ne doit pas s'étirer plus que le modèle du jeu (V12). Python pur, numpy.

  python etirement.py modele.glb [autre.glb…]     le pire allongement d'arête sur tous les clips, en cm
"""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import glb_np  # noqa: E402


def matrix(t, r, s):
    x, y, z, w = r / np.linalg.norm(r)
    m = np.eye(4)
    m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                          [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * s
    m[:3, 3] = t
    return m


def poses(gltf, binary, per_clip=8):
    """(clip, instant, matrices de peau) sur chaque clip ; la pose de repos d'abord."""
    nodes, skin = gltf["nodes"], gltf["skins"][0]
    ibm = glb_np.accessor(gltf, binary, skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    rest = [(np.array(n.get("translation", (0, 0, 0)), float), np.array(n.get("rotation", (0, 0, 0, 1)), float), np.array(n.get("scale", (1, 1, 1)), float)) for n in nodes]

    def skinning(local):
        world = {}

        def up(i):
            if i not in world:
                own = np.array(nodes[i]["matrix"], float).reshape(4, 4).T if "matrix" in nodes[i] else matrix(*local[i])
                world[i] = up(parent[i]) @ own if i in parent else own
            return world[i]
        return np.stack([up(j) @ m for j, m in zip(skin["joints"], ibm)])
    yield "repos", 0.0, skinning(rest)
    for clip in gltf.get("animations", []):
        tracks = []
        for ch in clip["channels"]:
            s = clip["samplers"][ch["sampler"]]
            if ch["target"]["path"] in ("translation", "rotation", "scale"):
                keys, values = glb_np.accessor(gltf, binary, s["input"])[:, 0], glb_np.accessor(gltf, binary, s["output"])
                step = 3 if s.get("interpolation") == "CUBICSPLINE" else 1
                tracks.append((ch["target"]["node"], ("translation", "rotation", "scale").index(ch["target"]["path"]), keys, values[step // 2::step]))
        end = max(t[2][-1] for t in tracks)
        for at in np.linspace(0, end, per_clip):
            local = [list(r) for r in rest]
            for node, part, keys, values in tracks:
                i = int(np.clip(np.searchsorted(keys, at) - 1, 0, max(len(keys) - 2, 0)))
                j = min(i + 1, len(keys) - 1)
                k = 0.0 if i == j else float(np.clip((at - keys[i]) / max(keys[j] - keys[i], 1e-9), 0, 1))
                a, b = values[i], values[j]
                local[node][part] = a * (1 - k) + (b if part != 1 or a @ b >= 0 else -b) * k
            yield clip.get("name", "?"), float(at), skinning(local)


def edges(mesh):
    f = np.sort(np.concatenate([mesh["faces"][:, [0, 1]], mesh["faces"][:, [1, 2]], mesh["faces"][:, [2, 0]]]), axis=1)
    return np.unique(f, axis=0)


def stretch(path, per_clip=8):
    """{clip: (pire allongement en cm, arêtes allongées de plus de 5 cm)}, et l'arête la plus longue au repos (cm)."""
    gltf, binary = glb_np.load(path)
    mesh = glb_np.body(gltf, binary)
    e, h = edges(mesh), np.c_[mesh["p"], np.ones(len(mesh["p"]))]
    out, base, worst = {}, None, None
    for clip, at, skin in poses(gltf, binary, per_clip):
        p = np.einsum("nj,njab,nb->na", mesh["poids"], skin[mesh["os"]], h)[:, :3]
        long = np.linalg.norm(p[e[:, 0]] - p[e[:, 1]], axis=1) * 100
        if base is None:
            base = long
            continue
        grown = long - base
        if grown.max() > out.get(clip, (-1.0, 0))[0]:
            out[clip] = (float(grown.max()), int((grown > 5).sum()))
            if worst is None or grown.max() > worst[0]:
                i = int(grown.argmax())
                worst = (float(grown.max()), clip, at, base[i], long[i], mesh["p"][e[i]].round(3).tolist(), mesh["os"][e[i]][:, 0].tolist())
    return out, float(base.max()), worst


if __name__ == "__main__":
    for name in sys.argv[1:]:
        clips, longest, worst = stretch(name)
        print("{} : arête la plus longue au repos {:.1f} cm ; pire {}".format(os.path.basename(name), longest, worst))
        print("   " + ", ".join("{} {:.0f} cm ({})".format(k, *v) for k, v in sorted(clips.items(), key=lambda kv: -kv[1][0])))
