#!/usr/bin/env python3
"""Vraie cape et vrai bras gauche du Fantassin Tripo (2026-12-24, 3e retour de Juan David : « la cape beug avec le bras,
au lieu d'être séparée elle est collée au bras »).

Deux manques du modèle Tripo, que des poids seuls ne pouvaient pas régler (PR 260 et 261) :
  1. Pas de bras au-dessus du coude sous la cape : le tissu en tenait lieu. Le bras droit (épaule, coude, avant-bras
     jusqu'au bandage) est recopié en miroir, posé os par os sur le bras gauche ; il remplace la peau de l'avant-bras.
  2. Pas d'os de cape : le tissu était rigide. Il est isolé du corps (`cape_mask`) et porté par `CHAINS`, des chaînes de
     4 os accrochées au haut du buste, animées en jeu par `src/gameplay/player/cape_vivante.gd`
     (`fantassin.json > cape`) et repoussées par le bras, le buste et les jambes.

Le squelette d'origine ne change ni de noms, ni d'ordre, ni de repos (os ajoutés à la fin) : les clips cuits restent
valides. Appelé par `patch_fantassin_tripo_glb.py` ; seul, il part du GLB de jeu, ou de celui de `SRC_COMMIT` si le GLB
de jeu a déjà ses os de cape (textures reprises à l'octet près).

Usage : python3 tools/art/cape_fantassin_tripo.py      (demande numpy et scipy)
"""
import os
import subprocess
import sys

import numpy as np
import scipy.sparse as sp
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import patch_fantassin_tripo_glb as patch

SRC_COMMIT = "aea5f44"   # dernier GLB sans os de cape
P = "mixamorig:"
# Repère du maillage : +X avant, +Y gauche du héros, +Z haut, hauteur ≈ 1 (×1,713 en jeu).
MIRROR_Y = -0.014        # plan de symétrie du tronc (hanches, rachis)
BONES_PER_CHAIN = 4
## Chaînes : articulations (x, y, z) relevées au milieu du tissu. f = pan de devant, e = pan sur le bras,
## g = dos côté bras, m = dos, d = dos côté colonne. La dernière position est le bout de la chaîne.
CHAINS = {
    "f": [(0.070, 0.085, 0.215), (0.082, 0.098, 0.165), (0.088, 0.108, 0.115), (0.090, 0.112, 0.070), (0.090, 0.115, 0.020)],
    "e": [(0.005, 0.138, 0.215), (0.008, 0.160, 0.165), (0.010, 0.172, 0.115), (0.008, 0.180, 0.060), (0.005, 0.188, 0.000)],
    "g": [(-0.060, 0.120, 0.215), (-0.072, 0.142, 0.110), (-0.060, 0.158, 0.000), (-0.060, 0.160, -0.110), (-0.065, 0.158, -0.230)],
    "m": [(-0.070, 0.075, 0.215), (-0.090, 0.088, 0.110), (-0.098, 0.090, 0.000), (-0.100, 0.092, -0.110), (-0.095, 0.095, -0.230)],
    "d": [(-0.058, 0.025, 0.215), (-0.078, 0.032, 0.110), (-0.088, 0.036, 0.000), (-0.088, 0.040, -0.110), (-0.085, 0.045, -0.230)],
}
ORDER = ["f", "e", "g", "m", "d"]
PARENT = "Spine2"
ROOT_TOP, ROOT_LOW = 0.225, 0.185   # fondu du haut fixe (sous l'épaulière) vers les chaînes
BANDAGE_Z = 0.080                   # haut du bandage du poignet gauche : au-dessus, peau recopiée du bras droit
ARM_LOW_Z = 0.072                   # bas de la copie : bord de son bandage, la peau du poignet y entre
ARM_TOP_Z = 0.335
PLATE_ARM_SHARE = (0.45, 0.9)       # part du mouvement du bras que suit l'épaulière : au sommet, au bord bas
PLATE_Z = (0.300, 0.225)            # hauteurs de ces deux parts (le bord bas coiffe le bras, il part avec lui)
PLATE_Y = (0.060, 0.120)            # du cou (fixe) à l'épaule (suit le bras)
SLIM_Z, SLIM = (0.215, 0.255), 0.58 # deltoïde aminci sous l'épaulière (caché au repos, il la traversait bras écarté)


def _globals(gltf, views, skin):
    ibm, _ = patch.accessor(gltf, views, skin["inverseBindMatrices"])
    return np.array([np.linalg.inv(m.reshape(4, 4).T) for m in ibm.astype(np.float64)])


def _weld(pos):
    u, inv = np.unique(pos.round(5), axis=0, return_inverse=True)
    return u, inv.ravel()


def cape_mask(pos, tris, right_arm):
    """Sommets du tissu de cape sous l'épaulière. Le tronc est presque symétrique et le côté droit est nu : la cape est
    ce qui dépasse, à gauche, du côté droit reflété (`d`), dans le grand morceau du maillage (le bras gauche, les jambes
    et les sangles en sont séparés)."""
    u, inv = _weld(pos)
    n, t = len(u), inv[tris]
    e = np.r_[t[:, :2], t[:, 1:], t[:, [2, 0]]]
    graph = sp.coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (n, n)).tocsr()
    _, comp = connected_components(graph, False)
    bare = tris[(right_arm[tris].max(1) < 0.3) & (pos[tris][:, :, 1].max(1) < 0.02)]
    rng = np.random.default_rng(0)
    pts = np.concatenate([(pos[bare] * rng.dirichlet((1, 1, 1), len(bare))[:, :, None]).sum(1) for _ in range(14)])
    d = cKDTree(pts * [1, -1, 1] + [0, 2 * MIRROR_Y, 0]).query(u)[0]
    back = (u[:, 0] < -0.04) & (u[:, 2] < 0.05)
    cand = (comp == np.argmax(np.bincount(comp))) & (d > np.where(back, 0.012, 0.02)) & (u[:, 2] < 0.235) & (u[:, 1] > 0)
    sub = np.flatnonzero(cand)
    _, c2 = connected_components(graph[cand][:, cand], False)
    size = np.bincount(c2)
    keep = np.zeros(n, bool)
    keep[sub[(size[c2] >= 40)]] = True
    return keep[inv]


def cape_weights(p):
    """Poids du tissu sur les chaînes : (os, poids) des 4 influences les plus fortes. Entre deux chaînes voisines selon
    la distance horizontale, entre deux os d'une chaîne selon la hauteur."""
    out = np.zeros((len(p), len(ORDER), BONES_PER_CHAIN))
    dist = np.zeros((len(p), len(ORDER)))
    for c, name in enumerate(ORDER):
        j = np.array(CHAINS[name])
        zs = -j[:, 2]
        at = np.stack([np.interp(-p[:, 2], zs, j[:, a]) for a in (0, 1)], -1)
        dist[:, c] = np.linalg.norm(p[:, :2] - at, axis=1)
        s = np.clip(np.interp(-p[:, 2], zs, np.arange(len(j))) - 0.5, 0, BONES_PER_CHAIN - 1)   # milieu de l'os = plein poids
        k = np.minimum(s.astype(int), BONES_PER_CHAIN - 2)
        f = s - k
        f = f * f * (3 - 2 * f)
        r = np.arange(len(p))
        out[r, c, k] = 1 - f
        out[r, c, k + 1] = f
    # Sous l'ourlet des pans courts (devant, bras), seuls les pans du dos portent
    for c, name in enumerate(ORDER):
        low = CHAINS[name][-1][2]
        dist[:, c] += np.clip(low - 0.03 - p[:, 2], 0, None) * 4
    near = np.argsort(dist, 1)[:, :2]
    r = np.arange(len(p))
    a, b = dist[r, near[:, 0]], dist[r, near[:, 1]]
    wb = np.clip(1.0 - (b - a) / 0.05, 0, 1) * 0.5      # parts égales à mi-chemin, un seul pan au-delà de 5 cm d'écart
    share = np.zeros_like(dist)
    share[r, near[:, 0]] = 1 - wb
    share[r, near[:, 1]] = wb
    return (out * share[:, :, None]).reshape(len(p), -1)


def _segment_map(a0, a1, b0, b1):
    """Transformation affine : segment `a` (déjà reflété) sur le segment `b`, rotation minimale, étirement dans l'axe."""
    da, db = a1 - a0, b1 - b0
    la, lb = np.linalg.norm(da), np.linalg.norm(db)
    da, db = da / la, db / lb
    v, c = np.cross(da, db), da.dot(db)
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    rot = np.eye(3) + k + k @ k / (1 + c)
    lin = rot @ (np.eye(3) + (lb / la - 1) * np.outer(da, da))
    return lin, b0 - lin @ a0


def left_arm(mesh, names, head):
    """Peau du bras droit, de l'épaule au bandage, recopiée en miroir sur les os gauches. Renvoie les tableaux à ajouter."""
    idx = {n: i for i, n in enumerate(names)}
    w = np.zeros((len(mesh["pos"]), len(names)))
    np.add.at(w, (np.arange(len(w))[:, None], mesh["joints"]), mesh["weights"])
    arm = w[:, [idx["RightArm"], idx["RightForeArm"]]].sum(1)
    tris = mesh["tris"]
    z = mesh["pos"][tris][:, :, 2]
    pick = (arm[tris].min(1) > 0.35) & (z.max(1) < ARM_TOP_Z)
    flip = lambda q: q * [1, -1, 1]
    maps = {}
    for bone, child in (("Arm", "ForeArm"), ("ForeArm", "Hand")):
        maps[bone] = _segment_map(flip(head[idx["Right" + bone]]), flip(head[idx["Right" + child]]),
                                  head[idx["Left" + bone]], head[idx["Left" + child]])
    maps["Shoulder"] = maps["Arm"]
    used, new = np.unique(tris[pick], return_inverse=True)
    p, nrm = flip(mesh["pos"][used]), flip(mesh["nor"][used])
    fore = w[used, idx["RightForeArm"]]
    up = 1.0 - fore
    a, b = head[idx["LeftArm"]], head[idx["LeftForeArm"]]
    pos = sum(k[:, None] * (p @ maps[b][0].T + maps[b][1]) for k, b in ((up, "Arm"), (fore, "ForeArm")))
    axis = (b - a) / np.linalg.norm(b - a)
    foot = a + ((pos - a) @ axis)[:, None] * axis
    slim = 1 - (1 - SLIM) * np.clip((pos[:, 2] - SLIM_Z[0]) / (SLIM_Z[1] - SLIM_Z[0]), 0, 1)
    pos = foot + (pos - foot) * slim[:, None]
    nor = sum(k[:, None] * (nrm @ np.linalg.inv(maps[b][0])) for k, b in ((up, "Arm"), (fore, "ForeArm")))
    nor /= np.linalg.norm(nor, axis=1, keepdims=True)
    t = new.reshape(-1, 3)[:, ::-1]              # le miroir retourne les faces
    t = t[pos[t][:, :, 2].min(1) > ARM_LOW_Z]
    joints = np.zeros((len(used), 4), np.int64)
    joints[:, 0], joints[:, 1] = idx["LeftArm"], idx["LeftForeArm"]
    weights = np.zeros((len(used), 4))
    weights[:, 0], weights[:, 1] = up, fore
    return {"pos": pos, "nor": nor, "uv": mesh["uv"][used], "joints": joints, "weights": weights, "tris": t}


def build(gltf, views):
    prim, skin = gltf["meshes"][0]["primitives"][0], gltf["skins"][0]
    names = [gltf["nodes"][j]["name"].replace(P, "") for j in skin["joints"]]
    if any(n.startswith("cape_") for n in names):
        raise SystemExit("ce GLB a déjà ses os de cape")
    att = prim["attributes"]
    read = lambda i: patch.accessor(gltf, views, i)[0]
    mesh = {"pos": read(att["POSITION"]).astype(float), "nor": read(att["NORMAL"]).astype(float), "uv": read(att["TEXCOORD_0"]),
            "joints": read(att["JOINTS_0"]).astype(np.int64), "weights": read(att["WEIGHTS_0"]).astype(float),
            "tris": read(prim["indices"]).reshape(-1, 3).astype(np.int64)}
    glob = _globals(gltf, views, skin)
    head = glob[:, :3, 3]
    idx = {n: i for i, n in enumerate(names)}
    share = lambda *keys: (mesh["weights"] * np.array([n.startswith(keys) for n in names])[mesh["joints"]]).sum(1)

    # 1. Bras gauche : la peau de l'avant-bras au-dessus du bandage laisse la place à la copie du bras droit
    arm = left_arm(mesh, names, head)
    old = share("LeftForeArm", "LeftHand", "LeftArm") > 0.9
    tris = mesh["tris"]
    skin_old = old[tris].all(1) & (mesh["pos"][tris][:, :, 2].min(1) > BANDAGE_Z)
    # 2. Tissu isolé : un triangle à cheval sur la cape et le corps passe entier à la cape (sommets doublés)
    cloth = cape_mask(mesh["pos"], tris, share("RightArm", "RightForeArm", "RightHand", "RightShoulder"))
    cloth &= ~old
    tris = tris[~(skin_old)]
    mixed = cloth[tris].any(1) & ~cloth[tris].all(1) & (mesh["pos"][tris][:, :, 2].max(1) < ROOT_LOW)
    twin_src = np.unique(tris[mixed][~cloth[tris[mixed]]])
    twin = {s: len(mesh["pos"]) + k for k, s in enumerate(twin_src)}
    tm = tris[mixed]
    for r in range(len(tm)):
        for k in range(3):
            tm[r, k] = twin.get(tm[r, k], tm[r, k])
    tris[mixed] = tm
    for k in ("pos", "nor", "uv", "joints", "weights"):
        mesh[k] = np.concatenate([mesh[k], mesh[k][twin_src]])
    cloth = np.r_[cloth, np.ones(len(twin_src), bool)]

    # 3. Poids : haut fixe (clavicule et buste, plus rien au bras), puis chaînes
    base = len(names)
    full = np.zeros((len(mesh["pos"]), base + len(ORDER) * BONES_PER_CHAIN))
    np.add.at(full, (np.arange(len(full))[:, None], mesh["joints"]), mesh["weights"])
    # Épaulière : elle tient à la clavicule et accompagne le bras de plus en plus vers son bord bas (sinon il la traverse)
    share_old = np.r_[old, np.zeros(len(twin_src), bool)]
    stay = np.flatnonzero(~cloth & (full[:, [idx["LeftArm"], idx["LeftShoulder"]]].sum(1) > 0))
    pz, py = mesh["pos"][stay, 2], mesh["pos"][stay, 1]
    follow = np.interp(-pz, [-PLATE_Z[0], -PLATE_Z[1]], PLATE_ARM_SHARE) * np.clip((py - PLATE_Y[0]) / (PLATE_Y[1] - PLATE_Y[0]), 0, 1)
    follow = np.where(share_old[stay], 1.0, follow)          # le bras lui-même garde ses poids
    pair = full[np.ix_(stay, [idx["LeftArm"], idx["LeftShoulder"]])].sum(1)
    pair = np.where(share_old[stay], full[stay, idx["LeftArm"]], pair)
    full[stay, idx["LeftShoulder"]] = np.where(share_old[stay], full[stay, idx["LeftShoulder"]], pair * (1 - follow))
    full[stay, idx["LeftArm"]] = pair * follow
    # Plaque de hanche droite peinte en partie sur les doigts droits : elle s'étirait en pointe noire à chaque coup
    hand = [i for i, n in enumerate(names) if n.startswith("RightHand")]
    grip = full[:, hand].sum(1)
    leg = [idx["RightUpLeg"], idx["Hips"]]
    legs = full[:, leg].sum(1)
    plate = np.flatnonzero((grip > 0) & (grip < 0.5) & (legs > 0.05))
    full[plate, idx["RightUpLeg"]] += grip[plate]
    full[np.ix_(plate, hand)] = 0
    glove = np.flatnonzero((grip >= 0.5) & (legs > 0))      # et l'inverse : le gant ne tient pas à la hanche
    full[glove, idx["RightHand"]] += legs[glove]
    full[np.ix_(glove, leg)] = 0
    limb = [i for i, n in enumerate(names) if n.startswith(("LeftArm", "LeftForeArm", "LeftHand", "LeftUpLeg", "LeftLeg"))]
    c = np.flatnonzero(cloth)
    full[c, idx[PARENT]] += full[np.ix_(c, limb)].sum(1)
    full[np.ix_(c, limb)] = 0
    s = np.clip((ROOT_TOP - mesh["pos"][c, 2]) / (ROOT_TOP - ROOT_LOW), 0, 1)
    s = (s * s * (3 - 2 * s))[:, None]
    full[c] *= 1 - s
    full[c, base:] += s * cape_weights(mesh["pos"][c])
    touched = np.unique(np.r_[c, stay, plate, glove])
    top = np.argsort(-full[touched], 1)[:, :4]
    best = np.take_along_axis(full[touched], top, 1)
    mesh["joints"][touched] = top
    mesh["weights"][touched] = best / best.sum(1, keepdims=True)

    off = len(mesh["pos"])
    for k in ("pos", "nor", "uv", "joints", "weights"):
        mesh[k] = np.concatenate([mesh[k], arm[k]])
    tris = np.concatenate([tris, arm["tris"] + off])

    # 4. Os des chaînes : +Y le long de la chaîne, +Z au plus près de l'extérieur du corps
    unit = np.linalg.norm(glob[idx[PARENT], :3, 0])
    world = list(glob)
    for name in ORDER:
        j = np.array(CHAINS[name])
        parent_i = idx[PARENT]
        for k in range(BONES_PER_CHAIN):
            y = (j[k + 1] - j[k]) / np.linalg.norm(j[k + 1] - j[k])
            z = np.array([j[0][0], j[0][1] - 0.07, 0.0])
            z = z - y * z.dot(y)
            z /= np.linalg.norm(z)
            m = np.eye(4)
            m[:3, :3] = np.stack([np.cross(y, z), y, z], 1) * unit
            m[:3, 3] = j[k]
            node = {"name": "cape_%s_%d" % (name, k + 1),
                    "matrix": [float(x) for x in (np.linalg.inv(world[parent_i]) @ m).T.ravel()]}
            gltf["nodes"].append(node)
            gltf["nodes"][skin["joints"][parent_i]].setdefault("children", []).append(len(gltf["nodes"]) - 1)
            skin["joints"].append(len(gltf["nodes"]) - 1)
            world.append(m)
            parent_i = len(world) - 1

    # 5. Écriture : une vue neuve par tableau, les anciennes sont vidées (leurs indices restent valides)
    def put(i, arr, dtype):
        acc = gltf["accessors"][i]
        arr = np.ascontiguousarray(arr.astype(dtype))
        old_view = acc["bufferView"]
        if sum(a.get("bufferView") == old_view for a in gltf["accessors"]) == 1:
            views[old_view] = arr.tobytes()
            gltf["bufferViews"][old_view].pop("byteStride", None)
        else:
            views.append(arr.tobytes())
            gltf["bufferViews"].append({"buffer": 0, "byteLength": 0})
            acc["bufferView"] = len(views) - 1
        acc["byteOffset"] = 0
        acc["count"] = arr.size if acc["type"] == "SCALAR" else len(arr)
        for key, fn in (("min", np.min), ("max", np.max)):
            if key in acc:
                acc[key] = np.atleast_1d(fn(arr.reshape(-1, 1) if acc["type"] == "SCALAR" else arr, axis=0)).tolist()

    put(att["POSITION"], mesh["pos"], np.float32)
    put(att["NORMAL"], mesh["nor"], np.float32)
    put(att["TEXCOORD_0"], mesh["uv"], np.float32)
    put(att["JOINTS_0"], mesh["joints"], np.uint16)
    put(att["WEIGHTS_0"], mesh["weights"], np.float32)
    put(prim["indices"], tris.ravel(), np.uint32)
    put(skin["inverseBindMatrices"], np.array([np.linalg.inv(m).T.ravel() for m in world]), np.float32)
    print("cape : %d sommets sur %d os ; bras gauche : %d triangles ; %d sommets doublés à la couture"
          % (len(c), len(ORDER) * BONES_PER_CHAIN, len(arm["tris"]), len(twin_src)))


def main():
    gltf, binary = patch.read_glb(patch.GLB)
    if any(n.get("name", "").startswith("cape_") for n in gltf["nodes"]):
        src = os.path.join(patch.ROOT, ".scratch/chr_fantassin_tripo.sans_cape.glb")
        os.makedirs(os.path.dirname(src), exist_ok=True)
        raw = subprocess.run(["git", "show", SRC_COMMIT + ":assets/models/characters/chr_fantassin_tripo.glb"],
                             cwd=patch.ROOT, capture_output=True, check=True).stdout
        open(src, "wb").write(raw)
        gltf, binary = patch.read_glb(src)
    views = [patch.view_bytes(gltf, binary, i) for i in range(len(gltf["bufferViews"]))]
    build(gltf, views)
    patch.write_glb(patch.GLB, gltf, views)
    print("écrit", patch.GLB, os.path.getsize(patch.GLB) // 1024, "Ko")


if __name__ == "__main__":
    main()
