"""Fantassin v18 : GILET de cuir (pièce de référence n° 1), lu sur la planche d'équipement (zoom de la pièce) :
- gilet de base sans manches (emmanchures, coutures de côté et de découpe, piqûres le long des bords, plis de flexion à la taille) ;
- col montant épais en V arrondi devant, piqué en haut et en bas ;
- plastron central en pointe (bord haut en V, bombé, rivets un par un), deux rangs de lames superposées qui finissent en pointe
  (devant et dos), rivets aux coins ; plaque dorsale en pointe ;
- deux bandoulières croisées (devant au sternum, dos entre les omoplates) : perforations d'œillets en paires (vrais trous),
  deux rangs de piqûres, grande boucle carrée de laiton avec ardillon au croisement, passant de cuir ;
- sangle horizontale sous le plastron avec deux pattes rivetées.
Chaque pièce : haut-poly (relief réel) dans la collection V18_HP, bas-poly (même patron) dans V18_BP.
Repère : mètres, -y avant, +x gauche du personnage. Vue de face : u = x, v = z.
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.kdtree import KDTree
import v18pc as K, v18_forme as FO, v18_detail as DT

HP, BP = 'V18_HP', 'V18_BP'
CUIR, LAITON, FIL = 'M18_CUIR', 'M18_LAITON', 'M18_FIL'
_LIGNES = []          # (piece, points 3D, normales) des piqûres, pour les sillons et les points de couture

def _kd(P):
    kd = KDTree(len(P))
    for i, p in enumerate(P): kd.insert(Vector(p), i)
    kd.balance(); return kd

# ---------------------------------------------------------------- plaques plaquées par projection
class Plaque:
    def __init__(self, nom, contour, proj, off, ep=0.0045, bombe=0.0025, rivets=(), piqure=0.0045, seed=1, usure=0.0004, trous=()):
        self.nom, self.c, self.p, self.off, self.ep, self.bombe, self.rivets, self.piq, self.seed, self.usure, self.trous = \
            nom, np.asarray(contour, 'f8'), proj, off, ep, bombe, rivets, piqure, seed, usure, trous
    def haut(self, voxel=0.0014, cible=8000):
        V, F = DT.prisme(self.c, self.ep, self.trous, pas_bord=0.0025, pas_int=0.005, usure=self.usure, seed=self.seed, bombe=self.bombe)
        W = self.p.plaquer(V, self.off); o = DT.objet(self.nom + '_HP', W, F, CUIR, HP); DT.biseau(o, 0.0013, 2, 35); DT.remailler(o, voxel)
        sill = None
        if self.piq:
            L = DT.decaler(self.c, self.piq); L = DT.reechantillonner(L, 0.002); L = np.vstack([L, L[:1]])
            hb = self.ep + self.bombe * 0.35
            P3 = self.p.plaquer(np.column_stack([L, np.full(len(L), hb)]), self.off)
            N3 = np.array([self.p.repere(u, v)[1] for u, v in L]); _LIGNES.append((self.nom, P3, N3)); sill = _kd(P3)
        pr = self.p
        def nref(P):
            return np.tile(-pr.d, (len(P), 1))
        DT.relief(o, nref, cellule=0.030, prof=0.0005, larg=0.0008, bombe=0.00004, cellule2=0.010, prof2=0.0003, eclats=0.0007,
                  seed=self.seed, sillons=sill, distord=0.0018)
        DT.reduire(o, cible); return o
    def bas(self, pas=0.012):
        V, F = DT.prisme(self.c, self.ep, (), pas_bord=pas, pas_int=0.05, usure=0, seed=self.seed, bombe=self.bombe)
        W = self.p.plaquer(V, self.off); o = DT.objet(self.nom + '_BP', W, F, CUIR, BP)
        for p in o.data.polygons: p.use_smooth = True
        return o
    def poses_rivets(self, r=0.0032):
        out = []
        for (u, v) in self.rivets:
            S, n = self.p.repere(u, v); hb = self.ep + self.bombe * 0.6; out.append((S + n * (self.off + hb), n, np.cross(n, (0, 0, 1)) + 1e-6))
        return out

# ---------------------------------------------------------------- sangles plaquées le long d'un tracé
class Sangle:
    def __init__(self, nom, pts, larg, ep=0.004, ferme=True, oeillets=True, appui=None, seed=5, piqure=0.0042, extra_off=0.0):
        self.nom, self.larg, self.ep, self.seed, self.piq = nom, larg, ep, seed, piqure
        self.B = FO.Bande(pts, pas=0.004, ferme=ferme); self.ferme = ferme; self.oeillets = oeillets; self.extra = extra_off
        self.off = self._appui(appui) if appui else np.full(len(self.B.s), 0.003)
    def _appui(self, noms):
        """Décalage le long de la sangle = dessus des pièces déjà posées sous elle (lancer de rayon depuis l'extérieur), lissé."""
        from mathutils.bvhtree import BVHTree
        V, F, o_ = [], [], 0
        for n in noms:
            ob = bpy.data.objects[n]; P = K.wco(ob); V += list(map(tuple, P)); F += [tuple(i + o_ for i in p.vertices) for p in ob.data.polygons]; o_ += len(P)
        bv = BVHTree.FromPolygons(V, F); off = np.zeros(len(self.B.s))
        for i, (c, n, bb) in enumerate(zip(self.B.C, self.B.N, self.B.B)):
            m = 0.0
            for w in (-self.larg / 2, 0, self.larg / 2):
                o2 = c + bb * w + n * 0.05; h = bv.ray_cast(Vector(o2), Vector(-n), 0.08)
                if h[0] is not None: m = max(m, 0.05 - h[3])
            off[i] = m + 0.0007 + self.extra
        for _ in range(4):
            off = np.maximum(off, (np.roll(off, 1) + np.roll(off, -1)) / 2) if self.ferme else off
        return off
    def plaquer(self, SWH):
        S = np.asarray(SWH, 'f8'); s = S[:, 0] % self.B.L if self.ferme else S[:, 0]; off = np.interp(s, self.B.s, self.off)
        P = self.B.plaquer(np.column_stack([S[:, 0], S[:, 1], S[:, 2] + off]), 0.0); return P
    def contour(self):
        L, W = self.B.L, self.larg / 2; return np.array([(0, -W), (L, -W), (L, W), (0, W)])
    def trous(self, pas=0.036, e=0.011, r=0.0022, saut=()):
        T = []
        if not self.oeillets: return T
        for s in np.arange(pas, self.B.L - pas * 0.6, pas):
            if any(a <= s <= b for a, b in saut): continue
            for ds in (-e / 2, e / 2): T.append(DT.cercle((s + ds, 0.0), r, 10)[::-1])
        return T
    def haut(self, voxel=0.0015, cible=30000, saut=()):
        V, F = DT.prisme(self.contour(), self.ep, self.trous(saut=saut), pas_bord=0.003, pas_int=0.0055, usure=0.00035, seed=self.seed)
        W = self.plaquer(V); o = DT.objet(self.nom + '_HP', W, F, CUIR, HP); DT.biseau(o, 0.0012, 2, 35); DT.remailler(o, voxel)
        lignes = []
        for w in (-self.larg / 2 + self.piq, self.larg / 2 - self.piq):
            s = np.arange(0.0, self.B.L, 0.002); P3 = self.plaquer(np.column_stack([s, np.full(len(s), w), np.full(len(s), self.ep)]))
            N3 = self.B.repere(s % self.B.L)[1]; N3 /= np.linalg.norm(N3, axis=1)[:, None]; _LIGNES.append((self.nom, P3, N3)); lignes.append(P3)
        B = self.B
        def nref(P):
            kd = _kd(B.C); return np.array([B.N[kd.find(Vector(p))[1]] for p in P])
        DT.relief(o, nref, cellule=0.026, prof=0.0005, larg=0.0008, bombe=0.00005, cellule2=0.007, prof2=0.0003, eclats=0.0006,
                  seed=self.seed, sillons=_kd(np.vstack(lignes)))
        DT.reduire(o, cible); return o
    def bas(self, pas=0.025):
        L, W = self.B.L, self.larg / 2; s = np.arange(0, L + 1e-6, pas); s[-1] = L; n = len(s)
        V = []; F = []
        for x in s:
            for w, h in ((-W, 0), (W, 0), (W, self.ep), (-W, self.ep)): V.append((x, w, h))
        V = self.plaquer(np.array(V))
        for i in range(n - 1):
            a, b = 4 * i, 4 * (i + 1)
            for k in range(4): F.append([a + k, b + k, b + (k + 1) % 4, a + (k + 1) % 4])
        if not self.ferme: F.append([3, 2, 1, 0]); F.append([4 * (n - 1) + k for k in range(4)])
        o = DT.objet(self.nom + '_BP', V, F, CUIR, BP)
        for p in o.data.polygons: p.use_smooth = True
        return o
    def pose(self, s, w=0.0, h=None):
        h = self.ep if h is None else h; P = self.plaquer(np.array([(s, w, h)]))[0]; C, N, T, B = self.B.repere(s % self.B.L)
        return P, N[0] / np.linalg.norm(N[0]), T[0]

# ---------------------------------------------------------------- tracés (repère monde)
def anneau(z, centre=(0, -0.025), n=48, b=None, rmax=0.4, decal=0.0):
    b = b or FO.bvh(); pts = []
    for k in range(n):
        a = 2 * math.pi * k / n; d = Vector((math.sin(a), -math.cos(a), 0)); c = Vector((centre[0], centre[1], z))
        h = b.ray_cast(c + d * rmax, -d, rmax)
        if h[0] is not None: pts.append(tuple(h[0] + d * decal))
    return pts
BANDOULIERE_D = [(0.150, 0.000, 1.158), (0.110, 0.078, 1.192), (0.040, 0.104, 1.240), (-0.030, 0.104, 1.295), (-0.080, 0.085, 1.370),
                 (-0.105, 0.035, 1.445), (-0.100, -0.030, 1.450), (-0.085, -0.085, 1.400), (-0.045, -0.126, 1.346), (0.000, -0.143, 1.306),
                 (0.060, -0.150, 1.252), (0.112, -0.124, 1.196), (0.145, -0.058, 1.165)]
def miroir(pts): return [(-x, y, z) for x, y, z in pts]

# ---------------------------------------------------------------- construction
def contours():
    """Patrons (vue de face u = x, v = z ; vue de dos u = -x vu de derrière)."""
    C = {}
    C['plastron'] = [(-0.104, 1.252), (-0.050, 1.262), (0.0, 1.270), (0.050, 1.262), (0.104, 1.252), (0.118, 1.204), (0.074, 1.146),
                     (0.0, 1.086), (-0.074, 1.146), (-0.118, 1.204)]
    C['A_c'] = [(-0.060, 1.108), (0.060, 1.108), (0.062, 1.072), (0.0, 1.032), (-0.062, 1.072)]
    C['A_g'] = [(0.048, 1.104), (0.128, 1.101), (0.131, 1.064), (0.094, 1.030), (0.050, 1.060)]
    C['A_d'] = [(-x, z) for x, z in C['A_g']][::-1]
    C['B_c'] = [(-0.064, 1.068), (0.064, 1.068), (0.066, 1.030), (0.0, 0.982), (-0.066, 1.030)]
    C['B_g'] = [(0.052, 1.064), (0.130, 1.061), (0.133, 1.022), (0.097, 0.982), (0.054, 1.018)]
    C['B_d'] = [(-x, z) for x, z in C['B_g']][::-1]
    C['dos'] = [(-0.090, 1.190), (0.0, 1.178), (0.090, 1.190), (0.105, 1.150), (0.0, 1.070), (-0.105, 1.150)]
    return C
def rivets_plaque(c, inset=0.012, idx=None):
    c = np.asarray(c); idx = idx if idx is not None else range(len(c)); d = DT.decaler(c, inset); return [tuple(d[i]) for i in idx]

ETAT = dict(hp=[], bp=[], rivets=[])
def construire(etape):
    """Étapes (une par appel MCP, < 140 s) : 1 gilet de base + col ; 2 lames et plaques ; 3 sangle horizontale + pattes ;
    4 bandoulières, boucle, passant ; 5 rivets et points de couture. L'étape 1 remet l'état à zéro."""
    out = ETAT; pf = FO.Proj((0, 1, 0)); pb = FO.Proj((0, -1, 0)); C = contours()
    if etape == 1:
        _LIGNES.clear(); out.update(hp=[], bp=[], rivets=[]); K.coll(HP); K.coll(BP)
        g = base(); out['hp'].append(g[0].name); out['bp'].append(g[1].name)
        col = Col(); out['hp'].append(col.haut().name); out['bp'].append(col.bas().name)
    elif etape == 2:
        pieces = []
        for vue, p in (('F', pf), ('D', pb)):
            for k, off in (('B', 0.0022), ('A', 0.0068)):
                for s_, sd in (('d', 2), ('g', 3), ('c', 4)):
                    nom = 'G18_%s%s_%s' % (k, s_, vue); co = C['%s_%s' % (k, s_)]
                    pieces.append(Plaque(nom, co, p, off + (0.0045 if s_ == 'c' else 0.0), seed=sum(map(ord, nom)) % 97, rivets=rivets_plaque(co, 0.011, [0, 1])))
        pieces.append(Plaque('G18_PLASTRON', C['plastron'], pf, 0.0115, ep=0.005, bombe=0.004, seed=11,
                             rivets=rivets_plaque(C['plastron'], 0.013, [0, 2, 4, 5, 6, 7, 8, 9])))
        pieces.append(Plaque('G18_PLAQUE_DOS', C['dos'], pb, 0.0115, ep=0.005, bombe=0.003, seed=12, rivets=rivets_plaque(C['dos'], 0.012, [0, 2, 3, 4, 5])))
        for pc in pieces:
            out['hp'].append(pc.haut().name); out['bp'].append(pc.bas().name); out['rivets'] += pc.poses_rivets()
    elif etape == 3:
        sous = [n for n in out['hp'] if n.startswith(('G18_BASE', 'G18_A', 'G18_B'))]
        sh = Sangle('G18_SANGLE_H', anneau(1.098), 0.030, ferme=True, oeillets=False, appui=sous, seed=21)
        out['hp'].append(sh.haut(cible=12000).name); out['bp'].append(sh.bas().name)
        for u in (0.125, -0.125):
            s0 = sh.B.s[int(np.argmin([np.linalg.norm(c[:2] - (u, -0.11)) for c in sh.B.C]))]
            pat = Patte('G18_PATTE_%s' % ('G' if u > 0 else 'D'), sh, s0); out['hp'].append(pat.haut().name); out['bp'].append(pat.bas().name); out['rivets'] += pat.rivets()
    elif etape == 4:
        sous = [n for n in out['hp'] if n.startswith('G18_') and n.endswith('_HP')]
        bd = Sangle('G18_BANDOULIERE_D', BANDOULIERE_D, 0.042, ferme=True, appui=sous, seed=31)
        out['hp'].append(bd.haut(cible=20000).name); out['bp'].append(bd.bas().name)
        bg = Sangle('G18_BANDOULIERE_G', miroir(BANDOULIERE_D), 0.042, ferme=True, appui=sous + [bd.nom + '_HP'], seed=32)
        sx = bg.B.s[int(np.argmin([np.linalg.norm(c - np.array([-0.022, -0.145, 1.318])) for c in bg.B.C]))]
        out['hp'].append(bg.haut(cible=20000, saut=[(sx - 0.055, sx + 0.07)]).name); out['bp'].append(bg.bas().name)
        P, N, T = bg.pose(sx, 0.0, bg.ep + 0.0005)
        bo = DT.boucle_hp('G18_BOUCLE_HP', P, N, T, 0.068, 0.070, 0.0105, 0.006, LAITON); out['hp'] += [bo.name, bo.name + '_ard']
        out['bp'].append(boucle_bas('G18_BOUCLE_BP', P, N, T, 0.068, 0.070, 0.0105, 0.006).name)
        pa = Passant('G18_PASSANT', bg, sx + 0.056); out['hp'].append(pa.haut().name); out['bp'].append(pa.bas().name)
        for ds in (-0.050, 0.050):
            for w in (-0.012, 0.012):
                p_, n_, t_ = bg.pose(sx + ds, w); out['rivets'].append((p_, n_, t_))
    elif etape == 5:
        rv = DT.semer('G18_RIVETS_HP', DT.dome(0.0031, 0.0021, 14, 5, collerette=0.0011), out['rivets'], LAITON, HP); out['hp'].append(rv.name)
        poses = []
        for _, P3, N3 in _LIGNES: poses += DT.couture(P3, N3, 0.0045)
        pt = DT.semer('G18_PIQURES_HP', DT.point_couture(), poses, FIL, HP); out['hp'].append(pt.name)
        out['n_rivets'] = len(out['rivets']); out['n_points'] = len(poses)
    return dict(hp=len(out['hp']), bp=len(out['bp']), rivets=len(out['rivets']), lignes=len(_LIGNES))

# ---------------------------------------------------------------- gilet de base (coque) et col
def base(off=0.0012, ep=0.0035):
    """Coque du gilet tirée du mannequin : bas à 0,955 m, haut sous le col, emmanchures dégagées et lissées ; épaisseur réelle ;
    haut-poly : subdivision, craquelures, plis de flexion à la taille, piqûres d'emmanchure / de bas / de côté / de découpe."""
    f = bpy.data.objects['FORME18']; o = K.copie('FORME18', 'G18_BASE_HP', HP); o.hide_render = False
    o.data.materials.clear(); o.data.materials.append(bpy.data.materials[CUIR])
    P = K.wco(o); x, y, z = P.T; r = np.hypot(x, y + 0.01)
    emm = ((y + 0.018) / 0.088) ** 2 + ((z - 1.37) / 0.165) ** 2 < 1.0          # emmanchure ellipse (vue de côté)
    garde = (z > 0.955) & (z < 1.478) & ~((np.abs(x) > 0.118) & emm) & ~((np.abs(x) > 0.128) & (z > 1.30))
    bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[fc for fc in bm.faces if not all(garde[v.index] for v in fc.verts)], context='FACES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); bm.to_mesh(o.data); bm.free(); o.data.update()
    # lissage du bord (emmanchures nettes) puis repose sur le mannequin
    P = K.wco(o); E = np.array([e.vertices[:] for e in o.data.edges]); bm = bmesh.new(); bm.from_mesh(o.data)
    bd = np.array([v.is_boundary for v in bm.verts]); EB = np.array([[e.verts[0].index, e.verts[1].index] for e in bm.edges if e.is_boundary]); bm.free()
    for _ in range(60): P = FO._lap(P, EB, bd, 0.5)
    b = FO.bvh(); N = np.zeros_like(P)
    for i, p in enumerate(P):
        h = b.find_nearest(Vector(p)); P[i] = np.array(h[0]); N[i] = np.array(h[1])
    P = P + N * off
    sk = FO.peau(3)                                             # jamais de peau (multires 3) à moins de 3 mm sous le gilet
    for i, p in enumerate(P):
        h = sk.find_nearest(Vector(p))
        if h[0] is not None and (Vector(p) - h[0]).dot(h[1]) < 0.0045: P[i] = np.array(h[0] + h[1] * 0.0045)
    K.set_wco(o, P)
    lp = K.copie(o.name, 'G18_BASE_BP', BP)
    m = lp.modifiers.new('dec', 'DECIMATE'); m.ratio = 760 / max(K.tris(lp), 1); K.appliquer_mods(lp)
    m = lp.modifiers.new('ep', 'SOLIDIFY'); m.thickness = ep; m.offset = -1; m.use_rim = True; K.appliquer_mods(lp)
    for p in lp.data.polygons: p.use_smooth = True
    m = o.modifiers.new('sub', 'SUBSURF'); m.levels = 2; K.appliquer_mods(o)
    # lignes de piqûre : bord (emmanchures, bas, haut) décalé de 6 mm vers l'intérieur + coutures de côté et de découpe
    lignes_base(o, ep)
    def nref(P_):
        return np.array([np.array(b.find_nearest(Vector(p))[1]) for p in P_])
    def plis(P_):
        x_, y_, z_ = P_.T; cote = np.clip((np.abs(x_) - 0.08) / 0.05, 0, 1)
        return 0.0007 * np.sin(z_ * 260 + 3 * np.sin(x_ * 40)) * np.clip(1 - np.abs(z_ - 1.06) / 0.07, 0, 1) * cote
    lig = [P3 for n_, P3, _ in _LIGNES if n_ == 'G18_BASE']
    DT.relief(o, nref, cellule=0.030, prof=0.0005, larg=0.0009, bombe=0.00006, cellule2=0.008, prof2=0.00035, seed=41,
              sillons=_kd(np.vstack(lig)) if lig else None, extra=plis)
    DT.reduire(o, 30000)
    m = o.modifiers.new('ep', 'SOLIDIFY'); m.thickness = ep; m.offset = -1; m.use_rim = True; K.appliquer_mods(o)
    for p in o.data.polygons: p.use_smooth = True
    return o, lp
def lignes_base(o, ep):
    """Piqûres du gilet de base : boucles de bord (6 mm à l'intérieur), coutures de côté (x = ±0,15) et de découpe devant."""
    bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table(); P = K.wco(o); b = FO.bvh()
    bset = {v.index for v in bm.verts if v.is_boundary}; vu = set()
    for v0 in list(bset):
        if v0 in vu: continue
        loop = [v0]; vu.add(v0); cur = bm.verts[v0]; prev = None
        while True:
            nx = [e.other_vert(cur) for e in cur.link_edges if e.is_boundary and e.other_vert(cur).index not in vu]
            if not nx: break
            cur = nx[0]; loop.append(cur.index); vu.add(cur.index)
        if len(loop) < 20: continue
        L = P[loop]; L = np.vstack([L, L[:1]]); out = []; nn = []
        for i in range(len(L) - 1):
            p = L[i]; h = b.find_nearest(Vector(p)); n = np.array(h[1]); t = L[i + 1] - L[i - 1 if i else 0]; t /= max(np.linalg.norm(t), 1e-9)
            cen = P.mean(0); inw = np.cross(n, t); inw = inw if inw @ (cen - p) > 0 else -inw
            q = p + inw * 0.006; hq = b.find_nearest(Vector(q)); out.append(np.array(hq[0]) + np.array(hq[1]) * 0.0013); nn.append(np.array(hq[1]))
        _LIGNES.append(('G18_BASE', np.array(out), np.array(nn)))
    bm.free()
    pf = FO.Proj((0, 1, 0)); pb = FO.Proj((0, -1, 0)); ps = {1: FO.Proj((-1, 0, 0)), -1: FO.Proj((1, 0, 0))}
    for sg in (1, -1):
        pr = ps[sg]; zs = np.arange(0.965, 1.215, 0.003); L = []; NN = []
        for z in zs:
            r = pr.repere(0.0 * pr.u[1], z) if False else pr.repere(-0.025 * sg * 0 + 0.0, z)
            if r is None: continue
            L.append(r[0] + r[1] * 0.0013); NN.append(r[1])
        if len(L) > 5: _LIGNES.append(('G18_BASE', np.array(L), np.array(NN)))
        for pr2 in (pf, pb):                                               # découpes princesse (devant et dos)
            L = []; NN = []
            for t in np.linspace(0, 1, 90):
                u = sg * (0.062 - 0.030 * t); v = 1.455 - (1.455 - 1.265) * t; r = pr2.repere(u, v)
                if r is None: continue
                L.append(r[0] + r[1] * 0.0013); NN.append(r[1])
            if len(L) > 5: _LIGNES.append(('G18_BASE', np.array(L), np.array(NN)))

class Col:
    """Col montant : bande fermée autour du cou (z ≈ 1,465 sur le mannequin), haut en V arrondi devant, s'évase légèrement."""
    def __init__(self, z=1.48, ep=0.0055):
        b = FO.bvh(); pts = anneau(z, centre=(0, -0.012), n=40, rmax=0.25)
        # départ au dos (couture arrière)
        i0 = int(np.argmax([p[1] for p in pts])); pts = pts[i0:] + pts[:i0]
        self.B = FO.Bande(pts, pas=0.004, ferme=True); self.ep = ep
    def _haut(self, s):
        a = (s / self.B.L) * 2 * math.pi; front = 0.5 * (1 - np.cos(a))             # 0 au dos, 1 devant
        return 0.052 - 0.024 * front ** 3
    def contour(self, pas=0.004):
        L = self.B.L; s = np.arange(0, L + 1e-9, pas); s[-1] = L
        top = [(x, self._haut(x)) for x in s]; bot = [(x, -0.016) for x in s[::-1]]; return np.array(top + bot)
    def plaquer(self, V):
        V = np.asarray(V, 'f8'); P = self.B.plaquer(np.column_stack([V[:, 0], V[:, 1], V[:, 2]]), 0.0045)
        C, N, T, B = self.B.repere(V[:, 0] % self.B.L); N /= np.linalg.norm(N, axis=1)[:, None]
        return P + N * (np.clip(V[:, 1], 0, None) * 0.18)[:, None]                 # évasement vers le haut
    def haut(self):
        V, F = DT.prisme(self.contour(), self.ep, (), pas_bord=0.0025, pas_int=0.005, usure=0.0003, seed=51)
        o = DT.objet('G18_COL_HP', self.plaquer(V), F, CUIR, HP); DT.biseau(o, 0.0015, 2, 35); DT.remailler(o, 0.0013)
        lig = []
        for f in (lambda s: self._haut(s) - 0.005, lambda s: -0.016 + 0.005):
            s = np.arange(0, self.B.L, 0.002); W = np.array([f(x) for x in s]); P3 = self.plaquer(np.column_stack([s, W, np.full(len(s), self.ep)]))
            N3 = self.B.repere(s)[1]; N3 /= np.linalg.norm(N3, axis=1)[:, None]; _LIGNES.append(('G18_COL', P3, N3)); lig.append(P3)
        B = self.B
        def nref(P):
            kd = _kd(B.C); return np.array([B.N[kd.find(Vector(p))[1]] for p in P])
        DT.relief(o, nref, cellule=0.024, prof=0.0005, larg=0.0008, bombe=0.00005, cellule2=0.007, prof2=0.0003, eclats=0.0006, seed=51,
                  sillons=_kd(np.vstack(lig)))
        DT.reduire(o, 14000); return o
    def bas(self):
        V, F = DT.prisme(self.contour(0.02), self.ep, (), pas_bord=0, pas_int=0.08)
        o = DT.objet('G18_COL_BP', self.plaquer(V), F, CUIR, BP)
        for p in o.data.polygons: p.use_smooth = True
        return o

class Patte:
    """Patte de cuir (2,6 x 3,4 cm) cousue sur la sangle horizontale, un rivet."""
    def __init__(self, nom, sangle, s0):
        self.nom, self.S, self.s0 = nom, sangle, s0
    def _c(self): return np.array([(self.s0 - 0.013, -0.017), (self.s0 + 0.013, -0.017), (self.s0 + 0.013, 0.012), (self.s0, 0.019), (self.s0 - 0.013, 0.012)])
    def _plaquer(self, V): V = np.asarray(V, 'f8'); return self.S.plaquer(np.column_stack([V[:, 0], V[:, 1], V[:, 2] + self.S.ep + 0.0004]))
    def haut(self):
        V, F = DT.prisme(self._c(), 0.0035, (), pas_bord=0.002, pas_int=0.004, usure=0.0003, seed=61)
        o = DT.objet(self.nom + '_HP', self._plaquer(V), F, CUIR, HP); DT.biseau(o, 0.001, 2, 35); DT.remailler(o, 0.0011)
        B = self.S.B
        DT.relief(o, lambda P: np.array([B.N[int(np.argmin(np.linalg.norm(B.C - p, axis=1)))] for p in P]), cellule=0.012, prof=0.0005,
                  larg=0.0009, eclats=0.0005, seed=61)
        DT.reduire(o, 3000); return o
    def bas(self):
        V, F = DT.prisme(self._c(), 0.0035, (), pas_bord=0, pas_int=0.1); o = DT.objet(self.nom + '_BP', self._plaquer(V), F, CUIR, BP); return o
    def rivets(self):
        P = self._plaquer(np.array([(self.s0, 0.002, 0.0035)]))[0]; C, N, T, B = self.S.B.repere(self.s0 % self.S.B.L); n = N[0] / np.linalg.norm(N[0])
        return [(P, n, T[0])]

class Passant:
    """Passant de cuir qui tient le bout de la sangle après la boucle : anneau plat autour de la bandoulière."""
    def __init__(self, nom, sangle, s0, l=0.014, ep=0.003):
        self.nom, self.S, self.s0, self.l, self.ep = nom, sangle, s0, l, ep
    def _V(self, n_s=5, n_c=24):
        W = self.S.larg / 2 + 0.002; H = self.S.ep + 0.0025; R = []
        for k in range(n_c):
            a = 2 * math.pi * k / n_c; R.append((W * np.clip(1.25 * math.cos(a), -1, 1), H * 0.5 + H * 0.5 * np.clip(1.3 * math.sin(a), -1, 1)))
        R = np.array(R); out = []
        for e in (0.0, self.ep):
            for s in np.linspace(self.s0 - self.l / 2, self.s0 + self.l / 2, n_s):
                for w, h in R:
                    sc = 1 + e / max(W, 1e-6); out.append((s, w * sc, (h - H * 0.5) * (1 + e / H) + H * 0.5 - 0.0008))
        return np.array(out), n_s, n_c
    def _mesh(self, n_s, n_c):
        F = []
        for lay in (0, 1):
            o = lay * n_s * n_c
            for i in range(n_s - 1):
                for k in range(n_c):
                    k2 = (k + 1) % n_c; f = [o + i * n_c + k, o + i * n_c + k2, o + (i + 1) * n_c + k2, o + (i + 1) * n_c + k]; F.append(f if lay else f[::-1])
        for i in (0, n_s - 1):
            for k in range(n_c):
                k2 = (k + 1) % n_c; a, b = i * n_c + k, i * n_c + k2; F.append([a, b, b + n_s * n_c, a + n_s * n_c] if i else [b, a, a + n_s * n_c, b + n_s * n_c])
        return F
    def haut(self):
        V, ns, nc = self._V(9, 40); o = DT.objet(self.nom + '_HP', self.S.plaquer(V), self._mesh(ns, nc), CUIR, HP)
        DT.biseau(o, 0.0008, 2, 35); DT.remailler(o, 0.0009); DT.reduire(o, 4000); return o
    def bas(self):
        V, ns, nc = self._V(2, 10); return DT.objet(self.nom + '_BP', self.S.plaquer(V), self._mesh(ns, nc), CUIR, BP)

def boucle_bas(nom, c, n, t, w, h, barre, ep):
    W, H = w / 2, h / 2; ext = np.array([(-W, -H), (W, -H), (W, H), (-W, H)]); inn = DT.decaler(ext, barre)
    V, F = DT.prisme(ext, ep, trous=[inn[::-1]], pas_bord=0, pas_int=1.0); o = DT.objet(nom, DT._place(V, c, n, t), F, LAITON, BP); return o
