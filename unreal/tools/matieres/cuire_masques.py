"""Masque de matière d'un corps (V5, V12) : une image par modèle, un seul échantillon dans la matière.

  R, G, B  poids des emplacements A, B, C (planches choisies dans Data/matieres.json) ; tout à zéro = aucun détail
  A        arêtes et creux du maillage : 0,5 = plat, vers 1 = arête saillante (la peinture part là), vers 0 = creux encrassé

Les matières viennent de la carte de couleur et de la carte de rugosité du modèle (masques.json) ; les arêtes, du maillage.

Usage : python cuire_masques.py <dossier des GLB exportés de Godot> [id…]      (numpy, scipy, pillow ; au cloud)
Le dossier sert aux modèles qui n'existent qu'à l'export : héros, Soigneur, Volant (<id>.glb, enm_<id>_jeu.glb).
"""
import json
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import glb_materials  # noqa: E402
import glb_np  # noqa: E402
import matiere_regles  # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
OUT = os.path.join(HERE, "masques")
SIZE = 1024
SLOTS = ("A", "B", "C")


def model_file(model_id, folder):
    with open(os.path.join(HERE, "..", "models.json"), encoding="utf-8") as f:
        model = next(m for m in json.load(f)["models"] if m["id"] == model_id)
    path, repo = model["path"], glb_materials.repo_glb(model)
    if os.path.exists(repo):
        return repo
    return next(p for p in (os.path.join(folder, model_id + ".glb"), os.path.join(folder, path.split("/")[-1] + ".glb")) if os.path.exists(p))


def lab(c):
    """sRGB [0, 1] → CIE Lab."""
    c = np.clip(c, 0, 1)
    lin = np.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)
    xyz = lin @ np.array([[0.4124, 0.2126, 0.0193], [0.3576, 0.7152, 0.1192], [0.1805, 0.0722, 0.9505]]) / np.array([0.9505, 1.0, 1.089])
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


def hex_rgb(text):
    return np.array([int(text[i:i + 2], 16) for i in (1, 3, 5)]) / 255.0


def rasterize(uv, faces, size):
    """Triangle et poids barycentriques de chaque pixel (−1 = hors des îlots)."""
    owner = np.full((size, size), -1, np.int32)
    bary = np.zeros((size, size, 3), np.float32)
    pts = (uv % 1.0)[faces] * size - 0.5
    span = pts.max(1) - pts.min(1)
    for i in np.flatnonzero((span < size / 2).all(1)):
        a, b, c = pts[i]
        x0, y0 = np.maximum(np.floor(pts[i].min(0)).astype(int), 0)
        x1, y1 = np.minimum(np.ceil(pts[i].max(0)).astype(int), size - 1)
        det = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
        if abs(det) < 1e-9:
            continue
        x, y = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1))
        w1 = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / det
        w2 = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / det
        w = np.stack([1 - w1 - w2, w1, w2], -1)
        free = (w.min(-1) > -0.02) | ((w.min(-1) > -0.75) & (owner[y0:y1 + 1, x0:x1 + 1] < 0))
        owner[y0:y1 + 1, x0:x1 + 1][free] = i
        bary[y0:y1 + 1, x0:x1 + 1][free] = np.clip(w[free], 0, 1)
    return owner, bary / np.maximum(bary.sum(-1, keepdims=True), 1e-6)


def convexity(points, normals, mesh, radius):
    """Écart moyen des voisins sous le plan tangent, en part du rayon : > 0 sur une arête, < 0 dans un creux."""
    from scipy.spatial import cKDTree

    rng = np.random.default_rng(5)
    tri = mesh["p"][mesh["faces"]]
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
    count = 260000
    pick = rng.choice(len(tri), count, p=area / area.sum())
    a, b = rng.random(count), rng.random(count)
    flip = a + b > 1
    a[flip], b[flip] = 1 - a[flip], 1 - b[flip]
    cloud = tri[pick, 0] + a[:, None] * (tri[pick, 1] - tri[pick, 0]) + b[:, None] * (tri[pick, 2] - tri[pick, 0])
    k = 24
    keep = max(1, int(count / max(k * area.sum() / 2 / (np.pi * radius ** 2), 1)))
    cloud = cloud[rng.permutation(count)[:max(min(count, 3 * keep), 20000)]]
    d, i = cKDTree(cloud).query(points, k=k, distance_upper_bound=radius, workers=2)
    hit = np.isfinite(d)
    i[~hit] = 0
    below = np.einsum("ij,ikj->ik", normals, points[:, None] - cloud[i]) * hit
    return below.sum(1) / np.maximum(hit.sum(1), 1) / radius


def bake(model_id, rules, folder):
    from scipy.spatial import cKDTree      # ici seulement : le contrôle se passe de scipy

    path = model_file(model_id, folder)
    gltf, binary = glb_np.load(path)
    mesh = glb_np.body(gltf, binary)
    mat = mesh["materiau"]["pbrMetallicRoughness"]
    base = glb_np.image(gltf, binary, path, mat.get("baseColorTexture"))
    rm = glb_np.image(gltf, binary, path, mat.get("metallicRoughnessTexture"))
    owner, bary = rasterize(mesh["uv"], mesh["faces"], SIZE)
    inside = owner >= 0
    corners, w = mesh["faces"][owner[inside]], bary[inside]
    p = (mesh["p"][corners] * w[..., None]).sum(1)
    n = (mesh["n"][corners] * w[..., None]).sum(1)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    color = lab(np.asarray(base.resize((SIZE, SIZE), Image.BOX), dtype=np.float64)[inside] / 255.0)
    rough = np.asarray(rm.resize((SIZE, SIZE), Image.BOX), dtype=np.float64)[inside][:, 1] / 255.0 if rm else np.full(len(p), 0.5)
    names = [gltf["nodes"][j].get("name", "") for j in gltf["skins"][0]["joints"]]
    lead = mesh["os"][np.arange(len(mesh["p"])), mesh["poids"].argmax(1)]
    bone = lead[corners[np.arange(len(p)), w.argmax(1)]]
    classes = list(SLOTS) + ["lueur"]
    if "genres" in rules:      # modèle de blender/enemy_trio.py : la fabrique sait déjà quelle matière porte chaque point
        kind = np.asarray(Image.open(os.path.join(HERE, "genres", model_id + ".png")).convert("L").resize((SIZE, SIZE), Image.NEAREST))[inside]
        winner = np.eye(5)[np.minimum(kind, 4)][:, [1, 2, 3, 4]]
        return finish(model_id, mesh, p, n, winner, inside, classes)
    cost = np.full((len(p), 4), 1e6)
    for c, key in enumerate(classes):
        rule = rules.get(key)
        if not rule:
            continue
        seeds = lab(np.array([hex_rgb(t) for t in rule["teintes"]]))
        gap = np.min([np.linalg.norm((color - s) * (0.45, 1, 1), axis=1) for s in seeds], axis=0)
        if "os" in rule:
            gap += np.where(np.isin(bone, [names.index(b) for b in rule["os"]]), 0, 400)
        gap += 90 * np.maximum(rough - rule.get("rugosite_max", 2), 0) + 90 * np.maximum(rule.get("rugosite_min", -1) - rough, 0)
        cost[:, c] = gap
    vote = np.eye(4)[cost.argmin(1)]
    # Vote des voisins dans l'espace (pas dans l'UV : les îlots Tripo sont minuscules et mélangés)
    tall = np.ptp(mesh["p"], axis=0).max()
    pick = np.random.default_rng(9).permutation(len(p))[:200000]
    tree = cKDTree(np.c_[p[pick], n[pick] * 0.02 * tall])
    _, near = tree.query(np.c_[p, n * 0.02 * tall], k=28, distance_upper_bound=0.02 * tall, workers=2)
    padded = np.vstack([vote[pick], np.zeros(4)])
    share = padded[near].sum(1) + 3.0 * vote
    winner = np.eye(4)[share.argmax(1)]
    for f in rules.get("impose", []):      # une pièce peinte dont le motif a la couleur du fer
        at = np.stack([p[:, 0], -p[:, 2], p[:, 1]], 1) * 100 * matiere_regles.echelle(model_id)
        low, high = np.array(f["boite"], float).reshape(3, 2).T
        winner[np.isin(bone, [names.index(b) for b in f["os"]]) & ((at >= low) & (at <= high)).all(1)] = np.eye(4)[classes.index(f["emplacement"])]
    finish(model_id, mesh, p, n, winner, inside, classes)


def finish(model_id, mesh, p, n, winner, inside, classes):
    """Ajoute arêtes et creux au masque et l'écrit."""
    from scipy.ndimage import distance_transform_edt, gaussian_filter
    tall = np.ptp(mesh["p"], axis=0).max()
    edge = 0.6 * convexity(p, n, mesh, 0.010 * tall) + 0.4 * convexity(p, n, mesh, 0.028 * tall)
    spread = max(np.percentile(np.abs(edge), 92), 1e-4)
    out = np.zeros((SIZE, SIZE, 4))
    out[inside, :3] = winner[:, :3]
    out[inside, 3] = np.clip(0.5 + 0.42 * edge / spread, 0, 1)
    out = out[tuple(distance_transform_edt(~inside, return_distances=False, return_indices=True))]
    # Bord de matière fondu sur un pixel : le détail s'éteint là, sans trait net
    out[..., :3] = np.stack([gaussian_filter(out[..., c], 0.6) for c in range(3)], -1)
    os.makedirs(OUT, exist_ok=True)
    target = os.path.join(OUT, model_id + "_matiere.png")
    img = np.round(out * 255).astype(int)      # entiers larges : 255 + 8 déborderait d'un octet et viderait les zones pleines
    img[..., :3] = np.minimum((img[..., :3] + 8) // 17 * 17, 255)      # 16 niveaux suffisent à un masque : fichier trois fois plus léger
    img[..., 3] = np.minimum((img[..., 3] + 2) // 4 * 4, 255)
    Image.fromarray(img.astype(np.uint8), "RGBA").save(target, optimize=True)
    area = {key: float(winner[:, c].mean()) for c, key in enumerate(classes)}
    print("{:16s} {} ; {:.0f} Ko ; arêtes {:.1%}, creux {:.1%}".format(
        model_id, " ".join("{} {:.0%}".format(k, v) for k, v in area.items()), os.path.getsize(target) / 1024,
        float((out[inside, 3] > 0.8).mean()), float((out[inside, 3] < 0.2).mean())), flush=True)


if __name__ == "__main__":
    with open(os.path.join(HERE, "masques.json"), encoding="utf-8") as f:
        RULES = json.load(f)
    for name in sys.argv[2:] or [k for k in RULES if not k.startswith("_")]:
        bake(name, RULES[name], sys.argv[1])
