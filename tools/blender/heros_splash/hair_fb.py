"""Cheveux en mèches (cartes de cheveux) poussées depuis le cuir chevelu et arrêtées sur la silhouette du dessin :
chaque mèche suit un champ (épi, raie, gravité, balayage de la frange), garde le volume lu sur la planche (face et dos)
et s'arrête là où le dessin ne montre plus de cheveux (fond ou peau). Couleur par mèche lue sur le dessin."""
import numpy as np
from scipy import ndimage as ndi
from scipy.spatial import cKDTree
from PIL import Image, ImageDraw
def sstep(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)
def nrm(v): return v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-9)
def strand_texture(path, cols, size=(1024, 1024), seed=3, curl=0.0):
    """RGBA : une colonne par teinte, plusieurs brins par colonne, pointes effilées (v=1)."""
    W, H = size; n = len(cols); cw = W // n; rng = np.random.default_rng(seed)
    rgb = np.zeros((H, W, 3), np.float32); al = np.zeros((H, W), np.float32)
    for c, col in enumerate(cols):
        x0 = c * cw; layer = np.zeros((H, cw), np.float32); tone = np.zeros((H, cw), np.float32)
        for k in range(int(cw * 1.6)):
            x = rng.uniform(3, cw - 3); ph = rng.uniform(0, 6.28); lenf = rng.uniform(0.65, 1.0); br = rng.uniform(0.7, 1.35)
            ys = np.arange(int(H * lenf)); xs = x + curl * cw * 0.25 * np.sin(ys / H * 6.28 * rng.uniform(1, 3) + ph) + (ys / H) * rng.uniform(-3, 3)
            xi = np.clip(xs.astype(int), 0, cw - 1); a_ = 0.55 * (1 - sstep((ys / H - lenf + 0.25) / 0.25))
            layer[ys, xi] = np.maximum(layer[ys, xi], a_); tone[ys, xi] = np.maximum(tone[ys, xi], br * a_)
        layer = ndi.gaussian_filter(layer, (1.5, 0.7)) * 2.6; tone = ndi.gaussian_filter(tone, (1.5, 0.7)) * 2.6
        edge = sstep(np.minimum(np.arange(cw), cw - 1 - np.arange(cw)) / (cw * 0.18))[None, :]
        a = np.clip(layer * edge * sstep(np.arange(H) / (H * 0.06))[:, None], 0, 1); t = np.clip(tone / np.maximum(layer, 1e-3), 0.5, 1.5)
        rgb[:, x0:x0 + cw] = np.array(col, np.float32) * t[..., None]; al[:, x0:x0 + cw] = a
    img = np.concatenate([np.clip(rgb, 0, 1), al[..., None]], -1)
    Image.fromarray((img * 255).astype(np.uint8), "RGBA").save(path)
def grow(h, c, name="meches", mat="meches"):
    hd = h.head; dx = hd.get("dx", 0.0); V = hd["V"][:hd["n_skin"]].copy(); V[:, 0] += dx; N = hd["N"][:hd["n_skin"]]
    C = np.array(hd["ctr"], float); C[0] += dx; C[1] -= 0.03
    rng = np.random.default_rng(c.get("seed", 1)); tree = cKDTree(V)
    A = h.A; mx = A.max(2); sat = (mx - A.min(2)) / np.maximum(mx, 1e-4); r, g, b = A[..., 0], A[..., 1], A[..., 2]
    skin = (r > g * 1.12) & (sat > 0.22) & (mx > 0.30); skin = ndi.binary_opening(skin, iterations=1)
    hairm = ndi.binary_erosion(h.fg, iterations=c.get("erode", 1)) & ~ndi.binary_dilation(skin, iterations=c.get("skin_pad", 1))
    if c.get("hair_rule"):      # couleur des cheveux (exclut col, veste, peau)
        lum = A.mean(2); col_ok = eval(c["hair_rule"]); col_ok = ndi.binary_closing(col_ok, iterations=2); hairm &= col_ok
    if c.get("max_py"): yy_ = np.arange(h.H)[:, None]; hairm &= (yy_ <= c["max_py"]) | (np.arange(h.W)[None, :] > h.W * 0.38)
    if c.get("max_py_back"): yy_ = np.arange(h.H)[:, None]; hairm &= (yy_ <= c["max_py_back"]) | (np.arange(h.W)[None, :] < h.W * 0.38)
    for poly in c.get("not_hair", []):
        from build_hero import poly_mask; hairm &= ~poly_mask([tuple(map(float, q)) for q in poly], h.W, h.H)
    R = getattr(h, "REF", None) if c.get("use_ref") else None
    if R is not None:      # vue de face : la référence haute définition (masque des cheveux lu dessus)
        RA = R["img"]; Rmx = RA.max(2); Rsat = (Rmx - RA.min(2)) / np.maximum(Rmx, 1e-4); Rlum = RA.mean(2)
        rule = R["r"].get("hair_rule", "(lum < 0.3)"); lum, sat = Rlum, Rsat
        fmask = eval(rule) & ndi.binary_erosion(R["fg"], iterations=1); fmask = ndi.binary_closing(fmask, iterations=2)
        if c.get("ref_max_y"): fmask[int(c["ref_max_y"]):] = False
    def px(p, back):
        if back: return h.back_px(p[..., 0], p[..., 1])
        return h.ref_px(p[..., 0], p[..., 1]) if R is not None else h.front_px(p[..., 0], p[..., 1])
    def inside(p, back):
        x, y = px(p, back)
        if not back and R is not None:
            Hh, Ww = fmask.shape; xi = np.clip(np.round(x).astype(int), 0, Ww - 1); yi = np.clip(np.round(y).astype(int), 0, Hh - 1); return fmask[yi, xi]
        xi = np.clip(np.round(x).astype(int), 0, h.W - 1); yi = np.clip(np.round(y).astype(int), 0, h.H - 1); return hairm[yi, xi]
    # volume lu sur la silhouette : par rangée, écart entre la tête et les cheveux (gauche / droite), et au sommet
    Yr = np.linspace(V[:, 1].min() - 0.08, V[:, 1].max() + 0.06, 80); vol = np.zeros((len(Yr), 2))
    for i, Y in enumerate(Yr):
        band = V[np.abs(V[:, 1] - Y) < 0.006]
        if not len(band): continue
        if R is not None:
            px_, py_ = h.ref_px(np.array([C[0]]), np.array([Y])); yi = int(round(py_[0]))
            if yi < 0 or yi >= fmask.shape[0]: continue
            xs = np.where(fmask[yi])[0]
            if not len(xs): continue
            X = h.ref_X(xs)
        else:
            _, py = h.front_px(np.array([0.0]), np.array([Y])); row = hairm[int(round(py[0])), :] | (h.fg[int(round(py[0])), :] & ~skin[int(round(py[0])), :])
            xs = np.where(row[int(h.AX - 0.25 / h.S):int(h.AX + 0.25 / h.S)])[0] + int(h.AX - 0.25 / h.S)
            if not len(xs): continue
            X = (xs - h.AX) * h.S
        vol[i, 0] = max(0, band[:, 0].min() - X.min()); vol[i, 1] = max(0, X.max() - band[:, 0].max())
    if R is not None:
        cx_, _ = h.ref_px(np.array([C[0]]), np.array([C[1]])); col_ = np.where(fmask[:, int(round(cx_[0]))])[0]
        vtop = max(0.0, h.ref_Y(col_.min()) - V[:, 1].max()) if len(col_) else 0.02
    else:
        top_px = np.where(h.fg[:, int(h.AX + (C[0]) / h.S)])[0].min(); vtop = max(0.0, h.Y(top_px) - V[:, 1].max())
    vol = np.minimum(vol, c.get("vol_max", 0.08))
    vol = ndi.gaussian_filter1d(vol, 2, axis=0)
    def envelope(p):
        u = nrm(p - C)
        vl = np.interp(p[..., 1], Yr, vol[:, 0]); vr = np.interp(p[..., 1], Yr, vol[:, 1]); vs = np.where(u[..., 0] < 0, vl, vr)
        wx, wy, wzb, wzf = u[..., 0] ** 2, np.clip(u[..., 1], 0, 1) ** 2, np.clip(-u[..., 2], 0, 1) ** 2, np.clip(u[..., 2], 0, 1) ** 2
        e = (wx * vs + wy * vtop + wzb * c.get("vol_back", 0.6) * 0.5 * (vl + vr) + wzf * c.get("vol_front", 0.3) * vtop) / (wx + wy + wzb + wzf + 1e-6)
        return e
    print("  volume cheveux : sommet", round(vtop, 3), "m | côtés max", np.round(vol.max(0), 3))
    # racines : cuir chevelu au-dessus de la ligne d'implantation (px du dessin, par angle autour de la tête)
    UPf = getattr(h, "unpitch", None)
    if c.get("hairline_eye"):      # implantation en cm au-dessus des yeux, jugée dans la tête droite
        Vu = UPf(V - [dx, 0, 0]) if UPf else V; Cu = UPf(C - [dx, 0, 0])[0] if UPf else C
        eyU = (UPf(np.array(hd["eyes"]))[:, 1].mean() if UPf else np.mean([e[1] for e in hd["eyes"]]))
        HA, HY = np.array(c["hairline_eye"], float).T
        ang = np.degrees(np.arctan2(Vu[:, 0] - Cu[0], Vu[:, 2] - Cu[2])); hl = np.interp(np.abs(ang), HA, eyU + HY / 100)
        cand = np.where(Vu[:, 1] > hl)[0]
    else:
        ang = np.degrees(np.arctan2(V[:, 0] - C[0], V[:, 2] - C[2])); hl = np.interp(np.abs(ang), [0, 45, 90, 135, 180], [h.Y(v) for v in c["hairline_px"]])
        cand = np.where(V[:, 1] > hl)[0]
    W_ = c.get("whorl", [0.0, 0.10, -0.06]); whorl = C + np.array(W_); part = c.get("part", None)
    sweep = np.array(c.get("sweep", [0, 0, 0]), float); grav = c.get("gravity", 0.55); away = c.get("away", 0.6)
    step = c.get("step", 0.006); L0, L1 = c.get("length", (0.08, 0.2)); wid = c.get("width", 0.014); noise = c.get("noise", 0.25)
    strands = []
    for k in range(c.get("n", 900)):
        i = rng.choice(cand)
        if np.linalg.norm(V[i] - whorl) < c.get("whorl_gap", 0.0): continue
        p = V[i] + nrm(rng.normal(size=3)) * 0.004; d = None; pts = []; layer = rng.uniform(c.get("layer_min", 0.35), 1.0)
        over = rng.uniform(0, c.get("overrun", 0.0)); Lk = rng.uniform(L0, L1); lift0 = c.get("base_off", 0.004); ph = rng.uniform(0, 6.28, 3); root_front = ((p - C)[2] > c.get("front_z", 0.04)) and ((p - C)[1] < c.get("front_maxy", 0.07))
        if rng.random() < c.get("wisp", 0.0) and abs(nrm(p - C)[0]) > 0.55: layer = rng.uniform(1.0, 1.6); Lk *= 1.3      # mèches folles sur les côtés (silhouette)
        for s_ in range(int(Lk / step) + 1):
            dd, ii = tree.query(p, k=5); q = V[ii].mean(0); n_ = nrm(N[ii].mean(0)); rel = p - C
            t = s_ * step / Lk
            aw = (p - whorl) - n_ * ((p - whorl) @ n_); near = sstep(np.linalg.norm(aw) / 0.03)
            fl = away * near * nrm(aw) + grav * np.array([0, -1.0, 0]) + sweep * sstep((rel[2] + 0.02) / 0.06) * sstep((rel[1] + 0.0) / 0.05)
            if c.get("front_up") and root_front: fl = fl + c["front_up"] * (1 - sstep(t / 0.45)) * nrm(np.array([0, 1.0, -0.6]))
            fl = fl + noise * np.array([np.sin(s_ * 0.5 + ph[0]), 0.3 * np.sin(s_ * 0.4 + ph[1]), np.sin(s_ * 0.45 + ph[2])])
            fl = nrm(fl - n_ * (fl @ n_) * (1.0 if p[1] > V[:, 1].min() + 0.03 else 0.3))
            d = fl if d is None else nrm(0.65 * d + 0.35 * fl)
            off = lift0 + envelope(p) * layer * sstep(t * c.get("rise", 3.0))
            below = p[1] < c.get("free_y", -9)
            if not below:      # attirée doucement vers la hauteur voulue au-dessus du crâne, jamais dedans
                dist = (p - q) @ n_; p = p + n_ * (off - dist) * c.get("pull", 0.35)
                dist = (p - q) @ n_
                if dist < lift0: p = p + n_ * (lift0 - dist)
            pts.append(p.copy()); p = p + d * step
            back = rel[2] < c.get("back_z", -0.02)
            if s_ > 1 and not inside(p, back):
                over -= step
                if over <= 0: break
            if c.get("max_z") is not None and (p - C)[2] > c["max_z"] and (p - C)[1] < c.get("face_top", 0.06): break      # jamais devant le visage
        if len(pts) >= 2 and (pts[-1][1] - pts[0][1]) > c.get("max_rise", 0.03): continue      # pas de mèche dressée vers le haut
        if len(pts) >= c.get("min_pts", 4):
            S_ = np.array(pts); S_ = np.stack([ndi.gaussian_filter1d(S_[:, k], c.get("smooth", 2.0), mode="nearest") for k in range(3)], 1); S_[0] = pts[0]
            m_ = len(S_); tt = np.linspace(0, 1, m_); fl_ = c.get("flick", 0.0)
            if fl_:      # pointes qui se décollent (mèches ébouriffées du dessin)
                dd, ii = tree.query(S_, k=4); out_ = nrm(S_ - C); S_ += out_ * (fl_ * sstep((tt - 0.65) / 0.35) * rng.uniform(0.3, 1.0))[:, None]
            strands.append(S_)
    print("  mèches :", len(strands), "| points moyens", round(float(np.mean([len(s) for s in strands])), 1) if strands else 0)
    # couleur : luminosité du dessin le long de la mèche → colonne de texture
    ncol = len(c["cols"]); Vs = []; F = []; UV = []
    lum_all = []
    for s in strands:
        back = (s[:, 2] - C[2]).mean() < c.get("back_z", -0.02); x, y = px(s, back); src_ = A if (back or R is None) else R["img"]
        col = np.stack([ndi.map_coordinates(src_[..., k], [y, x], order=1) for k in range(3)], -1); lum_all.append(col.mean())
    lum_all = np.array(lum_all); qs = np.argsort(np.argsort(lum_all)) / max(1, len(lum_all) - 1)
    for s, qv in zip(strands, qs):
        n = len(s); ci = int(np.clip(qv * ncol, 0, ncol - 1)); u0, u1 = ci / ncol, (ci + 1) / ncol
        dd, ii = tree.query(s, k=4); nn = nrm(N[ii].mean(1)); tg = nrm(np.gradient(s, axis=0)); side = nrm(np.cross(tg, nn))
        wv = wid * rng.uniform(0.7, 1.3) * (1 - 0.55 * np.linspace(0, 1, n))
        base = len(Vs) if not Vs else sum(len(v) for v in Vs)
        P = np.concatenate([s - side * wv[:, None] / 2, s + side * wv[:, None] / 2]); Vs.append(P)
        vv = np.linspace(0.0, 1.0, n)
        uv = np.concatenate([np.stack([np.full(n, u0 + 0.02), vv], 1), np.stack([np.full(n, u1 - 0.02), vv], 1)])
        for j in range(n - 1):
            F.append([base + j, base + j + 1, base + n + j + 1, base + n + j]); UV.append([uv[j], uv[j + 1], uv[n + j + 1], uv[n + j]])
    if not Vs: return None
    V_ = np.concatenate(Vs); F = np.array(F); UV = np.array(UV, np.float32); UV[..., 1] = 1 - UV[..., 1]
    V_[:, 0] -= dx
    strand_texture(h.out + "/" + mat + ".png", [np.array(q) * c.get("tone", 1.0) for q in c["cols"]], curl=c.get("tex_curl", 0.0))
    w = np.zeros((len(V_), len(h.B)), np.float32); w[:, h.B.index("Head")] = 1
    h.add_piece(name, V_, F, UV, w, mat, smooth=True)
    return dict(albedo=mat + ".png", alpha_tex=True, rough=c.get("rough", 0.55), spec=c.get("spec", 0.3), two_sided=True)
def palette(h, box, n=8, dark=0.5):
    """Teintes des cheveux du dessin (du plus sombre au plus clair)."""
    x0, y0, x1, y1 = box; P = h.A[y0:y1, x0:x1].reshape(-1, 3); fg = ndi.binary_erosion(h.fg, iterations=4)[y0:y1, x0:x1].reshape(-1)
    mx = P.max(1); sat = (mx - P.min(1)) / np.maximum(mx, 1e-4); sk = (P[:, 0] > P[:, 1] * 1.12) & (sat > 0.22) & (mx > 0.3)
    Q = P[fg & ~sk]; lum = Q.mean(1); o = np.argsort(lum); Q = Q[o]
    return [list(np.median(Q[int(len(Q) * i / n):int(len(Q) * (i + 1) / n)], 0) * 1.0) for i in range(n)]

def palette_ref(h, n=8):
    """Teintes des cheveux de la référence haute définition (du plus sombre au plus clair)."""
    R = h.REF; A = R["img"]; mx = A.max(2); sat = (mx - A.min(2)) / np.maximum(mx, 1e-4); lum = A.mean(2)
    m = eval(R["r"].get("hair_rule", "(lum < 0.3)")) & ndi.binary_erosion(R["fg"], iterations=3)
    Q = A[m]; o = np.argsort(Q.mean(1)); Q = Q[o]
    return [list(np.median(Q[int(len(Q) * i / n):int(len(Q) * (i + 1) / n)], 0)) for i in range(n)]
