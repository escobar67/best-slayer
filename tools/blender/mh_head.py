"""Tête humaine propre à partir du maillage de base MakeHuman (hm08, licence CC0), pour remplacer les têtes générées
des héros (2026-11-14, demande de Juan David : « remodélise le modèle 3D sur Blender, regarde à quoi ressemble le
splash art »).

Le maillage et les cibles de forme utilisées sont copiés dans tools/blender/makehuman/ (CC0, voir son README) ;
MPFB_DATA peut pointer sur le dossier src/mpfb/data d'un clone de MPFB2 pour d'autres cibles.
Seuls les fichiers de données sont lus (base.obj, *.target.gz) ; aucun code de MPFB2 n'est exécuté.

Exemple :
    head = load_head({"macro": {"universal-male-young-averagemuscle-averageweight": 1.0}, "cut_below_neck": 0.35})
    head.pos (N, 3) en mètres, repère glTF (Y haut, regard +Z) ; head.uv (N, 2) ; head.tris (T, 3) ; head.eyes
"""
import gzip
import os

import numpy as np

MPFB_DATA = os.environ.get("MPFB_DATA", os.path.join(os.path.dirname(os.path.abspath(__file__)), "makehuman"))
UNIT = 0.1   # MakeHuman : décimètres


class Head:
    """Maillage triangulé de la tête et du cou : positions, UV par sommet (coutures dédoublées), triangles."""

    def __init__(self, pos, uv, tris, eyes, joints):
        self.pos, self.uv, self.tris, self.eyes, self.joints = pos, uv, tris, eyes, joints


def _read_obj(path):
    verts, uvs, faces, groups = [], [], [], {}
    group = None
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            if line.startswith("v "):
                verts.append([float(v) for v in line.split()[1:4]])
            elif line.startswith("vt "):
                uvs.append([float(v) for v in line.split()[1:3]])
            elif line.startswith("g "):
                group = line.split()[1]
            elif line.startswith("f "):
                corners = [tuple(int(x) - 1 if x else -1 for x in c.split("/")[:2]) for c in line.split()[1:]]
                faces.append((group, corners))
                groups.setdefault(group, []).append(len(faces) - 1)
    return np.array(verts, np.float64), np.array(uvs, np.float64), faces, groups


def _target(name):
    """Décalages d'une cible MakeHuman : {indice de sommet: (dx, dy, dz)}."""
    path = os.path.join(MPFB_DATA, "targets", name + ".target.gz")
    idx, delta = [], []
    with gzip.open(path, "rt", encoding="utf-8") as handle:
        for line in handle:
            parts = line.split()
            if len(parts) == 4 and not line.startswith("#"):
                idx.append(int(parts[0]))
                delta.append([float(p) for p in parts[1:]])
    return np.array(idx, np.int64), np.array(delta, np.float64)


def _find_target(name):
    for root, _, files in os.walk(os.path.join(MPFB_DATA, "targets")):
        if name + ".target.gz" in files:
            return os.path.relpath(os.path.join(root, name), os.path.join(MPFB_DATA, "targets"))
    raise FileNotFoundError(name)


def load_head(cfg):
    """Tête et cou du maillage de base, cibles appliquées (`cfg["targets"]` : {nom: poids}), en mètres."""
    verts, uvs, faces, groups = _read_obj(os.path.join(MPFB_DATA, "3dobjs", "base.obj"))
    shaped = verts.copy()
    for name, weight in cfg.get("targets", {}).items():
        idx, delta = _target(_find_target(name))
        shaped[idx] += delta * float(weight)

    def joint(group):
        ids = sorted({v for f in groups.get(group, []) for v, _ in faces[f][1]})
        return shaped[ids].mean(0)

    joints = {g: joint(g) for g in ("joint-head", "joint-neck", "joint-l-eye", "joint-r-eye", "joint-head-2")}
    # coupe : sous le cou, à `cut_below_neck` de la distance cou -> tête sous l'articulation du cou
    neck, head = joints["joint-neck"], joints["joint-head"]
    cut = neck[1] - cfg.get("cut_below_neck", 0.3) * (head[1] - neck[1])
    keep = []
    for f in groups["body"]:
        corners = faces[f][1]
        if all(shaped[v, 1] > cut for v, _ in corners):
            keep.append(corners)
    # sommets dédoublés aux coutures d'UV (un sommet par couple position / UV)
    key_to_new, pos, uv, tris = {}, [], [], []
    for corners in keep:
        ids = []
        for v, t in corners:
            key = (v, t)
            if key not in key_to_new:
                key_to_new[key] = len(pos)
                pos.append(shaped[v])
                uv.append(uvs[t] if t >= 0 else (0.0, 0.0))
            ids.append(key_to_new[key])
        for k in range(1, len(ids) - 1):
            tris.append((ids[0], ids[k], ids[k + 1]))
    eyes = np.array([joints["joint-l-eye"], joints["joint-r-eye"]]) * UNIT
    return Head(np.array(pos) * UNIT, np.array(uv), np.array(tris, np.int64), eyes,
                {k: v * UNIT for k, v in joints.items()})
