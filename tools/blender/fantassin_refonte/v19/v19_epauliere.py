"""Fantassin v19 : ÉPAULIÈRE DÉCALQUÉE sur la planche d'équipement (1re pièce du bas) : grandes DALLES DE PIERRE ANGULEUSES.
Chaque dalle relevée (polygone en pixels, `v19_trace.json`) devient une dalle PLANE (facette inclinée, normale donnée par dalle)
dont la face supérieure, vue de face, a EXACTEMENT le contour relevé (x, z) ; la profondeur y vient du plan ; épaisseur 3,5 à 4,2 cm
le long de la normale ; biseau franc (chanfrein 1 segment). Placement : la dalle part loin devant puis recule (+y) jusqu'au contact
du corps / du gilet / des dalles de la couche inférieure (empilement réel). Joints ouverts entre dalles (contours rentrés) ; la lueur
turquoise est un ruban émissif posé AU FOND des joints relevés (la lumière sort des jointures). Dos de l'épaule : dalles du haut en
miroir (non visibles sur la planche). Sangle de laiton rivetée côté cou.
    import v19_epauliere as EP ; EP.construire('dalles') ; EP.construire('detail') ; EP.construire('joints') ; EP.construire('laiton')
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector, noise
from mathutils.bvhtree import BVHTree
import v19pc as K, v18_detail as DT

HP, BP = 'V19_HP', 'V19_BP'
PIERRE, LAITON, FISSURE, CUIR = 'M19_PIERRE', 'M19_LAITON', 'M19_FISSURE', 'M19_CUIR'
T = K.TRACE['epauliere']
ETAT = dict(dalles={}, hp=[], bp=[])
CORPS = ('CORPS18',)
PAS_COUCHE = 0.016
PORTEUR = (np.array([0.20, 0.0, 1.37]), np.array([0.22, 0.125, 0.115]))   # centre, demi-axes (m)

def xz(p): return np.array(K.epauliere_xz(*p))
def _bvh(noms):
    """BVH monde des maillages ÉVALUÉS (modificateurs compris)."""
    V, F, o_ = [], [], 0; dg = bpy.context.evaluated_depsgraph_get()
    for n in noms:
        ob = bpy.data.objects[n]; oe = ob.evaluated_get(dg); me = oe.to_mesh(); M = np.array(ob.matrix_world)
        a = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', a); P = a.reshape(-1, 3).astype('f8') @ M[:3, :3].T + M[:3, 3]
        V += list(map(tuple, P)); F += [tuple(i + o_ for i in p.vertices) for p in me.polygons]; o_ += len(P); oe.to_mesh_clear()
    return BVHTree.FromPolygons(V, F)

ELEV = 35.0          # la planche montre l'épaulière vue de face ET de dessus : on décalque dans ce plan image-là
_e = math.radians(ELEV); R_ = np.array([1.0, 0, 0]); W_ = np.array([0, math.cos(_e), -math.sin(_e)]); U_ = np.array([0, math.sin(_e), math.cos(_e)])
O_ = np.array([0.0, 0.0, T['repere']['z0']])
def ab(p):
    """Pixel -> coordonnées (a, b) dans le plan image de la vue de la planche (m)."""
    m = T['repere']; return np.array([m['x0'] + p[0] * m['s'], -(p[1] - m['py0']) * m['s']])
def monde(a, b, t): return O_ + np.outer(a, R_) + np.outer(b, U_) + np.outer(t, W_)

class Dalle:
    def __init__(self, nom, d, joint=0.0050):
        self.nom = nom; self.couche = d['couche']; self.ep = d['ep']; n = np.array(d['n'], 'f8'); self.n = n / np.linalg.norm(n)
        c = np.array([ab(p) for p in d['contour']]); self.c0 = c; self.c = DT.decaler(c, joint)
        self.cen = self.c.mean(0); self.t0 = -0.8
    def t(self, a, b):
        n = self.n; return self.t0 - (n @ R_ * (a - self.cen[0]) + n @ U_ * (b - self.cen[1])) / (n @ W_)
    def prisme(self, pas_bord=0.004, pas_int=0.008, usure=0.0, seed=0):
        V, F = DT.prisme(self.c, self.ep, (), pas_bord=pas_bord, pas_int=pas_int, usure=usure, seed=seed)
        a, b, h = V[:, 0], V[:, 1], V[:, 2]; top = monde(a, b, self.t(a, b))
        return top - self.n[None, :] * (self.ep - h)[:, None], F
    def ajuster(self, bv, poids=0.55):
        """Inclinaison : plan moyen du support sous la dalle (corps / gilet / dalles inférieures), mélangé à l'inclinaison relevée."""
        lo, hi = self.c.min(0), self.c.max(0); ga, gb = np.meshgrid(np.linspace(lo[0], hi[0], 9), np.linspace(lo[1], hi[1], 9))
        Q = np.stack([ga.ravel(), gb.ravel()], 1); Q = Q[DT.dans(Q, self.c)]; H = []
        for a, b in Q:
            q = monde(np.array([a]), np.array([b]), np.array([-0.8]))[0]; h = bv.ray_cast(Vector(q), Vector(W_), 1.6)
            if h[0] is not None: H.append(np.array(h[0]))
        self.support = H
        if len(H) >= 6:
            H = np.array(H); u, s_, vt = np.linalg.svd(H - H.mean(0)); nf = vt[2]
            if nf @ W_ > 0: nf = -nf
            n = poids * nf + (1 - poids) * self.n
            if n @ W_ > -0.15: n = n - W_ * (n @ W_ + 0.15)
            self.n = n / np.linalg.norm(n)
        return len(H)
    def poser(self, bv, marge=0.003):
        """Avance la dalle le long du rayon de vue jusqu'au contact (corps, gilet, dalles de la couche inférieure)."""
        self.ajuster(bv)
        V, F = self.prisme(0.006, 0.010); n_ = len(V) // 2; Q = V[n_:]; libre = []
        for q in Q:
            h = bv.ray_cast(Vector(q), Vector(W_), 1.6)
            if h[0] is not None: libre.append(h[3])
        if libre: self.t0 += min(libre) - marge
        else: self.t0 += 0.6
        return len(libre)
    def sur_porteur(self, ell, poids=0.68):
        """Plan de la dalle tangent au PORTEUR (ellipsoïde de l'épaule, enveloppe convexe de la pièce) au droit de son centre,
        mélangé à l'inclinaison relevée ; marche de PAS_COUCHE par couche."""
        c, r = ell; q = monde(np.array([self.cen[0]]), np.array([self.cen[1]]), np.array([-0.8]))[0]
        o_ = (q - c) / r; d_ = W_ / r; A = d_ @ d_; B = 2 * o_ @ d_; C_ = o_ @ o_ - 1; D_ = B * B - 4 * A * C_
        if D_ < 0: t = -B / (2 * A)
        else: t = (-B - math.sqrt(D_)) / (2 * A)
        P = q + W_ * t; N = (P - c) / r ** 2; N /= np.linalg.norm(N)
        n = poids * N + (1 - poids) * self.n
        if n @ W_ > -0.2: n = n - W_ * (n @ W_ + 0.2)
        self.n = n / np.linalg.norm(n); self.t0 = (t - 0.8) - PAS_COUCHE * (self.couche - 1) / max(abs(self.n @ W_), 0.3)
        return P
    def degager(self, bv, marge=0.003):
        """Si la face inférieure entre dans le corps / le gilet, avancer la dalle (vers l'œil) du dépassement maximal."""
        V, F = self.prisme(0.006, 0.010); Q = V[len(V) // 2:]; pen = 0.0
        for q in Q:
            h = bv.ray_cast(Vector(q - W_ * 0.5), Vector(W_), 0.5 + 0.2)
            if h[0] is not None and h[3] < 0.5 + marge: pen = max(pen, 0.5 + marge - h[3])
        self.t0 -= pen; return round(pen, 4)
    def haut(self, seed, voxel=0.0010, cible=160000):
        V, F = self.prisme(0.003, 0.006, usure=0.0012, seed=seed); o = DT.objet('E19_DALLE_%s_HP' % self.nom, V, F, PIERRE, HP)
        DT.biseau(o, 0.0045, 1, 25); DT.remailler(o, voxel); nn = self.n
        rng = np.random.default_rng(seed); crat = []; lo, hi = self.c.min(0), self.c.max(0)
        for _ in range(int(14 + 900 * (hi - lo).prod())):                         # cratères / piqûres
            a, b = rng.uniform(lo, hi)
            if DT.dans(np.array([[a, b]]), self.c)[0]: crat.append((monde(np.array([a]), np.array([b]), self.t(np.array([a]), np.array([b])))[0], rng.uniform(0.0015, 0.0055)))
        def extra(P):
            d = np.zeros(len(P))
            for c, r in crat:
                q = np.linalg.norm(P - c, axis=1); d -= 0.45 * r * np.clip(1 - (q / r) ** 2, 0, 1)
            return d
        DT.relief(o, lambda P: np.tile(nn, (len(P), 1)), cellule=0.021, prof=0.0011, larg=0.0011, bombe=0.00025, cellule2=0.007,
                  prof2=0.0005, eclats=0.0030, grain=0.00012, seed=seed, distord=0.003, extra=extra)
        DT.reduire(o, cible); return o
    def bas(self):
        V, F = self.prisme(0.03, 0.06); o = DT.objet('E19_DALLE_%s_BP' % self.nom, V, F, PIERRE, BP)
        DT.biseau(o, 0.004, 1, 25); return o

def miroir_y(o, ym, nom):
    m = o.copy(); m.data = o.data.copy(); m.name = nom; m.data.name = nom; o.users_collection[0].objects.link(m)
    P = K.wco(m); P[:, 1] = 2 * ym - P[:, 1]; K.set_wco(m, P)
    bm = bmesh.new(); bm.from_mesh(m.data); bmesh.ops.reverse_faces(bm, faces=bm.faces[:]); bm.to_mesh(m.data); bm.free(); return m

def ruban(poly_px, larg=0.022, prof=0.002, nom='E19_JOINT'):
    """Ruban émissif au fond d'un joint relevé : suit le joint (x, z) ; y = derrière la face des dalles voisines."""
    b = _bvh([n for n in ETAT['hp'] if n.startswith('E19_DALLE')]); P = np.array([ab(p) for p in poly_px])
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; t = np.arange(0, s[-1], 0.003)
    C = np.column_stack([np.interp(t, s, P[:, 0]), np.interp(t, s, P[:, 1])]); V = []; F = []
    rng = np.random.default_rng(len(C)); tg0 = np.gradient(C, axis=0); tg0 /= np.linalg.norm(tg0, axis=1)[:, None]
    C = C + np.stack([-tg0[:, 1], tg0[:, 0]], 1) * np.convolve(rng.normal(0, 0.0022, len(C)), np.ones(3) / 3, 'same')[:, None]   # tracé brisé
    for i, (a, b_) in enumerate(C):
        ts = []
        for da, db in ((0.008, 0), (-0.008, 0), (0, 0.008), (0, -0.008)):
            q = monde(np.array([a + da]), np.array([b_ + db]), np.array([-0.8]))[0]; h = b.ray_cast(Vector(q), Vector(W_), 1.6)
            if h[0] is not None: ts.append(h[3] - 0.8)
        t = (max(ts) if ts else 0.0) + prof
        tg = C[min(i + 1, len(C) - 1)] - C[max(i - 1, 0)]; tg /= max(np.linalg.norm(tg), 1e-9); nr = np.array([-tg[1], tg[0]])
        for w in (-larg / 2, larg / 2): V.append(tuple(monde(np.array([a + nr[0] * w]), np.array([b_ + nr[1] * w]), np.array([t]))[0]))
        if i: F.append([2 * i - 2, 2 * i - 1, 2 * i + 1, 2 * i])
    return K.mesh_obj(nom, np.array(V), F, FISSURE, HP, smooth=True)

def construire(etape):
    E = ETAT; K.coll(HP); K.coll(BP)
    if etape == 'dalles':
        for n in [o.name for o in bpy.data.collections[HP].objects if o.name.startswith('E19_')]: K.remove(n)
        E.update(dalles={}, hp=[]); base = list(CORPS) + [o.name for o in bpy.data.collections[HP].objects if o.name.startswith(('G19_BASE', 'G19_BANDOULIERE', 'G19_COL'))]
        out = {}; bvb = _bvh(base)
        for nom, d in sorted(T['dalles'].items(), key=lambda kv: kv[1]['couche']):
            dl = Dalle(nom, d); dl.sur_porteur(PORTEUR); nh = dl.degager(bvb)
            o = dl.haut(seed=sum(map(ord, nom)) * 7 % 991); E['dalles'][nom] = dl; E['hp'].append(o.name)
            out[nom] = dict(t0=round(dl.t0, 3), degage=nh, tris=K.tris(o))
        return out
    if etape == 'noyau':
        # socle de chaque dalle : même contour rentré de 7 mm, de la face inférieure jusqu'à 7 cm plus bas (dans le corps) :
        # pas de jour sous les dalles vu de côté, l'épaisseur visible reste celle de la dalle
        out = []
        for nom, dl in E['dalles'].items():
            c = DT.decaler(dl.c, 0.007); V, F = DT.prisme(c, 0.07, (), pas_bord=0.01, pas_int=0.02)
            a_, b_, h = V[:, 0], V[:, 1], V[:, 2]; top = monde(a_, b_, dl.t(a_, b_))
            P = top - dl.n[None, :] * (dl.ep + 0.07 - h)[:, None] + dl.n[None, :] * 0.002
            o = DT.objet('E19_SOCLE_%s_HP' % nom, P, F, PIERRE, HP); E['hp'].append(o.name); out.append(o.name)
        return out
    if etape == 'dos':
        ym = 0.02; out = []
        for nom in ('A', 'D', 'C', 'B'):
            o = bpy.data.objects['E19_DALLE_%s_HP' % nom]; m = miroir_y(o, ym, 'E19_DALLE_%s_DOS_HP' % nom); E['hp'].append(m.name); out.append(m.name)
        return out
    if etape == 'joints':
        out = []
        for i, p in enumerate(T['fissures_lumineuses']):
            o = ruban(p, nom='E19_JOINT_%d_HP' % i); E['hp'].append(o.name); out.append(o.name)
        return out
    if etape == 'laiton':
        c = np.array([ab(p) for p in T['laiton']['contour']]); b = _bvh([n for n in E['hp'] if n.startswith('E19_DALLE')] + list(CORPS))
        n = np.array([-0.55, -0.70, 0.45]); n /= np.linalg.norm(n); cen = c.mean(0)
        q = monde(np.array([cen[0]]), np.array([cen[1]]), np.array([-0.8]))[0]; h = b.ray_cast(Vector(q), Vector(W_), 1.6); t0 = h[3] - 0.8 - 0.004
        def tt(a, b_): return t0 - (n @ R_ * (a - cen[0]) + n @ U_ * (b_ - cen[1])) / (n @ W_)
        def yy(a, b_): return monde(a, b_, tt(a, b_))
        V, F = DT.prisme(c, 0.006, (), pas_bord=0.002, pas_int=0.004); P = yy(V[:, 0], V[:, 1]) - n * (0.006 - V[:, 2:3])
        o = DT.objet('E19_LAITON_HP', P, F, LAITON, HP); DT.biseau(o, 0.0015, 2, 30); DT.remailler(o, 0.0007)
        DT.relief(o, lambda P_: np.tile(n, (len(P_), 1)), cellule=0.01, prof=0.0, bombe=0.0, larg=0.001, grain=0.00008, eclats=0.0005, seed=5); DT.reduire(o, 20000)
        E['hp'].append(o.name); poses = []
        for p in T['laiton']['rivets']:
            a_, b_ = ab(p); q = yy(np.array([a_]), np.array([b_]))[0] + n * 0.0002; poses.append((q, n, np.cross(n, (0, 0, 1))))
        rv = DT.semer('E19_RIVETS_HP', DT.dome(0.0042, 0.0030, 16, 6, collerette=0.0012), poses, LAITON, HP); E['hp'].append(rv.name)
        # sangle de cuir sous la plaque, qui part sous les dalles
        L = DT.decaler(c, -0.004)
        V, F = DT.prisme(L, 0.004, (), pas_bord=0.003, pas_int=0.005); P = yy(V[:, 0], V[:, 1]) - n * (0.010 - V[:, 2:3])
        s = DT.objet('E19_SANGLE_HP', P, F, CUIR, HP); DT.biseau(s, 0.0008, 1, 30); E['hp'].append(s.name)
        return E['hp'][-3:]
