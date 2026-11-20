"""Recalage planche de poses (vue de face) → référence T-pose haute définition : similitude par points SIFT (RANSAC),
puis correction locale par flot optique dense (champ lissé). Renvoie une fonction px planche → px référence."""
import numpy as np, cv2
from scipy import ndimage as ndi
def register(sheet_rgb, sheet_box, ref_rgb, flow=True, verbose=True):
    x0, y0, x1, y1 = sheet_box
    A = (np.clip(sheet_rgb[y0:y1, x0:x1], 0, 1) * 255).astype(np.uint8); B = (np.clip(ref_rgb, 0, 1) * 255).astype(np.uint8)
    ga = cv2.cvtColor(A, cv2.COLOR_RGB2GRAY); gb = cv2.cvtColor(B, cv2.COLOR_RGB2GRAY)
    k = gb.shape[0] / ga.shape[0]; gau = cv2.resize(ga, None, fx=k, fy=k, interpolation=cv2.INTER_CUBIC)
    sift = cv2.SIFT_create(6000); ka, da = sift.detectAndCompute(gau, None); kb, db = sift.detectAndCompute(gb, None)
    m = cv2.BFMatcher().knnMatch(da, db, k=2); good = [a for a, b in m if a.distance < 0.75 * b.distance]
    pa = np.float32([ka[g.queryIdx].pt for g in good]) / k + [x0, y0]; pb = np.float32([kb[g.trainIdx].pt for g in good])
    M, inl = cv2.estimateAffinePartial2D(pa, pb, method=cv2.RANSAC, ransacReprojThreshold=6.0, maxIters=5000)
    inl = inl.ravel().astype(bool); res = np.linalg.norm((pa[inl] @ M[:, :2].T + M[:, 2]) - pb[inl], axis=1)
    if verbose: print("  recalage planche→référence : %d appariements, %d retenus, échelle %.3f, écart médian %.1f px réf" % (len(good), inl.sum(), np.hypot(*M[0, :2]), np.median(res)))
    def sim(fx, fy): return M[0, 0] * fx + M[0, 1] * fy + M[0, 2], M[1, 0] * fx + M[1, 1] * fy + M[1, 2]
    if not flow: return sim, M
    # correction locale : appariements cohérents (écart < 40 px après similitude) → déplacement lissé (plaque mince)
    from scipy.interpolate import RBFInterpolator
    sx_, sy_ = sim(pa[:, 0], pa[:, 1]); r_ = np.hypot(sx_ - pb[:, 0], sy_ - pb[:, 1]); ok = r_ < 40
    P = pa[ok]; D = np.stack([pb[ok, 0] - sx_[ok], pb[ok, 1] - sy_[ok]], 1)
    anc = np.array([[x0, y0], [x1, y0], [x0, y1], [x1, y1], [(x0 + x1) / 2, y0], [(x0 + x1) / 2, y1], [x0, (y0 + y1) / 2], [x1, (y0 + y1) / 2]], np.float32)
    rb = RBFInterpolator(np.concatenate([P, anc]), np.concatenate([D, np.zeros((len(anc), 2))]), kernel="thin_plate_spline", smoothing=flow if isinstance(flow, float) else 50.0)
    if verbose: print("  correction locale : %d points, déplacement médian %.1f px, max %.1f px" % (ok.sum(), np.median(np.hypot(*D.T)), np.hypot(*D.T).max()))
    st = 2; gy, gx = np.mgrid[y0:y1:st, x0:x1:st].astype(np.float64); gp = np.stack([gx.ravel(), gy.ravel()], 1)
    dm = np.concatenate([rb(gp[i:i + 20000]) for i in range(0, len(gp), 20000)]).reshape(gx.shape + (2,))      # déplacement précalculé (pas de 2 px)
    def fn(fx, fy):
        fx = np.asarray(fx, np.float64); fy = np.asarray(fy, np.float64)
        rx, ry = sim(fx, fy); cy, cx = (fy - y0) / st, (fx - x0) / st
        return rx + ndi.map_coordinates(dm[..., 0], [cy, cx], order=1, mode="nearest"), ry + ndi.map_coordinates(dm[..., 1], [cy, cx], order=1, mode="nearest")
    return fn, M
def filled(ref_rgb, thr=0.07):
    bgc = np.median(np.concatenate([ref_rgb[:20, :20].reshape(-1, 3), ref_rgb[:20, -20:].reshape(-1, 3)]), 0)
    fg = np.linalg.norm(ref_rgb - bgc, axis=2) > thr; fg = ndi.binary_opening(fg, iterations=2); fg = ndi.binary_fill_holes(fg)
    idx = ndi.distance_transform_edt(~ndi.binary_erosion(fg, iterations=2), return_distances=False, return_indices=True)
    return ref_rgb[idx[0], idx[1]], fg
