"""Visage peint proprement sur la tête MakeHuman (au lieu de projeter les 40 px du dessin) :
peau unie nuancée, occlusion ambiante calculée sur la géométrie, sourcils en poils, cils, lèvres, maquillage,
détail du dessin gardé seulement en haute fréquence (rides, expression). Yeux : globes à iris, pièce séparée."""
import numpy as np, math
from scipy import ndimage as ndi
def sstep(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)
def vertex_ao(V, N, tris, n_rays=24, dist=0.06, seed=0):
    import bpy, mathutils
    from mathutils.bvhtree import BVHTree
    bvh = BVHTree.FromPolygons([tuple(v) for v in V], [tuple(int(i) for i in t) for t in tris], epsilon=0.0)
    rng = np.random.default_rng(seed); ao = np.ones(len(V))
    d = rng.normal(size=(n_rays, 3)); d /= np.linalg.norm(d, axis=1, keepdims=True)
    for i in range(len(V)):
        n = N[i]; o = mathutils.Vector(V[i] + n * 0.0008); hit = 0; cnt = 0
        for k in range(n_rays):
            r = d[k] if d[k] @ n > 0 else -d[k]; r = 0.35 * n + 0.65 * r; r /= np.linalg.norm(r)
            loc, _, _, dd = bvh.ray_cast(o, mathutils.Vector(r), dist); cnt += 1
            if loc is not None: hit += 1 - dd / dist
        ao[i] = 1 - hit / cnt
    return ao
def landmarks(P, eyes, ctr):
    em = (eyes[0] + eyes[1]) / 2; eyeY = em[1]
    mid = (np.abs(P[:, 0] - em[0]) < 0.003) & (P[:, 2] > ctr[2])
    Q = P[mid]
    nose_band = Q[(Q[:, 1] < eyeY - 0.01) & (Q[:, 1] > eyeY - 0.08)]; nose = nose_band[np.argmax(nose_band[:, 2])]
    import os
    if os.environ.get("FACE_DEBUG"):
        for q in sorted(nose_band.tolist(), key=lambda q: -q[1])[::3]: print("   profil y %.3f z %.3f" % (q[1] - eyeY, q[2]))
    prof = {}
    for q in Q:
        b = round((q[1] - nose[1]) / 0.001)
        prof[b] = max(prof.get(b, -9), q[2])
    ks = np.arange(-60, -4); zs = np.array([prof.get(int(k), np.nan) for k in ks])
    ok = ~np.isnan(zs); zs = np.interp(ks, ks[ok], zs[ok]); zs_s = np.convolve(np.pad(zs, 2, mode="edge"), np.ones(5) / 5, "valid")
    best = None
    for i in range(1, len(ks) - 1):
        if not (-36 <= ks[i] <= -11): continue
        if zs_s[i] <= zs_s[i - 1] and zs_s[i] <= zs_s[i + 1]:
            up_ = zs_s[(ks > ks[i]) & (ks <= ks[i] + 9)].max(); lo_ = zs_s[(ks < ks[i]) & (ks >= ks[i] - 9)].max()
            depth = min(up_, lo_) - zs_s[i]
            if best is None or depth > best[0]: best = (depth, ks[i])
    crease_k = best[1] if best else -20
    mouthY = nose[1] + crease_k * 0.001
    chin = Q[(Q[:, 1] < mouthY)][:, 1].min()
    return dict(em=em, eyeY=eyeY, nose=nose, mouthY=mouthY, chinY=chin)
def curve_dist(fx, fy, cx, cy):
    """Distance de points (fx, fy) à une polyligne (cx, cy) et abscisse curviligne relative [0..1]."""
    P = np.stack([fx, fy], -1)[:, None, :]; A = np.stack([cx[:-1], cy[:-1]], -1)[None]; B = np.stack([cx[1:], cy[1:]], -1)[None]
    AB = B - A; t = np.clip(((P - A) * AB).sum(-1) / np.maximum((AB * AB).sum(-1), 1e-12), 0, 1)
    D = np.linalg.norm(P - (A + t[..., None] * AB), axis=-1); k = D.argmin(1)
    return D[np.arange(len(fx)), k], (k + t[np.arange(len(fx)), k]) / (len(cx) - 1)
def paint(pos, nrm, ao, L, face, proj=None, s=1.0, seed=1):
    rng = np.random.default_rng(seed); T = pos.shape[0]
    em, eyeY, mouthY = L["em"], L["eyeY"], L["mouthY"]
    fx = pos[..., 0] - em[0]; fy = pos[..., 1]; fz = nrm[..., 2]; front = sstep((fz - 0.05) / 0.35)
    skin = np.array(face["skin"], np.float32); img = np.ones(pos.shape, np.float32) * skin
    # nuances : joues, nez, front, menton, oreilles
    def blob(cx, cy, r): return np.exp(-(((fx - cx) ** 2 + (fy - cy) ** 2) / (r * r)))
    warm = np.array(face.get("warm", [1.10, 0.92, 0.88]), np.float32)
    w_ = 0.55 * (blob(0.036 * s, eyeY - 0.034 * s, 0.024 * s) + blob(-0.036 * s, eyeY - 0.034 * s, 0.024 * s)) + 0.45 * blob(0, L["nose"][1], 0.012 * s)
    w_ = np.clip(w_ * face.get("blush", 1.0), 0, 1)[..., None] * front[..., None]
    img = img * (1 - w_) + img * warm * w_
    img *= (1 + 0.035 * sstep((fy - eyeY - 0.02 * s) / (0.03 * s)))[..., None]
    side = 1 - front * 0.6; img *= (0.94 + 0.06 * side)[..., None]
    # occlusion ambiante
    a = np.clip(ao, 0, 1) ** face.get("ao_pow", 1.3); img *= (0.42 + 0.58 * a)[..., None]
    # détail du dessin (rides, expression) : haute fréquence seulement
    feat = np.zeros(fx.shape, np.float32)
    if proj is not None and face.get("detail", 0) > 0:
        lum = proj.mean(2); hp = lum - ndi.gaussian_filter(lum, 5); hp = np.clip(hp / max(1e-4, lum.mean()), -0.5, 0.5)
        mask = front.copy()
        img *= (1 + face["detail"] * hp * mask)[..., None]
    # yeux : orbites, cils, ombre à paupières
    for e in (L["eyes"] if face.get("eyes_paint", True) else []):
        d3 = np.linalg.norm(pos - e, axis=-1); er = L["er"]
        socket = np.exp(-((d3 - er * 1.05) / (er * 0.9)) ** 2) * (pos[..., 2] > e[2] - er * 0.6) * front
        img *= (1 - face.get("socket", 0.22) * socket)[..., None]
        upper = (pos[..., 1] > e[1] - er * 0.15)
        lash = np.exp(-((d3 - er * 1.04) / (er * 0.13)) ** 2) * (pos[..., 2] > e[2] - er * 0.2) * front
        lash = lash * (np.where(upper, 1.0, 0.45)); lash = np.clip(lash * 1.4, 0, 1)
        lc = np.array(face.get("lash", [0.06, 0.04, 0.035]), np.float32); img = img * (1 - lash[..., None]) + lc * lash[..., None]
        if face.get("shadow"):
            sh = np.exp(-(((fx - (e[0] - em[0])) / (er * 2.2)) ** 2 + ((fy - e[1] - er * 0.9) / (er * 1.2)) ** 2)) * front
            sc = np.array(face["shadow"][:3], np.float32); a_ = face["shadow"][3]
            img = img * (1 - a_ * sh[..., None]) + sc * a_ * sh[..., None]
    # sourcils
    B = face.get("brow")
    for sg in ((-1, 1) if B else ()):
        u = np.linspace(0, 1, 32); bi, bo = B["inner"] * s, B["outer"] * s
        cx = sg * (bi + (bo - bi) * u); cy = eyeY + (B["h_in"] + (B["h_out"] - B["h_in"]) * u + B["arch"] * np.sin(np.pi * np.clip(u * 1.15, 0, 1))) * s
        box = (np.abs(fx - cx.mean()) < (bo - bi) * 0.8 + 0.01) & (np.abs(fy - cy.mean()) < 0.025 * s) & (fz > 0.0)
        idx = np.where(box)
        if not len(idx[0]): continue
        d, uu = curve_dist(fx[idx], fy[idx], cx, cy)
        th = (B["t_in"] + (B["t_out"] - B["t_in"]) * uu) * s
        al = sstep((th - d) / (0.0012 * s))
        sol = B.get('solid', 0.65); strands = sol + (1 - sol) * np.sin(uu * 160 + (fy[idx] - cy.mean()) * 2600 * sg + rng.uniform(0, 6, len(uu)) * 0.3)
        al = al * strands * front[idx] * B.get("alpha", 0.92)
        bc = np.array(B["color"], np.float32); img[idx] = img[idx] * (1 - al[:, None]) + bc * al[:, None]
        feat[idx] = np.maximum(feat[idx], al)
    # lèvres
    Lp = face.get("lips", dict(w=0.02, up=0.004, low=0.006, color=[0.5, 0.3, 0.3], alpha=0.0, line=0.0)); w = Lp["w"] * s; up = Lp["up"] * s; lo = Lp["low"] * s; ax = np.abs(fx)
    prof = np.clip(1 - (ax / w) ** 2, 0, 1)
    bow = 1 - 0.28 * np.exp(-(fx / (0.004 * s)) ** 2)
    upper = sstep(((up * prof ** 0.55 * bow) - (fy - mouthY)) / (0.0012 * s)) * sstep((fy - mouthY + 0.0004) / 0.0006)
    lower = sstep(((lo * prof ** 0.7) - (mouthY - fy)) / (0.0014 * s)) * sstep((mouthY - fy + 0.0004) / 0.0006)
    lips = np.clip(upper + lower, 0, 1) * front * Lp.get("alpha", 0.85)
    lcol = np.array(Lp["color"], np.float32); img = img * (1 - lips[..., None]) + lcol * lips[..., None]
    line = np.exp(-((fy - mouthY) / (0.0009 * s)) ** 2) * sstep((w * 0.98 - ax) / (0.003 * s)) * front
    img *= (1 - Lp.get("line", 0.55) * line)[..., None]
    # peintures (ex. traits blancs sur les joues de Demain-9)
    for pnt in face.get("paint", []):
        pts = np.array(pnt["pts"]) * s; cx = pts[:, 0]; cy = eyeY + pts[:, 1]
        box = (np.abs(fx - cx.mean()) < 0.04 * s) & (np.abs(fy - cy.mean()) < 0.04 * s)
        idx = np.where(box)
        if not len(idx[0]): continue
        d, uu = curve_dist(fx[idx], fy[idx], cx, cy); wdt = pnt["w"] * s * (1 - 0.6 * uu ** 2)
        al = sstep((wdt - d) / (0.0015 * s)) * front[idx] * pnt.get("alpha", 0.9)
        pc = np.array(pnt["color"], np.float32); img[idx] = img[idx] * (1 - al[:, None]) + pc * al[:, None]
    # visage du dessin projeté (géométrie recalée dessus) : il porte l'expression, les sourcils, les rides et les ombres
    pa = face.get("proj_alpha", 0.0)
    if proj is not None and pa > 0:
        ov = face.get("proj_oval", (0.075, 0.10, 0.09))       # demi-largeur, hauteur au-dessus et au-dessous des yeux (m)
        oval = np.clip(1 - ((fx / ov[0]) ** 2 + np.where(fy > eyeY, (fy - eyeY) / ov[1], (eyeY - fy) / ov[2]) ** 2), 0, 1)
        a_ = pa * sstep(oval / 0.35) * sstep((fz + face.get('proj_fz', 0.0)) / 0.4)
        core = (oval > 0.3) & (fz > 0.5)
        if core.any():      # teinte du dessin ramenée sur la peau voulue (l'éclairage du dessin est déjà dedans)
            med = np.median(proj[core], 0); g_ = np.array(face["skin"], np.float32) / np.maximum(med, 1e-3)
            g_ = g_ ** face.get("proj_tone", 0.85)
        else: g_ = 1.0
        pc = proj * g_ * face.get("proj_gain", 1.0)
        img = img * (1 - a_[..., None]) + pc * a_[..., None]
    # grain de peau
    g = ndi.gaussian_filter(rng.standard_normal((T, T)).astype(np.float32), 0.8) * 0.018 + ndi.gaussian_filter(rng.standard_normal((T, T)).astype(np.float32), 6) * 0.05
    img *= (1 + g)[..., None]
    return np.clip(img, 0, 1)
def eye_texture(path, iris, size=256, seed=3, lid=None, lid_col=(0.3, 0.2, 0.17), iris_r=0.40, sclera=(0.86, 0.83, 0.79), lash=None):
    from PIL import Image
    rng = np.random.default_rng(seed); y, x = np.mgrid[0:size, 0:size]; u = (x + 0.5) / size * 2 - 1; v = (y + 0.5) / size * 2 - 1; r = np.sqrt(u * u + v * v); a = np.arctan2(v, u)
    sclera = np.array(sclera, float); img = np.ones((size, size, 3)) * sclera
    img = img * (1 - 0.25 * sstep((r - 0.55) / 0.45))[..., None] + np.array([0.75, 0.45, 0.42]) * 0.12 * sstep((r - 0.6) / 0.4)[..., None]
    ir = iris_r; iris = np.array(iris)
    streak = 0.75 + 0.25 * np.sin(a * 46 + rng.uniform(0, 6)) * np.sin(a * 13) + 0.15 * (r / ir)
    ic = iris * streak[..., None]; ic = ic * (1 + 0.5 * sstep((0.6 - r / ir) / 0.4))[..., None] * 0.9
    m = sstep((ir - r) / 0.012)[..., None]; img = img * (1 - m) + ic * m
    ring = np.exp(-((r - ir) / 0.025) ** 2)[..., None]; img *= (1 - 0.55 * ring)
    pm = sstep((0.15 - r) / 0.01)[..., None]; img = img * (1 - pm) + np.array([0.01, 0.01, 0.012]) * pm
    if lid is not None:      # paupière lourde peinte sur le haut du globe (regard mi-clos du dessin)
        lm = sstep((v - lid) / 0.06)[..., None]; img = img * (1 - lm) + np.array(lid_col) * (0.75 + 0.25 * sstep((v - lid - 0.15) / 0.3))[..., None] * lm      # rangées du bas = haut du globe (UV)
        if lash:      # ligne de cils sombre au bord de la paupière, ombre portée sur le globe juste dessous
            lw = lash if isinstance(lash, float) else 0.05
            ln = np.exp(-((v - lid - 0.01) / lw) ** 2)[..., None]; img = img * (1 - 0.92 * ln) + np.array([0.035, 0.028, 0.026]) * 0.92 * ln
            sh = (sstep((lid - v) / 0.02) * np.exp(-((lid - v) / 0.16) ** 2))[..., None]; img = img * (1 - 0.45 * sh)
    Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).save(path)
def hair_texture(path, color, size=1024, seed=4, roots=0.55):
    from PIL import Image
    rng = np.random.default_rng(seed); c = np.array(color, np.float32)
    s1 = ndi.gaussian_filter(rng.standard_normal((size, size)).astype(np.float32), (36, 0.9), mode="wrap"); s1 /= s1.std()
    s2 = ndi.gaussian_filter(rng.standard_normal((size, size)).astype(np.float32), (90, 3.0), mode="wrap"); s2 /= s2.std()
    v = np.linspace(0, 1, size)[:, None]
    img = c * (1 + 0.16 * s1 + 0.10 * s2)[..., None]
    img = img * (roots + (1 - roots) * sstep(v * 1.4))[..., None] if roots < 1 else img
    Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).save(path)
def height_to_normal(hgt, strength=2.0):
    gy, gx = np.gradient(hgt.astype(np.float32)); n = np.stack([-gx * strength, gy * strength, np.ones_like(hgt)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return ((n * 0.5 + 0.5) * 255).astype(np.uint8)
def hair_tufts(out, light, dark, size=1024, seed=5, name="cheveux", scale=1.0):
    """Cheveux courts crépus / en touffes : petites boucles claires, creux sombres (pas de longues mèches)."""
    from PIL import Image
    rng = np.random.default_rng(seed)
    n1 = ndi.gaussian_filter(rng.standard_normal((size, size)).astype(np.float32), 2.2 * scale, mode="wrap"); n1 /= n1.std()
    n2 = ndi.gaussian_filter(rng.standard_normal((size, size)).astype(np.float32), (9 * scale, 4 * scale), mode="wrap"); n2 /= n2.std()
    n3 = ndi.gaussian_filter(rng.standard_normal((size, size)).astype(np.float32), (6.0 * scale, 1.0), mode="wrap"); n3 /= n3.std()
    t = sstep(0.5 + 0.22 * n1 + 0.20 * n2 + 0.12 * n3)
    img = np.array(dark, np.float32) + (np.array(light, np.float32) - np.array(dark, np.float32)) * t[..., None]
    Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).save(out + "/" + name + ".png")
    Image.fromarray(height_to_normal(0.6 * n1 + 0.4 * n2 + 0.3 * n3, 0.35)).save(out + "/" + name + "_n.png")
def hair_set(out, color, size=1024, seed=4, roots=0.75, strength=3.0, wave=0.0, contrast=0.14, name="cheveux"):
    from PIL import Image
    rng = np.random.default_rng(seed); c = np.array(color, np.float32)
    s1 = ndi.gaussian_filter(rng.standard_normal((size, size)).astype(np.float32), (28, 0.8), mode="wrap"); s1 /= s1.std()
    s2 = ndi.gaussian_filter(rng.standard_normal((size, size)).astype(np.float32), (70, 2.5), mode="wrap"); s2 /= s2.std()
    s3 = ndi.gaussian_filter(rng.standard_normal((size, size)).astype(np.float32), (40, 10), mode="wrap"); s3 /= s3.std()
    if wave:
        y = np.arange(size)[:, None]; sh = (wave * np.sin(y / size * 2 * np.pi * 3 + s3 * 0.5)).astype(int)
        s1 = np.take_along_axis(s1, (np.arange(size)[None, :] + sh) % size, 1); s2 = np.take_along_axis(s2, (np.arange(size)[None, :] + sh) % size, 1)
    v = np.linspace(0, 1, size)[:, None]
    tone = np.clip(1 + contrast * s1 + 0.10 * s2 + 0.05 * s3, 0.25, 1.6)
    img = c * tone[..., None] * (roots + (1 - roots) * sstep(v * 1.6))[..., None]
    Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).save(out + "/" + name + ".png")
    Image.fromarray(height_to_normal(0.6 * s1 + 0.4 * s2, strength * 0.05)).save(out + "/" + name + "_n.png")
