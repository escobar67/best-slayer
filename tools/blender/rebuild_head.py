"""Refait le visage d'un héros dans son GLB pour que la planche de face colle au relief (2026-11-14, demande de Juan
David : « utilise Blender pour refaire les modèles, ajuste lorsque tu poses l'image png sur les persos pour que tout
colle bien »).

Le recalage précédent (align_faces.py) déformait la planche pour la poser sur un relief qui ne lui ressemblait pas :
yeux écrasés, peau peinte sur les mèches. Ici le modèle s'adapte à la planche :
  1. repères : 68 repères du visage (OpenCV LBF) sur un rendu « argile » de la tête et sur la planche ; une similitude
     pose la planche sur la tête (taille, place), puis une plaque mince relie chaque trait du dessin au trait du relief ;
  2. masque du visage : le visage est refait en une surface propre (grille), à l'emplacement exact du dessin. Sa
     profondeur vient du relief d'origine (peau seulement, trous des mèches bouchés, bosses lissées), prise sous le
     trait correspondant : le nez du relief passe sous le nez peint, les yeux sous les yeux. Son bord recule de
     quelques millimètres sous le reste de la tête (pas de fente) ;
  3. texture : le masque porte la planche elle-même, en projection de face, sur un matériau « Visage » à part (haute
     définition, aucun texel partagé avec le reste du modèle) ;
  4. ancien visage : les triangles du générateur dans la zone (peau, et mèches qui cachent la peau de la planche) sont
     retirés ; les mèches qui suivent les cheveux de la planche restent devant le masque ;
  5. cheveux : les triangles de cheveux (reconnus sur la texture d'origine du générateur) reprennent leur couleur
     d'origine, jamais celle de la peau ; le pourtour du visage dans l'atlas reçoit la planche en fondu.
Le squelette, les animations et le reste du maillage ne bougent pas (glb_edit.py, sans export Blender) ; les
sommets du masque prennent les poids de peau du sommet d'origine le plus proche.

Lancement (racine du dépôt) :
    python3 tools/blender/rebuild_head.py <héros> <dossier de contrôle> [--source <glb de départ>] [--apply]
Réglages : tools/blender/reproject/heads/<héros>.json. Partir du modèle d'origine (--source) : relancer l'outil sur un
modèle déjà refait ajouterait un second masque. Modèles de repères : LBF_MODEL et HAAR_MODEL (align_faces.py).
"""
import copy
import json
import os
import sys

import cv2
import numpy as np
from PIL import Image
from scipy.interpolate import RBFInterpolator
from scipy.spatial import Delaunay, cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from align_faces import Front, _forehead, _ring, landmarks, pad_islands  # noqa: E402
from glb_edit import Glb, webp_bytes  # noqa: E402
from glb_mesh import accessor, image_of, joint_weight  # noqa: E402
from reproject import bake, geometry  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FRONT = np.array([0.0, 0.0, 1.0])     # le héros regarde +Z (repère glTF)


def smoothstep(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def to_blender(p):
    """Repère glTF (Y haut, regard +Z) -> repère des rendus de face (Z haut, regard -Y)."""
    return np.stack([p[..., 0], -p[..., 2], p[..., 1]], -1)


def from_blender(b):
    return np.stack([b[..., 0], b[..., 2], -b[..., 1]], -1)


class Skinned:
    """Primitive skinnée d'un GLB : attributs bruts et matrices de repos par sommet (pose de liaison)."""

    def __init__(self, glb, mesh_name, primitive=0):
        g = glb.json
        self.mesh_index = next(i for i, m in enumerate(g["meshes"]) if m.get("name") == mesh_name)
        self.prim = g["meshes"][self.mesh_index]["primitives"][primitive]
        node = next(n for n in g["nodes"] if n.get("mesh") == self.mesh_index and "skin" in n)
        skin = g["skins"][node["skin"]]
        a = self.prim["attributes"]
        self.local = accessor(glb, a["POSITION"]).astype(np.float64)
        self.normal = accessor(glb, a["NORMAL"]).astype(np.float64)
        self.uv = accessor(glb, a["TEXCOORD_0"]).astype(np.float64)
        self.joints = accessor(glb, a["JOINTS_0"]).astype(np.int64)
        self.weights = accessor(glb, a["WEIGHTS_0"]).astype(np.float64)
        self.tris = accessor(glb, self.prim["indices"]).reshape(-1, 3).astype(np.int64)
        self.material = self.prim.get("material", 0)
        self.joint_names = [g["nodes"][j].get("name", str(j)) for j in skin["joints"]]
        inv_bind = accessor(glb, skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        world = np.stack([glb.world_matrix(j) for j in skin["joints"]])
        mats = world @ inv_bind
        w = self.weights / np.maximum(self.weights.sum(1, keepdims=True), 1e-9)
        self.rest = np.einsum("nk,nkij->nij", w, mats[self.joints])
        self.world = np.einsum("nij,nj->ni", self.rest[:, :3, :3], self.local) + self.rest[:, :3, 3]
        n = np.einsum("nij,nj->ni", self.rest[:, :3, :3], self.normal)
        self.world_normal = n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-12)


def _px(front, pts):
    """Indices de pixel (x, y) bornés à l'image du rendu de face."""
    x = np.clip(np.round(pts[..., 0]).astype(int), 0, front.w - 1)
    y = np.clip(np.round(pts[..., 1]).astype(int), 0, front.h - 1)
    return x, y


def in_frame(image, src, dst, fill):
    """Recopie une image du rendu de face `src` dans le cadre du rendu `dst` (même échelle, autre bord)."""
    dx = (src.lo[0] - dst.lo[0]) * dst.scale
    dy = (dst.hi[1] - src.hi[1]) * dst.scale
    m = np.float32([[1, 0, dx], [0, 1, dy]])
    return cv2.warpAffine(image.astype(np.float32), m, (dst.w, dst.h), flags=cv2.INTER_NEAREST,
                          borderMode=cv2.BORDER_CONSTANT, borderValue=float(fill))


def fill_depth(depth, sigma_px):
    """Profondeur de la peau : trous (mèches, rien derrière) bouchés par diffusion, pointes retirées, puis lissée."""
    valid = np.isfinite(depth)
    lo, hi = depth[valid].min(), depth[valid].max()
    d = np.where(valid, (depth - lo) / max(hi - lo, 1e-6), 0).astype(np.float32)
    d = cv2.medianBlur(d, 5)
    small = cv2.resize(d, None, fx=0.25, fy=0.25, interpolation=cv2.INTER_AREA)
    hole = cv2.resize((~valid).astype(np.uint8), small.shape[1::-1], interpolation=cv2.INTER_NEAREST)
    filled = cv2.inpaint(small, hole, 12, cv2.INPAINT_TELEA)
    filled = cv2.resize(filled, d.shape[1::-1], interpolation=cv2.INTER_CUBIC)
    d = np.where(valid, d, filled)
    d = cv2.GaussianBlur(d, (0, 0), sigma_px)
    return d * (hi - lo) + lo


def robust_surface(depth, region, pts, iod, iterations=8):
    """Profondeur aux points `pts` d'une surface lisse (polynôme de degré 3 en x, y) ajustée sur `depth` dans la
    région du masque élargie, avec des poids de Tukey : les valeurs aberrantes (mèches, éclats) ne comptent plus."""
    grown = cv2.dilate(region, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (int(iod * 0.6) | 1,) * 2))
    ys, xs = np.nonzero(grown & np.isfinite(depth))
    pick = np.linspace(0, len(xs) - 1, min(len(xs), 20000)).astype(int)
    xs, ys = xs[pick], ys[pick]
    c = np.array([xs.mean(), ys.mean()])

    def basis(x, y):
        u, v = (x - c[0]) / iod, (y - c[1]) / iod
        return np.stack([np.ones_like(u), u, v, u * u, u * v, v * v, u ** 3, u * u * v, u * v * v, v ** 3], 1)

    a = basis(xs.astype(float), ys.astype(float))
    z = depth[ys, xs].astype(float)
    w = np.ones_like(z)
    for _ in range(iterations):
        coef, *_ = np.linalg.lstsq(a * w[:, None], z * w, rcond=None)
        r = z - a @ coef
        scale = 4.685 * max(np.median(np.abs(r)) * 1.4826, 1e-4)
        w = np.where(np.abs(r) < scale, (1 - (r / scale) ** 2) ** 2, 0.0)
    return basis(pts[:, 0].astype(float), pts[:, 1].astype(float)) @ coef


def _segment(p, a, b):
    """Position le long du segment a->b (0..1, non bornée) et distance au segment, pour chaque point de `p`."""
    ab = b - a
    t = ((p - a) @ ab) / max(float(ab @ ab), 1e-9)
    closest = a + np.clip(t, 0, 1)[:, None] * ab
    return t, np.linalg.norm(p - closest, axis=1)


def _bump(p, c, radius):
    return np.exp(-np.sum((p - c) ** 2, axis=1) / (2.0 * radius ** 2))


def face_relief(p, lm, iod, k):
    """Relief d'un visage (saillie vers la caméra, en écarts des yeux) aux points `p`, sculpté sur les 68 repères `lm`
    du dessin : arête et pointe du nez, ailes du nez, orbites creuses avec le globe de l'œil, arcades, pommettes,
    lèvres, menton. Les proportions suivent un visage humain moyen (écart des yeux ~ 63 mm, pointe du nez ~ 2 cm)."""
    p = np.asarray(p, np.float64)
    lm = np.asarray(lm, np.float64)
    out = np.zeros(len(p))
    # nez : arête de la racine (27) à la pointe (30), largeur croissante, profil arrondi ; ailes (31, 35)
    t, lat = _segment(p, lm[27], lm[30])
    width = iod * (0.10 + 0.12 * np.clip(t, 0, 1))
    height = k.get("nose_bridge", 0.10) + (k.get("nose_tip", 0.32) - k.get("nose_bridge", 0.10)) * np.clip(t, 0, 1) ** 1.6
    along = np.where(t < 0, np.exp(-(t * 4.0) ** 2), np.where(t > 1, np.exp(-((t - 1) * 3.0) ** 2), 1.0))
    out += height * np.clip(1 - (lat / width) ** 2, 0, 1) ** 1.5 * along
    for i in (31, 35):
        out += k.get("nose_wing", 0.12) * _bump(p, lm[i], iod * 0.09)
    # orbites : creux autour de chaque œil, globe légèrement bombé au centre, arcade au-dessus
    for e0, b0, outer_i in ((36, 17, 36), (42, 22, 45)):
        eye, brow, outer = lm[e0:e0 + 6], lm[b0:b0 + 5], lm[outer_i]
        c = eye.mean(0)
        rx = (eye[:, 0].max() - eye[:, 0].min()) * 0.5
        q = (p - c) / np.array([rx * 1.6, rx * 1.25])
        r = np.sqrt((q ** 2).sum(1))
        out -= k.get("eye_socket", 0.11) * np.clip(1 - r, 0, 1) ** 1.2
        out += k.get("eyeball", 0.05) * np.clip(1 - r * 1.6, 0, 1) ** 1.5
        for a, b in zip(brow[:-1], brow[1:]):
            _, dl = _segment(p, a, b)
            out += k.get("brow", 0.05) / len(brow[:-1]) * 2.0 * np.exp(-(dl / (iod * 0.10)) ** 2)
        # pommette : sous le coin extérieur de l'œil
        out += k.get("cheek", 0.05) * _bump(p, outer + np.array([0.0, iod * 0.42]), iod * 0.22)
    # lèvres : bourrelet autour de la bouche, ligne des lèvres en creux ; menton
    mouth = lm[48:60]
    mc = mouth.mean(0)
    mw = (mouth[:, 0].max() - mouth[:, 0].min()) * 0.5
    q = (p - mc) / np.array([mw * 1.15, mw * 0.75])
    out += k.get("lips", 0.09) * np.clip(1 - np.sqrt((q ** 2).sum(1)), 0, 1) ** 0.8
    _, dl = _segment(p, lm[60], lm[64])
    out -= k.get("mouth_line", 0.025) * np.exp(-(dl / (iod * 0.035)) ** 2)
    out += k.get("chin", 0.07) * _bump(p, (lm[57] + lm[8]) * 0.5 + np.array([0.0, iod * 0.1]), iod * 0.2)
    return out


def rebuild(hero, out_dir, source=None, apply=False):
    cfg = json.load(open(os.path.join(ROOT, "tools/blender/reproject/heads", hero + ".json"), encoding="utf-8"))
    os.makedirs(out_dir, exist_ok=True)
    glb_path = os.path.join(ROOT, cfg["glb"])
    glb = Glb.load(source or glb_path)
    mesh = Skinned(glb, cfg["mesh"])
    head_w = joint_weight({"joint_names": mesh.joint_names, "joints": mesh.joints, "weights": mesh.weights},
                          cfg.get("head_bones", ["Head"]))
    head_tri = (head_w[mesh.tris] >= cfg.get("head_weight", 0.5)).all(1)
    tri_b = to_blender(mesh.world[mesh.tris])            # (T, 3, 3) repère des rendus de face
    nrm_b = to_blender(mesh.world_normal[mesh.tris])
    facing_cam = (mesh.world_normal[mesh.tris] @ FRONT).mean(1) > -0.3

    def front_of(sel):
        """Rendu de face des triangles `sel` tournés vers la caméra (le dos des mèches brouille le rendu)."""
        sel = sel & facing_cam
        f = Front(tri_b[sel], nrm_b[sel])
        f.tri = np.flatnonzero(sel)
        return f

    # --- 1. repères et correspondance planche -> relief -------------------------------------------------------
    front = front_of(head_tri)
    cv2.imwrite(os.path.join(out_dir, hero + "_argile.png"), front.clay)
    geo = landmarks(front.clay, pick="largest", min_size=60)
    ref = cv2.imread(os.path.join(ROOT, cfg["reference"]))
    ref_pts = landmarks(ref, box=cfg["reference_face_box"])
    k = cfg.get("forehead", 0.55)
    sim, _ = cv2.estimateAffinePartial2D(ref_pts, geo)
    target = np.vstack([cv2.transform(ref_pts[None], sim)[0], cv2.transform(_forehead(ref_pts, k)[None], sim)[0]])
    source_pts = np.vstack([geo, _forehead(geo, k)])
    center = target[:68].mean(0)
    contour = np.vstack([target[:17], target[68:]])
    anchors = np.vstack([_ring(contour, center, f) for f in cfg.get("anchor_rings", [1.6, 2.2])])
    # champ inverse : pour un point du dessin (repère du relief), où est le même trait sur le relief d'origine
    back = RBFInterpolator(np.vstack([target, anchors]), np.vstack([source_pts - target, np.zeros_like(anchors)]),
                           kernel="thin_plate_spline", smoothing=cfg.get("tps_smoothing", 2.0))
    gap = np.linalg.norm(source_pts[:68] - target[:68], axis=1) / front.scale * 1000.0
    print("%s : écart entre traits du relief et du dessin : moyen %.1f mm, max %.1f mm" % (hero, gap.mean(), gap.max()))

    # --- 2. classes : cheveux (texture d'origine) et peau de la planche ---------------------------------------
    cls = np.asarray(Image.open(os.path.join(ROOT, cfg["class_texture"])).convert("RGB"))
    cs = cls.shape[0]
    uvc = mesh.uv[mesh.tris].mean(1)
    tri_rgb = cls[np.clip((uvc[:, 1] * cs).astype(int), 0, cs - 1), np.clip((uvc[:, 0] * cs).astype(int), 0, cs - 1)]
    lab = cv2.cvtColor(tri_rgb[None].astype(np.uint8), cv2.COLOR_RGB2LAB)[0].astype(np.float32)
    h = cfg["hair"]
    # cheveux : sombres, peu saturés, tirant sur le brun (b* >= min_b) ; les fissures bleu-vert du Fantassin n'en sont pas
    hair = head_tri & (lab[:, 0] < h["max_lightness"]) & (np.hypot(lab[:, 1] - 128, lab[:, 2] - 128) < h["max_chroma"]) \
        & (lab[:, 2] >= h.get("min_b", 0))
    warped = cv2.warpAffine(ref, sim, (front.w, front.h), flags=cv2.INTER_LINEAR, borderValue=(0, 0, 0))
    wlab = cv2.cvtColor(warped, cv2.COLOR_BGR2LAB).astype(np.float32)
    rh = cfg["reference_hair"]
    ref_hair = (wlab[..., 0] < rh["max_lightness"]) & (np.hypot(wlab[..., 1] - 128, wlab[..., 2] - 128) < rh["max_chroma"])

    # --- 3. région du masque : la peau de la planche seulement, jamais ses cheveux -----------------------------
    # (2026-11-14, retour de Juan David : « le visage passe sur la surface des cheveux ») : le masque s'arrête à la
    # naissance des cheveux du dessin ; la frange reste en 3D, devant lui
    skin = front_of(head_tri & ~hair)
    raw = in_frame(np.where(np.isfinite(skin.depth), skin.depth, 1e6), skin, front, 1e6)
    depth = fill_depth(np.where(raw < 1e5, raw, np.inf), cfg.get("depth_blur_px", 10))
    iod = float(np.linalg.norm(target[36:42].mean(0) - target[42:48].mean(0)))     # écart des yeux (px)
    zone = np.zeros(front.clay.shape[:2], np.uint8)
    cv2.fillConvexPoly(zone, cv2.convexHull(_ring(contour, center, cfg.get("mask_ring", 1.0)).astype(np.int32)), 1)
    skin_ref = ((~ref_hair) & (warped.sum(2) > 30)).astype(np.uint8)
    close = int(iod * cfg.get("close_iod", 0.35)) | 1          # sourcils, yeux, narines : sombres mais dans le visage
    skin_ref = cv2.morphologyEx(skin_ref, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (close, close)))
    region = (zone & skin_ref).astype(np.uint8)
    count, labels, stats, _ = cv2.connectedComponentsWithStats(region, 8)
    region = (labels == 1 + int(np.argmax(stats[1:, cv2.CC_STAT_AREA]))).astype(np.uint8)
    flood = region.copy()
    cv2.floodFill(flood, np.zeros((region.shape[0] + 2, region.shape[1] + 2), np.uint8), (0, 0), 1)
    region |= (flood == 0).astype(np.uint8)                    # trous intérieurs (yeux, bouche) bouchés
    # naissance des cheveux du MODÈLE : là où, vu de face, la masse de cheveux est au niveau de la peau (et non une
    # mèche qui pend loin devant), le masque n'existe pas ; sinon il passerait par-dessus les cheveux
    hair_view = front_of(head_tri & hair)
    hair_d = in_frame(np.where(np.isfinite(hair_view.depth), hair_view.depth, 1e6), hair_view, front, 1e6)
    zy, zx = np.nonzero(zone)
    surface = np.full(zone.shape, np.inf, np.float32)
    surface[zy, zx] = robust_surface(depth, region, np.stack([zx, zy], 1).astype(np.float32), iod)
    # au-dessus des sourcils, les cheveux du modèle fixent la naissance des cheveux (ils sont souvent collés au front :
    # la profondeur ne suffit pas à les distinguer d'une mèche qui pend) ; plus bas, les mèches qui pendent sur les
    # yeux sont retirées (étape 4)
    yy = np.arange(zone.shape[0])[:, None]
    above_brows = yy < target[17:27, 1].mean() - iod * cfg.get("hairline_above_brows_iod", 0.12)
    hairline = (hair_d < 1e5) & above_brows
    region = region & ~hairline.astype(np.uint8)
    # bords lissés : pas de pointes de peau qui suivent les mèches dessinées
    smooth_k = int(iod * cfg.get("open_iod", 0.2)) | 1
    region = cv2.morphologyEx(region, cv2.MORPH_OPEN, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (smooth_k, smooth_k)))
    count, labels, stats, _ = cv2.connectedComponentsWithStats(region, 8)
    region = (labels == 1 + int(np.argmax(stats[1:, cv2.CC_STAT_AREA]))).astype(np.uint8)
    cv2.imwrite(os.path.join(out_dir, hero + "_region_masque.png"), np.where(region[..., None] > 0, warped, warped // 4))
    edge = cv2.distanceTransform(region, cv2.DIST_L2, 5)

    # --- 4. ancien visage retiré : peau de la région, et mèches qui cachent la peau de la planche --------------
    cen = front.to_px(tri_b.mean(1))
    cx, cy = _px(front, cen)
    tri_depth = tri_b[:, :, 1].mean(1)
    behind = cfg.get("behind_m", 0.03)
    # sous la bouche, devant le visage : jamais de cheveux (ombre du menton sombre sur la texture d'origine)
    face_ring = np.zeros(front.clay.shape[:2], np.uint8)
    cv2.fillConvexPoly(face_ring, cv2.convexHull(_ring(contour, center, 1.15).astype(np.int32)), 1)
    hair = hair & ~((face_ring[cy, cx] > 0) & (cen[:, 1] > target[57, 1]))
    near_face = tri_depth < depth[cy, cx] + behind
    inner = (edge > cfg.get("remove_inset_px", 6)).astype(np.uint8)
    remove = head_tri & ~hair & (inner[cy, cx] > 0) & near_face
    # mèches : retirées dès qu'un de leurs coins, devant le visage, tombe sur la peau de la planche (une longue mèche
    # qui part des cheveux et descend sur l'œil)
    kx, ky = _px(front, front.to_px(tri_b))
    corner_skin = (inner[ky, kx] > 0) & (tri_b[:, :, 1] < depth[ky, kx] + behind)
    remove |= head_tri & hair & (corner_skin.sum(1) >= cfg.get("hair_corners_on_skin", 1))
    # éclats : morceaux du générateur qui dépassent nettement devant la peau autour du visage (fissures du Fantassin
    # en lames), retirés dans tout le contour du visage
    ring = np.zeros(front.clay.shape[:2], np.uint8)
    cv2.fillConvexPoly(ring, cv2.convexHull(_ring(contour, center, cfg.get("shard_ring", 1.15)).astype(np.int32)), 1)
    shard = head_tri & ~hair & (ring[cy, cx] > 0) & (tri_depth < depth[cy, cx] - cfg.get("shard_m", 0.008))
    remove |= shard
    # bords du visage : morceaux de peau du générateur là où la planche montre des cheveux (mèches des tempes) ;
    # ils deviennent des cheveux
    # (tempes seulement : au-dessus des yeux ; joues, mâchoire et dessous du menton restent de la peau)
    eye_line = target[36:48, 1].mean()
    side_hair = head_tri & ~hair & ~remove & (ring[cy, cx] > 0) & (region[cy, cx] == 0) & ref_hair[cy, cx] \
        & (cen[:, 1] < eye_line)
    # (2026-11-14, retour de Juan David : « le visage passe sur la surface des cheveux ») : autour du visage, tout
    # morceau qui dépasse devant le galbe lisse de la peau est une mèche ; peinte en cheveux, jamais avec la peau de
    # la planche. Les éclats bleu-vert (corruption du Fantassin) gardent leur couleur.
    surface_at = robust_surface(depth, region, cen, iod)
    out_front = tri_depth < surface_at - cfg.get("strand_m", 0.004)
    teal = (lab[:, 2] < 127) & (np.hypot(lab[:, 1] - 128, lab[:, 2] - 128) > 10)
    around = head_tri & ~hair & ~remove & (ring[cy, cx] > 0) & (inner[cy, cx] == 0) & out_front
    strands = around & ~teal
    keep_color = around & teal
    # cuir chevelu : la peau du modèle qui reste au-dessus de la naissance des cheveux (vue entre deux mèches) est
    # peinte comme les cheveux, à l'ombre de la frange (pas de taches de peau claire dans la chevelure)
    scalp = head_tri & ~hair & ~remove & hairline[cy, cx] & ~teal
    strands = strands | scalp
    hair = hair | side_hair | strands
    kept_hair = head_tri & hair & ~remove
    if os.environ.get("HEAD_DEBUG"):
        np.savez("/tmp/sp/head_classes.npz", hair=hair, remove=remove, keep_color=keep_color, head=head_tri,
                 scalp=scalp, side=side_hair, region=region, hairline=hairline)
    print("%s : %d triangles d'origine retirés (dont %d mèches, %d éclats), %d bords de peau et %d mèches de peau "
          "passés en cheveux" % (hero, int(remove.sum()), int((remove & hair).sum()), int(shard.sum()),
                                 int(side_hair.sum()), int(strands.sum())))

    # --- 5. masque du visage : grille, galbe de la tête et relief sculpté d'après les traits du dessin ---------
    step = cfg.get("grid_px", 10)
    ys, xs = np.nonzero(region)
    gx, gy = np.meshgrid(np.arange(xs.min(), xs.max() + step, step), np.arange(ys.min(), ys.max() + step, step))
    grid = np.stack([gx.ravel(), gy.ravel()], 1).astype(np.float32)
    gxi, gyi = _px(front, grid)
    grid = grid[edge[gyi, gxi] > step * 0.4]
    contours, _ = cv2.findContours(region, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    outline = max(contours, key=len).reshape(-1, 2).astype(np.float32)
    outline = outline[:: max(1, int(step))]
    zone_poly = cv2.convexHull(np.ascontiguousarray(outline, np.float32)).reshape(-1, 2).astype(np.float32)
    pts2 = np.vstack([grid, outline])
    tri2 = Delaunay(pts2).simplices
    tcx, tcy = _px(front, pts2[tri2].mean(1))
    tri2 = tri2[region[tcy, tcx] > 0]
    px2, py2 = _px(front, pts2)
    dist = edge[py2, px2]
    src_px = pts2 + back(pts2)
    # galbe du visage : surface lisse (polynôme de degré 3) ajustée sur la profondeur de la peau par moindres carrés
    # robustes ; les éclats qui dépassent devant et les couches cachées derrière sont écartés (pas de pointe de
    # peau qui sort du visage de profil, vu le 2026-11-14)
    d = robust_surface(depth, region, pts2, iod)
    relief = face_relief(pts2, target, iod, cfg.get("sculpt", {}))
    d -= relief * iod / front.scale                            # vers la caméra : profondeur plus petite
    d += cfg.get("tuck_m", 0.004) * (1.0 - smoothstep(0.0, cfg.get("border_px", 40), dist))   # bord sous la tête
    # le masque passe toujours derrière les mèches gardées (la frange reste devant le visage)
    hair_front = front_of(kept_hair)
    hd = in_frame(np.where(np.isfinite(hair_front.depth), hair_front.depth, 1e6), hair_front, front, 1e6)[py2, px2]
    under = (hd < 1e5) & (hd < d + cfg.get("hair_reach_m", 0.012))
    d = np.where(under, np.maximum(d, hd + cfg.get("hair_gap_m", 0.003)), d)
    mask_b = np.stack([front.lo[0] + pts2[:, 0] / front.scale, d, front.hi[1] - pts2[:, 1] / front.scale], 1)
    mask_world = from_blender(mask_b)
    print("%s : masque du visage de %d sommets, %d triangles (relief max %.1f mm, %d sommets sous la frange)" % (
        hero, len(pts2), len(tri2), relief.max() * iod / front.scale * 1000, int(under.sum())))

    # --- 6. texture du masque : la planche, en projection de face ---------------------------------------------
    pad = step * 2
    bx0, by0 = pts2.min(0) - pad
    side = float((pts2.max(0) - pts2.min(0)).max() + 2 * pad)
    size = cfg.get("face_texture", 2048)
    jj, ii = np.meshgrid(np.arange(size), np.arange(size))
    gxx = bx0 + (jj + 0.5) / size * side
    gyy = by0 + (ii + 0.5) / size * side
    inv = cv2.invertAffineTransform(sim)
    rx = (inv[0, 0] * gxx + inv[0, 1] * gyy + inv[0, 2]).astype(np.float32)
    ry = (inv[1, 0] * gxx + inv[1, 1] * gyy + inv[1, 2]).astype(np.float32)
    face_tex = cv2.remap(ref, rx, ry, cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE).astype(np.float32)
    atlas = cv2.cvtColor(image_of(glb, mesh.material)[..., :3], cv2.COLOR_RGB2BGR).astype(np.float32)
    asz = atlas.shape[0]
    # teinte : la planche ramenée doucement vers la luminosité de la peau du modèle (pas de marche au bord du masque)
    ruv = mesh.uv[mesh.tris[remove & ~hair]].mean(1)
    skin_now = atlas[np.clip((ruv[:, 1] * asz).astype(int), 0, asz - 1), np.clip((ruv[:, 0] * asz).astype(int), 0, asz - 1)]
    mx, my = _px(front, pts2)
    skin_ref = warped[my, mx][~ref_hair[my, mx]].astype(np.float32)
    if len(skin_now) > 20 and len(skin_ref) > 20:
        gain = np.clip(np.median(skin_now, 0) / np.maximum(np.median(skin_ref, 0), 1.0), 0.8, 1.25) ** cfg.get("tone_match", 0.4)
        face_tex *= gain
    face_tex = np.clip(face_tex, 0, 255).astype(np.uint8)
    cv2.imwrite(os.path.join(out_dir, hero + "_visage.png"), face_tex)
    mask_uv = np.stack([(pts2[:, 0] - bx0) / side, (pts2[:, 1] - by0) / side], 1)

    # --- 7. atlas : cheveux remis à leur couleur, pourtour du visage repeint en fondu -------------------------
    rest_sel = head_tri & ~remove
    sub = geometry.MeshData("tete", tri_b[rest_sel].astype(np.float32), nrm_b[rest_sel].astype(np.float32),
                            np.stack([mesh.uv[mesh.tris[rest_sel], 0], 1.0 - mesh.uv[mesh.tris[rest_sel], 1]], -1).astype(np.float32), "")
    texels = bake.Texels(sub, asz)
    tri_ids = np.full((asz, asz), -1, np.int32)
    pix_uv = np.stack([mesh.uv[mesh.tris[rest_sel], 0] * asz - 0.5, mesh.uv[mesh.tris[rest_sel], 1] * asz - 0.5], -1)
    for i, t in enumerate(np.round(pix_uv * 16).astype(np.int32)):
        cv2.fillConvexPoly(tri_ids, t, int(i), shift=4)
    owner = np.flatnonzero(rest_sel)[np.maximum(tri_ids[texels.ys, texels.xs], 0)]
    hair_texel = hair[owner]
    tpx = front.to_px(texels.pos)
    tx, ty = _px(front, tpx)
    ring_zone = np.zeros(front.clay.shape[:2], np.float32)
    cv2.fillConvexPoly(ring_zone, _ring(zone_poly, zone_poly.mean(0), cfg.get("blend_ring", 1.2)).astype(np.int32), 1.0)
    ring_zone = cv2.GaussianBlur(ring_zone, (0, 0), cfg.get("blend_feather_px", 25))
    lo_f, hi_f = cfg.get("facing", [0.05, 0.35])
    facing = np.clip((-texels.nrm[:, 1] - lo_f) / (hi_f - lo_f), 0, 1)
    seen = texels.pos[:, 1] <= depth[ty, tx] + cfg.get("behind_m", 0.03)
    w = np.where(seen & ~hair_texel & ~keep_color[owner], ring_zone[ty, tx] * facing, 0.0)
    color = bake.sample_at(face_tex.astype(np.float32), (tpx[:, 0] - bx0) / side * size, (tpx[:, 1] - by0) / side * size).reshape(-1, 3)
    atlas[texels.ys, texels.xs] = atlas[texels.ys, texels.xs] * (1 - w[:, None]) + color * w[:, None]
    hy, hx = texels.ys[hair_texel], texels.xs[hair_texel]
    big = cv2.resize(cls, (asz, asz), interpolation=cv2.INTER_LINEAR) if cs != asz else cls
    hair_lab = cv2.cvtColor(big[hy, hx][None].astype(np.uint8), cv2.COLOR_RGB2LAB)[0].astype(np.float32)
    # (2026-11-14, retour de Juan David : « les cheveux doivent être des cheveux, pas de la peau ») : TOUS les texels
    # de cheveux prennent la teinte des cheveux de la planche (brun foncé) ; seul le modelé clair / sombre des mèches
    # du modèle d'origine est gardé, jamais une teinte chair
    near_head = np.zeros(front.clay.shape[:2], np.uint8)
    cv2.fillConvexPoly(near_head, _ring(zone_poly, zone_poly.mean(0), 1.6).astype(np.int32), 1)
    ref_hair_lab = wlab[ref_hair & (near_head > 0) & (wlab[..., 2] >= h.get("min_b", 0)) & (warped.sum(2) > 0)]
    if len(ref_hair_lab) < 100:
        ref_hair_lab = np.float32([[45, 134, 131]]) + np.float32([[1, 0, 0], [-1, 0, 0]]) * 20
    ref_mean, ref_std = ref_hair_lab.mean(0), ref_hair_lab.std(0)
    if "target_lab" in h:
        # teinte imposée : la planche est éclairée par le peintre, le jeu ajoute sa lumière (rendu toon plus clair)
        ref_mean = np.float32(h["target_lab"])
    mean, std = hair_lab.mean(0), hair_lab.std(0) + 1e-3
    out = np.empty_like(hair_lab)
    out[:, 0] = (hair_lab[:, 0] - mean[0]) / std[0] * ref_std[0] * h.get("contrast", 0.8) + ref_mean[0]
    out[:, 1:] = ref_mean[1:] + (hair_lab[:, 1:] - mean[1:]) * h.get("tint_variation", 0.2)
    # reflets bornés : un morceau qui était de la peau (clair) sur la texture d'origine ne ressort pas en tache claire
    out[:, 0] = np.clip(out[:, 0], ref_mean[0] - h.get("max_shadow", 18), ref_mean[0] + h.get("max_highlight", 10))
    atlas[hy, hx] = cv2.cvtColor(np.clip(out, 0, 255).astype(np.uint8)[None], cv2.COLOR_LAB2BGR)[0].astype(np.float32)
    print("%s : %d texels de cheveux à la teinte de la planche (L %.0f a %.0f b %.0f)" % (
        hero, len(hy), ref_mean[0], ref_mean[1], ref_mean[2]))
    atlas = pad_islands(np.clip(atlas, 0, 255).astype(np.uint8), texels, cfg.get("padding_px", 8))
    print("%s : %d texels du pourtour repeints, %d texels de cheveux remis à leur couleur" % (
        hero, int((w > 0).sum()), int(hair_texel.sum())))

    # contrôle : rendu de face du résultat (couleurs à plat)
    preview = np.full(front.clay.shape, 235, np.uint8)
    keep_sel = head_tri & ~remove & facing_cam
    fprev = Front(np.vstack([tri_b[keep_sel], mask_b[tri2]]),
                  np.vstack([nrm_b[keep_sel], np.repeat(np.array([[[0, -1, 0]]] * 3).reshape(1, 3, 3), len(tri2), 0)]))
    ys, xs = np.nonzero(fprev.ids >= 0)
    t = fprev.ids[ys, xs]
    n_keep = int(keep_sel.sum())
    old_t = np.flatnonzero(keep_sel)[np.minimum(t, n_keep - 1)]
    uvo = mesh.uv[mesh.tris[old_t]].mean(1)
    col = atlas[np.clip((uvo[:, 1] * asz).astype(int), 0, asz - 1), np.clip((uvo[:, 0] * asz).astype(int), 0, asz - 1)]
    on_mask = t >= n_keep
    fx = (xs + (fprev.lo[0] - front.lo[0]) * front.scale - bx0) / side * size
    fy = (ys + (front.hi[1] - fprev.hi[1]) * front.scale - by0) / side * size
    col[on_mask] = face_tex[np.clip(fy[on_mask].astype(int), 0, size - 1), np.clip(fx[on_mask].astype(int), 0, size - 1)]
    prev = np.full((fprev.h, fprev.w, 3), 235, np.uint8)
    prev[ys, xs] = col
    cv2.imwrite(os.path.join(out_dir, hero + "_apercu_face.png"), prev)
    if not apply:
        return

    # --- 8. écriture du GLB ------------------------------------------------------------------------------------
    g = glb.json
    nearest = cKDTree(mesh.world[np.unique(mesh.tris[head_tri])]).query(mask_world)[1]
    src_v = np.unique(mesh.tris[head_tri])[nearest]
    rest = mesh.rest[src_v]
    inv_rest = np.linalg.inv(rest)
    mask_local = np.einsum("nij,nj->ni", inv_rest[:, :3, :3], mask_world) + inv_rest[:, :3, 3]
    p = mask_world[tri2]
    fn = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    if (fn @ FRONT).mean() < 0:
        tri2 = tri2[:, ::-1]
        fn = -fn
    acc = np.zeros_like(mask_world)
    for c in range(3):
        np.add.at(acc, tri2[:, c], fn)
    n_world = acc / (np.linalg.norm(acc, axis=1, keepdims=True) + 1e-12)
    n_local = np.einsum("nij,nj->ni", inv_rest[:, :3, :3], n_world)
    n_local /= np.linalg.norm(n_local, axis=1, keepdims=True) + 1e-12
    mesh.prim["indices"] = glb._add_accessor(mesh.tris[~remove].reshape(-1).astype(np.uint32), 34963)
    material = g["materials"][mesh.material]
    name = material.get("name", mesh.material)
    glb.set_texture(name, "baseColor", webp_bytes(atlas, 92), "albedo")
    if "emission" in cfg and "emissiveTexture" in material:
        # l'émission du matériau garde une part (`fill`) de la couleur peinte : sans la recalculer, les anciennes
        # couleurs (peau sur les mèches) continuent de briller par-dessus la nouvelle texture
        e = cfg["emission"]
        body_emission, _ = bake.emission_map(atlas, e["hue"], e["min_saturation"], e["min_value"], fill=e.get("fill", 0.0))
        glb.set_texture(name, "emissive", webp_bytes(body_emission, 92), "emission")
    visage = copy.deepcopy(material)
    visage["name"] = cfg.get("face_material", "Visage")
    visage.pop("emissiveTexture", None)
    visage.pop("emissiveFactor", None)
    glb.add_material(visage)
    primitive = {
        "attributes": {
            "POSITION": glb._add_accessor(mask_local.astype(np.float32), 34962, True),
            "NORMAL": glb._add_accessor(n_local.astype(np.float32), 34962),
            "TEXCOORD_0": glb._add_accessor(mask_uv.astype(np.float32), 34962),
            "JOINTS_0": glb._add_accessor(mesh.joints[src_v].astype(np.uint16), 34962),
            "WEIGHTS_0": glb._add_accessor(mesh.weights[src_v].astype(np.float32), 34962),
        },
        "indices": glb._add_accessor(tri2.reshape(-1).astype(np.uint32), 34963),
        "material": len(g["materials"]) - 1,
    }
    g["meshes"][mesh.mesh_index]["primitives"].append(primitive)
    glb.set_texture(visage["name"], "baseColor", webp_bytes(face_tex, 92), "visage")
    if "emission" in cfg:
        e = cfg["emission"]
        emission, _ = bake.emission_map(face_tex, e["hue"], e["min_saturation"], e["min_value"], fill=e.get("fill", 0.0))
        glb.set_texture(visage["name"], "emissive", webp_bytes(np.clip(emission, 0, 255).astype(np.uint8), 92), "visage_emission")
        visage["emissiveFactor"] = material.get("emissiveFactor", [1.0, 1.0, 1.0])
    glb.save(glb_path)
    print("ÉCRIT", cfg["glb"])


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    src = sys.argv[sys.argv.index("--source") + 1] if "--source" in sys.argv else None
    if src in args:
        args.remove(src)
    rebuild(args[0], args[1], src, "--apply" in sys.argv)
