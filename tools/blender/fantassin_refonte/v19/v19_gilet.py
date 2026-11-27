"""Fantassin v19 : GILET DÉCALQUÉ sur la planche d'équipement (2e pièce du bas), pas réinterprété.
Méthode : chaque plaque relevée sur le recadrage (polygone en pixels, `v19_trace.json`) -> contour monde (x, z) par le repère
`gilet.repere` -> prisme d'ÉPAISSEUR RÉELLE (7 à 13 mm) plaqué sur le mannequin par projection de face -> décalage = dessus des
plaques déjà posées sous elle (lancer de rayons dans l'emprise : vraies couches empilées) -> biseau franc -> remaillage fin ->
relief (craquelures en écailles, craquelures fines, éclats d'arête, coutures gravées) -> réduction. Dos : mêmes lames en miroir.
Bandoulières : tracé de face relevé sur l'image, prolongé sur l'épaule et dans le dos (X dans le dos) ; B passe DESSUS ;
boucle de laiton au point relevé (35 % de la largeur depuis la gauche de l'image = côté droit du personnage).
    import v19_gilet as GI ; GI.construire(1..6)   (un appel MCP par étape ; minuteur K.bg pour les longues)
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v19pc as K, v18_forme as FO, v18_detail as DT, v18_gilet as G18

HP, BP = 'V19_HP', 'V19_BP'
CUIR, LAITON, FIL = 'M19_CUIR', 'M19_LAITON', 'M19_FIL'
G18.CUIR, G18.LAITON, G18.FIL, G18.HP, G18.BP = CUIR, LAITON, FIL, HP, BP
T = K.TRACE['gilet']
ETAT = dict(hp=[], bp=[], rivets=[], decal={})

def xz(p): return np.array(K.gilet_xz(*p))
def contour(px): return np.array([xz(p) for p in px])

def _bvh(noms):
    V, F, o_ = [], [], 0
    for n in noms:
        ob = bpy.data.objects[n]; P = K.wco(ob); V += list(map(tuple, P)); F += [tuple(i + o_ for i in p.vertices) for p in ob.data.polygons]; o_ += len(P)
    return BVHTree.FromPolygons(V, F) if V else None

class Champ:
    """Hauteur des pièces déjà posées sous une plaque, sur une grille (u, v) de son emprise : max local (rayon `dil`) puis lissage ;
    la plaque suit ce champ (+ marge) : elle repose SUR les plaques du dessous et se relève en écaille là où elle les chevauche."""
    def __init__(self, c, proj, dessous, pas=0.004, dil=0.012, lis=0.008, marge=0.0012):
        b = _bvh(dessous); lo, hi = c.min(0) - 0.03, c.max(0) + 0.03
        self.u = np.arange(lo[0], hi[0], pas); self.v = np.arange(lo[1], hi[1], pas); H = np.zeros((len(self.v), len(self.u)))
        if b is not None:
            for j, v in enumerate(self.v):
                for i, u in enumerate(self.u):
                    r = proj.repere(u, v)
                    if r is None: continue
                    S, n = r; h = b.ray_cast(Vector(S + n * 0.12), Vector(-n), 0.2)
                    if h[0] is not None: H[j, i] = max(0.0, 0.12 - h[3])
        k = max(1, int(round(dil / pas))); D = H.copy()
        for dj in range(-k, k + 1):
            for di in range(-k, k + 1):
                if dj * dj + di * di <= k * k: D = np.maximum(D, np.roll(np.roll(H, dj, 0), di, 1))
        m = max(1, int(round(lis / pas)))
        for _ in range(2):
            A = np.zeros_like(D); n_ = 0
            for dj in range(-m, m + 1):
                for di in range(-m, m + 1): A += np.roll(np.roll(D, dj, 0), di, 1); n_ += 1
            D = np.maximum(A / n_, D * 0.85)
        self.H = D + marge; self.pas = pas
    def __call__(self, U, V):
        fu = np.clip((U - self.u[0]) / self.pas, 0, len(self.u) - 1.001); fv = np.clip((V - self.v[0]) / self.pas, 0, len(self.v) - 1.001)
        i, j = fu.astype(int), fv.astype(int); a, b = fu - i, fv - j; H = self.H
        return (H[j, i] * (1 - a) * (1 - b) + H[j, i + 1] * a * (1 - b) + H[j + 1, i] * (1 - a) * b + H[j + 1, i + 1] * a * b)
    def maxi(self, c): 
        Q = DT.reechantillonner(c, 0.004); return float(self(Q[:, 0], Q[:, 1]).max())

class Plaque19(G18.Plaque):
    """Plaque v18 (patron -> prisme -> placage) avec biseau franc plus large, détail plus fin et coutures gravées supplémentaires."""
    def __init__(self, *a, seams=(), **k):
        super().__init__(*a, **k); self.seams = seams
    def _h(self, V):
        V = np.array(V, 'f8'); V[:, 2] += self.champ(V[:, 0], V[:, 1]); return V
    def bas(self, pas=0.010):
        V, F = DT.prisme(self.c, self.ep, (), pas_bord=pas, pas_int=0.02, usure=0, seed=self.seed, bombe=self.bombe)
        W = self.p.plaquer(self._h(V), 0.0); o = DT.objet(self.nom + '_BP', W, F, CUIR, BP)
        for p in o.data.polygons: p.use_smooth = True
        return o
    def poses_rivets(self, r=0.0032): return []
    def haut(self, voxel=0.0009, cible=90000):
        V, F = DT.prisme(self.c, self.ep, self.trous, pas_bord=0.0022, pas_int=0.0045, usure=self.usure, seed=self.seed, bombe=self.bombe)
        V = self._h(V); W = self.p.plaquer(V, 0.0); o = DT.objet(self.nom + '_HP', W, F, CUIR, HP); DT.biseau(o, 0.0024, 2, 35); DT.remailler(o, voxel)
        L = DT.decaler(self.c, self.piq); L = DT.reechantillonner(L, 0.002); L = np.vstack([L, L[:1]]); hb = self.ep + self.bombe * 0.35
        P3 = self.p.plaquer(self._h(np.column_stack([L, np.full(len(L), hb)])), 0.0); N3 = np.array([self.p.repere(u, v)[1] for u, v in L])
        G18._LIGNES.append((self.nom, P3, N3)); pts = [P3]
        for s in self.seams:                                   # coutures / jointures gravées (losange du plastron, axe des lames)
            s = DT.reechantillonner(np.asarray(s), 0.0015)[: max(2, int(len(s) * 0))] if False else np.asarray(s)
            ss = np.vstack([np.linspace(s[i], s[i + 1], max(2, int(np.linalg.norm(s[i + 1] - s[i]) / 0.0012))) for i in range(len(s) - 1)])
            pts.append(self.p.plaquer(self._h(np.column_stack([ss, np.full(len(ss), hb)])), 0.0))
        sill = G18._kd(np.vstack(pts)); pr = self.p
        DT.relief(o, lambda P: np.tile(-pr.d, (len(P), 1)), cellule=0.024, prof=0.0007, larg=0.0009, bombe=0.00012, cellule2=0.008,
                  prof2=0.00035, eclats=0.0007, grain=0.00004, seed=self.seed, sillons=sill, sillon_prof=0.0009, sillon_larg=0.0016, distord=0.0022)
        DT.reduire(o, cible); return o

class Proj19(FO.Proj):
    """Projection de face/dos ; hors silhouette du mannequin (bords des lames de côté) : repère du dernier point valide vers l'axe,
    prolongé vers l'extérieur le long de sa normale (la plaque s'enroule sur le flanc au lieu de s'écraser)."""
    def repere(self, u, v, e=0.006):
        r = FO.Proj.repere(self, u, v, e)
        if r is not None: return r
        lo, hi = 0.0, 1.0
        if FO.Proj.repere(self, 0.0, v, e) is None: return None
        for _ in range(14):
            m = (lo + hi) / 2
            if FO.Proj.repere(self, u * m, v, e) is None: hi = m
            else: lo = m
        S, n = FO.Proj.repere(self, u * lo, v, e); ex = abs(u) * (1 - lo)
        return S + n * ex, n

def serrer(c, pr, k=0.85):
    """Ramène les sommets hors silhouette du mannequin juste à l'intérieur (le décalage des couches redonne la largeur)."""
    out = []
    for u, v in c:
        if FO.Proj.repere(pr, u, v) is None and FO.Proj.repere(pr, 0.0, v) is not None:
            lo, hi = 0.0, 1.0
            for _ in range(16):
                m = (lo + hi) / 2
                if FO.Proj.repere(pr, u * m, v) is None: hi = m
                else: lo = m
            u = u * lo * k
        out.append((u, v))
    return np.array(out)

def plaques(vue):
    """Liste ordonnée (couche croissante) des plaques de face ('F') ou de dos ('D', mêmes lames, sans plastron chevrons ni pattes)."""
    pr = Proj19((0, 1, 0)) if vue == 'F' else Proj19((0, -1, 0)); out = []
    for nom, d in sorted(T['pieces'].items(), key=lambda kv: kv[1]['couche']):
        if vue == 'D' and nom.startswith(('col_', 'torse_', 'patte_')): continue
        c = serrer(contour(d['contour']), pr)
        if vue == 'D': c = c[::-1]                           # dos : u = -x (miroir) ; garder le sens trigonométrique
        seams = [contour(s) for s in d['seams']]
        out.append((nom, d['couche'], c, d['ep'], pr, seams))
    return out

def poser_rivets(noms):
    """Rivets aux positions relevées : rayon de face sur les plaques construites -> point + normale."""
    b = _bvh(noms); out = []
    for p in T['rivets']:
        x, z = xz(p); h = b.ray_cast(Vector((x, -0.6, z)), Vector((0, 1, 0)), 1.0)
        if h[0] is not None: n = np.array(h[1]); out.append((np.array(h[0]) + n * 0.0003, n, np.cross(n, (0, 0, 1)) + 1e-6))
    return out

def construire(etape, vues=('F', 'D')):
    """1 : base + col (copies v18) ; 2 : plaques de face ; 3 : plaques de dos ; 4 : bandoulières + boucle + passant ;
    5 : rivets + points de couture ; 6 : bas-polys."""
    E = ETAT
    if etape == 1:
        G18._LIGNES.clear(); E.update(hp=[], bp=[], rivets=[], decal={}); K.coll(HP); K.coll(BP)
        for src in ('G18_BASE_HP', 'G18_COL_HP'):
            K.remove(src.replace('G18', 'G19')); o = K.copie(src, src.replace('G18', 'G19'), HP); o.hide_render = False; E['hp'].append(o.name)
            o.data = o.data.copy()
        return dict(hp=E['hp'], decoupe=decouper_base())
    if etape in (2, 3):
        vue = 'F' if etape == 2 else 'D'; faits = []
        for nom, couche, c, ep, pr, seams in plaques(vue):
            dessous = [n for n in E['hp'] if n.startswith(('G19_BASE', 'G19_COL'))] + [n for n in E['hp'] if E['decal'].get(n, (99,))[0] < couche and n.endswith('_%s_HP' % vue)]
            ch = Champ(c, pr, dessous); off = ch.maxi(c); nomo = 'G19_%s_%s' % (nom, vue)
            pc = Plaque19(nomo, c, pr, 0.0, ep=ep, bombe=0.0016 if ep > 0.009 else 0.0008, seed=sum(map(ord, nomo)) % 97, piqure=0.0045, usure=0.0006, seams=seams)
            pc.champ = ch
            o = pc.haut(); E['hp'].append(o.name); E['decal'][o.name] = (couche, off); faits.append((o.name, round(off * 1000, 1), K.tris(o)))
            ETAT.setdefault('plaques', {})[o.name] = pc
        return faits
    if etape == 4:
        sous = [n for n in E['hp'] if n.startswith('G19_') and n.endswith('_HP')]
        r = {}
        for cle, bas_d in (('A_depuis_epaule_gauche', False), ('B_depuis_epaule_droite', True)):
            pts = trace_bandouliere(cle); larg = T['bandoulieres'][cle]['larg_px'] * K.TRACE['gilet']['repere']['sx']
            nom = 'G19_BANDOULIERE_' + cle[0]
            sg = G18.Sangle(nom, pts, larg, ep=0.0095, ferme=True, appui=sous, seed=31 if cle[0] == 'A' else 32, piqure=0.0045)
            saut = []
            if cle[0] == 'B':
                bx, bz = xz(T['boucle']['centre']); cand = np.arange(0.0, sg.B.L, 0.002)
                Pc = np.array([sg.pose(c_, 0.0)[0] for c_ in cand]); dd = np.hypot(Pc[:, 0] - bx, Pc[:, 2] - bz) + 5 * (Pc[:, 1] > -0.02)
                sx = cand[int(np.argmin(dd))]; saut = [(sx - 0.05, sx + 0.06)]; E['sx'] = sx; E['sangle_B'] = sg
            o = sg.haut(voxel=0.0011, cible=80000, saut=saut); E['hp'].append(o.name); sous.append(o.name); E.setdefault('sangles', {})[nom] = sg
            r[nom] = dict(L=round(sg.B.L, 3), off_max_mm=round(float(sg.off.max()) * 1000, 1))
        sg = E['sangle_B']; sx = E['sx']; P, N, Tg = sg.pose(sx, 0.0, sg.ep + 0.0006)
        bo = DT.boucle_hp('G19_BOUCLE_HP', P, N, Tg, 0.072, 0.074, 0.013, 0.007, LAITON, coll=HP); E['hp'] += [bo.name, bo.name + '_ard']
        E['boucle'] = (P, N, Tg); pa = G18.Passant('G19_PASSANT', sg, sx + 0.06); E['hp'].append(pa.haut().name)
        for ds in (-0.052, 0.054):
            for w in (-0.013, 0.013):
                p_, n_, t_ = sg.pose(sx + ds, w); E['rivets'].append((p_, n_, t_))
        r['boucle_xz'] = [round(float(P[0]), 3), round(float(P[2]), 3)]; return r
    if etape == 5:
        pl = [n for n in E['hp'] if n.startswith('G19_') and n.endswith('_F_HP')]
        E['rivets'] += poser_rivets(pl)
        rv = DT.semer('G19_RIVETS_HP', DT.dome(0.0034, 0.0024, 16, 6, collerette=0.0012), E['rivets'], LAITON, HP); E['hp'].append(rv.name)
        poses = []
        for _, P3, N3 in G18._LIGNES: poses += DT.couture(P3, N3, 0.0042)
        pt = DT.semer('G19_PIQURES_HP', DT.point_couture(), poses, FIL, HP); E['hp'].append(pt.name)
        return dict(rivets=len(E['rivets']), points=len(poses))
    if etape == 6:
        out = []
        for src in ('G18_BASE_BP', 'G18_COL_BP'):
            n = src.replace('G18', 'G19'); K.remove(n); o = K.copie(src, n, BP); out.append(o.name)
        for nom, pc in E['plaques'].items(): out.append(pc.bas(pas=0.010).name)
        for nom, sg in E['sangles'].items(): out.append(sg.bas(pas=0.018).name)
        P, N, Tg = E['boucle']; out.append(G18.boucle_bas('G19_BOUCLE_BP', P, N, Tg, 0.072, 0.074, 0.013, 0.007).name)
        E['bp'] = out; return dict(bp=len(out), tris=sum(K.tris(bpy.data.objects[n]) for n in out))

def decouper_base(marge=0.004):
    """DÉCALQUE de la silhouette : la coque de base (et le col) sont coupés au contour de la planche (vue de face, x, z) :
    les faces dont le centre tombe hors du contour relevé (dilaté de `marge`) sont retirées ; le col est rabaissé au bord relevé."""
    sil = contour(T['silhouette']); sil = DT.decaler(sil, -marge); out = {}
    for n in ('G19_BASE_HP', 'G19_BASE_BP'):
        o = bpy.data.objects.get(n)
        if o is None: continue
        P = K.wco(o); bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
        C = np.array([[np.mean([P[v.index][0] for v in f.verts]), np.mean([P[v.index][2] for v in f.verts])] for f in bm.faces])
        hors = ~DT.dans(C, sil); bmesh.ops.delete(bm, geom=[f for f, h in zip(bm.faces, hors) if h], context='FACES')
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); bm.to_mesh(o.data); bm.free(); o.data.update()
        out[n] = int(hors.sum())
    zt = K.gilet_xz(0, min(p[1] for p in T['silhouette']))[1]
    for n in ('G19_COL_HP', 'G19_COL_BP'):
        o = bpy.data.objects.get(n)
        if o is None: continue
        P = K.wco(o); z0 = 1.45; zmax = P[:, 2].max(); k = (zt - z0) / max(zmax - z0, 1e-6); m = P[:, 2] > z0
        P[m, 2] = z0 + (P[m, 2] - z0) * k; K.set_wco(o, P); out[n] = round(float(zt), 3)
    return out

def trace_bandouliere(cle):
    """Tracé fermé : partie de face relevée sur l'image (rayon de face sur le mannequin), épaule et dos complétés (X dans le dos)."""
    b = FO.bvh(); front = []
    for p in T['bandoulieres'][cle]['ligne']:
        x, z = xz(p)
        if z > 1.445: continue
        h = b.ray_cast(Vector((x, -0.6, z)), Vector((0, 1, 0)), 1.0)
        if h[0] is not None: front.append(tuple(h[0]))
    if cle[0] == 'B':      # épaule droite du personnage (-x) -> devant -> côté gauche (+x) -> dos -> épaule droite
        dos = [(0.168, 0.010, 1.235), (0.120, 0.085, 1.275), (0.040, 0.105, 1.335), (-0.035, 0.100, 1.395), (-0.090, 0.075, 1.440),
               (-0.148, 0.030, 1.452), (-0.152, -0.025, 1.450)]
    else:
        dos = [(-0.170, 0.010, 1.245), (-0.120, 0.085, 1.285), (-0.040, 0.105, 1.345), (0.035, 0.100, 1.405), (0.090, 0.075, 1.445),
               (0.148, 0.030, 1.452), (0.152, -0.025, 1.450)]
    return front + dos
