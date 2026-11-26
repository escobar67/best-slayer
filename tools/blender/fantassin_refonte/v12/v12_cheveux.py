"""Tete v12 : la VRAIE COUPE du dessin, en groupes de meches sculptes (retour v11 : « un palmier », liseres bleus a retirer).
Un groupe = une nappe epaisse a plis (K cretes separees par des vallees) qui suit une ligne de coupe posee a la main sur le crane,
puis se divise en K pointes effilees qui s'ecartent et se recourbent (crochet vers l'exterieur et le haut). La nappe est bombee en
travers (le centre a la hauteur voulue, les bords redescendent vers le crane) et fermee dessous : c'est un volume, pas une feuille.
Coupe : raie cote consume (x = +2,2 cm) ; dessus = grandes nappes qui montent de la raie et partent vers le cote sain et l'arriere ;
frange diagonale de la raie vers la tempe saine, au-dessus du sourcil (oeil sain degage), meche centrale entre les yeux ;
pattes longues devant les oreilles jusqu'a la machoire, meches derriere les oreilles, dos et nuque en deux etages.
Point de passage = (azimut, elevation, decollement) : point du crane vu du centre C0 dans cette direction, decolle de l cm.
Azimut : 0 = devant, +90 = cote consume (+X), -90 = cote sain, 180 = derriere. Elevation : 0 = horizontale de C0, 90 = sommet.
Reperes : sourcil el -6, oeil el -15 (az 23), haut de l'oreille el -22 (az 91 a 118), angle de machoire el -60.
Repere : cm, Z haut, visage vers -Y. Budget : <= 3 500 triangles. Couleur : brun chaud, AUCUN bleu (ni albedo ni emission)."""
import bpy, bmesh, math, zlib, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v12pc as K, v12_forme as F
NOM = 'Cheveux12'
C0 = F.C0
TETE = ('H9_LO', 'OREILLE10_R', 'OREILLE10_L')
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def direction(az, el):
    a, e = math.radians(az), math.radians(el); return np.array([math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e)])
def T(x, y, l=0.0, h=7.0):
    """Point du dessus du crane a la verticale approximative de (x, y) : converti en (azimut, elevation, decollement)."""
    r = math.hypot(x, y - C0[1]); return (math.degrees(math.atan2(x, -(y - C0[1]))), math.degrees(math.atan2(h, r)), l)
def arbre(noms=TETE):
    V = []; P = []
    for n in noms:
        o = bpy.data.objects.get(n)
        if o is None: continue
        b = len(V); M = o.matrix_world; V += [M @ v.co for v in o.data.vertices]; P += [tuple(b + i for i in p.vertices) for p in o.data.polygons]
    return BVHTree.FromPolygons(V, P)
def crane(bvh, az, el, l=0.0):
    """Point de la surface de la tete dans la direction (az, el) depuis C0, decolle de l cm (normale et rayon melanges).
    Rayon tire du centre vers l'exterieur : les elevations basses sortent par la joue / la nuque, jamais par les epaules."""
    d = direction(az, el); h = bvh.ray_cast(Vector((C0 / 100).tolist()), Vector(d.tolist()), 0.6)
    if h[0] is None: return C0 + d * (8.0 + l)
    n = np.array(h[1]); n = n if n @ d > 0 else -n; u = n + d; u /= np.linalg.norm(u) + 1e-9; return np.array(h[0]) * 100 + u * l
def pres(bvh, p):
    """Point le plus proche de la tete : (point cm, normale, distance signee cm)."""
    r = bvh.find_nearest(Vector((np.asarray(p) / 100).tolist()))
    if r[0] is None: return np.asarray(p), np.array([0, 0, 1.0]), 9.0
    q = np.array(r[0]) * 100; n = np.array(r[1]); d = np.asarray(p) - q; dist = float(np.linalg.norm(d))
    if dist > 0.3: n2 = d / dist; n = n2 if n2 @ n > 0 else n
    return q, n, float(d @ n)
# ---------------------------------------------------------------- table des groupes (la coupe)
G = []
def grp(nom, pts, W, k, fan=0.3, hook=1.2, hz=0.5, seg=(4, 3), th=0.35, tip=4.0, dome=0.55, sweep=0.0, curl=0.0):
    G.append(dict(nom=nom, pts=pts, W=W, k=k, fan=fan, hook=hook, hz=hz, seg=seg, th=th, tip=tip, dome=dome, sweep=sweep, curl=curl))
RAIE = 2.2
def table():
    """sweep : onde laterale en S le long du groupe (cm) ; curl : crochet lateral des pointes (cm). Signe + = vers l'arriere pour les
    groupes du cote sain et du dessus cote sain, vers l'avant pour ceux du cote consume (cote = tangente x normale)."""
    G.clear()
    # ---- COTES (etage bas, il donne la largeur de la coupe) : 4 nappes par cote, racines hautes, elles gonflent puis retombent.
    #      patte devant l'oreille jusqu'a la machoire ; nappe au-dessus de l'oreille (pointes relevees) ; derriere l'oreille ; arriere-cote
    for s in (-1, 1):
        b = -s                                                                                     # + = vers l'arriere
        grp('S1%+d' % s, [(s * 70, 46, 0), (s * 69, 30, 2.4), (s * 68, 12, 3.0), (s * 69, -8, 2.4), (s * 71, -26, 1.7), (s * 73, -42, 1.4), (s * 75, -53, 1.7)], 4.8, 3, fan=0.25, hook=1.3, hz=0.35, seg=(5, 3), sweep=0.52 * b, curl=-1.04 * b)
        grp('S2%+d' % s, [(s * 94, 54, 0), (s * 94, 38, 2.6), (s * 95, 22, 3.6), (s * 97, 8, 3.6), (s * 100, -8, 3.1), (s * 103, -22, 3.3)], 6.2, 3, hook=1.8, hz=0.7, sweep=0.45 * b, curl=1.17 * b)
        grp('S3%+d' % s, [(s * 114, 50, 0), (s * 116, 34, 2.6), (s * 119, 16, 3.4), (s * 123, -4, 3.0), (s * 127, -24, 2.3), (s * 130, -40, 2.0), (s * 132, -52, 2.5)], 5.2, 3, fan=0.25, hook=1.4, hz=0.35, seg=(5, 3), sweep=-0.59 * b, curl=1.17 * b)
        grp('S4%+d' % s, [(s * 138, 54, 0), (s * 140, 38, 2.6), (s * 143, 20, 3.4), (s * 147, 2, 3.2), (s * 150, -14, 3.0), (s * 152, -28, 3.4)], 5.6, 3, hook=1.6, hz=0.5, sweep=0.52 * b, curl=-1.04 * b)
    # ---- DOS : etage haut (occiput), puis NUQUE jusqu'au haut du cou ; lignes en biais et ondes pour casser le rideau
    grp('D1', [(166, 50, 0), (168, 34, 2.6), (171, 18, 3.2), (175, 2, 3.2), (178, -14, 3.0), (180, -27, 3.4)], 6.2, 3, hook=1.6, sweep=0.59, curl=-1.17)
    grp('D2', [(-164, 44, 0), (-166, 28, 2.4), (-169, 12, 2.9), (-173, -4, 2.9), (-176, -18, 2.7), (-178, -30, 3.1)], 6.0, 3, hook=1.4, sweep=-0.5, curl=1.0)
    grp('N1', [(-174, 10, 0), (-177, -12, 1.6), (180, -28, 1.8), (176, -41, 1.7), (173, -52, 1.7), (171, -60, 1.8), (170, -65, 2.6)], 5.8, 3, fan=0.25, hook=1.1, hz=0.35, sweep=-0.52, curl=1.04)
    for s in (-1, 1): grp('N2%+d' % s, [(s * 150, 0, 0), (s * 151, -16, 1.5), (s * 153, -30, 1.8), (s * 156, -43, 1.7), (s * 158, -53, 1.7), (s * 159, -61, 2.5)], 5.4, 3, fan=0.25, hook=1.1, hz=0.35, sweep=0.52 * s, curl=-1.04 * s)
    # ---- DESSUS, cote sain : grandes vagues qui naissent sur la raie, montent (volume du sommet), passent par-dessus le crane et
    #      viennent se poser sur l'etage des cotes, pointes relevees ; A3 / A4 : couronne et arriere, elles retombent sur le dos
    grp('A0', [T(RAIE + 0.6, -9.4), T(1.4, -8.2, 3.0), T(0.4, -5.2, 5.0), T(-0.6, -1.6, 5.6), T(-1.0, 1.8, 5.2), (-172, 60, 5.4)], 5.6, 3, hook=1.2, hz=1.0, seg=(5, 3), dome=0.45, sweep=0.5, curl=0.3)
    grp('A1', [T(RAIE + 0.9, -8.8), T(0.6, -8.7, 2.9), T(-2.8, -7.8, 5.2), (-54, 56, 5.6), (-66, 46, 5.4), (-74, 37, 5.2), (-80, 29, 5.8)], 6.8, 4, hook=3.6, hz=2.6, seg=(5, 3), dome=0.45, sweep=0.5, curl=1.3)
    grp('A2', [T(RAIE + 0.9, -5.0), T(0.4, -4.6, 3.1), T(-3.2, -3.2, 5.3), (-100, 56, 5.6), (-110, 46, 5.4), (-117, 37, 5.2), (-122, 29, 5.8)], 6.8, 4, hook=3.6, hz=2.6, seg=(5, 3), dome=0.45, sweep=-0.5, curl=1.4)
    grp('A3', [T(RAIE + 0.7, -1.0), T(0.2, 0.4, 3.0), (-144, 66, 3.8), (-150, 52, 4.2), (-155, 38, 4.2), (-159, 24, 4.0), (-162, 10, 4.0), (-164, 0, 4.4)], 6.6, 4, hook=1.3, hz=0.6, seg=(5, 3), dome=0.45, sweep=0.5, curl=-1.2)
    grp('A4', [T(1.6, 1.6), (170, 72, 2.8), (175, 56, 3.6), (178, 42, 4.0), (-179, 28, 4.0), (-177, 14, 3.8), (-176, 4, 4.2)], 6.2, 4, hook=1.3, hz=0.6, seg=(5, 3), dome=0.45, sweep=-0.5, curl=1.2)
    # ---- DESSUS, cote consume : de la raie vers le cote consume, pointes relevees ; B3 retombe vers l'arriere
    grp('B1', [T(RAIE - 0.2, -8.4), T(4.0, -8.0, 2.2), (46, 56, 4.2), (58, 46, 4.8), (66, 37, 4.8), (71, 29, 5.4)], 5.6, 3, hook=3.6, hz=2.6, dome=0.45, sweep=-0.4, curl=-1.2)
    grp('B2', [T(RAIE - 0.2, -4.2), T(4.6, -3.6, 2.2), (99, 56, 4.2), (105, 46, 4.8), (109, 37, 4.8), (112, 29, 5.4)], 6.2, 4, hook=3.6, hz=2.6, dome=0.45, sweep=0.4, curl=-1.3)
    grp('B3', [T(RAIE - 0.2, 0.2), (134, 68, 2.6), (141, 52, 3.4), (145, 38, 4.0), (148, 24, 4.0), (150, 10, 4.0), (151, 0, 4.4)], 6.2, 3, hook=1.3, hz=0.6, seg=(5, 3), dome=0.45, sweep=-0.5, curl=1.2)
    # ---- FRANGE : grande diagonale raie -> tempe saine (bord bas au ras du sourcil, oeil sain degage), meche centrale entre les yeux,
    #      frange plus courte cote consume
    grp('F1', [T(RAIE + 0.2, -10.2), (4, 34, 1.8), (-12, 25, 2.4), (-28, 14, 2.5), (-44, 4, 2.3), (-57, -5, 2.7)], 6.6, 4, fan=0.25, hook=0.8, hz=0.3, seg=(5, 3), sweep=-0.5, curl=1.0)
    grp('F2', [T(RAIE, -10.6), (10, 30, 1.6), (7, 16, 2.0), (3, 3, 1.8), (0, -8, 1.4), (-1, -15, 1.6)], 2.8, 2, fan=0.3, hook=0.4, hz=0.0, tip=3.0, sweep=0.4, curl=-0.8)
    grp('F3', [T(RAIE + 1.0, -9.8), (30, 32, 1.8), (44, 22, 2.4), (54, 11, 2.5), (60, 1, 2.3), (64, -8, 2.7)], 4.6, 3, fan=0.25, hook=0.8, hz=0.3, sweep=0.5, curl=-1.0)
    return G
# ---------------------------------------------------------------- geometrie
def courbe(P, n):
    """Catmull-Rom par les points de passage, n + 1 points regulierement espaces en longueur."""
    P = np.array(P, 'f8'); Q = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]]); out = []
    for i in range(len(P) - 1):
        p0, p1, p2, p3 = Q[i:i + 4]
        for t in np.linspace(0, 1, 16, endpoint=False):
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    out.append(P[-1]); C = np.array(out); d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))])
    s = np.linspace(0, d[-1], n + 1); return np.stack([np.interp(s, d, C[:, k]) for k in range(3)], 1), d[-1]
NF = 48
def _repere(C, bvh):
    Tg = np.gradient(C, axis=0); Tg /= np.linalg.norm(Tg, axis=1, keepdims=True) + 1e-9; U = []; S = []; D = []; up = None
    for i in range(len(C)):
        q, n, d = pres(bvh, C[i]); D.append(d); u = n if up is None else 0.65 * up + 0.35 * n
        u = u - (u @ Tg[i]) * Tg[i]; up = u / (np.linalg.norm(u) + 1e-9); sd = np.cross(Tg[i], up); sd /= np.linalg.norm(sd) + 1e-9; U.append(up); S.append(sd)
    return Tg, np.array(U), np.array(S), np.array(D)
def ligne(g, bvh):
    """Ligne de coupe fine du groupe : centres, tangentes, normales (lissees), cotes, decollement du centre.
    Apres les points de passage : onde laterale en S (sweep), crochet lateral des pointes (curl), crochet vers l'exterieur et le haut (hook)."""
    P = [crane(bvh, a, e, l if k else 0.0) for k, (a, e, l) in enumerate(g['pts'])]; C, L = courbe(P, NF); t = np.linspace(0, 1, NF + 1)
    Tg, U, S, D = _repere(C, bvh)
    C = C + S * (g['sweep'] * np.sin(2 * math.pi * t) * sm(0.0, 0.25, t) + g['curl'] * np.clip((t - 0.50) / 0.50, 0, 1) ** 2)[:, None]
    r = C - C0; r /= np.linalg.norm(r, axis=1, keepdims=True) + 1e-9; hd = r * 0.75 + np.array([0, 0, g['hz']]); hd /= np.linalg.norm(hd, axis=1, keepdims=True)
    C = C + hd * (g['hook'] * np.clip((t - 0.50) / 0.50, 0, 1) ** 2)[:, None]
    Tg, U, S, D = _repere(C, bvh); L = float(np.linalg.norm(np.diff(C, axis=0), axis=1).sum())
    return dict(C=C, T=Tg, U=U, S=S, D=D, t=t, L=L)
def _at(Ln, t, k): return np.array([np.interp(t, Ln['t'], Ln[k][:, i]) for i in range(3)]) if Ln[k].ndim == 2 else float(np.interp(t, Ln['t'], Ln[k]))
def groupe(bm, uvl, g, bvh):
    rng = np.random.default_rng(zlib.crc32(g['nom'].encode())); Ln = ligne(g, bvh); k = g['k']; W = g['W']; ns, nt = g['seg']; ts = 1.0 - float(np.clip(g['tip'] / Ln['L'], 0.18, 0.42)); n0 = 0
    var0 = int(rng.integers(0, 4)); rh = min(0.60, 0.28 * W / k)
    lw = rng.uniform(0.7, 1.3, k); ub = np.concatenate([[0], np.cumsum(lw)]) / lw.sum() - 0.5; cs = 1.0 if g['curl'] >= 0 else -1.0                                       # hauteur des cretes
    def poser(t, off, h, hug, mini=0.06):
        """Point a t, decale de off cm en travers, a h cm au-dessus de la tete. hug = 1 : la hauteur est mesuree depuis la tete (la
        nappe epouse le crane) ; hug = 0 : depuis la ligne du groupe (pointes libres). Correction le long d'une normale melangee
        (tete + repere lisse du groupe) pour ne pas froisser. Garde : jamais a moins de mini cm de la tete."""
        c = _at(Ln, t, 'C'); s = _at(Ln, t, 'S'); s /= np.linalg.norm(s) + 1e-9; u = _at(Ln, t, 'U'); u /= np.linalg.norm(u) + 1e-9
        p = c + s * off; q, n, d = pres(bvh, p); m = n + u; m /= np.linalg.norm(m) + 1e-9
        p = p + m * (h - d) * hug + u * (h - _at(Ln, t, 'D')) * (1 - hug)
        if mini is not None:
            q, n, d = pres(bvh, p)
            if d < mini: p = p + n * (mini - d)
        return p
    def vert(p): return bm.verts.new((np.asarray(p) / 100).tolist())
    def face(vs, uvs):
        nonlocal n0
        v2 = []; u2 = []
        for v, q in zip(vs, uvs):
            if v not in v2: v2.append(v); u2.append(q)
        if len(v2) < 3: return
        try: f = bm.faces.new(v2)
        except ValueError: return
        f.smooth = True; n0 += len(v2) - 2
        for l, q in zip(f.loops, u2): l[uvl].uv = q
    def uvs(kk, a, tt): return ((var0 + kk) % 4 * 0.2 + 0.012 + 0.176 * a, 0.02 + 0.96 * tt)
    def uvd(a, tt): return (0.815 + 0.17 * a, 0.02 + 0.96 * tt)
    # ---- nappe : anneaux de 2k + 1 sommets (vallee, crete, vallee, ...) + 2 sommets de dessous
    R = []; B = []; TT = np.linspace(0, ts, ns + 1)
    for t in TT:
        f = sm(0.0, 0.5, t / ts); Wt = W * (0.55 + 0.45 * f); dc = max(_at(Ln, t, 'D'), 0.0); row = []
        for j in range(2 * k + 1):
            u = ub[j // 2] if j % 2 == 0 else 0.5 * (ub[j // 2] + ub[j // 2 + 1])
            h = dc * (1 - g['dome'] * (2 * u) ** 2) + (rh * f if j % 2 else (-0.10 * f if 0 < j < 2 * k else 0.0)) + (0.05 if t > 0 else -0.15)
            row.append(vert(poser(t, u * Wt, h, 1.0, 0.06 if t > 0 else None)))
        e = dc * (1 - g['dome']) - g['th'] * f
        R.append(row); B.append([vert(poser(t, -0.5 * Wt, max(e, -0.1), 1.0, None)), vert(poser(t, 0.5 * Wt, max(e, -0.1), 1.0, None))])
    for i in range(ns):
        a, b = R[i], R[i + 1]; t0, t1 = TT[i], TT[i + 1]
        for j in range(2 * k):
            kk = j // 2; x0, x1 = (0.0, 0.5) if j % 2 == 0 else (0.5, 1.0)
            face([a[j], a[j + 1], b[j + 1], b[j]], [uvs(kk, x0, t0), uvs(kk, x1, t0), uvs(kk, x1, t1), uvs(kk, x0, t1)])
        face([B[i][0], a[0], b[0], B[i + 1][0]], [uvd(0.0, t0), uvd(0.3, t0), uvd(0.3, t1), uvd(0.0, t1)])
        face([a[-1], B[i][1], B[i + 1][1], b[-1]], [uvd(0.7, t0), uvd(1.0, t0), uvd(1.0, t1), uvd(0.7, t1)])
        face([B[i][1], B[i][0], B[i + 1][0], B[i + 1][1]], [uvd(1.0, t0), uvd(0.0, t0), uvd(0.0, t1), uvd(1.0, t1)])
    face([B[ns][0], B[ns][1]] + [R[ns][j] for j in range(2 * k, -1, -2)], [uvd(0.5, ts)] * (k + 3))        # fond de la nappe, sous les pointes
    # ---- pointes : chaque crete continue seule, s'ecarte, s'effile et se recourbe
    Wt = W; ordre = rng.permutation(k)
    for kk in range(k):
        uc = 0.5 * (ub[kk] + ub[kk + 1]); tau = ts + (1.0 - ts) * (1.0 - 0.5 * ordre[kk] / max(k - 1, 1) * rng.uniform(0.6, 1.0)); hw0 = Wt * (ub[kk + 1] - ub[kk]) / 2.0
        dev = cs * 0.3 + rng.uniform(-0.3, 0.3); hk = rng.uniform(0.0, 0.3) * g['hook']; prev = [R[ns][2 * kk], R[ns][2 * kk + 1], R[ns][2 * kk + 2]]; tp = ts
        for j in range(1, nt + 1):
            s = j / nt; t = ts + s * (tau - ts); off = uc * Wt * (1 + g['fan'] * s ** 1.3) + dev * s * s; hw = hw0 * (1 - s ** 2.2) * (1.0 + 0.25 * g['fan'] * s)
            dc = max(_at(Ln, t, 'D'), 0.0) * (1 - g['dome'] * (2 * uc) ** 2 * (1 - s)) + hk * s * s; hug = 1.0 - sm(0.0, 0.8, s)
            if j == nt: p = vert(poser(t, off, dc + 0.05, hug, 0.10)); cur = [p, p, p]
            else: cur = [vert(poser(t, off - hw, dc - 0.05, hug, 0.10)), vert(poser(t, off, dc + 0.05 + rh * (1 - 0.5 * s), hug, 0.10)), vert(poser(t, off + hw, dc - 0.05, hug, 0.10))]
            face([prev[0], prev[1], cur[1], cur[0]], [uvs(kk, 0.0, tp), uvs(kk, 0.5, tp), uvs(kk, 0.5, t), uvs(kk, 0.0, t)])
            face([prev[1], prev[2], cur[2], cur[1]], [uvs(kk, 0.5, tp), uvs(kk, 1.0, tp), uvs(kk, 1.0, t), uvs(kk, 0.5, t)])
            face([prev[2], prev[0], cur[0], cur[2]], [uvd(1.0, tp), uvd(0.0, tp), uvd(0.0, t), uvd(1.0, t)])
            prev = cur; tp = t
    return n0
AZ_NAPPE = (0, 24, 45, 60, 72, 82, 100, 122, 138, 152)
DEC_NAPPE = (0.10, 0.35, 0.60, 0.70, 0.70)
def nappe(bm, uvl, bvh):
    """Coque de cheveux qui epouse le crane : du bord d'implantation (F.ligne, en dents) au sommet. Aucun vide possible dessous."""
    az = [a for a in AZ_NAPPE] + [180] + [-a for a in AZ_NAPPE[:0:-1]]; nel = len(DEC_NAPPE) - 1; V = {}; n0 = 0
    top = bm.verts.new((crane(bvh, 0, 90, DEC_NAPPE[-1]) / 100).tolist())
    for k, a in enumerate(az):
        e0 = float(F.ligne(a)) + (2.5 if k % 2 else -2.5)
        for r in range(nel + 1):
            el = e0 + (86.0 - e0) * (r / nel) ** 0.9; V[(r, k)] = bm.verts.new((crane(bvh, a, el, DEC_NAPPE[r]) / 100).tolist())
    def face(vs, rs, ks):
        nonlocal n0
        f = bm.faces.new(vs); f.smooth = True; n0 += len(vs) - 2
        for l, r, k in zip(f.loops, rs, ks): l[uvl].uv = (0.85 + 0.10 * (k % 2), 0.60 - 0.50 * r / (nel + 1))
    n = len(az)
    for k in range(n):
        k1 = (k + 1) % n; face([top, V[(nel, k1)], V[(nel, k)]], [nel + 1, nel, nel], [k, k + 1, k])
        for r in range(nel): face([V[(r, k)], V[(r, k1)], V[(r + 1, k1)], V[(r + 1, k)]], [r, r, r + 1, r + 1], [k, k + 1, k + 1, k])
    return n0
def construire(tete='H9_LO', seuls=None):
    if NOM in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[NOM])
    bvh0 = arbre((tete,)); bvh = bvh0; table()
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap'); nc = nappe(bm, uvl, bvh0); n = nc; det = {}
    for g in G:
        if seuls and g['nom'][0] not in seuls: continue
        m = groupe(bm, uvl, g, bvh); det[g['nom']] = m; n += m
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bmesh.ops.triangulate(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(NOM); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(NOM, me); bpy.context.scene.collection.objects.link(o)
    return dict(groupes=len(det), meches=sum(g['k'] for g in G), nappe=nc, tris=len(me.polygons), detail=det)
# ---------------------------------------------------------------- couleur : brun chaud, aucun bleu
RACINE = np.array([0.064, 0.036, 0.028], 'f4'); MILIEU = np.array([0.145, 0.082, 0.057], 'f4'); POINTE = np.array([0.205, 0.123, 0.085], 'f4'); REFLET = np.array([0.105, 0.065, 0.043], 'f4')
def texture(W=1024, H=512, seed=3):
    """5 colonnes : 4 variantes d'une meche (sombre dans les vallees, claire sur la crete, fibres le long de la meche, racine sombre,
    pointe un peu plus claire, reflet brun doux), 1 colonne sombre (dessous, tranches, nappe du crane). Opaque. Brun chaud uniquement."""
    rng = np.random.default_rng(seed); cw = W // 5; a = np.zeros((H, W, 4), 'f4'); v = (1 - (np.arange(H) + 0.5) / H)[:, None]; u = ((np.arange(cw) + 0.5) / cw)[None, :]
    bord = np.abs(2 * u - 1)
    for j in range(5):
        s = np.zeros((H, cw))
        for _ in range(6):
            f = rng.uniform(2.0, 9.0); ph = rng.uniform(0, 6.28); gg = rng.uniform(0.3, 1.0); s = s + np.sin(2 * math.pi * (f * u + 0.06 * np.sin(2 * math.pi * (gg * v + ph))) + ph) / 6
        nb = rng.integers(3, 6); sep = np.abs(np.sin(math.pi * (nb * u + 0.04 * np.sin(2 * math.pi * (v * 0.7 + j * 0.3)) + 0.13 * j))); trait = sm(0.14, 0.0, sep) * sm(0.04, 0.3, v)
        base = RACINE + (MILIEU - RACINE) * sm(0.0, 0.40, v)[..., None] + (POINTE - MILIEU) * sm(0.50, 1.0, v)[..., None]
        if j < 4:
            col = base * (1 + 0.13 * s[..., None]) * (1 - 0.12 * trait[..., None]) * (1 - 0.55 * sm(0.30, 1.0, bord))[..., None]
            refl = np.exp(-((v - 0.42 - 0.06 * np.sin(4 * u + j)) / 0.13) ** 2) * (0.5 + 0.5 * s) * (1 - bord ** 2)
            col = col + refl[..., None] * REFLET
        else:
            col = (RACINE * 0.80 + (MILIEU * 0.50 - RACINE * 0.80) * sm(0.0, 0.8, v)[..., None]) * (1 + 0.22 * s[..., None]) * (1 - 0.30 * trait[..., None])
        a[:, j * cw:(j + 1) * cw, :3] = np.clip(col, 0, 1); a[:, j * cw:(j + 1) * cw, 3] = 1.0
    a[:, 5 * cw:, :3] = a[:, 5 * cw - 1:5 * cw, :3]; a[..., 3] = 1.0
    p = K.T9D + '\\chr_fantassin_v12_cheveux.png'; K.save(a, p); return p
def bleu_texture():
    """Controle : part des texels de la texture de cheveux ou le bleu depasse le rouge (doit etre 0)."""
    a = K.img(K.T9D + '\\chr_fantassin_v12_cheveux.png'); return dict(texels_bleus=int((a[..., 2] > a[..., 0]).sum()), b_sur_r_max=round(float((a[..., 2] / np.maximum(a[..., 0], 1e-4)).max()), 3))
def materiau():
    o = bpy.data.objects[NOM]; m = bpy.data.materials.get('M12_CHEVEUX') or bpy.data.materials.new('M12_CHEVEUX'); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    old = bpy.data.images.get('v12_cheveux')
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(K.T9D + '\\chr_fantassin_v12_cheveux.png'); im.name = 'v12_cheveux'
    t = nt.nodes.new('ShaderNodeTexImage'); t.image = im; nt.links.new(t.outputs[0], b.inputs['Base Color'])
    b.inputs['Roughness'].default_value = 0.62; b.inputs['Specular IOR Level'].default_value = 0.22; b.inputs['Emission Strength'].default_value = 0.0
    m.use_backface_culling = False
    o.data.materials.clear(); o.data.materials.append(m); return m.name
def controle():
    """Mesures : part de l'ouverture de l'oeil sain cachee par les cheveux vue de face ; part du pavillon cachee vue de cote ;
    etendue de la chevelure ; vide maximal entre la nappe et le crane."""
    dg = bpy.context.evaluated_depsgraph_get(); o = bpy.data.objects[NOM]; bv = BVHTree.FromObject(o, dg); r = {}
    n = c = 0
    for x in np.linspace(-5.3, -2.0, 23):
        for z in np.linspace(166.9, 168.2, 9):
            n += 1; c += bv.ray_cast(Vector((x / 100, -0.40, z / 100)), Vector((0, 1, 0)), 0.30)[0] is not None
    r['oeil_sain_cache_%'] = round(100 * c / n, 1)
    for nom, sg in (('oreille_saine', -1), ('oreille_consumee', 1)):
        n = c = 0
        for y in np.linspace(-3.6, -1.0, 13):
            for z in np.linspace(162.6, 167.0, 15):
                n += 1; c += bv.ray_cast(Vector((sg * 0.40, y / 100, z / 100)), Vector((-sg, 0, 0)), 0.31)[0] is not None
        r[nom + '_cachee_%'] = round(100 * c / n, 1)
    P = K.co(o) * 100; r['x'] = (round(float(P[:, 0].min()), 1), round(float(P[:, 0].max()), 1)); r['z'] = (round(float(P[:, 2].min()), 1), round(float(P[:, 2].max()), 1)); r['y'] = (round(float(P[:, 1].min()), 1), round(float(P[:, 1].max()), 1))
    r['tris'] = len(o.data.polygons); r['nappe_max_cm'] = max(DEC_NAPPE); return r
