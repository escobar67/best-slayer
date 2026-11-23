"""Tissus préparés pour la simulation Blender (assemble_fb.py) et textures de tissu générées."""
import numpy as np, math
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as ndi
def sheet(h, name, rows, cols, ring_fn, mat, cloth, bones_fn, pin_rows=1):
    """ring_fn(t_row, c_frac) -> point interne (X,Y,Z) ; maillage régulier rows x cols, UV (c, 1-r)."""
    V = np.array([ring_fn(r / rows, c / cols) for r in range(rows + 1) for c in range(cols + 1)])
    idx = lambda r, c: r * (cols + 1) + c
    F = np.array([[idx(r, c), idx(r, c + 1), idx(r + 1, c + 1), idx(r + 1, c)] for r in range(rows) for c in range(cols)])
    UV = np.array([[c / cols, 1 - r / rows] for r in range(rows + 1) for c in range(cols + 1)], np.float32)
    W = bones_fn(V); pin = np.array([1.0 if r < pin_rows else 0.0 for r in range(rows + 1) for c in range(cols + 1)])
    import os
    np.savez_compressed(h.out + "/" + name + ".npz", V=h.toB(V).astype(np.float32), F=F.astype(np.int32), UVc=UV[F], W=W.astype(np.float32), smooth=np.array(True), pin=pin)
    h.pieces.append(dict(name=name, mat=mat, cloth=cloth)); print("tissu", name, len(V), "sommets")
def height_weights(h, chain):
    """chain : [(os, hauteur Y interne)] du haut vers le bas -> poids par hauteur."""
    def fn(V):
        W = np.zeros((len(V), len(h.B)), np.float32); ys = [y for _, y in chain]; names = [n for n, _ in chain]
        for i, y in enumerate(V[:, 1]):
            if y >= ys[0]: W[i, h.B.index(names[0])] = 1; continue
            if y <= ys[-1]: W[i, h.B.index(names[-1])] = 1; continue
            for k in range(len(ys) - 1):
                if ys[k + 1] <= y <= ys[k]: t = (ys[k] - y) / (ys[k] - ys[k + 1]); W[i, h.B.index(names[k])] = 1 - t; W[i, h.B.index(names[k + 1])] = t
        return W
    return fn
def fbm(rng, shape, sigmas, amps):
    o = np.zeros(shape, np.float32)
    for s, a in zip(sigmas, amps): o += a * ndi.gaussian_filter(rng.standard_normal(shape).astype(np.float32), s, mode="wrap") * float(np.sqrt(np.prod(s)))
    return (o - o.mean()) / o.std()
def velvet_cape(path, W=1024, H=1536, seed=2):
    """Velours rouge profond, plis verticaux, galons brodés or sur les bords avant et l'ourlet, rinceaux de feuilles."""
    rng = np.random.default_rng(seed); v = np.linspace(0, 1, H)[:, None]; u = np.linspace(0, 1, W)[None, :]
    folds = fbm(rng, (H, W), [(140, 9), (70, 5), (220, 20)], [1, 0.5, 0.8]); nap = fbm(rng, (H, W), [(1.2, 1.2), (4, 2)], [1, 0.5])
    base = np.array([0.36, 0.045, 0.05]); deep = np.array([0.16, 0.015, 0.02]); hi = np.array([0.55, 0.10, 0.09])
    t = np.clip(0.5 + 0.28 * folds, 0, 1)[..., None]; col = deep + (base - deep) * np.clip(t * 1.6, 0, 1) + (hi - base) * np.clip(t * 2 - 1.1, 0, 1)
    col = col * (1 + 0.05 * nap[..., None])
    img = Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)); dr = ImageDraw.Draw(img)
    gold = (196, 150, 64); gold2 = (150, 108, 40)
    def band(x0, x1, vertical=True):
        if vertical:
            dr.rectangle([x0, 0, x1, H], fill=(120, 20, 22)); dr.line([(x0 + 3, 0), (x0 + 3, H)], fill=gold, width=4); dr.line([(x1 - 3, 0), (x1 - 3, H)], fill=gold, width=4)
            cx = (x0 + x1) / 2; ys = np.arange(0, H, 2); xs = cx + (x1 - x0) * 0.22 * np.sin(ys / 38.0); dr.line(list(zip(xs, ys)), fill=gold2, width=3)
            for yy in range(10, H, 38):
                s = 1 if (yy // 38) % 2 else -1; x = cx + (x1 - x0) * 0.22 * math.sin(yy / 38.0); dr.ellipse([x + s * 6 - 7, yy - 4, x + s * 6 + 7, yy + 4], fill=gold)
        else:
            dr.rectangle([0, x0, W, x1], fill=(120, 20, 22)); dr.line([(0, x0 + 3), (W, x0 + 3)], fill=gold, width=4); dr.line([(0, x1 - 3), (W, x1 - 3)], fill=gold, width=4)
            cy = (x0 + x1) / 2; xs = np.arange(0, W, 2); ys = cy + (x1 - x0) * 0.22 * np.sin(xs / 38.0); dr.line(list(zip(xs, ys)), fill=gold2, width=3)
            for xx in range(10, W, 38):
                s = 1 if (xx // 38) % 2 else -1; y = cy + (x1 - x0) * 0.22 * math.sin(xx / 38.0); dr.ellipse([xx - 4, y + s * 6 - 7, xx + 4, y + s * 6 + 7], fill=gold)
    band(0, 64); band(W - 64, W); band(H - 70, H - 4, vertical=False)
    for _ in range(46):     # rinceaux épars sur le velours
        x, y = rng.uniform(90, W - 90), rng.uniform(60, H - 110); ang = rng.uniform(-0.4, 0.4) + math.pi / 2; L = rng.uniform(40, 80); pts = []
        for k in range(12): pts.append((x + math.cos(ang) * L * k / 11 + 6 * math.sin(k), y + math.sin(ang) * L * k / 11))
        dr.line(pts, fill=gold2, width=2)
        for k in range(2, 12, 3): px, py = pts[k]; s = 1 if k % 2 else -1; dr.ellipse([px + s * 5 - 5, py - 3, px + s * 5 + 5, py + 3], fill=gold)
    img.save(path)


def velvet_cape2(path, W=1024, H=1536, seed=2, band=44, hem=56, eclat=1.0, plis=0.28, galons_dos=()):
    """Velours rouge (plis, damassé ton sur ton), galons sombres bordés d'or avec rinceau de feuilles sur les bords avant et l'ourlet."""
    rng = np.random.default_rng(seed); v = np.linspace(0, 1, H)[:, None]; u = np.linspace(0, 1, W)[None, :]
    folds = fbm(rng, (H, W), [(140, 9), (70, 5), (220, 20)], [1, 0.5, 0.8]); nap = fbm(rng, (H, W), [(1.2, 1.2), (4, 2)], [1, 0.5])
    base = np.array([0.32, 0.035, 0.045]) * eclat; deep = np.array([0.14, 0.012, 0.02]) * eclat; hi = np.array([0.46, 0.075, 0.075]) * eclat
    t = np.clip(0.5 + plis * folds, 0, 1)[..., None]; col = deep + (base - deep) * np.clip(t * 1.6, 0, 1) + (hi - base) * np.clip(t * 2 - 1.1, 0, 1)
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    dam = np.sin(xx / 22.0 + 2.2 * np.sin(yy / 31.0)) * np.sin(yy / 26.0 + 1.8 * np.sin(xx / 19.0))
    col = col * (1 + 0.05 * nap[..., None] - 0.07 * (dam > 0.55)[..., None])
    img = Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)); dr = ImageDraw.Draw(img)
    gold = (206, 160, 78); gold2 = (168, 124, 52); dark = (92, 14, 18)
    def vine(p0, p1, period=46, amp=0.22, width=None, vertical=True):
        x0, x1 = p0, p1; w = (x1 - x0)
        if vertical:
            dr.rectangle([x0, 0, x1, H], fill=dark); dr.line([(x0 + 2, 0), (x0 + 2, H)], fill=gold, width=3); dr.line([(x1 - 2, 0), (x1 - 2, H)], fill=gold, width=3)
            cx = (x0 + x1) / 2; ys = np.arange(0, H, 2); xs = cx + w * amp * np.sin(ys / period * 2 * np.pi); dr.line(list(zip(xs, ys)), fill=gold2, width=2)
            for k, yv in enumerate(range(6, H, period // 2)):
                s_ = 1 if k % 2 else -1; xv = cx + w * amp * math.sin(yv / period * 2 * math.pi)
                dr.polygon([(xv, yv), (xv + s_ * 9, yv - 6), (xv + s_ * 14, yv + 1), (xv + s_ * 6, yv + 5)], fill=gold)
        else:
            dr.rectangle([0, x0, W, x1], fill=dark); dr.line([(0, x0 + 2), (W, x0 + 2)], fill=gold, width=3); dr.line([(0, x1 - 2), (W, x1 - 2)], fill=gold, width=3)
            cy = (x0 + x1) / 2; xs = np.arange(0, W, 2); ys = cy + w * amp * np.sin(xs / period * 2 * np.pi); dr.line(list(zip(xs, ys)), fill=gold2, width=2)
            for k, xv in enumerate(range(6, W, period // 2)):
                s_ = 1 if k % 2 else -1; yv = cy + w * amp * math.sin(xv / period * 2 * math.pi)
                dr.polygon([(xv, yv), (xv - 6, yv + s_ * 9), (xv + 1, yv + s_ * 14), (xv + 5, yv + s_ * 6)], fill=gold)
    vine(0, band); vine(W - band, W)
    for u_ in galons_dos: vine(int(u_ * W) - band // 3, int(u_ * W) + band // 3, period=40)      # galons des bords du manteau, vus de dos
    vine(H - hem, H - 2, vertical=False)
    img = img.filter(ImageFilter.GaussianBlur(0.6)); img.save(path)
