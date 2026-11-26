"""Tete v9 : texture = l'illustration validee (tete_face_illustration.png) PROJETEE de face (orthographique, memes reperes que le
calage) sur le bas-poly H9_LO. Hors projection : cote sain = prolongement de la teinte par diffusion (pyramide) + ombrage doux ;
cote consume = le dessin des ecailles et des fissures lui-meme, reprojete de cote et de dos (pavage en miroir), emission comprise ;
cuir chevelu sombre au-dessus de la ligne d'implantation. Meches du dessin masquees (polygone du visage + test de couleur),
lumiere de contour bleue et reflets retires. Globes : meme projection (textures propres)."""
import bpy, numpy as np, math
from mathutils.bvhtree import BVHTree
from mathutils import Vector
import v12pc as K, v12_forme as F, v12_oreilles as O
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def box(a, r):
    if r < 1: return a
    for _ in range(3):
        for ax in (0, 1):
            c = np.cumsum(np.pad(a, [(r + 1, r) if i == ax else (0, 0) for i in range(a.ndim)], mode='edge'), axis=ax, dtype='f8')
            n = a.shape[ax]; a = ((np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis=ax) - np.take(c, np.arange(0, n), axis=ax)) / (2 * r + 1)).astype('f4')
    return a
def dilate(m, n=1):
    for _ in range(n):
        p = np.pad(m, 1); m = p[1:-1, 1:-1] | p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]
    return m
def erode(m, n=1): return ~dilate(~m, n)
def samp(im, x, y):
    h, w = im.shape[:2]; x = np.clip(x, 0, w - 1.001); y = np.clip(y, 0, h - 1.001); x0 = x.astype('i4'); y0 = y.astype('i4')
    fx = (x - x0)[..., None]; fy = (y - y0)[..., None]
    return (im[y0, x0] * (1 - fx) + im[y0, x0 + 1] * fx) * (1 - fy) + (im[y0 + 1, x0] * (1 - fx) + im[y0 + 1, x0 + 1] * fx) * fy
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
    rng = np.random.default_rng(seed); v = np.zeros(len(P), 'f4'); amp = 1.0; tot = 0
    for o in range(oct):
        for _ in range(4):
            d = rng.normal(size=3); d /= np.linalg.norm(d); v += amp * np.sin(P @ (d * 2 * math.pi / ech).astype('f4') + rng.random() * 6.28)
            tot += amp
        ech *= 0.5; amp *= 0.5
    return v / tot * 2.2
def poly_mask(pts, h, w):
    """Remplissage d'un polygone (x, y) par balayage."""
    m = np.zeros((h, w), bool); P = np.array(pts, 'f8'); n = len(P); xs = np.arange(w)
    for y in range(max(int(P[:, 1].min()), 0), min(int(P[:, 1].max()) + 1, h)):
        X = []
        for i in range(n):
            a, b = P[i], P[(i + 1) % n]
            if (a[1] <= y) != (b[1] <= y): X.append(a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]))
        X.sort()
        for k in range(0, len(X) - 1, 2): m[y, max(int(math.ceil(X[k])), 0):max(int(X[k + 1]) + 1, 0)] = True
    return m
# peau visible sur le dessin (hors masses de cheveux), pixels de l'illustration
VISAGE = [(497, 400), (592, 393), (628, 365), (660, 340), (700, 325), (760, 330), (800, 345), (840, 380), (870, 440), (885, 500), (890, 560),
          (905, 600), (955, 610), (968, 660), (950, 740), (905, 790), (870, 780), (850, 800), (838, 860), (840, 1000), (848, 1100), (870, 1160),
          (884, 1186), (845, 1232), (770, 1272), (690, 1293), (633, 1299), (560, 1289), (480, 1263), (412, 1224), (366, 1193), (400, 1160), (425, 1100), (428, 1000), (420, 865), (402, 800), (385, 790),
          (330, 770), (300, 720), (300, 680), (330, 668), (398, 668), (404, 640), (422, 600), (420, 520), (478, 500), (468, 450)]
# zones ou le brun sombre est du visage (sourcil, oeil, narines, bouche, oreille), pas une meche : x0, x1, y0, y1
GARDE = [(405, 600, 503, 560), (425, 580, 556, 610), (570, 700, 698, 760), (525, 740, 780, 850), (300, 400, 665, 795)]
# frontiere sain / consume : (y px, dx px depuis l'axe)
FRONT = [(300, 60), (360, 58), (400, 53), (440, 10), (505, 23), (535, 13), (590, 5), (605, 28), (660, 48), (675, 88), (720, 103), (750, 118),
         (790, 110), (840, 128), (880, 120), (940, 98), (970, 68), (1010, 48), (1050, 28), (1100, 20), (1160, 3), (1210, -12), (1311, -7)]
def reference(debug=False):
    """Illustration (valeurs sRGB), masque de peau projetable, cote consume, emission."""
    a = K.img(K.REFS + '\\tete_face_illustration.png')[..., :3]; h, w = a.shape[:2]; yy, xx = np.mgrid[0:h, 0:w]
    r, g, b = a[..., 0], a[..., 1], a[..., 2]; lum = a.mean(2)
    fy = np.array([y for y, _ in FRONT], 'f4'); fx = np.array([dx for _, dx in FRONT], 'f4'); cons = xx > F.MID + np.interp(yy, fy, fx)
    garde = np.zeros((h, w), bool)
    for x0, x1, y0, y1 in GARDE: garde |= (xx >= x0) & (xx <= x1) & (yy >= y0) & (yy <= y1)
    contour = (b > r * 0.90) & ~cons & ~garde & (xx < 480)                   # lumiere de contour bleue peinte sur la peau saine (joue, cou)
    garde |= yy > 850
    meche_s = (lum < 0.33) & (r >= b) & ~garde & ~cons                       # cote sain : meches sombres sur peau claire
    med = box(np.where(meche_s, 0.55, lum).astype('f4'), 12); nez_d = (xx > 640) & (xx < 706) & (yy > 600) & (yy < 706)
    meche_l = (lum < med * 0.88) & ~garde & ~cons & ~nez_d                   # meches plus claires : nettement plus sombres que la peau voisine
    meche_s = meche_s | dilate(erode(meche_l, 1), 1)
    oreille_c = (xx > 845) & (xx < 975) & (yy > 600) & (yy < 800)
    meche_c = (r > b + 0.03) & (lum < 0.40) & cons & ~oreille_c & (yy < 620) # cote consume : brun sur bleu (au-dessus de l'oeil)
    meche_c = dilate(erode(meche_c, 2), 2)
    ok = poly_mask(VISAGE, h, w) & ~dilate(meche_s, 6) & ~dilate(meche_c, 3) & ~dilate(contour, 3)
    emi = np.clip((np.minimum(g, b) - r - 0.34) / 0.30, 0, 1) ** 1.5
    # reflets peints : compression douce des hautes lumieres de la peau saine
    s = a.copy(); hl = np.clip((lum - 0.60) / 0.25, 0, 1)[..., None] * (~cons)[..., None]; s = s * (1 - 0.45 * hl) + s * 0.60 / np.maximum(lum, 1e-3)[..., None] * 0.45 * hl
    if debug: d = s.copy(); d[~ok] = d[~ok] * 0.4 + np.array([0.6, 0, 0.6], 'f4'); K.save(d, K.R9 + '\\_masque.jpg')
    return s, box(erode(ok, 2).astype('f4'), 2), cons, emi
COTE = [(270, 440), (330, 300), (420, 250), (600, 300), (700, 470), (760, 560), (830, 500), (900, 480), (985, 540), (990, 640), (940, 740),
        (880, 780), (900, 900), (990, 1198), (480, 1198), (450, 1080), (300, 1050), (240, 1000), (250, 930), (225, 880), (240, 850), (215, 810),
        (230, 772), (165, 700), (170, 660), (250, 590)]
# reperes du profil gauche consume (px) <-> reperes du modele : pointe du nez, pogonion, haut et bas de l'oreille
COTE_REP = {'nez_pointe': (163, 695), 'pogonion': (236, 995), 'oreille_haut': (905, 482), 'oreille_bas': (842, 750)}
def reference_cote(ref_face, cons_face, emi_face):
    """Profil gauche consume (tete_profil_gauche_consume.png) : sert hors de la projection de face, pour le cote de la moitie consumee
    (joue, oreille, cou). Teintes ramenees a la palette des ecailles de l'illustration (moyenne et ecart-type par canal)."""
    a = K.img(K.REFS + '\\tete_profil_gauche_consume.png')[..., :3]; h, w = a.shape[:2]; r, g, b = a[..., 0], a[..., 1], a[..., 2]; lum = a.mean(2)
    emi = np.clip((np.minimum(g, b) - r - 0.30) / 0.30, 0, 1) ** 1.5
    ok = poly_mask(COTE, h, w) & (b >= r - 0.01) & ~dilate((r > b + 0.03) & (lum < 0.42), 4)
    ms = ok & (emi < 0.05); mf = cons_face & (emi_face < 0.05) & (ref_face.mean(2) > 0.06) & (ref_face[..., 2] > ref_face[..., 0])
    out = a.copy()
    for c in range(3):
        m1, s1 = a[..., c][ms].mean(), a[..., c][ms].std(); m2, s2 = ref_face[..., c][mf].mean(), ref_face[..., c][mf].std()
        out[..., c] = (a[..., c] - m1) * (s2 / max(s1, 1e-4)) * 0.9 + m2
    k = (emi > 0.05)[..., None]; out = np.where(k, a * 0.9, out)
    return np.clip(out, 0, 1), box(erode(ok, 3).astype('f4'), 2), emi
def transfo_cote():
    """(Y, Z) du modele (cm) -> pixel du profil gauche : echelles separees en profondeur et en hauteur (moindres carres sur 4 reperes)."""
    Q = K.co(bpy.data.objects['H9']) * 100; R = F.reperes(); n = list(COTE_REP)
    Yv = np.array([Q[R[k], 1] for k in n]); Zv = np.array([Q[R[k], 2] for k in n]); U = np.array([COTE_REP[k][0] for k in n], 'f8'); V = np.array([COTE_REP[k][1] for k in n], 'f8')
    sx, ax_ = np.polyfit(Yv, U, 1); sz, bz = np.polyfit(Zv, V, 1); return float(sx), float(ax_), float(sz), float(bz)
def pyramide(col, w):
    """Remplissage par diffusion : moyenne ponderee a toutes les echelles (push-pull)."""
    C = [col * w[..., None]]; W = [w]
    while C[-1].shape[0] > 1:
        c = C[-1]; ww = W[-1]; C.append((c[0::2, 0::2] + c[1::2, 0::2] + c[0::2, 1::2] + c[1::2, 1::2]) * 0.25); W.append((ww[0::2, 0::2] + ww[1::2, 0::2] + ww[0::2, 1::2] + ww[1::2, 1::2]) * 0.25)
    f = C[-1] / np.maximum(W[-1], 1e-9)[..., None]
    for l in range(len(C) - 2, -1, -1):
        up = np.repeat(np.repeat(f, 2, 0), 2, 1); up = box(up, 1) if up.shape[0] > 4 else up
        k = np.clip(W[l] * 4, 0, 1)[..., None]; f = up * (1 - k) + C[l] / np.maximum(W[l], 1e-9)[..., None] * k
    return f
def tri(t, p): t = np.mod(t, 2 * p); return np.where(t > p, 2 * p - t, t)
PEAU_OMBRE = np.array([0.30, 0.18, 0.16], 'f4'); CUIR = np.array([0.062, 0.038, 0.042], 'f4')
REGL = dict(gain=0.90, chaud=(1.00, 0.955, 0.93), ombre_cote=0.0, ombre_bas=0.22, grain=1.0)
def peindre(S=2048, nom='H9_LO', pas=2, seed=5, cuir=True, sauver=True):
    o = bpy.data.objects[nom]; pos, nor, msk = raster(o, S); ref, okm, consm, emim = reference()
    X, Y, Z = pos[..., 0], pos[..., 1], pos[..., 2]; px = F.MID + X / F.S; py = F.PY_YEUX - (Z - F.Z_YEUX) / F.S
    # ---- visibilite de face : rayon vers -Y
    bvh = BVHTree.FromObject(o, bpy.context.evaluated_depsgraph_get()); face = -nor[..., 1]
    vis = np.zeros((S // pas, S // pas), 'f4'); sub = (msk & (face > 0.05))[::pas, ::pas]; ii, jj = np.nonzero(sub)
    Pp = pos[::pas, ::pas][sub] / 100; Nn = nor[::pas, ::pas][sub]; d = Vector((0, -1, 0)); r = np.ones(len(ii), 'f4')
    for k in range(len(ii)):
        p = Vector(Pp[k].tolist()) + Vector(Nn[k].tolist()) * 0.0012
        if bvh.ray_cast(p, d, 0.6)[0] is not None: r[k] = 0
    vis[ii, jj] = r; vis = box(np.kron(vis, np.ones((pas, pas), 'f4')), 2)
    oks = samp(okm[..., None], px, py)[..., 0]; wf = sm(0.28, 0.62, face) * vis * sm(0.90, 1.0, oks) * msk   # seuil franc : aucun bord de meche dans la diffusion
    bas_menton = sm(940, 962, py) * sm(1012, 996, py) * sm(240, 190, np.abs(px - F.MID)) * (Y < -6.5) * (px < F.MID + 10)      # v12 : menton plus large, fondu plus long; wf = wf * (1 - bas_menton)
    proj = samp(ref, px, py); cons_px = samp(consm[..., None].astype('f4'), px, py)[..., 0] > 0.5; emi_f = samp(emim[..., None], px, py)[..., 0]
    Pm = pos[msk]; br = np.zeros((S, S), 'f4'); br[msk] = bruit3(Pm, 3.0, seed, 2); bf = np.zeros((S, S), 'f4'); bf[msk] = bruit3(Pm, 0.9, seed + 3, 2)
    # ---- cote consume hors projection : a l'avant on prolonge la frontiere du dessin, ailleurs X > 0 (bord dechiquete)
    cons = np.where(wf > 0.3, cons_px, X > 1.1 * br + 0.5 * bf) & msk
    cons = np.where((wf <= 0.3) & (face > 0.0) & (Y < -6.0), cons_px, cons) & msk
    sous = (nor[..., 2] < -0.15) & (Z < 159.5) & (Y < -3.0) & (wf <= 0.3); cons = np.where(sous, X > 0.9 + 0.35 * br, cons) & msk     # dessous du menton : frontiere simple, sans ilot
    # ---- cote sain : diffusion des teintes projetees + ombrage doux (lumiere haute, cote sain, comme le dessin)
    fill_s = pyramide(proj, wf * ~cons_px)
    L = np.array([-0.30, -0.45, 0.84], 'f4'); L /= np.linalg.norm(L); lam = nor @ L
    ton = 0.74 + 0.26 * sm(-0.5, 0.45, lam); ton *= 0.90 + 0.10 * sm(-0.9, -0.1, nor[..., 2])
    mp = (wf > 0.8) & ~cons_px & (proj.mean(2) > 0.42); med = np.median(proj[mp], axis=0) if mp.sum() > 100 else np.array([0.66, 0.48, 0.40], 'f4')
    kb = sm(0.25, -0.25, face)[..., None]; fill_s = fill_s * (1 - 0.8 * kb) + med * 0.8 * kb
    sain = fill_s * ton[..., None] + PEAU_OMBRE * (1 - ton)[..., None] * 0.35
    # dessous du menton et de la machoire : ombre douce et continue (pas de diffusion hasardeuse)
    wd = sm(-0.10, -0.55, nor[..., 2]) * sm(160.5, 158.5, Z) * sm(-1.5, -4.0, Y) * msk; dessous = med * 0.52 + PEAU_OMBRE * 0.30
    sain = sain * (1 - wd)[..., None] + dessous * wd[..., None]
    # ---- cote consume hors projection de face : profil gauche de reference projete de cote, puis diffusion pour le reste (nuque, dessous)
    refc, okc, emic = reference_cote(ref, consm, emim); sx, ax0, sz, bz = transfo_cote(); pu = ax0 + sx * Y; pv = bz + sz * Z
    ws = sm(0.25, 0.65, nor[..., 0]) * sm(0.90, 1.0, samp(okc[..., None], pu, pv)[..., 0]) * msk; cote_p = samp(refc, pu, pv); ecote = samp(emic[..., None], pu, pv)[..., 0] * ws
    ax = np.abs(X); oreille = (ax > 6.6) & (Y > -5.4) & (Y < 2.8) & (Z < 169.0) & (Z > 160.3)
    zo = np.exp(-((Y - O.CENTRE[0]) / 2.6) ** 2 - ((Z - O.CENTRE[1]) / 3.8) ** 2) * (ax > 4.5); ws = ws * (1 - sm(0.25, 0.6, zo)); ecote = ecote * (1 - sm(0.25, 0.6, zo))
    wfc = wf * cons_px * (emi_f < 0.2); wsc = ws * (1 - wf) * (ecote < 0.2)
    fill_c = pyramide((proj * wfc[..., None] + cote_p * wsc[..., None]) / np.maximum(wfc + wsc, 1e-6)[..., None], wfc + wsc)
    fill_c = fill_c * (0.80 + 0.20 * ton[..., None]) * (1 + 0.10 * bf[..., None] + 0.06 * br[..., None])
    cote = cote_p * ws[..., None] + fill_c * (1 - ws)[..., None]
    w3 = wf[..., None]; peau = proj * w3 + sain * (1 - w3)
    # ---- peau saine : teinte rapprochee du dessin (plus chaude, un peu plus foncee, cote ombre), puis matiere peinte tres legere
    R = REGL; g = R['gain'] * (1 - R['ombre_cote'] * sm(0.15, 0.95, nor[..., 0]) * (1 - 0.6 * wf)) * (1 - R['ombre_bas'] * sm(-0.1, -0.9, nor[..., 2]) * (1 - 0.7 * wf))
    peau = peau * g[..., None] * np.array(R['chaud'], 'f4')
    b1 = np.zeros((S, S), 'f4'); b1[msk] = bruit3(Pm, 2.2, seed + 11, 2); b2 = np.zeros((S, S), 'f4'); b2[msk] = bruit3(Pm, 0.55, seed + 17, 2); b3 = np.zeros((S, S), 'f4'); b3[msk] = bruit3(Pm, 5.0, seed + 23, 1)
    def zone(dx, pyc, rx, rz): return np.exp(-((np.abs(px - F.MID) - dx) / rx) ** 2 - ((py - pyc) / rz) ** 2) * sm(-2.0, -6.0, Y)
    rouge = 0.9 * zone(150, 700, 75, 55) + 0.8 * zone(0, 690, 40, 40) + 0.35 * zone(0, 810, 70, 22)          # pommettes, nez, levres : sang
    barbe = np.clip(0.8 * zone(0, 930, 150, 55) + 0.7 * zone(165, 880, 70, 60) + 0.6 * zone(0, 765, 70, 18), 0, 1)   # ombre de barbe
    front = zone(0, 440, 160, 70)
    k = R['grain']; lumv = 1 + k * (0.030 * b1 + 0.018 * b2 + 0.020 * b3)
    teinte = np.stack([1 + k * (0.030 * rouge + 0.012 * b3 - 0.012 * barbe), 1 + k * (-0.012 * rouge + 0.008 * front - 0.006 * barbe), 1 + k * (-0.020 * rouge - 0.010 * front + 0.014 * barbe - 0.010 * b3)], 2)
    peau = peau * lumv[..., None] * teinte * (1 - 0.05 * k * barbe)[..., None]
    col = np.where(cons[..., None], proj * w3 + cote * (1 - w3), peau)
    emi = np.where(cons, emi_f * wf + ecote * (1 - wf), 0.0) * msk
    # ouverture des yeux du dessin : toute peau qui s'y trouve (tranche des paupieres) est un bord sombre, jamais du blanc d'oeil
    dxp = np.abs(px - F.MID); hx = np.array([c[0] for c in F.PAUP_H], 'f4')[::-1]; hy = np.array([c[1] for c in F.PAUP_H], 'f4')[::-1]; by = np.array([c[1] for c in F.PAUP_B], 'f4')[::-1]
    dans = (dxp > 70) & (dxp < 189) & (py > np.interp(dxp, hx, hy) - 1.0) & (py < np.interp(dxp, hx, by) + 1.0) & (face > 0) & (Y < -8.0) & msk
    col = np.where(dans[..., None], np.where(cons[..., None], np.array([0.02, 0.05, 0.08], 'f4'), np.array([0.13, 0.075, 0.065], 'f4')), col); emi = np.where(dans, 0.0, emi)
    # bord de la plaie hors projection : lisere sombre
    cm = box(cons.astype('f4'), max(1, S // 500)); bord = (1 - np.abs(cm * 2 - 1)) * (1 - wf); col = col * (1 - 0.45 * bord[..., None])
    # ---- cuir chevelu : cheveux ras sombres au-dessus de la ligne d'implantation (golfes aux tempes, pattes devant l'oreille)
    cu = np.zeros((S, S), 'f4')
    if cuir:
        # v12 : meme ligne d'implantation que la nappe de cheveux (F.ligne), cuir brun fonce de racine : aucune peau nue sous les meches
        azt = np.degrees(np.arctan2(ax, -(Y - F.C0[1]))); elt = np.degrees(np.arctan2(Z - F.C0[2], np.hypot(X, Y - F.C0[1])))
        cu = sm(-4.0, 2.5, elt - F.ligne(azt) + 2.5 * br + 2.0 * bf) * msk; cu *= ~(oreille & (ax > 7.25))
        poil = CUIR * (0.8 + 0.25 * bf[..., None] + 0.1 * br[..., None]); col = col * (1 - cu * 0.97)[..., None] + poil * (cu * 0.97)[..., None]
        emi *= 1 - cu
    # ---- debord autour de l'ilot, sorties
    m = msk.astype('f4'); alb = pyramide(col, m); alb = np.where(msk[..., None], col, alb)
    em3 = np.stack([emi * 0.10, emi * 0.95, emi * 0.92], 2); rug = np.where(cons, 0.62, 0.86); rug = np.where(emi > 0.5, 0.45, rug); rug = rug * (1 - cu) + 0.8 * cu
    orm = np.stack([np.ones_like(rug), rug, np.zeros_like(rug)], 2).astype('f4'); orm[~msk] = (1, 0.85, 0)
    nm = np.zeros((S, S, 3), 'f4') + np.array([0.5, 0.5, 1.0], 'f4')
    if sauver:
        for n, a in (('albedo', alb), ('emission', em3), ('orm', orm), ('normal', nm)): K.save(np.clip(a, 0, 1), K.T9D + '\\chr_fantassin_v12_tete_%s.png' % n)
    yeux(ref, emim)
    # ---- oreilles : teintes prises autour de leur attache (cote sain = peau, cote consume = ce que la v9 y montrait)
    pres = (np.abs(Y - O.CENTRE[0]) < 3.2) & (np.abs(Z - O.CENTRE[1]) < 4.2) & (ax > 5.0) & msk & (cu < 0.2)
    ps = np.median(col[pres & ~cons], axis=0) if (pres & ~cons).sum() > 50 else med; pc = np.median(col[pres & cons], axis=0) if (pres & cons).sum() > 50 else np.array([0.12, 0.2, 0.26], 'f4')
    ps = med * REGL['gain'] * np.array(REGL['chaud'], 'f4') * 0.97
    O.peindre('OREILLE10_R', ps, ps * np.array([0.42, 0.27, 0.25], 'f4')); O.peindre('OREILLE10_L', pc * 1.35, pc * 0.35, consume=True)
    return dict(S=S, texels=int(msk.sum()), projete=round(float((wf > 0.5).sum() / max(msk.sum(), 1)), 3), consume=round(float(cons.sum() / max(msk.sum(), 1)), 3))
IRIS = dict(x=503, y=579, r=22.5)        # iris de l'oeil sain sur le dessin (px)
def yeux(ref=None, emim=None, T=256):
    """Textures des globes (UV = x, z normalises dans l'empreinte de l'ellipsoide). Oeil consume : le dessin projete (lueur).
    Oeil sain : sclere grisee, iris brun a limbe sombre et pupille poses a la place de l'iris du dessin, ombre de la paupiere haute ;
    pas de reflet peint."""
    if ref is None: ref, _, _, emim = reference()
    Q = K.co(bpy.data.objects['H9']) * 100; cx, cy, cz = F.centre_oeil(Q); E = F.OEIL
    v, u = np.mgrid[0:T, 0:T].astype('f4'); u = (u + 0.5) / T * 2 - 1; v = 1 - (v + 0.5) / T * 2
    for n, sg in (('R', -1), ('L', 1)):
        x = sg * cx + u * E['rx']; z = cz + v * E['rz']; px = F.MID + x / F.S; py = F.PY_YEUX - (z - F.Z_YEUX) / F.S
        if sg > 0:
            K.save(np.clip(samp(ref, px, py), 0, 1), K.T9D + '\\chr_fantassin_v12_oeil_%s.png' % n)
        else:
            d = np.hypot(px - IRIS['x'], py - IRIS['y']) / IRIS['r']; ang = np.arctan2(py - IRIS['y'], px - IRIS['x'])
            scl = np.array([0.56, 0.52, 0.51], 'f4') * (1 - 0.30 * sm(0.0, 3.2, d))[..., None]           # sclere, plus sombre vers les coins
            fib = 0.5 + 0.5 * np.sin(ang * 23 + 4 * d) * np.sin(ang * 7); iris = (np.array([0.30, 0.17, 0.09], 'f4') * (1 - sm(0.0, 1.0, d))[..., None]
                   + np.array([0.40, 0.24, 0.13], 'f4') * sm(0.0, 1.0, d)[..., None]) * (0.85 + 0.25 * fib * sm(0.4, 0.8, d))[..., None]
            iris = iris * (1 - 0.75 * sm(0.80, 1.0, d))[..., None]                                          # limbe sombre
            c = np.where((d < 1.0)[..., None], iris, scl); c = c * (1 - sm(1.06, 0.98, d) * sm(0.92, 1.0, d) * 0.5)[..., None]
            c = np.where((d < 0.40)[..., None], np.array([0.025, 0.02, 0.02], 'f4'), c)                  # pupille
            om = sm(IRIS['y'] + 2, IRIS['y'] - 14, py); c = c * (1 - 0.62 * om)[..., None]                # ombre de la paupiere haute
            K.save(np.clip(c, 0, 1), K.T9D + '\\chr_fantassin_v12_oeil_%s.png' % n)
        cc = samp(ref, px, py); e = np.clip((np.maximum(cc[..., 1], cc[..., 2]) - 0.35) / 0.40, 0, 1)   # lueur de l'oeil consume : coeur presque blanc compris
        K.save(np.stack([e * 0.25, e, e * 0.97], 2), K.T9D + '\\chr_fantassin_v12_oeil_%s_emission.png' % n)
