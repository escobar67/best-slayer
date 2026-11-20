"""Chaussures modélisées (baskets, bottes, bottines pointues) : semelle plate et épaisse, empeigne fermée, texture peinte par zones.
Repère interne des héros : X droite, Y haut, Z avant. Une chaussure = deux pièces (empeigne + semelle), poids 100 % sur l'os du pied."""
import math, numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as ndi


def sstep(x):
    x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)


def se(c, n):
    return np.sign(c) * np.abs(c) ** (2.0 / n)


def _loft(sections, M, cap_ends=True):
    """sections : liste de (centre_x, y_bas, y_haut, demi_largeur, z, n_cotes, n_dessus, gonfle) -> sommets, faces quad, (u, t)."""
    N = len(sections); V = []; UT = []
    t = np.linspace(0, 2 * np.pi, M, endpoint=False)
    for i, (cx, y0, y1, hw, z, nsd, ntp, bulge) in enumerate(sections):
        c, s = np.cos(t), np.sin(t)
        x = cx + hw * se(c, nsd) * (1 + bulge * np.clip(s, 0, 1) * (1 - np.abs(c)))
        yy = np.where(s >= 0, y0 + (y1 - y0) * (0.5 + 0.5 * se(s, ntp)), y0 + (y1 - y0) * (0.5 + 0.5 * se(s, 10)))
        for k in range(M): V.append((x[k], yy[k], z)); UT.append((i / (N - 1), t[k] / (2 * np.pi)))
    V = np.array(V); UT = np.array(UT)
    idx = lambda i, k: i * M + (k % M)
    F = [[idx(i, k), idx(i, k + 1), idx(i + 1, k + 1), idx(i + 1, k)] for i in range(N - 1) for k in range(M)]
    if cap_ends:
        for i_, rev in ((0, True), (N - 1, False)):
            c_ = len(V); V = np.vstack([V, V[i_ * M:(i_ + 1) * M].mean(0)]); UT = np.vstack([UT, [i_ / (N - 1), 0.25]])
            for k in range(M):
                f = [idx(i_, k), idx(i_, k + 1), c_, -1]
                F.append([f[1], f[0], f[2], -1] if rev else f)
    return V, np.array(F), UT


def _footprint(u, style):
    """demi-largeur relative (0..1) le long du pied, talon (u=0) -> pointe (u=1)."""
    if style == "pointed":
        w = np.interp(u, [0, 0.08, 0.25, 0.55, 0.72, 0.88, 1.0], [0.55, 0.80, 0.82, 1.0, 0.92, 0.55, 0.06])
    elif style == "boot":
        w = np.interp(u, [0, 0.07, 0.25, 0.6, 0.78, 0.93, 1.0], [0.62, 0.86, 0.86, 1.0, 1.0, 0.86, 0.45])
    else:
        w = np.interp(u, [0, 0.07, 0.25, 0.6, 0.78, 0.93, 1.0], [0.55, 0.82, 0.80, 1.0, 0.98, 0.80, 0.35])
    return w


def build(h, side, bone, ankle, style, P, name="chaussure"):
    """ankle : (x, z) du centre de la cheville (repère interne) ; P : dimensions (mètres).
    Renvoie la liste des pièces ajoutées."""
    ax, az = ankle; sg = -1.0 if side == "r" else 1.0      # côté extérieur : -x pour le pied droit
    L = P["len"]; back = P.get("heel_back", 0.055); W = P["width"]; sole = P["sole"]; Hc = P["collar"]; spring = P.get("spring", 0.012)
    N = 40; M = 32; us = np.linspace(0, 1, N)
    zs = az - back + L * us
    hw = 0.5 * W * _footprint(us, style)
    # profil latéral : bas de semelle (pointe relevée), dessus de l'empeigne
    ybot = spring * sstep((us - 0.72) / 0.28) ** 1.6
    if style == "pointed":
        top = np.interp(us, [0, 0.12, 0.3, 0.5, 0.7, 0.88, 1.0], [Hc * 0.92, Hc, Hc, Hc * 0.62, 0.050, 0.030, 0.012])
        heel = P.get("heel", 0.0); ybot = ybot + heel * (1 - sstep((us - 0.18) / 0.35)) * 0.0
    elif style == "boot":
        top = np.interp(us, [0, 0.1, 0.32, 0.5, 0.68, 0.86, 1.0], [Hc * 0.95, Hc, Hc, Hc * 0.9, Hc * 0.6, 0.075, 0.045])
    else:      # basket : col rembourré bas, languette haute, bout arrondi
        top = np.interp(us, [0, 0.08, 0.22, 0.34, 0.46, 0.62, 0.8, 0.93, 1.0], [Hc * 0.80, Hc * 0.90, Hc * 0.86, Hc * 1.02, Hc * 0.82, 0.085, 0.066, 0.052, 0.034])
    # arrondi des bouts (talon et pointe) vu de dessus et de côté
    endk = np.sqrt(np.clip(1 - np.abs(2 * us - 1) ** 7, 0, 1))
    secs = []; ssecs = []
    sole_w = P.get("sole_w", 1.07)
    for i, u in enumerate(us):
        e = max(endk[i], 0.05); so_ = sole * (1 + P.get("drop", 0.0) * (1 - sstep(u / 0.75)))
        y0 = ybot[i] + so_ * 0.8; y1 = ybot[i] + max(top[i] * (0.35 + 0.65 * e), so_ + 0.01)
        secs.append((ax, y0, y1, hw[i] * e ** 0.6, zs[i], 3.2, 2.6 if style != "boot" else 3.2, 0.06))
        ssecs.append((ax, ybot[i], ybot[i] + so_, hw[i] * sole_w * e ** 0.35, zs[i] + (0.006 if u > 0.5 else -0.004) * (abs(2 * u - 1) ** 4), 6.0, 6.0, 0.0))
    Vu, Fu, UTu = _loft(secs, M); Vs, Fs, UTs = _loft(ssecs, M)
    # textures
    tex = P.get("tex", 512)
    up_img = paint_upper(style, tex, P, side); so_img = paint_sole(style, tex, P)
    nm_u = "%s_%s" % (name, side)
    Image.fromarray((np.clip(up_img, 0, 1) * 255).astype(np.uint8)).save(h.out + "/%s_dessus.png" % name)
    Image.fromarray((np.clip(so_img, 0, 1) * 255).astype(np.uint8)).save(h.out + "/%s_semelle.png" % name)
    def uvc(UT, F, outer_flip):
        u, t = UT[:, 0], UT[:, 1]
        if outer_flip: t = (0.5 - t) % 1.0      # même dessin à l'extérieur des deux pieds
        uv = np.stack([u, 1 - t], 1).astype(np.float32)
        # couture en t : faces qui enjambent 0/1
        F_ = np.where(F >= 0, F, 0); U = uv[F_]
        tt = U[..., 1]; span = tt.max(1) - tt.min(1); bad = span > 0.5
        U[bad, :, 1] = np.where(U[bad, :, 1] < 0.5, U[bad, :, 1] + 1.0, U[bad, :, 1])
        return U
    flip = side == "r"
    Uu = uvc(UTu, Fu, flip); Us = uvc(UTs, Fs, flip)
    out = []
    h.add_piece(nm_u, Vu, Fu, Uu, h.wone(len(Vu), bone), name + "_dessus", smooth=True); out.append(nm_u)
    h.add_piece(nm_u + "_semelle", Vs, Fs, Us, h.wone(len(Vs), bone), name + "_semelle", smooth=True); out.append(nm_u + "_semelle")
    return out


def _grid(T):
    v, u = np.mgrid[0:T, 0:T * 2].astype(np.float32)
    return u / (T * 2 - 1), v / (T - 1)      # u : talon -> pointe, t : tour (0 = côté extérieur, 0.25 = dessus, 0.5 = intérieur, 0.75 = dessous)


def _noise(shape, s, seed):
    rng = np.random.default_rng(seed); n = ndi.gaussian_filter(rng.standard_normal(shape).astype(np.float32), s, mode="wrap"); return n / (n.std() + 1e-6)


def paint_upper(style, T, P, side):
    u, t = _grid(T); img = np.zeros(u.shape + (3,), np.float32)
    # hauteur relative sur le côté : t=0 milieu côté extérieur ; dessus t=0.25 ; on mesure la distance au dessus
    up = 1 - np.minimum(np.abs(t - 0.25), 1 - np.abs(t - 0.25)) * 4      # 1 dessus, 0 milieu des côtés, <0 dessous
    outer = np.abs(t - 0.0) < 0.25; n1 = _noise(u.shape, 3, 1)
    if style == "sneaker":
        cream = np.array(P.get("cream", [0.78, 0.76, 0.70])); black = np.array([0.06, 0.06, 0.065]); lime = np.array(P.get("lime", [0.66, 0.72, 0.26]))
        grey = cream * np.array([0.86, 0.86, 0.88]); heel = np.array([0.62, 0.62, 0.70])
        img[:] = cream * (1 + 0.025 * n1[..., None] + 0.02 * _noise(u.shape, 10, 7)[..., None])
        knit = (0.75 + 0.25 * (np.sin(u * 2 * np.pi * 90) * np.sin(t * 2 * np.pi * 70) > 0))[..., None]
        def zone(m, col, tex=None):
            nonlocal img
            c_ = np.array(col, np.float32) * (tex if tex is not None else 1.0); img = np.where(m[..., None], c_, img)
        # fenêtres de maille noire (côtés) et dessus de l'avant-pied autour des lacets
        w1 = (u > 0.40) & (u < 0.60) & (up > 0.14 + 0.5 * (u - 0.40)) & (up < 0.62)
        w2 = (u > 0.64) & (u < 0.86) & (up > 0.02) & (up < 0.40 - 0.4 * (u - 0.64))
        vamp = (up > 0.80) & (u > 0.38) & (u < 0.84)
        col_ = (up > 0.86) & (u < 0.33)
        zone(w1 | w2 | vamp | col_, black * 1.5, knit)
        # empiècements gris clair (daim) : talon haut et bout
        zone((u > 0.86) & (up < 0.55) & (up > -0.2), grey)
        zone((u > 0.18) & (u < 0.34) & (up > 0.45) & (up < 0.86), grey)
        # virgule jaune-vert : du bas du talon vers le laçage, en courbe
        cv = -0.08 + 1.55 * (u - 0.16) - 0.9 * (u - 0.16) ** 2
        wv = 0.10 * (1 - sstep((u - 0.5) / 0.16)) + 0.03
        zone((u > 0.15) & (u < 0.66) & (np.abs(up - cv) < wv), lime * (1 + 0.04 * n1[..., None]))
        # contrefort translucide (facettes) au talon
        fac = 0.80 + 0.2 * np.abs(np.sin(u * 70 + 3 * np.sin(t * 25)) * np.cos(t * 31))
        zone((u < 0.16) & (up < 0.82) & (up > -0.3), heel * fac[..., None])
        # languette noire et lacets
        zone((up > 0.88) & (u > 0.30) & (u < 0.40), black * 1.3)
        lace = (up > 0.9) & (u > 0.42) & (u < 0.78) & (np.sin(u * 2 * np.pi * 16) > 0.5)
        zone(lace, black)
        # coutures : bords des empiècements assombris
        e_ = np.zeros(u.shape, bool)
        for m in (w1, w2, vamp, (u > 0.86) & (up < 0.55) & (up > -0.2), (u < 0.16) & (up < 0.82) & (up > -0.3)):
            e_ |= m ^ ndi.binary_erosion(m, iterations=2)
        img = np.where(e_[..., None], img * 0.55, img)
    elif style == "boot":
        ivory = np.array(P.get("ivory", [0.80, 0.74, 0.62])); dark = np.array([0.20, 0.18, 0.17])
        img[:] = ivory * (1 + 0.05 * n1[..., None] + 0.04 * _noise(u.shape, 12, 3)[..., None])
        # plaques : coutures foncées et rivets
        seam = (np.abs(u - 0.62) < 0.006) | (np.abs(u - 0.30) < 0.006) | ((np.abs(up - 0.15) < 0.012) & (u > 0.3))
        img = np.where(seam[..., None], img * 0.45, img)
        for uu in (0.34, 0.5, 0.66, 0.8):
            for tt in (0.05, 0.45):
                d = np.hypot((u - uu) * 2, (t - tt)); img = np.where((d < 0.012)[..., None], np.array([0.62, 0.52, 0.38]), img)
        # sangle de cheville
        img = np.where(((u > 0.18) & (u < 0.26) & (up > -0.2))[..., None], dark * 1.4, img)
        # salissures vers le bas
        img = img * (1 - 0.25 * sstep((-up + 0.1) / 0.6))[..., None]
    else:      # pointue : ivoire sculpté, rainures longitudinales
        ivory = np.array(P.get("ivory", [0.84, 0.77, 0.64]))
        img[:] = ivory * (1 + 0.04 * n1[..., None])
        groove = np.abs(np.sin(t * 2 * np.pi * 6 + 0.6 * np.sin(u * 8))) < 0.08
        img = np.where((groove & (u < 0.85))[..., None], img * 0.72, img)
        img = img * (0.88 + 0.12 * sstep((up + 0.2) / 0.8))[..., None]
    return img


def paint_sole(style, T, P):
    u, t = _grid(T); img = np.zeros(u.shape + (3,), np.float32)
    up = 1 - np.minimum(np.abs(t - 0.25), 1 - np.abs(t - 0.25)) * 4; n1 = _noise(u.shape, 2, 5)
    if style == "sneaker":
        mid = np.array(P.get("cream", [0.78, 0.76, 0.70])) * 1.06; out = np.array([0.13, 0.13, 0.14]); lime = np.array(P.get("lime", [0.66, 0.72, 0.26]))
        img[:] = mid * (1 + 0.02 * n1[..., None])
        # lignes moulées sur la tranche
        img = np.where((np.abs(up - 0.05) < 0.03)[..., None], mid * 0.8, img)
        img = np.where((up < -0.35)[..., None], out, img)      # semelle d'usure sombre en bas et dessous
        img = np.where(((u > 0.36) & (u < 0.62) & (up > -0.3) & (up < 0.3))[..., None], lime, img)      # cambrure jaune-vert
        pl = (u > 0.05) & (u < 0.2) & (np.abs(up - 0.1) < 0.1)
        img = np.where(pl[..., None], np.array([0.62, 0.38, 1.0]), img)      # bulle violette du talon
    elif style == "boot":
        img[:] = np.array([0.13, 0.11, 0.10]) * (1 + 0.06 * n1[..., None])
        img = np.where((np.abs(up) < 0.05)[..., None], img * 1.6, img)
        tread = (up < -0.6) & (np.sin(u * 2 * np.pi * 22) > 0.3); img = np.where(tread[..., None], img * 0.55, img)
    else:
        img[:] = np.array([0.55, 0.48, 0.38]) * (1 + 0.04 * n1[..., None])
    return img
