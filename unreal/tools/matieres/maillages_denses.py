"""Ennemis Tripo à 16-18 000 triangles, tirés de leur modèle d'origine (V12). Fabrication au cloud, une fois.

Le jeu Godot garde ses modèles à 6 000 triangles. Le modèle d'origine (28 à 39 000) a la même carte de couleur et les mêmes
UV : on le ramène dans le repère du modèle articulé, on le réduit sans toucher aux coutures d'UV (meshoptimizer), et chaque
sommet reprend les poids d'os de la surface la plus proche. Sortie : unreal/tools/dense/<id>.bin (+ .json), que
glb_dense_mesh.py met à la place du maillage léger pendant prepare-models.ps1. Os, clips et textures ne changent pas.

Usage : python maillages_denses.py <dossier des modèles d'origine> [id…]   (numpy, scipy, pillow, meshoptimizer)
"""
import ctypes
import json
import os
import sys

import meshoptimizer
import numpy as np
from scipy.sparse import csr_matrix, diags
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import etirement  # noqa: E402
import glb_np  # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
OUT = os.path.normpath(os.path.join(HERE, "..", "dense"))
RIG = os.path.join(ROOT, "assets", "models", "enemies", "enm_{}_tripo_rig.glb")
SOURCES = {"faucheur": "faucheur_tripo_brut.glb", "fissureur": "lava monster (Fissureur) brut.glb",
           "petard": "petard_tripo_brut.glb", "tank": "tank_tripo_brut.glb", "tireur": "tireur_tripo_brut.glb"}
TARGET = {"faucheur": 17000, "fissureur": 16000, "petard": 15000, "tank": 18000, "tireur": 18000}

ERROR = {"faucheur": 0.006}   # lambeaux de tissu : la réduction ne doit pas les raccourcir


def similarity(x, y):
    """Échelle, rotation, translation qui envoient x sur y au mieux (Umeyama)."""
    mx, my = x.mean(0), y.mean(0)
    u, s, v = np.linalg.svd((y - my).T @ (x - mx) / len(x))
    d = np.eye(3)
    d[2, 2] = np.sign(np.linalg.det(u @ v))
    r = u @ d @ v
    k = np.trace(np.diag(s) @ d) / ((x - mx) ** 2).sum(1).mean()
    return k, r, my - k * r @ mx


def rigid_moves(x, y, pairs, near=0.012, share=0.004):
    """Repères rigides présents dans les paires (tirages au sort, le plus suivi d'abord). Tous à la même échelle."""
    rng = np.random.default_rng(3)
    left, moves, scale = pairs.copy(), [], None
    while left.sum() > max(share * pairs.sum(), 25) and len(moves) < 12:
        idx, best = np.flatnonzero(left), None
        tree = cKDTree(x[idx])
        for _ in range(600):
            seed = rng.choice(idx)
            crowd = idx[tree.query_ball_point(x[seed], 0.12 if moves else 1.0)]
            if len(crowd) < 6:
                continue
            k, r, t = similarity(x[(c := rng.choice(crowd, 5, replace=False))], y[c])
            if scale and abs(k / scale - 1) > 0.05:
                continue
            good = left & (np.linalg.norm(k * x @ r.T + t - y, axis=1) < near)
            if best is None or good.sum() > best.sum():
                best = good
        if best is None or best.sum() < 25:
            break
        for _ in range(4):
            k, r, t = similarity(x[best], y[best])
            best = left & (np.linalg.norm(k * x @ r.T + t - y, axis=1) < near)
        scale = scale or k
        moves.append((k, r, t))
        left &= np.linalg.norm(k * x @ r.T + t - y, axis=1) > 2.5 * near
    return moves


def samples(mesh, count=250000):
    """Points tirés sur la surface du maillage léger, avec normale, os et poids interpolés."""
    rng = np.random.default_rng(7)
    f = mesh["faces"]
    tri = mesh["p"][f]
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
    pick = rng.choice(len(f), count, p=area / area.sum())
    a, b = rng.random(count), rng.random(count)
    flip = a + b > 1
    a[flip], b[flip] = 1 - a[flip], 1 - b[flip]
    bary = np.stack([1 - a - b, a, b], 1)
    p = (tri[pick] * bary[..., None]).sum(1)
    n = (mesh["n"][f[pick]] * bary[..., None]).sum(1)
    return p, n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9), f[pick], bary


# Pièce rigide dont des morceaux suivaient l'os voisin (ferrures du bouclier du Tank, laissées en l'air quand il le lève)
SOLID = {"tank": ("shield", 0.60)}   # os, et abscisse (m, pose de repos) au-delà de laquelle tout est bouclier

RIGID = ("petard",)   # automate en pièces : un os par triangle


def joint_index(name, bone):
    gltf, _ = glb_np.load(RIG.format(name))
    return [gltf["nodes"][j]["name"] for j in gltf["skins"][0]["joints"]].index(bone)


def calm(p, faces, bones, rig_path, limit=0.035, rounds=60):
    """Étale les sauts de poids : là où une arête s'allonge de plus de `limit` (m) sur un clip, les poids se fondent avec les voisins. Les sommets
    doubles des coutures d'UV gardent les mêmes poids : la peau ne s'ouvre pas."""
    gltf, binary = glb_np.load(rig_path)
    _, weld = np.unique(np.round(p * 1e4).astype(np.int64), axis=0, return_inverse=True)
    weld = weld.reshape(-1)
    size = np.bincount(weld).astype(float)
    n = len(size)
    pos, w = (np.stack([np.bincount(weld, a[:, c], n) for c in range(a.shape[1])], 1) / size[:, None] for a in (p, bones / bones.sum(1, keepdims=True)))
    e = etirement.edges({"faces": weld[faces]})
    e = e[e[:, 0] != e[:, 1]]
    base = np.linalg.norm(pos[e[:, 0]] - pos[e[:, 1]], axis=1)
    skins = np.stack([s for _, _, s in etirement.poses(gltf, binary, 8)])[1:]
    link = csr_matrix((np.ones(2 * len(e)), (np.r_[e[:, 0], e[:, 1]], np.r_[e[:, 1], e[:, 0]])), (n, n))
    link = diags(1 / np.maximum(np.asarray(link.sum(1)).ravel(), 1)) @ link
    h = np.c_[pos, np.ones(n)]
    for turn in range(rounds):
        grown = np.zeros(len(e))
        for s in skins:
            q = np.einsum("nj,jab,nb->na", w, s[:w.shape[1]], h)[:, :3]
            grown = np.maximum(grown, np.linalg.norm(q[e[:, 0]] - q[e[:, 1]], axis=1) - base)
        bad = grown > limit
        if not bad.any():
            break
        hot = np.zeros(n)
        hot[e[bad].ravel()] = 1.0
        hot = np.minimum(hot + link @ hot, 1.0)[:, None]
        w = w * (1 - 0.5 * hot) + (link @ w) * 0.5 * hot
    return w[weld]


def one_piece(p, bones, solid, from_x):
    """Au-delà du plan, un seul os. En deçà, les poids ne changent pas."""
    take = p[:, 0] > from_x
    out = bones.copy()
    out[take] = 0.0
    out[take, solid] = 1.0
    return out


def cut(faces, bones, solid=None):
    """Coupe net entre pièces rigides, comme les modèles du jeu : chaque triangle suit un seul os (solid : seulement à la
    limite de cette pièce). Sans cela, un triangle à cheval s'étire en aiguille dès que les pièces s'écartent.
    Renvoie (faces, sommet d'origine de chaque sommet, poids)."""
    main = bones.argmax(1)
    who = main[faces]
    if solid is not None:
        mixed = (who == solid).any(1) & (who != solid).any(1)
    else:
        mixed = np.ones(len(faces), bool)
    vote = np.where(who[:, 1] == who[:, 2], who[:, 1], who[:, 0])
    weights = {}
    source, rows, out = list(range(len(bones))), list(bones), faces.copy()
    for f in np.flatnonzero(mixed):
        bone = vote[f]
        model = bones[faces[f][np.flatnonzero(who[f] == bone)[0]]]
        for c in range(3):
            v = faces[f, c]
            if solid is None:
                key, row = (v, bone), np.eye(bones.shape[1])[bone]
            elif (main[v] == solid) != (bone == solid):
                key, row = (v, bone == solid), model
            else:
                continue
            if key not in weights:
                weights[key] = len(source)
                source.append(v)
                rows.append(row)
            out[f, c] = weights[key]
    used, inverse = np.unique(out, return_inverse=True)
    return inverse.reshape(-1, 3), np.array(source)[used], np.array(rows)[used]


def merge(mesh):
    """Sommets doubles d'un export Tripo réunis : même place, même UV, normales proches (moyennées)."""
    key = np.c_[np.round(mesh["p"] * 1e5), np.round(mesh["uv"] * 2e5), np.round(mesh["n"] * 1.5)].astype(np.int64)
    _, first, inverse = np.unique(key, axis=0, return_index=True, return_inverse=True)
    inverse = inverse.reshape(-1)
    n = np.zeros((len(first), 3))
    np.add.at(n, inverse, mesh["n"])
    faces = inverse[mesh["faces"]]
    keep = (faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 0] != faces[:, 2])
    return {"p": mesh["p"][first], "uv": mesh["uv"][first], "n": n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9), "faces": faces[keep]}


def build(name, folder):
    rig = glb_np.body(*glb_np.load(RIG.format(name)))
    raw = merge(glb_np.body(*glb_np.load(os.path.join(folder, SOURCES[name]))))
    dist, near = cKDTree(raw["uv"]).query(rig["uv"])
    pairs = dist < 4e-4
    # Un modèle dont des membres ont été reposés au montage (bras et bouclier du Tank) a plusieurs repères rigides
    moves = rigid_moves(raw["p"][near], rig["p"], pairs)
    # Chaque sommet suit les paires sûres les plus proches ; à la jointure (épaule), les repères se fondent
    placed = [k * raw["p"] @ r.T + t for k, r, t in moves]
    err = np.stack([np.linalg.norm(q[near] - rig["p"], axis=1) for q in placed], 1)
    sure = pairs & (err.min(1) < 0.03)
    gap, hit = cKDTree(raw["p"][near[sure]]).query(raw["p"], k=10)
    owner = err[sure].argmin(1)[hit]
    pull = 1.0 / (gap + 2e-3) ** 2
    share = np.stack([(pull * (owner == i)).sum(1) for i in range(len(moves))], 1)
    share /= share.sum(1, keepdims=True)
    p = sum(share[:, i:i + 1] * placed[i] for i in range(len(moves)))
    n = sum(share[:, i:i + 1] * (raw["n"] @ moves[i][1].T) for i in range(len(moves)))
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    moved = int((share[:, 0] < 0.5).sum())
    # Réduction : positions et normales comptent, les coutures d'UV restent des coutures
    faces = raw["faces"].astype(np.uint32)
    out = np.zeros(faces.size, np.uint32)
    attr = np.c_[n, raw["uv"] * 8.0].astype(np.float32)
    size = ctypes.c_size_t  # la bibliothèque ne déclare pas ses types d'arguments
    count = meshoptimizer.simplify_with_attributes(out, faces.reshape(-1), p.astype(np.float32), attr,
                                                   np.array([0.4, 0.4, 0.4, 0.5, 0.5], np.float32),
                                                   index_count=size(faces.size), vertex_count=size(len(p)),
                                                   vertex_positions_stride=size(12), vertex_attributes_stride=size(20), attribute_count=size(5),
                                                   target_index_count=size(TARGET[name] * 3), target_error=ctypes.c_float(ERROR.get(name, 0.02)))
    faces = out[:count].reshape(-1, 3)
    used, inverse = np.unique(faces, return_inverse=True)
    faces, p, n, uv = inverse.reshape(-1, 3), p[used], n[used], raw["uv"][used]
    # Poids : surface la plus proche du maillage léger, normale comprise (une cape ne prend pas les poids de la jambe)
    sp, sn, sf, bary = samples(rig)
    lean = 0.03 * np.ptp(rig["p"], axis=0).max()
    gap, hit = cKDTree(np.c_[sp, sn * lean]).query(np.c_[p, n * lean], k=6)
    bones = np.zeros((len(p), int(rig["os"].max()) + 1))
    for c in range(hit.shape[1]):
        share = 1.0 / (gap[:, c] + 1e-4)
        for corner in range(3):
            v = sf[hit[:, c], corner]
            for j in range(4):
                np.add.at(bones, (np.arange(len(p)), rig["os"][v, j]), share * bary[hit[:, c], corner] * rig["poids"][v, j])
    if name not in RIGID:
        bones = calm(p, faces, bones, RIG.format(name))
    if name in SOLID:
        bones = one_piece(p, bones, joint_index(name, SOLID[name][0]), SOLID[name][1])
        faces, source, bones = cut(faces, bones, joint_index(name, SOLID[name][0]))
        p, n, uv = p[source], n[source], uv[source]
    elif name in RIGID:
        faces, source, bones = cut(faces, bones)
        p, n, uv = p[source], n[source], uv[source]
    top = np.argsort(-bones, axis=1)[:, :4]
    w = np.take_along_axis(bones, top, 1)
    w = w / w.sum(1, keepdims=True)
    q = np.floor(w * 255 + 0.5).astype(int)
    q[:, 0] += 255 - q.sum(1)
    top[q == 0] = 0
    os.makedirs(OUT, exist_ok=True)
    blocks, blob = {}, b""
    for key, data in (("POSITION", p.astype("<f4")), ("NORMAL", n.astype("<f4")), ("TEXCOORD_0", uv.astype("<f4")),
                      ("JOINTS_0", top.astype(np.uint8)), ("WEIGHTS_0", q.astype(np.uint8)), ("indices", faces.reshape(-1).astype("<u2"))):
        blocks[key] = {"debut": len(blob), "octets": data.nbytes, "nombre": len(data)}
        blob += data.tobytes()
        blob += b"\0" * (-len(blob) % 4)
    assert len(p) < 65535
    low, high = p.min(0), p.max(0)
    deviation = cKDTree(p).query(rig["p"])[0]
    info = {"_doc": "Maillage dense du modèle (maillages_denses.py), posé par glb_dense_mesh.py. Repère et os du GLB du jeu.",
            "triangles": len(faces), "triangles_jeu": len(rig["faces"]), "min": [float(v) for v in p.astype(np.float32).min(0)],
            "max": [float(v) for v in p.astype(np.float32).max(0)], "blocs": blocks}
    with open(os.path.join(OUT, name + ".bin"), "wb") as f:
        f.write(blob)
    with open(os.path.join(OUT, name + ".json"), "w", encoding="utf-8") as f:
        json.dump(info, f, ensure_ascii=False, indent=1)
    print("{} : {} → {} triangles (origine {}), {} sommets, {:.0f} Ko, sommets reposés {}, écart p95 {:.1f} mm, boîte {} {} (jeu {} {})".format(
        name, len(rig["faces"]), len(faces), len(raw["faces"]), len(p), len(blob) / 1024, moved, 1000 * np.percentile(deviation, 95),
        low.round(2), high.round(2), rig["p"].min(0).round(2), rig["p"].max(0).round(2)))


if __name__ == "__main__":
    for model in sys.argv[2:] or list(SOURCES):
        build(model, sys.argv[1])
