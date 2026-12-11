#!/usr/bin/env python3
"""Rouages d'épaule du Grand Recycleur séparés du corps (retour de Juan David du 2026-12-11 : « faire tourner les
rouages fait tourner toute l'épaule »).

Le maillage Tripo est d'un seul tenant et les os `saw_L` / `saw_R` portaient aussi une partie de l'épaule. Ce script :
  1. retrouve la scie droite : le plan qui contient le plus de sommets portés par l'os autour de lui (tirage RANSAC à
     graine fixe, affiné aux moindres carrés), centré sur l'os ; la gauche est son miroir ;
  2. range chaque triangle dans la scie (centre à moins de `THICK` m du plan et `RADIUS` m de l'axe) ou dans le corps ;
  3. dédouble les sommets partagés entre les deux, pour que la scie soit une pièce à part ;
  4. scie = 100 % sur son os ; corps = le poids de l'os de scie passe au torse (`chest`, parent des scies) ;
  5. écrit le GLB et affiche, pour `bosses.json > grand_recycleur > model > rouages_vivants`, l'axe et le centre de
     chaque scie dans le repère de son os (`axis_local`, `center_local`) : rouages_vivants.gd la fait tourner sur
     elle-même autour de cet axe.
Python pur (numpy), le reste du GLB (squelette, clips, textures) est gardé à l'octet près. Usage :
    python3 tools/blender/rouages_separes.py
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from glb_edit import Glb  # noqa: E402
from glb_mesh import accessor, skinned_mesh  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
GLB = os.path.join(ROOT, "assets", "models", "bosses", "bos_grand_recycleur_tripo.glb")
SAWS = ("saw_L", "saw_R")
PARENT = "chest"
THICK = 0.09
RADIUS = 0.42


def fit_disk(points, seed, origin):
    """Plan (normale, centre) qui contient le plus de points à 1,5 cm près ; la scie est centrée sur l'os (`origin`)."""
    rng = np.random.default_rng(seed)
    best = (0, None, None)
    for _ in range(20000):
        a, b, c = points[rng.choice(len(points), 3, replace=False)]
        n = np.cross(b - a, c - a)
        ln = np.linalg.norm(n)
        if ln < 1e-6:
            continue
        n = n / ln
        cnt = int((np.abs((points - a) @ n) < 0.015).sum())
        if cnt > best[0]:
            best = (cnt, n, a)
    _, n, a = best
    mean = a
    for _ in range(4):   # affinage : plan des moindres carrés des points du disque autour de l'os
        dist = (points - mean) @ n
        rel = points - origin
        radial = np.linalg.norm(rel - np.outer(rel @ n, n), axis=1)
        on = points[(np.abs(dist) < 0.02) & (radial < RADIUS + 0.05)]
        mean = on.mean(0)
        n_new = np.linalg.svd(on - mean)[2][2]
        n = n_new if n_new @ n >= 0 else -n_new
    center = origin - ((origin - mean) @ n) * n
    if n[2] > 0:   # normale vers l'avant du boss (-Z glTF), pour un sens de rotation stable
        n = -n
    return n, center


def main():
    g = Glb.load(GLB)
    m = skinned_mesh(g)
    names = m["joint_names"]
    P, J, W, I = m["positions"], m["joints"].copy(), m["weights"].copy(), m["indices"]
    prim = g.json["meshes"][0]["primitives"][0]
    N = accessor(g, prim["attributes"]["NORMAL"])
    UV = m["uv"]
    skin = g.json["skins"][0]
    ibm = accessor(g, skin["inverseBindMatrices"]).reshape(-1, 4, 4)
    parent = names.index(PARENT)
    tri_gear = np.full(len(I), -1)
    infos = {}
    # La scie droite donne le plan le plus net ; la gauche est son miroir (modèle symétrique, os en miroir exact).
    jr = names.index("saw_R")
    wr = np.where(J == jr, W, 0.0).sum(1)
    origin_r = np.linalg.inv(ibm[jr].T)[:3, 3]
    n_r, c_r = fit_disk(P[(wr > 0.3) & (np.linalg.norm(P - origin_r, axis=1) < RADIUS + 0.05)], 7, origin_r)
    mirror = np.array([-1.0, 1.0, 1.0])
    for k, saw in enumerate(SAWS):
        j = names.index(saw)
        w = np.where(J == j, W, 0.0).sum(1)
        n, c = (n_r, c_r) if saw == "saw_R" else (n_r * mirror, c_r * mirror)
        cen = P[I].mean(1)
        d = (cen - c) @ n
        r = np.linalg.norm((cen - c) - np.outer(d, n), axis=1)
        carried = (w[I] > 0.01).any(1)
        tri_gear[(np.abs(d) < THICK) & (r < RADIUS) & carried] = j
        local = ibm[j].T
        infos[saw] = {"axis_local": (local[:3, :3] @ n).round(4).tolist(),
                      "center_local": (local @ np.append(c, 1.0))[:3].round(4).tolist(),
                      "tris": int((tri_gear == j).sum())}
    # dédoublement : chaque (sommet, groupe) devient un sommet
    new_index = {}
    src = []
    group = []
    out = np.empty_like(I)
    for t in range(len(I)):
        gid = int(tri_gear[t])
        for s in range(3):
            v = int(I[t, s])
            key = (v, gid)
            if key not in new_index:
                new_index[key] = len(src)
                src.append(v)
                group.append(gid)
            out[t, s] = new_index[key]
    src = np.array(src)
    group = np.array(group)
    J2 = J[src].astype(np.int64)
    W2 = W[src].astype(np.float32)
    for k in range(len(src)):
        gid = group[k]
        if gid >= 0:
            J2[k] = [gid, 0, 0, 0]
            W2[k] = [1.0, 0.0, 0.0, 0.0]
            continue
        acc = {}
        for jj, ww in zip(J2[k], W2[k]):
            jj = parent if names[jj] in SAWS else int(jj)
            acc[jj] = acc.get(jj, 0.0) + float(ww)
        items = sorted(acc.items(), key=lambda x: -x[1])[:4]
        total = sum(x[1] for x in items) or 1.0
        items += [(0, 0.0)] * (4 - len(items))
        J2[k] = [x[0] for x in items]
        W2[k] = [x[1] / total for x in items]
    attrs = prim["attributes"]
    attrs["POSITION"] = g._add_accessor(P[src].astype(np.float32), 34962, True)
    attrs["NORMAL"] = g._add_accessor(N[src].astype(np.float32), 34962)
    attrs["TEXCOORD_0"] = g._add_accessor(UV[src].astype(np.float32), 34962)
    attrs["JOINTS_0"] = g._add_accessor(J2.astype(np.uint16), 34962)
    attrs["WEIGHTS_0"] = g._add_accessor(W2.astype(np.float32), 34962)
    prim["indices"] = g._add_accessor(out.reshape(-1).astype(np.uint32), 34963)
    g.save(GLB)
    print("sommets", len(P), "->", len(src))
    for saw, info in infos.items():
        print(saw, info)


if __name__ == "__main__":
    main()
