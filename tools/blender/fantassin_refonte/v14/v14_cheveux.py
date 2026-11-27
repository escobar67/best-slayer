"""Tete v14 : cheveux en GROSSES meches epaisses (section fermee lenticulaire a 4 ou 5 sommets, epaisseur reelle), d'apres cheveux_4vues.png.
Chaque meche est une courbe 3D : racine dans le cuir chevelu, marche sur le crane en se decollant (ondulation en S), puis vol libre qui
se recourbe en crochet vers l'exterieur et le haut. Le sens des meches suit un champ : tourbillon autour d'un epi (cote consume, un peu
en arriere du milieu du crane), radial + rotation, puis gravite. Frange et pattes dessinees a la main. Aucun bleu, aucune emission."""
import bpy, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v14pc as K
C0 = np.array([0.0, -3.0, 167.0])                    # centre de la tete (cm) : azimut 0 = face, 90 = cote consume (+x), 180 = dos
EPI = np.array([3.2, -1.0])                          # epi (x, y) : cote consume, un peu en arriere du milieu du crane
Z = np.array([0.0, 0.0, 1.0])
LIGNE = [(0, 30), (35, 31), (55, 24), (68, 10), (76, -8), (84, -12), (88, 5), (112, 6), (122, -15), (140, -38), (180, -44)]
def sm(a, b, x): t = np.clip((np.asarray(x, 'f8') - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def ligne(az): a = np.abs((np.asarray(az, 'f8') + 180) % 360 - 180); return np.interp(a, [x for x, _ in LIGNE], [y for _, y in LIGNE])
def azel(P):
    d = P - C0; return np.degrees(np.arctan2(d[:, 0], -d[:, 1])), np.degrees(np.arctan2(d[:, 2], np.hypot(d[:, 0], d[:, 1])))
def cuir(P):
    """Masque 0..1 du cuir chevelu (identique a la v13 : la peinture de la tete n'est pas refaite)."""
    az, el = azel(P); n = 2.0 * np.sin(P[:, 0] * 1.7 + P[:, 2] * 2.3) + 1.5 * np.sin(P[:, 1] * 2.9 - P[:, 2] * 1.3); return sm(-3.5, 1.5, el - ligne(az) + n)
def rot(v, ax, a):
    ax = ax / (np.linalg.norm(ax) + 1e-12); return v * math.cos(a) + np.cross(ax, v) * math.sin(a) + ax * (ax @ v) * (1 - math.cos(a))
def unit(v): return v / (np.linalg.norm(v) + 1e-12)
def _bvh(nom):
    o = bpy.data.objects[nom]; P = K.co(o) * 100; return BVHTree.FromPolygons([Vector(p) for p in P.tolist()], [tuple(p.vertices) for p in o.data.polygons])
class Tete:
    def __init__(self, nom='T14'):
        self.bvh = _bvh(nom if nom in bpy.data.objects else 'T13'); self.or_ = [_bvh(n) for n in ('OREILLE13_L', 'OREILLE13_R')]
    def scalp(self, az, el):
        a, e = math.radians(az), math.radians(el); d = Vector((math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e)))
        h = self.bvh.ray_cast(Vector(C0.tolist()), d, 40.0); p = np.array(h[0]); n = np.array(h[1]); n = n if n @ np.array(d) > 0 else -n; return p, n
    def dessus(self, x, y):
        loc, nv, sd = self.pres(np.array([x, y, 181.0])); d = loc - C0; return self.scalp(math.degrees(math.atan2(d[0], -d[1])), math.degrees(math.atan2(d[2], math.hypot(d[0], d[1]))))
    def pres(self, p):
        loc, fn, idx, dist = self.bvh.find_nearest(Vector(p.tolist())); loc = np.array(loc); fn = np.array(fn); v = p - loc
        if v @ fn < 0: return loc, fn, -dist
        return loc, (v / dist if dist > 0.05 else fn), dist
    def oreille(self, p, marge=0.9):
        """Ecarte un point des oreilles (elles ne percent pas la chevelure) : pousse le long de la normale de la tete."""
        for b in self.or_:
            loc, fn, idx, dist = b.find_nearest(Vector(p.tolist()))
            if loc is not None and dist < marge:
                l2, nv, sd = self.pres(p); p = p + nv * (marge - dist)
        return p
def champ(p, nv, sig0=58.0, lam=7.0, sig1=10.0, grav=0.0):
    """Sens des cheveux : radial depuis l'epi, tourne (sens inverse des aiguilles vu de dessus, fort pres de l'epi), plus gravite."""
    r = p[:2] - EPI; d = float(np.hypot(*r)); a = math.radians(sig0 * math.exp(-d / lam) + sig1); r = r / (d + 1e-6)
    v = np.array([r[0] * math.cos(a) - r[1] * math.sin(a), r[0] * math.sin(a) + r[1] * math.cos(a), -grav]); v = v - (v @ nv) * nv; return unit(v)
def crochet(T, pts, nref, Lh, hook, lat=0.0, up=0.4, nf=14, grav=0.0, dmin=0.7):
    """Vol libre : la direction tourne vers l'exterieur / le haut (de plus en plus vite : griffe) et un peu dans le plan."""
    p = pts[-1].copy(); d = unit(pts[-1] - pts[-2]); out = []; tot = sum(range(1, nf + 1))
    for j in range(nf):
        k = (0.5 + 0.5 * (j + 1) * nf / tot) / nf; cible = unit(nref * (1 - up) + Z * up); ax = np.cross(d, cible)
        if np.linalg.norm(ax) > 1e-3: d = rot(d, ax, math.radians(hook) * k)
        if lat: d = rot(d, nref, math.radians(lat) * k)
        d = unit(d - Z * grav / nf); p = p + d * Lh / nf; loc, nn, sd = T.pres(p)
        if sd < dmin: p = loc + nn * dmin
        out.append(p.copy())
    return out
def chemin(T, p0, n0, L, h1, t0=None, h0=-0.45, ex=1.25, sf=0.62, sway=22.0, freq=1.0, ph=0.0, grav=0.5, inert=0.8, hook=70.0, lat=0.0, up=0.4, n=40, sig0=58.0, gfree=0.0, tourne=0.0, biais=None, wb=0.5):
    q = p0.copy(); nv = n0; t = champ(q, nv, sig0=sig0) if t0 is None else unit(t0 - (t0 @ n0) * n0); ns = max(4, int(n * sf)); ds = L / n; pts = []
    for i in range(ns + 1):
        s = i / ns; loc, nv, sd = T.pres(q); q = loc; h = h0 + (h1 - h0) * s ** ex; pts.append(T.oreille(q + nv * h))
        f = champ(q, nv, sig0=sig0, grav=grav * float(sm(0.05, 0.6, s)) * 2.0); t = unit(inert * t + (1 - inert) * f)
        t = rot(t, nv, math.radians(sway) * (math.sin(2 * math.pi * (freq * (i + 1) / ns + ph)) - math.sin(2 * math.pi * (freq * i / ns + ph))))
        if tourne: t = rot(t, nv, math.radians(tourne) / ns)
        if biais is not None: t = unit(t + biais * float(sm(0.0, 0.2, s)) * wb)
        t = unit(t - (t @ nv) * nv); q = q + t * ds
    pts += crochet(T, pts, nv, L * (1 - sf), hook, lat, up, n - ns, gfree); return np.array(pts)
def spline(T, W, Lh=4.0, hook=70.0, lat=0.0, up=0.4, n=30):
    """Meche dessinee a la main : points de passage (azimut, elevation, decollement cm) -> Catmull-Rom, puis crochet libre."""
    Q = []
    for az, el, h in W: p, nv = T.scalp(az, el); Q.append(p + nv * h)
    Q = np.array(Q); Q = np.vstack([2 * Q[0] - Q[1], Q, 2 * Q[-1] - Q[-2]]); m = len(Q) - 3; pts = []
    for u in np.linspace(0, m, n + 1):
        i = min(int(u), m - 1); f = u - i; a, b, c, d = Q[i], Q[i + 1], Q[i + 2], Q[i + 3]
        pts.append(0.5 * ((2 * b) + (-a + c) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (-a + 3 * b - 3 * c + d) * f ** 3))
    nv = T.pres(pts[-1])[1]; pts += crochet(T, pts, nv, Lh, hook, lat, up, 12); return np.array(pts)
def largeur(s): return (0.3 + 0.7 * sm(0.0, 0.2, s)) * (1 - np.clip((s - 0.3) / 0.7, 0, 1) ** 2.1)
def meche(G, T, pts, w, nseg=8, sec=5, var=0, teinte=1.0, ep=0.27, twist=0.0):
    """Tube ferme, epais : bords, dessus bombe (2 sommets si sec = 5, 1 sinon), dessous plat. Effile en pointe."""
    pts = np.array(pts, 'f8')
    for _ in range(10): pts[1:-1] = 0.5 * pts[1:-1] + 0.25 * (pts[:-2] + pts[2:])          # courbe sans cassure
    d = np.linalg.norm(np.diff(pts, axis=0), axis=1); cs = np.concatenate([[0], np.cumsum(d)]); cs /= cs[-1]
    s = 1 - (1 - np.linspace(0, 1, nseg + 1)) ** 1.25; P = np.array([np.interp(s, cs, pts[:, k]) for k in range(3)]).T
    Tn = np.gradient(P, axis=0); Tn /= np.linalg.norm(Tn, axis=1, keepdims=True) + 1e-9
    N = np.zeros_like(P); n0 = T.pres(P[0])[1]; N[0] = unit(n0 - (n0 @ Tn[0]) * Tn[0])
    for i in range(1, len(P)):                           # transport parallele, rappele vers la normale de la tete tant que la meche la longe
        ax = np.cross(Tn[i - 1], Tn[i]); sn = np.linalg.norm(ax); v = N[i - 1]
        if sn > 1e-6: v = rot(v, ax, math.asin(min(1.0, sn)))
        loc, nh, sd = T.pres(P[i]); k = 0.85 * float(sm(6.0, 2.5, sd)) * float(sm(0.9, 0.6, s[i])); nh = nh - (nh @ Tn[i]) * Tn[i]
        if np.linalg.norm(nh) > 0.3: v = v * (1 - k) + unit(nh) * k
        N[i] = unit(v - (v @ Tn[i]) * Tn[i])
    if twist:
        for i in range(len(P)): N[i] = rot(N[i], Tn[i], math.radians(twist) * s[i] ** 1.5)
    B = np.cross(N, Tn); ws = w * largeur(s); th = ep * ws + 0.12 * np.clip(1 - s, 0, 1); u0 = var / 4.0; rings = []
    prof = [(-0.5, -0.25, 0.03), (-0.24, 0.75, 0.30), (0.24, 0.75, 0.70), (0.5, -0.25, 0.97)] if sec == 5 else [(-0.5, -0.25, 0.03), (0.0, 0.75, 0.5), (0.5, -0.25, 0.97)]
    m = len(prof)
    for i in range(nseg):
        a = len(G['v']); rings.append(a)
        for (bb, t, u) in prof: G['v'].append(P[i] + B[i] * ws[i] * bb + N[i] * th[i] * t); G['uv'].append((u0 + u / 4.0, s[i])); G['c'].append(teinte)
    tip = len(G['v']); G['v'].append(P[nseg]); G['uv'].append((u0 + 0.125, 1.0)); G['c'].append(teinte)
    for i in range(nseg - 1):
        a, b = rings[i], rings[i + 1]
        for j in range(m):
            j2 = (j + 1) % m; G['f'] += [(a + j, a + j2, b + j2), (a + j, b + j2, b + j)]
    a = rings[-1]
    for j in range(m): G['f'].append((a + j, a + (j + 1) % m, tip))
    a = rings[0]; G['f'] += [(a, a + j + 1, a + j) for j in range(1, m - 1)]          # bouchon de racine (enfoui dans le cuir chevelu)
# ---- etages (du bas vers le haut) : nom, elevation, azimut debut -> fin (en passant par le dos), nombre, longueur, largeur, decollement, crochet, ondulation, section, part de vol libre
ETAGES = [('N1', -31, 124, 236, 6, 15.0, 3.8, 1.0, 30, 10, 5, 0.34, 7),
          ('N2', -17, 110, 250, 8, 14.5, 4.2, 1.6, 40, 14, 5, 0.36, 7),
          ('B1', -2, 100, 260, 10, 14.5, 4.5, 2.2, 55, 16, 5, 0.38, 8),
          ('B2', 16, 66, 294, 11, 14.5, 4.8, 2.7, 70, 18, 5, 0.40, 8),
          ('B3', 34, 52, 308, 11, 14.5, 5.0, 3.1, 75, 20, 5, 0.40, 8),
          ('B4', 52, 48, 312, 9, 15.0, 5.0, 4.0, 85, 20, 5, 0.40, 9),
          ('B5', 67, 150, 330, 5, 14.5, 5.0, 4.6, 90, 18, 5, 0.40, 9)]
# ---- couronne autour de l'epi : nom, rayon de la racine (cm), nombre, longueur, largeur, decollement, crochet, part vers le haut
COURONNE = [('C1', 5.4, 8, 15.5, 5.4, 5.8, 100, 0.85),
            ('C2', 1.7, 6, 17.0, 5.2, 6.6, 105, 0.95)]
# ---- frange et pattes dessinees a la main : points (azimut, elevation, decollement), largeur, longueur du crochet, crochet, lateral
HEROS = dict(
    F1=([(25, 64, -0.3), (9, 54, 1.6), (-4, 45, 2.5), (-8, 36, 2.6), (-4, 29, 2.5), (1, 25, 2.6)], 3.6, 2.6, 100, -50),
    F6=([(14, 66, -0.3), (-6, 54, 1.7), (-20, 45, 2.4), (-28, 36, 2.5), (-28, 29, 2.6)], 3.2, 2.6, 90, 30),
    F3=([(15, 70, -0.3), (-8, 59, 2.2), (-28, 50, 3.2), (-45, 40, 3.4), (-57, 30, 3.3), (-63, 22, 3.3)], 4.2, 3.6, 85, 0),
    F4=([(8, 76, -0.3), (-18, 67, 2.8), (-42, 58, 4.0), (-62, 47, 4.4), (-76, 36, 4.4), (-84, 27, 4.6)], 4.4, 4.2, 90, 0),
    F5=([(30, 60, -0.3), (36, 49, 1.4), (40, 40, 1.9), (41, 33, 2.1)], 2.6, 2.4, 85, -30),
    F2=([(38, 60, -0.3), (50, 47, 1.9), (60, 34, 2.7), (66, 21, 2.9), (69, 10, 2.9)], 3.8, 3.4, 75, 0),
    F7=([(40, 68, -0.3), (58, 57, 2.6), (74, 46, 3.6), (84, 35, 4.0), (90, 26, 4.2)], 4.2, 4.0, 90, 0),
    PL=([(72, 3, -0.3), (74, -7, 0.9), (73, -17, 1.3), (70, -25, 1.5)], 2.4, 2.4, 55, 0),
    PR=([(-72, 3, -0.3), (-74, -7, 0.9), (-73, -17, 1.3), (-70, -25, 1.5)], 2.4, 2.4, 55, 0))
REGL = dict(dens=1.0, lift=1.0, long=1.0, large=1.0, seg=8, libres=9, ep=0.30, frange=0.85, tourne=30.0)
def construire(seed=5, nom='Cheveux14', **kw):
    Rg = dict(REGL); Rg.update(kw); T = Tete(); rng = np.random.default_rng(seed); G = dict(v=[], f=[], uv=[], c=[]); nb = 0; racines = []
    def pose(pts, w, sec, nseg=None, ep=None):
        nonlocal nb
        meche(G, T, pts, w * Rg['large'], nseg or Rg['seg'], sec, int(rng.integers(0, 4)), float(rng.uniform(0.84, 1.10)), ep or Rg['ep'], twist=float(rng.uniform(-10, 10))); nb += 1
        racines.append(abs(T.pres(pts[0])[2]))
    for (et, el, a0, a1, cnt, L, w, h1, hk, sw, sec, lf, ns) in ETAGES:
        cnt = max(2, int(round(cnt * Rg['dens']))); pas = (a1 - a0) / cnt; ph0 = rng.uniform(0, 1)
        for j in range(cnt):
            az = a0 + (j + 0.5) * pas + rng.uniform(-0.18, 0.18) * pas; e = max(el + rng.uniform(-3, 3), float(ligne(az)) + 2.5); p, nv = T.scalp(az, e)
            ao = (az % 360); ao = ao if ao <= 180 else 360 - ao; bi = np.array([0.0, 1.0, -0.2]) if 70 < ao < 125 and el < 60 else (np.array([0.0, 0.7, -0.7]) if ao <= 70 else None)       # au-dessus de l'oreille : vers l'arriere ; pres du visage : vers le bas et l'arriere (jamais sur la joue)
            vee = 1 + 0.40 * max(0.0, math.cos(math.radians(az - 180))) ** 3 if el < -10 else 1.0                                              # nuque en pointe
            pts = chemin(T, p, nv, L * vee * Rg['long'] * rng.uniform(0.92, 1.12), h1 * Rg['lift'] * (1.16 if j % 2 else 0.86), sf=1 - lf, sway=sw * rng.uniform(0.9, 1.1), freq=rng.uniform(0.9, 1.0), ph=ph0 + rng.uniform(-0.05, 0.05),
                         grav=0.9, hook=hk * rng.uniform(0.8, 1.25), lat=rng.uniform(5, 30), up=rng.uniform(0.25, 0.5), tourne=Rg['tourne'] * 0.3, biais=bi, wb=0.55 if 70 < ao < 125 else 0.4)
            pose(pts, w * rng.uniform(0.9, 1.12), sec, nseg=ns)
    for (et, rho, cnt, L, w, h1, hk, up) in COURONNE:
        ph0 = rng.uniform(0, 360)
        for j in range(cnt):
            phi = math.radians(ph0 + (j + rng.uniform(-0.15, 0.15)) * 360.0 / cnt); p, nv = T.dessus(EPI[0] + rho * math.cos(phi), EPI[1] + rho * math.sin(phi)); t = champ(p, nv)
            if t[1] < -0.72 and rho > 3: continue                                        # secteur du front : la frange dessinee s'en charge
            k = 1.0 if t[0] < 0.2 else 0.78                                              # cote consume : le bord du crane est plus pres
            pts = chemin(T, p, nv, L * k * Rg['long'] * rng.uniform(0.92, 1.12), h1 * Rg['lift'] * rng.uniform(0.9, 1.1), ex=0.8, sf=0.62, sway=14 * rng.uniform(0.8, 1.2), freq=0.9, ph=0.2 + rng.uniform(-0.1, 0.1), grav=0.25,
                         hook=hk * rng.uniform(0.8, 1.2), lat=rng.uniform(10, 45), up=up, tourne=Rg['tourne'], sig0=75.0)
            pose(pts, w * rng.uniform(0.9, 1.1), 5, nseg=9)
    for j in range(3):                                                                   # trois meches passent PAR-DESSUS l'epi : pas de trou a la couronne
        phi = math.radians(200 + j * 120 + rng.uniform(-15, 15)); d = np.array([math.cos(phi), math.sin(phi), 0.0]); p, nv = T.dessus(EPI[0] + 2.6 * d[0], EPI[1] + 2.6 * d[1])
        pts = chemin(T, p, nv, 10.5 * Rg['long'], 5.6 * Rg['lift'], t0=rot(-d, Z, math.radians(25)), ex=0.6, sf=0.66, sway=10, grav=0.2, hook=85, lat=30, up=0.85, tourne=Rg['tourne'])
        pose(pts, 4.6, 5, nseg=8)
    for az in np.linspace(26, -62, 6):                                                   # lisiere du front, cote sain : couvre le cuir chevelu sous la frange
        p, nv = T.scalp(az, float(ligne(az)) + 3.0); a = math.radians(az); t0 = np.array([-math.cos(a), -math.sin(a), -0.45])
        pts = chemin(T, p, nv, 7.5 * Rg['long'] * rng.uniform(0.9, 1.1), 1.3, t0=t0, ex=0.9, sf=0.62, sway=10, grav=0.0, inert=1.0, hook=60, lat=0, up=0.5)
        pose(pts, 3.4, 4, nseg=6)
    for nomh, (W, w, Lh, hk, lat) in HEROS.items():
        pose(spline(T, [(a, e, h * Rg['frange'] if h > 0 else h) for a, e, h in W], Lh, hk, lat), w, 5, nseg=9)
    for j in range(int(Rg['libres'])):                                                   # meches libres fines : silhouette, crochets
        az = rng.uniform(40, 320); e = max(rng.uniform(-20, 70) if j % 3 else rng.uniform(60, 85), float(ligne(az)) + 4); p, nv = T.scalp(az, e)
        pts = chemin(T, p, nv, rng.uniform(9, 13) * Rg['long'], rng.uniform(3.2, 5.2) * Rg['lift'], ex=0.9, sf=0.55, sway=rng.uniform(10, 26), ph=rng.uniform(0, 1), grav=0.4, hook=rng.uniform(70, 110), lat=rng.uniform(-40, 40), up=rng.uniform(0.3, 0.7))
        pose(pts, rng.uniform(2.0, 2.8), 4, nseg=6, ep=0.34)
    for i, p in enumerate(G['v']):                                                       # aucun sommet dans la tete
        loc, nn, sd = T.pres(p)
        if sd < 0.05: G['v'][i] = loc + nn * 0.05
    if nom in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[nom])
    me = bpy.data.meshes.new(nom); me.from_pydata([tuple((p / 100).tolist()) for p in G['v']], [], G['f']); me.update()
    uvl = me.uv_layers.new(name='UVMap'); li = np.empty(len(me.loops), 'i4'); me.loops.foreach_get('vertex_index', li); UV = np.array(G['uv'], 'f4'); uvl.data.foreach_set('uv', UV[li].ravel())
    ca = me.color_attributes.new('Col', 'FLOAT_COLOR', 'POINT'); c = np.array(G['c'], 'f4'); ca.data.foreach_set('color', np.column_stack([c, c, c, np.ones_like(c)]).ravel())
    for p in me.polygons: p.use_smooth = True
    o = bpy.data.objects.new(nom, me); bpy.context.scene.collection.objects.link(o); materiau(o)
    P = np.array(G['v']); return dict(meches=nb, triangles=len(me.polygons), sommets=len(me.vertices), racine_max_cm=round(max(racines), 2), x=(round(P[:, 0].min(), 1), round(P[:, 0].max(), 1)), y=(round(P[:, 1].min(), 1), round(P[:, 1].max(), 1)), z=(round(P[:, 2].min(), 1), round(P[:, 2].max(), 1)))
BRUN = np.array([0.200, 0.118, 0.104], 'f4')          # brun chaud (valeurs du fichier, sRGB) ; aucun bleu
def texture(S=512):
    """Albedo (racine sombre -> pointe plus claire, rainures longitudinales douces, legere variation de brun) + carte normale des rainures."""
    rng = np.random.default_rng(11); v, u = np.mgrid[0:S, 0:S].astype('f4'); u = (u + 0.5) / S; v = 1 - (v + 0.5) / S; col = (u * 4).astype(int).clip(0, 3); uu = u * 4 - col
    hgt = np.zeros((S, S), 'f4'); chaud = np.zeros((S, S), 'f4')
    for k in range(4):
        m = col == k; f = np.zeros((S, S), 'f4')
        for fr, amp in ((rng.uniform(2.2, 3.0), 1.0), (rng.uniform(5.0, 6.5), 0.6), (rng.uniform(10, 13), 0.3)):
            f += amp * np.sin(2 * math.pi * (fr * uu + rng.uniform(0, 1) + rng.uniform(0.03, 0.07) * np.sin(2 * math.pi * (v * rng.uniform(0.4, 0.9) + rng.uniform(0, 1)))))
        hgt = np.where(m, f / 1.9, hgt); chaud = np.where(m, np.sin(2 * math.pi * (uu * rng.uniform(0.8, 1.6) + rng.uniform(0, 1))) * 0.5, chaud)
    bord = np.abs(2 * uu - 1); lum = (1 + 0.26 * hgt) * (1 - 0.62 * bord ** 2.2) * (1 + 0.08 * np.exp(-((uu - 0.45) / 0.2) ** 2))
    lum *= 0.50 + 0.50 * sm(0.0, 0.30, v) + 0.20 * sm(0.45, 1.0, v); lum *= 1 + 0.07 * np.exp(-((v - 0.5) / 0.16) ** 2)
    teinte = np.stack([1 + 0.05 * chaud, 1 - 0.01 * chaud, 1 - 0.05 * chaud], 2); a = np.clip(BRUN[None, None] * lum[..., None] * teinte, 0, 1)
    K.save(a, K.T9D + '\\chr_fantassin_v14_cheveux.png')
    return dict(bleu_sur_rouge_max=round(float((a[..., 2] / a[..., 0]).max()), 3), moyenne=[round(float(x), 3) for x in a.reshape(-1, 3).mean(0)])
def materiau(o=None, rug=0.62, spec=0.08):
    o = o or bpy.data.objects['Cheveux14']; m = bpy.data.materials.get('M14_CHEVEUX') or bpy.data.materials.new('M14_CHEVEUX'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    def tex(f, nom, cs):
        t = nt.nodes.new('ShaderNodeTexImage'); old = bpy.data.images.get(nom)
        if old: bpy.data.images.remove(old)
        im = bpy.data.images.load(K.T9D + '\\' + f); im.name = nom; im.colorspace_settings.name = cs; t.image = im; return t
    t = tex('chr_fantassin_v14_cheveux.png', 'v14_cheveux', 'sRGB')          # rainures peintes : une carte normale tangente facettait les meches
    at = nt.nodes.new('ShaderNodeAttribute'); at.attribute_name = 'Col'; mx = nt.nodes.new('ShaderNodeMix'); mx.data_type = 'RGBA'; mx.blend_type = 'MULTIPLY'; mx.inputs[0].default_value = 1.0
    nt.links.new(t.outputs[0], mx.inputs[6]); nt.links.new(at.outputs[0], mx.inputs[7]); nt.links.new(mx.outputs[2], b.inputs['Base Color'])
    b.inputs['Roughness'].default_value = rug; b.inputs['Specular IOR Level'].default_value = spec; b.inputs['Emission Strength'].default_value = 0.0
    m.use_backface_culling = False; o.data.materials.clear(); o.data.materials.append(m); return m
def controle(nom='Cheveux14'):
    """Part de chaque oeil cachee par les cheveux vus de face ; part des sommets de chaque oreille cachee de profil ; sommets de cheveux dans la tete."""
    o = bpy.data.objects[nom]; P = K.co(o) * 100; bv = BVHTree.FromPolygons([Vector(p) for p in P.tolist()], [tuple(p.vertices) for p in o.data.polygons]); out = {}
    for n in ('OEIL13_R', 'OEIL13_L'):
        e = bpy.data.objects[n]; c = np.array(e.location) * 100; sx, sz = e.scale[0] * 100 * 0.8, e.scale[2] * 100 * 0.45; h = 0; tot = 0
        for dx in np.linspace(-sx, sx, 9):
            for dz in np.linspace(-sz, sz, 5):
                tot += 1; h += bv.ray_cast(Vector((c[0] + dx, c[1] - 1.0, c[2] + dz)), Vector((0, -1, 0)), 30)[0] is not None
        out[n + '_cache_%'] = round(100 * h / tot, 1)
    for n, sx in (('OREILLE13_L', 1), ('OREILLE13_R', -1)):
        Q = K.co(bpy.data.objects[n]) * 100; h = sum(bv.ray_cast(Vector(q.tolist()) + Vector((sx * 0.05, 0, 0)), Vector((sx, 0, 0)), 30)[0] is not None for q in Q); out[n + '_cache_%'] = round(100 * h / len(Q), 1)
    T = Tete(); ins = 0; prof = 0.0
    for p in P[::3]:
        sd = T.pres(p)[2]
        if sd < -0.45: ins += 1; prof = max(prof, -sd)
    az, el = azel(P); out['sommets_sur_le_visage'] = int(((np.abs(az) < 48) & (el < 10) & (el > -50) & (P[:, 1] < -6)).sum())
    out['dans_la_tete_%'] = round(100 * ins / len(P[::3]), 1); out['profondeur_max_cm'] = round(prof, 2); return out
