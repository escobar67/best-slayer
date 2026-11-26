"""Tete v11 : cheveux qui NAISSENT du crane (retour v10 : « touffe posee au-dessus, ballon en dessous »).
Tout est exprime par rapport a la surface reelle du crane : un point de passage = (azimut, elevation, decollement), c'est-a-dire le
point du crane vu depuis le centre C0 dans cette direction, decolle de l cm le long de la normale. La racine de chaque meche est
A decollement 0 (enfoncee de 0,15 cm) ; la meche epouse le crane, s'en eloigne, puis sa pointe se releve en crochet.
- nappe : coque qui epouse le crane (0,1 cm au bord, 0,7 cm au sommet), bord bas en dents = ligne d'implantation F.LIGNE ;
  elle remplace la calotte ellipsoidale de la v10 (c'etait le « ballon ») ;
- 44 meches en tuiles : nuque, tour bas, dessus des oreilles, pattes, tour haut, couronne, dessus (raie cote consume), frange, epis.
Azimut : 0 = devant, +90 = cote consume (+X), -90 = cote sain, 180 = derriere. Elevation : 0 = horizontale de C0, 90 = sommet.
Repere : cm, Z haut, visage vers -Y. Budget : <= 3 500 triangles."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v11pc as K, v11_forme as F
NOM = 'Cheveux11'
C0 = F.C0
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def direction(az, el):
    a, e = math.radians(az), math.radians(el); return np.array([math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e)])
def T(x, y, l=0.0, h=7.0):
    """Point du dessus du crane a la verticale approximative de (x, y) : converti en (azimut, elevation, decollement)."""
    r = math.hypot(x, y - C0[1]); return (math.degrees(math.atan2(x, -(y - C0[1]))), math.degrees(math.atan2(h, r)), l)
def crane(bvh, az, el, l=0.0):
    """Point de la surface de la tete dans la direction (az, el) depuis C0, decolle de l cm (normale et rayon melanges)."""
    d = direction(az, el); h = bvh.ray_cast(Vector(((C0 + d * 40) / 100).tolist()), Vector((-d).tolist()), 0.6)
    if h[0] is None: return C0 + d * (8.0 + l)
    n = np.array(h[1]); u = n + d; u /= np.linalg.norm(u) + 1e-9; return np.array(h[0]) * 100 + u * l
# ---------------------------------------------------------------- table des meches
M = []
def add(nom, pts, w, var, seg=7): M.append((nom, pts, w, var, seg))
def cote(a, s): return s * a if a not in (0, 180) else a
def table():
    M.clear()
    # ---- nuque : racines sur l'arriere du crane, descendent contre le cou, pointe qui s'ecarte
    for i, a in enumerate((180, 160, -160)):
        s = 1 if a >= 0 else -1; A = abs(a)
        add('N%d' % i, [(s * A, 4, 0), (s * (A + 3), -15, 0.7), (s * (A - 2), -31, 0.9), (s * (A + 1), -42, 1.4), (s * (A + 3), -50, 2.2)], 4.8, i % 4, 6)
    # ---- tour bas (derriere les oreilles et dos) : couche contre le crane, pointe en crochet vers l'exterieur
    for i, a in enumerate((170, -170, 149, -149, 137, -137)):
        s = 1 if a >= 0 else -1; A = abs(a)
        add('R%d' % i, [(s * A, 31, 0), (s * (A + 4), 14, 1.3), (s * (A + 1), -4, 1.9), (s * (A + 4), -18, 2.3), (s * (A + 5), -29, 2.9), (s * (A + 6), -36, 3.7)], 5.2 if A > 140 else 4.4, (i + 1) % 4)
    # ---- cotes : tempe, dessus des oreilles (s'arretent au-dessus du pavillon : oreilles degagees), patte devant l'oreille
    for s in (1, -1):
        add('G%d' % s, [(s * 80, 36, 0), (s * 83, 22, 1.3), (s * 85, 9, 2.0), (s * 88, -5, 2.5), (s * 92, -13, 3.0)], 5.2, 0 if s > 0 else 3)
        add('E%d' % s, [(s * 100, 33, 0), (s * 104, 19, 1.2), (s * 107, 6, 2.0), (s * 111, -7, 2.6), (s * 116, -14, 3.1)], 5.4, 2 if s > 0 else 0)
        add('E2%d' % s, [(s * 121, 33, 0), (s * 125, 19, 1.3), (s * 128, 5, 2.1), (s * 132, -8, 2.7), (s * 137, -16, 3.2)], 5.4, 3 if s > 0 else 1)
        add('P%d' % s, [(s * 63, 34, 0), (s * 60, 19, 1.2), (s * 62, 4, 1.5), (s * 66, -10, 1.2), (s * 70, -20, 1.0), (s * 72, -28, 1.3)], 4.6, 1 if s > 0 else 2, 6)
    # ---- tour haut : part de la couronne, gonfle (volume des cotes), retombe et se releve
    for i, a in enumerate((180, 146, -146, 112, -112, 79, -79)):
        s = 1 if a >= 0 else -1; A = abs(a)
        add('H%d' % i, [(s * A, 58, 0), (s * (A + 5), 43, 2.0), (s * (A + 8), 27, 3.2), (s * (A + 9), 14, 3.9), (s * (A + 10), 4, 4.6), (s * (A + 11), -3, 5.6)], 5.8, i % 4)
    # ---- couronne : vers l'arriere
    for i, a in enumerate((180, 157, -157)):
        s = 1 if a >= 0 else -1; A = abs(a)
        add('C%d' % i, [T(0.5 * s, 4.5), (s * A, 62, 2.0), (s * (A + 2), 45, 3.0), (s * (A + 2), 31, 3.6), (s * (A + 2), 21, 4.2), (s * (A + 2), 14, 5.2)], 6.0, (i + 2) % 4)
    # ---- dessus, cote sain : grandes meches en S parties de la raie (x = +1,5), couchees sur le crane, crochet au bord
    for i, (y, a) in enumerate(((-6.5, -62), (-3.0, -88), (0.5, -112), (3.5, -136))):
        add('A%d' % i, [T(1.5, y), T(-2.0, y - 0.8, 2.2), T(-5.2, y - 0.3, 3.2), (a, 38, 3.8), (a - 2, 27, 4.2), (a - 4, 18, 4.9), (a - 6, 11, 6.0)], 6.2, i % 4)
    # ---- dessus, cote consume
    for i, (y, a) in enumerate(((-6.5, 58), (-3.0, 84), (0.5, 110), (3.5, 136))):
        add('B%d' % i, [T(2.6, y), T(5.0, y, 1.9), (a, 42, 3.0), (a + 2, 30, 3.6), (a + 4, 21, 4.3), (a + 6, 14, 5.4)], 5.8, (i + 1) % 4)
    # ---- frange : F1 descend sur l'arete du nez, F2 tombe a l'exterieur de l'oeil sain, F3 / F7 s'arretent au-dessus du sourcil
    add('F5', [T(4.0, -9.0), (46, 30, 1.6), (58, 16, 2.0), (62, 5, 1.8), (66, -1, 2.7)], 4.4, 1)
    add('F4', [T(2.6, -10.5), (22, 29, 1.8), (34, 17, 2.2), (40, 8, 1.9), (38, 3, 2.7)], 4.4, 3)
    add('F6', [T(-2.5, -9.5), (-40, 31, 1.8), (-56, 19, 2.2), (-62, 8, 2.0), (-66, 2, 2.9)], 4.4, 0)
    add('F7', [T(-0.5, -10.0), (-22, 30, 1.9), (-36, 18, 2.3), (-42, 9, 2.1), (-40, 4, 2.9)], 4.0, 3)
    add('F2', [T(1.2, -9.5), (-12, 31, 1.8), (-31, 19, 2.2), (-45, 5, 1.8), (-47, -9, 1.2), (-44, -17, 1.5)], 4.2, 1, 8)
    add('F3', [T(1.4, -10.0), (-8, 29, 2.0), (-18, 15, 2.4), (-24, 7, 2.2), (-22, 2, 2.9)], 3.8, 2)
    add('F1', [T(1.6, -10.5), (6, 27, 1.6), (2, 13, 1.9), (-2, 1, 1.6), (-5, -9, 1.2), (-7, -16, 1.5)], 3.8, 0, 8)
    # ---- epis du sommet : montent au-dessus de la masse, pointes dressees
    add('U1', [T(1.5, -4.5), (-40, 72, 2.2), (-55, 62, 3.6), (-64, 54, 4.6), (-72, 47, 5.6)], 4.8, 1)
    add('U2', [T(2.0, -1.0), (150, 74, 2.0), (162, 64, 3.4), (170, 56, 4.4), (176, 49, 5.2)], 4.8, 2)
    add('U3', [T(2.6, -6.5), (40, 70, 2.0), (54, 60, 3.2), (63, 52, 4.2), (70, 45, 5.0)], 4.4, 0)
    return M
# courbure en S puis crochet (cm, signee) : amplitude par meche, tiree une fois pour toutes (graine fixe) ; frange : faible
def courbures(seed=11):
    rng = np.random.default_rng(seed); B = {}
    for k, m in enumerate(M):
        n = m[0]; b = rng.uniform(1.2, 2.2) * (1 if rng.random() < 0.5 else -1)
        if n[0] == 'F': b = 0.5 * np.sign(b)
        if n[0] in 'GEP': b = abs(b) * (0.6 if n[0] == 'P' else 1.0) * (1 if '-' in n else -1)     # cotes : la pointe part vers l'arriere et le haut
        B[n] = float(b)
    return B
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
def largeur(t, w0): return 0.92 * w0 * (0.80 + 0.20 * sm(0.0, 0.18, t)) * np.maximum(1 - t ** 2.6, 0)      # large jusqu'a mi-longueur, pointe en griffe
def degager(C, bvh, marge):
    """Aucun point de la meche (hors racine) ne passe sous la surface de la tete + marge."""
    C = C.copy()
    for i in range(1, len(C)):
        r = bvh.find_nearest(Vector((C[i] / 100).tolist()))
        if r[0] is None: continue
        p, n = np.array(r[0]) * 100, np.array(r[1]); d = float((C[i] - p) @ n)
        if d < marge[i]: C[i] = C[i] + n * (marge[i] - d)
    return C
def meche(bm, uvl, pts, w0, var, nseg, bvh, couche=0.0, courb=0.0):
    P = [crane(bvh, a, e, l if k else -0.15) for k, (a, e, l) in enumerate(pts)]
    C, L = courbe(P, nseg); t = np.linspace(0, 1, nseg + 1); w = largeur(t, w0); ep = 0.11 * w + 0.03
    if courb:                                                                        # S le long de la meche puis crochet lateral a la pointe
        Tg = np.gradient(C, axis=0); Tg /= np.linalg.norm(Tg, axis=1, keepdims=True) + 1e-9; rad = C - C0; lat = np.cross(Tg, rad); lat /= np.linalg.norm(lat, axis=1, keepdims=True) + 1e-9
        C = C + lat * (courb * min(L / 12.0, 1.2) * t ** 2.0)[:, None]
    C = degager(C, bvh, (0.35 * ep + 0.10 + 0.25 * couche) * sm(0.0, 0.3, t)); T_ = np.gradient(C, axis=0); T_ /= np.linalg.norm(T_, axis=1, keepdims=True) + 1e-9
    r0 = bvh.find_nearest(Vector((C[0] / 100).tolist())); up = np.array(r0[1]) if r0[0] is not None else C[0] - C0; R = []
    for i in range(nseg + 1):
        o = C[i] - C0; o = o - (o @ T_[i]) * T_[i]; u = up - (up @ T_[i]) * T_[i]       # transport parallele de la normale de la racine
        if np.linalg.norm(o) > 0.7 * np.linalg.norm(C[i] - C0): u = 0.85 * u / (np.linalg.norm(u) + 1e-9) + 0.15 * o / np.linalg.norm(o)
        up = u / (np.linalg.norm(u) + 1e-9); sd = np.cross(T_[i], up); sd /= np.linalg.norm(sd) + 1e-9
        if i < nseg:                                                                 # section : bord, deux epaules, bord, dessous
            dr = up * w[i] ** 2 / 90
            R.append([bm.verts.new(((C[i] + d) / 100).tolist()) for d in (-sd * w[i] / 2 - dr, -sd * w[i] * 0.21 + up * ep[i], sd * w[i] * 0.21 + up * ep[i], sd * w[i] / 2 - dr, -up * ep[i] * 0.35 - dr)])
        else:
            R.append([bm.verts.new((C[i] / 100).tolist())] * 5)
    u0 = var * 0.2; UT = (u0 + 0.012, u0 + 0.063, u0 + 0.137, u0 + 0.188); UB = (0.812, 0.90, 0.988); n0 = 0
    def face(vs, uvs):
        nonlocal n0
        vs2 = []; uv2 = []
        for v, q in zip(vs, uvs):
            if v not in vs2: vs2.append(v); uv2.append(q)
        if len(vs2) < 3: return
        f = bm.faces.new(vs2); f.smooth = True; n0 += len(vs2) - 2
        for l, q in zip(f.loops, uv2): l[uvl].uv = q
    for i in range(nseg):
        a, b = R[i], R[i + 1]; v0, v1 = 0.02 + 0.96 * t[i], 0.02 + 0.96 * t[i + 1]
        for k in range(3): face([a[k], a[k + 1], b[k + 1], b[k]], [(UT[k], v0), (UT[k + 1], v0), (UT[k + 1], v1), (UT[k], v1)])
        face([a[3], a[4], b[4], b[3]], [(UB[2], v0), (UB[1], v0), (UB[1], v1), (UB[2], v1)])
        face([a[4], a[0], b[0], b[4]], [(UB[1], v0), (UB[0], v0), (UB[0], v1), (UB[1], v1)])
    return n0
AZ_NAPPE = (0, 20, 40, 55, 66, 75, 82, 95, 110, 125, 136, 148, 164)
DEC_NAPPE = (0.10, 0.35, 0.55, 0.70, 0.70, 0.70)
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
        for l, r, k in zip(f.loops, rs, ks): l[uvl].uv = (0.85 + 0.10 * (k % 2), 0.72 - 0.60 * r / (nel + 1))
    n = len(az)
    for k in range(n):
        k1 = (k + 1) % n; face([top, V[(nel, k1)], V[(nel, k)]], [nel + 1, nel, nel], [k, k + 1, k])
        for r in range(nel): face([V[(r, k)], V[(r, k1)], V[(r + 1, k1)], V[(r + 1, k)]], [r, r, r + 1, r + 1], [k, k + 1, k + 1, k])
    return n0
def construire(tete='H9_LO'):
    for nom in (NOM, 'Cheveux10'):
        if nom in bpy.data.objects and nom == NOM: bpy.data.objects.remove(bpy.data.objects[nom])
    bvh = BVHTree.FromObject(bpy.data.objects[tete], bpy.context.evaluated_depsgraph_get()); table()
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap'); n = nappe(bm, uvl, bvh); nc = n
    B = courbures(); rng = np.random.default_rng(23)
    for k, (nom, pts, w0, var, nseg) in enumerate(M):
        ja, je = rng.uniform(-6, 6), rng.uniform(-5, 5)
        if nom[0] == 'F': ja = je = 0.0
        if nom[0] in 'GEP': je = 0.0
        m = len(pts) - 1; pts = [(a + ja * (i / m) ** 1.5, e + je * (i / m) ** 1.5, l) for i, (a, e, l) in enumerate(pts)]
        n += meche(bm, uvl, pts, w0, var, nseg, bvh, k / len(M), B[nom])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bmesh.ops.triangulate(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(NOM); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(NOM, me); bpy.context.scene.collection.objects.link(o)
    return dict(meches=len(M), nappe=nc, tris=len(me.polygons))
def racines(tete='H9_LO'):
    """Mesure : distance (cm) de la racine de chaque meche a la surface du crane, et vide maximal sous la nappe."""
    bvh = BVHTree.FromObject(bpy.data.objects[tete], bpy.context.evaluated_depsgraph_get()); table(); d = []
    for nom, pts, w0, var, nseg in M:
        p = crane(bvh, pts[0][0], pts[0][1], -0.15); r = bvh.find_nearest(Vector((p / 100).tolist())); d.append(float(np.linalg.norm(p - np.array(r[0]) * 100)))
    return dict(racine_max_cm=round(max(d), 2), racine_moy_cm=round(float(np.mean(d)), 2), nappe_max_cm=max(DEC_NAPPE))
def texture(W=1024, H=512, seed=3):
    """5 colonnes : 4 variantes du dessus d'une meche (rubans de cheveux le long de la meche, reflet doux, lisere bleu clair sur les
    deux bords qui s'elargit vers la pointe, racine sombre, pointe plus claire), 1 colonne de dessous (sombre). Alpha doux racine / pointe."""
    rng = np.random.default_rng(seed); cw = W // 5; a = np.zeros((H, W, 4), 'f4'); v = (1 - (np.arange(H) + 0.5) / H)[:, None]; u = ((np.arange(cw) + 0.5) / cw)[None, :]
    racine = np.array([0.055, 0.034, 0.040], 'f4'); milieu = np.array([0.128, 0.080, 0.090], 'f4'); pointe = np.array([0.185, 0.120, 0.130], 'f4'); bleu = np.array([0.50, 0.75, 0.90], 'f4')
    bord = np.abs(2 * u - 1)
    for j in range(5):
        s = np.zeros((H, cw))
        for _ in range(5):
            f = rng.uniform(1.5, 6.0); ph = rng.uniform(0, 6.28); g = rng.uniform(0.3, 1.0); s = s + np.sin(2 * math.pi * (f * u + 0.08 * np.sin(2 * math.pi * (g * v + ph))) + ph) / 5
        nb = rng.integers(4, 7); sep = np.abs(np.sin(math.pi * (nb * u + 0.05 * np.sin(2 * math.pi * (v * 0.7 + j * 0.3))))); trait = sm(0.16, 0.0, sep) * sm(0.05, 0.3, v)
        if j < 4:
            base = racine + (milieu - racine) * sm(0.0, 0.38, v)[..., None] + (pointe - milieu) * sm(0.55, 1.0, v)[..., None]
            col = base * (1 + 0.34 * s[..., None]) * (1 - 0.50 * trait[..., None]) * (1 - 0.45 * sm(0.55, 1.0, bord) * sm(0.85, 0.35, v))[..., None]     # bords sombres pres de la racine : les meches se detachent
            refl = np.exp(-((v - 0.36 - 0.05 * np.sin(5 * u + j)) / 0.11) ** 2) * (0.5 + 0.5 * s) * (1 - bord ** 2)
            col = col + refl[..., None] * np.array([0.16, 0.10, 0.095], 'f4')
            lis = 0.70 * sm(0.80, 0.98, bord) * sm(0.62, 0.92, v); lis = np.maximum(lis, 0.80 * sm(0.84, 1.0, v) * np.ones_like(u))
            col = col * (1 - 0.9 * lis[..., None]) + bleu * 0.9 * lis[..., None]
        else:
            col = (racine * 0.75 + (milieu * 0.55 - racine * 0.75) * sm(0.0, 0.8, v)[..., None]) * (1 + 0.25 * s[..., None]) * (1 - 0.35 * trait[..., None])
            lis = sm(0.90, 1.0, bord) * sm(0.78, 0.96, v) * 0.5      # v11 : lisere seulement vers la pointe (sinon chaque meche a un contour clair de feuille); col = col * (1 - lis[..., None]) + bleu * 0.55 * lis[..., None]
        al = sm(0.0, 0.035, v) * sm(1.0, 0.965, v) * np.ones_like(u)
        a[:, j * cw:(j + 1) * cw, :3] = np.clip(col, 0, 1); a[:, j * cw:(j + 1) * cw, 3] = al if j < 4 else 1.0
    p = K.T9D + '\\chr_fantassin_v11_cheveux.png'; K.save(a, p); return p
def materiau():
    o = bpy.data.objects[NOM]; m = bpy.data.materials.get('M10_CHEVEUX') or bpy.data.materials.new('M10_CHEVEUX'); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    old = bpy.data.images.get('v11_cheveux')
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(K.T9D + '\\chr_fantassin_v11_cheveux.png'); im.name = 'v11_cheveux'; im.alpha_mode = 'STRAIGHT'
    t = nt.nodes.new('ShaderNodeTexImage'); t.image = im; nt.links.new(t.outputs[0], b.inputs['Base Color']); nt.links.new(t.outputs[1], b.inputs['Alpha'])
    b.inputs['Roughness'].default_value = 0.70; b.inputs['Specular IOR Level'].default_value = 0.18
    m.use_backface_culling = False
    try: m.surface_render_method = 'DITHERED'
    except Exception: m.blend_method = 'HASHED'
    o.data.materials.clear(); o.data.materials.append(m); return m.name
def controle():
    """Mesures : part de l'ouverture de l'oeil sain cachee par les cheveux vue de face ; part du pavillon cachee vue de cote."""
    dg = bpy.context.evaluated_depsgraph_get(); bv = BVHTree.FromObject(bpy.data.objects[NOM], dg); r = {}
    n = c = 0
    for x in np.linspace(-5.3, -2.0, 23):
        for z in np.linspace(166.9, 168.2, 9):
            n += 1; c += bv.ray_cast(Vector((x / 100, -0.40, z / 100)), Vector((0, 1, 0)), 0.30)[0] is not None
    r['oeil_sain_cache_%'] = round(100 * c / n, 1)
    for nom, sg in (('oreille_saine', -1), ('oreille_consumee', 1)):
        n = c = 0
        for y in np.linspace(-4.0, -1.0, 13):
            for z in np.linspace(162.6, 167.0, 15):
                n += 1; c += bv.ray_cast(Vector((sg * 0.40, y / 100, z / 100)), Vector((-sg, 0, 0)), 0.31)[0] is not None
        r[nom + '_cachee_%'] = round(100 * c / n, 1)
    return r
