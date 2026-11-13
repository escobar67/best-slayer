"""Cuisson d'une nouvelle texture dans l'atlas UV existant, par projection des planches de référence."""
import cv2
import numpy as np
from scipy.spatial import cKDTree

from . import views


def sample_at(image, x, y, interpolation=cv2.INTER_LINEAR, border_value=0.0):
    """Valeurs de `image` aux points flottants (x, y) ; N quelconque (cv2.remap est limité à 32 767 lignes)."""
    n = len(x)
    width = 4096
    rows = (n + width - 1) // width
    map_x = np.full(rows * width, -10.0, np.float32)
    map_y = np.full(rows * width, -10.0, np.float32)
    map_x[:n], map_y[:n] = x, y
    out = cv2.remap(image, map_x.reshape(rows, width), map_y.reshape(rows, width), interpolation,
                    borderMode=cv2.BORDER_CONSTANT if border_value is not None else cv2.BORDER_REPLICATE,
                    borderValue=border_value if border_value is not None else 0)
    return out.reshape(rows * width, -1)[:n] if out.ndim == 3 else out.reshape(-1)[:n]


class Texels:
    """Texels couverts de l'atlas UV d'un maillage : position et normale monde, coordonnées dans l'image."""

    def __init__(self, mesh, size):
        self.size = size
        ids = np.full((size, size), -1, np.int32)
        pix = mesh.uv.copy()
        pix[..., 0] = pix[..., 0] * size - 0.5
        pix[..., 1] = (1.0 - pix[..., 1]) * size - 0.5
        fixed = np.round(pix * 16).astype(np.int32)
        for i in range(len(fixed)):
            cv2.fillConvexPoly(ids, fixed[i], int(i), shift=4)
            cv2.polylines(ids, [fixed[i]], True, int(i), shift=4)   # bord : pas de trou entre triangles voisins
        self.ys, self.xs = np.nonzero(ids >= 0)
        tri = ids[self.ys, self.xs]
        a, b, c = pix[tri, 0], pix[tri, 1], pix[tri, 2]
        p = np.stack([self.xs, self.ys], axis=1).astype(np.float32)
        v0, v1, v2 = b - a, c - a, p - a
        d00, d01, d11 = (v0 * v0).sum(1), (v0 * v1).sum(1), (v1 * v1).sum(1)
        d20, d21 = (v2 * v0).sum(1), (v2 * v1).sum(1)
        denom = d00 * d11 - d01 * d01
        denom[np.abs(denom) < 1e-12] = 1e-12
        w1 = np.clip((d11 * d20 - d01 * d21) / denom, 0.0, 1.0)
        w2 = np.clip((d00 * d21 - d01 * d20) / denom, 0.0, 1.0)
        over = np.maximum(w1 + w2, 1.0)
        w1, w2 = w1 / over, w2 / over
        w0 = 1.0 - w1 - w2
        bary = np.stack([w0, w1, w2], axis=1)[:, :, None].astype(np.float32)
        self.pos = (mesh.pos[tri] * bary).sum(1)
        nrm = (mesh.nrm[tri] * bary).sum(1)
        self.nrm = nrm / (np.linalg.norm(nrm, axis=1, keepdims=True) + 1e-9)
        self.count = len(self.xs)


class View:
    """Une planche de référence calée sur le modèle : image, masque, similitude et champ de déformation.

    `depth_map` contient tous les maillages (occlusions) ; `subject_mask` est la silhouette, sur la même grille, du
    seul maillage à peindre : la référence est calée sur lui, sans les accessoires qui dépassent (lames du dos)."""

    def __init__(self, name, image_bgr, ref_mask, depth_map, subject_mask, power=2.0, erode=4, nonrigid=True,
                 keep_radius=14, priority=1.0, z_ranges=None, mask_threshold=26.0, edge_band=16):
        self.name, self.image, self.depth_map, self.power = name, image_bgr, depth_map, power
        self.priority, self.z_ranges = priority, z_ranges
        shape = ref_mask.shape
        rough, _ = views.fit_view(subject_mask, depth_map.scale, ref_mask)
        # la référence sans ce qui dépasse loin du sujet (lames, arme) : on ne cale et on ne peint que le sujet
        near = cv2.dilate(views.warp_mask(subject_mask, rough, shape).astype(np.uint8),
                          cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * keep_radius + 1, 2 * keep_radius + 1)))
        self.ref_mask = ref_mask & near.astype(bool)
        (self.s, self.tx, self.ty), self.iou = views.fit_view(subject_mask, depth_map.scale, self.ref_mask, start=rough)
        self.flow = None
        if nonrigid:
            fitted = views.warp_mask(subject_mask, (self.s, self.tx, self.ty), shape)
            self.flow = views.contour_flow(fitted, self.ref_mask)
            moved = cv2.remap(self.ref_mask.astype(np.uint8),
                              (np.mgrid[0:shape[0], 0:shape[1]][1] + self.flow[..., 0]).astype(np.float32),
                              (np.mgrid[0:shape[0], 0:shape[1]][0] + self.flow[..., 1]).astype(np.float32),
                              cv2.INTER_NEAREST).astype(bool)
            self.iou_nonrigid = np.count_nonzero(moved & fitted) / max(np.count_nonzero(moved | fitted), 1)
        inner = cv2.erode(self.ref_mask.astype(np.uint8), np.ones((2 * erode + 1, 2 * erode + 1), np.uint8))
        # près du bord, les pixels couleur de fond (jours entre les mèches, sous les bras) ne sont pas le personnage
        img = cv2.GaussianBlur(image_bgr.astype(np.float32), (0, 0), 1.0)
        background = np.median(np.concatenate([img[:6].reshape(-1, 3), img[-6:].reshape(-1, 3)]), axis=0)
        like_background = np.linalg.norm(img - background, axis=2) < mask_threshold
        core = cv2.erode(self.ref_mask.astype(np.uint8), np.ones((2 * edge_band + 1, 2 * edge_band + 1), np.uint8))
        gaps = cv2.dilate((like_background & (core == 0)).astype(np.uint8), np.ones((5, 5), np.uint8))
        inner[gaps > 0] = 0
        self.soft_mask = cv2.GaussianBlur(inner.astype(np.float32), (0, 0), 1.0)
        # bords de profondeur : zones où un petit décalage ferait peindre la mauvaise pièce
        depth = np.where(np.isfinite(depth_map.depth), depth_map.depth, 10.0)
        local_min = cv2.erode(depth, np.ones((9, 9), np.uint8))
        local_max = cv2.dilate(depth, np.ones((9, 9), np.uint8))
        self.depth_edge = cv2.GaussianBlur(((local_max - local_min) > 0.03).astype(np.float32), (0, 0), 2.0)

    def ref_px(self, uvd):
        """Pixels de la référence pour des points (N, 3) projetés (u, v, profondeur)."""
        pix = self.depth_map.to_px(uvd[:, :2])
        x = (self.s * pix[:, 0] + self.tx).astype(np.float32)
        y = (self.s * pix[:, 1] + self.ty).astype(np.float32)
        if self.flow is not None:
            dx = sample_at(np.ascontiguousarray(self.flow[..., 0]), x, y)
            dy = sample_at(np.ascontiguousarray(self.flow[..., 1]), x, y)
            x, y = x + dx, y + dy
        return x, y

    def sample(self, texels):
        """Couleur (N, 3 BGR flottant) et poids (N) de la vue pour chaque texel."""
        uvd = views.project(texels.pos, self.name)
        x, y = self.ref_px(uvd)
        color = sample_at(self.image, x, y, cv2.INTER_CUBIC, None)
        inside = sample_at(self.soft_mask, x, y)
        inside = np.where(inside > 0.5, inside, 0.0)
        forward = views.VIEW_AXES[self.name][1]
        facing = np.clip(-(texels.nrm @ forward), 0.0, 1.0)
        visible = self.depth_map.visible(uvd)
        pix = self.depth_map.to_px(uvd[:, :2])
        edge = sample_at(self.depth_edge, pix[:, 0].astype(np.float32), pix[:, 1].astype(np.float32), border_value=1.0)
        weight = self.priority * facing ** self.power * visible * inside * (1.0 - 0.85 * edge)
        if self.z_ranges:
            # la vue ne sert que dans certaines tranches de hauteur (bords adoucis sur 6 cm)
            z = texels.pos[:, 2]
            band = np.zeros_like(z)
            for lo, hi in self.z_ranges:
                band = np.maximum(band, np.clip((z - lo) / 0.06, 0, 1) * np.clip((hi - z) / 0.06, 0, 1))
            weight = weight * band
        return color.astype(np.float32), weight.astype(np.float32)


def best_facing(texels, view_list):
    """Par texel, à quel point il fait face à la meilleure vue (1 : de face ; 0 : de profil ou de dos), caché ou non."""
    best = np.zeros(texels.count, np.float32)
    for view in view_list:
        best = np.maximum(best, np.clip(-(texels.nrm @ views.VIEW_AXES[view.name][1]), 0.0, 1.0))
    return best


def blend(texels, view_list, floor=0.12):
    """Mélange des vues : couleur (N, 3) et confiance (N) ; sous `floor`, le texel sera rempli par ses voisins."""
    total = np.zeros((texels.count, 3), np.float32)
    weight_sum = np.zeros(texels.count, np.float32)
    best = np.zeros(texels.count, np.float32)
    for view in view_list:
        color, weight = view.sample(texels)
        sharp = weight ** 6          # la meilleure vue domine nettement : évite les doubles contours
        total += color * sharp[:, None]
        weight_sum += sharp
        best = np.maximum(best, weight)
    color = total / np.maximum(weight_sum, 1e-8)[:, None]
    return color, best


def fill_from_neighbours(texels, color, confidence, guide, floor=0.12, k=12, with_distance=False):
    """Remplit les texels peu sûrs avec la couleur de texels sûrs proches en 3D et de même matière.
    `guide` (N, 3) est l'ancienne texture : deux texels de couleur ancienne proche sont de la même matière.
    `with_distance` renvoie aussi, par texel, la distance (m) au texel sûr le plus proche (0 pour les sûrs)."""
    good = confidence >= floor
    bad = ~good
    nearest = np.zeros(texels.count, np.float32)
    if not bad.any() or not good.any():
        return (color, nearest) if with_distance else color
    rng = np.random.default_rng(7)
    good_idx = np.nonzero(good)[0]
    if len(good_idx) > 1_500_000:
        good_idx = rng.choice(good_idx, 1_500_000, replace=False)
    tree = cKDTree(texels.pos[good_idx])
    bad_idx = np.nonzero(bad)[0]
    out = color.copy()
    for start in range(0, len(bad_idx), 400_000):
        chunk = bad_idx[start:start + 400_000]
        dist, nn = tree.query(texels.pos[chunk], k=k, workers=-1)
        neighbours = good_idx[nn]
        guide_diff = np.linalg.norm(guide[neighbours] - guide[chunk][:, None, :], axis=2)
        normal_dot = np.clip((texels.nrm[neighbours] * texels.nrm[chunk][:, None, :]).sum(2), -1.0, 1.0)
        w = np.exp(-(dist / 0.035) ** 2) * np.exp(-(guide_diff / 30.0) ** 2) * (0.35 + 0.65 * np.clip(normal_dot, 0, 1))
        w = np.maximum(w, 1e-9)
        filled = (color[neighbours] * w[:, :, None]).sum(1) / w.sum(1)[:, None]
        # fondu avec la projection quand elle n'est pas nulle (bords de zone)
        t = np.clip(confidence[chunk] / floor, 0.0, 1.0)[:, None]
        out[chunk] = filled * (1.0 - t) + color[chunk] * t
        nearest[chunk] = dist[:, 0]
    return (out, nearest) if with_distance else out


def _lab(bgr):
    return cv2.cvtColor((np.clip(bgr, 0, 255) / 255.0).astype(np.float32).reshape(-1, 1, 3), cv2.COLOR_BGR2Lab).reshape(-1, 3)


def _bgr(lab):
    return cv2.cvtColor(lab.astype(np.float32).reshape(-1, 1, 3), cv2.COLOR_Lab2BGR).reshape(-1, 3) * 255.0


def recolor_unseen(texels, color, confidence, guide, old, floor=0.12, classes=10, softness=9.0, sure=0.3):
    """Texels peu sûrs : garde l'ancien dessin (`old`, N×3) et le ramène aux teintes de la référence.

    Les matières sont des classes de couleur de l'ancienne texture (`guide`, floutée). Pour chaque classe, les texels
    bien vus donnent la moyenne et l'écart-type avant / après ; l'ancien texel est transposé par ces statistiques
    (classes mélangées en douceur). À utiliser quand l'ancienne texture est juste de forme mais fausse de teinte."""
    bad = confidence < floor
    seen = confidence >= sure
    if not bad.any() or np.count_nonzero(seen) < 1000:
        return color
    rng = np.random.default_rng(7)
    guide_lab = _lab(guide)
    sample = rng.choice(texels.count, min(texels.count, 200_000), replace=False)
    criteria = (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 40, 0.2)
    cv2.setRNGSeed(7)
    _, _, centers = cv2.kmeans(guide_lab[sample], classes, None, criteria, 3, cv2.KMEANS_PP_CENTERS)
    seen_idx = np.nonzero(seen)[0]
    if len(seen_idx) > 600_000:
        seen_idx = rng.choice(seen_idx, 600_000, replace=False)
    old_seen, new_seen = _lab(old[seen_idx]), _lab(color[seen_idx])

    def membership(lab):
        d2 = ((lab[:, None, :] - centers[None, :, :]) ** 2).sum(2)
        w = np.exp(-(d2 - d2.min(1, keepdims=True)) / (2.0 * softness ** 2))
        return w / w.sum(1, keepdims=True)

    w_seen = membership(guide_lab[seen_idx])
    mass = w_seen.sum(0)
    mean_old = (w_seen[:, :, None] * old_seen[:, None, :]).sum(0) / np.maximum(mass, 1e-6)[:, None]
    mean_new = (w_seen[:, :, None] * new_seen[:, None, :]).sum(0) / np.maximum(mass, 1e-6)[:, None]
    var_old = (w_seen[:, :, None] * (old_seen[:, None, :] - mean_old[None]) ** 2).sum(0) / np.maximum(mass, 1e-6)[:, None]
    var_new = (w_seen[:, :, None] * (new_seen[:, None, :] - mean_new[None]) ** 2).sum(0) / np.maximum(mass, 1e-6)[:, None]
    gain = np.clip(np.sqrt(var_new / np.maximum(var_old, 1e-3)), 0.6, 1.6)
    # classe presque jamais vue : statistiques globales
    rare = mass < 0.002 * len(seen_idx)
    if rare.any():
        g_old, g_new = old_seen.mean(0), new_seen.mean(0)
        mean_new[rare] = mean_old[rare] + (g_new - g_old)
        gain[rare] = 1.0
    out = color.copy()
    bad_idx = np.nonzero(bad)[0]
    for start in range(0, len(bad_idx), 500_000):
        chunk = bad_idx[start:start + 500_000]
        w = membership(guide_lab[chunk])
        lab = _lab(old[chunk])
        moved = (w[:, :, None] * ((lab[:, None, :] - mean_old[None]) * gain[None] + mean_new[None])).sum(1)
        filled = _bgr(moved)
        t = np.clip(confidence[chunk] / floor, 0.0, 1.0)[:, None]
        out[chunk] = filled * (1.0 - t) + color[chunk] * t
    return out


def write_atlas(texels, color, padding=24):
    """Image BGR de l'atlas ; les îlots sont dilatés dans le vide pour que les mipmaps ne bavent pas."""
    size = texels.size
    atlas = np.zeros((size, size, 3), np.float32)
    covered = np.zeros((size, size), np.uint8)
    atlas[texels.ys, texels.xs] = color
    covered[texels.ys, texels.xs] = 1
    from scipy import ndimage
    _, nearest = ndimage.distance_transform_edt(covered == 0, return_indices=True)
    atlas = atlas[nearest[0], nearest[1]]
    return np.clip(atlas, 0, 255).astype(np.uint8), covered.astype(bool)


def emission_map(atlas_bgr, hue_range, min_saturation, min_value, softness=40.0, glow_radius=0.0, fill=0.0):
    """Carte d'émission : les zones lumineuses de la référence (fissures d'énergie, gemmes), repérées par leur
    teinte (OpenCV : 0 à 180), leur saturation et leur clarté (0 à 255). Le reste vaut `fill` × la couleur : un
    éclat propre qui garde la peinture lisible dans l'ombre (0 = noir)."""
    hsv = cv2.cvtColor(atlas_bgr, cv2.COLOR_BGR2HSV).astype(np.float32)
    lo, hi = hue_range
    hue = hsv[..., 0]
    in_hue = ((hue >= lo) & (hue <= hi)) if lo <= hi else ((hue >= lo) | (hue <= hi))
    strength = np.clip((hsv[..., 1] - min_saturation) / softness, 0, 1) * np.clip((hsv[..., 2] - min_value) / softness, 0, 1)
    mask = in_hue.astype(np.float32) * strength
    if glow_radius > 0:
        mask = np.maximum(mask, 0.6 * cv2.GaussianBlur(mask, (0, 0), glow_radius))
    return np.clip(atlas_bgr.astype(np.float32) * np.maximum(mask, fill)[..., None], 0, 255).astype(np.uint8), mask
