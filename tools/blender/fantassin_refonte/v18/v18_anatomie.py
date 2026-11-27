"""Fantassin v18 : anatomie ATHLÉTIQUE (nageur / coureur : fin, nerveux, rapide), refaite depuis la base Blender Studio Human Base
Meshes v1.4.1 (`GEO-body_male_realistic`, CC0) — PAS depuis le corps héroïque v17 (jugé « bodybuilder / colosse » par Juan David).
Le champ v17 (épaules +2,6 cm, deltoïdes +17 %, avant-bras +16 %, pectoraux, trapèzes +1,6 cm, cuisses, mollets) est remplacé par
un champ qui affine : bras longs et secs (biceps modeste, avant-bras nerveux), taille fine, cuisses et mollets secs, cou long sans
gros trapèzes, épaules larges mais pas massives. Le multirésolution (niveau 3, sculpt d'origine : tendons, clavicules, abdominaux)
suit le maillage de base (déplacements en espace tangent). Tête v16 validée (`T16`) intouchée, cousue sur le même anneau (z = 152 cm).
Repère : mètres, -y = avant, +x = gauche du personnage (côté épaulière / visage consumé).
Chaîne : `charger(neuf=True)` -> `athletique()` -> `v17_anatomie.cou(o)` -> `mesures()`.
"""
import bpy, numpy as np
import v18pc as K
import v17_anatomie as A
from v17_anatomie import ss, bosse, _seg, J

SC = A.SC
# réglages (fractions de rayon local ; distances en m avant échelle)
REG = dict(epaule=0.010,          # sortie latérale du bras (v17 : 0,026)
           deltoide=0.03, bras=-0.08, biceps=-0.10, triceps=-0.06, coude=-0.06,
           avbras_haut=-0.02, avbras_bas=-0.10, poignet=-0.06, main=1.0,
           taille=-0.07, flancs=-0.05, pec=0.003, trap=-0.006, dorsaux=0.004,
           cuisse=-0.07, mollet=-0.06, genou=-0.03)

def charger(nom='HBM18', neuf=False):
    """HBM18 = copie neuve de GEO-body_male_realistic (multires niveau 3) ; sommets d'origine gardés dans o['P0']."""
    if neuf: K.remove(nom)
    o = bpy.data.objects.get(nom)
    if o is None:
        with bpy.data.libraries.load(K.HBM) as (src, dst): dst.objects = ['GEO-body_male_realistic']
        o = dst.objects[0]; o.name = nom; K.coll('V18').objects.link(o)
    o.parent = None; o.location = (0, 0, 0); o.rotation_euler = (0, 0, 0); o.scale = (1, 1, 1)
    if 'P0' not in o: o['P0'] = K.co(o).ravel().tolist()
    return o

_CENTRES = {}
SEGS = {'bras': ('epaule', 'coude'), 'avbras': ('coude', 'poignet')}
def centres(P0):
    """Ligne médiane RÉELLE de chaque segment de bras (centroïde des sections du maillage d'origine, côté +x, tous les 2 % de t) :
    l'axe articulaire J passe à 1,5 cm d'un bord et 8 cm de l'autre au biceps ; un gonflement radial autour de J déplace le bras
    au lieu de l'affiner (erreur du champ v17)."""
    Q = P0.copy(); Q = Q[Q[:, 0] > 0]; x, y, z = Q.T
    lo = 0.13 + 0.06 * (1 - ss(1.15, 1.28, z)); wb = ss(lo, lo + 0.05, x) * ss(0.70, 0.75, z)
    for nom, (a, b) in SEGS.items():
        t, d, r = _seg(Q, J[a], J[b]); ts = np.arange(-0.3, 1.31, 0.02); C = []
        for t0 in ts:
            m = (np.abs(t - t0) < 0.015) & (wb > 0.9) & (r < 0.09)
            C.append(Q[m].mean(0) if m.sum() >= 6 else np.full(3, np.nan))
        C = np.array(C); ok = ~np.isnan(C[:, 0])
        C = np.stack([np.interp(ts, ts[ok], C[ok, j]) for j in range(3)], 1); _CENTRES[nom] = (ts, C)
    return _CENTRES
def _seg_c(Q, nom):
    """(t, d, r) autour de la ligne médiane réelle ; t = paramètre articulaire."""
    a, b = SEGS[nom]; t, _, _ = _seg(Q, J[a], J[b]); ts, C = _CENTRES[nom]
    c = np.stack([np.interp(t, ts, C[:, j]) for j in range(3)], 1); u = np.asarray(J[b], 'f8') - np.asarray(J[a], 'f8'); u /= np.linalg.norm(u)
    d = Q - c; d = d - np.outer(d @ u, u); return t, d, np.linalg.norm(d, axis=1)

def champ(P, r=None):
    """Déplacement athlétique (repère HBM avant échelle). Symétrique en x."""
    r = dict(REG, **(r or {}))
    s = np.sign(P[:, 0]); s[s == 0] = 1; Q = P.copy(); Q[:, 0] = np.abs(Q[:, 0]); x, y, z = Q.T; D = np.zeros_like(P)
    lo = 0.13 + 0.06 * (1 - ss(1.15, 1.28, z)); w_bras = ss(lo, lo + 0.05, x) * ss(0.70, 0.75, z)
    # 1. épaules : sortie latérale modeste (largeur d'athlète, pas de colosse)
    w_ep = np.maximum(w_bras, ss(0.09, 0.17, x) * ss(1.12, 1.30, z)); D[:, 0] += r['epaule'] * w_ep
    # 2. bras : affinage radial autour de l'axe réel ; deltoïde rond mais compact, biceps / triceps modestes, coude net,
    #    avant-bras : masse haute gardée (brachio-radial), bas de l'avant-bras et poignet secs (tendons visibles au multires)
    t1, d1, r1 = _seg_c(Q, 'bras'); t2, d2, r2 = _seg_c(Q, 'avbras'); t3, d3, r3 = _seg(Q, J['poignet'], J['main'])
    av = (d1 @ np.array([0, -1.0, 0])) / np.maximum(r1, 1e-6)             # > 0 : face avant (biceps), < 0 : arrière (triceps)
    k1 = (1 + r['deltoide'] * bosse(t1, -0.25, 0.0, 0.18, 0.40) + r['bras'] * bosse(t1, 0.15, 0.35, 0.85, 1.0) + r['biceps'] * bosse(t1, 0.25, 0.45, 0.70, 0.95) * ss(-0.3, 0.4, av)
          + r['triceps'] * bosse(t1, 0.25, 0.45, 0.75, 0.95) * ss(0.3, -0.4, av) + r['coude'] * bosse(t1, 0.85, 0.97, 1.05, 1.1))
    k2 = 1 + r['avbras_haut'] * bosse(t2, -0.05, 0.10, 0.30, 0.50) + r['avbras_bas'] * bosse(t2, 0.35, 0.60, 0.85, 0.95) + r['poignet'] * ss(0.85, 1.0, t2)
    k3 = np.full_like(t3, r['main'])
    c1 = np.where((t1 > -0.3) & (t1 < 1.02), r1, 9); c2 = np.where((t2 > -0.02) & (t2 < 1.0), r2, 9); c3 = np.where((t3 > -0.02) & (t3 < 1.4), r3, 9)
    i = np.argmin(np.stack([c1, c2, c3]), 0); d = np.choose(i[:, None], [d1, d2, d3]); k = np.choose(i, [k1, k2, k3])
    D += d * (k - 1)[:, None] * w_bras[:, None]
    # 3. torse : taille fine (obliques), flancs, pectoraux discrets, grands dorsaux légers, trapèzes plus bas
    tor = (1 - w_bras)
    D[:, 0] += r['taille'] * x * bosse(z, 0.92, 1.02, 1.12, 1.22) * tor
    D[:, 1] += r['flancs'] * y * bosse(z, 0.92, 1.00, 1.10, 1.20) * tor
    D[:, 0] += r['dorsaux'] * ss(0.06, 0.15, x) * bosse(z, 1.14, 1.22, 1.28, 1.34) * tor
    pec = bosse(x, 0.01, 0.05, 0.12, 0.16) * bosse(z, 1.20, 1.27, 1.33, 1.38) * ss(-0.02, -0.07, y); D[:, 1] -= r['pec'] * pec
    trap = bosse(x, 0.04, 0.08, 0.12, 0.17) * bosse(z, 1.36, 1.40, 1.45, 1.50) * ss(-0.05, 0.0, y); D[:, 2] += r['trap'] * trap
    # 4. jambes sèches : cuisses et mollets affinés, genou net
    wj = (1 - ss(0.22, 0.27, x)) * (1 - ss(0.88, 0.97, z))
    tu, du, ru = _seg(Q, J['hanche'], J['genou']); tl, dl, rl = _seg(Q, J['genou'], J['cheville'])
    ku = 1 + r['cuisse'] * bosse(tu, 0.05, 0.25, 0.65, 0.92) + r['genou'] * bosse(tu, 0.9, 0.98, 1.05, 1.1)
    kl = 1 + r['mollet'] * bosse(tl, 0.05, 0.22, 0.45, 0.75)
    i = (tu > 1.0) | ((tl > 0.0) & (rl < ru)); d = np.where(i[:, None], dl, du); k = np.where(i, kl, ku)
    D += d * (k - 1)[:, None] * wj[:, None] * tor[:, None]
    D[:, 0] *= s; return D

def athletique(o=None, r=None):
    o = o or charger(); P0 = np.array(o['P0']).reshape(-1, 3); centres(P0); P = (P0 + champ(P0, r)) * SC; K.set_co(o, P); return float(P[:, 2].max())

def _boucle(bm, c, n, e1, e2):
    """Coupe le maillage par le plan (c, n) et mesure la boucle de coupe la plus proche de c : (profondeur, largeur, périmètre) cm."""
    import bmesh
    from mathutils import Vector
    b2 = bm.copy(); r = bmesh.ops.bisect_plane(b2, geom=b2.verts[:] + b2.edges[:] + b2.faces[:], plane_co=Vector(c), plane_no=Vector(n), dist=1e-6)
    E = [g for g in r['geom_cut'] if isinstance(g, bmesh.types.BMEdge)]; adj = {}
    for e in E:
        a_, b_ = e.verts; adj.setdefault(a_, []).append(b_); adj.setdefault(b_, []).append(a_)
    vu, best = set(), None
    for v in adj:
        if v in vu: continue
        comp, st = [], [v]; vu.add(v)
        while st:
            x = st.pop(); comp.append(np.array(x.co))
            for y in adj[x]:
                if y not in vu: vu.add(y); st.append(y)
        C = np.array(comp); dd = np.linalg.norm(C.mean(0) - c)
        if len(C) > 8 and (best is None or dd < best[0]): best = (dd, C)
    b2.free()
    if best is None: return None
    C = best[1] - c; per = 0.0
    ang = np.arctan2(C @ e2, C @ e1); C2 = C[np.argsort(ang)]; per = float(np.linalg.norm(np.diff(np.vstack([C2, C2[:1]]), axis=0), axis=1).sum())
    return round(float(np.ptp(C @ e1)) * 100, 1), round(float(np.ptp(C @ e2)) * 100, 1), round(per * 100, 1)

def section(bm, nom, t0, champ_=None):
    """Section du bras gauche au paramètre t0, plan perpendiculaire à l'axe passant par la ligne médiane réelle déplacée."""
    champ_ = champ_ or champ
    a, b = SEGS[nom]; ts, C = _CENTRES[nom]; c0 = np.array([np.interp(t0, ts, C[:, j]) for j in range(3)])
    c = (c0 + champ_(c0[None])[0]) * SC; u = np.asarray(J[b], 'f8') - np.asarray(J[a], 'f8'); u /= np.linalg.norm(u)
    e1 = np.cross(u, [0, 0, 1.0]); e1 /= np.linalg.norm(e1); e2 = np.cross(u, e1); return _boucle(bm, c, u, e1, e2)

def mesures(nom='HBM18', niveau=2, champ_=None):
    """Sections (cm) côté gauche : bras (profondeur avant-arrière, largeur, périmètre) par coupe plane du maillage évalué ;
    torse et jambes : largeur x et profondeur y d'une tranche horizontale (bras exclus)."""
    import bmesh
    o = bpy.data.objects[nom]; P = K.evalue(o, niveau); centres(np.array(o['P0']).reshape(-1, 3))
    mr = next((m for m in o.modifiers if m.type == 'MULTIRES'), None); old = mr.levels if mr else None
    if mr: mr.levels = niveau
    dg = bpy.context.evaluated_depsgraph_get(); dg.update(); oe = o.evaluated_get(dg); bm = bmesh.new(); bm.from_mesh(oe.to_mesh()); oe.to_mesh_clear()
    if mr: mr.levels = old
    bm.transform(o.matrix_world)
    m = {k: section(bm, s_, t, champ_) for k, (s_, t) in dict(deltoide=('bras', 0.12), biceps=('bras', 0.55), avbras=('avbras', 0.22),
                                                            avbras_bas=('avbras', 0.70), poignet=('avbras', 0.95)).items()}
    bm.free()
    for nm, z in (('pectoraux', 1.30), ('taille', 1.08), ('bassin', 0.95)):
        s_ = P[(np.abs(P[:, 2] - z * SC) < 0.004) & (np.abs(P[:, 0]) < 0.19)]; m[nm] = (round(float(np.ptp(s_[:, 0])) * 100, 1), round(float(np.ptp(s_[:, 1])) * 100, 1))
    for nm, z in (('cuisse', 0.75), ('mollet', 0.36)):
        s_ = P[(np.abs(P[:, 2] - z * SC) < 0.004) & (P[:, 0] > 0.02) & (P[:, 0] < 0.2)]; m[nm] = (round(float(np.ptp(s_[:, 0])) * 100, 1), round(float(np.ptp(s_[:, 1])) * 100, 1))
    m['hauteur'] = round(float(P[:, 2].max()) * 100, 1); return m
