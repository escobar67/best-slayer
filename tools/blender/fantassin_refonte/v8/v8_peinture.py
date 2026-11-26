"""Tete v8 : texture peinte par script (aucune projection de photo ni d'illustration).
Tout est calcule par texel a partir de la position 3D (cm) et de la normale : ombres franches cuites (lancer de rayons
vers la lumiere + lambert en 3 tons), traits du visage poses dans le repere de face de l'illustration (pixels -> cm),
moitie consumee en ecailles-feuilles (Voronoi anisotrope), frontiere dechiquetee = contour des ecailles, fissures
turquoise (polylignes relevees sur l'illustration + aretes d'un Voronoi grossier sur les cotes), emission, ORM, normale."""
import bpy, numpy as np, math, os
from mathutils.bvhtree import BVHTree
from mathutils import Vector
import v8pc as K, v8_forme as F
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def box(a, r):
    if r < 1: return a
    for _ in range(3):
        for ax in (0, 1):
            c = np.cumsum(np.pad(a, [(r + 1, r) if i == ax else (0, 0) for i in range(a.ndim)], mode='edge'), axis=ax, dtype='f8')
            n = a.shape[ax]; a = ((np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis=ax) - np.take(c, np.arange(0, n), axis=ax)) / (2 * r + 1)).astype('f4')
    return a
def raster(o, S):
    """Par texel : position (cm), normale lissee, masque. Ligne 0 = haut de l'image (v = 1)."""
    me = o.data; me.calc_loop_triangles(); n = len(me.loop_triangles)
    lt = np.empty(n * 3, 'i4'); me.loop_triangles.foreach_get('loops', lt); lt = lt.reshape(-1, 3)
    vt = np.empty(n * 3, 'i4'); me.loop_triangles.foreach_get('vertices', vt); vt = vt.reshape(-1, 3)
    uv = np.empty(len(me.loops) * 2, 'f4'); me.uv_layers[0].data.foreach_get('uv', uv); uv = uv.reshape(-1, 2).astype('f8')
    P = K.co(o) * 100; N = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('normal', N); N = N.reshape(-1, 3)
    pos = np.zeros((S, S, 3), 'f4'); nor = np.zeros((S, S, 3), 'f4'); msk = np.zeros((S, S), bool)
    for t in range(n):
        U = uv[lt[t]]; x = U[:, 0] * S; y = (1 - U[:, 1]) * S
        j0, j1 = max(int(x.min() - 1), 0), min(int(x.max() + 2), S); i0, i1 = max(int(y.min() - 1), 0), min(int(y.max() + 2), S)
        if j1 <= j0 or i1 <= i0: continue
        d = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2])
        if abs(d) < 1e-12: continue
        jj, ii = np.meshgrid(np.arange(j0, j1) + 0.5, np.arange(i0, i1) + 0.5)
        a = ((y[1] - y[2]) * (jj - x[2]) + (x[2] - x[1]) * (ii - y[2])) / d; b = ((y[2] - y[0]) * (jj - x[2]) + (x[0] - x[2]) * (ii - y[2])) / d; c = 1 - a - b
        e = -0.02; m = (a >= e) & (b >= e) & (c >= e)
        if not m.any(): continue
        W = np.stack([a[m], b[m], c[m]], 1); sl = (slice(i0, i1), slice(j0, j1))
        pos[sl][m] = W @ P[vt[t]]; nor[sl][m] = W @ N[vt[t]]; msk[sl][m] = True
    nor /= np.linalg.norm(nor, axis=2, keepdims=True) + 1e-9; return pos, nor, msk
def bruit3(P, ech, seed, oct=3):
    """Bruit lisse bon marche : somme de sinus a directions aleatoires (pas de grain)."""
    rng = np.random.default_rng(seed); v = np.zeros(len(P), 'f4'); amp = 1.0; tot = 0
    for o in range(oct):
        for _ in range(4):
            d = rng.normal(size=3); d /= np.linalg.norm(d); v += amp * np.sin(P @ (d * 2 * math.pi / ech).astype('f4') + rng.random() * 6.28)
            tot += amp
        ech *= 0.5; amp *= 0.5
    return v / tot * 2.2
def ombres(o, pos, nor, msk, L, pas=2, bvh=None):
    """Ombre portee franche vers la lumiere L (1 = dans l'ombre), calculee un texel sur pas."""
    bvh = bvh or BVHTree.FromObject(o, bpy.context.evaluated_depsgraph_get()); S = msk.shape[0]; out = np.zeros((S // pas, S // pas), 'f4')
    sub = msk[::pas, ::pas]; ii, jj = np.nonzero(sub); Pp = pos[::pas, ::pas][sub] / 100; Nn = nor[::pas, ::pas][sub]; Lv = Vector(L).normalized()
    r = np.zeros(len(ii), 'f4')
    for k in range(len(ii)):
        p = Vector(Pp[k].tolist()) + Vector(Nn[k].tolist()) * 0.0015 + Lv * 0.0005
        if bvh.ray_cast(p, Lv, 0.5)[0] is not None: r[k] = 1
    out[ii, jj] = r; return np.kron(out, np.ones((pas, pas), 'f4'))
def dpoly(X, Z, pts):
    """Distance (cm) a une polyligne donnee en pixels de l'illustration (dx depuis l'axe, y) ; renvoie (d, t 0..1)."""
    C = np.array([F.px2cm(dx, py) for dx, py in pts]); L = np.linalg.norm(np.diff(C, axis=0), axis=1); cum = np.concatenate([[0], np.cumsum(L)])
    best = np.full(X.shape, 1e9, 'f4'); bt = np.zeros(X.shape, 'f4')
    for i in range(len(C) - 1):
        a = C[i]; b = C[i + 1]; ab = b - a; t = np.clip(((X - a[0]) * ab[0] + (Z - a[1]) * ab[1]) / (ab @ ab), 0, 1)
        d = np.hypot(X - (a[0] + t * ab[0]), Z - (a[1] + t * ab[1])); m = d < best; best[m] = d[m]; bt[m] = ((cum[i] + t * L[i]) / cum[-1])[m]
    return best, bt
def ell(X, Z, c, r):
    cx, cz = F.px2cm(*c); return ((X - cx) / (r[0] * F.S)) ** 2 + ((Z - cz) / (r[1] * F.S)) ** 2
# frontiere de la moitie consumee sur l'illustration : (y px, dx px depuis l'axe median)
FRONT = [(300, 60), (360, 58), (400, 53), (440, 10), (505, 23), (535, 13), (590, 5), (605, 28), (660, 48), (675, 88), (720, 103), (750, 118),
         (790, 110), (840, 128), (880, 120), (940, 98), (970, 68), (1010, 48), (1050, 28), (1100, 20), (1160, 3), (1210, -12), (1290, -7)]
# fissures relevees sur l'illustration (x px, y px), demi-largeur px au depart -> a l'arrivee
FISSURES = [([(700, 350), (742, 430), (766, 470), (735, 512)], 7, 4), ([(778, 385), (748, 452), (724, 518)], 6, 3),
            ([(700, 612), (745, 640), (790, 652), (812, 642), (838, 610), (872, 570)], 5, 3), ([(760, 640), (735, 624)], 3, 1.5),
            ([(806, 650), (816, 690), (831, 722), (826, 752), (836, 792), (838, 835), (836, 930), (832, 1010)], 7, 6),
            ([(826, 752), (800, 770), (790, 800)], 3, 1.5), ([(836, 792), (862, 760), (880, 720)], 3, 1.5),
            ([(832, 1010), (802, 1050), (766, 1100), (736, 1160), (702, 1210), (668, 1295)], 9, 11),
            ([(736, 1005), (746, 1050), (742, 1090), (752, 1110)], 4, 5), ([(802, 1050), (822, 1090), (818, 1140)], 3, 1.5),
            ([(736, 1160), (760, 1200), (800, 1230)], 4, 2), ([(702, 1210), (690, 1175)], 3, 1.5)]
PEAU = np.array([0.77, 0.545, 0.43], 'f4'); CUIR = np.array([0.105, 0.065, 0.06], 'f4')
def peindre(S=1024, seed=5, nom='T8', pas_ombre=2, sauver=True):
    o = bpy.data.objects[nom]; pos, nor, msk = raster(o, S); ii, jj = np.nonzero(msk); P = pos[msk]; Nn = nor[msk]
    X, Y, Z = P[:, 0], P[:, 1], P[:, 2]; rng = np.random.default_rng(seed)
    face = sm(-0.05, -0.45, Nn[:, 1]) * sm(-3.0, -6.0, Y)                              # poids "vu de face"
    # ---------------- ombres cuites : lumiere haute, legerement du cote sain (comme l'illustration)
    L = np.array([-0.30, -0.45, 0.84]); L /= np.linalg.norm(L)
    sh = box(ombres(o, pos, nor, msk, L, pas_ombre), max(1, S // 700))[msk]; lam = Nn @ L.astype('f4')
    ton = 0.64 + 0.20 * sm(-0.12, 0.22, lam) + 0.16 * sm(0.35, 0.70, lam); ton = np.minimum(ton, 1 - 0.34 * sh)
    haut = sm(-0.9, -0.2, Nn[:, 2]); ton *= 0.86 + 0.14 * haut                        # plans tournes vers le bas : plus sombres
    # ---------------- peau saine
    var = bruit3(P, 6.0, seed, 2); col = PEAU[None] * (1 + 0.035 * var[:, None]) * np.array([1, 1 - 0.01 * 0, 1], 'f4')
    def assombrir(w, k, teinte=(0.55, 0.36, 0.36)):
        nonlocal col; w = np.clip(w, 0, 1)[:, None] * k; col = col * (1 - w) + col * np.array(teinte, 'f4') * w
    def eclaircir(w, k):
        nonlocal col; w = np.clip(w, 0, 1)[:, None] * k; col = col + (1 - col) * w * np.array([1.0, 0.9, 0.8], 'f4')
    face = sm(0.15, -0.15, Nn[:, 1]) * sm(-5.0, -7.0, Y)
    ax = np.abs(X); dxp = ax / F.S; ypx = F.PY_YEUX - (Z - F.Z_YEUX) / F.S                # repere de l'illustration replie (dx, y)
    Xa = ax; f = face
    assombrir(f * sm(1.0, 0.2, ell(Xa, Z, (134, 556), (82, 26))), 0.62)                  # orbite sous l'arcade
    assombrir(f * sm(1.0, 0.3, ell(Xa, Z, (130, 612), (66, 15))), 0.30)                  # cerne
    assombrir(f * sm(1.0, 0.2, ell(Xa, Z, (38, 600), (16, 60))), 0.28)                   # flanc du nez
    assombrir(f * sm(1.0, 0.4, ell(Xa, Z, (0, 752), (40, 12))), 0.45)                    # sous le nez
    assombrir(f * sm(1.0, 0.3, ell(Xa, Z, (28, 728), (11, 6))), 0.85, (0.25, 0.14, 0.14))  # narines
    d, t = dpoly(Xa, Z, [(196, 690), (172, 770), (150, 850)]); assombrir(f * sm(34 * F.S, 6 * F.S, d), 0.30)   # joue creuse
    assombrir(f * sm(1.0, 0.3, ell(Xa, Z, (0, 858), (52, 9))), 0.42)                     # sous la levre
    eclaircir(f * sm(1.0, 0.2, ell(Xa, Z, (0, 650), (11, 55))), 0.16)                    # arete du nez
    eclaircir(f * sm(1.0, 0.2, ell(Xa, Z, (0, 700), (20, 14))), 0.14)                    # pointe du nez
    eclaircir(f * sm(1.0, 0.2, ell(Xa, Z, (168, 655), (46, 16))), 0.13)                  # pommette
    eclaircir(f * sm(1.0, 0.2, ell(Xa, Z, (0, 918), (48, 26))), 0.12)                    # menton
    eclaircir(f * sm(1.0, 0.1, ell(Xa, Z, (60, 450), (120, 50))), 0.08)                  # front
    # levres : fines, fermees, commissures tombantes
    lv = sm(1.0, 0.75, (dxp / 93) ** 2 + ((ypx - 813) / np.where(ypx < 813, 27, 28)) ** 2) * (1 - 0.6 * sm(60, 93, dxp))
    col = col * (1 - f * lv)[:, None] + (col * np.array([0.80, 0.63, 0.66], 'f4')) * (f * lv)[:, None]
    d, t = dpoly(Xa, Z, [(0, 814), (40, 811), (70, 815), (93, 823)]); assombrir(f * sm(3.4 * F.S, 1.2 * F.S, d), 0.9, (0.22, 0.11, 0.12))
    d, t = dpoly(Xa, Z, [(0, 786), (14, 782), (40, 790), (80, 812)]); assombrir(f * sm(2.5 * F.S, 0.8 * F.S, d), 0.25)
    # sourcils epais fronces (plus epais vers le nez), pli du lion
    d, t = dpoly(Xa, Z, [(30, 546), (92, 524), (152, 513), (207, 529)]); ep = (22 - 13 * t) * F.S
    br = f * sm(ep, ep * 0.72, d); col = col * (1 - br)[:, None] + np.array([0.075, 0.045, 0.04], 'f4') * br[:, None]
    d, t = dpoly(Xa, Z, [(13, 512), (18, 548)]); assombrir(f * sm(3.0 * F.S, 1.0 * F.S, d), 0.5)
    # paupieres : trait superieur epais (cils), trait inferieur fin
    d, t = dpoly(Xa, Z, [(74, 592), (100, 572), (134, 565), (168, 569), (196, 581)]); ep = (4.2 + 2.5 * t) * F.S
    cl = f * sm(ep, ep * 0.5, d); col = col * (1 - cl)[:, None] + np.array([0.05, 0.03, 0.03], 'f4') * cl[:, None]
    d, t = dpoly(Xa, Z, [(84, 593), (134, 599), (180, 590), (196, 581)]); assombrir(f * sm(2.4 * F.S, 0.8 * F.S, d), 0.6, (0.3, 0.17, 0.17))
    # ---------------- ecailles en feuilles : une feuille pointue par graine, posee en tuiles (celle du haut recouvre)
    def graines(dmin, n=40000):
        idx = rng.choice(len(P), min(n, len(P)), replace=False); G = np.zeros((4000, 3), 'f4'); I = []; d2 = dmin * dmin
        for i in idx:
            q = P[i]; m = len(I)
            if m == 0 or ((G[:m] - q) ** 2).sum(1).min() > d2: G[m] = q; I.append(i)
        return G[:len(I)].copy(), np.array(I)
    def proches(G, k):
        out = np.empty((len(P), k), 'i4'); dd = np.empty((len(P), k), 'f4'); g2 = (G * G).sum(1)
        for a in range(0, len(P), 30000):
            q = P[a:a + 30000]; D = (q * q).sum(1)[:, None] + g2[None] - 2 * q @ G.T
            kk = np.argpartition(D, k - 1, axis=1)[:, :k]; d = np.take_along_axis(D, kk, 1); o_ = np.argsort(d, 1)
            out[a:a + 30000] = np.take_along_axis(kk, o_, 1); dd[a:a + 30000] = np.sqrt(np.maximum(np.take_along_axis(d, o_, 1), 0))
        return out, dd
    KV = 9; G, GI = graines(1.35); KN, KD = proches(G, KV); Gn = Nn[GI]; ng = len(G)
    zb = np.array([0, 0, -1.0], 'f4'); zt = zb[None] - Gn * (Gn @ zb)[:, None]; zt /= np.linalg.norm(zt, axis=1)[:, None] + 1e-6; at = np.cross(Gn, zt)
    ang = (rng.normal(size=ng) * 0.38).astype('f4'); al = zt * np.cos(ang)[:, None] + at * np.sin(ang)[:, None]; ac = np.cross(Gn, al)
    Lf = (3.4 * (0.8 + 0.5 * rng.random(ng))).astype('f4'); Wf = (1.10 * (0.8 + 0.45 * rng.random(ng))).astype('f4'); tvg = rng.random(ng).astype('f4')
    fz = np.array([F.px2cm(0, y)[1] for y, _ in FRONT])[::-1]; fb = np.array([dx * F.S for _, dx in FRONT])[::-1]
    cons_g = G[:, 0] > np.interp(G[:, 2], fz, fb)
    cons_g &= ~((np.abs(G[:, 0]) > 6.5) & (G[:, 2] > 161.0) & (G[:, 2] < 167.6) & (G[:, 1] > -5.5) & (G[:, 1] < 2.0))
    prio = (G[:, 2] + rng.random(ng) * 1.2).astype('f4'); dent = bruit3(P, 0.55, seed + 9, 1)
    best = np.full(len(P), -1e9, 'f4'); sel = np.full(len(P), -1, 'i4'); S_ = np.zeros(len(P), 'f4'); E_ = np.zeros(len(P), 'f4'); A_ = np.zeros(len(P), 'f4')
    for k in range(KV):
        g = KN[:, k]; r = P - G[g]; bb = (r * al[g]).sum(1); aa = (r * ac[g]).sum(1); nd = np.abs((r * Gn[g]).sum(1))
        ss = bb / Lf[g] + 0.35; hw = Wf[g] * np.sin(np.pi * np.clip(ss, 0, 1) ** 0.8) ** 0.7 * (1 + 0.10 * dent)
        ins = cons_g[g] & (ss > 0) & (ss < 1) & (np.abs(aa) < hw) & (nd < 1.3) & (prio[g] > best)
        best[ins] = prio[g][ins]; sel[ins] = g[ins]; S_[ins] = ss[ins]; E_[ins] = (np.abs(aa) / np.maximum(hw, 1e-3))[ins]; A_[ins] = aa[ins]
    couv = sel >= 0; cons = couv | cons_g[KN[:, 0]]; tvs = tvg[np.maximum(sel, 0)]
    ec = np.array([0.035, 0.07, 0.115], 'f4')[None] * (0.7 + 0.6 * tvs)[:, None] + np.array([0.06, 0.14, 0.175], 'f4')[None] * sm(0.15, 1.0, S_)[:, None]
    ec = ec * (0.40 + 0.60 * sm(0.0, 0.38, S_))[:, None]                                  # haut de la feuille dans l'ombre de celle du dessus
    ec = ec * (1 - 0.5 * sm(0.06, 0.0, np.abs(A_)) * sm(0.92, 0.5, S_))[:, None]          # nervure
    lis = sm(0.50, 0.84, E_) * sm(1.0, 0.9, E_) * sm(0.3, 0.8, S_); ec = ec + np.array([0.08, 0.22, 0.27], 'f4')[None] * lis[:, None] * 0.9
    ec = ec * (1 - 0.8 * sm(0.9, 1.0, E_))[:, None]                                       # contour sombre
    rouille = (bruit3(P, 0.9, seed + 31, 2) > 1.2) & (E_ > 0.72) & couv; ec[rouille] = ec[rouille] * 0.4 + np.array([0.40, 0.19, 0.10], 'f4') * 0.6
    ec = np.where(couv[:, None], ec, np.array([0.012, 0.02, 0.035], 'f4')[None])
    cmap = np.zeros((S, S), 'f4'); cmap[msk] = cons; pres = box(cmap, max(1, S // 340))[msk]         # proximite de la plaie (espace UV)
    eclaircir(sm(0.03, 0.45, pres) * ~cons, 0.30); ec = ec * (0.5 + 0.5 * sm(0.5, 0.97, pres))[:, None]
    col = np.where(cons[:, None], ec, col)
    # ---------------- fissures
    fis = np.zeros(len(P), 'f4'); vis = sm(0.35, 0.0, Nn[:, 1]) * (Y < 3.0); bf = bruit3(P, 1.1, seed + 50, 1)
    for pts, w0, w1 in FISSURES:
        d, t = dpoly(X, Z, [(x - F.MID, y) for x, y in pts]); w = (w0 + (w1 - w0) * t) * F.S * (0.8 + 0.35 * bf)
        fis = np.maximum(fis, np.clip(1.6 - d / np.maximum(w, 1e-3), 0, 99))
    fis *= vis * ~((np.abs(X) > 6.2) & (Z > 160.8) & (Z < 167.8) & (Y > -6.0))        # pas de fissure projetee sur l'oreille
    G2, _ = graines(4.6, 6000); _, d2 = proches(G2, 2); ar2 = (d2[:, 1] - d2[:, 0]) * 0.5; mq = sm(0.1, 0.8, bruit3(P, 7.0, seed + 70, 2))
    cote = np.clip(1.6 - ar2 / (0.10 + 0.07 * mq), 0, 99) * (mq > 0.05) * (1 - vis * sm(-2.0, -5.0, Y))
    fis = np.maximum(fis, cote) * cons
    coeur = sm(0.6, 1.0, fis); halo = np.clip(fis / 1.6, 0, 1) ** 2
    col = col * (1 - 0.8 * halo)[:, None] + np.array([0.03, 0.42, 0.48], 'f4') * (0.8 * halo)[:, None]
    col = col * (1 - coeur)[:, None] + np.array([0.10, 0.92, 0.90], 'f4') * coeur[:, None]
    emi = np.array([0.0, 0.55, 0.62], 'f4')[None] * (halo * 0.45)[:, None] + np.array([0.06, 0.95, 0.90], 'f4')[None] * coeur[:, None]
    # ---------------- cuir chevelu sombre sous les meches
    lz = np.interp(Y, [-12.5, -9.0, -5.0, -1.5, 1.5, 4.0, 8.0], [172.6, 172.3, 170.6, 168.6, 164.0, 160.5, 159.5]); cu = sm(-0.5, 0.9, Z - lz + 0.5 * var)
    cu *= ~((np.abs(X) > 6.3) & (Y > -5.5) & (Y < 2.0) & (Z < 167.6))
    # ---------------- ombres cuites, variations de pinceau
    tc = np.stack([ton ** 0.9, ton ** 1.12, ton ** 1.04], 1); tc = np.where(cons[:, None], 0.45 + 0.55 * tc, tc)
    col = col * (1 - (coeur + 0.6 * halo * (1 - coeur))[:, None] * 0 ) ; col = np.where((fis > 0.3)[:, None], col, col * tc)
    col = col * (1 - cu)[:, None] + CUIR[None] * (0.8 + 0.25 * var[:, None]) * cu[:, None]; emi *= (1 - cu)[:, None]
    # ---------------- sorties
    def img(vals, fond):
        a = np.zeros((S, S, vals.shape[1]), 'f4'); a[msk] = vals; m = msk.copy()
        for _ in range(max(6, S // 128)):                                                # debord autour de l'ilot
            pm = np.pad(m, 1); pa = np.pad(a, ((1, 1), (1, 1), (0, 0))); acc = np.zeros_like(a); cnt = np.zeros((S, S), 'f4')
            for di, dj in ((0, 1), (2, 1), (1, 0), (1, 2)):
                acc += pa[di:di + S, dj:dj + S] * pm[di:di + S, dj:dj + S, None]; cnt += pm[di:di + S, dj:dj + S]
            new = (~m) & (cnt > 0); a[new] = acc[new] / cnt[new][:, None]; m |= new
        a[~m] = fond; return a
    alb = img(np.clip(col, 0, 1), PEAU * 0.6); em = img(np.clip(emi, 0, 1), (0, 0, 0))
    rug = np.where(cons, 0.60, 0.80); rug = np.where(fis > 0.6, 0.4, rug); rug = rug * (1 - cu) + 0.7 * cu
    orm = img(np.stack([np.ones_like(rug), rug, np.zeros_like(rug)], 1).astype('f4'), (1, 0.8, 0))
    # relief : ecailles en tuiles, joints creux, fissures creusees -> normale tangente (gradient dans l'espace UV)
    h = np.where(cons, np.where(couv, 0.25 + 0.75 * S_ - 0.5 * sm(0.85, 1.0, E_), 0.0) - 0.9 * np.clip(fis, 0, 1), 0.3 * sm(0.03, 0.45, pres)) * (1 - cu)
    H = box(img(h[:, None].astype('f4'), 0)[..., 0], 1); k = 1.5 * S / 1024
    gx = (np.roll(H, -1, 1) - np.roll(H, 1, 1)) * k; gy = (np.roll(H, 1, 0) - np.roll(H, -1, 0)) * k
    nz = 1 / np.sqrt(gx * gx + gy * gy + 1); nm = np.stack([-gx * nz * 0.5 + 0.5, -gy * nz * 0.5 + 0.5, nz * 0.5 + 0.5], 2)
    if sauver:
        for n, a in (('albedo', alb), ('emission', em), ('orm', orm), ('normal', nm)): K.save(a, K.T8D + '\\chr_fantassin_v8_tete_%s.png' % n)
    return dict(S=S, texels=int(msk.sum()), graines=int(ng), consume=float(cons.mean()), couvert=float(couv.sum() / max(cons.sum(), 1)))
