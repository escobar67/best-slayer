"""Fantassin v22 : BOTTES REPRISES d'après planche_equipement.png (fantassin_refs_2026-11-26) et splash_art_final.png.
Retour de Juan David : bout « boîte » trop carré. Changements par rapport à v20 (`v20_pieces.bottes`) :
- empeigne : sections arrondies (super-ellipse n ≈ 2,6 au lieu de 4,4), bout ARRONDI en plan (quart d'ellipse sur les 22 derniers %),
  dessus FACETTÉ comme la planche (cou-de-pied en pente -> cassure -> coque du bout -> chanfrein avant), bout légèrement relevé ;
- tige : resserrée à la cheville (-6 mm), évasée vers le revers (+7 mm), plis conservés ;
- semelle : contour qui suit le pied (bout arrondi, plus de dalle rectangulaire), crampons plus profonds (1,2 cm) et plus larges,
  cambrure avant (+9 mm à la pointe) ; trépointe piquée conservée ;
- revers, sangles croisées, rivets, boucle du revers droit : étape 3 de v20 relancée sur la nouvelle botte (inchangés).
Les pièces sont construites sous les noms B20_* (attendus par l'étape 3 de v20) puis renommées B22_*.
    import v22_bottes as BO ; BO.botte(1, c) ; BO.semelle(c) ; BO.accessoires(c) ; BO.bas_poly(c) ; BO.renommer()   (c = 1 gauche, -1 droite)
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector, noise
from mathutils.bvhtree import BVHTree
import v22pc as K, v18_detail as DT, v20_pieces as PI

HP, BP = 'V20_HP', 'V20_BP'
def ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def _largeur(t):
    w = 0.090 + 0.026 * ss(0.05, 0.50, t) + 0.006 * ss(0.55, 0.80, t)
    bout = np.sqrt(np.clip(1 - ((t - 0.78) / 0.22) ** 2, 0.0, 1.0)) if np.ndim(t) else math.sqrt(max(0.0, 1 - ((t - 0.78) / 0.22) ** 2))
    return np.where(t > 0.78, w * (0.30 + 0.70 * bout), w) if np.ndim(t) else (w * (0.30 + 0.70 * bout) if t > 0.78 else w)
def _dessus(t):
    """Ligne du dessus FACETTÉE (planche) : tige -> cou-de-pied (pente) -> cassure 0,70 -> coque du bout -> chanfrein avant."""
    return float(np.interp(t, [0.0, 0.30, 0.68, 0.90, 1.0], [0.175, 0.160, 0.104, 0.076, 0.040]))
def _releve(t): return 0.009 * ss(0.80, 1.0, t)
def loft_pied(cote, nt=48, na=44, marge=0.0):
    H = np.array(PI.PIED[cote]['talon']); T = np.array(PI.PIED[cote]['pointe']); f = (T - H) / np.linalg.norm(T - H); n_ = np.array([-f[1], f[0]])
    L = np.linalg.norm(T - H) + 0.058; H = H - f * 0.030; V = []; F = []; Zs = PI.Z_SEMELLE
    ts = np.linspace(0, 1, nt); A = np.linspace(0, 2 * math.pi, na, endpoint=False)
    for t in ts:
        w = _largeur(t) + 2 * marge; top = _dessus(t) + marge; bas = Zs - 0.016 + _releve(t)
        sc = (1 - (np.clip((0.07 - t) / 0.07, 0, 1)) ** 3) ** 0.33
        c = H + f * (t * L); zc = (bas + top) / 2; hz = (top - bas) / 2
        for a in A:
            ca, sa = math.cos(a), math.sin(a)
            x = np.sign(ca) * abs(ca) ** 0.65 * w / 2 * max(sc, 0.02)
            z = np.sign(sa) * abs(sa) ** (0.30 if sa < 0 else 0.42) * hz * max(sc, 0.05)
            p = c + n_ * x * cote; V.append((p[0], p[1], zc + z))
    for i in range(nt - 1):
        for j in range(na): j2 = (j + 1) % na; F.append([i * na + j, i * na + j2, (i + 1) * na + j2, (i + 1) * na + j])
    V.append(tuple(np.mean(V[:na], 0))); F += [[len(V) - 1, (j + 1) % na, j] for j in range(na)]
    V.append(tuple(np.mean(V[(nt - 1) * na:(nt - 1) * na + na], 0))); b = (nt - 1) * na; F += [[len(V) - 1, b + j, b + (j + 1) % na] for j in range(na)]
    return np.array(V), F, (H, f, n_, L)
def tige(cote, na=48, ds=0.004, z0=0.405, z1=0.075, marge=0.0):
    t = PI.Tube(PI.JAMBE[cote], pas=0.005, median=False, b=PI.corps_complet()); t.rayons(64)
    s0 = float(np.interp(-z0, -t.C[:, 2], t.s)); s1 = float(np.interp(-z1, -t.C[:, 2], t.s))
    def off(s):
        z = np.interp(s, t.s, t.C[:, 2]); return 0.017 + marge - 0.006 * np.exp(-((z - 0.135) / 0.035) ** 2) + 0.007 * ss(0.29, 0.40, z)
    V, F, _ = t.grille(s0, s1, ds, na, lambda s, a: t.R(s, a) + off(s)); n = len(V); nr = n // na
    V = np.vstack([V, [V[:na].mean(0)], [V[-na:].mean(0)]]); F += [[n, (j + 1) % na, j] for j in range(na)]
    b = (nr - 1) * na; F += [[n + 1, b + j, b + (j + 1) % na] for j in range(na)]; return V, F, t
def contour_semelle(cote, H, f, n_, L, marge=0.008):
    ts = np.linspace(0, 1, 90); D = []; G = []
    for t in ts:
        w = _largeur(t); c = H + f * (t * L); D.append(c + n_ * (w / 2 + marge)); G.append(c - n_ * (w / 2 + marge))
    av = H + f * (L + marge * 0.8); ar = H - f * marge
    pts = np.array([ar] + D + [av] + G[::-1]); pts = pts[::-1] if PI._aire(pts) < 0 else pts
    return DT.reechantillonner(pts, 0.004)
def _nt(t): return t
def botte(cote):
    """Étape 1 : tige + empeigne réunies (union voxel), lissage LÉGER (les facettes du bout restent), plis, relief cuir moins écaillé."""
    E = PI.ETAT; K.coll(HP); K.coll(BP); c = 'G' if cote > 0 else 'D'
    Vt, Ft, t = tige(cote); Vp, Fp, (H, f, n_, L) = loft_pied(cote)
    K.remove('tmp_tige'); K.remove('tmp_pied'); K.mesh_obj('tmp_tige', Vt, Ft, 'M20_CUIR', HP); K.mesh_obj('tmp_pied', Vp, Fp, 'M20_CUIR', HP)
    nom = 'B20_BOTTE_%s_HP' % c; K.remove(nom); o = K.joindre(['tmp_tige', 'tmp_pied'], nom); o.name = nom
    m = o.modifiers.new('rm', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = 0.0025; K.appliquer_mods(o)
    m = o.modifiers.new('lis', 'SMOOTH'); m.factor = 0.5; m.iterations = 3; K.appliquer_mods(o)
    m = o.modifiers.new('rm', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = 0.0010; K.appliquer_mods(o)
    P = K.wco(o); Nv = K.normals(o); z = P[:, 2]
    nz = np.array([noise.noise(Vector(p) * 9) for p in P]); pli = 0.0010 * np.sin(z * 2 * math.pi / (0.030 + 0.01 * nz) + 4.0 * nz) * (0.5 + 0.5 * nz) * ss(0.16, 0.21, z) * (1 - ss(0.30, 0.34, z))
    # plis de flexion du cou-de-pied (cassures transversales de la planche)
    pl2 = -0.0012 * np.clip(np.array([noise.noise(Vector(p) * 30) for p in P]), 0, 1) * ss(0.10, 0.13, z) * (1 - ss(0.15, 0.17, z))
    H0, f0, n0, L0 = PI.ETAT.get('_tmp', (None,) * 4) if False else (H, f, n_, L)
    tt = ((P[:, :2] - H0) @ f0) / L0; couture = -0.0014 * np.exp(-((tt - 0.70) / 0.010) ** 2) * ss(0.045, 0.06, z) * (1 - ss(0.12, 0.14, z))
    K.set_wco(o, P + Nv * (pli + pl2 + couture)[:, None])
    DT.relief(o, lambda P_: PI._nrm(o, P_), cellule=0.030, prof=0.0005, larg=0.0011, bombe=0.00012, cellule2=0.010,
              prof2=0.00025, eclats=0.0, grain=0.00004, seed=21 + cote, distord=0.004)
    DT.reduire(o, 170000); PI._note('bottes', o); E['pied%d' % cote] = (H, f, n_, L); E['tige%d' % cote] = t
    return dict(botte=K.tris(o))
def semelle(cote):
    E = PI.ETAT; c = 'G' if cote > 0 else 'D'; H, f, n_, L = E['pied%d' % cote]; C = contour_semelle(cote, H, f, n_, L)
    Cc = PI._creneaux(DT.reechantillonner(C, 0.002), pas=0.030, prof=0.012, plein=0.60)
    V1, F1 = DT.prisme(Cc, 0.026, (), pas_bord=0, pas_int=0.006); V2, F2 = DT.prisme(DT.decaler(C, -0.003), 0.013, (), pas_bord=0.003, pas_int=0.008)
    V2[:, 2] += 0.025
    for V in (V1, V2):           # cambrure avant : la semelle remonte vers la pointe
        tt = np.clip(((V[:, :2] - H) @ f) / L, 0, 1); V[:, 2] += 0.009 * ss(0.80, 1.0, tt)
    K.remove('tmp_s1'); K.remove('tmp_s2'); K.mesh_obj('tmp_s1', V1, F1, 'M20_SEMELLE', HP, smooth=False); K.mesh_obj('tmp_s2', V2, F2, 'M20_SEMELLE', HP, smooth=False)
    nom = 'B20_SEMELLE_%s_HP' % c; K.remove(nom); o = K.joindre(['tmp_s1', 'tmp_s2'], nom); o.name = nom
    DT.biseau(o, 0.0018, 2, 30); DT.remailler(o, 0.0009)
    DT.relief(o, lambda P_: np.tile([0, 0, 1.0], (len(P_), 1)), cellule=0.012, prof=0.0003, larg=0.0008, bombe=0.0, eclats=0.0014, grain=0.0001, seed=5 + cote)
    DT.reduire(o, 80000); PI._note('bottes', o)
    Lw = DT.reechantillonner(DT.decaler(C, 0.0025), 0.002); tt = np.clip(((Lw - H) @ f) / L, 0, 1)
    Q = np.column_stack([Lw, np.full(len(Lw), PI.Z_SEMELLE + 0.0002) + 0.009 * ss(0.80, 1.0, tt)]); N = np.tile([0, 0, 1.0], (len(Q), 1))
    K.remove('B20_SEMELLE_%s_PIQ_HP' % c)
    pt = DT.semer('B20_SEMELLE_%s_PIQ_HP' % c, DT.point_couture(0.003, 0.001, 0.0007), DT.couture(np.vstack([Q, Q[:1]]), np.vstack([N, N[:1]]), 0.005), 'M19_FIL', HP)
    PI._note('bottes', pt); E['semelle%d' % cote] = C; return dict(semelle=K.tris(o))
def accessoires(cote): return PI.bottes(3, cote)
def bas_poly(cote):
    c = 'G' if cote > 0 else 'D'
    for n in ('B22_BOTTE_%s_HP', 'B22_SEMELLE_%s_HP', 'B22_BOTTE_%s_BP', 'B22_SEMELLE_%s_BP', 'B22_REVERS_%s_BP'):
        o = bpy.data.objects.get(n % c)
        if o: o.name = (n % c).replace('B22_', 'B20_')
    """Bas-poly : même construction (loft + tige) en basse résolution, ramené 0,8 mm sous le haut-poly ; semelle au nouveau contour."""
    E = PI.ETAT; c = 'G' if cote > 0 else 'D'; out = {}
    Vt, Ft, t = tige(cote, na=14, ds=0.05); Vp, Fp, _ = loft_pied(cote, nt=12, na=14)
    K.remove('tmp_tb'); K.remove('tmp_pb'); K.mesh_obj('tmp_tb', Vt, Ft, 'M20_CUIR', BP); K.mesh_obj('tmp_pb', Vp, Fp, 'M20_CUIR', BP)
    nom = 'B20_BOTTE_%s_BP' % c; K.remove(nom); o = K.joindre(['tmp_tb', 'tmp_pb'], nom); o.name = nom
    m = o.modifiers.new('rm', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = 0.009; K.appliquer_mods(o)
    m = o.modifiers.new('lis', 'SMOOTH'); m.factor = 0.4; m.iterations = 3; K.appliquer_mods(o); DT.reduire(o, 760)
    hp = bpy.data.objects['B20_BOTTE_%s_HP' % c]; Ph = K.wco(hp); bh = BVHTree.FromPolygons([tuple(p) for p in Ph], [tuple(p.vertices) for p in hp.data.polygons])
    P = K.wco(o); P2 = []
    for p in P:
        h = bh.find_nearest(Vector(p)); P2.append(np.array(h[0]) - np.array(h[1]) * 0.0008 if h[0] is not None else p)
    K.set_wco(o, np.array(P2)); PI._note('bottes', o, True); out['botte'] = K.tris(o)
    H, f, n_, L = E['pied%d' % cote]; C = E['semelle%d' % cote]; Cl = PI._creneaux(DT.reechantillonner(C, 0.0075), pas=0.030, prof=0.012, plein=0.60)
    V, F = DT.prisme(Cl, PI.Z_SEMELLE, (), pas_bord=0, pas_int=0.2)
    tt = np.clip(((V[:, :2] - H) @ f) / L, 0, 1); V[:, 2] += 0.009 * ss(0.80, 1.0, tt)
    K.remove('B20_SEMELLE_%s_BP' % c); s = K.mesh_obj('B20_SEMELLE_%s_BP' % c, V, F, 'M20_SEMELLE', BP, smooth=False); DT.reduire(s, 320); PI._note('bottes', s, True); out['semelle'] = K.tris(s)
    tb = E['tubeb%d' % cote]; sA, sB = E['revers%d' % cote]; r0 = 0.075
    Cr = np.array([(sA, -math.pi * r0 - 0.01), (sB, -math.pi * r0 - 0.01), (sB, math.pi * r0 + 0.01), (sA, math.pi * r0 + 0.01)])
    rv = PI.patron_tube('B20_REVERS_%s_BP' % c, tb, Cr if PI._aire(Cr) > 0 else Cr[::-1], 0.0075, 'M20_CUIR', lambda s, a: tb.R(s, a) + 0.0012, coll=BP, bas=True)
    DT.reduire(rv, 300); PI._note('bottes', rv, True); out['revers'] = K.tris(rv); return out
def renommer():
    out = []
    for o in list(bpy.data.objects):
        if o.name.startswith('B20_') and o.get('v22'): continue
    for l in ('hp', 'bp'):
        for n in PI.ETAT[l].get('bottes', []):
            o = bpy.data.objects.get(n)
            if o and n.startswith('B20_'): o.name = 'B22_' + n[4:]; out.append(o.name)
    for l in ('hp', 'bp'): PI.ETAT[l]['bottes'] = [n.replace('B20_', 'B22_', 1) for n in PI.ETAT[l].get('bottes', [])]
    return out

def tout():
    """Chaîne complète (haut-poly -> bas-poly) pour les deux bottes, noms finaux B22_*."""
    import json
    for o in list(bpy.data.objects):
        if o.name.startswith('B22_'): o.name = 'B20_' + o.name[4:]
    PI.ETAT['hp']['bottes'] = []; PI.ETAT['bp']['bottes'] = []; out = {}
    for c in (1, -1): out[c] = (botte(c), semelle(c), accessoires(c))
    for c in (1, -1): out[c] = out[c] + (bas_poly(c),)
    renommer(); json.dump({k: PI.ETAT[k]['bottes'] for k in ('hp', 'bp')}, open(K.S + r'\v22_bottes_etat.json', 'w')); return out
