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
import io
import os
import subprocess
import sys

import numpy as np
import scipy.sparse as sp
from PIL import Image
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
SMOOTH_NEIGHBOURS, SMOOTH_STEPS = 24, 40   # lissage des poids de l'épaule (doublure sans plis)
SLEEVE_Z, SLEEVE_RGB = 0.222, (40.0, 36.0, 35.0)   # au-dessus du brassard gauche, manche de cuir sombre
GREY_SPREAD = 24.0                 # écart entre canaux : au-dessous, gris (plaque, cuir) ; au-dessus, tissu bleu ou violet
LINING = (0.06, 0.20, 0.31)         # doublure sous l'épaulière : y minimal, z minimal, z maximal
LINING_DARK, LINING_AREA = 48.0, 2e-5   # triangle « noir » (moyenne RVB) et assez grand pour se voir
DRAPE, DRAPE_RGB = (0.272, 0.045), (14.0, 36.0, 46.0)   # sous cette hauteur et en arrière de ce x : drap de cape
PLATE_Y = (0.020, 0.150)            # du cou (fixe) à l'épaule (suit le bras)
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


def smooth_shoulder(full, pos, body):
    """Doublure et plaque de l'épaule gauche : poids lissés dans l'espace (la doublure, peinte par morceaux entre buste,
    clavicule et bras, se froissait en facettes noires dès que le bras bougeait). Plein effet à l'épaule, nul au cou."""
    near = np.flatnonzero(body & (pos[:, 1] > 0.0) & (pos[:, 2] > 0.14) & (pos[:, 2] < 0.40))
    u, inv = _weld(pos[near])
    w = np.zeros((len(u), full.shape[1]))
    np.add.at(w, inv, full[near])
    w /= np.bincount(inv)[:, None]
    _, nb = cKDTree(u).query(u, SMOOTH_NEIGHBOURS)
    start = w.copy()
    for _ in range(SMOOTH_STEPS):
        w = w[nb].mean(1)
    k = np.clip((u[:, 1] - 0.03) / 0.04, 0, 1)[:, None]
    full[near] = (start * (1 - k) + w * k)[inv]
    return near


def _albedo(gltf, views):
    """Fonction uv -> couleur de la texture d'albédo."""
    tex = gltf["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"]["index"]
    img = gltf["images"][gltf["textures"][tex]["source"]]
    rgb = np.asarray(Image.open(io.BytesIO(bytes(views[img["bufferView"]]))).convert("RGB")).astype(float)
    h, w = rgb.shape[:2]
    return lambda uv: rgb[(uv[:, 1] % 1 * h).astype(int).clip(3, h - 4), (uv[:, 0] % 1 * w).astype(int).clip(3, w - 4)]


def _cloth_patch(gltf, views):
    """Carré de la texture (coin et taille en uv) qui ne contient que du tissu de cape sombre, sans veine lumineuse :
    le plus grand trouvé, puis le plus proche de `DRAPE_RGB`."""
    at = _albedo(gltf, views)
    n = 512
    g = (np.arange(n) + 0.5) / n
    rgb = at(np.stack(np.meshgrid(g, g), -1).reshape(-1, 2)).reshape(n, n, 3)
    gap = np.abs(rgb - DRAPE_RGB).max(2)
    ok = (gap < 34) & (rgb[..., 2] > rgb[..., 0] + 6)
    for side in (40, 32, 26, 20, 16, 12):
        box = lambda a: np.lib.stride_tricks.sliding_window_view(a, (side, side)).mean((2, 3))
        fill = box(ok.astype(float))
        if fill.max() < 0.97:
            continue
        cost = np.where(fill >= 0.97, box(gap), np.inf)
        y, x = np.unravel_index(np.argmin(cost), cost.shape)
        print("tissu de la doublure : carré de %d/512 en (%.3f, %.3f)" % (side, x / n, y / n))
        return np.array([x + 1, y + 1]) / n, (side - 2) / n
    raise SystemExit("aucun carré de tissu de cape dans la texture")


def clean_lining(mesh, tris, body, skin, gltf, views):
    """Doublure sous l'épaulière gauche : quelques grands triangles y sont peints en noir (on y voyait un trou). Chacun
    prend la texture de son voisin clair le plus grand, en miroir sur leur arête commune (raccord sans couture), puis
    les normales sont adoucies. Renvoie les triangles ; les sommets des triangles repeints sont doublés."""
    at = _albedo(gltf, views)
    pos = mesh["pos"]
    inside = lambda p: (p[:, 1] > LINING[0]) & (p[:, 2] > LINING[1]) & (p[:, 2] < LINING[2])
    near = np.flatnonzero(body[tris].all(1) & inside(pos[tris].mean(1)))
    cross = np.cross(pos[tris[near, 1]] - pos[tris[near, 0]], pos[tris[near, 2]] - pos[tris[near, 0]])
    area = np.linalg.norm(cross, axis=1) / 2
    bary = np.array([(1, 1, 1), (4, 1, 1), (1, 4, 1), (1, 1, 4)], float)
    bary /= bary.sum(1, keepdims=True)
    tint = np.mean([at((mesh["uv"][tris[near]] * b[:, None]).sum(1)) for b in bary], 0)
    light, grey = tint.mean(1), np.ptp(tint, axis=1) < GREY_SPREAD
    _, weld = _weld(pos)
    origin = np.arange(len(pos))             # sommet d'origine de chaque sommet doublé
    edges = {}
    for i, t in enumerate(near):
        for k in range(3):
            edges.setdefault(frozenset(weld[tris[t, [k, (k + 1) % 3]]]), []).append(i)
    dark = (light < LINING_DARK) & grey
    done, todo = 0, [i for i in np.argsort(-area) if dark[i] and area[i] > LINING_AREA]
    for _ in range(4):
        for i in list(todo):
            t, best = tris[near[i]], None
            for k in range(3):
                for j in edges[frozenset(weld[t[[k, (k + 1) % 3]]])]:
                    if j != i and grey[j] and not dark[j] and area[j] > area[i] * 0.3 and (best is None or area[j] > area[best[0]]):
                        best = (j, k)
            if best is None:
                continue
            src = {weld[v]: mesh["uv"][v] for v in tris[near[best[0]]]}
            a, b = weld[t[best[1]]], weld[t[(best[1] + 1) % 3]]
            far = next(uv for v, uv in src.items() if v not in (a, b))
            uv = [src.get(weld[v], far) if weld[v] in (a, b) else far for v in t]
            n = len(mesh["pos"])
            for key in ("pos", "nor", "uv", "joints", "weights"):
                mesh[key] = np.concatenate([mesh[key], np.array(uv) if key == "uv" else mesh[key][t]])
            weld, origin = np.r_[weld, weld[t]], np.r_[origin, origin[t]]
            skin = np.r_[skin, skin[t]]
            tris[near[i]] = [n, n + 1, n + 2]
            dark[i] = False
            todo.remove(i)
            done += 1
    # Lamelle basse, côtés et arrière : drap de cape sombre et mat (en métal, ses facettes brillaient comme des éclats) ;
    # la cape paraît ainsi sortir de sous la plaque, comme sur l'illustration de référence
    mid = mesh["pos"][tris].mean(1)
    shade = np.mean([at((mesh["uv"][tris] * b[:, None]).sum(1)) for b in bary], 0)
    low = np.flatnonzero((mid[:, 1] > 0.04) & (mid[:, 2] > 0.17) & (mid[:, 2] < DRAPE[0]) & (mid[:, 0] < DRAPE[1])
                         & (np.ptp(shade, axis=1) < GREY_SPREAD))
    used, new = np.unique(tris[low], return_inverse=True)
    q = mesh["pos"][used]
    flat = np.stack([q[:, 1] - q[:, 0], q[:, 2]], -1)     # déplié : du flanc vers le dos, puis la hauteur
    flat = (flat - flat.min(0)) / np.ptp(flat, axis=0)
    corner, size = _cloth_patch(gltf, views)
    drape_uv = corner + flat * size
    n = len(mesh["pos"])
    for key in ("pos", "nor", "uv", "joints", "weights"):
        mesh[key] = np.concatenate([mesh[key], drape_uv if key == "uv" else mesh[key][used]])
    weld, origin = np.r_[weld, weld[used]], np.r_[origin, origin[used]]
    tris[low] = new.reshape(-1, 3) + n
    # Normales : moyenne des faces autour de chaque point, sans mélanger le dessus de la plaque et la doublure
    face = cross / np.maximum(2 * area, 1e-12)[:, None]
    under = face[:, 2] < 0.35
    total = np.zeros((weld.max() + 1, 3))
    for k in range(3):
        np.add.at(total, weld[tris[near[under], k]], cross[under])
    v = np.unique(tris[near[under]])
    size = np.linalg.norm(total[weld[v]], axis=1, keepdims=True)
    mesh["nor"][v] = np.where(size > 1e-9, total[weld[v]] / np.maximum(size, 1e-9), mesh["nor"][v])
    print("doublure : %d triangles noirs repeints, %d restants" % (done, len(todo)))
    return tris, origin


def dark_sleeve(mesh, arm, gltf, views):
    """Haut du bras recopié, au-dessus du brassard : manche sombre (un texel de cuir) au lieu d'un moignon de peau claire
    entre le brassard et l'épaulière. Sommets doublés au bord pour ne pas étirer la texture."""
    at = _albedo(gltf, views)
    lining = np.flatnonzero((mesh["pos"][:, 1] > 0.06) & (mesh["pos"][:, 2] > 0.2) & (mesh["pos"][:, 2] < 0.3))
    texel = mesh["uv"][lining[np.argmin(np.abs(at(mesh["uv"][lining]) - SLEEVE_RGB).sum(1))]]
    t = arm["tris"]
    top = arm["pos"][t][:, :, 2].mean(1) > SLEEVE_Z
    used, new = np.unique(t[top], return_inverse=True)
    t[top] = new.reshape(-1, 3) + len(arm["pos"])
    for k in ("pos", "nor", "uv", "joints", "weights"):
        arm[k] = np.concatenate([arm[k], np.tile(texel, (len(used), 1)) if k == "uv" else arm[k][used]])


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
    dark_sleeve(mesh, arm, gltf, views)
    old = share("LeftForeArm", "LeftHand", "LeftArm") > 0.9
    tris = mesh["tris"]
    skin_old = old[tris].all(1) & (mesh["pos"][tris][:, :, 2].min(1) > BANDAGE_Z)
    # 2. Tissu isolé : un triangle à cheval sur la cape et le corps passe entier à la cape (sommets doublés)
    cloth = cape_mask(mesh["pos"], tris, share("RightArm", "RightForeArm", "RightHand", "RightShoulder"))
    cloth &= ~old
    # Lamelle basse de l'épaulière : grise, pas du tissu (restée au buste, elle se repliait quand le bras avançait)
    rgb = _albedo(gltf, views)(mesh["uv"])
    grey = (np.ptp(rgb, axis=1) < GREY_SPREAD) & (mesh["pos"][:, 2] > LINING[1])
    u, w = _weld(mesh["pos"])
    vote = np.bincount(w, grey) / np.bincount(w)
    link = np.r_[tris[:, :2], tris[:, 1:], tris[:, [2, 0]]]
    for _ in range(3):                       # vote des voisins : pas de sommet isolé, donc pas de déchirure
        around = np.bincount(w[link[:, 0]], vote[w[link[:, 1]]], len(u)) + np.bincount(w[link[:, 1]], vote[w[link[:, 0]]], len(u))
        count = np.bincount(w[link[:, 0]], minlength=len(u)) + np.bincount(w[link[:, 1]], minlength=len(u))
        vote = 0.5 * vote + 0.5 * around / np.maximum(count, 1)
    plate_low = cloth & (vote[w] > 0.5) & (mesh["pos"][:, 2] > LINING[1])
    print("lamelle basse rendue à l'épaulière : %d sommets" % plate_low.sum())
    cloth &= ~plate_low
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

    limb_skin = np.r_[old, np.zeros(len(twin_src), bool)] & (mesh["pos"][:, 2] < LINING[1])   # plus haut : reste de manche
    tris, origin = clean_lining(mesh, tris, ~cloth & ~limb_skin, limb_skin, gltf, views)
    cloth = cloth[origin]

    # 3. Poids : haut fixe (clavicule et buste, plus rien au bras), puis chaînes
    base = len(names)
    full = np.zeros((len(mesh["pos"]), base + len(ORDER) * BONES_PER_CHAIN))
    np.add.at(full, (np.arange(len(full))[:, None], mesh["joints"]), mesh["weights"])
    share_old = limb_skin[origin]
    # Doublure et lamelle basse : peintes par morceaux sur le buste, elles passent entières à l'épaule
    q = mesh["pos"]
    shell = np.flatnonzero(~cloth & ~share_old & (q[:, 1] > 0.05) & (q[:, 2] > LINING[1]) & (q[:, 2] < LINING[2]))
    k = np.clip((q[shell, 1] - 0.05) / 0.04, 0, 1)[:, None]
    moved = full[shell] * k
    full[shell] -= moved
    full[shell, idx["LeftShoulder"]] += moved.sum(1)
    # Épaulière : elle tient à la clavicule et accompagne le bras de plus en plus vers son bord bas (sinon il la traverse)
    stay = np.flatnonzero(~cloth & (full[:, [idx["LeftArm"], idx["LeftShoulder"]]].sum(1) > 0))
    pz, py = mesh["pos"][stay, 2], mesh["pos"][stay, 1]
    follow = np.interp(-pz, [-PLATE_Z[0], -PLATE_Z[1]], PLATE_ARM_SHARE) * np.clip((py - PLATE_Y[0]) / (PLATE_Y[1] - PLATE_Y[0]), 0, 1)
    follow = np.where(share_old[stay], 1.0, follow)          # le bras lui-même garde ses poids
    pair = full[np.ix_(stay, [idx["LeftArm"], idx["LeftShoulder"]])].sum(1)
    pair = np.where(share_old[stay], full[stay, idx["LeftArm"]], pair)
    full[stay, idx["LeftShoulder"]] = np.where(share_old[stay], full[stay, idx["LeftShoulder"]], pair * (1 - follow))
    full[stay, idx["LeftArm"]] = pair * follow
    smoothed = smooth_shoulder(full, mesh["pos"], ~cloth & ~share_old)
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
    touched = np.unique(np.r_[c, stay, smoothed, plate, glove])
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
