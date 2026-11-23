import os
"""Héros Best Slayer reconstruits de zéro d'après leur planche face/dos (design/art/concepts) :
corps en anneaux (largeur lue sur la face, profondeur par proportions), armures et ornements en relief
d'après la couleur du dessin, tête humaine modelée (MakeHuman CC0) ajustée aux yeux et au menton du dessin
et texturée par projection, mains MakeHuman avec doigts, cheveux modélisés, pièces dures (épines, cristaux)
et tissus (cape, pan) préparés pour une simulation dans Blender. Tout est posé directement sur le squelette
du jeu (rigs.json), en coordonnées Blender (X gauche du perso, -Y devant, Z haut)."""
import numpy as np, json, sys, os, math
from PIL import Image, ImageFilter, ImageEnhance
from scipy import ndimage as ndi
from build_hero import segment, fill_bg, glow_map, save, poly_mask
UP = os.environ.get("BS_ROOT", os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))) + "/"
MHD = UP + "tools/blender/makehuman/"
REP = os.path.join(os.path.dirname(os.path.abspath(__file__)), "reperes") + "/"      # repères MediaPipe du visage (référence et tête MakeHuman)
RIGS = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "reperes", "rigs.json")))      # squelettes du jeu relevés dans Blender
se = lambda v, n: np.sign(v) * np.abs(v) ** (2.0 / n)
def sstep(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)
def samp(img, px, py): return np.stack([ndi.map_coordinates(img[..., c], [py, px], order=1, mode="nearest") for c in range(img.shape[2])], -1)

def load_mh(targets):
    V = []; G = {}; g = None
    for line in open(MHD + "3dobjs/base.obj", encoding="utf-8"):
        if line.startswith("v "): V.append([float(x) for x in line.split()[1:4]])
        elif line.startswith("g "): g = line.split()[1]
        elif line.startswith("f "): G.setdefault(g, []).append([int(c.split("/")[0]) - 1 for c in line.split()[1:]])
    V = np.array(V)
    import gzip
    for name, w in targets.items():
        for root, _, files in os.walk(MHD + "targets"):
            if name + ".target.gz" in files:
                for line in gzip.open(os.path.join(root, name + ".target.gz"), "rt"):
                    p = line.split()
                    if len(p) == 4 and not line.startswith("#"): V[int(p[0])] += np.array([float(t) for t in p[1:]]) * w
    V *= 0.1
    J = {k[6:]: V[sorted({i for f in fs for i in f})].mean(0) for k, fs in G.items() if k.startswith("joint-")}
    return V, G, J

class Hero:
    def __init__(self, cfg, out):
        self.c = cfg; self.out = out; os.makedirs(out, exist_ok=True)
        A = np.asarray(Image.open(cfg["image"]).convert("RGB")).astype(np.float32) / 255; self.A = A; self.H, self.W = A.shape[:2]
        fg = segment(A); self.fg = fg; self.core = ndi.binary_erosion(fg, iterations=2)
        self.AX = cfg["axis"]; self.FEET = cfg["feet"]; self.S = cfg["height"] / (cfg["feet"] - cfg["top"]); S = self.S
        hw = 300; fm = fg[:, self.AX - hw:self.AX + hw][:, ::-1]; best = (-1, 0, 0)
        for bx in range(cfg["back_axis"] - 40, cfg["back_axis"] + 41, 2):
            for dy in range(-6, 7, 2):
                b = np.roll(fg[:, bx - hw:bx + hw], -dy, 0)
                if b.shape != fm.shape: continue
                sc = (fm & b).sum()
                if sc > best[0]: best = (sc, bx, dy)
        self.BX, self.DY = best[1], best[2]; print("dos : axe", self.BX, "décalage", self.DY, "recouvrement", round(best[0] / fm.sum(), 3))
        self.Ac = fill_bg(A, ndi.binary_erosion(fg, iterations=3))
        for poly, col in cfg.get("repaint", []):      # zones du dessin à repeindre avant projection (ex. cou vu à travers le col)
            m_ = ndi.gaussian_filter(poly_mask([tuple(map(float, q)) for q in poly], self.W, self.H).astype(np.float32), 1.5)[..., None]
            self.Ac = self.Ac * (1 - m_) + np.array(col, np.float32) * m_
        self.BR = None
        if cfg.get("body_ref"):      # vue de face du corps : référence T-pose haute définition, recalée sur la planche
            import bodyref
            Bimg = np.asarray(Image.open(cfg["body_ref"]).convert("RGB")).astype(np.float32) / 255
            fn_, M_ = bodyref.register(A, (0, 0, int((self.AX + self.BX) / 2), self.H), Bimg)
            Bf, Bfg = bodyref.filled(Bimg)
            for poly, col in cfg.get("repaint", []):
                pq = np.array(poly, float); qx, qy = fn_(pq[:, 0], pq[:, 1])
                m_ = ndi.gaussian_filter(poly_mask([(float(a), float(b)) for a, b in zip(qx, qy)], Bimg.shape[1], Bimg.shape[0]).astype(np.float32), 3)[..., None]
                Bf = Bf * (1 - m_) + np.array(col, np.float32) * m_
            self.BR = dict(fn=fn_, img=Bf, fg=Bfg, k=float(np.hypot(*M_[0, :2])))
        import copy
        rig = copy.deepcopy(RIGS[cfg["rig"]]); ox = rig["bones"]["Hips"]["head"][0]      # rigs.json : rigs relevés côte à côte, on les ramène à x = 0
        for b in rig["bones"].values(): b["head"][0] -= ox; b["tail"][0] -= ox
        self.os_deplaces = {}
        for b, x in cfg.get("os_x", {}).items():      # articulations du squelette du jeu ramenées sur le dessin (X en mètres, depuis l'axe)
            dx = x - rig["bones"][b]["head"][0]; rig["bones"][b]["head"][0] += dx; rig["bones"][b]["tail"][0] += dx; self.os_deplaces[b] = list(rig["bones"][b]["head"])
        for b, (x, y) in cfg.get("os", {}).items():      # idem en largeur et en hauteur (X, Y en mètres) : squelette aux proportions du dessin
            hd = rig["bones"][b]["head"]; tl = rig["bones"][b]["tail"]; dx = x - hd[0]; dy = y - hd[2]
            hd[0] += dx; tl[0] += dx; hd[2] += dy; tl[2] += dy; self.os_deplaces[b] = list(hd)
        self.rig = rig; self.B = list(rig["bones"])
        self.Jpx = {b: (self.AX + v["head"][0] / S, self.FEET - v["head"][2] / S) for b, v in rig["bones"].items()}
        self.Jy = {b: v["head"][1] for b, v in rig["bones"].items()}
        self.parts = []; self.pieces = []; self.tiles = {}
        self.relief_maps()
    # ---------- repères
    def setup_ref(self):
        """Image de référence haute définition du visage (ex. design/art/trellis/*_tpose_face.png), calée sur la planche
        par les yeux : même repère que la planche, ~3x plus de pixels sur le visage."""
        h = self.c["head"]; r = h.get("ref"); self.REF = None
        if not r: return
        img = np.asarray(Image.open(r["path"]).convert("RGB")).astype(np.float32) / 255
        eLt, eRt = np.array(r["eyeL"], float), np.array(r["eyeR"], float); eLs, eRs = np.array(h["eyeL"], float), np.array(h["eyeR"], float)
        s_ = np.linalg.norm(eLs - eRs) / np.linalg.norm(eLt - eRt); ct = (eLt + eRt) / 2; cs = (eLs + eRs) / 2
        bgc = np.median(np.concatenate([img[:20, :20].reshape(-1, 3), img[:20, -20:].reshape(-1, 3)]), 0)
        fg = np.linalg.norm(img - bgc, axis=2) > r.get("bg_thr", 0.07); fg = ndi.binary_opening(fg, iterations=2); fg = ndi.binary_fill_holes(fg)
        idx = ndi.distance_transform_edt(~ndi.binary_erosion(fg, iterations=2), return_distances=False, return_indices=True)
        self.REF = dict(img=img, fill=img[idx[0], idx[1]], fg=fg, bg=bgc, s=float(s_), ct=ct, cs=cs, r=r)
        print("  référence", os.path.basename(r["path"]), "| échelle planche/réf", round(float(s_), 3))
    def neck_clean(self, REF, cfg):
        """Cou de la référence nettoyé : sous la mâchoire, tout ce qui n'est pas de la peau (col, fermeture, liseré)
        est remplacé par la peau voisine (convolution normalisée), en gardant les plis là où la peau est visible."""
        cfg = cfg if isinstance(cfg, dict) else {}
        img = REF["fill"].copy(); H_, W_ = img.shape[:2]
        LMp = np.array(json.load(open(REF["r"]["lm"])), float)
        JAW = [454, 323, 361, 288, 397, 365, 379, 378, 400, 377, 152, 148, 176, 149, 150, 136, 172, 58, 132, 93, 234]
        jp = LMp[JAW][:, :2]; jp = jp[np.argsort(jp[:, 0])]
        yy, xx = np.mgrid[0:H_, 0:W_].astype(np.float32); jy = np.interp(xx, jp[:, 0], jp[:, 1])
        wj = jp[-1, 0] - jp[0, 0]; below = (yy > jy + cfg.get("dy", 2)) & (xx > jp[0, 0] - 0.25 * wj) & (xx < jp[-1, 0] + 0.25 * wj) & (yy < jy.max() + cfg.get("depth", 1.2) * wj)
        near = (yy < jy - 3) & (yy > jy - 0.12 * wj) & (xx > jp[0, 0] + 0.2 * wj) & (xx < jp[-1, 0] - 0.2 * wj)
        sk = np.median(img[near], 0); csum = img.sum(2, keepdims=True) + 1e-4; ch = img / csum; skc = sk / sk.sum()
        lum = img.mean(2); ml = sk.mean()
        skin = (np.linalg.norm(ch - skc, axis=2) < cfg.get("chroma", 0.035)) & (lum > ml * 0.35) & (lum < ml * 1.6)
        bad = below & ~skin; bad = ndi.binary_dilation(bad, iterations=2) & below
        keep = (~bad).astype(np.float32); out = img.copy()
        for sg in (3, 6, 12, 24):
            num = np.stack([ndi.gaussian_filter(out[..., c] * keep, sg) for c in range(3)], -1); den = ndi.gaussian_filter(keep, sg)[..., None]
            f_ = num / np.maximum(den, 1e-4); m_ = bad & (den[..., 0] > 0.05) & (keep < 0.5)
            out[m_] = f_[m_]; keep = np.maximum(keep, m_.astype(np.float32))
        out[bad & (keep < 0.5)] = sk
        out = np.where(bad[..., None], ndi.gaussian_filter(out, (1.5, 1.5, 0)), out)
        print("  cou nettoyé sur la référence : %.1f %% de la zone sous la mâchoire" % (100 * bad.sum() / max(1, below.sum())))
        return out
    def ear_clean(self, REF, img):
        """Remplace les oreilles de la référence par la peau voisine (convolution normalisée sur la peau du visage)."""
        img = img.copy(); H_, W_ = img.shape[:2]; ty0, ty1, xl, xr = REF["r"]["ears"]
        LMp = np.array(json.load(open(REF["r"]["lm"])), float); exl, exr = LMp[234, 0], LMp[454, 0]
        yy, xx = np.mgrid[0:H_, 0:W_]; band = (yy > ty0 - 6) & (yy < ty1 + 12)
        bad = band & (((xx > xl - 8) & (xx < exl + 2)) | ((xx > exr - 2) & (xx < xr + 8)))
        # bords du visage entre les yeux et l'angle de la mâchoire : hors de l'ovale = joue (pas de fond, de cheveux ni d'ombre portée)
        OV = [10, 338, 297, 332, 284, 251, 389, 356, 454, 323, 361, 288, 397, 365, 379, 378, 400, 377, 152, 148, 176, 149, 150, 136, 172, 58, 132, 93, 234, 127, 162, 21, 54, 103, 67, 109]
        from matplotlib.path import Path as _Path
        ov = _Path(LMp[OV, :2]); ins = ov.contains_points(np.stack([xx.ravel(), yy.ravel()], 1)).reshape(H_, W_)
        eyY_ = (LMp[33, 1] + LMp[263, 1]) / 2; jawY_ = max(LMp[172, 1], LMp[397, 1]) + 6
        side = (~ins) & (yy > eyY_) & (yy < jawY_) & (xx > exl - 40) & (xx < exr + 40)
        bad = bad | side
        keep = (~bad).astype(np.float32); out = img.copy()
        for sg in (3, 6, 12, 24):
            num = np.stack([ndi.gaussian_filter(out[..., c] * keep, sg) for c in range(3)], -1); den = ndi.gaussian_filter(keep, sg)[..., None]
            f_ = num / np.maximum(den, 1e-4); m_ = bad & (den[..., 0] > 0.05) & (keep < 0.5); out[m_] = f_[m_]; keep = np.maximum(keep, m_.astype(np.float32))
        print("  oreilles du dessin effacées de la projection")
        return out
    def ref_px(self, X, Y):
        fx, fy = self.front_px(X, Y); R = self.REF
        return (fx - R["cs"][0]) / R["s"] + R["ct"][0], (fy - R["cs"][1]) / R["s"] + R["ct"][1]
    def ref_Y(self, ty): R = self.REF; return self.Y(R["cs"][1] + R["s"] * (ty - R["ct"][1]))
    def ref_X(self, tx): R = self.REF; return self.X(R["cs"][0] + R["s"] * (tx - R["ct"][0]))
    def ref_pitch(self, P, eyes, Jh):
        """Inclinaison de la tête qui donne, vue de face, les mêmes hauteurs relatives (nez, bouche, menton) que la référence."""
        import face_fb
        r = self.REF["r"]; eyeY = (eyes[0][1] + eyes[1][1]) / 2; eyeZ = (eyes[0][2] + eyes[1][2]) / 2; cx = (eyes[0][0] + eyes[1][0]) / 2
        L = face_fb.landmarks(P, eyes, Jh)
        mid = (np.abs(P[:, 0] - cx) < 0.004) & (P[:, 2] > Jh[2]) & (P[:, 1] < eyeY) & (P[:, 1] > eyeY - 0.16); Q = P[mid]
        bins = {}
        for q in Q:
            b_ = int(np.floor((q[1] - eyeY) / 0.003))
            if q[2] > bins.get(b_, (0, -9))[1]: bins[b_] = (q[1], q[2])
        prof = np.array([bins[k] for k in sorted(bins, reverse=True)]); py_, pz_ = prof[:, 0], prof[:, 1]
        tipY = L["nose"][1]; seg = (py_ < tipY) & (py_ > L["mouthY"]); iB = np.where(seg)[0][np.argmin(pz_[seg])]
        iM = np.argmin(np.abs(py_ - L["mouthY"])); segc = (py_ < L["mouthY"] - 0.012) & (py_ > L["mouthY"] - 0.05); ic = np.argmax(np.where(segc, pz_, -9))
        chin_pts = np.where(py_ <= py_[ic])[0]
        S_ = self.S * self.REF["s"]; eT = (r["eyeL"][1] + r["eyeR"][1]) / 2
        want = np.array([(r["nose"] - eT), (r["mouth"] - eT), (r["chin"] - eT)]) * S_
        best = None
        for deg in np.arange(-20, 46, 1.0):
            a = math.radians(deg); c_, s_ = math.cos(a), math.sin(a)
            ry = lambda y, z: (y - eyeY) * c_ + (z - eyeZ) * s_
            chin_y = min(ry(py_[i], pz_[i]) for i in chin_pts if ry(py_[i], pz_[i]) > -0.2 and pz_[i] > pz_[ic] - 0.03)
            got = -np.array([ry(py_[iB], pz_[iB]), ry(py_[iM], pz_[iM]), chin_y])
            err = np.sum(((got - want) / want) ** 2)
            if best is None or err < best[0]: best = (err, deg, got)
        print("  inclinaison de la réf : %.0f° | nez/bouche/menton voulus %s mm, obtenus %s mm" % (best[1], np.round(want * 1000).astype(int).tolist(), np.round(best[2] * 1000).astype(int).tolist()))
        return best[1]
    def fit_landmarks(self, P, remap, eyes, Jh, Jn):
        """Recalage par repères MediaPipe (478 points) : pose de la tête dans la référence (rotation + échelle, Procrustes),
        puis déformation résiduelle de la face (plaque mince) pour que, vue de face, la tête recouvre exactement la référence.
        Renvoie la tête « posée » (comme sur la référence, pour projeter la texture) ; self.unpitch la remet droite."""
        from scipy.interpolate import RBFInterpolator
        R_ = self.REF; r = R_["r"]; mh = np.load(r["mh"]); tri = remap[mh["tri"]]; bary = mh["bary"]
        ok = (tri >= 0).all(1) & (bary.sum(1) > 0.5)
        M = (P[np.clip(tri, 0, None)] * bary[..., None]).sum(1)
        ref = np.array(json.load(open(r["lm"])), float)
        Rr = np.stack([self.ref_X(ref[:, 0]), self.ref_Y(ref[:, 1]), -ref[:, 2] * self.S * R_["s"] * r.get("z_scale", 1.0)], 1)
        use = ok.copy(); use[468:] = False
        INNER = [78, 95, 88, 178, 87, 14, 317, 402, 318, 324, 308, 191, 80, 81, 82, 13, 312, 311, 310, 415]      # lèvres intérieures : l'intérieur de la bouche ne suit pas
        use[INNER] = False
        A, B = M[use], Rr[use]; ca = A.mean(0); A0 = A - ca; B2 = B[:, :2]; cb2 = B2.mean(0)
        def rotm(p, y, rl):
            p, y, rl = map(math.radians, (p, y, rl))
            Rx = np.array([[1, 0, 0], [0, math.cos(p), -math.sin(p)], [0, math.sin(p), math.cos(p)]])
            Ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
            Rz = np.array([[math.cos(rl), -math.sin(rl), 0], [math.sin(rl), math.cos(rl), 0], [0, 0, 1]]); return Rz @ Ry @ Rx
        def fit2(Rm):      # pose donnée : échelle et translation 2D, erreur vue de face uniquement (les profondeurs détectées sont peu fiables)
            Q = (Rm @ A0.T).T[:, :2]; Q0 = Q - Q.mean(0); s_ = (Q0 * (B2 - cb2)).sum() / (Q0 ** 2).sum()
            return np.linalg.norm(s_ * Q0 + cb2 - B2, axis=1).mean(), s_
        best = None
        for p_ in np.arange(-30, 31, 2.0):
            for y_ in np.arange(-12, 13, 3.0):
                e_, s_ = fit2(rotm(p_, y_, 0))
                if best is None or e_ < best[0]: best = (e_, p_, y_, 0.0)
        for p_ in np.arange(best[1] - 2, best[1] + 2.1, 0.5):
            for y_ in np.arange(best[2] - 3, best[2] + 3.1, 1.0):
                for rl in np.arange(-6, 6.1, 1.0):
                    e_, s_ = fit2(rotm(p_, y_, rl))
                    if e_ < best[0]: best = (e_, p_, y_, rl)
        lim = r.get("pose_limit", (25, 10, 6)); pp, yy, rr_ = np.clip(best[1], -lim[0], lim[0]), np.clip(best[2], -lim[1], lim[1]), np.clip(best[3], -lim[2], lim[2])
        print("  pose estimée (vue de face seule) : tangage %.0f°, lacet %.0f°, roulis %.0f°" % (best[1], best[2], best[3]))
        if r.get("pose") is not None: pp, yy, rr_ = r["pose"]
        Rot = rotm(pp + r.get("pitch_add", 0.0), yy, rr_); e_, sc_ = fit2(Rot); sc_ = float(np.clip(sc_, *r.get("scale_clamp", (0.85, 1.2))))
        Q = (Rot @ A0.T).T; tr = np.array([cb2[0] - sc_ * Q[:, 0].mean(), cb2[1] - sc_ * Q[:, 1].mean(), 0.0]) - sc_ * Rot @ ca * 0
        tr = tr - sc_ * (Rot @ ca) + sc_ * (Rot @ ca)      # translation appliquée après centrage
        pose0 = lambda Q_: (sc_ * (Rot @ (np.atleast_2d(Q_) - ca).T)).T
        off2 = np.array([cb2[0], cb2[1], 0.0]) - pose0(A).mean(0) * [1, 1, 0]
        tr = off2 - sc_ * Rot @ ca
        pose = lambda Q: (sc_ * (Rot @ np.atleast_2d(Q).T)).T + tr
        eul = np.array([pp, yy, rr_])
        if r.get("aniso"):      # tête entière étirée (largeur, hauteur) sur l'ensemble du visage : crâne et oreilles restent ceux d'un humain
            Mq = pose(M); cA = Mq[use].mean(0)
            kx_ = Rr[use, 0].std() / Mq[use, 0].std(); ky_ = Rr[use, 1].std() / Mq[use, 1].std(); kz_ = r.get("aniso_z", (kx_ + ky_) / 2)
            kk_ = np.array([kx_, ky_, kz_]); dd_ = np.array([*(Rr[use, :2].mean(0) - cA[:2]), 0.0]); pose_iso = pose
            pose = lambda Q, pose_iso=pose_iso, cA=cA, kk_=kk_, dd_=dd_: cA + (pose_iso(Q) - cA) * kk_ + dd_
            print("  tête étirée : largeur x%.3f, hauteur x%.3f, profondeur x%.3f" % (kx_, ky_, kz_))
        P1 = pose(P); M1 = pose(M); Jh1 = pose(Jh)[0]; Jn1 = pose(Jn)[0]
        res = Rr - M1
        print("  pose de la référence : tangage %.0f°, lacet %.0f°, roulis %.0f° | échelle %.3f | écart résiduel moyen %.1f mm" % (eul[0], eul[1], eul[2], sc_, np.linalg.norm(res[use][:, :2], axis=1).mean() * 1000))
        # déformation résiduelle de la face (x, y complets, profondeur en partie), fondue vers l'arrière du crâne
        za = r.get("z_amount", 0.2); dsp = res.copy(); dsp[:, 2] = np.clip((dsp[:, 2] - np.median(dsp[use, 2])) * za, -0.006, 0.006)
        ctrl = M1[use][:, :2]; vals = dsp[use]
        if r.get("w"):      # contour du visage lu sur la référence (joues, mâchoire) : points de contrôle supplémentaires
            sil_c = []; sil_v = []; cxp = (M1[473, 0] + M1[468, 0]) / 2
            for ty, xl, xr in r["w"]:
                Y = self.ref_Y(ty); sel = (np.abs(P1[:, 1] - Y) < 0.004) & (P1[:, 2] > Jh1[2] - 0.02)
                if sel.sum() < 4: continue
                for side, xt in ((-1, self.ref_X(xl)), (1, self.ref_X(xr))):
                    ss = sel & (np.sign(P1[:, 0] - cxp) == side)
                    if not ss.any(): continue
                    i_ = np.where(ss)[0][np.argmax(np.abs(P1[ss, 0] - cxp))]
                    sil_c.append(P1[i_, :2]); sil_v.append([xt - P1[i_, 0], 0.0, 0.0])
            if sil_c:
                print("  contour : %d points, écart moyen %.1f mm" % (len(sil_c), np.abs(np.array(sil_v)[:, 0]).mean() * 1000))
                ctrl = np.concatenate([ctrl, np.array(sil_c)]); vals = np.concatenate([vals, np.array(sil_v)])
        hull_c = ctrl.mean(0); rad = np.linalg.norm(ctrl - hull_c, axis=1).max()
        ang_ = np.linspace(0, 2 * np.pi, 24, endpoint=False); anc = hull_c + (rad + r.get("anchor_gap", 0.05)) * np.stack([np.cos(ang_), np.sin(ang_)], 1)
        rb = RBFInterpolator(np.concatenate([ctrl, anc]), np.concatenate([vals, np.zeros((len(anc), 3))]), kernel="thin_plate_spline", smoothing=r.get("smooth", 1e-6))
        fz = Jh1[2] + r.get("front_z0", -0.01); wv = sstep((P1[:, 2] - fz) / r.get("front_fade", 0.06))
        if getattr(self, "ear_mask", None) is not None and self.ear_mask.any():      # oreilles : hors de la déformation du visage (elles sont recalées à part)
            from scipy.spatial import cKDTree
            dE, _ = cKDTree(P1[self.ear_mask]).query(P1); wv = wv * sstep(dE / r.get("ear_guard", 0.02))
        top_ = P1[:, 1] - (M1[473, 1] + M1[468, 1]) / 2      # crâne au-dessus du front : hors de la déformation
        wv = wv * (1 - sstep((top_ - r.get("skull_from", 0.06)) / 0.03))
        P2 = P1 + rb(P1[:, :2]) * wv[:, None]
        if r.get("skull"):      # crâne (avant et arrière) : hauteur et largeur lues sur la silhouette de la référence
            sk = r["skull"]; eyY = (M1[473, 1] + M1[468, 1]) / 2; cxs = (M1[473, 0] + M1[468, 0]) / 2
            P2 = self._skull_ops(P2, sk, eyY, cxs, Jh1)
        # globes oculaires : centrés sur les iris de la référence
        eyes1 = [pose(e)[0] for e in eyes]
        for k, li in ((0, 473), (1, 468)):
            eyes1[k] = np.array([Rr[li, 0], Rr[li, 1], eyes1[k][2] + rb(eyes1[k][None, :2])[0, 2] * 0])
        M2 = P2[np.clip(tri, 0, None)]; M2 = (M2 * bary[..., None]).sum(1)
        print("  après déformation : écart moyen %.2f mm (max %.1f)" % (np.linalg.norm((Rr - M2)[use][:, :2], axis=1).mean() * 1000, np.linalg.norm((Rr - M2)[use][:, :2], axis=1).max() * 1000))
        # remise droite : rotation inverse autour du cou posé, cou ramené sur le cou du squelette (x, z)
        RotT = Rot.T; off = np.array([Jn[0] - Jn1[0], 0.0, Jn[2] - Jn1[2]])
        def unpose(Q, RotT=RotT, piv=Jn1.copy(), off=off):
            Q = np.atleast_2d(np.asarray(Q, float)); return (RotT @ (Q - piv).T).T + piv + off
        if not os.environ.get("KEEP_PITCH"): self.unpitch = unpose
        self._repose = lambda Q, Rot=Rot, piv=Jn1.copy(), off=off: (Rot @ (np.atleast_2d(np.asarray(Q, float)) - piv - off).T).T + piv
        self.pose_R = Rot; self.LM = dict(ref=Rr, mesh=M2, use=use)
        if r.get("ears") and r.get("fit_ears", True): P2 = self.fit_ears(P2, (eyes1[0][0] + eyes1[1][0]) / 2, Jh1)
        return P2, eyes1, Jh1, Jn1, sc_
    def ref_landmarks(self, P, eyes, Jh):
        """Repères du visage sur le profil médian (base du nez, ligne de bouche, dessous du menton vu de face), en 3D."""
        import face_fb
        r = self.REF["r"]; eyeY = (eyes[0][1] + eyes[1][1]) / 2; cx = (eyes[0][0] + eyes[1][0]) / 2
        L = face_fb.landmarks(P, eyes, Jh)
        mid = (np.abs(P[:, 0] - cx) < 0.004) & (P[:, 2] > Jh[2]) & (P[:, 1] < eyeY) & (P[:, 1] > eyeY - 0.2); bins = {}
        for q in P[mid]:
            b_ = int(np.floor((q[1] - eyeY) / 0.003))
            if q[2] > bins.get(b_, (0, -9))[1]: bins[b_] = (q[1], q[2])
        prof = np.array([bins[k] for k in sorted(bins, reverse=True)]); py_, pz_ = prof[:, 0], prof[:, 1]
        tipY = L["nose"][1]; seg = (py_ < tipY) & (py_ > L["mouthY"]); iB = np.where(seg)[0][np.argmin(pz_[seg])] if seg.any() else np.argmin(np.abs(py_ - tipY + 0.012))
        iM = np.argmin(np.abs(py_ - L["mouthY"])); segc = (py_ < L["mouthY"] - 0.012) & (py_ > L["mouthY"] - 0.05); ic = np.argmax(np.where(segc, pz_, -9))
        below = np.where((py_ < py_[ic]) & (pz_ < pz_[ic] - r.get("chin_drop", 0.012)))[0]; iC = below[0] if len(below) else len(py_) - 1
        pt = lambda i: np.array([cx, py_[i], pz_[i]])
        print('  repères tête (sous les yeux, mm) : base nez %.0f, bouche %.0f, menton %.0f' % tuple((eyeY - py_[i]) * 1000 for i in (iB, iM, iC)))
        return dict(nose=pt(iB), mouth=pt(iM), chin=pt(iC), top=P[np.argmax(P[:, 1])].copy())
    def fit_ref(self, P, eyes, Jh, lm):
        """Recalage de la tête sur la référence : hauteurs (nez, bouche, menton, sommet), largeurs par rangée, oreilles."""
        from scipy.interpolate import PchipInterpolator as PI
        r = self.REF["r"]; eyeY = (eyes[0][1] + eyes[1][1]) / 2; cx = (eyes[0][0] + eyes[1][0]) / 2
        noseB, mY, chinM, topM = lm["nose"][1], lm["mouth"][1], lm["chin"][1], P[:, 1].max()
        print("  recalage réf : nez %+.1f mm, bouche %+.1f mm, menton %+.1f mm" % tuple((d - s_) * 1000 for s_, d in zip([noseB, mY, chinM], [self.ref_Y(r["nose"]), self.ref_Y(r["mouth"]), self.ref_Y(r["chin"])])))
        src = [eyeY, noseB, mY, chinM]; dst = [eyeY, self.ref_Y(r["nose"]), self.ref_Y(r["mouth"]), self.ref_Y(r["chin"])]
        if r.get("top"): src.append(topM); dst.append(self.ref_Y(r["top"]))
        else: src.append(eyeY + 0.07); dst.append(eyeY + 0.07)
        src.append(chinM - 0.06); dst.append(dst[3] - 0.06)
        o = np.argsort(src); src = np.array(src)[o]; dst = np.array(dst)[o]
        f_ = PI(src, dst); lin = np.polyfit(src, dst, 1)
        def ymap(Y):
            Yc = np.clip(Y, src[0], src[-1]); o_ = f_(Yc); lo = Y < src[0]; hi = Y > src[-1]
            o_[lo] = Y[lo] + (dst[0] - src[0]); o_[hi] = Y[hi] + (dst[-1] - src[-1]); return o_
        fwy = sstep((P[:, 2] - (Jh[2] - 0.06)) / 0.09); Y0 = P[:, 1].copy()
        P[:, 1] = ymap(Y0) * fwy + np.polyval(lin, Y0) * (1 - fwy)
        eyes = [np.array([e[0], ymap(np.array([e[1]]))[0], e[2]]) for e in eyes]
        # largeurs du visage par rangée (contour des joues et de la mâchoire, oreilles exclues)
        zf = Jh[2] + r.get("w_z", 0.0); rowsY = []; rat = []
        for ty, xl, xr in r["w"]:
            Y = self.ref_Y(ty); sel = (np.abs(P[:, 1] - Y) < 0.0035) & (P[:, 2] > zf)
            if sel.sum() < 4: continue
            hm = (P[sel, 0].max() - P[sel, 0].min()) / 2; ht = abs(self.ref_X(xr) - self.ref_X(xl)) / 2
            rowsY.append(Y); rat.append(ht / hm)
        o = np.argsort(rowsY); rowsY = np.array(rowsY)[o]; rat = np.array(rat)[o]
        print("  largeurs (réf / tête) :", " ".join("%.2f" % v for v in rat[::-1]))
        g = PI(rowsY, rat) if len(rowsY) > 1 else (lambda y: np.full_like(y, rat[0]))
        fw_ = sstep((P[:, 2] - (Jh[2] - 0.03)) / 0.07); fxs = g(np.clip(P[:, 1], rowsY[0], rowsY[-1]))
        top_ = P[:, 1] > rowsY[-1]; fxs[top_] = 1 + (rat[-1] - 1) * np.exp(-((P[top_, 1] - rowsY[-1]) / r.get("w_top_fade", 0.05)) ** 2)
        if r.get("skull_sx"): fxs = fxs * (1 - fw_) * 0 + fxs; P[:, 0] = cx + (P[:, 0] - cx) * r["skull_sx"]
        P[:, 0] = cx + (P[:, 0] - cx) * (1 + (fxs - 1) * np.maximum(fw_, r.get("w_back", 0.5)))
        P = self.fit_ears(P, cx, Jh)
        return P, eyes
    def _skull_ops(self, P2, sk, eyY, cxs, Jh1):
        """Opérations sur le crâne (hauteur de voûte, front, dôme, longueur…), dans le repère donné (posé ou tête droite)."""
        P2 = P2.copy(); y0 = eyY + sk.get("from", 0.025)
        wsk = sstep((P2[:, 1] - y0) / sk.get("ramp", 0.06))
        if sk.get("vault") is not None:      # hauteur anatomique de la voûte (yeux → sommet du crâne) : le dessin, tête levée, l'écrase
            ky = (eyY + sk["vault"] - y0) / max(1e-4, P2[:, 1].max() - y0); P2[:, 1] = P2[:, 1] + wsk * (y0 + (P2[:, 1] - y0) * ky - P2[:, 1])
            print("  voûte : %.1f cm au-dessus des yeux" % (sk["vault"] * 100))
        elif sk.get("top") is not None:
            ky = (self.ref_Y(sk["top"]) - y0) / max(1e-4, P2[:, 1].max() - y0); P2[:, 1] = P2[:, 1] + wsk * (y0 + (P2[:, 1] - y0) * ky - P2[:, 1])
        else: ky = 1.0
        kx = 1.0
        zc_ = Jh1[2]
        if sk.get("frontal"):      # front humain : os frontal presque vertical au-dessus des sourcils, puis arrondi vers le sommet
            yb_ = eyY + 0.015; yt_ = P2[:, 1].max(); midb = np.abs(P2[:, 0] - cxs) < 0.02
            bandb = midb & (np.abs(P2[:, 1] - yb_) < 0.004); zb_ = P2[bandb, 2].max()
            hs_ = np.linspace(yb_, yt_, 40); zf_ = []
            for y_ in hs_:
                b_ = midb & (np.abs(P2[:, 1] - y_) < 0.004); zf_.append(P2[b_, 2].max() if b_.any() else np.nan)
            zf_ = np.array(zf_); ok_ = ~np.isnan(zf_); zf_ = np.interp(hs_, hs_[ok_], zf_[ok_])
            d_ = hs_ - yb_; zt_ = zb_ - sk.get("frontal_a", 0.15) * d_ - sk.get("frontal_b", 4.5) * d_ ** 2      # pente ~9° puis courbure vers le sommet
            sh_ = np.minimum(np.maximum(0, zt_ - zf_), sk.get("frontal_max", 0.015)) * (1 - sstep((d_ - 0.085) / 0.03)); sh_ = ndi.gaussian_filter1d(sh_, 2)
            shv = np.interp(P2[:, 1], hs_, sh_) * (P2[:, 1] > yb_); wz_ = np.clip((P2[:, 2] - zc_) / max(1e-4, zb_ - zc_), 0, 1) ** 1.2
            P2[:, 2] = P2[:, 2] + shv * wz_
            print("  front : avancé de %.0f mm au plus" % (sh_.max() * 1000))
        if sk.get("dome_w"):      # boîte crânienne humaine vue de face : largeur max au-dessus des tempes, dôme arrondi jusqu'au sommet
            Wd_, d0_, pd_ = sk["dome_w"]; Ht_ = P2[:, 1].max() - eyY; hs2 = np.arange(0.0, Ht_ + 0.004, 0.004); kk2 = []
            for d_ in hs2:
                b_ = np.abs(P2[:, 1] - (eyY + d_)) < 0.003
                if b_.sum() < 4: kk2.append(np.nan); continue
                hwc = np.abs(P2[b_, 0] - cxs).max(); hwt = Wd_ / 2 * max(0.05, (1 - (max(0.0, d_ - d0_) / max(1e-4, Ht_ - d0_)) ** pd_)) ** (1 / pd_)
                kk2.append(hwt / max(hwc, 1e-4) if d_ < Ht_ - 0.006 else np.nan)
            kk2 = np.array(kk2); okk = ~np.isnan(kk2); kk2 = np.interp(hs2, hs2[okk], kk2[okk]); kk2 = ndi.gaussian_filter1d(kk2, 1.5)
            dd2 = P2[:, 1] - eyY; kv = np.interp(dd2, hs2, kk2); wv2 = sstep((dd2 - 0.02) / 0.025)
            P2[:, 0] = cxs + (P2[:, 0] - cxs) * (1 + (kv - 1) * wv2)
            kz_ = np.minimum(kv, 1.0); zc2 = Jh1[2] + sk.get("dome_zc", 0.0)      # en haut : arrondi aussi de profil
            P2[:, 2] = zc2 + (P2[:, 2] - zc2) * (1 + (kz_ - 1) * wv2 * sk.get("dome_z", 1.0))
            print("  boîte crânienne : largeur visée %.0f mm, x%.2f..x%.2f" % (Wd_ * 1000, kk2.min(), kk2.max()))
        if sk.get("width_ratio"):      # boîte crânienne au moins aussi large que les pommettes (pas de « petite tête » sur un grand visage)
            hw_ = lambda y_: np.abs(P2[np.abs(P2[:, 1] - y_) < 0.004, 0] - cxs).max()
            cheek_ = hw_(eyY - 0.025); tmp_ = hw_(eyY + 0.035); kx = max(1.0, sk["width_ratio"] * cheek_ / max(tmp_, 1e-4))
            if kx > 1.0:
                Yw_ = eyY + 0.035; wx_ = wsk * np.where(P2[:, 1] > Yw_, np.exp(-((P2[:, 1] - Yw_) / sk.get("dome", 0.5)) ** 2), 1.0)
                P2[:, 0] = cxs + (P2[:, 0] - cxs) * (1 + (kx - 1) * wx_)
            print("  boîte crânienne : tempes %.0f mm / pommettes %.0f mm → largeur x%.2f" % (tmp_ * 2000, cheek_ * 2000, kx))
        if sk.get("row"):
            ty, xl, xr = sk["row"]; Y = self.ref_Y(ty); band = np.abs(P2[:, 1] - Y) < 0.004
            if band.any(): kx = (self.ref_X(xr) - self.ref_X(xl)) / 2 / max(1e-4, np.abs(P2[band, 0] - cxs).max())
            wx_ = wsk * np.where(P2[:, 1] > Y, np.exp(-((P2[:, 1] - Y) / sk.get("dome", 0.5)) ** 2), 1.0)      # élargit le dôme entier (pas de coins)
            P2[:, 0] = cxs + (P2[:, 0] - cxs) * (1 + (kx - 1) * wx_)
        if sk.get("sil"):      # dôme : largeur de chaque rangée lue sur la silhouette de la référence (crâne rond, pas de coins)
            fgR = self.REF["fg"]; ty0_, ty1_ = sk["sil"]; ctx = (self.REF["ct"][0]); Ys_ = []; Ks_ = []
            for ty in range(int(ty0_), int(ty1_), 2):
                row_ = np.where(fgR[ty])[0]
                if len(row_) < 4: continue
                lab_, n_ = ndi.label(fgR[ty]); c_ = lab_[int(round(ctx))]
                if c_ == 0: continue
                xs_ = np.where(lab_ == c_)[0]; Yt_ = self.ref_Y(ty); hw_t = (self.ref_X(xs_.max()) - self.ref_X(xs_.min())) / 2
                band_ = np.abs(P2[:, 1] - Yt_) < 0.003
                if band_.sum() < 6: continue
                hw_c = np.abs(P2[band_, 0] - cxs).max(); Ys_.append(Yt_); Ks_.append(hw_t / max(hw_c, 1e-4))
            if len(Ys_) > 3:
                Ys_ = np.array(Ys_); Ks_ = ndi.gaussian_filter1d(np.array(Ks_), 1.5); o_ = np.argsort(Ys_); Ys_, Ks_ = Ys_[o_], Ks_[o_]
                kk_ = np.interp(P2[:, 1], Ys_, Ks_); w_ = sstep((P2[:, 1] - (eyY + sk.get("sil_from", 0.01))) / 0.03)
                zc_ = Jh1[2]; zf_ = sk.get("sil_z", 0.5)
                P2[:, 0] = cxs + (P2[:, 0] - cxs) * (1 + (kk_ - 1) * w_); P2[:, 2] = zc_ + (P2[:, 2] - zc_) * (1 + (kk_ - 1) * w_ * zf_)
                print("  dôme : largeur par rangée x%.2f..x%.2f (%d rangées)" % (Ks_.min(), Ks_.max(), len(Ks_)))
        if sk.get("length"):      # longueur du crâne (front → occiput) ramenée à une valeur anatomique : l'arrière seul est raccourci
            band_ = (P2[:, 1] > eyY - 0.01) & (P2[:, 1] < eyY + 0.09); fr_ = P2[band_ & (np.abs(P2[:, 0] - cxs) < 0.03) & (P2[:, 1] > eyY + 0.012), 2].max(); bk_ = P2[band_, 2].min()
            zc = Jh1[2] + sk.get("back_z0", 0.0); tgt_ = fr_ - sk["length"]
            if bk_ < tgt_ and bk_ < zc - 0.01:
                kb_ = (tgt_ - zc) / (bk_ - zc); wb_ = sstep((zc - P2[:, 2]) / 0.03) * sstep((P2[:, 1] - (eyY - 0.09)) / 0.04)
                P2[:, 2] = P2[:, 2] + wb_ * ((zc + (P2[:, 2] - zc) * kb_) - P2[:, 2])
                print("  crâne : longueur %.0f → %.0f mm (arrière x%.2f)" % ((fr_ - bk_) * 1000, sk["length"] * 1000, kb_))
        if sk.get("back"):      # arrière du crâne ramené vers l'avant (crâne trop long)
            zc = Jh1[2] + sk.get("back_z0", 0.0); wb_ = sstep((zc - P2[:, 2]) / 0.03) * sstep((P2[:, 1] - (eyY - 0.09)) / 0.04)
            P2[:, 2] = P2[:, 2] + wb_ * ((zc + (P2[:, 2] - zc) * sk["back"]) - P2[:, 2])
        print("  crâne : hauteur x%.2f, largeur x%.2f, arrière x%.2f" % (ky, kx, sk.get("back", 1.0)))
        return P2
    def fit_ears(self, P, cx, Jh):
        r = self.REF["r"]
        # oreilles (sommets repérés sur la tête MakeHuman) : hauteur, position et écart hors tout de la référence
        if r.get("ears") and getattr(self, "ear_mask", None) is not None:
            ty0, ty1, xl, xr = r["ears"]; Ya, Yb = self.ref_Y(ty1), self.ref_Y(ty0); Et = (self.ref_X(xr) - self.ref_X(xl)) / 2
            from scipy.spatial import cKDTree
            em_ = self.ear_mask; dist, _ = cKDTree(P[em_]).query(P); ws = 1 - sstep(dist / r.get("ear_fade", 0.008)); ws[em_] = 1
            for sg in (-1, 1):
                side = np.sign(P[:, 0] - cx) == sg; e_ = em_ & side; w_ = ws * side
                if e_.sum() < 10: continue
                ax = np.abs(P[:, 0] - cx); root = np.percentile(ax[e_], 10); ey0, ey1 = P[e_, 1].min(), P[e_, 1].max(); Em = ax[e_].max()
                ys_ = (Yb - Ya) / max(1e-4, ey1 - ey0); yc_m = (ey0 + ey1) / 2; yc_t = (Ya + Yb) / 2
                ys_ = ys_ * r.get("ear_scale", 1.0)
                k_ = float(np.clip((Et - root) / max(1e-4, Em - root), 0.8, r.get("ear_kmax", 1.5))) * r.get("ear_out", 1.0); sh_ = Et - (root + (Em - root) * k_)
                yc_t = yc_m + (yc_t - yc_m) * r.get("ear_dy_k", 1.0); ny = yc_t + (P[:, 1] - yc_m) * ys_; nax = root + np.maximum(ax - root, 0) * k_ + max(0.0, sh_) * sstep((ax - root) / 0.004)
                P[:, 1] += w_ * (ny - P[:, 1]); P[:, 0] = np.where(w_ > 0, cx + sg * (ax + w_ * (nax - ax)), P[:, 0])
                print("  oreille %s : hauteur x%.2f, décalage %+.1f mm, écart x%.2f" % ("droite" if sg > 0 else "gauche", ys_, (yc_t - yc_m) * 1000, k_))
        return P
    def front_tex(self, fx, fy, img=None):
        """Couleur vue de face aux px de planche (fx, fy) : référence HD si disponible, sinon la planche."""
        if self.BR is not None and img is None: return samp(self.BR["img"], *self.BR["fn"](fx, fy))
        return samp(self.Ac if img is None else img, fx, fy)
    def front_fg(self, fx, fy):
        """Le px de planche (fx, fy) est-il sur le personnage, dans l'image qui donne la texture de face ?"""
        if self.BR is not None: m = self.BR["fg"]; px, py = self.BR["fn"](fx, fy)
        else: m = self.fg; px, py = fx, fy
        return ndi.map_coordinates(m.astype(np.float32), [np.asarray(py, float), np.asarray(px, float)], order=1, mode="constant") > 0.5
    def X(self, px): return (px - self.AX) * self.S
    def Y(self, py): return (self.FEET - py) * self.S
    def front_px(self, X, Y): return self.AX + X / self.S, self.FEET - Y / self.S
    def back_px(self, X, Y): return self.BX - X / self.S, self.FEET - Y / self.S + self.DY
    def mirror_poly(self, poly): return [(self.BX - (x - self.AX), y + self.DY) for x, y in poly]
    def toB(self, P): P = np.asarray(P, float); return np.stack([P[..., 0], -P[..., 2], P[..., 1]], -1)
    # ---------- relief d'après la couleur
    def relief_maps(self):
        A = self.A; mx = A.max(2); mn = A.min(2); sat = np.where(mx > 1e-4, (mx - mn) / np.maximum(mx, 1e-4), 0)
        rf = np.zeros(A.shape[:2], np.float32); rb = np.zeros_like(rf)
        for r in self.c.get("relief", []):
            col = eval(r["rule"], {"np": np, "A": A, "mx": mx, "sat": sat, "r": A[..., 0], "g": A[..., 1], "b": A[..., 2]}) & self.fg
            for poly in r.get("polys", [None]):
                for view, tgt in (("f", rf), ("b", rb)):
                    reg = np.ones_like(col) if poly is None else poly_mask(poly if view == "f" else self.mirror_poly(poly), self.W, self.H)
                    m = ndi.gaussian_filter((col & reg).astype(np.float32), r.get("blur", 1.6)) * r["amount"]
                    np.maximum(tgt, m, out=tgt)
        self.Rf, self.Rb = rf, rb
    # ---------- pièces du corps en anneaux
    def chain_w(self, pts, names, end):
        hs = [np.array(self.Jpx[n]) for n in names] + [np.array(end, float)]
        best = np.full(len(pts), 1e9); bi = np.zeros(len(pts), int); bt = np.zeros(len(pts))
        for i in range(len(names)):
            d = hs[i + 1] - hs[i]; t = np.clip(((pts - hs[i]) @ d) / (d @ d), 0, 1); dist = np.linalg.norm(pts - (hs[i] + t[:, None] * d), axis=1)
            m = dist < best; best[m] = dist[m]; bi[m] = i; bt[m] = t[m]
        Wt = np.zeros((len(pts), len(self.B)), np.float32); col = [self.B.index(n) for n in names]; bw = 0.15
        for k in range(len(pts)):
            i = bi[k]; t = bt[k]; w = 1.0
            if t < bw and i > 0: w = 0.5 + 0.5 * t / bw; Wt[k, col[i - 1]] = 1 - w
            elif t > 1 - bw and i < len(names) - 1: w = 0.5 + 0.5 * (1 - t) / bw; Wt[k, col[i + 1]] = 1 - w
            Wt[k, col[i]] = w
        return Wt
    def loft_y(self, name, poly, n, ratio, bones, end, step=2, k=48, use_fg=True, foot=None, zoff=0.0, sm=5):
        M = poly_mask(poly, self.W, self.H); M = M & self.core if use_fg else M
        rows = [y for y in range(0, self.H, step) if M[y].any()]; cx = []; a = []
        for y in rows: xs = np.where(M[y])[0]; cx.append((xs[0] + xs[-1]) / 2); a.append(max(2.0, (xs[-1] - xs[0]) / 2))
        f = lambda v: ndi.uniform_filter1d(np.array(v, float), sm, mode="nearest"); cx, a = f(cx), f(a)
        rat = (lambda y: np.interp(y, [p[0] for p in ratio], [p[1] for p in ratio])) if isinstance(ratio, list) else (lambda y: ratio)
        zo = (lambda y: np.interp(y, [p[0] for p in zoff], [p[1] for p in zoff])) if isinstance(zoff, list) else (lambda y: zoff)
        t = np.linspace(0, 2 * np.pi, k + 1); P = np.zeros((len(rows), k + 1, 3)); C = np.zeros((len(rows), 3))
        for i, y in enumerate(rows):
            aa = a[i] * self.S; b = aa * rat(y); cz = zo(y); nn = n
            if foot and y >= foot[0]:
                tt = math.sqrt(min(1.0, (y - foot[0]) / max(1, self.FEET - foot[0]))); b = b + (foot[1] - b) * tt; cz = cz + foot[2] * tt; nn = foot[3]
            C[i] = (self.X(cx[i]), self.Y(y), cz)
            P[i, :, 0] = C[i, 0] + aa * se(np.cos(t), nn); P[i, :, 1] = C[i, 1]; P[i, :, 2] = cz + b * se(np.sin(t), nn)
        self.parts.append(dict(name=name, P=P, C=C, ctr=np.stack([cx, np.array(rows, float)], 1), bones=bones, end=end)); print(name, len(rows), "anneaux")
        return self.parts[-1]
    def loft_x(self, name, poly, hand_x, sgn, ratio, bones, end, step=2, k=32):
        M = poly_mask(poly, self.W, self.H) & self.core
        cols = [x for x in range(0, self.W, step) if M[:, x].any() and sgn * (x - hand_x) <= 3]; cy = []; a = []
        for x in cols: ys = np.where(M[:, x])[0]; cy.append((ys[0] + ys[-1]) / 2); a.append(max(2.0, (ys[-1] - ys[0]) / 2))
        f = lambda v: ndi.uniform_filter1d(np.array(v, float), 5, mode="nearest"); cy, a = f(cy), f(a)
        if sgn < 0: cols = cols[::-1]; cy = cy[::-1]; a = a[::-1]
        t = np.linspace(0, 2 * np.pi, k + 1); P = np.zeros((len(cols), k + 1, 3)); C = np.zeros((len(cols), 3))
        zc = -self.Jy[bones[0]]
        for i, x in enumerate(cols):
            C[i] = (self.X(x), self.Y(cy[i]), zc); P[i, :, 0] = C[i, 0]; P[i, :, 1] = C[i, 1] + a[i] * self.S * np.cos(t); P[i, :, 2] = zc + a[i] * self.S * ratio * np.sin(t)
        self.parts.append(dict(name=name, P=P, C=C, ctr=np.stack([np.array(cols, float), cy], 1), bones=bones, end=end)); print(name, len(cols), "anneaux")
    def build_body_mh(self, **opts):
        """Corps MakeHuman habillé aux silhouettes tracées (remplace build_body, voir corps_mh.py)."""
        import corps_mh
        return corps_mh.build(self, opts)
    def tile(self, name, color):
        self.tiles[name] = np.array(color, np.float32)
    # ---------- atlas, relief, pièce « corps »
    def tame_soles(self, names=("jambe_d", "jambe_g"), y_ref=0.035):
        """Les dernières rangées (semelle) ne dépassent pas la largeur de la chaussure plus haut (pas de « disque » au sol)."""
        for p in self.parts:
            if p["name"] not in names: continue
            P, C = p["P"], p["C"]; ys = P[..., 1].mean(1); r0 = int(np.argmin(np.abs(ys - y_ref)))
            ref = np.abs(P[r0, :, 0] - P[r0, :, 0].mean()).max()
            for r in range(len(P)):
                if ys[r] < y_ref:
                    cx = P[r, :, 0].mean(); w = np.abs(P[r, :, 0] - cx).max()
                    if w > ref: P[r, :, 0] = cx + (P[r, :, 0] - cx) * ref / w
    def build_body(self, TW=512):
        TW = self.c.get("body_tw", TW); hk = TW / 512
        AW = 4096; x = y = sh = 0
        for p in self.parts:
            p["th"] = int(min(900 * hk, max(128, p["P"].shape[0] * 4 * hk)))
            if x + TW > AW: x = 0; y += sh + 8; sh = 0
            p["tx"], p["ty"] = x, y; x += TW + 8; sh = max(sh, p["th"])
        tl = {}
        for nm in self.tiles:
            if x + 64 > AW: x = 0; y += sh + 8; sh = 0
            tl[nm] = (x, y); x += 72; sh = max(sh, 64)
        AH = int(2 ** np.ceil(np.log2(y + sh))); atlas = np.zeros((AH, AW, 3), np.float32)
        for nm, (tx, ty) in tl.items(): atlas[ty:ty + 64, tx:tx + 64] = self.tiles[nm]
        self.tile_uv = {nm: ((tx + 32) / AW, 1 - (ty + 32) / AH) for nm, (tx, ty) in tl.items()}
        V = []; UV = []; F = []; Wt = []; off = 0
        for p in self.parts:
            P, C = p["P"], p["C"]; R, K1 = P.shape[:2]; K = K1 - 1
            nrm = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); nrm /= np.linalg.norm(nrm, axis=2, keepdims=True) + 1e-9
            nrm *= np.sign((nrm * (P - C[:, None, :])).sum(2, keepdims=True) + 1e-9)
            fx, fy = self.front_px(P[..., 0], P[..., 1]); bx, by = self.back_px(P[..., 0], P[..., 1])
            wf = np.maximum(nrm[..., 2], 0) ** 1.5 + 0.03; wb = np.maximum(-nrm[..., 2], 0) ** 1.5 + 0.03
            r = (wf * ndi.map_coordinates(self.Rf, [fy, fx], order=1) + wb * ndi.map_coordinates(self.Rb, [by, bx], order=1)) / (wf + wb)
            P = P + nrm * r[..., None]; p["P"] = P
            th = p["th"]; rr, kk = np.meshgrid(np.linspace(0, R - 1, th), np.linspace(0, K, TW), indexing="ij")
            Pt = np.stack([ndi.map_coordinates(P[..., c], [rr, kk], order=1) for c in range(3)], -1)
            Nt = np.stack([ndi.map_coordinates(nrm[..., c], [rr, kk], order=1) for c in range(3)], -1)
            fx, fy = self.front_px(Pt[..., 0], Pt[..., 1]); bx, by = self.back_px(Pt[..., 0], Pt[..., 1])
            wf = np.maximum(Nt[..., 2], 0) ** 1.5 + 0.03; wb = np.maximum(-Nt[..., 2], 0) ** 1.5 + 0.03
            tile_ = (wf[..., None] * self.front_tex(fx, fy) + wb[..., None] * samp(self.Ac, bx, by)) / (wf + wb)[..., None]
            if p["name"] in self.c.get("no_skin", []):      # le cou/visage vu « par-dessus » l'épaule ne doit pas teinter le vêtement
                r_, g_, b_ = tile_[..., 0], tile_[..., 1], tile_[..., 2]; mx_ = tile_.max(2); sat_ = (mx_ - tile_.min(2)) / np.maximum(mx_, 1e-4)
                sk = (r_ > g_ * 1.15) & (g_ > b_ * 1.05) & (sat_ > self.c.get('skin_sat', 0.42)) & (r_ > 0.25)
                if self.BR is not None:      # référence HD : seulement près du cou (les liserés dorés ressemblent à de la peau)
                    neckY = self.rig["bones"]["Neck"]["head"][2]; sk &= Pt[..., 1] > neckY - self.c.get("no_skin_dy", 0.05)
                sk = ndi.binary_dilation(sk, iterations=3); keep_ = (~sk).astype(np.float32)
                for _ in range(4):
                    num = np.stack([ndi.gaussian_filter(tile_[..., c] * keep_, 12) for c in range(3)], -1); den = ndi.gaussian_filter(keep_, 12)[..., None]
                    fill = num / np.maximum(den, 1e-4); tile_ = np.where(sk[..., None], fill, tile_)
                print("  ", p["name"], ": peau retirée sur", round(float(sk.mean()) * 100, 1), "% de la texture")
            atlas[p["ty"]:p["ty"] + th, p["tx"]:p["tx"] + TW] = tile_
            v = P.reshape(-1, 3); ri, ki = np.meshgrid(np.arange(R), np.arange(K1), indexing="ij")
            uv = np.stack([(p["tx"] + 0.5 + ki / K * (TW - 1)) / AW, 1 - (p["ty"] + 0.5 + ri / (R - 1) * (th - 1)) / AH], -1).reshape(-1, 2)
            caps = np.array([C[0], C[-1]]); cuv = np.array([uv[K // 2], uv[(R - 1) * K1 + K // 2]])
            idx = lambda r_, k_: r_ * K1 + k_; n = len(v); f = []
            for r_ in range(R - 1):
                for k_ in range(K): f.append([idx(r_, k_), idx(r_, k_ + 1), idx(r_ + 1, k_ + 1), idx(r_ + 1, k_)])
            for k_ in range(K): f.append([n, idx(0, k_ + 1), idx(0, k_), -1]); f.append([n + 1, idx(R - 1, k_), idx(R - 1, k_ + 1), -1])
            wr = self.chain_w(p["ctr"], p["bones"], p["end"])
            V.append(np.concatenate([v, caps])); UV.append(np.concatenate([uv, cuv])); Wt.append(np.concatenate([np.repeat(wr, K1, 0), wr[[0, -1]]]))
            F.append(np.where(np.array(f) >= 0, np.array(f) + off, -1)); off += n + 2
        atlas = atlas * self.c.get("body_gain", 1.0)
        save(atlas, self.out + "/atlas.png"); save(glow_map(atlas) * self.c.get("glow", 1.0), self.out + "/atlas_emission.png")
        lum = atlas.mean(2); hp = ndi.gaussian_filter(lum, 1.0) - ndi.gaussian_filter(lum, 10)      # plis et coutures lus sur le dessin
        gy, gx = np.gradient(hp * 6.0); nm = np.stack([-gx, gy, np.ones_like(hp)], -1); nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
        save(nm * 0.5 + 0.5, self.out + "/atlas_n.png")
        V = np.concatenate(V); UV = np.concatenate(UV); F = np.concatenate(F)
        self.add_piece("corps", V, F, UV[np.where(F >= 0, F, 0)], np.concatenate(Wt), "atlas", smooth=True)
        print("corps : sommets", len(V), "| atlas", AW, AH)
    def add_piece(self, name, V, F, UVc, W, mat, smooth=True, extra=None, arrays=None, recale=True):
        if getattr(self, "unpitch", None) is not None and name in ("tete", "yeux", "cheveux_coque", "meches", "cheveux"):
            V = self.unpitch(V)      # tête remise droite (calage fait tête levée, comme sur le dessin)
        if recale and getattr(self, "corps", None) is not None and name != "corps" and name not in self.c.get("hors_recalage", ("tete", "yeux", "cheveux_coque", "meches", "cheveux", "col", "col2", "col_int")):
            import corps_mh; V = corps_mh.vers_os(self, V)      # pièce placée d'après le dessin : ramenée sur le corps centré sur les os
        F = np.asarray(F); F = np.pad(F, ((0, 0), (0, 4 - F.shape[1])), constant_values=-1) if F.shape[1] < 4 else F
        UVc = np.asarray(UVc, np.float32)
        if UVc.shape[1] < 4: UVc = np.pad(UVc, ((0, 0), (0, 4 - UVc.shape[1]), (0, 0)))
        np.savez_compressed(self.out + "/" + name + ".npz", V=self.toB(V).astype(np.float32), F=F.astype(np.int32), UVc=UVc, W=np.asarray(W, np.float32), smooth=np.array(smooth), **(arrays or {}))
        self.pieces.append(dict(name=name, mat=mat, **(extra or {})))
        tri = int((F[:, 3] >= 0).sum()) * 2 + int((F[:, 3] < 0).sum()); print("pièce", name, len(V), "sommets", tri, "triangles")
    def wone(self, n, bone): w = np.zeros((n, len(self.B)), np.float32); w[:, self.B.index(bone)] = 1; return w
    # ---------- tête MakeHuman ajustée au dessin, texture cuite par projection
    def make_head(self, T=1024):
        h = self.c["head"]; MV, G, J = load_mh(h["targets"]); body = G["body"]
        cut = J["neck"][1] - h.get("cut", 0.6) * (J["head"][1] - J["neck"][1])
        dn = J["head"][1] - J["neck"][1]; nr = h.get("neck_r", 0.056)
        okv = (MV[:, 1] > cut) & ((MV[:, 1] > J["neck"][1] + 0.5 * dn) | ((np.abs(MV[:, 0] - J["neck"][0]) < nr) & ((MV[:, 2] - J["neck"][2]) > -h.get("neck_rz", 9.0))))   # cou seul, sans le haut des épaules ni le trapèze
        keep = [f for f in body if all(okv[i] for i in f)]
        used = sorted({i for f in keep for i in f}); remap = -np.ones(len(MV), int); remap[used] = np.arange(len(used))
        P = MV[used].copy(); faces = [[remap[i] for i in f] for f in keep]
        eL, eR = J["l-eye"], J["r-eye"]; em = (eL + eR) / 2
        dyE = P[:, 1] - em[1]; self.ear_mask = (np.abs(P[:, 0] - em[0]) > 0.071) & (dyE > -0.058) & (dyE < 0.016) & (P[:, 2] > J["head"][2] - 0.045) & (P[:, 2] < J["head"][2] + 0.03)
        front = (P[:, 2] > J["head"][2]) & (np.abs(P[:, 0] - em[0]) < 0.006) & (P[:, 1] < em[1])
        bins = {}
        for q in P[front]: b_ = int(np.floor((q[1] - em[1]) / 0.004)); bins[b_] = max(bins.get(b_, -9), q[2])
        ks_ = sorted(bins, reverse=True); zl_ = max(bins[k] for k in ks_ if -0.08 <= k * 0.004 <= -0.05); chin = None
        for i_, k in enumerate(ks_[:-1]):      # dessous du menton : le profil plonge vers la gorge (deux tranches de suite)
            if k * 0.004 < -0.08 and bins[k] < zl_ - 0.04 and bins[ks_[i_ + 1]] < zl_ - 0.04: chin = em[1] + (k + 1) * 0.004; break
        if chin is None: chin = P[front][:, 1].min()
        self.setup_ref(); REF = self.REF
        (lx, ly), (rx, ry) = h["eyeL"], h["eyeR"]; cy = h["chin"] if not REF else REF["cs"][1] + REF["s"] * (REF["r"]["chin"] - REF["ct"][1])
        dEx = (lx - rx) * self.S; dEy = (self.Y((ly + ry) / 2) - self.Y(cy))
        sx = dEx / (eL[0] - eR[0]); sy = dEy / (em[1] - chin); s = 0.5 * (sx + sy); cl = h.get("scale_clamp", (0.94, 1.06)); sx = s * np.clip(sx / s, *cl); sy = s * np.clip(sy / s, *cl)
        sc = np.array([sx, sy, s]) * h.get("scale", 1.0)
        if REF: s = sx; sc = np.array([sx, sx, sx]) * h.get("scale", 1.0)      # échelle des yeux ; hauteurs et largeurs recalées ensuite
        tgt = np.array([self.X((lx + rx) / 2), self.Y((ly + ry) / 2), 0.0])
        P = (P - em) * sc + tgt; Jn = (J["neck"] - em) * sc + tgt; Jh = (J["head"] - em) * sc + tgt
        dz = -self.Jy[h.get("neck_bone", "Neck")] - Jn[2] + h.get("dz", 0.0); P[:, 2] += dz; Jh[2] += dz; Jn[2] += dz
        eyes = [((e - em) * sc + tgt + [0, 0, dz]) for e in (eL, eR)]
        LMODE = bool(REF and REF["r"].get("lm"))
        if LMODE:
            P, eyes, Jh, Jn, s_lm = self.fit_landmarks(P, remap[used] * 0 + np.arange(len(P)) if False else np.where(remap >= 0, remap, -1), eyes, Jh, Jn); s = s * s_lm
            if h.get("side_smooth"):      # joues et mâchoire près des oreilles : lissage de Taubin (supprime les plis laissés par le recalage)
                nb = [set() for _ in range(len(P))]
                for f_ in faces:
                    for a_ in range(len(f_)):
                        i_, j_ = f_[a_], f_[(a_ + 1) % len(f_)]; nb[i_].add(j_); nb[j_].add(i_)
                emk = getattr(self, "ear_mask", None); cxh = (eyes[0][0] + eyes[1][0]) / 2; eyh = (eyes[0][1] + eyes[1][1]) / 2
                ax_ = np.abs(P[:, 0] - cxh); msk = (ax_ > h.get("side_x0", 0.035)) & (P[:, 1] < eyh + 0.03) & (P[:, 1] > eyh - 0.16)
                if emk is not None: msk &= ~emk
                wsm = sstep((ax_ - h.get("side_x0", 0.035)) / 0.02) * msk; idx_ = np.where(msk)[0]; nbl = [np.array(sorted(nb[i])) for i in idx_]
                for it in range(h["side_smooth"]):
                    for lam in (0.5, -0.53):
                        Pn = P.copy()
                        for k_, i_ in enumerate(idx_):
                            if len(nbl[k_]): Pn[i_] = P[i_] + lam * wsm[i_] * (P[nbl[k_]].mean(0) - P[i_])
                        P = Pn
                print("  joues : lissage de Taubin sur %d sommets (%d passes)" % (len(idx_), h["side_smooth"]))
            ms = h.get("mouth_smooth")
            if ms and getattr(self, "LM", None) is not None:      # coins de la bouche : plis du recalage lissés (Taubin local)
                nb = [set() for _ in range(len(P))]
                for f_ in faces:
                    for a_ in range(len(f_)):
                        i_, j_ = f_[a_], f_[(a_ + 1) % len(f_)]; nb[i_].add(j_); nb[j_].add(i_)
                M2_ = self.LM["mesh"]; wm = np.zeros(len(P))
                for li in (61, 291, 146, 375, 91, 321):
                    wm = np.maximum(wm, 1 - sstep(np.linalg.norm(P - M2_[li], axis=1) / ms.get("r", 0.016)))
                idx_ = np.where(wm > 0.01)[0]; nbl = [np.array(sorted(nb[i])) for i in idx_]
                for it in range(ms.get("n", 10)):
                    for lam in (0.5, -0.53):
                        Pn = P.copy()
                        for k_, i_ in enumerate(idx_):
                            if len(nbl[k_]): Pn[i_] = P[i_] + lam * wm[i_] * (P[nbl[k_]].mean(0) - P[i_])
                        P = Pn
                print("  bouche : lissage des coins sur %d sommets" % len(idx_))
            et = h.get("ear_tune")
            if et and getattr(self, "ear_mask", None) is not None and self.ear_mask.any():      # oreilles : taille et décollement (le dessin les montre grandes et décollées)
                from scipy.spatial import cKDTree
                emk = self.ear_mask; cxh = (eyes[0][0] + eyes[1][0]) / 2; dE, _ = cKDTree(P[emk]).query(P)
                ws_ = 1 - sstep(dE / et.get("fade", 0.012)); ws_[emk] = 1
                for sg in (-1, 1):
                    side_ = np.sign(P[:, 0] - cxh) == sg; e_ = emk & side_
                    if e_.sum() < 10: continue
                    ax_ = np.abs(P[:, 0] - cxh); thr = np.percentile(ax_[e_], 25); root = P[e_ & (ax_ <= thr)].mean(0)
                    d_ = P - root; k_ = et.get("k", 1.2); fl_ = et.get("flare", 1.3)
                    nd = d_ * k_; nd[:, 0] = nd[:, 0] + sg * np.maximum(0, sg * d_[:, 0]) * (fl_ - 1) * k_
                    nd[:, 1] = nd[:, 1] + et.get("dy", 0.0)
                    w_ = (ws_ * side_)[:, None]; P = P + w_ * (root + nd - P)
                print("  oreilles : x%.2f, décollement x%.2f" % (et.get("k", 1.2), et.get("flare", 1.3)))
            skp = REF["r"].get("skull_post")
            if skp and getattr(self, "unpitch", None) is not None:      # proportions du crâne réglées dans la tête remise droite (le dessin la montre levée)
                Pu = self.unpitch(P); eu = self.unpitch(np.array(eyes)); Jhu = self.unpitch(Jh)[0]
                print("  crâne (tête droite) :")
                Pu = self._skull_ops(Pu, skp, float(eu[:, 1].mean()), float(eu[:, 0].mean()), Jhu)
                P = self._repose(Pu)
        pitch = 0.0 if LMODE else math.radians(h.get("pitch", 0.0)); lm = self.ref_landmarks(P, eyes, Jh) if (REF and not LMODE) else None      # le dessin regarde vers le haut : on recale tête levée, puis on la remet droite
        def rotp(Q, a):
            Q = np.atleast_2d(Q).copy(); d_ = Q - Jh; c_, s_ = math.cos(a), math.sin(a)
            y_ = d_[:, 1] * c_ + d_[:, 2] * s_; z_ = -d_[:, 1] * s_ + d_[:, 2] * c_; Q[:, 1] = Jh[1] + y_; Q[:, 2] = Jh[2] + z_; return Q
        if pitch:      # tête levée comme sur le dessin, yeux gardés à leur place ; tout est remis droit à l'écriture des pièces
            em0 = (eyes[0] + eyes[1]) / 2; P = rotp(P, pitch); eyes = [rotp(e, pitch)[0] for e in eyes]
            tr_ = em0 - (eyes[0] + eyes[1]) / 2; P += tr_; eyes = [e + tr_ for e in eyes]
            if lm: lm = {k: rotp(v, pitch)[0] + tr_ for k, v in lm.items()}
            piv_ = Jh.copy()
            def unpitch(Q, piv_=piv_, tr_=tr_, a_=pitch):
                Q = np.atleast_2d(np.asarray(Q, float)) - tr_; d_ = Q - piv_; c_, s_ = math.cos(-a_), math.sin(-a_)
                y_ = d_[:, 1] * c_ + d_[:, 2] * s_; z_ = -d_[:, 1] * s_ + d_[:, 2] * c_; Q[:, 1] = piv_[1] + y_; Q[:, 2] = piv_[2] + z_; return Q
            if not os.environ.get("KEEP_PITCH"): self.unpitch = unpitch
        if REF and not LMODE: P, eyes = self.fit_ref(P, eyes, Jh, lm)
        if h.get("fit") and not REF:      # recalage sur le dessin, mesuré en vue ortho calée : hauteur des traits (y) puis largeur du visage par rangée
            ft = h["fit"]; bx0, by0, bk = ft["box"]
            v_of = lambda Y: (self.FEET - Y / self.S - by0) * bk; Y_of = lambda v: (self.FEET - (by0 + v / bk)) * self.S
            rv, cv_ = np.array(ft["y"], float).T
            def ymap(Y):
                from scipy.interpolate import PchipInterpolator      # courbe lisse (pas de cassure visible à l'arrière du crâne)
                v = v_of(Y); nv = PchipInterpolator(rv, cv_)(np.clip(v, rv[0], rv[-1])); lo = v < rv[0]; hi = v > rv[-1]
                nv[lo] = v[lo] + (cv_[0] - rv[0]); nv[hi] = v[hi] + (cv_[-1] - rv[-1]); return Y_of(nv)
            cx_ = tgt[0]; wr, wf_ = np.array(ft["w"], float).T
            from scipy.interpolate import PchipInterpolator as _PI; wfn = lambda v: _PI(wr, wf_)(np.clip(v, wr[0], wr[-1]))
            Yl_ = P[:, 1].copy(); cA = np.polyfit(rv, cv_, 1)      # arrière du crâne : version linéaire du recalage (pas de pli)
            ylin = Y_of(np.polyval(cA, v_of(Yl_))); fwy = sstep((P[:, 2] - (Jh[2] - 0.06)) / 0.09)
            P[:, 1] = ymap(Yl_) * fwy + ylin * (1 - fwy); fw_ = sstep((P[:, 2] - (Jh[2] - 0.03)) / 0.07)
            if ft.get("full_below") is not None: fw_ = np.maximum(fw_, sstep((v_of(P[:, 1]) - ft["full_below"]) / 25))      # mâchoire et cou : toute la tranche
            gsx = ft.get("sx", 1.0); P[:, 0] = cx_ + (P[:, 0] - cx_) * gsx      # largeur générale du crâne      # élargissement du visage seulement (pas l'arrière du crâne)
            P[:, 0] = cx_ + (P[:, 0] - cx_) * (1 + (wfn(v_of(P[:, 1])) - 1) * fw_)
            def fe(e):
                e = e.copy(); e[1] = ymap(np.array([e[1]]))[0]; e[0] = cx_ + (e[0] - cx_) * ft.get('sx', 1.0) * float(wfn(v_of(e[1]))); return e
            eyes = [fe(e) for e in eyes]
            if ft.get("ear_dy"):      # oreilles plus basses que sur MakeHuman (dessin)
                eyY = eyes[0][1]; ax_ = np.abs(P[:, 0] - cx_); hw = np.percentile(ax_[np.abs(P[:, 1] - eyY) < 0.01], 97)
                wE = sstep((ax_ - (hw - 0.03)) / 0.03) * np.exp(-((P[:, 1] - (eyY - 0.02)) / 0.06) ** 2) * np.exp(-((P[:, 2] - (Jh[2] - 0.005)) / 0.06) ** 2)
                P[:, 1] += ft["ear_dy"] * wE
            print("  recalage : yeux à", [round(float(v_of(e[1])), 1) for e in eyes], "(px de la boîte)")
        print("tête : échelle", np.round(sc, 3), "| voulu x/y", round(float(dEx / (eL[0] - eR[0])), 3), round(float(dEy / (em[1] - chin)), 3), "| sommets", len(P), "| menton MH", round(float(chin), 3))
        # globes oculaires
        ev = []; ef = []; er = 0.0118 * s
        for e in eyes:
            c = e - np.array([0, 0, 0.002]); base = len(P) + len(ev)
            for i in range(9):
                th = math.pi * i / 8
                for j in range(16): ph = 2 * math.pi * j / 16; ev.append(c + er * np.array([math.sin(th) * math.cos(ph), math.cos(th), math.sin(th) * math.sin(ph)]))
            for i in range(8):
                for j in range(16): ef.append([base + i * 16 + j, base + i * 16 + (j + 1) % 16, base + (i + 1) * 16 + (j + 1) % 16, base + (i + 1) * 16 + j])
        EV = np.array(ev); EF = np.array(ef) - len(P)
        if h.get("face"): V = P.copy()
        else: V = np.concatenate([P, EV]); faces = faces + ef
        # normales
        N = np.zeros_like(V)
        for f in faces:
            p = V[f]; n_ = np.zeros(3)
            for i in range(len(f)): n_ += np.cross(p[i], p[(i + 1) % len(f)])
            N[f] += n_
        N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9
        ctr = Jh.copy(); out_ = ((V - [ctr[0], ctr[1] - 0.03, ctr[2]]) * N).sum(1) < 0; N[out_] *= -1
        # UV cylindriques et cuisson
        y0, y1 = V[:, 1].min() - 0.01, V[:, 1].max() + 0.01
        U = np.arctan2(V[:, 0] - ctr[0], V[:, 2] - ctr[2]) / (2 * np.pi) + 0.5; Vv = (V[:, 1] - y0) / (y1 - y0)
        tris = []
        for f in faces:
            for k in range(1, len(f) - 1): tris.append([f[0], f[k], f[k + 1]])
        tris = np.array(tris); uvc = np.stack([U[tris], Vv[tris]], -1)
        span = uvc[..., 0].max(1) - uvc[..., 0].min(1); seam = span > 0.5; uvc[seam, :, 0] += (uvc[seam, :, 0] < 0.5)
        dc = np.linalg.norm(V[tris].mean(1) - [ctr[0], ctr[1] - 0.03, ctr[2]], axis=1); order = np.argsort(dc)    # surface extérieure écrite en dernier (bouche, orbites)
        if h.get("face"):
            import face_fb
            Pn = N[:len(P)]; ao = face_fb.vertex_ao(np.concatenate([V, EV]), np.concatenate([N, np.zeros_like(EV)]), np.concatenate([tris, np.array([[a + len(V), b + len(V), c + len(V)] for f in EF for a, b, c in ((f[0], f[1], f[2]), (f[0], f[2], f[3]))])]))[:len(V)]
            pos, nrm, ao_t = self.raster(V, N, tris[order], uvc[order], T, ao[:, None])
        else: pos, nrm = self.raster(V, N, tris[order], uvc[order], T)
        fx, fy = self.front_px(pos[..., 0], pos[..., 1]); bx, by = self.back_px(pos[..., 0], pos[..., 1])
        top = self.c["top"] + 6; fy = np.maximum(fy, top); by = np.maximum(by, top + self.DY)
        wf = np.maximum(nrm[..., 2], 0) ** 2 + 0.02; wb = np.maximum(-nrm[..., 2], 0) ** 2 + 0.02
        src = self.Ac
        if h.get("inpaint"):      # mèches peintes sur le visage : retirées (la vraie coiffure les remplace)
            import cv2
            m = np.zeros(self.fg.shape, np.uint8)
            lum = self.A.mean(2); sk = float(self.tiles["peau"].mean()) if "peau" in self.tiles else 0.5
            for poly, thr in h["inpaint"]:
                reg = poly_mask(poly, self.W, self.H); m |= (reg & (lum < thr * sk)).astype(np.uint8)
            m = ndi.binary_dilation(m, iterations=2).astype(np.uint8)
            for poly in h.get("inpaint_keep", []): m[poly_mask(poly, self.W, self.H)] = 0
            m = m * 255
            src = cv2.inpaint((self.Ac[..., ::-1] * 255).astype(np.uint8), m, 5, cv2.INPAINT_TELEA)[..., ::-1].astype(np.float32) / 255
        if h.get("face"):      # dessin agrandi ×4 (Lanczos) avant projection : traits plus nets
            src4 = np.asarray(Image.fromarray((np.clip(src, 0, 1) * 255).astype(np.uint8)).resize((self.W * 4, self.H * 4), Image.LANCZOS)).astype(np.float32) / 255
            s4 = lambda X, Y: samp(src4, X * 4 + 1.5, Y * 4 + 1.5)
            if REF:      # face : la référence haute définition (fond comblé par la couleur voisine)
                tx_, ty_ = self.ref_px(pos[..., 0], pos[..., 1])
                fill_img = self.neck_clean(REF, h["face"]["neck_clean"]) if (h["face"].get("neck_clean") and REF["r"].get("lm")) else REF["fill"]
                if h["face"].get("ear_clean", True) and REF["r"].get("ears") and REF["r"].get("lm"):      # oreilles du dessin effacées (les oreilles 3D sont plus hautes : pas d'oreille peinte sur la joue)
                    fill_img = self.ear_clean(REF, fill_img)
                    em_ = getattr(self, "ear_mask", None)
                    if em_ is not None and em_.any():      # à l'endroit des oreilles 3D : peau du visage (pas les cheveux de la tempe du dessin)
                        LMp = np.array(json.load(open(REF["r"]["lm"])), float); fill_img = fill_img.copy(); Hh, Wh = fill_img.shape[:2]
                        cheek = np.median(np.concatenate([REF["img"][int(LMp[i, 1]) - 3:int(LMp[i, 1]) + 4, int(LMp[i, 0]) - 3:int(LMp[i, 0]) + 4].reshape(-1, 3) for i in (50, 280, 116, 345)]), 0)
                        Pe = P[em_]; cxe = (eyes[0][0] + eyes[1][0]) / 2
                        for sg in (-1, 1):
                            q_ = Pe[np.sign(Pe[:, 0] - cxe) == sg]
                            if len(q_) < 5: continue
                            ex_, ey_ = self.ref_px(q_[:, 0], q_[:, 1]); x0_, x1_ = int(ex_.min()) - 4, int(ex_.max()) + 5; y0_, y1_ = int(ey_.min()) - 4, int(ey_.max()) + 5
                            yy_, xx_ = np.mgrid[max(0, y0_):min(Hh, y1_), max(0, x0_):min(Wh, x1_)]
                            inner = (xx_ > (int(self.ref_px(np.array([cxe + sg * 0.062]), np.array([0.0]))[0][0]))) if sg > 0 else (xx_ < int(self.ref_px(np.array([cxe + sg * 0.062]), np.array([0.0]))[0][0]))
                            reg = fill_img[max(0, y0_):min(Hh, y1_), max(0, x0_):min(Wh, x1_)]
                            lumr = reg.mean(2, keepdims=True); shade = np.clip(lumr / max(cheek.mean(), 1e-3), 0.55, 1.1)
                            reg[inner] = (cheek * 0.92 * np.clip(shade, 0.7, 1.0))[inner]
                        print("  oreilles 3D : peau des joues", np.round(cheek * 255).astype(int))
                ff = samp(fill_img, tx_, ty_)
                dl = h["face"].get("delight", 0.0)
                if dl:      # éclairage peint de la référence atténué (le moteur éclaire déjà) : basse fréquence ramenée vers la médiane
                    lum_ = ff.mean(2); med_ = np.median(lum_[nrm[..., 2] > 0.6]); lo_ = ndi.gaussian_filter(lum_, h["face"].get("delight_sigma", 28))
                    ff = ff * ((med_ / np.maximum(lo_, 1e-3)) ** dl)[..., None]
                if h["face"].get("jaw_cut") and REF["r"].get("lm"):      # sous la mâchoire de la référence (col, fermeture) : peau du cou, pas le col
                    LMp = np.array(json.load(open(REF["r"]["lm"])), float)
                    JAW = [454, 323, 361, 288, 397, 365, 379, 378, 400, 377, 152, 148, 176, 149, 150, 136, 172, 58, 132, 93, 234]
                    jp = LMp[JAW][:, :2]; jp = jp[np.argsort(jp[:, 0])]
                    jy = np.interp(tx_, jp[:, 0], jp[:, 1]); inx = (tx_ > jp[0, 0] - 4) & (tx_ < jp[-1, 0] + 4)
                    cut = (sstep((ty_ - jy - h["face"].get("jaw_cut_px", 2.0)) / 3.0) * inx)[..., None]
                    near = inx & (ty_ < jy - 3) & (ty_ > jy - 25) & (nrm[..., 2] > 0.3)
                    neck_col = np.median(ff[near], 0) * h["face"].get("neck_gain", 0.88) if near.sum() > 30 else np.array(h["face"]["skin"], np.float32)
                    ff = ff * (1 - cut) + neck_col * cut; print("  cou : peau", np.round(neck_col * 255).astype(int), "sous la mâchoire de la référence")
                fm_ = h["face"].get("front_min", -0.30); wf2 = sstep((nrm[..., 2] - fm_) / 0.45)[..., None]; bk_ = s4(bx, by)
                bf = h["face"].get("back_fill")
                if bf is not None:      # crâne rasé : l'arrière prend la peau de la référence (pas la vue de dos, plus sombre)
                    eyY_ = np.mean([e[1] for e in eyes]); zone = (nrm[..., 2] > 0.55) & (pos[..., 1] > eyY_ + 0.035)
                    col_ = np.median(ff[zone], 0) if (isinstance(bf, str) and zone.sum() > 50) else np.array(bf, np.float32)
                    hi_ = sstep((pos[..., 1] - (eyY_ - h["face"].get("back_fill_down", 0.01))) / 0.02)[..., None]; bk_ = bk_ * (1 - hi_) + col_ * hi_
                    print("  arrière du crâne : peau", np.round(col_ * 255).astype(int))
                img = wf2 * ff + (1 - wf2) * bk_
            else: img = (wf[..., None] * s4(fx, fy) + wb[..., None] * s4(bx, by)) / (wf + wb)[..., None]
        else: img = (wf[..., None] * samp(src, fx, fy) + wb[..., None] * samp(src, bx, by)) / (wf + wb)[..., None]
        if "peau" in self.tiles and not REF:      # dessus du crâne (ni face ni dos) : teinte de peau voisine, pas le fond
            crown = self.tiles["peau"] * 1.05
            if h.get("crown_box"):     # cheveux courts : le dessus du crâne prend la couleur des cheveux du dessin
                x0, y0, x1, y1 = h["crown_box"]; crown = np.median(self.A[y0:y1, x0:x1].reshape(-1, 3), 0)
            up = sstep((nrm[..., 1] - 0.45) / 0.4)[..., None]; img = img * (1 - up) + crown * up
            if h.get("bald"):      # crâne rasé : tout ce qui est gris au-dessus des sourcils redevient peau
                hi = sstep((pos[..., 1] - (self.Y(h["eyeL"][1]) + 0.035)) / 0.02); mxi = img.max(2); sat = (mxi - img.min(2)) / np.maximum(mxi, 1e-4)
                gray = (hi * (1 - sstep((sat - 0.12) / 0.12)))[..., None]; img = img * (1 - gray) + self.tiles["peau"] * 1.05 * gray
        if h.get("face"):
            L = face_fb.landmarks(P, eyes, ctr); L["eyes"] = [e - np.array([0, 0, 0.002]) for e in eyes]; L["er"] = er
            if "mouth_y" in h["face"]: L["mouthY"] = L["eyeY"] + h["face"]["mouth_y"]      # ligne de bouche réglée sur le rendu
            print("  repères : bouche", round(float(L["mouthY"] - L["eyeY"]), 4), "m sous les yeux | nez", np.round(L["nose"] - L["em"], 3))
            img = face_fb.paint(pos, nrm, ao_t[..., 0], L, h["face"], proj=img, s=s / 0.85)
            hb = h["face"].get("scalp")
            if hb is not None:      # cuir chevelu sous les cheveux : teinte des cheveux, plus sombre
                hl_ = getattr(self, "hairline_Y", None) or ([self.Y(v) for v in h["face"]["hairline_px"]] if "hairline_px" in h["face"] else L["eyeY"] + np.array(h["face"]["hairline"]))
                hl = np.interp(np.abs(np.degrees(np.arctan2(pos[..., 0] - ctr[0], pos[..., 2] - ctr[2]))), [0, 45, 90, 135, 180], hl_)
                m_ = sstep((pos[..., 1] - hl + 0.004) / 0.008)[..., None]; img = img * (1 - m_) + np.array(hb, np.float32) * m_
        fz = h.get("face", {}).get("fuzz") if h.get("face") else None
        if fz and getattr(self, "unpitch", None) is not None:      # lisière : cheveux courts peints sur la peau sous le bord de la coque (pas de bord net de « chapeau »)
            okp = np.isfinite(pos[..., 0]) & (np.abs(pos).sum(-1) > 0); Pq = self.unpitch(np.where(okp[..., None], pos, 0).reshape(-1, 3)).reshape(pos.shape)
            eU = self.unpitch(np.array(eyes)); eyU = eU[:, 1].mean(); cU = self.unpitch(ctr)[0]
            HA, HY = np.array([a for a, _ in fz["hairline"]], float), np.array([eyU + c / 100 for _, c in fz["hairline"]])
            from scipy.interpolate import PchipInterpolator as _PIf; hf_ = _PIf(np.concatenate([-HA[:0:-1], HA]), np.concatenate([HY[:0:-1], HY]))
            angq = np.degrees(np.arctan2(Pq[..., 0] - cU[0], Pq[..., 2] - cU[2])); hlq = hf_(np.clip(angq, -180, 180))
            bw = fz.get("below", 0.012); f_ = sstep((Pq[..., 1] - (hlq - bw)) / bw) * okp
            emk = getattr(self, "ear_mask", None)
            if emk is not None and emk.any():      # pas de cheveux peints sur les oreilles
                from scipy.spatial import cKDTree as _KD
                dE_, _ = _KD(P[emk]).query(np.where(okp[..., None], pos, 0).reshape(-1, 3)); f_ = f_ * sstep((dE_.reshape(okp.shape) - 0.002) / 0.006)
            rngf = np.random.default_rng(5); TT = img.shape[0]
            st_ = ndi.gaussian_filter(rngf.standard_normal(img.shape[:2]).astype(np.float32), (2.5, 0.6)); st_ = np.clip(0.5 + 0.9 * st_ / (st_.std() + 1e-6), 0, 1)
            a_ = (fz.get("amt", 0.7) * f_ * (0.35 + 0.65 * st_))[..., None]
            img = img * (1 - a_) + np.array(fz["col"], np.float32) * a_
            print("  lisière des cheveux peinte sur la peau (%.0f mm)" % (bw * 1000))
        im = Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.UnsharpMask(radius=2, percent=60, threshold=1))
        im.save(self.out + "/tete.png"); save(glow_map(np.asarray(im) / 255.0) * self.c.get("glow", 1.0), self.out + "/tete_emission.png")
        # poids : tête, cou
        yn, yh = Jn[1], Jh[1]; w = np.zeros((len(V), len(self.B)), np.float32); t = sstep((V[:, 1] - yn) / max(1e-3, yh - yn))
        w[:, self.B.index("Head")] = t; w[:, self.B.index(h.get("neck_bone", "Neck"))] = 1 - t
        if h.get("center_x") and not os.environ.get("KEEP_PITCH"):      # tête recentrée sur l'axe du cou (le dessin la montre décalée), texture déjà cuite
            dx = Jn[0] - self.rig["bones"][h.get("neck_bone", "Neck")]["head"][0]; V = V.copy(); V[:, 0] -= dx; ctr = ctr.copy(); ctr[0] -= dx; print("tête recentrée de", round(float(dx), 3), "m")
        if h.get("neck_fwd"):      # cou incliné vers l'avant sous la mâchoire (il ne doit pas partir en arrière vu de profil)
            eyY_ = float(np.mean([e[1] for e in eyes])); chinY = eyY_ - h.get("chin_below_eye", 0.115)
            wn_ = sstep((chinY - V[:, 1]) / h.get("neck_ramp", 0.07)); V = V.copy(); V[:, 2] += h["neck_fwd"] * wn_
            print("  cou avancé de %.0f mm sous le menton" % (h["neck_fwd"] * 1000))
        self.add_piece("tete", V, tris, uvc, w, "tete", smooth=True)
        if h.get("face"):      # globes oculaires : pièce et matériau à part
            EV2 = EV.copy()
            if h.get("center_x") and not os.environ.get("KEEP_PITCH"): EV2[:, 0] -= dx
            UVe = []
            for i, v in enumerate(EV2):
                c = eyes[i // 144] - np.array([0, 0, 0.002]) - ([dx, 0, 0] if (h.get("center_x") and not os.environ.get("KEEP_PITCH")) else 0); dd = (v - c) / er
                if pitch:      # l'iris regarde devant la tête (et non devant la caméra) : il suit la tête levée
                    cp_, sp_ = math.cos(-pitch), math.sin(-pitch); dd = np.array([dd[0], dd[1] * cp_ + dd[2] * sp_, -dd[1] * sp_ + dd[2] * cp_])
                if getattr(self, "pose_R", None) is not None:      # regard : entre l'avant de la tête et la caméra de la référence
                    ff_ = h["face"].get("iris_follow", 0.5); dd = (1 - ff_) * (self.pose_R.T @ dd) + ff_ * dd
                UVe.append((0.5 + 0.5 * dd[0] * 0.98, 0.5 + 0.5 * dd[1] * 0.98) if dd[2] > -0.2 else (0.03, 0.03))
            UVe = np.array(UVe, np.float32); we = np.zeros((len(EV2), len(self.B)), np.float32); we[:, self.B.index("Head")] = 1
            self.add_piece("yeux", EV2, EF, UVe[EF], we, "oeil", smooth=True)
            face_fb.eye_texture(self.out + "/oeil.png", h["face"].get("iris", [0.35, 0.22, 0.10]), lid=h["face"].get("lid"), lid_col=tuple(np.array(h["face"]["skin"]) * 0.7),
                                iris_r=h["face"].get("iris_r", 0.40), sclera=h["face"].get("sclera", (0.86, 0.83, 0.79)), lash=h["face"].get("lash"))
        self.head = dict(V=V, N=N, tris=tris, uvc=uvc, ctr=ctr, y0=y0, y1=y1, n_skin=len(P), W=w, eyes=eyes, s=s, dx=float(dx) if (h.get('center_x') and not os.environ.get('KEEP_PITCH')) else 0.0)
    def raster(self, V, N, tris, uvc, T, A=None):
        pos = np.zeros((T, T, 3), np.float32); nrm = np.zeros((T, T, 3), np.float32); done = np.zeros((T, T), bool)
        att = None if A is None else np.zeros((T, T) + A.shape[1:], np.float32)
        for i, tr in enumerate(tris):
            q = uvc[i] * [T, -T] + [0, T]; x0, y0 = np.floor(q.min(0)).astype(int); x1, y1 = np.ceil(q.max(0)).astype(int)
            xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            a, b, c = q; d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
            if abs(d) < 1e-12: continue
            l1 = ((b[1] - c[1]) * (xs - c[0]) + (c[0] - b[0]) * (ys - c[1])) / d; l2 = ((c[1] - a[1]) * (xs - c[0]) + (a[0] - c[0]) * (ys - c[1])) / d; l3 = 1 - l1 - l2
            m = (l1 >= -0.02) & (l2 >= -0.02) & (l3 >= -0.02)
            if not m.any(): continue
            L = np.stack([l1[m], l2[m], l3[m]], 1); xi = (np.floor(xs[m]).astype(int)) % T; yi = np.clip(np.floor(ys[m]).astype(int), 0, T - 1)
            pos[yi, xi] = L @ V[tr]; nrm[yi, xi] = L @ N[tr]; done[yi, xi] = True
            if att is not None: att[yi, xi] = L @ A[tr]
        idx = ndi.distance_transform_edt(~done, return_distances=False, return_indices=True)
        if att is not None: return pos[idx[0], idx[1]], nrm[idx[0], idx[1]], att[idx[0], idx[1]]
        return pos[idx[0], idx[1]], nrm[idx[0], idx[1]]
    # ---------- cheveux : coque sur le crâne (+ relief de boucles) et mèches
    def ref_hit_upright(self, tx, ty):
        """Point de la tête (posée) vu au pixel (tx, ty) de la référence, ramené dans la tête droite : sa hauteur Y."""
        hd = self.head; V = hd["V"]; X, Y = self.ref_X(tx) - hd.get("dx", 0.0), self.ref_Y(ty)
        d = np.hypot(V[:, 0] - X, V[:, 1] - Y); cand = np.where(d < 0.006)[0]
        if not len(cand): cand = np.argsort(d)[:5]
        i = cand[np.argmax(V[cand, 2])]; q = V[i]
        return float(self.unpitch(q)[0, 1]) if getattr(self, "unpitch", None) else float(q[1])
    def hair_shell(self, hairline, thick, curl=0.0, subdiv=1, mat="tete", mat_uv=None, grooves=None, jag=0.0, curl_freq=(90, 150, 230), hair_gain=1.0, proj_rule=None, locks=None):
        hd = self.head; V, N, tris, uvc = hd["V"], hd["N"], hd["tris"], hd["uvc"]; ctr = hd["ctr"]
        UP = getattr(self, "unpitch", None); Vu = UP(V) if UP else V; ctru = UP(ctr)[0] if UP else ctr      # implantation jugée dans la tête droite
        eyU0 = (UP(np.array(hd["eyes"]))[:, 1].mean() if UP else np.mean([e[1] for e in hd["eyes"]]))
        if isinstance(hairline[0], (tuple, list)): hairline = [(a, (self.ref_hit_upright(*y[1:]) if isinstance(y, tuple) and y[0] == "ref" else (eyU0 + y[1] / 100 if isinstance(y, tuple) and y[0] == "eye" else y))) for a, y in hairline]
        if isinstance(hairline[0], (tuple, list)):
            eyU = (UP(np.array(hd["eyes"]))[:, 1].mean() if UP else np.mean([e[1] for e in hd["eyes"]]))
            print("  implantation (cm au-dessus des yeux, tête droite) :", [(a, round((y - eyU) * 100, 1)) for a, y in hairline])
        ang = np.degrees(np.arctan2(Vu[:, 0] - ctru[0], Vu[:, 2] - ctru[2]))
        if np.ndim(hairline) == 2: HA, HY = np.array(hairline, float).T
        else: HA, HY = np.array([0, 45, 90, 135, 180], float), np.array(hairline, float)
        from scipy.interpolate import PchipInterpolator as _PIh; _hf = _PIh(np.concatenate([-HA[:0:-1], HA]), np.concatenate([HY[:0:-1], HY]))
        hl = _hf(np.clip(ang, -180, 180))
        above = (Vu[:, 1] - hl); em_ = getattr(self, "ear_mask", None)
        ear_ = np.zeros(len(V), bool)
        if em_ is not None and getattr(self, "hair_skip_ears", True):
            from scipy.spatial import cKDTree as _KD
            ear_[:len(em_)] = em_; dE_, _ = _KD(V[:len(em_)][em_]).query(V); ear_ |= dE_ < 0.006
        sel = np.array([max(above[i] for i in t) > 0.0 and t.max() < hd["n_skin"] and not ear_[t].all() for t in tris])
        T = tris[sel]; UV = uvc[sel]; Pv = V.copy()
        for _ in range(subdiv):
            nt = []; nuv = []; pts = list(Pv); key = {}
            def mid(i, j):
                k = (min(i, j), max(i, j))
                if k not in key: key[k] = len(pts); pts.append((pts[i] + pts[j]) / 2)
                return key[k]
            for t, uv in zip(T, UV):
                a, b, c = t; ab, bc, ca = mid(a, b), mid(b, c), mid(c, a); uab, ubc, uca = (uv[0] + uv[1]) / 2, (uv[1] + uv[2]) / 2, (uv[2] + uv[0]) / 2
                nt += [[a, ab, ca], [ab, b, bc], [ca, bc, c], [ab, bc, ca]]; nuv += [[uv[0], uab, uca], [uab, uv[1], ubc], [uca, ubc, uv[2]], [uab, ubc, uca]]
            Pv = np.array(pts); T = np.array(nt); UV = np.array(nuv)
        used = np.unique(T); rm = -np.ones(len(Pv), int); rm[used] = np.arange(len(used)); P = Pv[used]; T = rm[T]
        d = P - [ctr[0], ctr[1] - 0.03, ctr[2]]; Nn = d / np.linalg.norm(d, axis=1, keepdims=True)
        Pu = UP(P) if UP else P; a2 = np.degrees(np.arctan2(Pu[:, 0] - ctru[0], Pu[:, 2] - ctru[2])); hl2 = _hf(np.clip(a2, -180, 180))
        if not getattr(self, "pose_R", None) is not None: P[:, 1] = np.maximum(P[:, 1], hl2 - 0.001)      # bord ramené sur la ligne d'implantation (tête droite seulement)
        elif getattr(self, "hair_clamp", False) and getattr(self, "_repose", None) is not None:      # idem, fait dans la tête remise droite
            Pu_ = UP(P); low_ = Pu_[:, 1] < hl2; Pu_[low_, 1] = hl2[low_] - 0.0005; P = self._repose(Pu_)
            from scipy.spatial import cKDTree as _KD      # bord reposé sur la peau (le déplacement vertical l'en décollait)
            Vs_ = V[:hd["n_skin"]]; tr_ = tris[(tris < hd["n_skin"]).all(1)]; bb_ = np.random.default_rng(1).dirichlet((1, 1, 1), 8)
            smp = np.concatenate([Vs_] + [(Vs_[tr_] * b_[None, :, None]).sum(1) for b_ in bb_]); _, ii_ = _KD(smp).query(P[low_]); P[low_] = smp[ii_]
            Pu = UP(P)
            print("  cheveux : bord calé sur l'implantation et reposé sur la peau (%d sommets)" % low_.sum())
        edge = sstep((Pu[:, 1] - hl2) / getattr(self, "hair_taper", 0.014))
        rng = np.random.default_rng(3); nz = np.zeros(len(P))
        if curl:
            for f_ in curl_freq:
                k_ = rng.standard_normal((3, 3)); ph = rng.uniform(0, 6.3, 3)
                for i in range(3): nz += np.sin(P @ (k_[i] / np.linalg.norm(k_[i]) * f_) + ph[i])
            nz = curl * (0.5 + 0.5 * np.tanh(nz / 2))
        if grooves is not None:      # mèches sculptées : arêtes qui suivent le sens de la coiffure (sommet → pointes)
            fq, dp = grooves[:2]; sweep = grooves[2] if len(grooves) > 2 else 0.0
            ar = np.radians(a2) + sweep * np.clip((ctr[1] + 0.08 - P[:, 1]) / 0.12, 0, 1) + 0.35 * np.sin(P[:, 1] * 37 + np.radians(a2) * 3)
            rg = np.abs(np.sin(ar * fq * 0.5)) ** 0.6; nz = nz + dp * (rg - 0.5)
        def _lk_noise(x, s_, seed=11, n=6, fmin=20, fmax=90):      # bruit lisse évaluable à l'identique sur les sommets et la texture
            r_ = np.random.default_rng(seed); o_ = 0.0
            for _ in range(n):
                fx, fs, ph = r_.uniform(fmin, fmax), r_.uniform(fmin * 0.4, fmax * 0.6), r_.uniform(0, 6.3); o_ = o_ + np.sin(fx * x + fs * s_ + ph)
            return o_ / np.sqrt(n / 2)
        self._lk_noise = _lk_noise
        if locks is not None:      # mèches sculptées peignées vers l'arrière : crêtes le long de l'arc front → nuque, ondulées
            Lk = locks; xl_ = Pu[:, 0] - ctru[0]; sa_ = np.arctan2(Pu[:, 1] - (ctru[1] + Lk.get("cy", 0.0)), Pu[:, 2] - ctru[2])
            sa_ = np.where(sa_ < -np.pi / 2, sa_ + 2 * np.pi, sa_); sl_ = (sa_ + 0.7) * Lk.get("r", 0.10)
            wv_ = Lk.get("wave", 0.005) * np.sin(2 * np.pi * sl_ / Lk.get("wavelen", 0.07) + xl_ * 23.0) + Lk.get("jit", 0.006) * _lk_noise(xl_, sl_, 3, fmin=15, fmax=45)
            ph_ = 2 * np.pi * (xl_ + wv_) / Lk.get("period", 0.016); rd_ = 0.5 + 0.5 * np.cos(ph_)
            am_ = np.clip(0.65 + 0.35 * _lk_noise(xl_, sl_, 5, fmin=12, fmax=35), 0.25, 1.2)
            nz = nz + Lk.get("amp", 0.003) * am_ * rd_ ** 0.7 + Lk.get("amp2", 0.0008) * (0.5 + 0.5 * np.cos(2.3 * ph_ + 1.3 + _lk_noise(xl_, sl_, 9)))
            nz = nz + Lk.get("clump", 0.0) * np.clip(0.5 + 0.5 * _lk_noise(xl_, sl_, 13, n=5, fmin=10, fmax=28), 0, 1.3)      # touffes : silhouette irrégulière
            self._locks_uv = (xl_, sl_)
        if jag:      # pointes irrégulières au bord de la coupe (pas sur le front)
            side = np.clip((np.abs(a2) - 40) / 30, 0, 1); jj = (0.5 + 0.5 * np.sin(np.radians(a2) * 23)) * (0.5 + 0.5 * np.sin(np.radians(a2) * 9 + 1))
            low = sstep((hl2 + 0.02 - P[:, 1]) / 0.02) * side; P[:, 1] -= jag * jj * low
        if isinstance(thick, dict):      # volume lu sur les silhouettes (référence de face, planche de dos) : coque « enveloppe visuelle »
            REF = getattr(self, "REF", None); sp = thick; th_ = np.radians(np.degrees(np.arctan2(Nn[:, 1], Nn[:, 0])))
            silv = np.abs(Nn[:, 2]) < sp.get("band", 0.3); offs = []
            def march(mask, x, y, dx, dy, mpp):
                d_ = 0.0; H_, W_ = mask.shape
                while d_ < 60:
                    xi, yi = int(round(x + dx * d_)), int(round(y + dy * d_))
                    if xi < 0 or yi < 0 or xi >= W_ or yi >= H_ or not mask[yi, xi]: break
                    d_ += 0.5
                return d_ * mpp
            fmask = ndi.binary_erosion(REF["fg"], iterations=1) if REF else self.fg; bmask = self.fg
            dxh = self.head.get("dx", 0.0)
            for i in np.where(silv & (edge > 0.5))[0]:
                q = P[i] + [dxh, 0, 0]; d2 = np.array([Nn[i, 0], -Nn[i, 1]]); d2 /= np.linalg.norm(d2) + 1e-9
                if REF: x, y = self.ref_px(q[0:1], q[1:2]); mf = march(fmask, x[0], y[0], d2[0], d2[1], self.S * REF["s"])
                else: x, y = self.front_px(q[0:1], q[1:2]); mf = march(fmask, x[0], y[0], d2[0], d2[1], self.S)
                x, y = self.back_px(q[0:1], q[1:2]); mb = march(bmask, x[0], y[0], -d2[0], d2[1], self.S)
                offs.append((th_[i], mf, mb))
            offs = np.array(offs); bins = np.radians(np.arange(-180, 181, 6)); tab = []
            for b0 in bins:
                dd = np.abs((offs[:, 0] - b0 + np.pi) % (2 * np.pi) - np.pi) < np.radians(5)
                tab.append([np.median(offs[dd, 1]), np.median(offs[dd, 2])] if dd.sum() >= 2 else [np.nan, np.nan])
            tab = np.array(tab)
            for c_ in range(2):
                ok = ~np.isnan(tab[:, c_])
                tab[:, c_] = np.interp(bins, bins[ok], tab[ok, c_]) if ok.any() else sp.get("default", 0.01)
            tab = ndi.gaussian_filter1d(tab, 1.0, axis=0, mode="wrap")
            of_ = np.interp(th_, bins, tab[:, 0]); ob_ = np.interp(th_, bins, tab[:, 1])
            wfz = sstep((Nn[:, 2] + 0.2) / 0.4); base = of_ * wfz + ob_ * (1 - wfz)
            fac = np.where(Nn[:, 2] > 0, 1 + (sp.get("front", 0.5) - 1) * np.clip(Nn[:, 2], 0, 1) ** 1.5, 1 + (sp.get("back", 0.8) - 1) * np.clip(-Nn[:, 2], 0, 1) ** 1.5)
            mx_ = sp.get("max", 0.035) + (sp.get("max_top", sp.get("max", 0.035)) - sp.get("max", 0.035)) * np.clip(Nn[:, 1], 0, 1) ** 2
            thick = np.clip(base * fac - sp.get("inset", 0.0), sp.get("min", 0.002), mx_)
            print("  coque de cheveux : épaisseur lue sur les silhouettes %.1f–%.1f mm (médiane %.1f)" % (thick.min() * 1000, thick.max() * 1000, np.median(thick) * 1000))
        elif np.ndim(thick):      # (dessus, côtés[, arrière]) : volume lu sur la silhouette du dessin
            up_ = np.clip(Nn[:, 1], 0, 1) ** 1.5; bk_ = np.clip(-Nn[:, 2], 0, 1) ** 1.5 if len(thick) > 2 else 0
            sd_ = thick[1] * (1 - bk_) + (thick[2] * bk_ if len(thick) > 2 else 0); thick = thick[0] * up_ + sd_ * (1 - up_)
            tps = getattr(self, "hair_taper_side", 0.028); tpf = getattr(self, "hair_taper_front", tps); tp_ = tps + (tpf - tps) * np.clip(np.cos(np.radians(a2)), 0, 1) ** 2      # devant : bord fondu (pas de frange en marche)
            edge = sstep((Pu[:, 1] - hl2) / tp_)      # mesuré dans la tête droite (la tête posée décale l'arrière de plusieurs cm)
        if em_ is not None and getattr(self, "hair_skip_ears", True):      # sur l'oreille : coque glissée sous la peau (l'oreille reste visible)
            from scipy.spatial import cKDTree as _KD
            dEP, _ = _KD(V[:len(em_)][em_]).query(P); ew_ = 1 - sstep(dEP / getattr(self, 'hair_ear_gap', 0.010)); edge = edge * (1 - ew_)
        P = P + Nn * ((thick + nz) * edge - 0.0015 * (1 - edge))[:, None]      # sous l'implantation : glissé sous la peau
        w = np.zeros((len(P), len(self.B)), np.float32); w[:, self.B.index("Head")] = 1
        if isinstance(mat_uv, str) and mat_uv == "sphere":     # mèches orientées du sommet vers la nuque/le front
            u = (a2 + 180) / 360 * 3.0; vv = np.clip((P[:, 1] - hl2) / 0.16, 0, 1)
            UV = np.stack([u[T], vv[T]], -1).astype(np.float32)
            span = UV[:, :, 0].max(1) - UV[:, :, 0].min(1); bad = span > 1.5
            UV[bad, :, 0] = np.where(UV[bad, :, 0] < 1.5, UV[bad, :, 0] + 3.0, UV[bad, :, 0])
        elif isinstance(mat_uv, str) and mat_uv == "locks":      # texture peinte dans le repère des mèches (mêmes crêtes que le relief)
            Lk = locks or {}; xl_, sl_ = self._locks_uv; Wl, Sl = Lk.get("uv_w", 0.26), Lk.get("uv_s", 0.42)
            uv_ = np.stack([0.5 + xl_ / Wl, sl_ / Sl], 1).astype(np.float32); UV = uv_[T]
            Tt = 1024; jj, ii = np.meshgrid(np.arange(Tt), np.arange(Tt)); uu = jj / (Tt - 1); vv = 1 - ii / (Tt - 1)
            xl2 = (uu - 0.5) * Wl; sl2 = vv * Sl
            _n = self._lk_noise
            wv2 = Lk.get("wave", 0.005) * np.sin(2 * np.pi * sl2 / Lk.get("wavelen", 0.07) + xl2 * 23.0) + Lk.get("jit", 0.006) * _n(xl2, sl2, 3, fmin=15, fmax=45)
            ph2 = 2 * np.pi * (xl2 + wv2) / Lk.get("period", 0.016); rd2 = (0.5 + 0.5 * np.cos(ph2)) * np.clip(0.65 + 0.35 * _n(xl2, sl2, 5, fmin=12, fmax=35), 0.25, 1.2)
            rng_ = np.random.default_rng(7)
            st = ndi.gaussian_filter(rng_.standard_normal((Tt, Tt)).astype(np.float32), (22, 0.9), mode="wrap"); st /= st.std()
            lo = ndi.gaussian_filter(rng_.standard_normal((Tt, Tt)).astype(np.float32), (60, 25), mode="wrap"); lo /= lo.std()
            light = np.array(Lk.get("light", [0.82, 0.80, 0.77]), np.float32); dark = np.array(Lk.get("dark", [0.30, 0.28, 0.27]), np.float32)
            tone = np.clip(Lk.get("t0", 0.42) + Lk.get("t1", 0.40) * rd2 ** 0.8 + Lk.get("st", 0.16) * st + Lk.get("lo", 0.10) * lo, 0, 1.05)
            img = dark + (light - dark) * tone[..., None]
            save(img, self.out + "/" + mat + ".png")
            hgt = 0.6 * rd2 ** 0.6 + 0.12 * st; gy, gx = np.gradient(ndi.gaussian_filter(hgt, 0.8) * 6)
            nm = np.stack([-gx, gy, np.ones_like(hgt)], -1); nm /= np.linalg.norm(nm, axis=-1, keepdims=True); save(nm * 0.5 + 0.5, self.out + "/" + mat + "_n.png")
        elif isinstance(mat_uv, str) and mat_uv == "proj":      # le dessin lui-même (face / dos) projeté sur la coque : touffes et reflets du dessin
            dxh = self.head.get("dx", 0.0); Q = P.copy(); Q[:, 0] += dxh
            ux = getattr(self, "unpitch", None)
            REF = getattr(self, "REF", None); kf = 6
            if REF: fxp, fyp = self.ref_px(Q[:, 0], Q[:, 1]); kf = 3      # face : la référence haute définition
            else: fxp, fyp = self.front_px(Q[:, 0], Q[:, 1])
            bxp, byp = self.back_px(Q[:, 0], Q[:, 1])
            bx0, by0 = int(fxp.min()) - 4, int(fyp.min()) - 4; bx1, by1 = int(fxp.max()) + 5, int(fyp.max()) + 5
            cx0, cy0 = int(bxp.min()) - 4, int(byp.min()) - 4; cx1, cy1 = int(bxp.max()) + 5, int(byp.max()) + 5
            k_ = 6; src = np.clip(self.A, 0, 1)
            def tile_fill(img, hm, patch_box=None):
                """Hors des cheveux (fond, peau) : motif de cheveux réels répété en miroir, sans traînées."""
                if patch_box is None:      # plus grand carré de cheveux pleins
                    dt = ndi.distance_transform_edt(hm); cy_, cx_ = np.unravel_index(np.argmax(dt), dt.shape); rr = max(4, int(dt.max() * 0.7))
                    patch_box = (cx_ - rr, cy_ - rr, cx_ + rr, cy_ + rr)
                x0, y0, x1, y1 = patch_box; pt = img[y0:y1, x0:x1]
                pt = np.concatenate([pt, pt[:, ::-1]], 1); pt = np.concatenate([pt, pt[::-1]], 0)
                ty = int(np.ceil(img.shape[0] / pt.shape[0])) + 1; tx = int(np.ceil(img.shape[1] / pt.shape[1])) + 1
                til = np.tile(pt, (ty, tx, 1))[:img.shape[0], :img.shape[1]]
                m = ndi.gaussian_filter(hm.astype(np.float32), 1.2)[..., None]
                return img * m + til * (1 - m)
            if proj_rule:      # hors des cheveux du dessin (fond, peau) : motif de cheveux du dessin
                A = self.A; mx = A.max(2); sat = (mx - A.min(2)) / np.maximum(mx, 1e-4); lum = A.mean(2)
                hm = eval(proj_rule) & ndi.binary_erosion(self.fg, iterations=3)
                hm = ndi.binary_opening(hm, iterations=1)
                src = tile_fill(src, hm)
            fsrc = src
            if REF:
                A = REF["img"]; mx = A.max(2); sat = (mx - A.min(2)) / np.maximum(mx, 1e-4); lum = A.mean(2)
                hm = eval(REF["r"].get("hair_rule", proj_rule or "lum > 0")) & ndi.binary_erosion(REF["fg"], iterations=2)
                hm = ndi.binary_opening(hm, iterations=1); fsrc = tile_fill(A, hm)
            def crop(x0, y0, x1, y1, img_=None, k=None):
                img_ = src if img_ is None else img_; k = k_ if k is None else k
                x0, y0 = max(0, x0), max(0, y0)
                im = Image.fromarray((np.clip(img_[y0:y1, x0:x1], 0, 1) * 255).astype(np.uint8)).resize(((x1 - x0) * k, (y1 - y0) * k), Image.LANCZOS)
                return im.filter(ImageFilter.UnsharpMask(radius=4, percent=120, threshold=1))
            bx0, by0 = max(0, bx0), max(0, by0)
            fa, ba = crop(bx0, by0, bx1, by1, fsrc, kf), crop(cx0, cy0, cx1, cy1)
            if REF:      # teinte des cheveux de la vue de dos ramenée sur celle de la référence (même chevelure)
                A_ = REF["img"]; mx_ = A_.max(2); sat = (mx_ - A_.min(2)) / np.maximum(mx_, 1e-4); lum = A_.mean(2)
                hmR = eval(REF["r"].get("hair_rule", proj_rule or "lum > 0")) & ndi.binary_erosion(REF["fg"], iterations=2)
                A2 = self.A; mx_ = A2.max(2); sat = (mx_ - A2.min(2)) / np.maximum(mx_, 1e-4); lum = A2.mean(2)
                hmB = (eval(proj_rule) if proj_rule else np.ones(lum.shape, bool)) & ndi.binary_erosion(self.fg, iterations=3); hmB[:, :int(self.BX - 120)] = False
                if hmR.sum() > 50 and hmB.sum() > 50:
                    g_ = np.median(A_[hmR], 0) / np.maximum(np.median(A2[hmB], 0), 1e-3)
                    ba = Image.fromarray(np.clip(np.asarray(ba).astype(np.float32) * g_, 0, 255).astype(np.uint8)); print("  cheveux : teinte du dos x", np.round(g_, 2))
            ta = ba.resize((ba.width, ba.height))      # dessus du crâne : la vue de dos (touffes) posée à plat, vue d'en haut
            TW_ = fa.width + ba.width + ta.width + 16; TH_ = max(fa.height, ba.height); tex = Image.new("RGB", (TW_, TH_)); tex.paste(fa, (0, 0)); tex.paste(ba, (fa.width + 8, 0)); tex.paste(ta, (fa.width + ba.width + 16, 0))
            arr = np.asarray(tex).astype(np.float32) / 255 * hair_gain
            save(arr, self.out + "/" + mat + ".png")
            lum = arr.mean(2); hp = ndi.gaussian_filter(lum, 1.0) - ndi.gaussian_filter(lum, 8); gy, gx = np.gradient(hp * 8)
            nm = np.stack([-gx, gy, np.ones_like(hp)], -1); nm /= np.linalg.norm(nm, axis=-1, keepdims=True); save(nm * 0.5 + 0.5, self.out + "/" + mat + "_n.png")
            tn_ = Nn[T].mean(1)
            if getattr(self, "pose_R", None) is not None: tn_ = (self.pose_R.T @ tn_.T).T      # orientation dans la tête remise droite
            useb = tn_[:, 2] < 0.05; uset = (tn_[:, 1] > 0.88) & (tn_[:, 2] > -0.25)
            uf = np.stack([(fxp - bx0) * kf / TW_, 1 - (fyp - by0) * kf / TH_], 1); ub = np.stack([((bxp - cx0) * k_ + fa.width + 8) / TW_, 1 - (byp - cy0) * k_ / TH_], 1)
            # dessus : X → colonnes de la vue de dos (inversées), Z → hauteur dans la vue de dos (avant du crâne = haut de la touffe)
            zt = (Q[:, 2] - Q[:, 2].min()) / max(1e-6, np.ptp(Q[:, 2])); xt = (Q[:, 0] - Q[:, 0].min()) / max(1e-6, np.ptp(Q[:, 0]))
            txp = cx0 + (0.18 + 0.64 * (1 - xt)) * (cx1 - cx0); typ = cy0 + (0.22 + 0.5 * (1 - zt)) * (cy1 - cy0)
            ut = np.stack([((txp - cx0) * k_ + fa.width + ba.width + 16) / TW_, 1 - (typ - cy0) * k_ / TH_], 1)
            uses = (np.abs(tn_[:, 0]) > 0.68) & ~uset      # côtés : touffes de la vue de dos, posées selon (profondeur, hauteur)
            zs_ = (Q[:, 2] - Q[:, 2].min()) / max(1e-6, np.ptp(Q[:, 2])); sxp = cx0 + (0.15 + 0.7 * zs_) * (cx1 - cx0)
            us = np.stack([((sxp - cx0) * k_ + fa.width + 8) / TW_, 1 - (byp - cy0) * k_ / TH_], 1)
            UV = np.where(useb[:, None, None], ub[T], uf[T]); UV = np.where(uses[:, None, None], us[T], UV); UV = np.where(uset[:, None, None], ut[T], UV).astype(np.float32)
        elif isinstance(mat_uv, str) and mat_uv == "box":      # projection par face dominante : pas d'étirement au sommet du crâne
            tn = np.abs(Nn[T].mean(1)); ax = tn.argmax(1); L_ = 0.09
            pairs = {0: (2, 1), 1: (0, 2), 2: (0, 1)}
            UV = np.zeros((len(T), 3, 2), np.float32)
            for a_, (i_, j_) in pairs.items():
                m_ = ax == a_; UV[m_, :, 0] = P[T[m_]][..., i_] / L_; UV[m_, :, 1] = P[T[m_]][..., j_] / L_
        elif mat_uv is not None: UV = np.broadcast_to(np.array(mat_uv, np.float32), UV.shape).copy()
        self.add_piece("cheveux_coque", P, T, UV, w, mat)
        return P, Nn, edge
    # ---------- mains MakeHuman (doigts), placées aux poignets du dessin
    def make_hands(self, curls, tiles=None, hs=None, mince=(1.0, 1.0)):
        """mince = (largeur, épaisseur) : main plus fine que celle de MakeHuman, à longueur égale."""
        h = self.c["hands"]; MV, G, Jm = load_mh(self.c["head"]["targets"]); faces = G["body"]
        def rot_about(p, o, ax, ang):
            v = p - o; ax = ax / np.linalg.norm(ax); ang = np.broadcast_to(np.asarray(ang, float), (len(p),)); c = np.cos(ang)[:, None]; s = np.sin(ang)[:, None]
            return o + v * c + np.cross(ax, v) * s + ax * (v @ ax)[:, None] * (1 - c)
        def seg_d(p, q0, q1): ab = q1 - q0; t = np.clip(((p - q0) @ ab) / (ab @ ab), 0, 1); return np.linalg.norm(p - (q0 + t[:, None] * ab), axis=1)
        for side, bone, (wx, wy), tip_x in (("r", "RightHand", h["wrist_r"], h["tip_r"]), ("l", "LeftHand", h["wrist_l"], h["tip_l"])):
            pre = side + "-"; wrist = Jm[pre + "hand"]; d = wrist - Jm[pre + "elbow"]; d /= np.linalg.norm(d)
            used = np.zeros(len(MV), bool); used[[i for f in faces for i in f]] = True
            sel = used & (((MV - wrist) @ d) > -0.03) & ((MV[:, 0] < 0) if side == "r" else (MV[:, 0] > 0)) & (np.linalg.norm(MV - wrist, axis=1) < 0.27)
            corps = getattr(self, "corps", None); corps = corps if corps is not None and "mh_VX" in corps else None
            if corps is not None:      # corps MakeHuman : la main est la suite du même maillage. Elle garde ce que le corps a retiré, plus un rang de recouvrement
                ote = corps["mh_ote"]; fsel = [f for f in faces if all(sel[i] for i in f)]
                vc = {i for f in fsel if any(ote[i] for i in f) for i in f}
                sel = np.zeros(len(MV), bool); sel[[i for f in fsel if any(i in vc for i in f) for i in f]] = True
            idx = np.where(sel)[0]; remap = -np.ones(len(MV), int); remap[idx] = np.arange(len(idx)); pts = MV[idx].copy(); p0 = pts.copy()
            fs = [[int(remap[i]) for i in f] for f in faces if all(sel[i] for i in f)]
            fj = {f: [Jm[pre + "finger-%d-%d" % (f, j)].copy() for j in (1, 2, 3, 4)] for f in range(1, 6)}
            a = fj[3][0] - wrist; a /= np.linalg.norm(a); k = fj[2][0] - fj[5][0]; k -= a * (k @ a); k /= np.linalg.norm(k); n = np.cross(k, a) if side == "r" else np.cross(a, k)
            own = np.stack([np.min([seg_d(p0, fj[f][j], fj[f][j + 1]) for j in range(3)], axis=0) for f in range(1, 6)], 1).argmin(1) + 1
            mcp = np.mean([fj[f][0] for f in (2, 3, 4, 5)], 0); ch = mcp - 0.022 * a + 0.036 * n
            dist = np.full(len(pts), 9.0); plies = {f: [x.copy() for x in fj[f]] for f in fj}
            for f, angs in (curls[side] if side in curls else curls).items():      # curls peut être donné par main : {"r": {...}, "l": {...}}
                q = [x.copy() for x in fj[f]]; nf = n if f > 1 else (ch - q[1]) / np.linalg.norm(ch - q[1])
                wj = [sstep((((p0 - q[j]) @ ((q[j + 1] - q[j]) / np.linalg.norm(q[j + 1] - q[j]))) + 0.006) / 0.012) * (own == f) for j in range(3)]
                for j in (2, 1, 0):
                    dj = q[j + 1] - q[j]; dj /= np.linalg.norm(dj); nper = nf - dj * (nf @ dj); nper /= np.linalg.norm(nper); ax = np.cross(dj, nper); th = math.radians(angs[j])
                    pts = rot_about(pts, q[j], ax, th * wj[j])
                    for jj in range(j + 1, 4): q[jj] = rot_about(q[jj][None], q[j], ax, th)[0]
                plies[f] = q
            tipd = np.min([np.linalg.norm(p0 - fj[f][3], axis=1) for f in range(1, 6)], axis=0)
            L_mh = np.linalg.norm(fj[3][3] - wrist) + 0.012; L_d = abs(tip_x - wx) * self.S; s = hs or (L_d / L_mh)
            at = np.array([-1.0, 0, 0]) if side == "r" else np.array([1.0, 0, 0]); R = np.stack([at, [0, 0, 1.0], [0, -1.0, 0]], 1) @ np.stack([a, k * mince[0], n * mince[1]], 1).T
            wt = np.array([self.X(wx), self.Y(wy), -self.Jy[bone]]); out = wt + s * (pts - wrist) @ R.T; dec = np.zeros(3)
            if tiles and "tip" in tiles: uvv = np.where((tipd < 0.022)[:, None], np.array(self.tile_uv[tiles["tip"]]), np.array(self.tile_uv[tiles["main"]]))
            else: uvv = np.tile(self.tile_uv[(tiles or {}).get("main", "peau")], (len(out), 1))
            F = np.array([f + [-1] * (4 - len(f)) for f in fs]); UVc = uvv[np.where(F >= 0, F, 0)]
            Wm = self.wone(len(out), bone)
            if corps is not None:      # raccord : au poignet la main prend la place exacte du corps (même sommet MakeHuman), puis redevient elle-même sur 5 cm
                Bp = corps["mh_VX"][idx]; coupe = corps["mh_ote"][idx]; rang = ~coupe
                dec = Bp[rang].mean(0) - out[rang].mean(0); out = out + dec; c0 = Bp[rang].mean(0); tt = (out - c0) @ at
                b = np.where(coupe, 1 - sstep((tt - tt[rang].max()) / 0.05), 1.0)[:, None]; out = b * Bp + (1 - b) * out
                rad = (out - c0) - np.outer((out - c0) @ at, at); out[rang] -= 0.0012 * rad[rang] / np.maximum(np.linalg.norm(rad[rang], axis=1, keepdims=True), 1e-6)      # le rang de recouvrement passe juste sous la peau du bras
                Wb = corps["mh_W"][idx]; Wm = np.where(Wb.sum(1, keepdims=True) > 0.5, b * Wb + (1 - b) * Wm, Wm)
            self.add_piece("main_" + side, out, F, UVc, Wm, "atlas", smooth=True)
            # articulations des doigts repliés, là où la main est posée (bras en croix) : sert à placer ce que la main tient (épée du Fantassin)
            self.mains = getattr(self, "mains", {}); self.mains[side] = dict(os=bone, doigts=np.array([[wt + dec + s * (x - wrist) @ R.T for x in plies[f]] for f in range(1, 6)]), poignet=wt + dec)
            print("  main", side, "échelle", round(float(s), 3))
    def collar(self, y_bot, y_top, r_bot, r_top, open_deg, color, piping=None, thick=0.006, name="col", zoff=0.0, flare=0.0, K=72, R=14, noise=0.07, proj=False, edge_piping=False, back_rise=0.0):
        """Col montant : anneau elliptique autour du cou, ouvert devant (V), épaisseur réelle, liseré en haut."""
        cz = -self.Jy["Neck"] + zoff; cx = self.rig["bones"]["Neck"]["head"][0] * 0
        ys = np.linspace(self.Y(y_bot), self.Y(y_top), R); t = np.linspace(0, 1, R)
        ob, ot = np.radians(open_deg[0]), np.radians(open_deg[1])
        V = []; UV = []
        for i in range(R):
            o_ = ob + (ot - ob) * t[i] ** 1.5; rx = r_bot[0] + (r_top[0] - r_bot[0]) * t[i] + flare * t[i] ** 2; rz = r_bot[1] + (r_top[1] - r_bot[1]) * t[i] + flare * t[i] ** 2
            a = np.linspace(o_, 2 * np.pi - o_, K)        # angle 0 = devant
            for k in range(K): V.append([cx + rx * np.sin(a[k]), ys[i] + back_rise * t[i] * (0.5 - 0.5 * np.cos(a[k])) ** 2, cz + rz * np.cos(a[k])]); UV.append([k / (K - 1), t[i]])
        V = np.array(V); UV = np.array(UV, np.float32); n = len(V)
        C = np.stack([np.full(R, cx), ys, np.full(R, cz)], 1); Nn = V - np.repeat(C, K, 0); Nn[:, 1] = 0; Nn /= np.linalg.norm(Nn, axis=1, keepdims=True)
        Vi = V - Nn * thick
        idx = lambda i, k: i * K + k
        F = [[idx(i, k), idx(i + 1, k), idx(i + 1, k + 1), idx(i, k + 1)] for i in range(R - 1) for k in range(K - 1)]
        F = np.array(F); Fi = F[:, ::-1] + n
        rim = [[idx(R - 1, k), idx(R - 1, k) + n, idx(R - 1, k + 1) + n, idx(R - 1, k + 1)] for k in range(K - 1)]
        sides = [[idx(i, 0), idx(i, 0) + n, idx(i + 1, 0) + n, idx(i + 1, 0)] for i in range(R - 1)] + [[idx(i + 1, K - 1), idx(i + 1, K - 1) + n, idx(i, K - 1) + n, idx(i, K - 1)] for i in range(R - 1)]
        VV = np.concatenate([V, Vi]); UU = np.concatenate([UV, UV * [1, 0.98]]); F = np.concatenate([F, Fi, np.array(rim), np.array(sides)])
        w = np.zeros((len(VV), len(self.B)), np.float32); tt = np.concatenate([t.repeat(K), t.repeat(K)])
        w[:, self.B.index("Neck")] = 0.25 + 0.6 * tt; w[:, self.B.index("Spine2")] = 0.75 - 0.6 * tt
        # texture : drap bleu nuancé + liseré
        T = 512; rng = np.random.default_rng(11); c = np.array(color, np.float32)
        g = ndi.gaussian_filter(rng.standard_normal((T, T)).astype(np.float32), (2, 14), mode="wrap"); g /= g.std()
        img = c * (1 + noise * g)[..., None]; vv = 1 - np.linspace(0, 1, T)[:, None, None]
        img = img * (0.75 + 0.25 * vv)
        if piping is not None:
            pm = sstep((vv - 0.90) / 0.02) * sstep((0.985 - vv) / 0.01)
            if edge_piping:      # liseré aussi le long des bords de l'ouverture (devant)
                uu_ = np.linspace(0, 1, T)[None, :, None]; pe = np.maximum(sstep((0.035 - uu_) / 0.01) * sstep((uu_ - 0.008) / 0.006), sstep((uu_ - 0.965) / 0.01) * sstep((0.992 - uu_) / 0.006)); pm = np.maximum(pm, pe)
            img = img * (1 - pm) + np.array(piping, np.float32) * pm
        if proj and self.BR is not None:      # texture lue sur la référence HD (devant) et la planche (dos)
            Vg = V.reshape(R, K, 3); uu, vv_ = np.meshgrid(np.linspace(0, K - 1, T), np.linspace(R - 1, 0, T))
            Pt = np.stack([ndi.map_coordinates(Vg[..., c], [vv_, uu], order=1) for c in range(3)], -1)
            Ct = np.stack([np.full_like(Pt[..., 0], cx), Pt[..., 1], np.full_like(Pt[..., 0], cz)], -1); Nt = Pt - Ct; Nt[..., 1] = 0; Nt /= np.linalg.norm(Nt, axis=-1, keepdims=True) + 1e-9
            fx, fy = self.front_px(Pt[..., 0], Pt[..., 1]); bx, by = self.back_px(Pt[..., 0], Pt[..., 1])
            wf = np.maximum(Nt[..., 2], 0) ** 1.5 + 0.03; wb = np.maximum(-Nt[..., 2], 0) ** 1.5 + 0.03
            img = (wf[..., None] * self.front_tex(fx, fy) + wb[..., None] * samp(self.Ac, bx, by)) / (wf + wb)[..., None] * self.c.get("collar_gain", 1.0)
        save(img[:, :, :], self.out + "/" + name + ".png")
        self.add_piece(name, VV, F, UU[F], w, name, smooth=True)
    def write_manifest(self, extra=None):
        extra = dict(extra or {}); mats = extra.pop("materials", {})
        mats.setdefault("atlas", dict(albedo="atlas.png", emission="atlas_emission.png", normal="atlas_n.png", normal_strength=0.8, rough=0.78, spec=0.25))
        if self.c["head"].get("face"):
            mats.setdefault("tete", dict(albedo="tete.png", rough=0.52, spec=0.35, sss=0.12))
            mats.setdefault("oeil", dict(albedo="oeil.png", rough=0.04, spec=0.7))
        if os.path.exists(self.out + "/cheveux.png"): mats.setdefault("cheveux", dict(albedo="cheveux.png", normal="cheveux_n.png", normal_strength=0.8, rough=0.42, spec=0.45))
        if self.os_deplaces: extra.setdefault("os_deplaces", self.os_deplaces)
        if getattr(self, "liaison", None): extra.setdefault("liaison", self.liaison)      # bras en croix -> pose de liaison, par os (corps_mh)
        man = dict(rig=self.rig["rig_name"], mesh=self.c["mesh"], bones=self.B, pieces=self.pieces, materials=mats, frame=dict(AX=float(self.AX), FEET=float(self.FEET), S=float(self.S), BX=float(self.BX), DY=float(self.DY), image=self.c["image"],
                   ref=(dict(path=self.REF["r"]["path"], s=self.REF["s"], ct=list(map(float, self.REF["ct"])), cs=list(map(float, self.REF["cs"]))) if getattr(self, "REF", None) else None)), **extra)
        json.dump(man, open(self.out + "/pieces.json", "w"), indent=1)
