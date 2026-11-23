"""Plaques d'armure épaisses posées sur le corps : forme lue sur la planche (polygone ∩ couleur), bord net suivant
l'iso-contour (pas les facettes du maillage), profil arrondi, liseré, dessous et tranche fermés, texture et normal map
cuites depuis le dessin agrandi + grain de céramique."""
import numpy as np
from scipy import ndimage as ndi
from PIL import Image
from build_hero import poly_mask
def sstep(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)
class PlateKit:
    def __init__(self, h):
        self.h = h; self.items = []; self.tiles = []; self.cible = h.c.get("plaques_triangles", 30000)      # budget de triangles des plaques
    def mask_sd(self, polys, rule, back=False, close=2, smooth=2.2):
        h = self.h; A = h.A; r, g, b = A[..., 0], A[..., 1], A[..., 2]; mx = A.max(2); mn = A.min(2); sat = (mx - mn) / np.maximum(mx, 1e-4)
        col = eval(rule) if rule else np.ones(A.shape[:2], bool)
        P = [h.mirror_poly(p) for p in polys] if back else polys
        pm = np.zeros(A.shape[:2], bool)
        for p in P: pm |= poly_mask([tuple(map(float, q)) for q in p], A.shape[1], A.shape[0])
        m = col & pm & h.fg
        m = ndi.binary_closing(m, iterations=close); m = ndi.binary_fill_holes(m); m = ndi.binary_opening(m, iterations=1)
        lab, n = ndi.label(m)
        if n > 1:
            sz = ndi.sum(m, lab, range(1, n + 1)); m = np.isin(lab, 1 + np.where(sz >= 0.15 * sz.max())[0])
        m = ndi.gaussian_filter(m.astype(np.float32), smooth) > 0.5
        sd = ndi.distance_transform_edt(m) - ndi.distance_transform_edt(~m)
        return np.maximum(ndi.gaussian_filter(sd.astype(np.float32), 2.0) * h.S, -0.02)      # borné : un masque vide d'un côté ne doit pas écraser l'autre
    def plate(self, name, part, polys, rule="(mx>0.5)&(sat<0.3)&(r>=b-0.02)", gap=0.004, thick=0.012, bevel=0.012, rim=(0.003, 0.006, 0.0025),
              res=None, up=None, rows=None, back_polys=None, thick_back=0.004, close=2, smooth=1.5, os=None, incline=None):
        if np.ndim(polys[0][0]) == 0: polys = [polys]
        res = res or self.h.c.get("plaques_res", 2)      # finesse de la grille : 1 suffit pour des plaques rigides (pas d'allègement, ombrage propre)
        h = self.h; p = next(q for q in h.parts if q["name"] == part); P0 = p["P"]; R, K1 = P0.shape[:2]; K = K1 - 1
        sdf = self.mask_sd(polys, rule, close=close); sdb = self.mask_sd(back_polys if back_polys is not None else polys, rule, back=True, close=close)
        nr = (R - 1) * res + 1; nk = K * res + 1
        rr, kk = np.meshgrid(np.linspace(0, R - 1, nr), np.linspace(0, K, nk), indexing="ij")
        Pw = np.concatenate([P0[:, -4:-1], P0, P0[:, 1:4]], 1)      # anneau fermé : marge pour l'interpolation cubique
        P = np.stack([ndi.map_coordinates(Pw[..., c], [rr, kk + 3], order=3, mode="nearest") for c in range(3)], -1)
        if smooth:      # surface d'appui lissée : la plaque ne reprend pas les bosses du tissu
            P = np.stack([ndi.gaussian_filter1d(ndi.gaussian_filter1d(P[..., c], smooth * res, axis=0, mode="nearest"), smooth * res, axis=1, mode="wrap") for c in range(3)], -1)
        C = np.stack([np.interp(rr[:, 0], np.arange(R), p["C"][:, c]) for c in range(3)], -1)
        N = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); N /= np.linalg.norm(N, axis=2, keepdims=True) + 1e-9
        N *= np.sign((N * (P - C[:, None, :])).sum(2, keepdims=True) + 1e-9)
        fx, fy = h.front_px(P[..., 0], P[..., 1]); bx, by = h.back_px(P[..., 0], P[..., 1])
        wf = np.maximum(N[..., 2], 0) ** 1.5 + 0.02; wb = np.maximum(-N[..., 2], 0) ** 1.5 + 0.02
        sd = (wf * ndi.map_coordinates(sdf, [fy, fx], order=1, mode="nearest") + wb * ndi.map_coordinates(sdb, [by, bx], order=1, mode="nearest")) / (wf + wb)
        if up is not None: sd = np.minimum(sd, (N[..., 1] - up) * 0.05)
        if rows is not None: sd = np.where((rr >= rows[0]) & (rr <= rows[1]), sd, -1)
        inside = sd > 0
        keep = inside[:-1, :-1] | inside[1:, :-1] | inside[:-1, 1:] | inside[1:, 1:]
        if not keep.any(): print("  plaque", name, "vide | sd max", float(sd.max()), "| face avant", float((wf > wb).mean())); return
        # sommets extérieurs ramenés sur l'iso-contour
        Ps = P.copy(); sds = sd.copy(); used = np.zeros_like(inside); used[:-1, :-1] |= keep; used[1:, :-1] |= keep; used[:-1, 1:] |= keep; used[1:, 1:] |= keep
        for i, j in zip(*np.where(used & ~inside)):
            best = None
            for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                a, b_ = i + di, j + dj
                if 0 <= a < nr and 0 <= b_ < nk and sd[a, b_] > 0 and (best is None or sd[a, b_] > sd[best]): best = (a, b_)
            if best is None: continue
            t = sd[i, j] / (sd[i, j] - sd[best]); Ps[i, j] = P[i, j] + t * (P[best] - P[i, j]); sds[i, j] = 0
        x = np.clip(sds / bevel, 0, 1); prof = np.sqrt(1 - (1 - x) ** 2)
        rh, rd, rw = rim; d = gap + thick * prof + rh * np.exp(-((sds - rd) / rw) ** 2) * (sds > 0)
        top = Ps + N * d[..., None]; bot = Ps + N * (gap + np.minimum(thick_back, d - gap) * 0.0)[..., None]
        corps = getattr(h, "corps", None); Pd = Ps.copy()      # Pd : la plaque sur le dessin, pour cuire sa texture
        if corps is not None:      # corps MakeHuman : la plaque, tracée sur le gabarit du dessin, est ramenée sur le corps (os) et posée sur sa surface
            import corps_mh
            base = corps_mh.vers_os(h, Ps); dist, ii = corps["arbre"].query(base.reshape(-1, 3))
            s_ = ((corps["V"][ii] - base.reshape(-1, 3)) * N.reshape(-1, 3)).sum(1).reshape(nr, nk)
            s_ = np.where(used, np.clip(s_, -0.08, 0.08), np.nan); okp = ~np.isnan(s_)
            num = ndi.gaussian_filter(np.where(okp, s_, 0.0), 2.5 * res); den = ndi.gaussian_filter(okp.astype(float), 2.5 * res); s_ = num / np.maximum(den, 1e-6)
            mv = (base - Ps) + N * s_[..., None]; top = top + mv; bot = bot + mv; Ps = Ps + mv
            if incline:      # (os, degrés) : pièce d'épaule fixée au buste, penchée vers le bras comme sur les vues bras baissés du dessin
                import math
                piv = corps["J"][incline[0]]; a_ = math.radians(incline[1]) * (1.0 if piv[0] > 0 else -1.0); c_, s2 = math.cos(a_), math.sin(a_)
                Rz = np.array([[c_, s2, 0], [-s2, c_, 0], [0, 0, 1.0]])
                top = (top - piv) @ Rz.T + piv; bot = (bot - piv) @ Rz.T + piv; Ps = (Ps - piv) @ Rz.T + piv
        # maillage : dessus, dessous retourné, tranche
        vid = -np.ones((nr, nk), int); vid[used] = np.arange(used.sum()); n = used.sum()
        F = [[vid[i, j], vid[i, j + 1], vid[i + 1, j + 1], vid[i + 1, j]] for i, j in zip(*np.where(keep))]
        F = np.array(F); Fb = F[:, ::-1] + n
        from collections import Counter
        ec = Counter(); 
        for f in F:
            for a, b_ in zip(f, np.roll(f, -1)): ec[(min(a, b_), max(a, b_))] += 1
        walls = []
        for f in F:
            for a, b_ in zip(f, np.roll(f, -1)):
                if ec[(min(a, b_), max(a, b_))] == 1: walls.append([b_, a, a + n, b_ + n])
        V = np.concatenate([top[used], bot[used]]); F = np.concatenate([F, Fb, np.array(walls).reshape(-1, 4)])
        wr = h.chain_w(p["ctr"], p["bones"], p["end"]); W = wr[np.clip(np.round(rr[used]).astype(int), 0, R - 1)]; W = np.concatenate([W, W])
        if corps is not None:      # pièce dure : mêmes poids sur toute la plaque (elle ne se tord pas) ; par défaut l'os dominant du corps qu'elle couvre
            import corps_mh
            if os is None: wd = corps_mh.os_du_corps(h, Ps[used]); os = max(wd, key=wd.get)
            os = {os: 1.0} if isinstance(os, str) else os; tot = sum(os.values()); W = np.zeros_like(W)
            for b_, v_ in os.items(): W[:, h.B.index(b_)] = v_ / tot
            print("    suit", {k: round(v / tot, 2) for k, v in os.items()})
        self.items.append(dict(name=name, V=V, F=F, W=W, grid=(nr, nk), used=used, P=Pd, N=N, sd=sds, wf=wf, wb=wb, bevel=bevel))
        print("  plaque", name, "sur", part, "|", n, "sommets ×2")
    def bake(self, mat="plaques", grain=0.04, seed=7, tint=None):
        h = self.h; rng = np.random.default_rng(seed)
        # dessin agrandi ×4 (Lanczos) + accentuation : détail lisible sur la plaque
        H, W_ = h.A.shape[:2]; up = 4
        big = np.asarray(Image.fromarray((h.Ac * 255).astype(np.uint8)).resize((W_ * up, H * up), Image.LANCZOS)).astype(np.float32) / 255
        lum = big.mean(2); hp = lum - ndi.gaussian_filter(lum, 3 * up)
        if h.BR is not None: lR = h.BR["img"].mean(2); hpR = (lR - ndi.gaussian_filter(lR, 3 * h.BR["k"])) * 0.8
        AW = 2048; x = y = sh = 0; places = []
        for it in self.items:
            nr, nk = it["grid"]; th, tw = min(1024, nr * 3), min(1024, nk * 3)
            if x + tw > AW: x = 0; y += sh + 6; sh = 0
            places.append((x, y, tw, th)); x += tw + 6; sh = max(sh, th)
        AH = int(2 ** np.ceil(np.log2(y + sh))); alb = np.zeros((AH, AW, 3), np.float32) + 0.5; hgt = np.zeros((AH, AW), np.float32)
        Vall = []; Fall = []; UVall = []; Wall = []; off = 0
        for it, (tx, ty, tw, th) in zip(self.items, places):
            nr, nk = it["grid"]; rr, kk = np.meshgrid(np.linspace(0, nr - 1, th), np.linspace(0, nk - 1, tw), indexing="ij")
            Pt = np.stack([ndi.map_coordinates(it["P"][..., c], [rr, kk], order=1) for c in range(3)], -1)
            wf = ndi.map_coordinates(it["wf"], [rr, kk], order=1); wb = ndi.map_coordinates(it["wb"], [rr, kk], order=1); sdt = ndi.map_coordinates(it["sd"], [rr, kk], order=1)
            fx, fy = h.front_px(Pt[..., 0], Pt[..., 1]); bx, by = h.back_px(Pt[..., 0], Pt[..., 1])
            sm = lambda img, X, Y: np.stack([ndi.map_coordinates(img[..., c], [Y * up, X * up], order=1, mode="nearest") for c in range(3)], -1)
            if h.BR is not None:      # face : référence HD
                rx_, ry_ = h.BR["fn"](fx, fy); fcol = np.stack([ndi.map_coordinates(h.BR["img"][..., c], [ry_, rx_], order=1, mode="nearest") for c in range(3)], -1)
                fhp = ndi.map_coordinates(hpR, [ry_, rx_], order=1, mode="nearest")
            else: fcol = sm(big, fx, fy); fhp = ndi.map_coordinates(hp, [fy * up, fx * up], order=1, mode="nearest")
            col = (wf[..., None] * fcol + wb[..., None] * sm(big, bx, by)) / (wf + wb)[..., None]
            hp_ = (wf * fhp + wb * ndi.map_coordinates(hp, [by * up, bx * up], order=1, mode="nearest")) / (wf + wb)
            if tint is not None: col = col * 0.6 + np.array(tint) * 0.4 * (col.mean(2, keepdims=True) / max(1e-3, np.mean(tint)))
            g = ndi.gaussian_filter(rng.standard_normal((th, tw)).astype(np.float32), 1.0)
            col = col * (1 + grain * g)[..., None] * (0.80 + 0.20 * sstep(sdt / it["bevel"]))[..., None]
            alb[ty:ty + th, tx:tx + tw] = col; hgt[ty:ty + th, tx:tx + tw] = ndi.gaussian_filter(hp_, 1.2) * 2.5 + 0.15 * g * grain
            nu = it["used"]; ri, ki = np.where(nu)
            uv = np.stack([(tx + 0.5 + ki / max(1, nk - 1) * (tw - 1)) / AW, 1 - (ty + 0.5 + ri / max(1, nr - 1) * (th - 1)) / AH], -1)
            UV = np.concatenate([uv, uv]); F = it["F"]
            Vall.append(it["V"]); Fall.append(F + off); UVall.append(UV); Wall.append(it["W"]); off += len(it["V"])
        Image.fromarray((np.clip(alb, 0, 1) * 255).astype(np.uint8)).save(h.out + "/" + mat + ".png")
        gy, gx = np.gradient(ndi.gaussian_filter(hgt, 0.7)); nm = np.stack([-gx * 3, gy * 3, np.ones_like(hgt)], -1); nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
        Image.fromarray(((nm * 0.5 + 0.5) * 255).astype(np.uint8)).save(h.out + "/" + mat + "_n.png")
        V = np.concatenate(Vall); F = np.concatenate(Fall); UV = np.concatenate(UVall); W = np.concatenate(Wall)
        tri_ = sum(2 if f[3] >= 0 else 1 for f in F)
        h.add_piece(mat, V, F, UV[F], W, mat, smooth=True, recale=getattr(h, "corps", None) is None, extra=dict(alleger=round(min(1.0, self.cible / tri_), 3)) if tri_ > self.cible else None)
        return dict(albedo=mat + ".png", normal=mat + "_n.png", normal_strength=0.7, rough=0.40, spec=0.5)
