"""Fantassin v18 : ÉPAULIÈRE de pierre (pièce de référence n° 2), épaule GAUCHE (+x), lue sur la planche et le splash art :
grosses dalles de pierre grise-bleutée SOMBRE qui se chevauchent en tuiles (la dalle du haut couvre celle du dessous), contours
irréguliers à arêtes cassées et fortement biseautées, épaisseur réelle (2,4 à 3,2 cm), surface craquelée (réseau de Voronoï 3D en
creux + craquelures fines), éclats, grain et petits cratères, GRANDE fissure turquoise émissive qui traverse les dalles (sillon profond
+ masque lumineux « lum »), sangle de cuir qui sort sous la dalle avant avec plaque de laiton rivetée.
Taille : grande comme sur le splash (dépasse l'épaule et le haut du bras : ≈ 40 x 34 cm).
Repère : dôme ellipsoïdal centré sur l'épaule ; patron (u, v) en mètres d'arc : v part du cou (v < 0) et descend sur le bras,
u va de l'arrière (u < 0) vers l'avant (u > 0).
"""
import bpy, math, numpy as np
from mathutils import Vector, noise
from mathutils.kdtree import KDTree
from mathutils.bvhtree import BVHTree
import v18pc as K, v18_forme as FO, v18_detail as DT

HP, BP = 'V18_HP', 'V18_BP'
PIERRE, CUIR, LAITON = 'M18_PIERRE', 'M18_CUIR', 'M18_LAITON'

class Dome:
    def __init__(self, centre=(0.165, -0.012, 1.322), r=(0.15, 0.14, 0.14), haut=(0.30, 0.0, 1.0), rayon_arc=0.15):
        self.c = np.array(centre, 'f8'); self.r = np.array(r, 'f8'); up = np.array(haut, 'f8'); self.up = up / np.linalg.norm(up)
        out = np.array([1.0, 0, 0]) - self.up * self.up[0]; self.out = out / np.linalg.norm(out); self.fwd = np.cross(self.up, self.out)
        if self.fwd[1] > 0: self.fwd = -self.fwd                                    # u > 0 = avant (-y)
        self.R = rayon_arc; self.k = 1.0
    def dir(self, u, v):
        a = v / self.R; b = u / self.R; d = (np.cos(a) * self.up + np.sin(a) * self.out) * np.cos(b) + self.fwd * np.sin(b)
        return d / np.linalg.norm(d)
    def ray(self, d): return self.k / np.sqrt(np.sum((d / self.r) ** 2))
    def rad(self, u, v):
        """Rayon du dôme : carte (u, v) ajustée sur le corps (sinon ellipsoïde)."""
        if getattr(self, 'G', None) is None: return self.ray(self.dir(u, v))
        us, vs, R = self.G; i = np.clip((u - us[0]) / (us[1] - us[0]), 0, len(us) - 1.001); j = np.clip((v - vs[0]) / (vs[1] - vs[0]), 0, len(vs) - 1.001)
        i0, j0 = int(i), int(j); fi, fj = i - i0, j - j0
        return (R[i0, j0] * (1 - fi) * (1 - fj) + R[i0 + 1, j0] * fi * (1 - fj) + R[i0, j0 + 1] * (1 - fi) * fj + R[i0 + 1, j0 + 1] * fi * fj)
    def plaquer(self, UVH, off=0.0):
        out = np.zeros((len(UVH), 3))
        for i, (u, v, h) in enumerate(UVH):
            d = self.dir(u, v); out[i] = self.c + d * (self.rad(u, v) + off + h)
        return out
    def normale_uv(self, u, v, off=0.0, e=0.004):
        a = self.plaquer(np.array([(u + e, v, 0), (u - e, v, 0), (u, v + e, 0), (u, v - e, 0)]), off)
        n = np.cross(a[0] - a[1], a[2] - a[3]); n /= np.linalg.norm(n)
        return n if n @ self.dir(u, v) > 0 else -n
    def plaquer_plat(self, UVH, off, centre, f=0.35, arete=None):
        """Dalle RIGIDE : mélange du dôme et du plan tangent au centre de la dalle (f = part du plan), facettes planes ;
        arete = (hauteur, demi-largeur) : faîtage le long de u au centre (deux pans plans, comme la dalle du haut de la planche)."""
        u0, v0 = centre; d0 = self.dir(u0, v0); S0 = self.c + d0 * (self.rad(u0, v0) + off); n0 = self.normale_uv(u0, v0, off)
        e = 0.002; Su = self.plaquer(np.array([(u0 + e, v0, 0)]), off)[0] - self.plaquer(np.array([(u0 - e, v0, 0)]), off)[0]
        eu = Su - n0 * (Su @ n0); eu /= np.linalg.norm(eu); ev = np.cross(n0, eu)
        if ev @ (self.plaquer(np.array([(u0, v0 + e, 0)]), off)[0] - S0) < 0: ev = -ev
        UVH = np.asarray(UVH, 'f8'); D = self.plaquer(np.column_stack([UVH[:, :2], np.zeros(len(UVH))]), off)
        Pl = S0 + (UVH[:, 0:1] - u0) * eu + (UVH[:, 1:2] - v0) * ev
        Nd = np.array([self.normale_uv(u, v, off) for u, v in UVH[:, :2]]); B = D * (1 - f) + Pl * f; N = Nd * (1 - f) + n0 * f; N /= np.linalg.norm(N, axis=1)[:, None]
        h = UVH[:, 2].copy()
        if arete is not None:
            hh, w = arete; h = h + hh * np.clip(1 - np.abs(UVH[:, 1] - v0) / w, 0, 1)
        return B + N * h[:, None]
    def normale(self, P):
        q = P - self.c; return q / np.linalg.norm(q, axis=1)[:, None]
    def ajuster(self, noms=('HBM18',), marge=0.005, extra=()):
        """Agrandit le dôme jusqu'à ce que sa face intérieure passe partout à >= marge de la peau / des pièces données."""
        V, F, o_ = [], [], 0
        dg = bpy.context.evaluated_depsgraph_get()
        for n in list(noms) + list(extra):
            ob = bpy.data.objects[n]; P = K.evalue(ob, 1) if n == 'HBM18' else K.wco(ob)
            if n == 'HBM18':
                oe = ob.evaluated_get(dg); me = oe.to_mesh(); fs = [tuple(p.vertices) for p in me.polygons]; oe.to_mesh_clear()
                mr = next(m for m in ob.modifiers if m.type == 'MULTIRES'); old = mr.levels; mr.levels = 1; dg.update(); oe = ob.evaluated_get(dg); me = oe.to_mesh()
                P = np.array([v.co[:] for v in me.vertices]); fs = [tuple(p.vertices) for p in me.polygons]; oe.to_mesh_clear(); mr.levels = old
            else: fs = [tuple(p.vertices) for p in ob.data.polygons]
            V += list(map(tuple, P)); F += [tuple(i + o_ for i in f) for f in fs]; o_ += len(P)
        b = BVHTree.FromPolygons(V, F)
        us = np.arange(-0.26, 0.2601, 0.01); vs = np.arange(-0.16, 0.3201, 0.01); R = np.full((len(us), len(vs)), np.nan)
        for i, u in enumerate(us):
            for j, v in enumerate(vs):
                d = self.dir(u, v); o = self.c + d * 0.6; h = b.ray_cast(Vector(o), Vector(-d), 0.6)
                if h[0] is not None: R[i, j] = np.linalg.norm(np.array(h[0]) - self.c)
        base = np.where(np.isnan(R), np.nanmax(R), R) + marge; M = base.copy()
        for _ in range(4):                                   # carte lissée (une coque rigide ne suit pas chaque creux), jamais sous la peau + marge
            for _ in range(8):
                P_ = np.pad(M, 1, mode='edge'); M = (P_[:-2, 1:-1] + P_[2:, 1:-1] + P_[1:-1, :-2] + P_[1:-1, 2:] + 2 * M) / 6
            M = np.maximum(M, base)
        self.G = (us, vs, M); self.k = 1.0; return float(np.nanmean(M))

# ---------------------------------------------------------------- dalles (patrons) : (contour, couche, épaisseur)
DALLES = {
    # dalle du haut (la plus grande, couvre le dessus de l'épaule, côté cou)
    'HAUT': ([(-0.125, -0.045), (-0.020, -0.065), (0.075, -0.055), (0.128, -0.015), (0.120, 0.045), (0.070, 0.085), (0.005, 0.072),
              (-0.060, 0.092), (-0.118, 0.060), (-0.135, 0.005)], 3, 0.030),
    # grande dalle du milieu (sur le deltoïde)
    'MILIEU': ([(-0.135, 0.030), (-0.050, 0.050), (0.040, 0.042), (0.130, 0.058), (0.140, 0.120), (0.095, 0.168), (0.010, 0.158),
                (-0.070, 0.172), (-0.128, 0.135)], 2, 0.028),
    # dalle basse (sur le haut du bras)
    'BAS': ([(-0.110, 0.130), (-0.030, 0.140), (0.060, 0.132), (0.118, 0.150), (0.110, 0.205), (0.050, 0.232), (-0.040, 0.222),
             (-0.105, 0.200)], 1, 0.025),
    # petite dalle avant-cou (celle qui porte la sangle sur la planche)
    'AVANT': ([(0.100, -0.040), (0.150, -0.030), (0.168, 0.015), (0.155, 0.075), (0.118, 0.095), (0.098, 0.030)], 2, 0.024),
    # petite dalle arrière
    'ARRIERE': ([(-0.170, -0.040), (-0.125, -0.050), (-0.112, 0.020), (-0.120, 0.090), (-0.160, 0.100), (-0.178, 0.030)], 1, 0.022),
}
ECHELLE = 1.32                       # agrandissement des patrons (splash : l'épaulière dépasse largement l'épaule)
COUCHE = 0.012                       # surélévation par couche (les dalles du dessus recouvrent celles du dessous)
# grande fissure (u, v) : traverse HAUT -> MILIEU -> BAS en zigzag (planche : du haut-droite vers le bas-gauche)
FISSURE_ = [(0.115, -0.030), (0.080, 0.000), (0.060, 0.010), (0.030, 0.030), (0.020, 0.060), (-0.010, 0.085), (-0.005, 0.110),
           (-0.035, 0.140), (-0.030, 0.170), (-0.055, 0.200), (-0.060, 0.230)]
FISSURE2_ = [(0.020, 0.060), (0.060, 0.090), (0.075, 0.120), (0.110, 0.140)]

FISSURE = [(u * ECHELLE, v * ECHELLE) for u, v in FISSURE_]; FISSURE2 = [(u * ECHELLE, v * ECHELLE) for u, v in FISSURE2_]
def _seg_dist(P2, L):
    """Distance 2D d'un point à une polyligne (u, v) et abscisse."""
    L = np.asarray(L); best = np.full(len(P2), 9.0)
    for a, b in zip(L[:-1], L[1:]):
        ab = b - a; t = np.clip(((P2 - a) @ ab) / (ab @ ab), 0, 1); q = a + t[:, None] * ab; best = np.minimum(best, np.linalg.norm(P2 - q, axis=1))
    return best

def ecorner(c, seed):
    """Coins cassés : chaque coin a une chance d'être tronqué (éclat franc, arête cassée)."""
    rng = np.random.default_rng(seed); c = np.asarray(c, 'f8'); out = []
    for i in range(len(c)):
        a, p, b = c[i - 1], c[i], c[(i + 1) % len(c)]
        if rng.random() < 0.45:
            t1 = rng.uniform(0.10, 0.22); t2 = rng.uniform(0.10, 0.22); out += [p + (a - p) * t1, p + (b - p) * t2]
        else: out.append(p)
    return np.array(out)

def dalle(dome, nom, contour, couche, ep, seed, voxel=0.0019, cible=42000):
    c = ecorner(np.asarray(contour) * ECHELLE, seed)
    V, F = DT.prisme(c, ep, (), pas_bord=0.004, pas_int=0.007, usure=0.0012, seed=seed, bombe=0.0)
    # léger gauchissement propre à la dalle (elles ne sont pas parallèles au dôme)
    rng = np.random.default_rng(seed); tilt = rng.normal(0, 0.06, 2)
    cen = c.mean(0); V = V.copy(); V[:, 2] += (V[:, 0] - cen[0]) * tilt[0] + (V[:, 1] - cen[1]) * tilt[1]
    off = couche * COUCHE
    ar = (0.010, 0.07) if nom.endswith(('HAUT', 'MILIEU')) else None; cen2 = tuple(c.mean(0))
    W = dome.plaquer_plat(V, off, cen2, arete=ar); o = DT.objet(nom + '_HP', W, F, PIERRE, HP)
    DT.biseau(o, 0.006, 1, 30); DT.remailler(o, voxel)
    P = K.wco(o)
    # sillon de la grande fissure : on retrouve (u, v) de chaque sommet par projection inverse approchée (plus proche échantillon du patron)
    G = np.array([(u, v) for u in np.arange(-0.23, 0.23, 0.003) for v in np.arange(-0.14, 0.30, 0.003)])
    GD = np.array([dome.dir(u, v) for u, v in G]); kdd = KDTree(len(GD))
    for i, p in enumerate(GD): kdd.insert(Vector(p), i)
    kdd.balance(); UV = np.array([G[kdd.find(Vector((p - dome.c) / max(np.linalg.norm(p - dome.c), 1e-9)))[1]] for p in P])
    d1 = np.minimum(_seg_dist(UV, FISSURE), _seg_dist(UV, FISSURE2) + 0.0015)
    wz = np.array([0.0026 + 0.0016 * (noise.noise(Vector((u * 40, v * 40, 1.0))) + 1) for u, v in UV])
    sillon = np.clip(1 - d1 / wz, 0, 1)
    def extra(P_):
        return -0.012 * sillon ** 0.7
    st = DT.relief(o, lambda P_: dome.normale(P_), cellule=0.034, prof=0.0012, larg=0.0012, bombe=0.00012, cellule2=0.012, prof2=0.0007,
                   eclats=0.0030, grain=0.00012, seed=seed, distord=0.0025, extra=extra)
    # petits cratères (piqûres) sur le dessus
    P = K.wco(o); Nn = K.normals(o) @ np.array(o.matrix_world)[:3, :3].T; up = np.einsum('ij,ij->i', Nn, dome.normale(P)) > 0.6
    idx = rng.choice(np.where(up)[0], size=min(70, int(up.sum())), replace=False); kdp = KDTree(len(P))
    for i, p in enumerate(P): kdp.insert(Vector(p), i)
    kdp.balance()
    for i in idx:
        r = rng.uniform(0.0012, 0.0035)
        for (co, j, dd) in kdp.find_range(Vector(P[i]), r):
            P[j] -= Nn[j] * 0.0012 * (1 - (dd / r) ** 2) * (r / 0.0035)
    K.set_wco(o, P)
    # masque lumineux : cœur de la fissure = 1, halo de 8 mm
    halo = np.clip(1 - d1 / 0.006, 0, 1) ** 2 * 0.25; lum = np.maximum(sillon ** 0.8, halo)
    ca = o.data.color_attributes.new('lum', 'FLOAT_COLOR', 'POINT'); ca.data.foreach_set('color', np.column_stack([lum, lum, lum, np.ones(len(lum))]).astype('f4').ravel())
    DT.reduire(o, cible)
    # bas-poly : même patron, bord au pas de 2,5 cm, gauchissement identique, biseau d'une rangée (lecture des arêtes)
    Vb, Fb = DT.prisme(c, ep, (), pas_bord=0.025, pas_int=0.035, bombe=0.0)
    Vb = Vb.copy(); Vb[:, 2] += (Vb[:, 0] - cen[0]) * tilt[0] + (Vb[:, 1] - cen[1]) * tilt[1]
    lp = DT.objet(nom + '_BP', dome.plaquer_plat(Vb, off, cen2, arete=ar), Fb, PIERRE, BP); DT.biseau(lp, 0.004, 1, 30)
    for p in lp.data.polygons: p.use_smooth = True
    return o, lp

def sangle(dome, b_hp):
    """Sangle de cuir qui sort sous la dalle AVANT et descend sur la poitrine, plaque de laiton rectangulaire à deux rivets."""
    import v18_gilet as GI
    a = dome.plaquer(np.array([(0.150 * ECHELLE, 0.000, 0.0)]), 0.0)[0]
    pts = [tuple(a + np.array([0.0, 0.0, 0.0])), (0.118, -0.118, 1.355), (0.092, -0.138, 1.300), (0.070, -0.148, 1.250)]
    s = GI.Sangle('E18_SANGLE', pts, 0.034, ep=0.0045, ferme=False, oeillets=True, appui=b_hp, seed=71)
    hp = s.haut(cible=9000); bp = s.bas(0.02)
    sp = 0.075; P, N, T = s.pose(sp, 0.0, s.ep + 0.0004)
    V, F = DT.prisme(np.array([(-0.021, -0.016), (0.021, -0.016), (0.021, 0.016), (-0.021, 0.016)]), 0.004, (), pas_bord=0.002, pas_int=0.003)
    pl = DT.objet('E18_PLAQUE_LAITON_HP', DT._place(V[:, [1, 0, 2]], P, N, T), F, LAITON, HP); DT.biseau(pl, 0.0012, 3, 30); DT.remailler(pl, 0.0006)
    DT.relief(pl, lambda P_: np.tile(N, (len(P_), 1)), cellule=0.008, prof=0.0, larg=0.001, grain=0.00006, eclats=0.0004, seed=72); DT.reduire(pl, 5000)
    Vb, Fb = DT.prisme(np.array([(-0.021, -0.016), (0.021, -0.016), (0.021, 0.016), (-0.021, 0.016)]), 0.004, (), pas_bord=0, pas_int=1)
    plb = DT.objet('E18_PLAQUE_LAITON_BP', DT._place(Vb[:, [1, 0, 2]], P, N, T), Fb, LAITON, BP)
    rv = []
    for dt in (-0.013, 0.013):
        rv.append((P + T * dt + N * 0.004, N, T))
    r = DT.semer('E18_RIVETS_HP', DT.dome(0.0034, 0.0024, 14, 5), rv, LAITON, HP)
    return [hp.name, pl.name, r.name], [bp.name, plb.name]

def construire(sous=()):
    """Dôme ajusté sur la peau + les pièces du gilet qui passent sur l'épaule ; dalles ; sangle. Renvoie (HP, BP)."""
    dome = Dome(); k = dome.ajuster(extra=sous)
    hp, bp = [], []
    for i, (nom, (c, couche, ep)) in enumerate(DALLES.items()):
        o, lp = dalle(dome, 'E18_DALLE_' + nom, c, couche, ep, seed=101 + i); hp.append(o.name); bp.append(lp.name)
    h2, b2 = sangle(dome, list(sous)); hp += h2; bp += b2
    return dict(k=round(k, 3), hp=hp, bp=bp)
