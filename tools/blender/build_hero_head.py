"""Nouvelle tête d'un héros, modélisée à partir d'un visage humain propre (MakeHuman, CC0) et du splash art
(2026-11-14, demande de Juan David : « remodélise le modèle 3D sur Blender, regarde à quoi ressemble le splash art »,
« les cheveux doivent être des cheveux, pas de la peau »).

L'ancienne tête du générateur (relief cabossé, cheveux en éclats, texture morcelée) est retirée du GLB et remplacée par :
  1. une tête et un cou MakeHuman (mh_head.py), posés sur l'os de la tête du héros (cou sur l'os du cou, yeux à
     `eye_height`) ;
  2. un visage ajusté au dessin : les 68 repères du visage (OpenCV LBF) du relief sont amenés sur ceux de la planche
     (plaque mince, dans le plan de face, lissée) : le nez, les yeux et la bouche du relief sont sous ceux du dessin ;
  3. des globes oculaires ;
  4. une texture à elle : la planche projetée de face sur les UV propres de la tête, le reste (tempes, nuque) prolongé
     depuis les bords peints ; la corruption lumineuse est reprise en émission ;
  5. une coiffure en grosses mèches peignées d'après le splash art (hair_locks.py : frange, couronne, côtés, nuque,
     épis, sur un volume de chevelure continu), avec sa texture de mèches ; aperçu rapide : preview_hair.py ;
  6. des poids de peau : la tête suit l'os de la tête, le cou reprend les poids de l'ancien cou.
Le squelette et les animations ne changent pas (glb_edit.py, sans export Blender).

Lancement (racine du dépôt) :
    python3 tools/blender/build_hero_head.py <héros> <dossier de contrôle> --source <glb d'origine> [--apply]
Réglages : tools/blender/reproject/hero_heads/<héros>.json. MPFB_DATA : voir mh_head.py.
"""
import json
import os
import sys

import cv2
import numpy as np
from scipy.interpolate import RBFInterpolator
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from align_faces import Front, landmarks  # noqa: E402
from glb_edit import Glb, webp_bytes  # noqa: E402
from glb_mesh import joint_weight  # noqa: E402
import hair_locks  # noqa: E402
from mh_head import load_head  # noqa: E402
from rebuild_head import FRONT, Skinned, from_blender, to_blender  # noqa: E402
from reproject import bake, geometry  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def vertex_normals(pos, tris):
    p = pos[tris]
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    acc = np.zeros_like(pos)
    for k in range(3):
        np.add.at(acc, tris[:, k], n)
    # coutures d'UV : les sommets au même endroit partagent leur normale
    key = np.round(pos * 1e5).astype(np.int64)
    _, inv = np.unique(key, axis=0, return_inverse=True)
    inv = inv.reshape(-1)
    shared = np.zeros((inv.max() + 1, 3))
    np.add.at(shared, inv, acc)
    acc = shared[inv]
    return acc / (np.linalg.norm(acc, axis=1, keepdims=True) + 1e-12)


def front_view(pos, tris, nrm=None, sel=None):
    nrm = vertex_normals(pos, tris) if nrm is None else nrm
    t = tris if sel is None else tris[sel]
    f = Front(to_blender(pos[t]), to_blender(nrm[t]))
    return f


def px_to_world(f, pts):
    """Pixels du rendu de face -> points 3D sur la surface (profondeur du rendu)."""
    x = f.lo[0] + pts[:, 0] / f.scale
    z = f.hi[1] - pts[:, 1] / f.scale
    xi = np.clip(pts[:, 0].astype(int), 0, f.w - 1)
    yi = np.clip(pts[:, 1].astype(int), 0, f.h - 1)
    return from_blender(np.stack([x, f.depth[yi, xi], z], 1))


class HeadSurface:
    """Surface de la tête : point le plus proche et normale (retrait de l'ancien crâne sous la nouvelle tête)."""

    def __init__(self, pos, nrm):
        self.pos, self.nrm = pos, nrm
        self.tree = cKDTree(pos)


def build(hero, out_dir, source, apply=False):
    cfg = json.load(open(os.path.join(ROOT, "tools/blender/reproject/hero_heads", hero + ".json"), encoding="utf-8"))
    os.makedirs(out_dir, exist_ok=True)
    glb_path = os.path.join(ROOT, cfg["glb"])
    glb = Glb.load(source or glb_path)
    body = Skinned(glb, cfg["mesh"])
    jw = {"joint_names": body.joint_names, "joints": body.joints, "weights": body.weights}
    head_w = joint_weight(jw, cfg.get("head_bones", ["Head"]))
    old_head = (head_w[body.tris] >= cfg.get("remove_head_weight", 0.5)).all(1)

    # --- 1. tête MakeHuman posée sur le squelette ----------------------------------------------------------------
    mh = load_head(cfg["makehuman"])
    neck_bone = glb.world_matrix(glb.node_index(cfg["neck_bone"]))[:3, 3]
    s = cfg.get("scale", 1.0)
    eye_mid = mh.eyes.mean(0)
    offset = np.array([neck_bone[0] - mh.joints["joint-neck"][0] * s,
                       cfg["eye_height"] - eye_mid[1] * s,
                       neck_bone[2] + cfg.get("neck_forward", 0.0) - mh.joints["joint-neck"][2] * s])
    pos = mh.pos * s + offset
    eyes = mh.eyes * s + offset
    tris = mh.tris
    nrm = vertex_normals(pos, tris)

    # --- 2. visage ajusté au dessin -----------------------------------------------------------------------------
    f0 = front_view(pos, tris, nrm)
    geo = landmarks(f0.clay, pick="largest", min_size=60)
    ref = cv2.imread(os.path.join(ROOT, cfg["reference"]))
    ref_pts = landmarks(ref, box=cfg["reference_face_box"])
    sim, _ = cv2.estimateAffinePartial2D(ref_pts, geo)
    drawn = cv2.transform(ref_pts[None], sim)[0]
    # ajustement par trait : chaque trait du relief (yeux, sourcils, nez, bouche) est déplacé en bloc sous le trait
    # dessiné, sans changer sa forme (déformer les paupières ou les lèvres abîme le relief) ; le contour de la
    # mâchoire du dessin (souvent caché par les cheveux) n'est pas suivi : la forme de la tête vient des cibles
    target = geo.copy()
    for a, b in [(17, 22), (22, 27), (27, 36), (36, 42), (42, 48), (48, 68)]:
        target[a:b] = geo[a:b] + (drawn[a:b].mean(0) - geo[a:b].mean(0))
    fit = cfg.get("fit", 1.0)
    center = geo.mean(0)
    iod = float(np.linalg.norm(geo[36:42].mean(0) - geo[42:48].mean(0)))
    ring = np.array([center + iod * 2.6 * np.array([np.cos(a), np.sin(a)]) for a in np.linspace(0, 2 * np.pi, 24, endpoint=False)])
    feat = slice(17, 68)
    field = RBFInterpolator(np.vstack([geo[feat], geo[[0, 4, 8, 12, 16]], ring]),
                            np.vstack([(target[feat] - geo[feat]) * fit, np.zeros((5, 2)), np.zeros_like(ring)]),
                            kernel="thin_plate_spline", smoothing=cfg.get("fit_smoothing", 30.0))
    pix = f0.to_px(to_blender(pos))
    disp = field(pix) / f0.scale
    # seulement le devant du visage (pas l'arrière du crâne, qui a le même x, y vu de face)
    front_w = np.clip((nrm @ FRONT + 0.1) / 0.5, 0, 1) * np.clip((pos[:, 2] - (eyes[:, 2].mean() - 0.09)) / 0.04, 0, 1)
    pos = pos.copy()
    pos[:, 0] += disp[:, 0] * front_w
    pos[:, 1] -= disp[:, 1] * front_w
    nrm = vertex_normals(pos, tris)
    f1 = front_view(pos, tris, nrm)
    geo1 = landmarks(f1.clay, pick="largest", min_size=60)
    err = np.linalg.norm((geo1 - drawn)[17:], axis=1) / f1.scale * 1000
    print("%s : traits du relief / du dessin : %.1f mm en moyenne avant, %.1f mm après" % (
        hero, (np.linalg.norm((drawn - geo)[17:], axis=1) / f0.scale * 1000).mean(), err.mean()))
    ctrl = f1.clay.copy()
    for x, y in cv2.transform(ref_pts[None], sim)[0]:
        cv2.circle(ctrl, (int(x), int(y)), 3, (0, 0, 255), -1)
    for x, y in geo1:
        cv2.circle(ctrl, (int(x), int(y)), 2, (0, 170, 0), -1)
    cv2.imwrite(os.path.join(out_dir, hero + "_tete_reperes.png"), ctrl)
    # les globes oculaires suivent leur paupière
    eye_px = f0.to_px(to_blender(eyes))
    eye_disp = field(eye_px) / f0.scale
    eyes = eyes.copy()
    eyes[:, 0] += eye_disp[:, 0]
    eyes[:, 1] -= eye_disp[:, 1]

    # --- 3. globes oculaires -----------------------------------------------------------------------------------
    radius = cfg.get("eye_radius", 0.0118)
    eyes[:, 2] -= cfg.get("eye_back", 0.0)       # globes un peu en retrait : ils ne percent pas la paupière
    eye_pos, eye_tris, eye_uv = [], [], []
    rings, segs = 10, 16
    for e, c in enumerate(eyes):
        base = len(eye_pos)
        for i in range(rings + 1):
            th = np.pi * i / rings
            for j in range(segs + 1):
                ph = 2 * np.pi * j / segs
                d = np.array([np.sin(th) * np.sin(ph), np.cos(th), np.sin(th) * np.cos(ph)])
                eye_pos.append(c + d * radius)
                eye_uv.append((j / segs, i / rings))
        for i in range(rings):
            for j in range(segs):
                a0 = base + i * (segs + 1) + j
                a1, b0 = a0 + 1, a0 + segs + 1
                eye_tris += [(a0, b0, a1), (a1, b0, b0 + 1)]
    eye_pos, eye_tris = np.array(eye_pos), np.array(eye_tris, np.int64)
    eye_nrm = np.vstack([(eye_pos[:len(eye_pos) // 2] - eyes[0]), (eye_pos[len(eye_pos) // 2:] - eyes[1])]) / radius

    # --- 4. texture : UV propres de la tête (place réservée aux yeux en bas) ---------------------------------
    size = cfg.get("texture", 2048)
    # UV sphériques autour du centre du crâne (le visage d'un seul tenant, au milieu de la texture) ; couture dans
    # la nuque, sous les cheveux : les triangles qui la chevauchent passent du même côté
    skull = eyes.mean(0) + np.array([0.0, 0.0, -cfg.get("skull_depth", 0.075)])
    rel = pos - skull
    azim = np.arctan2(rel[:, 0], rel[:, 2])
    elev = np.arcsin(np.clip(rel[:, 1] / (np.linalg.norm(rel, axis=1) + 1e-12), -1, 1))
    eye_band = 0.12
    u = 0.5 + azim / (2 * np.pi)
    v = (elev + np.pi / 2) / np.pi
    wrap = (u[tris].max(1) - u[tris].min(1)) > 0.5
    pos_x, nrm_x, u_x, v_x, tris = list(pos), list(nrm), list(u), list(v), tris.copy()
    for t in np.flatnonzero(wrap):
        for c in range(3):
            i = tris[t, c]
            if u[i] < 0.5:
                pos_x.append(pos[i]); nrm_x.append(nrm[i]); u_x.append(0.999); v_x.append(v[i])
                tris[t, c] = len(pos_x) - 1
    pos, nrm = np.array(pos_x), np.array(nrm_x)
    uv = np.stack([np.array(u_x), eye_band + 0.005 + np.array(v_x) * (1 - eye_band - 0.01)], 1)
    eye_uv = np.array(eye_uv)
    n_eye = len(eye_uv) // 2
    eye_uv = np.vstack([eye_uv[:n_eye] * [0.1, 0.1] + [0.02, 0.01], eye_uv[n_eye:] * [0.1, 0.1] + [0.14, 0.01]])
    all_pos = np.vstack([pos, eye_pos])
    all_nrm = np.vstack([nrm, eye_nrm])
    all_uv = np.vstack([uv, eye_uv])
    all_tris = np.vstack([tris, eye_tris + len(pos)])
    # UV qui se recouvrent (intérieur des paupières et de la bouche, derrière le globe ; dos de l'oreille) : les
    # faces visibles de face sont tracées en dernier et gardent leurs texels ; les faces cachées (orbite derrière le
    # globe) les cèdent. Sans cela, l'intérieur de la paupière prenait des morceaux de l'œil peint (tache sur l'œil).
    f_all = Front(to_blender(all_pos[all_tris]), to_blender(all_nrm[all_tris]))
    cen_b = to_blender(all_pos[all_tris].mean(1))
    cpx = f_all.to_px(cen_b)
    cxi = np.clip(np.round(cpx[:, 0]).astype(int), 0, f_all.w - 1)
    cyi = np.clip(np.round(cpx[:, 1]).astype(int), 0, f_all.h - 1)
    visible_front = cen_b[:, 1] <= f_all.depth[cyi, cxi] + cfg.get("depth_tolerance", 0.004)
    is_eyeball = np.r_[np.zeros(len(tris), bool), np.ones(len(eye_tris), bool)]
    priority = visible_front * 2.0 + (all_nrm[all_tris].mean(1) @ FRONT) - is_eyeball * 4.0
    order = np.argsort(priority, kind="stable")
    md = geometry.MeshData("tete", to_blender(all_pos[all_tris[order]]).astype(np.float32),
                           to_blender(all_nrm[all_tris[order]]).astype(np.float32),
                           all_uv[all_tris[order]].astype(np.float32), "")
    texels = bake.Texels(md, size)
    # projection de la planche de face (vue du rendu f1, recalée sur la planche par la similitude)
    tpx = f_all.to_px(texels.pos)
    shift = np.array([(f_all.lo[0] - f1.lo[0]) * f1.scale, (f1.hi[1] - f_all.hi[1]) * f1.scale])
    inv = cv2.invertAffineTransform(sim)
    clay_px = tpx + shift
    rp = clay_px @ inv[:, :2].T + inv[:, 2]
    # reste de l'écart trait par trait (le relief n'est déplacé qu'en partie, pour ne pas froisser les paupières) :
    # la planche est déformée en douceur pour que ses traits tombent exactement sur ceux du relief
    base_at_geo = geo1 @ inv[:, :2].T + inv[:, 2]
    corr_pts = np.vstack([geo1[17:], ring])
    corr_val = np.vstack([ref_pts[17:] - base_at_geo[17:], np.zeros_like(ring)])
    tex_field = RBFInterpolator(corr_pts, corr_val, kernel="thin_plate_spline", smoothing=cfg.get("texture_smoothing", 5.0))
    rp = rp + tex_field(clay_px)
    color = bake.sample_at(ref.astype(np.float32), rp[:, 0], rp[:, 1]).reshape(-1, 3)
    from reproject import views
    figure = views.figure_mask(ref, cfg.get("mask_threshold", 26.0)).astype(np.float32)
    figure = cv2.erode(figure, np.ones((5, 5), np.uint8))
    in_fig = bake.sample_at(figure, rp[:, 0], rp[:, 1]).reshape(-1)
    xi = np.clip(np.round(tpx[:, 0]).astype(int), 0, f_all.w - 1)
    yi = np.clip(np.round(tpx[:, 1]).astype(int), 0, f_all.h - 1)
    seen = texels.pos[:, 1] <= f_all.depth[yi, xi] + cfg.get("depth_tolerance", 0.004)
    lo_f, hi_f = cfg.get("facing", [0.1, 0.45])
    facing = np.clip((-texels.nrm[:, 1] - lo_f) / (hi_f - lo_f), 0, 1)
    inside = (rp[:, 0] >= 0) & (rp[:, 0] < ref.shape[1]) & (rp[:, 1] >= 0) & (rp[:, 1] < ref.shape[0])
    # le cou et le col de la planche ne sont pas peints sur le cou (col, épaulière) : projection jusqu'au menton
    chin_y = px_to_world(f1, geo1[8:9])[0, 1]
    above = np.clip((from_blender(texels.pos)[:, 1] - (chin_y - cfg.get("below_chin", 0.01))) / 0.015, 0, 1)
    conf = np.where(seen & inside, facing * in_fig * above, 0.0).astype(np.float32)
    filled = bake.fill_from_neighbours(texels, color.astype(np.float32), conf, np.zeros_like(color, np.float32),
                                       floor=cfg.get("confidence_floor", 0.5), k=16)
    atlas, _ = bake.write_atlas(texels, filled, padding=16)
    if "darken_hue" in cfg:
        # corruption : la peau bleu-vert du dessin est assombrie, seules les fissures et l'œil restent clairs (splash)
        dh = cfg["darken_hue"]
        hsv = cv2.cvtColor(atlas, cv2.COLOR_BGR2HSV).astype(np.float32)
        lo_h, hi_h = dh["hue"]
        teal = (hsv[..., 0] >= lo_h) & (hsv[..., 0] <= hi_h) & (hsv[..., 1] > dh.get("min_saturation", 60))
        dim = np.clip((dh.get("keep_above_value", 200) - hsv[..., 2]) / 40.0, 0, 1)
        factor = 1.0 - (1.0 - dh["factor"]) * dim * teal
        atlas = np.clip(atlas.astype(np.float32) * factor[..., None], 0, 255).astype(np.uint8)
    cv2.imwrite(os.path.join(out_dir, hero + "_tete_albedo.png"), atlas)
    emission = None
    if "emission" in cfg:
        e = cfg["emission"]
        emission, _ = bake.emission_map(atlas, e["hue"], e["min_saturation"], e["min_value"], fill=e.get("fill", 0.0))
    print("%s : texture de la tête %d px, %d texels peints depuis la planche" % (hero, size, int((conf > 0.5).sum())))

    # --- 5. cheveux ------------------------------------------------------------------------------------------
    hair = None
    if "hair" in cfg:
        rng = np.random.default_rng(cfg["hair"].get("seed", 1))
        hair, strands, _ = hair_locks.build(cfg["hair"], pos, nrm, tris, rng)
        print("%s : %d mèches, %d triangles de cheveux" % (hero, len(strands), len(hair[3])))
    # tête seule (repère du héros) : sert à travailler la coiffure sans tout reconstruire (preview_hair.py)
    np.savez(os.path.join(out_dir, hero + "_tete.npz"), pos=pos, nrm=nrm, tris=tris, all_pos=all_pos, all_nrm=all_nrm,
             all_uv=all_uv, all_tris=all_tris, eye_pos=eye_pos, eye_tris=eye_tris,
             hair_pos=hair[0] if hair else np.zeros((0, 3)), hair_tris=hair[3] if hair else np.zeros((0, 3), np.int64))
    if not apply:
        return

    # --- 6. écriture du GLB ----------------------------------------------------------------------------------
    g = glb.json
    names = body.joint_names
    head_j = next(i for i, n in enumerate(names) if n.split(":")[-1] == cfg.get("head_joint", "Head"))
    neck_y, neck_z = neck_bone[1], neck_bone[2]
    old_v = np.unique(body.tris[~old_head])
    tree = cKDTree(body.world[old_v])

    def skin(world, head_only=False):
        n = len(world)
        joints = np.zeros((n, 4), np.int64)
        weights = np.zeros((n, 4))
        if head_only:
            joints[:, 0] = head_j
            weights[:, 0] = 1.0
            return joints, weights
        lift = world[:, 1] + 0.5 * np.maximum(0.0, world[:, 2] - neck_z)
        wh = np.clip((lift - (neck_y + cfg.get("head_from", 0.005))) / cfg.get("head_blend", 0.04), 0, 1)
        wh = wh * wh * (3 - 2 * wh)
        _, nn = tree.query(world)
        src = old_v[nn]
        for r in range(n):
            acc = {}
            for jj, ww in zip(body.joints[src[r]], body.weights[src[r]]):
                if ww > 0 and jj != head_j:
                    acc[jj] = acc.get(jj, 0.0) + ww
            tot = sum(acc.values())
            items = [(head_j, wh[r])] + [(jj, (1 - wh[r]) * ww / tot) for jj, ww in acc.items()] if tot > 0 \
                else [(head_j, 1.0)]
            items = sorted(items, key=lambda x: -x[1])[:4]
            sw = sum(w for _, w in items)
            for c, (jj, ww) in enumerate(items):
                joints[r, c] = jj
                weights[r, c] = ww / sw
        return joints, weights

    inv_bind = accessor_inv_bind(glb, body)

    def to_local(world, normals, joints, weights):
        mats = np.einsum("nk,nkij->nij", weights, inv_bind[joints])
        inv_m = np.linalg.inv(mats)
        local = np.einsum("nij,nj->ni", inv_m[:, :3, :3], world) + inv_m[:, :3, 3]
        ln = np.einsum("nij,nj->ni", inv_m[:, :3, :3], normals)
        ln /= np.linalg.norm(ln, axis=1, keepdims=True) + 1e-12
        return local, ln

    material = g["materials"][body.material]

    def add_material(name, base_png, emissive_png=None, double=False):
        mat = {"name": name, "pbrMetallicRoughness": {"metallicFactor": 0.0, "roughnessFactor": 0.8},
               "doubleSided": double}
        index = glb.add_material(mat)
        glb.set_texture(name, "baseColor", base_png, name.lower() + "_albedo")
        if emissive_png is not None:
            glb.set_texture(name, "emissive", emissive_png, name.lower() + "_emission")
            mat["emissiveFactor"] = [1.0, 1.0, 1.0]
            strength = material.get("extensions", {}).get("KHR_materials_emissive_strength")
            if strength:
                glb.set_emissive_strength(name, strength["emissiveStrength"])
        return index

    def add_primitive(world, normals, uvs, faces, mat_index, head_only):
        joints, weights = skin(world, head_only)
        local, ln = to_local(world, normals, joints, weights)
        uv_gltf = np.stack([uvs[:, 0], 1.0 - uvs[:, 1]], 1)
        g["meshes"][body.mesh_index]["primitives"].append({
            "attributes": {
                "POSITION": glb._add_accessor(local.astype(np.float32), 34962, True),
                "NORMAL": glb._add_accessor(ln.astype(np.float32), 34962),
                "TEXCOORD_0": glb._add_accessor(uv_gltf.astype(np.float32), 34962),
                "JOINTS_0": glb._add_accessor(joints.astype(np.uint16), 34962),
                "WEIGHTS_0": glb._add_accessor(weights.astype(np.float32), 34962),
            },
            "indices": glb._add_accessor(faces.reshape(-1).astype(np.uint32), 34963),
            "material": mat_index,
        })

    # ancienne tête retirée (et ce qui resterait de l'ancien crâne sous la nouvelle tête)
    surf = HeadSurface(pos, nrm)
    cen = body.world[body.tris].mean(1)
    d, i = surf.tree.query(cen)
    inside = ((cen - pos[i]) * nrm[i]).sum(1) < cfg.get("inside_tolerance", 0.003)
    remove = old_head | ((cen[:, 1] > neck_y + 0.03) & inside & (d < 0.06))
    body.prim["indices"] = glb._add_accessor(body.tris[~remove].reshape(-1).astype(np.uint32), 34963)
    tete = add_material(cfg.get("head_material", "Tete"), webp_bytes(atlas, 92),
                        webp_bytes(emission, 92) if emission is not None else None)
    add_primitive(all_pos, all_nrm, all_uv, all_tris, tete, head_only=False)
    if hair is not None:
        cheveux = add_material("Cheveux", webp_bytes(hair_locks.texture(cfg["hair"]), 92), double=True)
        add_primitive(hair[0], hair[1], hair[2], hair[3], cheveux, head_only=True)
    glb.save(glb_path)
    print("%s : %d triangles de l'ancienne tête retirés ; ÉCRIT %s" % (hero, int(remove.sum()), cfg["glb"]))


def accessor_inv_bind(glb, body):
    """Matrices (monde au repos × inverse de liaison) de chaque articulation de la peau du maillage."""
    from glb_mesh import accessor
    g = glb.json
    node = next(n for n in g["nodes"] if n.get("mesh") == body.mesh_index and "skin" in n)
    skin = g["skins"][node["skin"]]
    inv_b = accessor(glb, skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    world = np.stack([glb.world_matrix(j) for j in skin["joints"]])
    return world @ inv_b


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    src = sys.argv[sys.argv.index("--source") + 1] if "--source" in sys.argv else None
    if src in args:
        args.remove(src)
    build(args[0], args[1], src, "--apply" in sys.argv)
