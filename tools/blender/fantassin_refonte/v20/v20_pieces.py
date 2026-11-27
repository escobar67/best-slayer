"""Fantassin v20 : NOUVELLES PIÈCES décalquées sur la planche d'équipement (haut-poly illimité -> bas-poly cuit), une par une :
pantalon ample (poche plaquée sur la cuisse droite + sangle à boucle), bottes (semelle épaisse crénelée, bout carré, revers,
sangles croisées, boucle), jupe / ceinture (grande boucle décentrée, sangle verticale à boucle et embout, tassettes rivetées,
sous-couche déchirée à pointes turquoise), cape (drapé sur l'épaule gauche, bord déchiré relevé sur la planche, trous,
doublure bordeaux, fissure lumineuse), brassard clouté (avant-bras droit) + bandage (poignet gauche).
Repère : mètres, -y avant, +x gauche du personnage. Corps de référence : CORPS18 (athlétique, soudé à la tête).
Outils : `Tube` (enveloppe autour d'un axe, rayons lus sur le corps par lancer de rayons, décalage par zone), `patron_tube`
(prisme d'un patron plat (u = arc, v = abscisse) plaqué sur un tube), `Cone` (jupe), `Rideau` (cape), matières M20_*.
    import v20_pieces as PI ; PI.matieres() ; PI.pantalon(1..3) ; PI.bottes(...) ; ...
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector, noise
from mathutils.kdtree import KDTree
from mathutils.bvhtree import BVHTree
import v20pc as K, v18_detail as DT, v19_matieres as MA, v20_correctifs as CO

HP, BP = 'V20_HP', 'V20_BP'
ETAT = dict(hp={}, bp={})
def ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def _note(piece, o, bas=False): ETAT['bp' if bas else 'hp'].setdefault(piece, []); (ETAT['bp' if bas else 'hp'][piece].append(o.name) if o.name not in ETAT['bp' if bas else 'hp'][piece] else None); return o

# ------------------------------------------------------------------ matières
def matieres():
    MA.matiere_surface('M20_DRAP', (0.007, 0.008, 0.012, 1), (0.016, 0.018, 0.026, 1), (0.07, 0.075, 0.09, 1), (0.04, 0.045, 0.055, 1),
                       rough=(0.75, 0.9), teinte=(0.015, 0.05, 0.08, 1), pt=(0.52, 0.6))
    MA.matiere_surface('M20_CAPE', (0.004, 0.009, 0.013, 1), (0.008, 0.022, 0.030, 1), (0.05, 0.08, 0.10, 1), (0.010, 0.030, 0.038, 1),
                       rough=(0.7, 0.88), teinte=(0.01, 0.10, 0.12, 1), pt=(0.52, 0.6))
    MA.matiere_surface('M20_DOUBLURE', (0.05, 0.012, 0.018, 1), (0.10, 0.028, 0.038, 1), (0.18, 0.07, 0.08, 1), (0.08, 0.025, 0.03, 1),
                       rough=(0.75, 0.9), pt=(0.52, 0.6))
    MA.matiere_surface('M20_BANDAGE', (0.20, 0.19, 0.17, 1), (0.34, 0.33, 0.30, 1), (0.48, 0.47, 0.44, 1), (0.18, 0.17, 0.16, 1),
                       rough=(0.8, 0.95), pt=(0.51, 0.58))
    MA.matiere_surface('M20_SEMELLE', (0.015, 0.016, 0.020, 1), (0.03, 0.032, 0.04, 1), (0.16, 0.17, 0.19, 1), (0.05, 0.05, 0.06, 1),
                       rough=(0.6, 0.85), pt=(0.51, 0.56))
    MA.matiere_surface('M20_LAME', (0.004, 0.010, 0.020, 1), (0.010, 0.035, 0.060, 1), (0.16, 0.24, 0.29, 1), (0.012, 0.075, 0.095, 1),
                       rough=(0.30, 0.5), metal=0.6, teinte=(0.0, 0.10, 0.13, 1), pt=(0.51, 0.56))
    MA.matiere_surface('M20_POIGNEE', (0.010, 0.010, 0.012, 1), (0.03, 0.03, 0.035, 1), (0.12, 0.12, 0.13, 1), (0.04, 0.04, 0.05, 1),
                       rough=(0.5, 0.7), pt=(0.51, 0.57))
    # lueur projetée (`lum`) et doublure projetée (`doub`) sur les matières qui en ont besoin
    for nom, col in (('M20_CAPE', (0.0, 0.70, 0.62, 1)), ('M20_LAME', (0.0, 0.80, 0.72, 1)), ('M20_DRAP', (0.0, 0.7, 0.62, 1))):
        m = bpy.data.materials[nom]; nt = m.node_tree; L = nt.links; b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
        al = nt.nodes.new('ShaderNodeAttribute'); al.attribute_name = 'lum'; rl = nt.nodes.new('ShaderNodeMapRange'); rl.inputs[1].default_value = 0.1; rl.inputs[2].default_value = 0.8
        L.new(al.outputs['Fac'], rl.inputs[0]); ce = nt.nodes.new('ShaderNodeMix'); ce.data_type = 'RGBA'; ce.inputs[6].default_value = (0, 0, 0, 1); ce.inputs[7].default_value = col
        L.new(rl.outputs[0], ce.inputs[0]); L.new(ce.outputs[2], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = 3.0
        src = b.inputs['Base Color'].links[0].from_socket; ca = nt.nodes.new('ShaderNodeMix'); ca.data_type = 'RGBA'; L.new(src, ca.inputs[6])
        ca.inputs[7].default_value = (0.01, 0.30, 0.28, 1); L.new(rl.outputs[0], ca.inputs[0])
        last = ca
        if nom == 'M20_CAPE':
            # dégradé vers le turquoise sur les pointes du bord déchiré (`bas` = 1 au bord) et doublure bordeaux (`doub`)
            ab = nt.nodes.new('ShaderNodeAttribute'); ab.attribute_name = 'bas'; cb = nt.nodes.new('ShaderNodeMix'); cb.data_type = 'RGBA'
            L.new(last.outputs[2], cb.inputs[6]); cb.inputs[7].default_value = (0.008, 0.085, 0.10, 1); L.new(ab.outputs['Fac'], cb.inputs[0]); last = cb
            ad = nt.nodes.new('ShaderNodeAttribute'); ad.attribute_name = 'doub'; cd = nt.nodes.new('ShaderNodeMix'); cd.data_type = 'RGBA'
            L.new(last.outputs[2], cd.inputs[6]); cd.inputs[7].default_value = (0.034, 0.008, 0.012, 1); L.new(ad.outputs['Fac'], cd.inputs[0]); last = cd
        L.new(last.outputs[2], b.inputs['Base Color'])
    for nom in ('M20_CAPE', 'M20_DRAP', 'M20_DOUBLURE', 'M20_BANDAGE'):
        b = next(n for n in bpy.data.materials[nom].node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Specular IOR Level'].default_value = 0.2
        b.inputs['Sheen Weight'].default_value = 0.12
    return [m.name for m in bpy.data.materials if m.name.startswith('M20_')]

_CSB = {}
def corps_sans_bras():
    """BVH de CORPS18 sans les bras (|x| > 0,215 m au-dessus de 0,70 m) : les rayons des hanches ne doivent pas toucher les mains."""
    if 'b' not in _CSB:
        o = bpy.data.objects['CORPS18']; P = K.wco(o); F = []
        for p in o.data.polygons:
            v = list(p.vertices); q = P[v]
            if ((np.abs(q[:, 0]) > 0.215) & (q[:, 2] > 0.70)).any(): continue
            F.append(tuple(v))
        _CSB['b'] = BVHTree.FromPolygons([tuple(p) for p in P], F)
    return _CSB['b']
def corps_complet(): return CO.corps_bvh()

# ------------------------------------------------------------------ enveloppe autour d'un axe
class Tube:
    """Axe = polyligne 3D ; anneaux perpendiculaires ; R(s, a) = rayon du corps (lancer depuis l'axe vers l'extérieur) ; a = 0 : vers
    l'avant (-y) projeté, a croît vers +x pour une jambe gauche vue de face (même convention partout)."""
    def __init__(self, axe, pas=0.005, b=None, rmax=0.25, median=False):
        A = np.asarray(axe, 'f8'); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(A, axis=0), axis=1))]
        self.L = s[-1]; self.s = np.arange(0, self.L + 1e-9, pas); self.C = np.column_stack([np.interp(self.s, s, A[:, j]) for j in range(3)])
        T = np.gradient(self.C, axis=0); T /= np.linalg.norm(T, axis=1)[:, None]
        for _ in range(6): T = (np.roll(T, 1, 0) + 2 * T + np.roll(T, -1, 0)); T[0], T[-1] = T[1], T[-2]; T /= np.linalg.norm(T, axis=1)[:, None]
        av = np.array([0, -1.0, 0]); X = av - T * (T @ av)[:, None]; X /= np.linalg.norm(X, axis=1)[:, None]; Y = np.cross(T, X)
        self.T, self.X, self.Y = T, X, Y; self.b = b or corps_sans_bras(); self.rmax = rmax; self._R = None; self.median = median
    def dirs(self, i, a): return self.X[i] * np.cos(a)[:, None] + self.Y[i] * np.sin(a)[:, None] if np.ndim(a) else self.X[i] * math.cos(a) + self.Y[i] * math.sin(a)
    def rayons(self, na=96, lisse=3):
        A = np.linspace(-math.pi, math.pi, na, endpoint=False); R = np.full((len(self.s), na), np.nan)
        for i in range(len(self.s)):
            for j, a in enumerate(A):
                d = self.dirs(i, a); h = self.b.ray_cast(Vector(self.C[i]), Vector(d), self.rmax)      # depuis l'axe : 1re peau = la sienne
                if h[0] is not None: R[i, j] = h[3]
                if self.median and d[0] * self.C[i, 0] < 0:                       # jambe : pas au-delà du plan médian (bassin)
                    lim = (abs(self.C[i, 0]) + 0.004) / max(abs(d[0]), 0.05); R[i, j] = min(R[i, j], lim) if not np.isnan(R[i, j]) else (lim if lim < 0.15 else np.nan)
        for i in range(len(self.s)):
            r = R[i]; ok = ~np.isnan(r)
            R[i] = np.interp(np.arange(na), np.where(ok)[0], r[ok], period=na) if ok.sum() > 3 else np.nan
        for j in range(na):
            c = R[:, j]; ok = ~np.isnan(c); R[:, j] = np.interp(np.arange(len(c)), np.where(ok)[0], c[ok]) if ok.any() else 0.06
        R = np.minimum(R, np.nanmedian(R, axis=1)[:, None] * 1.8)                  # pas de pointe (rayon perdu)
        for _ in range(lisse): R = 0.25 * np.roll(R, 1, 1) + 0.5 * R + 0.25 * np.roll(R, -1, 1)
        self.A = A; self._R = R; return R
    def R(self, s, a):
        fi = np.clip(np.asarray(s) / (self.s[1] - self.s[0]), 0, len(self.s) - 1.001); i = fi.astype(int); t = fi - i
        na = len(self.A); fj = (np.asarray(a) + math.pi) / (2 * math.pi) * na; j = np.floor(fj).astype(int) % na; u = fj - np.floor(fj); j2 = (j + 1) % na
        R = self._R; return (R[i, j] * (1 - u) + R[i, j2] * u) * (1 - t) + (R[i + 1, j] * (1 - u) + R[i + 1, j2] * u) * t
    def point(self, s, a, r):
        s = np.asarray(s, 'f8'); a = np.asarray(a, 'f8'); fi = np.clip(s / (self.s[1] - self.s[0]), 0, len(self.s) - 1.001); i = fi.astype(int); t = (fi - i)[:, None]
        C = self.C[i] * (1 - t) + self.C[i + 1] * t; X = self.X[i] * (1 - t) + self.X[i + 1] * t; Y = self.Y[i] * (1 - t) + self.Y[i + 1] * t
        d = X * np.cos(a)[:, None] + Y * np.sin(a)[:, None]; d /= np.linalg.norm(d, axis=1)[:, None]; return C + d * np.asarray(r)[:, None], d
    def grille(self, s0, s1, ds, na, rfun, ferme_bas=False):
        """Surface (anneaux de s0 à s1) au rayon rfun(s, a) ; renvoie V, F (quads, anneaux fermés)."""
        S = np.arange(s0, s1 + 1e-9, ds); A = np.linspace(-math.pi, math.pi, na, endpoint=False); V = []; F = []
        SS, AA = np.meshgrid(S, A, indexing='ij'); P, d = self.point(SS.ravel(), AA.ravel(), rfun(SS.ravel(), AA.ravel()))
        for i in range(len(S) - 1):
            for j in range(na): j2 = (j + 1) % na; F.append([i * na + j, i * na + j2, (i + 1) * na + j2, (i + 1) * na + j])
        return P, F, (SS.ravel(), AA.ravel(), d)

def coque(nom, V, F, mat, ep, coll=HP, sub=0, interieur=True):
    o = K.mesh_obj(nom, V, F, mat, coll, smooth=True); K.coll(coll)
    if sub: m = o.modifiers.new('sub', 'SUBSURF'); m.levels = sub; m.render_levels = sub
    m = o.modifiers.new('ep', 'SOLIDIFY'); m.thickness = ep; m.offset = -1.0 if interieur else 1.0; m.use_even_offset = True; m.use_rim = True
    K.appliquer_mods(o); return o
def _attr(o, nom, f): CO._attr(o, nom, np.asarray(f, 'f8'))

# ------------------------------------------------------------------ PANTALON AMPLE
JAMBE = {1: [(0.090, -0.012, 1.02), (0.097, -0.005, 0.925), (0.122, 0.018, 0.494), (0.165, 0.058, 0.093)]}
JAMBE[-1] = [(-x, y, z) for x, y, z in JAMBE[1]]
def _jambe(cote):
    t = Tube(JAMBE[cote], pas=0.005, median=True); t.rayons(96); return t
def _ample(t, cote):
    """Décalage du pantalon : ajusté aux hanches, ample à la cuisse et au genou, BLOUSÉ au-dessus de la botte, rentré dedans."""
    zf = lambda s: t.C[np.clip((np.asarray(s) / 0.005).astype(int), 0, len(t.s) - 1), 2]
    def off(s, a):
        z = zf(s); dirx = (t.X[0, 0] * np.cos(a) + t.Y[0, 0] * np.sin(a)) * cote      # >0 : vers l'extérieur
        o = 0.010 + 0.026 * ss(0.95, 0.78, z) + 0.012 * ss(0.62, 0.45, z) + 0.010 * ss(0.50, 0.42, z) * (1 - ss(0.40, 0.36, z))
        o = o * (1 - ss(0.40, 0.345, z)) + 0.006 * ss(0.40, 0.345, z)                  # rentré dans la botte (revers à 0,40 m)
        inner = np.clip(-dirx, 0, 1) ** 0.7 * ss(0.50, 0.80, z); o = o * (1 - 0.85 * inner)       # entrejambe : moins de tissu
        return o
    return off
def _plis(P, d, S, A, t, cote, seed):
    """Plis du tissu : grands plis de tombé en diagonale, plis de compression sous le genou et au-dessus de la botte."""
    z = P[:, 2]; ph = seed * 1.7
    w1 = np.sin(5 * A + 9.0 * z * cote + ph); w2 = np.sin(8 * A - 14.0 * z + 2 * ph)
    gros = 0.55 * w1 + 0.35 * w2 + 0.25 * np.sin(3 * A + 22 * z) - 0.55 * (1 - np.abs(np.sin(4 * A + 6 * z * cote + 0.5 * ph))) ** 3   # plis + arêtes vives
    amp = 0.0065 + 0.006 * ss(0.85, 0.6, z)
    comp = np.sin(z * 2 * math.pi / 0.058 + 1.3 * np.sin(2 * A + ph) + 0.6 * np.sin(5 * A)) * 0.0060 * ss(0.58, 0.47, z) * (1 - ss(0.40, 0.37, z))
    genou = np.sin(z * 2 * math.pi / 0.045 + 2 * np.sin(2 * A)) * 0.0022 * np.exp(-((z - 0.50) / 0.05) ** 2)
    n = np.array([noise.noise(Vector(p) * 18.0 + Vector((seed, 0, 0))) for p in P]) * 0.0022
    return d * (amp * gros + comp + genou + n)[:, None]
def pantalon(etape):
    E = ETAT; K.coll(HP); K.coll(BP)
    if etape == 1:
        out = {}
        for cote in (1, -1):
            t = _jambe(cote); E['jambe%d' % cote] = t; off = _ample(t, cote); s0 = 0.0
            s1 = float(np.interp(-0.33, -t.C[:, 2], t.s))
            V, F, (S, A, d) = t.grille(s0, s1, 0.0025, 256, lambda s, a: t.R(s, a) + off(s, a))
            V = V + _plis(V, d, S, A, t, cote, 3 if cote > 0 else 7)
            nom = 'P20_JAMBE_%s_HP' % ('G' if cote > 0 else 'D'); K.remove(nom); o = coque(nom, V, F, 'M20_DRAP', 0.0032)
            DT.biseau(o, 0.0012, 2, 50); m = o.modifiers.new('rm', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = 0.0011; K.appliquer_mods(o)
            # coutures : côté extérieur et entrejambe (sillon + points), surpiqûre de l'ourlet de la poche plus tard
            lig = []
            for aa in (math.pi / 2 * cote, -math.pi / 2 * cote):
                Ss = np.arange(s0 + 0.02, s1 - 0.02, 0.002); Q, dq = t.point(Ss, np.full(len(Ss), aa), t.R(Ss, np.full(len(Ss), aa)) + off(Ss, np.full(len(Ss), aa)))
                lig.append(Q + _plis(Q, dq, Ss, np.full(len(Ss), aa), t, cote, 3 if cote > 0 else 7))
            kd = KDTree(sum(len(l) for l in lig)); k = 0
            for l in lig:
                for p in l: kd.insert(p, k); k += 1
            kd.balance(); C0 = t.C
            def nref(P):
                kk = KDTree(len(C0))
                for i, c in enumerate(C0): kk.insert(c, i)
                kk.balance(); out_ = []
                for p in P:
                    c = np.array(kk.find(Vector(p))[0]); v = p - c; out_.append(v / max(np.linalg.norm(v), 1e-9))
                return np.array(out_)
            DT.relief(o, nref, cellule=0.026, prof=0.00025, larg=0.0008, bombe=0.00005, cellule2=0.0, grain=0.00010, seed=11 + cote,
                      sillons=kd, sillon_prof=0.0007, sillon_larg=0.0014, distord=0.002)
            DT.reduire(o, 160000); _note('pantalon', o)
            pts = DT.semer(nom.replace('_HP', '_PIQ_HP'), DT.point_couture(0.0032, 0.0010, 0.0006),
                           sum([DT.couture(l + nref(l) * 0.0035, nref(l), 0.0055) for l in lig], []), 'M19_FIL', HP)
            if pts: _note('pantalon', pts)
            out[nom] = K.tris(o)
        return out
    if etape == 2:
        return poche()
    if etape == 3:
        out = {}
        for cote in (1, -1):
            t = E['jambe%d' % cote]; off = _ample(t, cote); s1 = float(np.interp(-0.33, -t.C[:, 2], t.s))
            V, F, (S, A, d) = t.grille(0.0, s1, s1 / 13, 22, lambda s, a: t.R(s, a) + off(s, a) - 0.0016)
            nom = 'P20_JAMBE_%s_BP' % ('G' if cote > 0 else 'D'); K.remove(nom); o = K.mesh_obj(nom, V, F, 'M20_DRAP', BP, smooth=True)
            _note('pantalon', o, True); out[nom] = K.tris(o)
        return out

# ------------------------------------------------------------------ patrons plats plaqués sur un tube
def patron_tube(nom, t, contour_sa, ep, mat, rfun, coll=HP, voxel=0.0009, cible=60000, bombe=0.0015, usure=0.0006, seed=1,
                trous=(), relief=True, piq=0.0045, bas=False):
    """Patron (s, w) où w = arc (m) autour de l'axe au rayon de référence ; plaqué : point(s, a = w / r, rfun(s, a) + h)."""
    C = np.asarray(contour_sa, 'f8')
    if bas:
        V, F = DT.prisme(C, ep, (), pas_bord=0.012, pas_int=0.03, bombe=bombe * 0.5)
    else:
        V, F = DT.prisme(C, ep, trous, pas_bord=0.0022, pas_int=0.0045, usure=usure, seed=seed, bombe=bombe)
    s = V[:, 0]; w = V[:, 1]; h = V[:, 2]; r0 = np.maximum(t.R(s, np.zeros(len(s))), 0.03); a = w / (r0 + 0.02)
    P, d = t.point(s, a, rfun(s, a) + h); o = DT.objet(nom, P, F, mat, coll)
    if bas:
        for p in o.data.polygons: p.use_smooth = True
        return o
    DT.biseau(o, 0.0022, 2, 35); DT.remailler(o, voxel)
    if relief:
        lig = None
        if piq:
            Lc = DT.decaler(C, piq); Lc = DT.reechantillonner(Lc, 0.002); Lc = np.vstack([Lc, Lc[:1]]); s2, w2 = Lc[:, 0], Lc[:, 1]
            r2 = np.maximum(t.R(s2, np.zeros(len(s2))), 0.03); a2 = w2 / (r2 + 0.02); Q, dq = t.point(s2, a2, rfun(s2, a2) + ep + bombe * 0.4)
            lig = Q
        kd = KDTree(len(lig)) if lig is not None else None
        if kd:
            for i, p in enumerate(lig): kd.insert(p, i)
            kd.balance()
        Cax = t.C
        def nref(P):
            kk = KDTree(len(Cax))
            for i, c in enumerate(Cax): kk.insert(c, i)
            kk.balance(); out = []
            for p in P:
                c = np.array(kk.find(Vector(p))[0]); v = p - c; v = v - t.T[kk.find(Vector(p))[1]] * (v @ t.T[kk.find(Vector(p))[1]]); out.append(v / max(np.linalg.norm(v), 1e-9))
            return np.array(out)
        DT.relief(o, nref, cellule=0.022, prof=0.0007, larg=0.0009, bombe=0.00012, cellule2=0.008, prof2=0.00035, eclats=0.0007,
                  grain=0.00004, seed=seed, sillons=kd, sillon_prof=0.0009, sillon_larg=0.0016, distord=0.0022)
        if lig is not None and len(lig) > 3:
            N = nref(lig); pt = DT.semer(nom.replace('_HP', '_PIQ_HP'), DT.point_couture(), DT.couture(lig + N * 0.0003, N, 0.0045), 'M19_FIL', coll)
            o['piq'] = pt.name if pt else ''
        # liseré clair sur le bord du dessus
        Cb = DT.reechantillonner(C, 0.001); sb, wb = Cb[:, 0], Cb[:, 1]; rb = np.maximum(t.R(sb, np.zeros(len(sb))), 0.03); ab = wb / (rb + 0.02)
        Qb, _ = t.point(sb, ab, rfun(sb, ab) + ep); kb = KDTree(len(Qb))
        for i, p in enumerate(Qb): kb.insert(p, i)
        kb.balance(); Pp = K.wco(o); dd = np.array([kb.find(Vector(p))[2] for p in Pp]); _attr(o, 'bord', np.clip(1 - dd / 0.0035, 0, 1) ** 0.7)
    DT.reduire(o, cible); return o
def rivets_tube(nom, t, poses_sw, rfun, r=0.0034, coll=HP):
    poses = []
    for s, w in poses_sw:
        r0 = max(float(t.R(np.array([s]), np.array([0.0]))[0]), 0.03); a = w / (r0 + 0.02)
        P, d = t.point(np.array([s]), np.array([a]), rfun(np.array([s]), np.array([a]))); poses.append((P[0] - d[0] * 0.0004, d[0], t.T[int(s / 0.005)]))
    return DT.semer(nom, DT.dome(r, r * 0.7, 16, 6, collerette=0.0012), poses, 'M19_LAITON', coll)

def _planche_sw(pts, ref_px, ref_s, echelle, sens=1):
    """Pixels de la planche -> (s, w) : s le long de l'axe (vers le bas de l'image), w = arc (vers la droite de l'image * sens)."""
    p = np.asarray(pts, 'f8'); return np.column_stack([ref_s + (p[:, 1] - ref_px[1]) * echelle, (p[:, 0] - ref_px[0]) * echelle * sens])

POCHE = dict(rabat=[(1291, 458), (1352, 470), (1348, 500), (1316, 537), (1286, 500)],
             sac=[(1280, 505), (1338, 520), (1335, 622), (1276, 615)],
             patte=[(1333, 436), (1360, 440), (1356, 475), (1331, 472)],
             rivets=[(1343, 450), (1300, 470), (1340, 480), (1290, 600), (1325, 606)])
def poche():
    """Poche plaquée sur la CUISSE DROITE (côté extérieur-avant), décalquée de la planche (échelle 2 mm/px), sac + rabat + patte,
    rivets, sangle autour de la cuisse avec boucle de laiton."""
    t = ETAT['jambe-1']; off = _ample(t, -1); E = 0.0020
    base = lambda s, a: t.R(s, a) + off(s, a) + 0.0035
    ref = (1315, 436); s_ref = float(np.interp(-0.93, -t.C[:, 2], t.s)); out = {}
    rot = 0.85                                   # w = 0 : face avant-extérieure de la cuisse droite (rotation autour de la jambe)
    def plaque(nom, px, ep, couche):
        C = _planche_sw(px, ref, s_ref, E, sens=-1); C[:, 1] += rot * 0.11
        rf = lambda s, a: base(s, a) + couche * 0.0045
        o = patron_tube('P20_POCHE_%s_HP' % nom, t, C[::-1] if _aire(C) < 0 else C, ep, 'M20_CUIR', rf, seed=len(nom) * 5)
        _note('pantalon', o); 
        if o.get('piq'): _note('pantalon', bpy.data.objects[o['piq']])
        b = patron_tube('P20_POCHE_%s_BP' % nom, t, C[::-1] if _aire(C) < 0 else C, ep, 'M20_CUIR', rf, coll=BP, bas=True); _note('pantalon', b, True)
        return o
    for nom, ep, c in (('sac', 0.006, 0), ('patte', 0.005, 0), ('rabat', 0.007, 1)): out[nom] = K.tris(plaque(nom, POCHE[nom], ep, c))
    R = _planche_sw(POCHE['rivets'], ref, s_ref, E, sens=-1); R[:, 1] += rot * 0.11
    rv = rivets_tube('P20_POCHE_RIVETS_HP', t, R, lambda s, a: base(s, a) + 0.0045 + 0.007); _note('pantalon', rv)
    # sangle de cuisse (anneau complet) + boucle à l'avant-extérieur
    s_c = s_ref + (528 - 436) * E; L = 2 * math.pi * 0.10
    Cs = np.array([(s_c - 0.016, -L / 2), (s_c + 0.016, -L / 2), (s_c + 0.016, L / 2), (s_c - 0.016, L / 2)])
    rs = lambda s, a: base(s, a) + 0.0045 + 0.010
    o = patron_tube('P20_SANGLE_CUISSE_HP', t, Cs, 0.0045, 'M20_CUIR', rs, bombe=0.0004, seed=13); _note('pantalon', o)
    if o.get('piq'): _note('pantalon', bpy.data.objects[o['piq']])
    _note('pantalon', patron_tube('P20_SANGLE_CUISSE_BP', t, Cs, 0.0045, 'M20_CUIR', rs, coll=BP, bas=True), True)
    r0b = max(float(t.R(np.array([s_c]), np.array([0.0]))[0]), 0.03); a_b = ((1352 - ref[0]) * E * -1 + rot * 0.11) / (r0b + 0.02); Pb, db = t.point(np.array([s_c]), np.array([a_b]), rs(np.array([s_c]), np.array([a_b])) + 0.0055)
    bo = DT.boucle_hp('P20_BOUCLE_CUISSE_HP', Pb[0], db[0], t.T[int(s_c / 0.005)], 0.040, 0.046, 0.0075, 0.006, 'M19_LAITON', coll=HP)
    _note('pantalon', bo); _note('pantalon', bpy.data.objects[bo.name + '_ard']); ETAT['boucle_cuisse'] = (Pb[0], db[0], t.T[int(s_c / 0.005)])
    return out
def _aire(C): C = np.asarray(C); return 0.5 * np.sum(C[:, 0] * np.roll(C[:, 1], -1) - np.roll(C[:, 0], -1) * C[:, 1])

# ------------------------------------------------------------------ BOTTES
PIED = {1: dict(talon=(0.186, 0.108), pointe=(0.236, -0.158))}
PIED[-1] = dict(talon=(-0.186, 0.108), pointe=(-0.236, -0.158))
Z_SEMELLE = 0.038
def _loft_pied(cote, nt=40, na=40, marge=0.0):
    """Empeigne : sections en super-ellipse (n = 4 : carrée) du talon à la pointe ; bout CARRÉ massif (planche)."""
    H = np.array(PIED[cote]['talon']); T = np.array(PIED[cote]['pointe']); f = (T - H) / np.linalg.norm(T - H); n_ = np.array([-f[1], f[0]])
    L = np.linalg.norm(T - H) + 0.058; H = H - f * 0.030; V = []; F = []
    ts = np.linspace(0, 1, nt); A = np.linspace(0, 2 * math.pi, na, endpoint=False)
    for t in ts:
        w = 0.094 + 0.024 * ss(0.05, 0.55, t) + 0.008 * ss(0.6, 0.85, t); w += 2 * marge
        top = 0.175 - 0.075 * ss(0.30, 0.68, t) - 0.012 * ss(0.85, 1.0, t) + marge
        sc = (1 - (np.clip((t - 0.90) / 0.10, 0, 1)) ** 4) ** 0.25 * (1 - (np.clip((0.07 - t) / 0.07, 0, 1)) ** 3) ** 0.33
        c = H + f * (t * L); zc = (Z_SEMELLE - 0.016 + top) / 2; hz = (top - Z_SEMELLE + 0.016) / 2
        for a in A:
            ca, sa = math.cos(a), math.sin(a); x = np.sign(ca) * abs(ca) ** 0.4 * w / 2 * max(sc, 0.02); z = np.sign(sa) * abs(sa) ** (0.25 if sa < 0 else 0.5) * hz * max(sc, 0.05)
            p = c + n_ * x * cote; V.append((p[0], p[1], zc + z))
    for i in range(nt - 1):
        for j in range(na): j2 = (j + 1) % na; F.append([i * na + j, i * na + j2, (i + 1) * na + j2, (i + 1) * na + j])
    V.append(tuple(np.mean(V[:na], 0))); F += [[len(V) - 1, (j + 1) % na, j] for j in range(na)]
    V.append(tuple(np.mean(V[(nt - 1) * na:(nt - 1) * na + na], 0))); b = (nt - 1) * na; F += [[len(V) - 1, b + j, b + (j + 1) % na] for j in range(na)]
    return np.array(V), F, (H, f, n_, L)
def _tige(cote, na=48, ds=0.004, z0=0.405, z1=0.075, marge=0.0):
    t = Tube(JAMBE[cote], pas=0.005, median=False, b=corps_complet()); t.rayons(64)
    s0 = float(np.interp(-z0, -t.C[:, 2], t.s)); s1 = float(np.interp(-z1, -t.C[:, 2], t.s))
    V, F, _ = t.grille(s0, s1, ds, na, lambda s, a: t.R(s, a) + 0.017 + marge); n = len(V); nr = n // na
    V = np.vstack([V, [V[:na].mean(0)], [V[-na:].mean(0)]]); F += [[n, (j + 1) % na, j] for j in range(na)]
    b = (nr - 1) * na; F += [[n + 1, b + j, b + (j + 1) % na] for j in range(na)]; return V, F, t
def _semelle_contour(cote, H, f, n_, L, marge=0.007):
    ts = np.linspace(0, 1, 60); D = []; G = []
    for t in ts:
        w = 0.094 + 0.024 * ss(0.05, 0.55, t) + 0.008 * ss(0.6, 0.85, t); c = H + f * (t * L); D.append(c + n_ * (w / 2 + marge)); G.append(c - n_ * (w / 2 + marge))
    av = H + f * (L + marge * 0.6); ar = H - f * marge
    out = [ar] + D + [av + n_ * 0.035, av - n_ * 0.035] + G[::-1]
    pts = np.array(out); pts = pts[::-1] if _aire(pts) < 0 else pts
    return DT.reechantillonner(pts, 0.004)
def _creneaux(C, pas=0.024, prof=0.0085, plein=0.56):
    """Contour crénelé : alternance plein / entaille vers l'intérieur le long du périmètre (semelle crantée de la planche)."""
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([C, C[:1]]), axis=0), axis=1))]; n = len(C); out = []
    aire = _aire(C); sg = 1 if aire > 0 else -1
    for i in range(n):
        a, b = C[i - 1], C[(i + 1) % n]; t = (b - a) / max(np.linalg.norm(b - a), 1e-9); nin = sg * np.array([-t[1], t[0]])
        ph = (s[i] / pas) % 1.0; out.append(C[i] + nin * (prof if ph > plein else 0.0))
    return np.array(out)
def bottes(etape, cote):
    E = ETAT; K.coll(HP); K.coll(BP); c = 'G' if cote > 0 else 'D'
    if etape == 1:            # tige + empeigne réunies (union voxel), lissées, relief cuir
        Vt, Ft, t = _tige(cote); Vp, Fp, (H, f, n_, L) = _loft_pied(cote)
        K.remove('tmp_tige'); K.remove('tmp_pied'); a = K.mesh_obj('tmp_tige', Vt, Ft, 'M20_CUIR', HP); b = K.mesh_obj('tmp_pied', Vp, Fp, 'M20_CUIR', HP)
        nom = 'B20_BOTTE_%s_HP' % c; K.remove(nom); o = K.joindre(['tmp_tige', 'tmp_pied'], nom); o.name = nom
        m = o.modifiers.new('rm', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = 0.0025; K.appliquer_mods(o)
        m = o.modifiers.new('lis', 'SMOOTH'); m.factor = 0.6; m.iterations = 8; K.appliquer_mods(o)
        m = o.modifiers.new('rm', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = 0.0010; K.appliquer_mods(o)
        # plis de la tige (cuir souple froissé au-dessus de la cheville), facettes du bout (planche : cuir craquelé en plaques)
        P = K.wco(o); Nv = K.normals(o); z = P[:, 2]
        nz = np.array([noise.noise(Vector(p) * 9) for p in P]); pli = 0.0009 * np.sin(z * 2 * math.pi / (0.034 + 0.01 * nz) + 4.0 * nz) * (0.5 + 0.5 * nz) * ss(0.16, 0.22, z) * (1 - ss(0.30, 0.34, z))
        K.set_wco(o, P + Nv * pli[:, None])
        DT.relief(o, lambda P_: _nrm(o, P_), cellule=0.022, prof=0.0006, larg=0.0010, bombe=0.00018, cellule2=0.007,
                  prof2=0.0004, eclats=0.0, grain=0.00005, seed=21 + cote, distord=0.003)
        DT.reduire(o, 170000); _note('bottes', o); E['pied%d' % cote] = (H, f, n_, L); E['tige%d' % cote] = t
        return dict(botte=K.tris(o))
    if etape == 2:            # semelle : dalle basse crénelée + trépointe ; couture de trépointe
        H, f, n_, L = E['pied%d' % cote]; C = _semelle_contour(cote, H, f, n_, L); Cc = _creneaux(DT.reechantillonner(C, 0.002))
        V1, F1 = DT.prisme(Cc, 0.026, (), pas_bord=0, pas_int=0.006); V2, F2 = DT.prisme(DT.decaler(C, -0.003), 0.013, (), pas_bord=0.003, pas_int=0.008)
        V2[:, 2] += 0.025; K.remove('tmp_s1'); K.remove('tmp_s2')
        K.mesh_obj('tmp_s1', V1, F1, 'M20_SEMELLE', HP, smooth=False); K.mesh_obj('tmp_s2', V2, F2, 'M20_SEMELLE', HP, smooth=False)
        nom = 'B20_SEMELLE_%s_HP' % c; K.remove(nom); o = K.joindre(['tmp_s1', 'tmp_s2'], nom); o.name = nom
        DT.biseau(o, 0.0015, 2, 30); DT.remailler(o, 0.0009)
        DT.relief(o, lambda P_: np.tile([0, 0, 1.0], (len(P_), 1)), cellule=0.012, prof=0.0003, larg=0.0008, bombe=0.0, eclats=0.0012, grain=0.0001, seed=5 + cote)
        DT.reduire(o, 70000); _note('bottes', o)
        # couture de trépointe sur le dessus du rebord
        Lw = DT.reechantillonner(DT.decaler(C, 0.0025), 0.002); Q = np.column_stack([Lw, np.full(len(Lw), Z_SEMELLE + 0.0002)]); N = np.tile([0, 0, 1.0], (len(Q), 1))
        pt = DT.semer('B20_SEMELLE_%s_PIQ_HP' % c, DT.point_couture(0.003, 0.001, 0.0007), DT.couture(np.vstack([Q, Q[:1]]), np.vstack([N, N[:1]]), 0.005), 'M19_FIL', HP)
        _note('bottes', pt); E['semelle%d' % cote] = C; return dict(semelle=K.tris(o))
    if etape == 3:            # revers, sangles croisées, sangle de cou-de-pied, boucle (botte droite : sur le revers, comme la planche)
        out = {}; bo = bpy.data.objects['B20_BOTTE_%s_HP' % c]; Pb = K.wco(bo)
        bb = BVHTree.FromPolygons([tuple(p) for p in Pb], [tuple(p.vertices) for p in bo.data.polygons])
        t = Tube(JAMBE[cote], pas=0.005, b=bb, rmax=0.25); t.rayons(96, lisse=2); E['tubeb%d' % cote] = t
        sz = lambda z: float(np.interp(-z, -t.C[:, 2], t.s)); r0 = 0.075
        # revers : bande de 7 cm, plus épaisse, bord roulé
        sA, sB = sz(0.412), sz(0.340); Cr = np.array([(sA, -math.pi * r0 - 0.01), (sB, -math.pi * r0 - 0.01), (sB, math.pi * r0 + 0.01), (sA, math.pi * r0 + 0.01)])
        rf = lambda s, a: t.R(s, a) + 0.0012
        o = patron_tube('B20_REVERS_%s_HP' % c, t, Cr if _aire(Cr) > 0 else Cr[::-1], 0.0075, 'M20_CUIR', rf, bombe=0.002, seed=31 + cote); _note('bottes', o)
        if o.get('piq'): _note('bottes', bpy.data.objects[o['piq']])
        out['revers'] = K.tris(o); E['revers%d' % cote] = (sA, sB)
        # deux sangles croisées (anneaux inclinés) + une sangle de cou-de-pied
        def anneau(nom, zc, k, larg, ph=0.0):
            sc = sz(zc); w = np.linspace(-math.pi * r0 - 0.012, math.pi * r0 + 0.012, 140)
            hi = sc + k * np.sin(w / r0 + ph) - larg / 2; lo = sc + k * np.sin(w / r0 + ph) + larg / 2
            Cn = np.vstack([np.column_stack([hi, w]), np.column_stack([lo[::-1], w[::-1]])]); Cn = Cn if _aire(Cn) > 0 else Cn[::-1]
            rr = lambda s, a: t.R(s, a) + 0.0010
            o = patron_tube(nom % c, t, Cn, 0.0045, 'M20_CUIR', rr, bombe=0.0006, seed=len(nom) + cote); _note('bottes', o)
            if o.get('piq'): _note('bottes', bpy.data.objects[o['piq']])
            return o
        out['sangle1'] = K.tris(anneau('B20_SANGLE1_%s_HP', 0.265, 0.030, 0.030, 0.0))
        out['sangle2'] = K.tris(anneau('B20_SANGLE2_%s_HP', 0.205, -0.030, 0.030, 0.0))
        if cote < 0:
            sm = (sA + sB) / 2; a_b = 0.55; Pq, dq = t.point(np.array([sm]), np.array([a_b]), t.R(np.array([sm]), np.array([a_b])) + 0.0012 + 0.0075 + 0.0028)
            K.remove('B20_BOUCLE_%s_HP' % c); bq = DT.boucle_hp('B20_BOUCLE_%s_HP' % c, Pq[0], dq[0], t.T[int(sm / 0.005)], 0.052, 0.058, 0.009, 0.006, 'M19_LAITON', coll=HP)
            _note('bottes', bq); _note('bottes', bpy.data.objects[bq.name + '_ard'])
            Cs = np.array([(sm - 0.013, a_b * r0 - 0.06), (sm + 0.013, a_b * r0 - 0.06), (sm + 0.013, a_b * r0 + 0.035), (sm - 0.013, a_b * r0 + 0.035)])
            o = patron_tube('B20_PATTE_%s_HP' % c, t, Cs, 0.004, 'M20_CUIR', lambda s, a: t.R(s, a) + 0.0012 + 0.0075, bombe=0.0004, seed=9); _note('bottes', o)
        # rivets sur les sangles (à la croisée avant et sur les côtés)
        poses = [(sz(0.235), 0.0), (sz(0.235), math.pi * r0), (sz(0.265 + 0.0), -0.5 * math.pi * r0), (sz(0.205), 0.5 * math.pi * r0)]
        rv = rivets_tube('B20_RIVETS_%s_HP' % c, t, poses, lambda s, a: t.R(s, a) + 0.0010 + 0.0045 + 0.0008, r=0.0030); _note('bottes', rv)
        return out
    if etape == 4:            # bas-polys
        out = {}; Vt, Ft, t = _tige(cote, na=14, ds=0.05); Vp, Fp, _ = _loft_pied(cote, nt=9, na=12)
        K.remove('tmp_tb'); K.remove('tmp_pb'); K.mesh_obj('tmp_tb', Vt, Ft, 'M20_CUIR', BP); K.mesh_obj('tmp_pb', Vp, Fp, 'M20_CUIR', BP)
        nom = 'B20_BOTTE_%s_BP' % c; K.remove(nom); o = K.joindre(['tmp_tb', 'tmp_pb'], nom); o.name = nom
        m = o.modifiers.new('rm', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = 0.010; K.appliquer_mods(o)
        m = o.modifiers.new('lis', 'SMOOTH'); m.factor = 0.5; m.iterations = 4; K.appliquer_mods(o); DT.reduire(o, 620)
        # ramener le bas-poly 1 mm sous la surface haut-poly (cage de cuisson propre)
        hp = bpy.data.objects['B20_BOTTE_%s_HP' % c]; Ph = K.wco(hp); bh = BVHTree.FromPolygons([tuple(p) for p in Ph], [tuple(p.vertices) for p in hp.data.polygons])
        P = K.wco(o); P2 = []
        for p in P:
            h = bh.find_nearest(Vector(p)); P2.append(np.array(h[0]) - np.array(h[1]) * 0.0008 if h[0] is not None else p)
        K.set_wco(o, np.array(P2)); _note('bottes', o, True); out['botte'] = K.tris(o)
        C = E['semelle%d' % cote]; Cl = DT.reechantillonner(C, 0.03); V, F = DT.prisme(Cl, Z_SEMELLE, (), pas_bord=0, pas_int=0.08)
        K.remove('B20_SEMELLE_%s_BP' % c); s = K.mesh_obj('B20_SEMELLE_%s_BP' % c, V, F, 'M20_SEMELLE', BP, smooth=False); _note('bottes', s, True); out['semelle'] = K.tris(s)
        tb = E['tubeb%d' % cote]; sA, sB = E['revers%d' % cote]; r0 = 0.075
        Cr = np.array([(sA, -math.pi * r0 - 0.01), (sB, -math.pi * r0 - 0.01), (sB, math.pi * r0 + 0.01), (sA, math.pi * r0 + 0.01)])
        rv = patron_tube('B20_REVERS_%s_BP' % c, tb, Cr if _aire(Cr) > 0 else Cr[::-1], 0.0075, 'M20_CUIR', lambda s, a: tb.R(s, a) + 0.0012, coll=BP, bas=True)
        _note('bottes', rv, True); out['revers'] = K.tris(rv)
        return out
def _nrm(o, P):
    """Normales lissées du maillage o aux points P (plus proche sommet)."""
    Q = K.wco(o); N = K.normals(o); kd = KDTree(len(Q))
    for i, q in enumerate(Q): kd.insert(q, i)
    kd.balance(); return np.array([N[kd.find(Vector(p))[1]] for p in P])

# ------------------------------------------------------------------ JUPE / CEINTURE (cône autour des hanches, décalque de face)
JUPE = dict(E=0.0018, Ev=0.0015, xc=971.0, W=101.0, ytop=437.0, ztop=1.045, centre=(0.0, -0.005),
            boucle=dict(c=(942, 468), w=0.120, h=0.095), boucle2=dict(c=(922, 625), w=0.075, h=0.070),
            sangle=[(905, 482), (945, 482), (945, 792), (905, 792)], embout=[(905, 790), (945, 790), (925, 808)],
            rang1=[[(868, 476), (918, 476), (915, 540), (890, 556), (866, 536)], [(915, 476), (968, 476), (966, 545), (940, 560), (915, 542)],
                   [(965, 476), (1018, 476), (1020, 542), (992, 556), (966, 544)], [(1016, 476), (1072, 476), (1074, 540), (1048, 552), (1018, 540)]],
            rang2=[[(862, 530), (905, 535), (902, 610), (880, 640), (858, 600)], [(1020, 530), (1070, 528), (1078, 600), (1062, 625), (1028, 600)]],
            grandes=[[(990, 486), (1028, 484), (1063, 528), (1070, 606), (1052, 608), (1031, 562), (990, 528)],
                     [(964, 552), (990, 534), (1006, 578), (988, 634), (970, 623)]],
            rivets=[(1003, 500), (1050, 540), (1058, 590), (980, 560), (990, 610), (892, 490), (942, 490), (992, 490), (1044, 490)])
class Cone:
    """Surface de la jupe : (px, py) de la planche -> angle (linéaire : la demi-largeur de face couvre ±90°) et hauteur ; rayon =
    enveloppe extérieure (pantalon, gilet, ceinture) + jeu, jamais décroissante vers le bas (le tissu tombe, il ne rentre pas)."""
    def __init__(self, objets, jeu=0.008, evase=0.10):
        J = JUPE; self.J = J; V, F, o_ = [], [], 0
        for n in objets:
            ob = bpy.data.objects[n]; P = K.wco(ob); V += list(map(tuple, P)); F += [tuple(i + o_ for i in p.vertices) for p in ob.data.polygons]; o_ += len(P)
        b = BVHTree.FromPolygons(V, F); self.A = np.linspace(-math.pi, math.pi, 180, endpoint=False); self.Z = np.arange(0.55, 1.08, 0.005)
        cx, cy = J['centre']; R = np.zeros((len(self.Z), len(self.A)))
        for i, z in enumerate(self.Z):
            for j, a in enumerate(self.A):
                d = Vector((math.sin(a), -math.cos(a), 0)); o = Vector((cx, cy, z)) + d * 0.45; h = b.ray_cast(o, -d, 0.45)
                R[i, j] = 0.45 - h[3] if h[0] is not None else np.nan
        for i in range(len(self.Z)):
            r = R[i]; ok = ~np.isnan(r); R[i] = np.interp(np.arange(len(r)), np.where(ok)[0], r[ok], period=len(r)) if ok.sum() > 3 else 0.15
        R = R + jeu; zb = J['ztop'] - 0.075
        for i in range(len(self.Z) - 2, -1, -1):                   # vers le bas : jamais plus étroit + évasement
            if self.Z[i] < zb: R[i] = np.maximum(R[i], R[i + 1] + evase * 0.005)
        for _ in range(6): R = 0.25 * np.roll(R, 1, 1) + 0.5 * R + 0.25 * np.roll(R, -1, 1)
        for _ in range(4): R[1:-1] = 0.25 * R[:-2] + 0.5 * R[1:-1] + 0.25 * R[2:]
        self.R = R
    def rayon(self, a, z):
        fi = np.clip((np.asarray(z) - self.Z[0]) / 0.005, 0, len(self.Z) - 1.001); i = fi.astype(int); t = fi - i
        fj = (np.asarray(a) + math.pi) / (2 * math.pi) * len(self.A); j = np.floor(fj).astype(int) % len(self.A); u = fj - np.floor(fj); j2 = (j + 1) % len(self.A)
        R = self.R; return (R[i, j] * (1 - u) + R[i, j2] * u) * (1 - t) + (R[i + 1, j] * (1 - u) + R[i + 1, j2] * u) * t
    def uvh(self, px, py, h, dos=False, arc=True):
        """arc=True : longueur d'arc vraie (pièces rigides : plaques, sangle, boucles) ; arc=False : la demi-largeur de face couvre ±90°
        (sous-couche déchirée et ceinture, qui font le tour)."""
        J = self.J; z = J['ztop'] - (np.asarray(py) - J['ytop']) * J['Ev']
        if arc: a = (np.asarray(px) - J['xc']) * J['E'] / np.maximum(self.rayon(np.zeros_like(z), z), 0.08)
        else: a = (np.asarray(px) - J['xc']) / J['W'] * (math.pi / 2)
        if dos: a = math.pi - a
        a = np.angle(np.exp(1j * a)); r = self.rayon(a, z) + h; cx, cy = J['centre']
        return np.column_stack([cx + np.sin(a) * r, cy - np.cos(a) * r, z])
def plaque_cone(nom, cone, px_poly, ep, couche, mat, dos=False, coll=HP, bas=False, seed=1, trous_px=(), cible=60000, relief=True, attrs=None, arc=True, pas_bp=0.008):
    """Patron en PIXELS de la planche -> prisme -> plaqué sur le cône (couche = 5 mm par rang)."""
    E = cone.J['E']; C = np.asarray(px_poly, 'f8') * E; C = C if _aire(C) > 0 else C[::-1]
    T = [np.asarray(t, 'f8') * E for t in trous_px]; T = [t if _aire(t) < 0 else t[::-1] for t in T]
    if bas: V, F = DT.prisme(C, ep, (), pas_bord=pas_bp, pas_int=0.06)
    else: V, F = DT.prisme(C, ep, T, pas_bord=0.0022, pas_int=0.0045, usure=0.0006, seed=seed, bombe=0.0012 if ep > 0.004 else 0.0)
    P = cone.uvh(V[:, 0] / E, V[:, 1] / E, V[:, 2] + couche * 0.005, dos, arc); o = DT.objet(nom, P, F, mat, coll)
    if bas:
        for p in o.data.polygons: p.use_smooth = True
        return o
    DT.biseau(o, 0.0018, 2, 35); DT.remailler(o, 0.0009)
    nr = lambda Q: _radial(Q, cone.J['centre'])
    if relief:
        kd = None
        if ep > 0.004:
            Lc = DT.reechantillonner(DT.decaler(C, 0.0045), 0.002); Q = cone.uvh(Lc[:, 0] / E, Lc[:, 1] / E, np.full(len(Lc), ep + couche * 0.005), dos, arc)
            kd = KDTree(len(Q))
            for i, q in enumerate(Q): kd.insert(q, i)
            kd.balance()
        DT.relief(o, nr, cellule=0.022, prof=0.0007, larg=0.0009, bombe=0.00012, cellule2=0.008, prof2=0.00035, eclats=0.0007, grain=0.00004,
                  seed=seed, sillons=kd, sillon_prof=0.0009, sillon_larg=0.0016, distord=0.0022)
        if ep > 0.004:
            N = nr(Q); pt = DT.semer(nom.replace('_HP', '_PIQ_HP'), DT.point_couture(), DT.couture(np.vstack([Q, Q[:1]]) + 0.0002, np.vstack([N, N[:1]]), 0.0045), 'M19_FIL', coll)
            if pt: o['piq'] = pt.name
        Cb = DT.reechantillonner(C, 0.001); Qb = cone.uvh(Cb[:, 0] / E, Cb[:, 1] / E, np.full(len(Cb), ep + couche * 0.005), dos, arc); kb = KDTree(len(Qb))
        for i, q in enumerate(Qb): kb.insert(q, i)
        kb.balance(); Pp = K.wco(o); _attr(o, 'bord', np.clip(1 - np.array([kb.find(Vector(p))[2] for p in Pp]) / 0.0035, 0, 1) ** 0.7)
    if attrs: attrs(o)
    DT.reduire(o, cible); return o
def _radial(Q, c):
    v = np.asarray(Q) - np.array([c[0], c[1], 0.0]); v[:, 2] = 0; return v / np.maximum(np.linalg.norm(v, axis=1), 1e-9)[:, None]
def _sous_couche_px():
    """Silhouette relevée de la jupe sous la ceinture (bord déchiré à pointes de la planche), haut aplati à y = 470."""
    S = max(K.TRACE20['pieces']['jupe']['silhouette'], key=len); P = np.array(S, 'f8'); P[:, 1] = np.maximum(P[:, 1], 470.0)
    keep = np.r_[True, np.linalg.norm(np.diff(P, axis=0), axis=1) > 0.5]; P = P[keep]
    keep = np.ones(len(P), bool)
    for i in range(1, len(P) - 1):                       # points alignés sur le haut aplati : inutiles
        if P[i - 1, 1] == P[i, 1] == P[i + 1, 1] == 470.0: keep[i] = False
    return P[keep]
def _attrs_sous_couche(cone, dos):
    lum = K.masque('jupe', 'lueur'); x0, y0 = K.TRACE20['pieces']['jupe']['recadrage'][:2]
    def f(o):
        P = K.wco(o); a = np.arctan2(P[:, 0] - cone.J['centre'][0], -(P[:, 1] - cone.J['centre'][1]))
        if dos: a = np.angle(np.exp(1j * (math.pi - a)))
        px = cone.J['xc'] + a / (math.pi / 2) * cone.J['W']; py = cone.J['ytop'] + (cone.J['ztop'] - P[:, 2]) / cone.J['Ev']
        _attr(o, 'bas', ss(690, 800, py) * 0.55)
        if lum is not None:
            m = K.echantillonner(lum, px - x0, py - y0).astype('f8')
            for _ in range(2): m = np.maximum(m, K.echantillonner(lum, px - x0 + 1, py - y0) * 0.6)
            _attr(o, 'lum', m * (0.0 if dos else 1.0))
        _attr(o, 'doub', np.zeros(len(P)))
    return f
def jupe(etape):
    E = ETAT; K.coll(HP); K.coll(BP); J = JUPE
    if etape == 1:
        sous = [n for n in E['hp'].get('pantalon', []) if n.startswith('P20_JAMBE') and 'PIQ' not in n]
        sous += [o.name for o in bpy.data.collections['V19_HP'].objects if o.name.startswith(('G19_lame', 'G19_BASE', 'G19_plaque_cote', 'G19_sangle_h'))]
        E['cone'] = Cone(sous, jeu=0.005, evase=0.04); c = E['cone']; out = {}
        # ceinture : bande de 6 cm, perforations en paires, couture, passant
        out['ceinture'] = ceinture(c)
        return out
    c = E['cone']
    if etape == 2:              # sous-couche déchirée (devant + dos) et tassettes
        out = {}; S = _sous_couche_px()
        for dos in (False, True):
            nom = 'J20_SOUS_%s_HP' % ('DOS' if dos else 'AV')
            o = plaque_cone(nom, c, S, 0.0032, 0, 'M20_CAPE', dos=dos, seed=3 + dos, cible=150000, attrs=_attrs_sous_couche(c, dos), arc=False); _note('jupe', o)
            out[nom] = K.tris(o)
        k = 0
        for rang, couche in (('rang2', 1), ('rang1', 2), ('grandes', 3)):
            for i, poly in enumerate(J[rang]):
                for dos in ((False, True) if rang != 'grandes' else (False,)):
                    nom = 'J20_%s_%d_%s_HP' % (rang.upper(), i, 'DOS' if dos else 'AV'); k += 1
                    o = plaque_cone(nom, c, poly, 0.0055, couche, 'M20_CUIR', dos=dos, seed=40 + k); _note('jupe', o)
                    if o.get('piq'): _note('jupe', bpy.data.objects[o['piq']])
                    out[nom] = K.tris(o)
        poses = []
        for p in J['rivets']:
            q = c.uvh([p[0]], [p[1]], [0.0055 + 0.0012 + 4 * 0.005], False)[0]; n = _radial([q], J['centre'])[0]; poses.append((q - n * 0.006, n, np.array([0, 0, 1.0])))
        rv = DT.semer('J20_RIVETS_HP', DT.dome(0.0036, 0.0026, 16, 6, collerette=0.0012), poses, 'M19_LAITON', HP); _note('jupe', rv)
        return out
    if etape == 3:              # sangle verticale (bout de ceinture qui pend), 2e boucle, embout de laiton, grande boucle
        out = {}; sg = J['sangle']; Cs = np.array(sg, 'f8')
        trous = []
        for y in np.arange(520, 780, 22):
            if 600 < y < 655: continue
            for dx in (-6, 6): trous.append(DT.cercle((925 + dx, y), 2.2, 10))
        o = plaque_cone('J20_SANGLE_HP', c, Cs, 0.0050, 5, 'M20_CUIR', seed=77, trous_px=trous); _note('jupe', o)
        if o.get('piq'): _note('jupe', bpy.data.objects[o['piq']])
        for nom, b, hb in (('J20_BOUCLE_HP', J['boucle'], 0.0165), ('J20_BOUCLE2_HP', J['boucle2'], 0.0335)):
            q = c.uvh([b['c'][0]], [b['c'][1]], [hb])[0]; n = _radial([q], J['centre'])[0]
            bo = DT.boucle_hp(nom, q, n, np.array([0, 0, 1.0]), b['w'], b['h'], 0.012 if b['w'] > 0.1 else 0.009, 0.008, 'M19_LAITON', coll=HP)
            _note('jupe', bo); _note('jupe', bpy.data.objects[bo.name + '_ard'])
        Ce = np.array(J['embout'], 'f8') * J['E']; Ce = Ce if _aire(Ce) > 0 else Ce[::-1]; V, F = DT.prisme(Ce, 0.006, (), pas_bord=0.002, pas_int=0.003, bombe=0.002)
        P = c.uvh(V[:, 0] / J['E'], V[:, 1] / J['E'], V[:, 2] + 5 * 0.005 + 0.004); o = DT.objet('J20_EMBOUT_HP', P, F, 'M19_LAITON', HP)
        DT.biseau(o, 0.0012, 2, 30); _note('jupe', o)
        q = c.uvh([925], [798], [5 * 0.005 + 0.011])[0]; n = _radial([q], J['centre'])[0]
        rv = DT.semer('J20_RIVET_EMBOUT_HP', DT.dome(0.0030, 0.0022, 14, 5), [(q, n, np.array([0, 0, 1.0]))], 'M19_LAITON', HP); _note('jupe', rv)
        return out
    if etape == 4:              # bas-polys
        out = {}; S = _sous_couche_px()
        for dos in (False, True):
            o = plaque_cone('J20_SOUS_%s_BP' % ('DOS' if dos else 'AV'), c, S, 0.0032, 0, 'M20_CAPE', dos=dos, coll=BP, bas=True, arc=False, pas_bp=0.016); _note('jupe', o, True); out[o.name] = K.tris(o)
        for rang, couche in (('rang2', 1), ('rang1', 2), ('grandes', 3)):
            for i, poly in enumerate(J[rang]):
                for dos in ((False, True) if rang != 'grandes' else (False,)):
                    o = plaque_cone('J20_%s_%d_%s_BP' % (rang.upper(), i, 'DOS' if dos else 'AV'), c, poly, 0.0055, couche, 'M20_CUIR', dos=dos, coll=BP, bas=True)
                    _note('jupe', o, True)
        o = plaque_cone('J20_SANGLE_BP', c, J['sangle'], 0.005, 5, 'M20_CUIR', coll=BP, bas=True); _note('jupe', o, True)
        o = ceinture(c, bas=True); out['ceinture'] = K.tris(o)
        for nom, b in (('J20_BOUCLE_BP', J['boucle']), ('J20_BOUCLE2_BP', J['boucle2'])):
            q = c.uvh([b['c'][0]], [b['c'][1]], [0.0165 if 'BOUCLE_' in nom else 0.0335])[0]; n = _radial([q], J['centre'])[0]
            import v18_gilet as G18
            bo = G18.boucle_bas(nom, q - n * 0.0, n, np.array([0, 0, 1.0]), b['w'], b['h'], 0.012, 0.008)
            for cl in list(bo.users_collection): cl.objects.unlink(bo)
            K.coll(BP).objects.link(bo); _note('jupe', bo, True)
        out['total'] = sum(K.tris(bpy.data.objects[n]) for n in E['bp']['jupe']); return out
def ceinture(c, bas=False):
    """Ceinture : bande fermée (6 cm) au-dessus du cône, perforations en paires, couture des deux bords ; passe SOUS la grande boucle."""
    J = JUPE; y0, y1 = 437.0, 437.0 + 0.060 / J['E']; xs = np.array([J['xc'] - 2 * J['W'] - 4, J['xc'] + 2 * J['W'] + 4])
    poly = [(xs[0], y0), (xs[1], y0), (xs[1], y1), (xs[0], y1)]; trous = []
    if not bas:
        for x in np.arange(J['xc'] - 2 * J['W'] + 15, J['xc'] + 2 * J['W'] - 10, 21):
            if abs(x - J['boucle']['c'][0]) < 45: continue
            trous.append(DT.cercle((x, (y0 + y1) / 2 - 5), 2.0, 10)); trous.append(DT.cercle((x, (y0 + y1) / 2 + 5), 2.0, 10))
    nom = 'J20_CEINTURE_%s' % ('BP' if bas else 'HP')
    o = plaque_cone(nom, c, poly, 0.0075, 1, 'M20_CUIR', coll=BP if bas else HP, bas=bas, seed=55, trous_px=trous, cible=120000, arc=False, pas_bp=0.03)
    _note('jupe', o, bas)
    if not bas and o.get('piq'): _note('jupe', bpy.data.objects[o['piq']])
    return o

# ------------------------------------------------------------------ CAPE (rideau drapé dans le dos, décalque vu de dos)
CAPE = dict(E=0.0021, xc=712.0, ytop=392.0, ztop=1.505, dx=0.045, wrap_x=0.215,
            trous=[((705, 560), 9.5), ((742, 633), 7.0), ((641, 700), 6.0), ((690, 470), 4.5)])
class Rideau:
    """Le tissu TOMBE : profondeur y(x, z) = max, au-dessus de z, de la surface arrière (corps, gilet, jupe, pantalon) + jeu croissant
    vers le bas ; au-delà de `wrap_x` (côté épaulière) le pan s'enroule vers l'avant autour du bras."""
    def __init__(self, objets):
        V, F, o_ = [], [], 0
        for n in objets:
            ob = bpy.data.objects[n]; P = K.wco(ob); V += list(map(tuple, P)); F += [tuple(i + o_ for i in p.vertices) for p in ob.data.polygons]; o_ += len(P)
        b = BVHTree.FromPolygons(V, F); self.X = np.arange(-0.40, 0.45, 0.005); self.Z = np.arange(0.40, 1.56, 0.005); Y = np.full((len(self.Z), len(self.X)), -0.2)
        for i, z in enumerate(self.Z):
            for j, x in enumerate(self.X):
                h = b.ray_cast(Vector((x, 0.8, z)), Vector((0, -1, 0)), 1.2)
                if h[0] is not None: Y[i, j] = h[0][1]
        for i in range(len(self.Z) - 2, -1, -1): Y[i] = np.maximum(Y[i], Y[i + 1] - 0.0012)      # tombe presque droit
        for _ in range(10): Y[:, 1:-1] = np.maximum(0.25 * Y[:, :-2] + 0.5 * Y[:, 1:-1] + 0.25 * Y[:, 2:], Y[:, 1:-1] - 0.002)
        for _ in range(4): Y[1:-1] = 0.25 * Y[:-2] + 0.5 * Y[1:-1] + 0.25 * Y[2:]
        self.Y = Y
    def y(self, x, z):
        fi = np.clip((np.asarray(z) - self.Z[0]) / 0.005, 0, len(self.Z) - 1.001); i = fi.astype(int); t = fi - i
        fj = np.clip((np.asarray(x) - self.X[0]) / 0.005, 0, len(self.X) - 1.001); j = fj.astype(int); u = fj - j; Y = self.Y
        return (Y[i, j] * (1 - u) + Y[i, j + 1] * u) * (1 - t) + (Y[i + 1, j] * (1 - u) + Y[i + 1, j + 1] * u) * t
    def monde(self, px, py, h):
        C = CAPE; px = np.asarray(px, 'f8'); py = np.asarray(py, 'f8'); h = np.asarray(h, 'f8')
        x = C['dx'] + (C['xc'] - px) * C['E']                  # vue de DOS : gauche de l'image = gauche du personnage (+x)
        z = C['ztop'] - (py - C['ytop']) * C['E']; v = np.clip((C['ztop'] - z) / 0.95, 0, 1)
        jeu = 0.012 + 0.045 * v ** 1.3
        # plis : grands plis verticaux qui se resserrent vers l'épaule gauche, plis fins, ondulation du bas
        ph = 3.0 * np.sin(z * 4.0); g = (x - 0.25) * (1 - 0.55 * (1 - v))
        plis = (0.034 * np.sin(g / 0.050 * 2 * math.pi * 0.55 + ph) + 0.012 * np.sin(g / 0.022 * 2 * math.pi * 0.55 + 1.7 * ph)) * (0.2 + 0.8 * v)
        plis += -0.018 * (1 - np.abs(np.sin(g / 0.07 * math.pi + ph))) ** 4 * v
        y = self.y(x, z) + jeu + plis + h
        # enroulement côté épaulière (+x) : le pan passe sur le côté du bras
        e = np.clip(x - C['wrap_x'], 0, None); phi = np.clip(e / 0.12, 0, 1) * 1.25
        r = e; x2 = np.where(e > 0, C['wrap_x'] + np.sin(phi) * r / np.maximum(phi, 1e-6) * np.sin(phi) / np.maximum(np.sin(phi), 1e-6), x)
        x2 = np.where(e > 0, C['wrap_x'] + (np.sin(phi) / np.maximum(phi, 1e-6)) * r, x)
        y2 = np.where(e > 0, y - (1 - np.cos(phi)) / np.maximum(phi, 1e-6) * r, y)
        return np.column_stack([x2, y2, z])
def _cape_px():
    S = max(K.TRACE20['pieces']['cape']['silhouette'], key=len); return np.array(S, 'f8')
def _trou(c, r, seed):
    rng = np.random.default_rng(seed); a = np.linspace(0, 2 * math.pi, 22, endpoint=False); rr = r * (1 + 0.35 * rng.uniform(-1, 1, len(a)))
    rr[::3] *= 1.35; return np.column_stack([c[0] + np.cos(a) * rr, c[1] + np.sin(a) * rr])
def cape(etape):
    E = ETAT; K.coll(HP); K.coll(BP); C = CAPE
    if etape == 1:
        objs = ['CORPS18'] + [o.name for o in bpy.data.collections['V19_HP'].objects if o.name.startswith(('G19_', 'G20_')) and o.type == 'MESH' and o.name != 'G19_COL_HP'
                              and 'PIQ' not in o.name and 'RIVET' not in o.name]
        objs += [n for k in ('jupe', 'pantalon') for n in E['hp'].get(k, []) if 'PIQ' not in n and 'RIVET' not in n]
        E['rideau'] = Rideau(objs); return dict(objets=len(objs))
    rd = E['rideau']
    if etape == 2:
        S = _cape_px(); S = S if _aire(S) > 0 else S[::-1]; Es = C['E']
        T = [(_trou(c, r, i) * Es) for i, (c, r) in enumerate(C['trous'])]; T = [t if _aire(t) < 0 else t[::-1] for t in T]
        V, F = DT.prisme(S * Es, 0.0040, T, pas_bord=0.0020, pas_int=0.0040, usure=0.0008, seed=12)
        P = rd.monde(V[:, 0] / Es, V[:, 1] / Es, V[:, 2]); nom = 'C20_CAPE_HP'; o = DT.objet(nom, P, F, 'M20_CAPE', HP)
        o.data.materials.append(bpy.data.materials['M20_DOUBLURE'])
        DT.biseau(o, 0.0012, 2, 40); DT.remailler(o, 0.0010)
        nr = lambda Q: _nrm(o, Q)
        DT.relief(o, nr, cellule=0.020, prof=0.0004, larg=0.0008, bombe=0.00008, cellule2=0.0, grain=0.00012, seed=12, distord=0.003)
        DT.reduire(o, 260000); _cape_attrs(o, rd); _note('cape', o); return dict(cape=K.tris(o))
    if etape == 3:
        return dict(capuche=K.tris(capuche()))
    if etape == 4:
        S = _cape_px(); S = S if _aire(S) > 0 else S[::-1]; Es = C['E']
        T = [(_trou(c, r * 1.1, i) * Es)[::2] for i, (c, r) in enumerate(C['trous'][:3])]; T = [t if _aire(t) < 0 else t[::-1] for t in T]
        V, F = DT.prisme(DT.reechantillonner(S * Es, 0.015)[::1], 0.004, T, pas_bord=0, pas_int=0.06)
        P = rd.monde(V[:, 0] / Es, V[:, 1] / Es, V[:, 2] - 0.0008); o = DT.objet('C20_CAPE_BP', P, F, 'M20_CAPE', BP)
        for p in o.data.polygons: p.use_smooth = True
        _note('cape', o, True); cb = capuche(bas=True); return dict(cape=K.tris(o), capuche=K.tris(cb))
def _cape_attrs(o, rd):
    """`bas` : turquoise vers les pointes ; `lum` : fissure lumineuse décalquée ; `doub` : doublure bordeaux visible (décalque) ;
    emplacement 1 (M20_DOUBLURE) pour les faces tournées vers le corps."""
    C = CAPE; P = K.wco(o); x0, y0 = K.TRACE20['pieces']['cape']['recadrage'][:2]
    # inversion approchée monde -> pixel (sans l'enroulement : suffisant pour les masques)
    xx = np.where(P[:, 0] > C['wrap_x'], C['wrap_x'] + (P[:, 0] - C['wrap_x']) * 1.25, P[:, 0])
    px = C['xc'] - (xx - C['dx']) / C['E']; py = C['ytop'] + (C['ztop'] - P[:, 2]) / C['E']
    _attr(o, 'bas', ss(560, 800, py) * 0.8)
    m = K.masque('cape', 'lueur'); _attr(o, 'lum', K.echantillonner(m, px - x0, py - y0).astype('f8') if m is not None else np.zeros(len(P)))
    d = K.masque('cape', 'bordeaux'); _attr(o, 'doub', K.echantillonner(d, px - x0, py - y0).astype('f8') if d is not None else np.zeros(len(P)))
    me = o.data; me.update(); n = np.empty(len(me.polygons) * 3); me.polygons.foreach_get('normal', n); n = n.reshape(-1, 3)
    M = np.array(o.matrix_world)[:3, :3]; n = n @ M.T; idx = (n[:, 1] < -0.2).astype(int); me.polygons.foreach_set('material_index', idx); me.update()
def capuche(bas=False):
    """Écharpe roulée de la planche (haut de la cape) : boudin autour du cou, de l'épaule gauche (sous l'épaulière) par le dos jusqu'à
    l'épaule droite ; section ovale, plis tordus le long du boudin."""
    a = np.linspace(math.radians(70), math.radians(300), 90 if not bas else 16); cx, cy = 0.0, 0.0
    na = 48 if not bas else 8; V = []; F = []
    for i, t in enumerate(a):
        k = i / (len(a) - 1); r = 0.105 + 0.03 * math.sin(math.pi * k) + 0.025 * max(0.0, math.cos(t)) * 0
        c = np.array([cx + math.sin(t) * r * 1.15, cy - math.cos(t) * r, 1.455 + 0.012 * math.sin(math.pi * k) - 0.025 * max(0.0, math.sin(t)) * (1 - k)])
        tg = np.array([math.cos(t) * r * 1.15, math.sin(t) * r, 0.0]); tg /= np.linalg.norm(tg); up = np.array([0, 0, 1.0]); nr = np.cross(tg, up)
        ra, rb = 0.030 * (0.6 + 0.4 * math.sin(math.pi * k)) + 0.006, 0.022 * (0.6 + 0.4 * math.sin(math.pi * k)) + 0.005
        for j in range(na):
            th = 2 * math.pi * j / na; tw = 0.0 if bas else 0.0035 * math.sin(th * 3 + k * 25) + 0.002 * math.sin(th * 7 - k * 40)
            q = c + nr * math.cos(th) * (ra + tw) + up * math.sin(th) * (rb + tw); V.append(tuple(q))
    for i in range(len(a) - 1):
        for j in range(na): j2 = (j + 1) % na; F.append([i * na + j, i * na + j2, (i + 1) * na + j2, (i + 1) * na + j])
    nom = 'C20_CAPUCHE_%s' % ('BP' if bas else 'HP'); o = K.mesh_obj(nom, np.array(V), F, 'M20_CAPE', BP if bas else HP, smooth=True)
    if bas: _note('cape', o, True); return o
    m = o.modifiers.new('sub', 'SUBSURF'); m.levels = 2; K.appliquer_mods(o)
    DT.relief(o, lambda Q: _nrm(o, Q), cellule=0.02, prof=0.0004, larg=0.0008, grain=0.00012, seed=4)
    _attr(o, 'bas', np.zeros(len(o.data.vertices))); _attr(o, 'lum', np.zeros(len(o.data.vertices))); _attr(o, 'doub', np.zeros(len(o.data.vertices)))
    _note('cape', o); return o

# ------------------------------------------------------------------ BRASSARD CLOUTÉ (avant-bras droit) + BANDAGE (poignet gauche)
AVBRAS = {-1: [(-0.319, -0.012, 1.118), (-0.401, -0.064, 0.884), (-0.441, -0.108, 0.804)],
           1: [(0.319, -0.012, 1.118), (0.401, -0.064, 0.884), (0.441, -0.108, 0.804)]}
def _avbras(cote):
    t = Tube(AVBRAS[cote], pas=0.004, b=corps_complet(), rmax=0.12); t.rayons(72, lisse=3); return t
def brassard(etape):
    """4 lames de cuir superposées (la plus haute recouvre la suivante, comme la planche), rivets de laiton, sangle fine à boucle."""
    E = ETAT; K.coll(HP); K.coll(BP)
    if 'avbras-1' not in E: E['avbras-1'] = _avbras(-1)
    t = E['avbras-1']; r0 = 0.045; Lc = 2 * math.pi * r0
    bandes = [(0.055, 0.105, 3), (0.095, 0.150, 2), (0.140, 0.195, 1), (0.185, 0.238, 0)]     # (s haut, s bas, rang d'empilement)
    out = {}
    for k, (sa, sb, rang) in enumerate(bandes):
        ev = 0.004 * (sb - sa) / 0.05
        rf = (lambda rg: (lambda s, a: t.R(s, a) + 0.004 + rg * 0.0045 + 0.010 * ss(0.06, 0.24, s) * 0))(rang)
        C = np.array([(sa, -Lc / 2 - 0.006), (sb, -Lc / 2 - 0.006), (sb, Lc / 2 + 0.006), (sa, Lc / 2 + 0.006)])
        nom = 'A20_BRASSARD_%d_%s' % (k, 'BP' if etape == 2 else 'HP')
        o = patron_tube(nom, t, C if _aire(C) > 0 else C[::-1], 0.0055, 'M20_CUIR', rf, coll=BP if etape == 2 else HP, bas=etape == 2, bombe=0.0015, seed=60 + k)
        _note('brassard', o, etape == 2)
        if etape == 1 and o.get('piq'): _note('brassard', bpy.data.objects[o['piq']])
        out[nom] = K.tris(o)
    if etape == 1:
        poses = []
        for k, (sa, sb, rang) in enumerate(bandes):
            for w in (-0.022, 0.0, 0.022):
                poses.append(((sa + sb) / 2 - 0.004, w - 0.035))
        rv = rivets_tube('A20_BRASSARD_RIVETS_HP', t, poses, lambda s, a: t.R(s, a) + 0.004 + 3 * 0.0045 + 0.0055 + 0.0015, r=0.0036); _note('brassard', rv)
        # sangle fine sur la 2e lame + petite boucle côté extérieur
        s_ = 0.122; C = np.array([(s_ - 0.007, -Lc / 2 - 0.01), (s_ + 0.007, -Lc / 2 - 0.01), (s_ + 0.007, Lc / 2 + 0.01), (s_ - 0.007, Lc / 2 + 0.01)])
        rf = lambda s, a: t.R(s, a) + 0.004 + 3 * 0.0045 + 0.0075
        o = patron_tube('A20_BRASSARD_SANGLE_HP', t, C if _aire(C) > 0 else C[::-1], 0.003, 'M20_CUIR', rf, bombe=0.0, seed=66, piq=0.0); _note('brassard', o)
        a_b = math.pi / 2; P, d = t.point(np.array([s_]), np.array([a_b]), rf(np.array([s_]), np.array([a_b])) + 0.0035)
        bo = DT.boucle_hp('A20_BRASSARD_BOUCLE_HP', P[0], d[0], t.T[int(s_ / 0.004)], 0.024, 0.028, 0.0045, 0.004, 'M19_LAITON', coll=HP)
        _note('brassard', bo); _note('brassard', bpy.data.objects[bo.name + '_ard'])
    return out
def bandage(etape):
    """Bandes de lin enroulées en hélices croisées autour du poignet gauche (planche : bandage gris clair croisé)."""
    E = ETAT; K.coll(HP); K.coll(BP)
    if 'avbras1' not in E: E['avbras1'] = _avbras(1)
    t = E['avbras1']; r0 = 0.040; Lc = 2 * math.pi * r0; out = {}
    tours = [(0.170, 0.012, 0.0), (0.188, -0.014, 1.0), (0.204, 0.013, 2.1), (0.220, -0.012, 0.7), (0.236, 0.011, 2.9), (0.252, -0.010, 1.6), (0.266, 0.008, 0.3)]
    for k, (sc, kk, ph) in enumerate(tours):
        w = np.linspace(-Lc / 2 - 0.008, Lc / 2 + 0.008, 120); larg = 0.0185
        hi = sc + kk * np.sin(w / r0 + ph) - larg / 2; lo = sc + kk * np.sin(w / r0 + ph) + larg / 2
        Cn = np.vstack([np.column_stack([hi, w]), np.column_stack([lo[::-1], w[::-1]])]); Cn = Cn if _aire(Cn) > 0 else Cn[::-1]
        rf = (lambda kk_: (lambda s, a: t.R(s, a) + 0.0012 + kk_ * 0.0011))(k)
        nom = 'A20_BANDAGE_%d_%s' % (k, 'BP' if etape == 2 else 'HP')
        if etape == 2 and k % 2: continue                           # bas-poly : une bande sur deux suffit (le reste est cuit)
        o = patron_tube(nom, t, Cn, 0.0016, 'M20_BANDAGE', rf, coll=BP if etape == 2 else HP, bas=etape == 2, bombe=0.0005, usure=0.0012, seed=80 + k, piq=0.0)
        _note('bandage', o, etape == 2); out[nom] = K.tris(o)
    return out

# ------------------------------------------------------------------ ÉPÉE (décalque : lame, plaques de pierre ; garde, bague, poignée, pommeau)
EPEE = dict(Es=0.00089, grip=(970.0, 211.0), G=(-0.408, -0.098, 0.838), D=(0.0, -0.36, -0.933), Wd=(1.0, 0.0, 0.0),
            garde_v=[(800, 89), (854, 89), (854, 295), (800, 295)], garde_h=[(754, 168), (881, 168), (881, 207), (754, 207)],
            collier=[(855, 155), (881, 155), (881, 232), (855, 232)], bague=(881, 902, 23), poignee=(902, 1042, 16.5), pommeau=(1042, 1072, 24.0),
            rivets=[(827, 104), (827, 280), (774, 187), (868, 187), (827, 140), (827, 245)])
def _epee_repere():
    J = EPEE; D = np.array(J['D'], 'f8'); D /= np.linalg.norm(D); W = np.array(J['Wd'], 'f8'); W = W - D * (W @ D); W /= np.linalg.norm(W); N = np.cross(D, W)
    return np.array(J['G'], 'f8'), D, W, N
def epee_monde(px, py, h):
    """Pixel de la planche (+ hauteur h le long de l'épaisseur) -> monde. u vers la pointe (gauche de l'image), v vers le haut de l'image."""
    J = EPEE; G, D, W, N = _epee_repere(); u = (J['grip'][0] - np.asarray(px, 'f8')) * J['Es']; v = (J['grip'][1] - np.asarray(py, 'f8')) * J['Es']
    return G + np.outer(u, D) + np.outer(v, W) + np.outer(np.asarray(h, 'f8'), N)
def _prisme_sym(C_px, ep, bombe, pas_bord, pas_int, usure=0.0, seed=0, trous=()):
    """Prisme symétrique (deux faces bombées) : demi-épaisseur ep/2 + bombé, en coordonnées pixel * Es."""
    Es = EPEE['Es']; C = np.asarray(C_px, 'f8') * Es; C = C if _aire(C) > 0 else C[::-1]
    V, F = DT.prisme(C, ep / 2, trous, pas_bord=pas_bord, pas_int=pas_int, usure=usure, seed=seed, bombe=bombe)
    n = len(V) // 2; V[n:, 2] = -V[:n, 2]; return V / np.array([Es, Es, 1.0]), F
def epee(etape):
    E = ETAT; K.coll(HP); K.coll(BP); A = K.TRACE20['armes']['epee']; J = EPEE; out = {}
    if etape == 1:            # lame : bombée (arête centrale), tranchants fins, écailles, fissure lumineuse décalquée
        Cl = max(A['lame'], key=len); V, F = _prisme_sym(Cl, 0.0016, 0.0062, 0.0016, 0.0035, usure=0.0004, seed=91)
        o = DT.objet('W20_LAME_HP', epee_monde(V[:, 0], V[:, 1], V[:, 2]), F, 'M20_LAME', HP); DT.remailler(o, 0.0007)
        G, D, W, N = _epee_repere(); nr = lambda Q: _nrm(o, Q)
        DT.relief(o, nr, cellule=0.010, prof=0.00045, larg=0.0006, bombe=0.00025, cellule2=0.0045, prof2=0.0002, eclats=0.0009, grain=0.00004, seed=91, distord=0.0015)
        DT.reduire(o, 220000); _attr_lueur_arme(o, 'epee'); _note('epee', o); out['lame'] = K.tris(o)
        k = 0
        for Cp in A['pierre']:
            for sg in (1, -1):
                V, F = DT.prisme(np.asarray(Cp, 'f8') * J['Es'] if _aire(np.asarray(Cp)) > 0 else np.asarray(Cp, 'f8')[::-1] * J['Es'], 0.0045, (), pas_bord=0.002, pas_int=0.004, usure=0.0007, seed=k)
                V = V / np.array([J['Es'], J['Es'], 1.0]); h = sg * (V[:, 2] + 0.0062 + 0.0008)
                if sg < 0: F = [f[::-1] for f in F]
                p = DT.objet('W20_PIERRE_%d_HP' % k, epee_monde(V[:, 0], V[:, 1], h), F, 'M20_PIERRE', HP); DT.biseau(p, 0.0016, 1, 25); DT.remailler(p, 0.0007)
                DT.relief(p, lambda Q, p=p: _nrm(p, Q), cellule=0.012, prof=0.0006, larg=0.0008, bombe=0.0002, cellule2=0.005, prof2=0.0003, eclats=0.0012, grain=0.00008, seed=k)
                CO._attr(p, 'var', np.full(len(p.data.vertices), 0.55)); CO._attr(p, 'lum', np.zeros(len(p.data.vertices))); CO._attr(p, 'bord', np.zeros(len(p.data.vertices)))
                DT.reduire(p, 40000); _note('epee', p); k += 1
        return out
    if etape == 2:            # garde de laiton (croix), collier sombre, bague, poignée enroulée, pommeau, rivets
        for nom, poly, ep, mat in (('W20_GARDE_V_HP', J['garde_v'], 0.036, 'M19_LAITON'), ('W20_GARDE_H_HP', J['garde_h'], 0.030, 'M19_LAITON'),
                                   ('W20_COLLIER_HP', J['collier'], 0.040, 'M20_POIGNEE')):
            V, F = _prisme_sym(poly, ep, 0.0, 0.002, 0.004, usure=0.0003, seed=len(nom))
            o = DT.objet(nom, epee_monde(V[:, 0], V[:, 1], V[:, 2]), F, mat, HP); DT.biseau(o, 0.0025, 3, 30); DT.remailler(o, 0.0007)
            DT.relief(o, lambda Q, o=o: _nrm(o, Q), cellule=0.02, prof=0.00015, larg=0.0008, grain=0.0001, eclats=0.0008, seed=3)
            DT.reduire(o, 40000); _note('epee', o)
        def tour(nom, x0, x1, r_px, mat, nseg=48, spirale=False):
            Es = J['Es']; G, D, W, N = _epee_repere(); us = np.linspace((J['grip'][0] - x0) * Es, (J['grip'][0] - x1) * Es, 80 if spirale else 12)
            V = []; Fq = []
            for i, u in enumerate(us):
                for j in range(nseg):
                    th = 2 * math.pi * j / nseg; r = r_px * Es
                    if spirale: r += 0.0016 * abs(math.sin(math.pi * ((u / 0.014) * 1.0 + th / (2 * math.pi)))) ** 0.5 - 0.0008
                    V.append(G + D * u + W * math.cos(th) * r + N * math.sin(th) * r)
            for i in range(len(us) - 1):
                for j in range(nseg): j2 = (j + 1) % nseg; Fq.append([i * nseg + j, i * nseg + j2, (i + 1) * nseg + j2, (i + 1) * nseg + j])
            V.append(G + D * us[0]); V.append(G + D * us[-1]); a, b = len(V) - 2, len(V) - 1; Fq += [[a, (j + 1) % nseg, j] for j in range(nseg)]
            Fq += [[b, (len(us) - 1) * nseg + j, (len(us) - 1) * nseg + (j + 1) % nseg] for j in range(nseg)]
            o = K.mesh_obj(nom, np.array(V), Fq, mat, HP, smooth=True)
            if not spirale: DT.biseau(o, 0.0015, 3, 30)
            m = o.modifiers.new('sub', 'SUBSURF'); m.levels = 1; K.appliquer_mods(o); _note('epee', o); return o
        tour('W20_BAGUE_HP', J['bague'][0], J['bague'][1], J['bague'][2], 'M19_LAITON')
        tour('W20_POIGNEE_HP', J['poignee'][0], J['poignee'][1], J['poignee'][2], 'M20_POIGNEE', 64, spirale=True)
        tour('W20_POMMEAU_HP', J['pommeau'][0], J['pommeau'][1], J['pommeau'][2], 'M19_LAITON')
        G, D, W, N = _epee_repere(); poses = []
        for p in J['rivets']:
            for sg in (1, -1):
                q = epee_monde([p[0]], [p[1]], [sg * 0.0182 if p[0] > 790 and abs(p[0] - 827) < 30 else sg * 0.0152])[0]; poses.append((q, N * sg, D))
        q = G + D * ((J['grip'][0] - J['pommeau'][1]) * J['Es']); poses.append((q, -D, W))
        rv = DT.semer('W20_RIVETS_HP', DT.dome(0.0040, 0.0026, 16, 6, collerette=0.001), poses, 'M19_LAITON', HP); _note('epee', rv)
        return dict(n=len(E['hp']['epee']))
    if etape == 3:            # bas-poly
        Cl = DT.reechantillonner(np.asarray(max(A['lame'], key=len), 'f8'), 9.0); V, F = _prisme_sym(Cl, 0.0016, 0.0058, 0, 0.04 / J['Es'] * 0 + 0.03)
        o = DT.objet('W20_LAME_BP', epee_monde(V[:, 0], V[:, 1], V[:, 2]), F, 'M20_LAME', BP); _note('epee', o, True)
        k = 0
        for Cp in A['pierre']:
            C2 = DT.reechantillonner(np.asarray(Cp, 'f8'), 14.0)
            for sg in (1, -1):
                V, F = DT.prisme(C2 * J['Es'] if _aire(C2) > 0 else C2[::-1] * J['Es'], 0.0045, (), pas_bord=0, pas_int=0.05)
                V = V / np.array([J['Es'], J['Es'], 1.0]); h = sg * (V[:, 2] + 0.0062 + 0.0004)
                if sg < 0: F = [f[::-1] for f in F]
                _note('epee', DT.objet('W20_PIERRE_%d_BP' % k, epee_monde(V[:, 0], V[:, 1], h), F, 'M20_PIERRE', BP), True); k += 1
        for nom, poly, ep in (('W20_GARDE_V_BP', J['garde_v'], 0.036), ('W20_GARDE_H_BP', J['garde_h'], 0.030), ('W20_COLLIER_BP', J['collier'], 0.040)):
            V, F = _prisme_sym(poly, ep, 0.0, 0, 1.0); _note('epee', DT.objet(nom, epee_monde(V[:, 0], V[:, 1], V[:, 2]), F, 'M19_LAITON', BP), True)
        Es = J['Es']; G, D, W, N = _epee_repere()
        for nom, (x0, x1, r) in (('W20_POIGNEE_BP', J['poignee']), ('W20_POMMEAU_BP', J['pommeau']), ('W20_BAGUE_BP', J['bague'])):
            bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=10, radius1=r * Es, radius2=r * Es, depth=abs(x1 - x0) * Es)
            me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); K.remove(nom); ob = bpy.data.objects.new(nom, me); K.coll(BP).objects.link(ob)
            from mathutils import Matrix
            c = G + D * ((J['grip'][0] - (x0 + x1) / 2) * Es); ob.matrix_world = Matrix.Translation(Vector(c)) @ Vector(D).to_track_quat('Z', 'Y').to_matrix().to_4x4()
            me.materials.append(bpy.data.materials['M19_LAITON']); _note('epee', ob, True)
        return dict(bp=sum(K.tris(bpy.data.objects[n]) for n in E['bp']['epee']))
def _attr_lueur_arme(o, piece, monde_px=None):
    """Lueur décalquée de la planche projetée sur l'arme (attribut `lum`) + sillon fin sous la lueur."""
    m = K.masque(piece, 'lueur'); x0, y0 = K.TRACE20['pieces'][piece]['recadrage'][:2]; P = K.wco(o)
    px, py = (monde_px or _epee_px)(P); v = K.echantillonner(m, px - x0, py - y0).astype('f8') if m is not None else np.zeros(len(P))
    Nv = K.normals(o); K.set_wco(o, P - Nv * (0.0005 * v)[:, None]); CO._attr(o, 'lum', v); CO._attr(o, 'bas', np.zeros(len(P))); CO._attr(o, 'doub', np.zeros(len(P)))
def _epee_px(P):
    J = EPEE; G, D, W, N = _epee_repere(); Q = np.asarray(P) - G; u = Q @ D; v = Q @ W; return J['grip'][0] - u / J['Es'], J['grip'][1] - v / J['Es']

# ------------------------------------------------------------------ LAMES DORSALES (deux manches croisés, 4 lames courbes)
LAMES = dict(El=0.00142, centre=(1440.0, 212.0), C3=(0.0, 0.190, 1.245), incl=35.0)
def _lames_repere():
    """Plan de la croix parallèle au dos ; la croix de la planche (manches à ~±25° de l'horizontale) est redressée : chaque manche
    est tourné pour faire ±35° avec la verticale (les lames hautes dépassent au-dessus des épaules, comme le splash)."""
    return np.array(LAMES['C3']), np.array([-1.0, 0, 0]), np.array([0, 0, 1.0]), np.array([0, 1.0, 0])   # centre, X image -> -x monde (vue de dos), Y image vers le haut, normale (dos)
def lames_monde(px, py, h, manche):
    L = LAMES; C3, Xi, Yi, Nn = _lames_repere(); dx = (np.asarray(px, 'f8') - L['centre'][0]) * L['El']; dy = (L['centre'][1] - np.asarray(py, 'f8')) * L['El']
    # rotation propre au manche : axe de la planche -> axe redressé
    a_pl = math.atan2(148, -314) if manche == 1 else math.atan2(148, 314)      # angle de l'axe haut du manche dans la planche
    a_new = math.radians(90 + L['incl']) if manche == 1 else math.radians(90 - L['incl'])
    r = a_new - a_pl; c, s = math.cos(r), math.sin(r); X = dx * c - dy * s; Y = dx * s + dy * c
    return C3 + np.outer(X, Xi) + np.outer(Y, Yi) + np.outer(np.asarray(h, 'f8'), Nn)
def lames(etape):
    E = ETAT; K.coll(HP); K.coll(BP); A = K.TRACE20['armes']['lames']; L = LAMES; out = {}
    cx, cy = L['centre']
    def manche_de(C): m = np.mean(np.asarray(C), 0); return 1 if (m[0] - cx) * (m[1] - cy) > 0 else 2      # haut-gauche / bas-droite = manche 1
    if etape == 1:
        for i, Cb in enumerate(A['lames']):
            mn = manche_de(Cb); V, F = DT.prisme(np.asarray(Cb, 'f8') * L['El'] if _aire(np.asarray(Cb)) > 0 else np.asarray(Cb, 'f8')[::-1] * L['El'], 0.0012, (),
                                                pas_bord=0.0016, pas_int=0.0035, usure=0.0003, seed=i, bombe=0.0045)
            n = len(V) // 2; V[n:, 2] = -V[:n, 2]; V = V / np.array([L['El'], L['El'], 1.0])
            o = DT.objet('L20_LAME_%d_HP' % i, lames_monde(V[:, 0], V[:, 1], V[:, 2], mn), F, 'M20_LAME', HP); DT.remailler(o, 0.0007)
            DT.relief(o, lambda Q, o=o: _nrm(o, Q), cellule=0.011, prof=0.00045, larg=0.0006, bombe=0.0002, cellule2=0.0045, prof2=0.0002, eclats=0.0009, grain=0.00004, seed=i, distord=0.0015)
            DT.reduire(o, 90000)
            P = K.wco(o); C3, Xi, Yi, Nn = _lames_repere(); Q = P - C3; X = Q @ Xi; Y = Q @ Yi
            a_pl = math.atan2(148, -314) if mn == 1 else math.atan2(148, 314); a_new = math.radians(90 + L['incl']) if mn == 1 else math.radians(90 - L['incl'])
            r = -(a_new - a_pl); c, s = math.cos(r), math.sin(r); dx = X * c - Y * s; dy = X * s + Y * c
            m = K.masque('lames', 'lueur'); x0, y0 = K.TRACE20['pieces']['lames']['recadrage'][:2]
            v = K.echantillonner(m, cx + dx / L['El'] - x0, cy - dy / L['El'] - y0).astype('f8'); Nv = K.normals(o); K.set_wco(o, P - Nv * (0.0005 * v)[:, None])
            CO._attr(o, 'lum', v); CO._attr(o, 'bas', np.zeros(len(P))); CO._attr(o, 'doub', np.zeros(len(P))); _note('lames', o); out[o.name] = K.tris(o)
        return out
    if etape == 2:            # manches enroulés, bagues de laiton, croix de laiton rivetée sur plaque sombre
        C3, Xi, Yi, Nn = _lames_repere()
        for mn in (1, 2):
            sgn = 1 if mn == 1 else -1; a = math.radians(90 + L['incl']) if mn == 1 else math.radians(90 - L['incl'])
            d = Xi * math.cos(a) + Yi * math.sin(a); V = []; Fq = []; nseg = 40; us = np.linspace(-0.165, 0.165, 120); W = np.cross(Nn, d)
            for u in us:
                for j in range(nseg):
                    th = 2 * math.pi * j / nseg; r = 0.0175 + 0.0018 * abs(math.sin(math.pi * (u / 0.016 + th / (2 * math.pi)))) ** 0.5
                    V.append(C3 + d * u + W * math.cos(th) * r + Nn * (math.sin(th) * r + 0.004 * (mn - 1.5)))
            for i in range(len(us) - 1):
                for j in range(nseg): j2 = (j + 1) % nseg; Fq.append([i * nseg + j, i * nseg + j2, (i + 1) * nseg + j2, (i + 1) * nseg + j])
            o = K.mesh_obj('L20_MANCHE_%d_HP' % mn, np.array(V), Fq, 'M20_POIGNEE', HP, smooth=True); _note('lames', o)
            for u0 in (-0.168, 0.168):                                  # bagues de laiton aux deux bouts
                bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=32, radius1=0.0215, radius2=0.0215, depth=0.016)
                nom = 'L20_BAGUE_%d_%s_HP' % (mn, 'a' if u0 < 0 else 'b'); me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); K.remove(nom)
                ob = bpy.data.objects.new(nom, me); K.coll(HP).objects.link(ob); from mathutils import Matrix
                ob.matrix_world = Matrix.Translation(Vector(C3 + d * u0 + Nn * 0.004 * (mn - 1.5))) @ Vector(d).to_track_quat('Z', 'Y').to_matrix().to_4x4()
                me.materials.append(bpy.data.materials['M19_LAITON']); K.ctx_obj(ob); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
                DT.biseau(ob, 0.0015, 3, 30); _note('lames', ob)
        # plaque sombre carrée + croix de laiton (deux barres) + 5 rivets
        sq = np.array([(-0.045, -0.045), (0.045, -0.045), (0.045, 0.045), (-0.045, 0.045)]); V, F = DT.prisme(sq, 0.010, (), pas_bord=0.003, pas_int=0.006)
        P = C3 + np.outer(V[:, 0], Xi) + np.outer(V[:, 1], Yi) + np.outer(V[:, 2] + 0.016, Nn); o = DT.objet('L20_PLAQUE_HP', P, F, 'M20_POIGNEE', HP); DT.biseau(o, 0.003, 3, 30); _note('lames', o)
        for mn in (1, 2):
            a = math.radians(90 + L['incl']) if mn == 1 else math.radians(90 - L['incl']); d = Xi * math.cos(a) + Yi * math.sin(a); w = np.cross(Nn, d)
            bar = np.array([(-0.075, -0.013), (0.075, -0.013), (0.075, 0.013), (-0.075, 0.013)]); V, F = DT.prisme(bar, 0.007, (), pas_bord=0.003, pas_int=0.006)
            P = C3 + np.outer(V[:, 0], d) + np.outer(V[:, 1], w) + np.outer(V[:, 2] + 0.026 + 0.0035 * (mn - 1), Nn)
            o = DT.objet('L20_CROIX_%d_HP' % mn, P, F, 'M19_LAITON', HP); DT.biseau(o, 0.0018, 3, 30); DT.remailler(o, 0.0007)
            DT.relief(o, lambda Q, o=o: _nrm(o, Q), cellule=0.02, prof=0.0, larg=0.0008, grain=0.0001, eclats=0.0006, seed=mn); DT.reduire(o, 20000); _note('lames', o)
        poses = [(C3 + Nn * 0.0372, Nn, Xi)]
        for mn in (1, 2):
            a = math.radians(90 + L['incl']) if mn == 1 else math.radians(90 - L['incl']); d = Xi * math.cos(a) + Yi * math.sin(a)
            for u in (-0.058, 0.058): poses.append((C3 + d * u + Nn * (0.0335 + 0.0035 * (mn - 1)), Nn, d))
        rv = DT.semer('L20_RIVETS_HP', DT.dome(0.0045, 0.0030, 16, 6, collerette=0.0012), poses, 'M19_LAITON', HP); _note('lames', rv)
        return dict(n=len(E['hp']['lames']))
    if etape == 3:
        for i, Cb in enumerate(A['lames']):
            mn = manche_de(Cb); C2 = DT.reechantillonner(np.asarray(Cb, 'f8'), 7.0); C2 = C2 if _aire(C2) > 0 else C2[::-1]
            V, F = DT.prisme(C2 * L['El'], 0.0012, (), pas_bord=0, pas_int=0.05, bombe=0.004); n = len(V) // 2; V[n:, 2] = -V[:n, 2]; V = V / np.array([L['El'], L['El'], 1.0])
            _note('lames', DT.objet('L20_LAME_%d_BP' % i, lames_monde(V[:, 0], V[:, 1], V[:, 2], mn), F, 'M20_LAME', BP), True)
        C3, Xi, Yi, Nn = _lames_repere()
        for mn in (1, 2):
            a = math.radians(90 + L['incl']) if mn == 1 else math.radians(90 - L['incl']); d = Xi * math.cos(a) + Yi * math.sin(a)
            bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=8, radius1=0.02, radius2=0.02, depth=0.35)
            nom = 'L20_MANCHE_%d_BP' % mn; me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); K.remove(nom); ob = bpy.data.objects.new(nom, me); K.coll(BP).objects.link(ob)
            from mathutils import Matrix
            ob.matrix_world = Matrix.Translation(Vector(C3 + Nn * 0.004 * (mn - 1.5))) @ Vector(d).to_track_quat('Z', 'Y').to_matrix().to_4x4(); me.materials.append(bpy.data.materials['M20_POIGNEE'])
            K.ctx_obj(ob); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True); _note('lames', ob, True)
        sq = np.array([(-0.075, -0.075), (0.075, -0.075), (0.075, 0.075), (-0.075, 0.075)]) * 0.62
        V, F = DT.prisme(sq, 0.024, (), pas_bord=0, pas_int=1.0); P = C3 + np.outer(V[:, 0], Xi) + np.outer(V[:, 1], Yi) + np.outer(V[:, 2] + 0.012, Nn)
        _note('lames', DT.objet('L20_CROIX_BP', P, F, 'M19_LAITON', BP), True)
        return dict(bp=sum(K.tris(bpy.data.objects[n]) for n in E['bp']['lames']))

BUDGET_BP = {'pantalon': 1500, 'bottes': 2600, 'jupe': 3600, 'cape': 1600, 'brassard': 600, 'bandage': 500, 'epee': 1800, 'lames': 1300}
def alleger():
    """Bas-polys ramenés au budget par pièce (réduction par fusion d'arêtes, proportionnelle) : le détail est dans les cartes cuites."""
    out = {}
    for k, cible in BUDGET_BP.items():
        noms = [n for n in ETAT['bp'].get(k, []) if bpy.data.objects.get(n)]; tot = sum(K.tris(bpy.data.objects[n]) for n in noms)
        if tot > cible:
            f = cible / tot
            for n in noms:
                o = bpy.data.objects[n]; t = K.tris(o)
                if t > 60: DT.reduire(o, max(24, int(t * f)))
        out[k] = (tot, sum(K.tris(bpy.data.objects[n]) for n in noms))
    return out
