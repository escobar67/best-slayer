"""Recale le visage peint des héros sur le relief de leur modèle 3D (2026-11-14, retour de Juan David : « les nez des
persos ne sont pas calés sur les nez du modèle 3D »).

Cause : `reproject_reference.py` cale chaque planche sur la silhouette entière du corps ; à l'échelle du visage,
l'écart reste de plusieurs millimètres et les traits peints (yeux, nez, bouche) tombent à côté du relief.
Méthode, pour la zone du visage seulement (le reste de la texture ne bouge pas) :
  1. rendu « argile » de la tête de face (ombrage par les normales), au repos ;
  2. 68 repères du visage (OpenCV LBF) sur ce rendu et sur le visage de la planche de référence ;
  3. déformation par triangles de la planche pour amener ses repères sur ceux du relief ;
  4. chaque texel du visage tourné vers l'avant reçoit la couleur de la planche déformée, en fondu vers les bords
     (enveloppe des repères élargie) et vers les flancs ;
  5. l'émission (fissures du Fantassin) est recalculée sur la même zone.
Ne touche ni au maillage, ni aux UV, ni au squelette, ni aux animations (glb_edit.py). La zone du visage est
réécrite à partir de la planche : relancer l'outil sur un modèle déjà recalé redonne à peu près le même visage.
Sévère : relancer après toute reconstruction par build_severe.py (voir sa docstring).

Lancement (racine du dépôt) : python3 tools/blender/align_faces.py <héros> <dossier de contrôle> [--apply]
Modèles de repères (non versionnés, téléchargés une fois) : LBF_MODEL et HAAR_MODEL ci-dessous.
"""
import json
import os
import sys

import cv2
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glb_edit import Glb, webp_bytes  # noqa: E402
from glb_mesh import image_of  # noqa: E402
from reproject import bake, geometry, views  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
## https://raw.githubusercontent.com/kurnianggoro/GSOC2017/master/data/lbfmodel.yaml
LBF_MODEL = os.environ.get("LBF_MODEL", "/tmp/sp/lbfmodel.yaml")
## https://raw.githubusercontent.com/opencv/opencv/4.x/data/haarcascades/haarcascade_frontalface_default.xml
HAAR_MODEL = os.environ.get("HAAR_MODEL", "/tmp/sp/haar_face.xml")
PX_PER_M = 4200.0
LIGHT = np.array([-0.35, -0.75, 0.55])   # vers la lumière : devant, un peu au-dessus et à gauche (repère Blender)


def _detector():
    casc = cv2.CascadeClassifier(HAAR_MODEL)
    marks = cv2.face.createFacemarkLBF()
    marks.loadModel(LBF_MODEL)
    return casc, marks


def landmarks(image_bgr, pick="top", min_size=24, box=None):
    """68 repères (68, 2) du visage le plus haut ou le plus grand de l'image (ou de la zone `box` [x0, y0, x1, y1])."""
    if box is not None:
        x0, y0, x1, y1 = box
        pts = landmarks(image_bgr[y0:y1, x0:x1], "largest", min_size)
        return pts + np.float32([x0, y0])
    casc, marks = _detector()
    gray = cv2.cvtColor(image_bgr, cv2.COLOR_BGR2GRAY)
    faces = casc.detectMultiScale(gray, 1.05, 3, minSize=(min_size, min_size))
    if len(faces) == 0:
        raise SystemExit("aucun visage détecté")
    if pick == "top":
        big = max(f[2] for f in faces)
        faces = [f for f in faces if f[2] >= big * 0.5]
        face = min(faces, key=lambda f: f[1])
    else:
        face = max(faces, key=lambda f: f[2] * f[3])
    ok, found = marks.fit(gray, np.array([face]))
    return np.array(found[0]).reshape(-1, 2).astype(np.float32)


class Front:
    """Rendu orthographique de face (caméra vers +Y) d'un ensemble de triangles : profondeur et normales."""

    def __init__(self, pos, nrm, px_per_m=PX_PER_M, margin=0.03):
        uv = pos[..., [0, 2]]
        self.lo = uv.reshape(-1, 2).min(0) - margin
        self.hi = uv.reshape(-1, 2).max(0) + margin
        self.scale = px_per_m
        self.w = int(np.ceil((self.hi[0] - self.lo[0]) * px_per_m))
        self.h = int(np.ceil((self.hi[1] - self.lo[1]) * px_per_m))
        pix = self.to_px(pos)
        ids = np.full((self.h, self.w), -1, np.int32)
        for i in np.argsort(-pos[..., 1].mean(1)):            # du plus loin au plus près
            cv2.fillConvexPoly(ids, np.round(pix[i] * 16).astype(np.int32), int(i), shift=4)
        self.ids = ids
        ys, xs = np.nonzero(ids >= 0)
        tri = ids[ys, xs]
        a, b, c = pix[tri, 0], pix[tri, 1], pix[tri, 2]
        p = np.stack([xs, ys], 1).astype(np.float32)
        v0, v1, v2 = b - a, c - a, p - a
        d00, d01, d11 = (v0 * v0).sum(1), (v0 * v1).sum(1), (v1 * v1).sum(1)
        d20, d21 = (v2 * v0).sum(1), (v2 * v1).sum(1)
        den = d00 * d11 - d01 * d01
        den[np.abs(den) < 1e-12] = 1e-12
        w1 = np.clip((d11 * d20 - d01 * d21) / den, 0, 1)
        w2 = np.clip((d00 * d21 - d01 * d20) / den, 0, 1)
        w0 = np.clip(1 - w1 - w2, 0, 1)
        bary = np.stack([w0, w1, w2], 1)[:, :, None]
        n = (nrm[tri] * bary).sum(1)
        n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
        self.depth = np.full((self.h, self.w), np.inf, np.float32)
        self.depth[ys, xs] = (pos[tri, :, 1] * bary[..., 0]).sum(1)
        light = LIGHT / np.linalg.norm(LIGHT)
        shade = np.clip(n @ light, 0, 1) * 0.8 + 0.2
        clay = np.full((self.h, self.w), 235, np.float32)
        clay[ys, xs] = shade * 200 + 20
        self.clay = cv2.cvtColor(clay.astype(np.uint8), cv2.COLOR_GRAY2BGR)

    def to_px(self, pos):
        x = (pos[..., 0] - self.lo[0]) * self.scale
        y = (self.hi[1] - pos[..., 2]) * self.scale
        return np.stack([x, y], -1)


def piecewise_warp(src, src_pts, dst_pts, shape):
    """Déforme `src` pour amener `src_pts` sur `dst_pts` (triangles de Delaunay sur `dst_pts`) dans une image `shape`."""
    out = np.zeros(shape[:2] + (3,), np.float32)
    weight = np.zeros(shape[:2], np.float32)
    rect = (0, 0, shape[1], shape[0])
    subdiv = cv2.Subdiv2D(rect)
    inside = [(float(np.clip(x, 0, shape[1] - 1)), float(np.clip(y, 0, shape[0] - 1))) for x, y in dst_pts]
    pts = np.float32(inside)
    for p in inside:
        subdiv.insert(p)
    for t in subdiv.getTriangleList():
        corners = np.float32(t).reshape(3, 2)
        dist = np.linalg.norm(pts[None, :, :] - corners[:, None, :], axis=2)
        ids = dist.argmin(1)
        if (dist.min(1) > 1.0).any() or len(set(ids.tolist())) < 3:
            continue
        s = np.float32([src_pts[i] for i in ids])
        d = np.float32([inside[i] for i in ids])
        m = cv2.getAffineTransform(s, d)
        warped = cv2.warpAffine(src.astype(np.float32), m, (shape[1], shape[0]), flags=cv2.INTER_CUBIC,
                                borderMode=cv2.BORDER_REFLECT)
        mask = np.zeros(shape[:2], np.uint8)
        cv2.fillConvexPoly(mask, np.round(d).astype(np.int32), 1)
        sel = (mask > 0) & (weight == 0)
        out[sel] = warped[sel]
        weight[sel] = 1
    return out, weight


def _forehead(pts, k):
    """Points du front : chaque repère de sourcil (17 à 26) remonté de `k` fois la distance sourcils - menton."""
    brows = pts[17:27]
    lift = k * (pts[8, 1] - brows[:, 1].mean())
    return brows - np.float32([0.0, lift])


def pad_islands(atlas, texels, pad):
    """Marge des îlots d'UV : chaque pixel hors îlot, à moins de `pad` pixels, prend la couleur du texel le plus proche.
    Sans elle, le filtrage (et les mipmaps, de loin) mélange au bord de chaque petit îlot les restes de l'ancien
    dessin : triangles sombres ou coutures sur des maillages aux UV très morcelées (Sévère)."""
    size = atlas.shape[0]
    inside = np.zeros((size, size), np.uint8)
    inside[texels.ys, texels.xs] = 1
    dist, labels = cv2.distanceTransformWithLabels(1 - inside, cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL)
    ys, xs = np.nonzero(inside)
    lookup_y = np.zeros(labels.max() + 1, np.int32)
    lookup_x = np.zeros(labels.max() + 1, np.int32)
    lookup_y[labels[ys, xs]] = ys
    lookup_x[labels[ys, xs]] = xs
    gy, gx = np.nonzero((inside == 0) & (dist <= pad))
    lab = labels[gy, gx]
    out = atlas.copy()
    out[gy, gx] = atlas[lookup_y[lab], lookup_x[lab]]
    return out


def _ring(points, center, factor):
    return center + (points - center) * factor


def align(hero, out_dir, apply=False):
    cfg = json.load(open(os.path.join(ROOT, "tools/blender/reproject/faces", hero + ".json"), encoding="utf-8"))
    os.makedirs(out_dir, exist_ok=True)
    glb_path = os.path.join(ROOT, cfg["glb"])
    mesh = geometry.load_meshes(glb_path, [cfg["subject"]])[cfg["subject"]]
    top = mesh.pos[..., 2].max()
    upper = (mesh.pos[..., 2] > top - cfg["head_height"]).all(1)
    # axe de la tête : milieu des sommets du haut du crâne ; on ne garde que ce qui est près de cet axe (pas les bras)
    crown = mesh.pos[(mesh.pos[..., 2] > top - 0.06).all(1)]
    axis_x = float(np.median(crown[..., 0])) if len(crown) else 0.0
    near = (np.abs(mesh.pos[..., 0] - axis_x) < cfg.get("head_half_width", 0.16)).all(1)
    head = upper & near & (mesh.nrm[..., 1].mean(1) < 0.3)
    head_all = upper & near & (mesh.pos[..., 2] > top - cfg.get("skin_height", cfg["head_height"])).all(1)
    texel_z_min = top - cfg["head_height"]
    front = Front(mesh.pos[head], mesh.nrm[head])
    cv2.imwrite(os.path.join(out_dir, hero + "_argile.png"), front.clay)
    geo_pts = landmarks(front.clay, pick="largest", min_size=60)
    ref = cv2.imread(os.path.join(ROOT, cfg["reference"]))
    ref_pts = landmarks(ref, box=cfg["reference_face_box"])
    # contrôle : repères sur le relief et sur la planche
    vis = front.clay.copy()
    for x, y in geo_pts:
        cv2.circle(vis, (int(x), int(y)), 3, (0, 200, 0), -1)
    cv2.imwrite(os.path.join(out_dir, hero + "_reperes_relief.png"), vis)
    # front : les repères s'arrêtent aux sourcils ; on ajoute des points au-dessus (jusqu'à la naissance des
    # cheveux) pour que l'ancien dessin du front (sourcils et yeux décalés) soit lui aussi remplacé
    ref_pts = np.vstack([ref_pts, _forehead(ref_pts, cfg.get("forehead", 0.55))])
    geo_pts = np.vstack([geo_pts, _forehead(geo_pts, cfg.get("forehead", 0.55))])
    # cadre élargi autour du visage, transporté par la similitude planche -> relief
    sim, _ = cv2.estimateAffinePartial2D(ref_pts, geo_pts)
    center = geo_pts.mean(0)
    frame = _ring(np.float32(geo_pts[[0, 4, 8, 12, 16] + list(range(68, len(geo_pts)))]), center, 1.45)
    inv = cv2.invertAffineTransform(sim)
    frame_src = frame @ inv[:, :2].T + inv[:, 2]
    src = np.vstack([ref_pts, frame_src])
    dst = np.vstack([geo_pts, frame])
    warped, covered = piecewise_warp(ref, src, dst, front.clay.shape)
    # le fond gris de la planche (au-dessus du crâne, autour des oreilles) n'est jamais repeint sur le modèle
    figure = views.figure_mask(ref, cfg.get("mask_threshold", 26.0)).astype(np.float32)
    # le liseré clair du détourage (bord des oreilles) est rogné lui aussi
    k = int(cfg.get("mask_erode", 3))
    figure = cv2.erode(figure, np.ones((k, k), np.uint8))
    fig_w, _ = piecewise_warp(np.dstack([figure * 255.0] * 3), src, dst, front.clay.shape)
    covered = covered * cv2.GaussianBlur(fig_w[..., 0] / 255.0, (0, 0), 3.0)
    preview = np.where(covered[..., None] > 0, warped, front.clay.astype(np.float32)).astype(np.uint8)
    cv2.imwrite(os.path.join(out_dir, hero + "_planche_calee.png"), preview)
    # zone du visage : enveloppe des repères élargie, en fondu
    hull = cv2.convexHull(_ring(geo_pts, center, cfg.get("hull_scale", 1.25)).astype(np.int32))
    zone = np.zeros(front.clay.shape[:2], np.float32)
    cv2.fillConvexPoly(zone, hull, 1.0)
    if "chin_cut" in cfg:
        # rien sous le menton (col montant de Sévère) : la zone s'arrête un peu sous le repère du menton
        chin = geo_pts[8, 1] + cfg["chin_cut"] * (geo_pts[8, 1] - geo_pts[17:27, 1].mean())
        zone[int(max(chin, 0)):, :] = 0.0
    feather = cfg.get("feather_px", 22)
    zone = cv2.GaussianBlur(zone, (0, 0), feather)
    if cfg.get("fill_outside"):
        # crâne plus haut que celui de la planche (Sévère) : la peau du front est prolongée jusqu'en haut de la zone
        # (inpainting), pour effacer l'ancien dessin décalé au lieu de le garder au-dessus du nouveau visage
        hole = ((zone > 0.02) & (covered < 0.5)).astype(np.uint8)
        small = cv2.resize(np.clip(warped, 0, 255).astype(np.uint8), None, fx=0.25, fy=0.25, interpolation=cv2.INTER_AREA)
        small_hole = cv2.resize(hole, small.shape[1::-1], interpolation=cv2.INTER_NEAREST)
        filled = cv2.inpaint(small, small_hole, 9, cv2.INPAINT_TELEA)
        filled = cv2.resize(filled, warped.shape[1::-1], interpolation=cv2.INTER_CUBIC).astype(np.float32)
        warped = np.where(covered[..., None] >= 0.5, warped, filled)
        covered = np.maximum(covered, (zone > 0.02).astype(np.float32))
        cv2.imwrite(os.path.join(out_dir, hero + "_planche_completee.png"), np.clip(warped, 0, 255).astype(np.uint8))
    # texels de la tête vus de face
    atlas_glb = Glb.load(glb_path)
    material = cfg.get("material", 0)
    atlas = cv2.cvtColor(image_of(atlas_glb, material)[..., :3], cv2.COLOR_RGB2BGR).astype(np.float32)
    size = atlas.shape[0]
    # UV qui se chevauchent : un texel partagé par plusieurs faces revient à la dernière dessinée ; les faces du
    # visage tournées vers l'avant passent en dernier pour gagner leurs texels (sinon triangle étranger sur le front)
    priority = np.where(head_all, -mesh.nrm[..., 1].mean(1), -2.0)
    order = np.argsort(priority, kind="stable")
    mesh = geometry.MeshData(mesh.name, mesh.pos[order], mesh.nrm[order], mesh.uv[order], mesh.image_name)
    head_all = head_all[order]
    texels = bake.Texels(mesh, size)
    pix = front.to_px(texels.pos)
    x = np.round(pix[:, 0]).astype(int)
    y = np.round(pix[:, 1]).astype(int)
    on = (x >= 0) & (x < front.w) & (y >= 0) & (y < front.h) & (texels.pos[:, 2] > texel_z_min) \
        & (np.abs(texels.pos[:, 0] - axis_x) < cfg.get("head_half_width", 0.16))
    xi, yi = np.clip(x, 0, front.w - 1), np.clip(y, 0, front.h - 1)
    visible = on & (texels.pos[:, 1] <= front.depth[yi, xi] + cfg.get("depth_tolerance", 0.006))
    lo, hi = cfg.get("facing", [0.15, 0.5])
    facing = np.clip((-texels.nrm[:, 1] - lo) / (hi - lo), 0, 1)
    w = np.where(visible, zone[yi, xi] * facing, 0.0)
    w *= covered[yi, xi]
    color = bake.sample_at(warped, pix[:, 0], pix[:, 1]).reshape(-1, 3)
    old = atlas[texels.ys, texels.xs]
    # teinte : la planche est ramenée à la luminosité moyenne de la peau actuelle (pas de marche au bord de la zone)
    core = w > 0.8
    if core.sum() > 100:
        gain = old[core].mean(0) / np.maximum(color[core].mean(0), 1.0)
        color = color * np.clip(gain, 0.75, 1.3) ** cfg.get("tone_match", 0.6)
    new = old * (1 - w[:, None]) + color * w[:, None]
    atlas[texels.ys, texels.xs] = new
    if cfg.get("collapsed_fill"):
        # faces « unies » (UV ramenées sur un seul point par build_severe.py) : elles prennent la couleur d'un seul
        # texel, souvent un reste de l'ancien dessin (triangle sombre sur le front) ; ce texel reçoit la peau
        skin = color[core].mean(0) if core.sum() > 100 else old.mean(0)
        uvs = mesh.uv[head_all]
        e1, e2 = uvs[:, 1] - uvs[:, 0], uvs[:, 2] - uvs[:, 0]
        area = np.abs(e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]) * size * size * 0.5
        flat = uvs[area < 1.0].mean(1)
        for u, v in flat:
            cv2.circle(atlas, (int(u * size), int((1.0 - v) * size)), 2, skin.tolist(), -1)
        print("%s : %d faces unies repeintes couleur peau" % (hero, len(flat)))
    if cfg.get("fix_triangles"):
        # UV qui se chevauchent (maillage généré puis décimé) : un texel du visage peut appartenir aussi à une autre
        # face du modèle, qui l'a emporté dans l'atlas ; ces triangles du visage gardent alors une couleur étrangère
        # (triangle sombre sur le front de Sévère). Chaque triangle du visage, vu de face, dont la couleur s'écarte
        # nettement de la planche recalée est repeint en entier (et un peu au-delà) de la couleur attendue.
        cen = mesh.pos.mean(1)
        front_facing = (-mesh.nrm[..., 1].mean(1)) > 0.3
        cpix = front.to_px(cen)
        cx = np.clip(np.round(cpix[:, 0]).astype(int), 0, front.w - 1)
        cy = np.clip(np.round(cpix[:, 1]).astype(int), 0, front.h - 1)
        ok = front_facing & (zone[cy, cx] > 0.5) & (covered[cy, cx] > 0.5) & (cen[:, 1] <= front.depth[cy, cx] + 0.01)
        expected = bake.sample_at(warped, cpix[:, 0], cpix[:, 1]).reshape(-1, 3)
        if core.sum() > 100:
            expected = expected * np.clip(gain, 0.75, 1.3) ** cfg.get("tone_match", 0.6)
        uvc = mesh.uv.mean(1)
        ax = np.clip((uvc[:, 0] * size).astype(int), 0, size - 1)
        ay = np.clip(((1.0 - uvc[:, 1]) * size).astype(int), 0, size - 1)
        actual = atlas[ay, ax]
        bad = ok & (np.abs(expected.mean(1) - actual.mean(1)) > cfg.get("triangle_tolerance", 40))
        for i in np.nonzero(bad)[0]:
            pts = np.round(np.stack([mesh.uv[i, :, 0] * size, (1.0 - mesh.uv[i, :, 1]) * size], 1) * 16).astype(np.int32)
            cv2.fillConvexPoly(atlas, pts, expected[i].tolist(), shift=4)
            cv2.polylines(atlas, [pts], True, expected[i].tolist(), 3, shift=4)
        print("%s : %d triangles du visage repeints (UV partagées)" % (hero, int(bad.sum())))
    if "despeckle" in cfg:
        # flancs du visage (aile du nez, joue de profil) : tournés de côté, ils gardent en partie l'ancienne texture,
        # dont les taches sombres de l'ancien dessin décalé (points bruns près du nez de Demain-9). Les petites taches
        # nettement plus sombres que la peau autour sont bouchées (inpainting) ; les grands traits (narines, oreilles,
        # sourcils) dépassent `max_area` et restent.
        d = cfg["despeckle"]
        side = on & (zone[yi, xi] > d.get("min_zone", 0.2)) & (w < d.get("max_weight", 0.8))
        skin = np.zeros(atlas.shape[:2], np.float32)
        skin[texels.ys[side], texels.xs[side]] = 1.0
        lum = atlas.mean(2)
        k = int(d.get("kernel_px", 15))
        local = cv2.blur(lum * skin, (k, k)) / np.maximum(cv2.blur(skin, (k, k)), 1e-3)
        spots = ((skin > 0) & (lum < local - d.get("contrast", 22))).astype(np.uint8)
        count, labels, stats, _ = cv2.connectedComponentsWithStats(spots, connectivity=8)
        small = np.zeros(count, bool)
        small[1:] = stats[1:, cv2.CC_STAT_AREA] <= d.get("max_area_px", 40)
        spots = cv2.dilate(small[labels].astype(np.uint8), np.ones((3, 3), np.uint8))
        atlas = cv2.inpaint(np.clip(atlas, 0, 255).astype(np.uint8), spots, 3, cv2.INPAINT_TELEA).astype(np.float32)
        print("%s : %d taches bouchées sur les flancs du visage" % (hero, int(small[1:].sum())))
    if "side_tone" in cfg:
        # flancs de la mâchoire (Demain-9) : l'ancienne texture y a une traînée rouge orangé qui n'existe pas sur la
        # planche. La teinte (a*, b* de Lab) des texels de peau trop rouges est ramenée vers celle de la peau recalée ;
        # la luminosité ne bouge pas (l'ombre sous la mâchoire reste). Les rouges francs (sangles, accessoires)
        # dépassent `max_shift` et ne sont pas touchés, les cheveux et le col ne sont pas assez rouges pour l'être.
        t = cfg["side_tone"]
        side = on & (w < t.get("max_weight", 0.8))
        u8 = np.clip(atlas, 0, 255).astype(np.uint8)
        lab = cv2.cvtColor(u8, cv2.COLOR_BGR2LAB).astype(np.float32)
        core_lab = lab[texels.ys[core], texels.xs[core]]
        ref_a, ref_b = float(np.median(core_lab[:, 1])), float(np.median(core_lab[:, 2]))
        px = lab[texels.ys[side], texels.xs[side]]
        excess = px[:, 1] - ref_a
        lo, hi = t.get("min_shift", 4.0), t.get("max_shift", 26.0)
        k = np.clip((excess - lo) / 4.0, 0.0, 1.0) * (excess <= hi) * t.get("strength", 0.85)
        px[:, 1] += (ref_a - px[:, 1]) * k
        px[:, 2] += (ref_b - px[:, 2]) * k
        moved = k > 0
        bgr = cv2.cvtColor(np.clip(px[moved], 0, 255).astype(np.uint8).reshape(-1, 1, 3), cv2.COLOR_LAB2BGR)
        atlas[texels.ys[side][moved], texels.xs[side][moved]] = bgr.reshape(-1, 3).astype(np.float32)
        print("%s : %d texels des flancs ramenés à la teinte de la peau" % (hero, int((k > 0).sum())))
    result = pad_islands(np.clip(atlas, 0, 255).astype(np.uint8), texels, cfg.get("padding_px", 8))
    print("%s : %d texels du visage recalés (poids > 0,5 : %d)" % (hero, int((w > 0).sum()), int((w > 0.5).sum())))
    if apply:
        glb = Glb.load(glb_path)
        name = glb.json["materials"][material].get("name", material)
        glb.set_texture(name, "baseColor", webp_bytes(result, 92), "albedo")
        if "emission" in cfg:
            e = cfg["emission"]
            emission, _ = bake.emission_map(result, e["hue"], e["min_saturation"], e["min_value"], fill=e.get("fill", 0.0))
            current = cv2.cvtColor(image_of(glb, material, "emissive")[..., :3], cv2.COLOR_RGB2BGR).astype(np.float32)
            if current.shape != emission.shape:
                current = cv2.resize(current, emission.shape[1::-1])
            mix = current[texels.ys, texels.xs] * (1 - w[:, None]) + emission[texels.ys, texels.xs] * w[:, None]
            current[texels.ys, texels.xs] = mix
            glb.set_texture(name, "emissive", webp_bytes(np.clip(current, 0, 255).astype(np.uint8), 92), "emission")
        glb.save(glb_path)
        print("ÉCRIT", cfg["glb"])


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    align(args[0], args[1], "--apply" in sys.argv)
