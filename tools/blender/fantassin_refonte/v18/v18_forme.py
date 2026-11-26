"""Fantassin v18 : « mannequin de couture » (FORME18) et placage des pièces dessus.
- `forme()` : copie du maillage de base HBM18 limitée au torse et au cou (bras, jambes retirés), lissée (plus d'abdominaux ni de creux
  entre les pectoraux : un vêtement de cuir épais ne les épouse pas), repoussée à >= `marge` au-dessus de la peau réelle (multires
  niveau 2), puis subdivisée (surface lisse pour le placage).
- `Proj` : projection planaire (vue de face, de dos, de dessus...) : un point (u, v) du plan est envoyé le long de la direction de
  vue sur le mannequin ; repère local (S, T, B, N) par différences finies (normale lisse, pas de facettes).
- `Bande` : repère le long d'un tracé posé sur le mannequin (sangles) : (s, w, h) -> C(s) + B(s) w + N(s) h, sans distorsion.
Repère : mètres, -y avant, +x gauche du personnage.
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v18pc as K
from v17_anatomie import ss

def _lap(P, E, m, f):
    S = np.zeros_like(P); N = np.zeros(len(P)); np.add.at(S, E[:, 0], P[E[:, 1]]); np.add.at(S, E[:, 1], P[E[:, 0]])
    np.add.at(N, E[:, 0], 1); np.add.at(N, E[:, 1], 1); L = S / np.maximum(N, 1)[:, None]; P = P.copy(); ok = m & (N > 0)
    P[ok] = P[ok] * (1 - f) + L[ok] * f; return P

_PEAU = {}
def peau(niveau=2, neuf=False):
    """BVH de la peau réelle (HBM18 évalué au niveau multires donné)."""
    if niveau in _PEAU and not neuf: return _PEAU[niveau]
    o = bpy.data.objects['HBM18']; mr = next((m for m in o.modifiers if m.type == 'MULTIRES'), None); old = mr.levels; mr.levels = niveau
    dg = bpy.context.evaluated_depsgraph_get(); dg.update(); oe = o.evaluated_get(dg); me = oe.to_mesh()
    V = [tuple(v.co) for v in me.vertices]; F = [tuple(p.vertices) for p in me.polygons]; oe.to_mesh_clear(); mr.levels = old
    _PEAU[niveau] = BVHTree.FromPolygons(V, F); return _PEAU[niveau]

def forme(nom='FORME18', lissage=30, marge=0.0035, subdiv=2):
    o = K.copie('HBM18', nom); [o.modifiers.remove(m) for m in list(o.modifiers)]
    for k in list(o.keys()): del o[k]
    P = K.co(o); x, y, z = P.T; ax = np.abs(x)
    lo = 0.13 + 0.06 * (1 - ss(1.15, 1.28, z)); bras = (ax > lo + 0.035) & (z > 0.72)
    garde = (z > 0.80) & ~bras
    bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if not all(garde[v.index] for v in f.verts)], context='FACES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); bm.to_mesh(o.data); bm.free(); o.data.update()
    P = K.co(o); E = np.array([e.vertices[:] for e in o.data.edges]); bm = bmesh.new(); bm.from_mesh(o.data)
    bd = np.array([v.is_boundary for v in bm.verts]); bm.free(); b = peau(2)
    libre = ~bd & (P[:, 2] < 1.505)
    for it in range(lissage):
        P = _lap(P, E, libre, 0.5)
        if it % 5 == 4 or it == lissage - 1:
            for i in np.where(libre)[0]:
                h = b.find_nearest(Vector(P[i]))
                if h[0] is None: continue
                s = (Vector(P[i]) - h[0]).dot(h[1])
                if s < marge: P[i] = np.array(h[0] + h[1] * marge)
    K.set_co(o, P)
    if subdiv:
        m = o.modifiers.new('sub', 'SUBSURF'); m.levels = subdiv; K.appliquer_mods(o)
    o.hide_render = True; return o

def _hull_sup(t, d):
    """Enveloppe concave supérieure de d(t) (corde tendue par-dessus les creux)."""
    pts = []
    for x, y in zip(t, d):
        while len(pts) >= 2 and (pts[-1][0] - pts[-2][0]) * (y - pts[-2][1]) - (pts[-1][1] - pts[-2][1]) * (x - pts[-2][0]) >= 0: pts.pop()
        pts.append((x, y))
    a = np.array(pts); return np.interp(t, a[:, 0], a[:, 1])
def combler(nom='FORME18', zone=((-0.15, 0.15), (1.02, 1.42)), pas=0.004, passes=2):
    """Le cuir épais ne suit pas le creux sous les pectoraux ni le sillon du sternum : la face avant du mannequin est remplacée par
    son enveloppe tendue (verticale puis horizontale, deux passes). Seuls les sommets du devant (normale vers -y) avancent."""
    o = bpy.data.objects[nom]; b = bvh(nom, neuf=True); pr = Proj((0, 1, 0), b=b)
    xs = np.arange(zone[0][0], zone[0][1] + 1e-9, pas); zs = np.arange(zone[1][0], zone[1][1] + 1e-9, pas)
    D = np.full((len(zs), len(xs)), np.nan)
    for i, z in enumerate(zs):
        for j, x in enumerate(xs):
            h = pr.hit(x, z)
            if h is not None: D[i, j] = -h[1]
    E = D.copy()
    for _ in range(passes):
        for j in range(len(xs)):
            ok = ~np.isnan(E[:, j])
            if ok.sum() > 3: E[ok, j] = _hull_sup(zs[ok], E[ok, j])
        for i in range(len(zs)):
            ok = ~np.isnan(E[i]) & (np.abs(xs) < 0.11)
            if ok.sum() > 3: E[i, ok] = np.maximum(E[i, ok], _hull_sup(xs[ok], E[i, ok]))
    dE = np.nan_to_num(E - D)
    P = K.wco(o); Nn = K.normals(o); x, y, z = P.T
    jx = np.clip(np.round((x - xs[0]) / pas).astype(int), 0, len(xs) - 1); iz = np.clip(np.round((z - zs[0]) / pas).astype(int), 0, len(zs) - 1)
    w = np.clip((-Nn[:, 1] - 0.3) / 0.4, 0, 1) * ((x >= xs[0]) & (x <= xs[-1]) & (z >= zs[0]) & (z <= zs[-1]))
    w *= np.clip((0.15 - np.abs(x)) / 0.03, 0, 1) * np.clip((z - zs[0]) / 0.04, 0, 1) * np.clip((zs[-1] - z) / 0.04, 0, 1)
    P[:, 1] -= dE[iz, jx] * w; K.set_wco(o, P); bvh(nom, neuf=True); return float(dE.max())

_F = {}
def bvh(nom='FORME18', neuf=False):
    if nom in _F and not neuf: return _F[nom]
    o = bpy.data.objects[nom]; P = K.wco(o); _F[nom] = BVHTree.FromPolygons([tuple(p) for p in P], [tuple(p.vertices) for p in o.data.polygons]); return _F[nom]

class Proj:
    """Projection planaire : dir = direction de visée (vers le corps) ; u le long de `droite`, v le long de `haut`."""
    def __init__(self, direction=(0, 1, 0), haut=(0, 0, 1), b=None, origine=(0, 0, 0), recul=1.0):
        self.d = np.array(direction, 'f8') / np.linalg.norm(direction); h = np.array(haut, 'f8'); h = h - self.d * (h @ self.d); self.v = h / np.linalg.norm(h)
        self.u = np.cross(self.d, self.v); self.b = b or bvh(); self.o = np.array(origine, 'f8'); self.recul = recul
    def hit(self, u, v):
        p = self.o + self.u * u + self.v * v - self.d * self.recul; h = self.b.ray_cast(Vector(p), Vector(self.d), 3.0)
        return None if h[0] is None else np.array(h[0])
    def repere(self, u, v, e=0.006):
        S = self.hit(u, v)
        if S is None: return None
        a = self.hit(u + e, v); b_ = self.hit(u - e, v); c = self.hit(u, v + e); d = self.hit(u, v - e)
        Tu = (a if a is not None else S) - (b_ if b_ is not None else S); Tv = (c if c is not None else S) - (d if d is not None else S)
        n = np.cross(Tu, Tv); nn = np.linalg.norm(n)
        if nn < 1e-12: n = -self.d
        else: n = n / nn
        if n @ self.d > 0: n = -n
        return S, n
    def plaquer(self, UVH, off):
        """Points (u, v, h) -> monde : S(u, v) + N(u, v) (off + h). Les (u, v) hors silhouette prennent le repère du point valide voisin."""
        out = np.zeros((len(UVH), 3)); cache = {}
        for i, (u, v, h) in enumerate(UVH):
            k = (round(u, 5), round(v, 5)); r = cache.get(k)
            if r is None:
                r = self.repere(u, v)
                if r is None:
                    for s in (0.5, 0.75, 0.9):
                        r = self.repere(u * s, v)
                        if r is not None: break
                cache[k] = r
            S, n = r; out[i] = S + n * (off + h)
        return out

class Bande:
    """Repère le long d'un tracé (points monde) posé sur le mannequin : C(s) sur la surface, N normale, T tangente, B = N x T."""
    def __init__(self, pts, b=None, pas=0.004, ferme=False, lisse=True):
        import v17_geo as G
        self.b = b or bvh(); C = G.lisse(pts, pas) if lisse else np.asarray(pts, 'f8')
        if ferme: C = C[:-1]
        Q = []; N = []
        for p in C:
            h = self.b.find_nearest(Vector(p)); Q.append(np.array(h[0])); N.append(np.array(h[1]))
        Q = np.array(Q); N = np.array(N)
        for _ in range(6):                                    # lissage des normales (facettes du mannequin)
            N = (np.roll(N, 1, 0) + 2 * N + np.roll(N, -1, 0)) / 4 if ferme else np.vstack([N[:1], (N[:-2] + 2 * N[1:-1] + N[2:]) / 4, N[-1:]])
            N /= np.linalg.norm(N, axis=1)[:, None]
        n = len(Q); T = (np.roll(Q, -1, 0) - np.roll(Q, 1, 0)) if ferme else np.gradient(Q, axis=0)
        T = T - N * np.einsum('ij,ij->i', T, N)[:, None]; T /= np.linalg.norm(T, axis=1)[:, None]; B = np.cross(N, T)
        L = np.linalg.norm(np.diff(np.vstack([Q, Q[:1]]) if ferme else Q, axis=0), axis=1); self.s = np.r_[0, np.cumsum(L)]
        if ferme: Q, N, T, B = [np.vstack([a, a[:1]]) for a in (Q, N, T, B)]
        self.C, self.N, self.T, self.B, self.L, self.ferme = Q, N, T, B, self.s[-1], ferme
    def _i(self, s, A):
        return np.stack([np.interp(s, self.s, A[:, j]) for j in range(3)], -1)
    def plaquer(self, SWH, off):
        S = np.asarray(SWH, 'f8'); s = S[:, 0] % self.L if self.ferme else np.clip(S[:, 0], 0, self.L)
        C, N, B = self._i(s, self.C), self._i(s, self.N), self._i(s, self.B)
        N /= np.linalg.norm(N, axis=1)[:, None]; B /= np.linalg.norm(B, axis=1)[:, None]
        return C + B * S[:, 1:2] + N * (off + S[:, 2:3])
    def repere(self, s):
        s = np.atleast_1d(s); return self._i(s, self.C), self._i(s, self.N), self._i(s, self.T), self._i(s, self.B)
