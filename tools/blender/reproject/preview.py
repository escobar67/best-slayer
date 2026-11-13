"""Aperçu orthographique d'un maillage texturé (sans éclairage), pour contrôler une cuisson sans lancer le jeu."""
import cv2
import numpy as np

from . import views


def render(mesh_atlases, yaw_deg=0.0, px_per_m=520.0, background=(96, 92, 90)):
    """Image BGR des maillages [(MeshData, atlas BGR)] vus de face (0°), de dos (180°) ou d'un angle quelconque."""
    yaw = np.radians(yaw_deg)
    right = np.array([np.cos(yaw), np.sin(yaw), 0.0])       # 0° : +X à droite, la caméra regarde vers +Y
    forward = np.array([-np.sin(yaw), np.cos(yaw), 0.0])
    layers = []
    for mesh, atlas in mesh_atlases:
        uvd = np.stack([mesh.pos @ right, mesh.pos @ views.UP, mesh.pos @ forward], axis=-1)
        layers.append((mesh, atlas, uvd))
    all_uvd = np.concatenate([l[2] for l in layers])
    lo = all_uvd[..., :2].reshape(-1, 2).min(0) - 0.06
    hi = all_uvd[..., :2].reshape(-1, 2).max(0) + 0.06
    w, h = int((hi[0] - lo[0]) * px_per_m), int((hi[1] - lo[1]) * px_per_m)
    ids = np.full((h, w), -1, np.int32)
    offsets, total = [], 0
    for mesh, _, _ in layers:
        offsets.append(total)
        total += len(mesh.pos)
    pix = np.stack([(all_uvd[..., 0] - lo[0]) * px_per_m, (hi[1] - all_uvd[..., 1]) * px_per_m], axis=-1)
    fixed = np.round(pix * 16).astype(np.int32)
    for i in np.argsort(-all_uvd[..., 2].mean(1)):
        cv2.fillConvexPoly(ids, fixed[i], int(i), shift=4)
    out = np.empty((h, w, 3), np.uint8)
    out[:] = background
    ys, xs = np.nonzero(ids >= 0)
    tri = ids[ys, xs]
    a, b, c = pix[tri, 0], pix[tri, 1], pix[tri, 2]
    p = np.stack([xs, ys], axis=1).astype(np.float32)
    v0, v1, v2 = b - a, c - a, p - a
    d00, d01, d11 = (v0 * v0).sum(1), (v0 * v1).sum(1), (v1 * v1).sum(1)
    d20, d21 = (v2 * v0).sum(1), (v2 * v1).sum(1)
    denom = d00 * d11 - d01 * d01
    denom[np.abs(denom) < 1e-12] = 1e-12
    w1 = np.clip((d11 * d20 - d01 * d21) / denom, 0, 1)
    w2 = np.clip((d00 * d21 - d01 * d20) / denom, 0, 1)
    w0 = np.clip(1 - w1 - w2, 0, 1)
    all_uv = np.concatenate([l[0].uv for l in layers])
    uv = all_uv[tri, 0] * w0[:, None] + all_uv[tri, 1] * w1[:, None] + all_uv[tri, 2] * w2[:, None]
    for k, (mesh, atlas, _) in enumerate(layers):
        sel = (tri >= offsets[k]) & (tri < offsets[k] + len(mesh.pos))
        size = atlas.shape[0]
        tx = np.clip((uv[sel, 0] * size).astype(int), 0, size - 1)
        ty = np.clip(((1 - uv[sel, 1]) * size).astype(int), 0, size - 1)
        out[ys[sel], xs[sel]] = atlas[ty, tx]
    return out


def sheet(mesh_atlases, yaws=(0, 180, 90, 270), **kwargs):
    """Planche de plusieurs vues côte à côte."""
    tiles = [render(mesh_atlases, yaw, **kwargs) for yaw in yaws]
    height = max(t.shape[0] for t in tiles)
    tiles = [cv2.copyMakeBorder(t, 0, height - t.shape[0], 0, 0, cv2.BORDER_REPLICATE) for t in tiles]
    return np.hstack(tiles)
