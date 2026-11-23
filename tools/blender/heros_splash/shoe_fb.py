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
        top = np.interp(us, [0, 0.08, 0.22, 0.34, 0.46, 0.62, 0.8, 0.93, 1.0], [Hc * 0.80, Hc * 0.90, Hc * 0.86, Hc * 1.02, Hc * 0.84, 0.094, 0.078, 0.062, 0.040])
    # arrondi des bouts (talon et pointe) vu de dessus et de côté
    endk = np.sqrt(np.clip(1 - np.abs(2 * us - 1) ** 7, 0, 1))
    secs = []; ssecs = []
    sole_w = P.get("sole_w", 1.07)
    for i, u in enumerate(us):
        e = max(endk[i], 0.05); so_ = sole * (1 + P.get("drop", 0.0) * (1 - sstep(u / 0.75)))
        y0 = ybot[i] + so_ * 0.8; y1 = ybot[i] + max(top[i] * (0.35 + 0.65 * e), so_ + 0.01)
        secs.append((ax, y0, y1, hw[i] * e ** 0.6, zs[i], 2.4 if style == "pointed" else 3.2, {"boot": 3.2, "pointed": 1.9}.get(style, 2.6), 0.06))
        ssecs.append((ax, ybot[i], ybot[i] + so_, hw[i] * sole_w * e ** 0.35, zs[i] + (0.006 if u > 0.5 else -0.004) * (abs(2 * u - 1) ** 4), 6.0, 6.0, 0.0))
    Vu, Fu, UTu = _loft(secs, M); Vs, Fs, UTs = _loft(ssecs, M)
    garde = None
    if P.get("garde"):      # garde de cheville évasée (soleret) : cloche qui descend de la jambière sur le cou-de-pied
        r0, r1, y0_, y1_ = P["garde"]; K = 20; rings = []
        for k_ in np.linspace(0, 1, 5):
            r_ = r0 + (r1 - r0) * k_ ** 1.6; y_ = y0_ + (y1_ - y0_) * k_
            rings.append([(ax + r_ * math.cos(th), y_ - 0.012 * k_ * max(0.0, math.sin(th)), az + 0.006 * k_ + r_ * 1.12 * math.sin(th)) for th in np.linspace(0, 2 * np.pi, K, endpoint=False)])
        garde = (np.array(rings).reshape(-1, 3), np.array([[i * K + k, i * K + (k + 1) % K, (i + 1) * K + (k + 1) % K, (i + 1) * K + k] for i in range(4) for k in range(K)]))
    if P.get("pitch") or P.get("yaw"):      # pied qui pend, pointe vers le sol (personnage qui flotte) et légèrement ouvert
        a_ = math.radians(P.get("pitch", 0.0)); b_ = math.radians(P.get("yaw", 0.0)) * sg; piv = P.get("pivot", 0.11)
        def tourne(V_):
            dy = V_[:, 1] - piv; dz = V_[:, 2] - az; dx = V_[:, 0] - ax
            y_ = piv + dy * math.cos(a_) - dz * math.sin(a_); z_ = dy * math.sin(a_) + dz * math.cos(a_)
            return np.stack([ax + dx * math.cos(b_) + z_ * math.sin(b_), y_, az - dx * math.sin(b_) + z_ * math.cos(b_)], 1)
        Vu = tourne(Vu); Vs = tourne(Vs); bas = min(Vu[:, 1].min(), Vs[:, 1].min())
        if bas < 0.003: Vu[:, 1] += 0.003 - bas; Vs[:, 1] += 0.003 - bas; print("  chaussure %s : relevée de %.1f cm pour ne pas entrer dans le sol" % (side, 100 * (0.003 - bas)))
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
    if garde is not None:
        Vg, Fg = garde; Ug = np.tile(np.array([0.55, 1 - 0.02], np.float32), (len(Fg), 4, 1))
        h.add_piece(nm_u + "_garde", Vg, Fg[:, ::-1], Ug, h.wone(len(Vg), bone), name + "_dessus", smooth=True); out.append(nm_u + "_garde")
    if P.get("cheville"):      # col chaussette : du bord de l'ouverture à la cheville. Sans lui la jambe flotte dans une ouverture deux fois plus large qu'elle
        ra = P["cheville"]; K = 20; rings = []; i0 = int(np.argmin(np.abs(us - 0.20))); zc = az - 0.004
        for y_, k_ in ((sole + Hc * 0.55, 1.0), (sole + Hc * 0.80, 0.82), (sole + Hc * 0.98, 0.45), (sole + Hc + 0.03, 0.0), (sole + Hc + 0.07, 0.0)):
            rx = ra + (hw[i0] * 0.92 - ra) * k_; rz = ra * 1.15 + (0.062 - ra * 1.15) * k_
            rings.append([(ax + rx * math.cos(th), y_, zc + 0.012 * k_ + rz * math.sin(th)) for th in np.linspace(0, 2 * np.pi, K, endpoint=False)])
        Vc = np.array(rings).reshape(-1, 3); Fc = np.array([[i * K + k, i * K + (k + 1) % K, (i + 1) * K + (k + 1) % K, (i + 1) * K + k] for i in range(len(rings) - 1) for k in range(K)])
        Uc = np.tile(np.array([0.22, 1 - 0.25], np.float32), (len(Fc), 4, 1))      # zone noire du col sur la texture de l'empeigne
        h.add_piece(nm_u + "_col", Vc, Fc[:, ::-1], Uc, h.wone(len(Vc), bone), name + "_dessus", smooth=True); out.append(nm_u + "_col")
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
        # d'après la planche des baskets : maille noire sous des empiècements crème, deux virgules jaune-vert, contrefort translucide
        w1 = (u > 0.30) & (u < 0.64) & (up > 0.06) & (up < 0.64)                       # maille du flanc
        w2 = (u > 0.60) & (u < 0.86) & (up > 0.34)                                     # maille du dessus de l'avant-pied
        gorge = (up > 0.80) & (u > 0.30) & (u < 0.74)                                  # sous les lacets
        col_ = (up > 0.66) & (u < 0.30)                                                # col chaussette
        zone(w1 | w2 | gorge | col_, black * 1.5, knit)
        zone((up > 0.62) & (up < 0.80) & (u > 0.33) & (u < 0.76), cream)               # garants (bandes des œillets)
        zone((u > 0.56) & (u < 0.86) & (up < 0.34 - 0.5 * (u - 0.56)) & (up > -0.2), cream)      # pare-pierres
        zone((u > 0.84), cream * 1.02)                                                 # bout
        # virgules jaune-vert : l'une descend du talon vers la semelle, l'autre remonte de la semelle aux garants
        cA = 0.46 - 0.95 * np.clip(u - 0.16, 0, 1) ** 1.25; zone((u > 0.16) & (u < 0.60) & (np.abs(up - cA) < 0.085 * (1 - 0.5 * sstep((u - 0.4) / 0.2))), lime * (1 + 0.04 * n1[..., None]))
        cB = 0.04 + 3.6 * (u - 0.50); zone((u > 0.50) & (u < 0.665) & (np.abs(up - cB) < 0.16) & (up < 0.64) & (up > 0.02), lime * (1 + 0.04 * n1[..., None]))
        # contrefort translucide (facettes) au talon, tirant crème en haut
        fac = 0.80 + 0.2 * np.abs(np.sin(u * 70 + 3 * np.sin(t * 25)) * np.cos(t * 31))
        zone((u < 0.17) & (up < 0.56) & (up > -0.3), heel * fac[..., None])
        zone((u < 0.12) & (up > 0.50) & (up < 0.72), cream)
        # languette crème bordée de noir, lacets crème sur la maille
        zone((up > 0.84) & (u > 0.24) & (u < 0.40), cream * 0.97)
        zone((up > 0.80) & (u > 0.42) & (u < 0.74) & (np.sin(u * 2 * np.pi * 15) > 0.25), cream * 0.95)
        # coutures : bords des empiècements assombris
        e_ = np.zeros(u.shape, bool)
        for m in (w1, w2, gorge, (u > 0.84), (u < 0.17) & (up < 0.56) & (up > -0.3), (up > 0.62) & (up < 0.80) & (u > 0.33) & (u < 0.76)):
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
        groove = np.abs(np.sin(t * 2 * np.pi * 6 + 0.6 * np.sin(u * 8))) < 0.05
        img = np.where((groove & (u < 0.85))[..., None], img * 0.86, img)
        # soleret : lames en chevron sur le cou-de-pied (pointe vers l'avant sur le dessus), arête centrale claire, col ourlé
        for u0 in (0.34, 0.50, 0.66, 0.80):
            ligne = u0 + 0.13 * np.clip(up, -0.2, 1.0); d_ = u - ligne
            img = np.where(((d_ > 0) & (d_ < 0.012) & (up > -0.3))[..., None], img * 0.50, img)           # ombre sous la lame
            img = np.where(((d_ < 0) & (d_ > -0.02) & (up > -0.3))[..., None], img * 1.10, img)          # bord éclairé de la lame
        img = np.where(((up > 0.93) & (u > 0.36))[..., None], img * 1.12, img)
        img = np.where(((np.abs(up - 0.80) < 0.03) & (u < 0.30))[..., None], img * 0.62, img)
        img = img * (0.86 + 0.14 * sstep((up + 0.2) / 0.8))[..., None]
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
        img = np.where(((u < 0.14) & (up > -0.3) & (up < 0.02))[..., None], lime * 0.95, img)      # bas du talon jaune-vert (vue de dos de la planche)
        img = np.where(((np.abs(up - 0.42) < 0.025) & (u > 0.2) & (u < 0.9))[..., None], mid * 0.82, img)      # second étage de la semelle
        img = np.where(pl[..., None], np.array([0.62, 0.38, 1.0]), img)      # bulle violette du talon
    elif style == "boot":
        img[:] = np.array([0.13, 0.11, 0.10]) * (1 + 0.06 * n1[..., None])
        img = np.where((np.abs(up) < 0.05)[..., None], img * 1.6, img)
        tread = (up < -0.6) & (np.sin(u * 2 * np.pi * 22) > 0.3); img = np.where(tread[..., None], img * 0.55, img)
    else:
        img[:] = np.array([0.55, 0.48, 0.38]) * (1 + 0.04 * n1[..., None])
    return img
