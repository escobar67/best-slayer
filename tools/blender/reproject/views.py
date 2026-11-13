"""Vues orthographiques (face, dos, profils) : projection, carte de profondeur, découpe et calage des références."""
import cv2
import numpy as np

# Pour chaque vue : axe monde qui va vers la droite de l'image (u), et direction du regard de la caméra (d).
# Le personnage regarde vers -Y et sa gauche est +X.
VIEW_AXES = {
    "face": (np.array([1.0, 0.0, 0.0]), np.array([0.0, 1.0, 0.0])),
    "dos": (np.array([-1.0, 0.0, 0.0]), np.array([0.0, -1.0, 0.0])),
    # profil gauche du personnage : la caméra est à sa gauche (+X) et regarde vers -X ; il regarde à droite de l'image
    "profil_gauche": (np.array([0.0, 1.0, 0.0]), np.array([-1.0, 0.0, 0.0])),
    # profil droit : la caméra est à sa droite (-X) et regarde vers +X ; il regarde à gauche... de lui, à droite de l'image
    "profil_droit": (np.array([0.0, -1.0, 0.0]), np.array([1.0, 0.0, 0.0])),
}
UP = np.array([0.0, 0.0, 1.0])


def project(points, view):
    """Coordonnées (u, v, profondeur) en mètres des `points` monde (…, 3) pour la vue ; v monte, profondeur s'éloigne."""
    right, forward = VIEW_AXES[view]
    return np.stack([points @ right, points @ UP, points @ forward], axis=-1)


class DepthMap:
    """Carte de profondeur orthographique de plusieurs maillages (algorithme du peintre, du plus loin au plus près)."""

    def __init__(self, tris_uvd, px_per_m=900.0, margin=0.08, bounds=None):
        if bounds is None:
            lo = tris_uvd[..., :2].reshape(-1, 2).min(0) - margin
            hi = tris_uvd[..., :2].reshape(-1, 2).max(0) + margin
        else:
            lo, hi = bounds
        self.lo, self.hi, self.scale = lo, hi, px_per_m
        self.w = int(np.ceil((hi[0] - lo[0]) * px_per_m))
        self.h = int(np.ceil((hi[1] - lo[1]) * px_per_m))
        self.depth = np.full((self.h, self.w), np.inf, np.float32)
        order = np.argsort(-tris_uvd[..., 2].mean(1))
        pix = self.to_px(tris_uvd[..., :2])
        mean_depth = tris_uvd[..., 2].min(1)
        for i in order:
            cv2.fillConvexPoly(self.depth, np.round(pix[i] * 16).astype(np.int32), float(mean_depth[i]), shift=4)
        self.mask = np.isfinite(self.depth)

    def to_px(self, uv):
        """(u, v) mètres -> pixels (x vers la droite, y vers le bas)."""
        x = (uv[..., 0] - self.lo[0]) * self.scale
        y = (self.hi[1] - uv[..., 1]) * self.scale
        return np.stack([x, y], axis=-1)

    def visible(self, uvd, tolerance=0.02):
        """Vrai pour les points (N, 3) qui ne sont pas cachés par une surface plus proche de la caméra."""
        pix = self.to_px(uvd[:, :2])
        x = np.clip(np.round(pix[:, 0]).astype(int), 0, self.w - 1)
        y = np.clip(np.round(pix[:, 1]).astype(int), 0, self.h - 1)
        return uvd[:, 2] <= self.depth[y, x] + tolerance


def figure_mask(image_bgr, threshold=26.0):
    """Masque du personnage sur le fond gris uni d'une planche de référence."""
    img = image_bgr.astype(np.float32)
    border = np.concatenate([img[:6].reshape(-1, 3), img[-6:].reshape(-1, 3), img[:, :6].reshape(-1, 3), img[:, -6:].reshape(-1, 3)])
    background = np.median(border, axis=0)
    blur = cv2.GaussianBlur(img, (0, 0), 1.0)
    distance = np.linalg.norm(blur - background, axis=2)
    mask = (distance > threshold).astype(np.uint8)
    mask = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8))
    count, labels, stats, _ = cv2.connectedComponentsWithStats(mask)
    keep = np.zeros_like(mask)
    for i in range(1, count):
        if stats[i, cv2.CC_STAT_AREA] > 0.002 * mask.size:
            keep[labels == i] = 1
    # bouche les trous intérieurs (zones du personnage proches du gris du fond)
    flood = keep.copy()
    h, w = keep.shape
    canvas = np.zeros((h + 2, w + 2), np.uint8)
    cv2.floodFill(flood, canvas, (0, 0), 2)
    holes = (flood == 0)
    hole_count, hole_labels, hole_stats, _ = cv2.connectedComponentsWithStats(holes.astype(np.uint8))
    for i in range(1, hole_count):
        if hole_stats[i, cv2.CC_STAT_AREA] < 0.004 * mask.size:
            keep[hole_labels == i] = 1
    return keep.astype(bool)


def warp_mask(mask, params, shape):
    """Masque du modèle envoyé dans l'image de référence par la similitude (s, tx, ty)."""
    s, tx, ty = params
    return cv2.warpAffine(mask.astype(np.uint8), np.array([[s, 0, tx], [0, s, ty]], np.float32),
                          (shape[1], shape[0]), flags=cv2.INTER_NEAREST).astype(bool)


def signed_distance(mask, clip=24.0):
    """Distance signée au contour (positive dedans), bornée à ±clip pixels."""
    inside = cv2.distanceTransform(mask.astype(np.uint8), cv2.DIST_L2, 5)
    outside = cv2.distanceTransform((~mask).astype(np.uint8), cv2.DIST_L2, 5)
    return np.clip(inside - outside, -clip, clip)


def contour_flow(model_mask, ref_mask, smooth=7.0, limit=28.0):
    """Champ (H, W, 2) qui amène le contour du modèle sur celui de la référence : pour un pixel p du modèle, le
    point correspondant de la référence est p + champ(p). Flot optique entre les distances signées, puis lissage."""
    clip = 24.0
    a = ((signed_distance(model_mask, clip) + clip) * (255.0 / (2 * clip))).astype(np.uint8)
    b = ((signed_distance(ref_mask, clip) + clip) * (255.0 / (2 * clip))).astype(np.uint8)
    flow = cv2.calcOpticalFlowFarneback(a, b, None, pyr_scale=0.5, levels=4, winsize=31, iterations=6,
                                        poly_n=7, poly_sigma=1.5, flags=0)
    flow = np.clip(flow, -limit, limit)
    flow = cv2.GaussianBlur(flow, (0, 0), smooth)
    return flow


def fit_view(model_mask, model_scale, ref_mask, start=None):
    """Similitude (échelle s, décalage tx, ty) qui envoie les pixels de la carte du modèle sur ceux de la référence :
    x_ref = s * x_modèle + tx. Départ sur les boîtes englobantes, puis descente sur le recouvrement (IoU)."""
    def bbox(mask):
        ys, xs = np.nonzero(mask)
        return xs.min(), ys.min(), xs.max(), ys.max()

    mx0, my0, mx1, my1 = bbox(model_mask)
    rx0, ry0, rx1, ry1 = bbox(ref_mask)
    s = (ry1 - ry0) / (my1 - my0)
    tx = (rx0 + rx1) / 2 - s * (mx0 + mx1) / 2
    ty = ry1 - s * my1
    ref = ref_mask.astype(np.uint8)

    def iou(params):
        s_, tx_, ty_ = params
        warped = cv2.warpAffine(model_mask.astype(np.uint8), np.array([[s_, 0, tx_], [0, s_, ty_]], np.float32),
                                (ref.shape[1], ref.shape[0]), flags=cv2.INTER_NEAREST)
        inter = np.count_nonzero(warped & ref)
        union = np.count_nonzero(warped | ref)
        return inter / max(union, 1)

    best = np.array([s, tx, ty], np.float64) if start is None else np.array(start, np.float64)
    best_score = iou(best)
    steps = np.array([0.02 * s, 6.0, 6.0])
    for _ in range(40):
        improved = False
        for k in range(3):
            for sign in (1, -1):
                trial = best.copy()
                trial[k] += sign * steps[k]
                score = iou(trial)
                if score > best_score:
                    best, best_score, improved = trial, score, True
        if not improved:
            steps *= 0.5
            if steps[1] < 0.2:
                break
    return best, best_score
