"""Fantassin v22 : ÉPÉE REFAITE d'après `fantassin_refs_2026-11-27/epee_3_vues.png` (face / dos / profil) et `epee_3q_gros_plans.png`.
Décalque (cloud : `v22_trace_epee.py`) -> `v22_epee_decalque.json` + masques de lueur. Échelle : diamètre de la poignée (46 px) =
31 mm (rayon 15,5 mm = rayon du poing fermé, `v22_poing`) -> Es = 0,674 mm/px, épée 1,05 m, lame 9,9 cm de large, 1,55 cm d'épaisseur.
Repère LOCAL de l'épée (objets à l'origine, matrice identité) : +Y vers la pointe, +X vers l'arête A (haut de la vue de face),
+Z = face avant (vue de face), origine = centre du poing sur l'axe (x image = XG).
Haut-poly : lame d'obsidienne FACETTÉE (section à arête centrale + biseaux, cassures de contour gardées), écailles cristallines
(cellules de Voronoï inclinées une à une + sillons), éclair turquoise décalqué (sillon + attribut `lum`) + ramifications ;
fourreau et plaques de pierre imbriquées (face et dos, 2 ailerons) ; garde en T de laiton (barre, chapeaux en équerre, traverses
avant / arrière), contre-garde noire en 3 blocs, collier, 2 viroles rivetées, bague, poignée enroulée en spirale, pommeau riveté.
    import v22_epee as EP ; EP.lame() ; EP.pierre() ; EP.garde() ; EP.poignee() ; EP.rivets() ; EP.bas_poly()
"""
import bpy, bmesh, math, os, json, numpy as np
from mathutils import Vector, Matrix, noise
from mathutils.kdtree import KDTree
import v22pc as K, v18_detail as DT, v20_correctifs as CO

HP, BP = 'V22_HP', 'V22_BP'
J = json.load(open(os.path.join(K.S, 'v22_epee_decalque.json'), encoding='utf-8'))
Es = J['Es']; XG = 1703.0; AXF, AXD = J['axe']['face'], J['axe']['dos']
ETAT = dict(hp=[], bp=[])
def L(x, v, w=0.0):
    """Pixels (x le long de l'épée, v vers l'arête A, w vers la face avant) -> repère local (m)."""
    x = np.asarray(x, 'f8'); v = np.asarray(v, 'f8'); w = np.asarray(w, 'f8') * np.ones_like(x)
    return np.column_stack([v * Es, (XG - x) * Es, w * Es])
def _note(o, bas=False):
    l = ETAT['bp' if bas else 'hp']
    if o.name not in l: l.append(o.name)
    return o
def _img(nom):
    im = bpy.data.images.load(os.path.join(K.S, nom), check_existing=True); a = np.array(im.pixels[:], 'f4').reshape(im.size[1], im.size[0], im.channels)
    return a[::-1, :, 0]          # ligne 0 = haut de l'image
def _ech(M, px, py):
    h, w = M.shape; i = np.clip(np.round(py).astype(int), 0, h - 1); j = np.clip(np.round(px).astype(int), 0, w - 1)
    ok = (px >= 0) & (px < w) & (py >= 0) & (py < h); return np.where(ok, M[i, j], 0.0)
def ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def _attr(o, nom, f): CO._attr(o, nom, np.asarray(f, 'f8'))
def _fis(o, f):
    ca = o.data.color_attributes.get('fis') or o.data.color_attributes.new('fis', 'FLOAT_COLOR', 'POINT')
    f = np.clip(f, 0, 1); ca.data.foreach_set('color', np.column_stack([f, f, f, np.ones(len(f))]).astype('f4').ravel())
def _nrm(o, P):
    o.data.update(); Q = K.wco(o); N = K.normals(o); kd = KDTree(len(Q))
    for i, q in enumerate(Q): kd.insert(q, i)
    kd.balance(); return N[[kd.find(p)[1] for p in P]]

# ------------------------------------------------------------------ matières (reprennent les matières v20 : turquoise identique)
def _couleurs(m, table):
    for n in m.node_tree.nodes:
        if n.name in table:
            for i, c in zip([i for i in n.inputs if i.type == 'RGBA' and not i.is_linked], table[n.name]): i.default_value = (*c, 1)
def matieres():
    """M22_LAME (obsidienne bleu sombre, liserés cyan des écailles, lueur turquoise IDENTIQUE aux autres pièces : (0 ; 0,8 ; 0,72)),
    M22_LAITON (laiton patiné plus sombre / olive que M19, comme la planche) ; pierre, poignée : matières v20."""
    for src, dst in (('M20_LAME', 'M22_LAME'), ('M19_LAITON', 'M22_LAITON')):
        if not bpy.data.materials.get(dst): m = bpy.data.materials[src].copy(); m.name = dst
    _couleurs(bpy.data.materials['M22_LAME'], {'Mélanger': [(0.006, 0.026, 0.045), (0.014, 0.062, 0.095)], 'Mélanger.002': [(0.06, 0.30, 0.38)],
                                               'Mélanger.003': [(0.012, 0.095, 0.130)], 'Mélanger.004': [(0.0, 0.11, 0.15)], 'Mélanger.006': [(0.0, 0.16, 0.15)]})
    _couleurs(bpy.data.materials['M22_LAITON'], {'Mélanger': [(0.15, 0.115, 0.05), (0.29, 0.23, 0.10)], 'Mélanger.002': [(0.52, 0.44, 0.25)],
                                                 'Mélanger.003': [(0.21, 0.17, 0.08)]})
    b = next(n for n in bpy.data.materials['M22_LAME'].node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Emission Strength'].default_value = 4.0
    return [n for n in ('M22_LAME', 'M20_PIERRE', 'M22_LAITON', 'M20_POIGNEE') if bpy.data.materials.get(n)]

# ------------------------------------------------------------------ LAME
def _chaines():
    P = np.array(J['lame'], 'f8'); k = int(np.argmin(np.abs(P[:, 0] - 1490) + np.abs(P[:, 1] - 72)))
    haut = P[:k + 1]; bas = np.vstack([P[k + 1:][::-1], P[:1]])
    return haut[np.argsort(haut[:, 0])], bas[np.argsort(bas[:, 0])]
def demi_ep(x):
    """Demi-épaisseur (px) relevée sur la vue de profil : 11,5 px sur toute la lame, effilée vers la pointe (x 307 -> 520)."""
    return 0.6 + 10.9 * ss(307, 540, x) ** 0.8
def hauteur(x, v, seed=0):
    """Section FACETTÉE : arête centrale (milieu des deux arêtes), plan à faible pente jusqu'à 58 % de la demi-largeur, puis biseau
    franc jusqu'au tranchant (10 % de l'épaisseur)."""
    ht, bs = _chaines(); vt = np.interp(x, ht[:, 0], ht[:, 1]); vb = np.interp(x, bs[:, 0], bs[:, 1]); vr = (vt + vb) / 2
    hw = np.where(v >= vr, np.maximum(vt - vr, 1e-3), np.maximum(vr - vb, 1e-3)); s = np.clip(np.abs(v - vr) / hw, 0, 1)
    k = 0.58 + 0.04 * (seed % 2); f = np.where(s < k, 1 - 0.22 * s / k, (1 - 0.22) + (0.10 - 0.78) * (s - k) / (1 - k))
    return demi_ep(x) * f, s
def _rameaux(core, seed, n=14):
    """Ramifications procédurales de l'éclair (marches aléatoires depuis le cœur décalqué), en pixels du masque."""
    rng = np.random.default_rng(seed); ys, xs = np.nonzero(core > 0.5); out = np.zeros_like(core)
    if len(xs) == 0: return out
    h, w = core.shape; yy, xx = np.mgrid[-3:4, -3:4]; disque = np.exp(-(xx ** 2 + yy ** 2) / 2.2)
    for _ in range(n):
        i = rng.integers(len(xs)); x, y = float(xs[i]), float(ys[i]); a = rng.choice([-1, 1]) * rng.uniform(0.5, 1.2) + (math.pi if rng.random() < 0.5 else 0)
        larg = 1.0
        for st in range(int(rng.integers(5, 13))):
            a += rng.normal(0, 0.45); x += 5.5 * math.cos(a); y += 5.5 * math.sin(a); larg *= 0.9
            for t in np.linspace(0, 1, 6):
                xi, yi = int(round(x - 5.5 * math.cos(a) * (1 - t))), int(round(y - 5.5 * math.sin(a) * (1 - t)))
                if 3 <= xi < w - 3 and 3 <= yi < h - 3: out[yi - 3:yi + 4, xi - 3:xi + 4] = np.maximum(out[yi - 3:yi + 4, xi - 3:xi + 4], disque * larg)
    return out
def lame(pas=0.0007, cellule=0.014):
    """Haut-poly de la lame (deux faces + tranchants), ~ 2 x 140 k sommets."""
    matieres(); K.coll(HP)
    C = np.array(J['lame'], 'f8'); C2 = np.column_stack([C[:, 1] * Es, (XG - C[:, 0]) * Es])
    V, F = DT.prisme(C2, 1.0, (), pas_bord=0.0012, pas_int=pas, usure=0.0, seed=3)
    n = len(V) // 2; a, b = V[:n, 0], V[:n, 1]; x = XG - b / Es; v = a / Es
    out = []
    for face, sg, nom_m, y_of, sd in (('face', 1, 'v22_epee_face', lambda v: AXF - v, 11), ('dos', -1, 'v22_epee_dos', lambda v: AXD + v - 282, 29)):
        h, s = hauteur(x, v, sd)
        # écailles cristallines : cellules inclinées (plan propre à chaque cellule) + sillons aux joints
        P3 = np.column_stack([a, b, np.zeros(n)]); kd = DT.graines(P3.min(0) - 0.01, P3.max(0) + 0.01, cellule, sd); e, cid = DT.voronoi(P3, kd, 0.0015)
        g = np.array([(noise.noise(Vector((c * 0.31, 1.7, sd))), noise.noise(Vector((c * 0.27, 5.1, sd)))) for c in cid]) * 0.11
        cen = np.array([kd.find(Vector(p))[0][:2] for p in P3])
        tilt = ((P3[:, :2] - cen) * g).sum(1)
        groove = -0.00032 * (1 - np.clip(e / 0.00045, 0, 1)) ** 1.5
        # éclair : cœur (sillon) + halo (lueur) décalqués, + ramifications
        cm = _img(nom_m + '_coeur.png'); lm = _img(nom_m + '_lum.png'); ram = _rameaux(cm, sd)
        px = x - 300.0; py = y_of(v); coeur = np.maximum(_ech(cm, px, py), 0.7 * _ech(ram, px, py)); lum = np.maximum(np.maximum(coeur, 0.35 * _ech(lm, px, py)), 0.45 * _ech(ram, px, py))
        coeur *= ss(0.0, 0.15, 1 - s)
        z = sg * (h * Es + (tilt + groove) * ss(0.02, 0.2, 1 - s) - 0.0011 * coeur)
        out.append((z, np.clip(lum, 0, 1), np.clip(1 - e / 0.0006, 0, 1) * ss(0.0, 0.2, 1 - s)))
    V[:n, 2] = out[0][0]; V[n:, 2] = out[1][0]
    o = DT.objet('W22_LAME_HP', V, F, 'M22_LAME', HP); _note(o)
    _attr(o, 'lum', np.r_[out[0][1], out[1][1]]); _attr(o, 'bas', np.zeros(2 * n)); _attr(o, 'doub', np.zeros(2 * n)); _fis(o, np.r_[out[0][2], out[1][2]])
    for p in o.data.polygons: p.use_smooth = False
    return dict(lame=K.tris(o), sommets=len(o.data.vertices))

# ------------------------------------------------------------------ PIERRE (fourreau + plaques imbriquées + ailerons)
def _plaque(nom, poly_xv, z0, ep, sg, seed, couche=0):
    C = np.asarray(poly_xv, 'f8'); C2 = np.column_stack([C[:, 1] * Es, (XG - C[:, 0]) * Es])
    if DT_aire(C2) < 0: C2 = C2[::-1]
    V, F = DT.prisme(C2, ep, (), pas_bord=0.002, pas_int=0.004, usure=0.0008, seed=seed, bombe=0.0012)
    V[:, 2] = sg * (V[:, 2] + z0)
    if sg < 0: F = [f[::-1] for f in F]
    o = DT.objet(nom, V, F, 'M20_PIERRE', HP); DT.biseau(o, 0.0014, 1, 25); DT.remailler(o, 0.0006)
    DT.relief(o, lambda Q, o=o: _nrm(o, Q), cellule=0.016, prof=0.0008, larg=0.0008, bombe=0.0004, cellule2=0.0065, prof2=0.0003,
              eclats=0.0012, grain=0.00007, seed=seed, distord=0.0018)
    nv = len(o.data.vertices); _attr(o, 'var', np.full(nv, 0.48 + 0.08 * ((seed * 7) % 5) / 4)); _attr(o, 'lum', np.zeros(nv)); _attr(o, 'bord', np.zeros(nv))
    DT.reduire(o, 45000); return _note(o)
def DT_aire(C): return 0.5 * np.sum(C[:, 0] * np.roll(C[:, 1], -1) - np.roll(C[:, 0], -1) * C[:, 1])
def pierre():
    K.coll(HP); out = {}; ez = demi_ep(1300) * Es
    # fourreau : un bloc traversant (les deux faces) qui cache le talon de la lame
    C = np.array(J['fourreau'], 'f8'); C2 = np.column_stack([C[:, 1] * Es, (XG - C[:, 0]) * Es]); C2 = C2 if DT_aire(C2) > 0 else C2[::-1]
    t = ez + 0.0026; V, F = DT.prisme(C2, 2 * t, (), pas_bord=0.002, pas_int=0.004, usure=0.0005, seed=5); V[:, 2] -= t
    o = DT.objet('W22_FOURREAU_HP', V, F, 'M20_PIERRE', HP); DT.biseau(o, 0.0016, 1, 25); DT.remailler(o, 0.0006)
    DT.relief(o, lambda Q, o=o: _nrm(o, Q), cellule=0.012, prof=0.0005, larg=0.0007, bombe=0.0002, cellule2=0.005, prof2=0.0002, eclats=0.001, grain=0.00007, seed=5)
    nv = len(o.data.vertices); _attr(o, 'var', np.full(nv, 0.30)); _attr(o, 'lum', np.zeros(nv)); _attr(o, 'bord', np.zeros(nv)); DT.reduire(o, 50000); _note(o)
    out['fourreau'] = K.tris(o); z1 = t
    couches = {'FA1': (z1, 0.0042), 'FA2': (z1 + 0.0016, 0.0044), 'FB': (z1, 0.0046), 'FC': (z1 + 0.0008, 0.0050),
               'DA': (z1, 0.0044), 'DB': (z1 + 0.0014, 0.0046), 'DC': (z1 + 0.0006, 0.0050)}
    for k, (vue, plaques) in enumerate(J['plaques'].items()):
        sg = 1 if vue == 'face' else -1
        for i, (nom, poly) in enumerate(plaques.items()):
            P = np.array(poly, 'f8'); v = AXF - P[:, 1] if vue == 'face' else P[:, 1] - AXD
            z0, ep = couches[nom]; o = _plaque('W22_PIERRE_%s_HP' % nom, np.column_stack([P[:, 0], v]), z0, ep, sg, 40 + 7 * i + 3 * k)
            out[nom] = K.tris(o)
    return out

# ------------------------------------------------------------------ GARDE, CONTRE-GARDE, COLLIER
def boite(nom, x0, x1, v0, v1, w0, w1, mat, chanfrein=0.0018, segs=2, relief=True, seed=1):
    lo = L([x1], [v0], [w0])[0]; hi = L([x0], [v1], [w1])[0]; c = (lo + hi) / 2; d = np.abs(hi - lo) / 2
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=2.0); K.remove(nom); me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free()
    for vx in me.vertices: vx.co = Vector(np.array(vx.co) * d + c)
    o = bpy.data.objects.new(nom, me); K.coll(HP).objects.link(o); me.materials.append(bpy.data.materials[mat])
    DT.biseau(o, chanfrein, segs, 30); DT.remailler(o, 0.0005)
    if relief:
        DT.relief(o, lambda Q, o=o: _nrm(o, Q), cellule=0.02, prof=0.00012, larg=0.0007, bombe=0.0, cellule2=0.006, prof2=0.0001,
                  eclats=0.0009, grain=0.00006, seed=seed, distord=0.002)
    DT.reduire(o, 30000); return _note(o)
def garde():
    G = J['garde']; K.coll(HP); out = {}
    x0, x1, h, w = G['barre']; out['barre'] = K.tris(boite('W22_GARDE_BARRE_HP', x0, x1, -100, 88, -w, w, 'M22_LAITON', seed=2))
    x0, x1, (va, vb), w = G['chapeau_h']; out['chap_h'] = K.tris(boite('W22_GARDE_CHAP_H_HP', x0, x1, min(va, vb), max(va, vb), -w, w, 'M22_LAITON', 0.0022, seed=3))
    # équerre du chapeau haut : lèvre qui retombe côté lame (planche 3/4)
    out['eq_h'] = K.tris(boite('W22_GARDE_EQ_H_HP', 1488, 1498, 104, 133, -44, 44, 'M22_LAITON', 0.0014, seed=4))
    x0, x1, (va, vb), w = G['chapeau_b']; out['chap_b'] = K.tris(boite('W22_GARDE_CHAP_B_HP', x0, x1, min(va, vb), max(va, vb), -w, w, 'M22_LAITON', 0.0022, seed=5))
    out['eq_b'] = K.tris(boite('W22_GARDE_EQ_B_HP', 1488, 1498, -133, -96, -44, 44, 'M22_LAITON', 0.0014, seed=6))
    x0, x1, (va, vb), (wa, wb) = G['traverse']
    out['trav_av'] = K.tris(boite('W22_GARDE_TRAV_AV_HP', x0, x1, va, vb, wa, wb, 'M22_LAITON', 0.0016, seed=7))
    out['trav_ar'] = K.tris(boite('W22_GARDE_TRAV_AR_HP', x0, x1, -vb, -va, -wb, -wa, 'M22_LAITON', 0.0016, seed=8))
    x0, x1, h, w = G['contre']
    for i, (va, vb) in enumerate(((-h, -37), (-35, 35), (37, h))):
        out['contre%d' % i] = K.tris(boite('W22_CONTRE_%d_HP' % i, x0, x1, va, vb, -w + 2 * (i == 1), w - 2 * (i == 1), 'M20_POIGNEE', 0.0016, seed=10 + i))
    x0, x1, h, w = G['collier']; out['collier'] = K.tris(boite('W22_COLLIER_HP', x0, x1, -h, h, -w, w, 'M20_POIGNEE', 0.0055, 1, seed=13))
    return out

# ------------------------------------------------------------------ PIÈCES DE RÉVOLUTION
def tour(nom, x0, x1, rfun, mat, nseg=64, nx=40, chanfrein=0.0, relief=False, seed=1):
    xs = np.linspace(x0, x1, nx); V = []; F = []
    for i, x in enumerate(xs):
        for j in range(nseg):
            th = 2 * math.pi * j / nseg; r = rfun(x, th); V.append(L([x], [r * math.cos(th)], [r * math.sin(th)])[0])
    for i in range(nx - 1):
        for j in range(nseg): j2 = (j + 1) % nseg; F.append([i * nseg + j, i * nseg + j2, (i + 1) * nseg + j2, (i + 1) * nseg + j])
    V.append(L([x0], [0], [0])[0]); V.append(L([x1], [0], [0])[0]); a, b = len(V) - 2, len(V) - 1
    F += [[a, (j + 1) % nseg, j] for j in range(nseg)]; F += [[b, (nx - 1) * nseg + j, (nx - 1) * nseg + (j + 1) % nseg] for j in range(nseg)]
    o = K.mesh_obj(nom, np.array(V), F, mat, HP, smooth=True)
    bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free()
    if chanfrein: DT.biseau(o, chanfrein, 3, 30)
    if relief:
        DT.remailler(o, 0.0004)
        DT.relief(o, lambda Q, o=o: _nrm(o, Q), cellule=0.016, prof=0.0001, larg=0.0006, eclats=0.0006, grain=0.00005, seed=seed)
        DT.reduire(o, 40000)
    return _note(o)
def poignee():
    G = J['garde']; out = {}
    x0, x1, r = G['virole1']; out['virole1'] = K.tris(tour('W22_VIROLE1_HP', x0, x1, lambda x, t: r - 1.2 * ss(x1 - 3, x1, x) - 1.2 * (1 - ss(x0, x0 + 3, x)), 'M22_LAITON', relief=True, seed=21))
    x0, x1, r = G['bague']; out['bague'] = K.tris(tour('W22_BAGUE_HP', x0, x1, lambda x, t: r - 1.0 * (1 - ss(x0, x0 + 4, x)) - 1.0 * ss(x1 - 4, x1, x), 'M20_POIGNEE', relief=True, seed=22))
    # poignée : lanière enroulée en spirale (pas 30 px, chaque tour chevauche le précédent : marche de 1,3 mm), fil de reprise
    x0, x1, r = G['poignee']; pas = 30.0
    def rg(x, th):
        ph = ((x - x0) / pas + th / (2 * math.pi)) % 1.0; marche = 1.9 * ph ** 0.6 - 0.6 * ss(0.92, 1.0, ph)
        return r - 0.8 + marche - 1.2 * (1 - ss(x0, x0 + 4, x)) - 1.2 * ss(x1 - 4, x1, x) + 0.25 * math.sin(th * 3 + x * 0.21)
    o = tour('W22_POIGNEE_HP', x0, x1, rg, 'M20_POIGNEE', nseg=96, nx=260); out['poignee'] = K.tris(o)
    ph = np.array([((XG - p[1] / Es - x0) / pas + math.atan2(p[2], p[0]) / (2 * math.pi)) % 1.0 for p in K.co(o)]); _fis(o, 0.5 * ss(0.85, 0.98, ph))
    x0, x1, r = G['virole2']; out['virole2'] = K.tris(tour('W22_VIROLE2_HP', x0, x1, lambda x, t: r - 0.8 * (1 - ss(x0, x0 + 2, x)) - 0.8 * ss(x1 - 2, x1, x), 'M22_LAITON', relief=True, seed=23))
    x0, x1, r = G['pommeau']
    def rp(x, th):
        return r - 1.6 * (1 - ss(x0, x0 + 4, x)) - 2.2 * ss(x1 - 5, x1, x) - 0.9 * math.exp(-((x - (x0 + 9)) / 1.4) ** 2)
    out['pommeau'] = K.tris(tour('W22_POMMEAU_HP', x0, x1, rp, 'M22_LAITON', nseg=72, nx=60, relief=True, seed=24))
    return out
def rivets():
    G = J['garde']; R = J['rivets']; poses = []
    def pose(x, v, w, n, t): poses.append((L([x], [v], [w])[0], np.asarray(n, 'f8'), np.asarray(t, 'f8')))
    wb, wc = G['barre'][3], G['chapeau_h'][3]
    for (x, y) in R['barre']:
        v = AXF - y; w = wc if (v > 86 or v < -65) else wb
        for sg in (1, -1): pose(x, v, sg * (w + 0.4), (0, 0, sg), (0, 1, 0))
    for (x, y) in R['traverse']:
        for sg in (1, -1): pose(x, sg * (AXF - y), sg * (G['traverse'][3][1] + 0.4), (0, 0, sg), (0, 1, 0))
    for (x, w) in R['bout']:
        pose(x, 133.4, w, (1, 0, 0), (0, 1, 0)); pose(x, -133.4, w, (-1, 0, 0), (0, 1, 0))
    for nom, rr in (('virole1', 33.2), ('virole2', 25.7), ('pommeau', 34.0)):
        x0, x1, r = G[nom]; xm = (x0 + x1) / 2 + (3 if nom == 'pommeau' else 0); nb = 6 if nom == 'pommeau' else 4
        for k in range(nb):
            th = 2 * math.pi * (k + 0.5) / nb; pose(xm, rr * math.cos(th), rr * math.sin(th), (math.cos(th), 0, math.sin(th)), (0, 1, 0))
    x1 = G['pommeau'][1]; pose(x1 + 0.2, 0, 0, (0, -1, 0), (1, 0, 0))
    o = DT.semer('W22_RIVETS_HP', DT.dome(4.0 * Es, 2.4 * Es, 16, 6, collerette=0.0008), poses, 'M22_LAITON', HP); _note(o)
    trous = []
    for (x, y) in R['trous']:
        for sg in (1, -1): trous.append((L([x], [AXF - y], [sg * (wb + 0.3)])[0], np.array([0, 0, sg], 'f8'), np.array([0, 1, 0], 'f8')))
    p = DT.semer('W22_TROUS_HP', DT.dome(2.2 * Es, 0.5 * Es, 10, 3), trous, 'M20_POIGNEE', HP); _note(p)
    return dict(rivets=len(poses), trous=len(trous))

# ------------------------------------------------------------------ BAS-POLY (cuit ensuite depuis le haut-poly)
from mathutils.geometry import delaunay_2d_cdt
def _cdt(pts2, contour_n):
    """Triangulation contrainte : les contour_n premiers points forment le contour fermé ; les autres sont intérieurs."""
    E = [(k, (k + 1) % contour_n) for k in range(contour_n)]
    vo, eo, fo, *_ = delaunay_2d_cdt([Vector(p) for p in pts2], E, [], 0, 1e-9)
    V2 = np.array([tuple(v) for v in vo]); C = np.asarray(pts2[:contour_n]); T = []
    for f in fo:
        c = V2[list(f)].mean(0)
        if DT.dans(c[None], C)[0]:
            a, b, d = V2[f[0]], V2[f[1]], V2[f[2]]; T.append(list(f) if (b - a)[0] * (d - a)[1] - (b - a)[1] * (d - a)[0] > 0 else list(f)[::-1])
    return V2, T
def _prisme_bp(nom, C2, z_haut, z_bas, mat, interieur=(), fond=True):
    """Prisme bas-poly : dessus à z_haut(a, b) (fonction ou constante), dessous à z_bas, flancs ; contour C2 (m) sens direct."""
    C2 = np.asarray(C2, 'f8'); C2 = C2 if DT_aire(C2) > 0 else C2[::-1]; n = len(C2)
    V2, T = _cdt(list(map(tuple, C2)) + [tuple(p) for p in interieur], n); m = len(V2)
    zh = z_haut(V2) if callable(z_haut) else np.full(m, z_haut); zb = z_bas(V2) if callable(z_bas) else np.full(m, z_bas)
    V = np.vstack([np.column_stack([V2, zh]), np.column_stack([V2, zb])]); F = [f for f in T]
    if fond: F += [[i + m for i in f[::-1]] for f in T]
    idx = [int(np.argmin(np.linalg.norm(V2 - c, axis=1))) for c in C2]
    for k in range(n): a, b = idx[k], idx[(k + 1) % n]; F.append([b, a, a + m, b + m])
    o = K.mesh_obj(nom, V, F, mat, BP, smooth=False); return _note(o, True)
def _boite_bp(nom, x0, x1, v0, v1, w0, w1, mat):
    lo = L([x1], [v0], [w0])[0]; hi = L([x0], [v1], [w1])[0]; c = (lo + hi) / 2; d = np.abs(hi - lo) / 2
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=2.0); K.remove(nom); me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free()
    for vx in me.vertices: vx.co = Vector(np.array(vx.co) * d + c)
    o = bpy.data.objects.new(nom, me); K.coll(BP).objects.link(o); me.materials.append(bpy.data.materials[mat]); return _note(o, True)
def _tour_bp(nom, x0, x1, r_list, mat, nseg=12, caps=(True, True)):
    """Révolution bas-poly : r_list = [(x, r), ...] (px)."""
    V = []; F = []
    for (x, r) in r_list:
        for j in range(nseg): th = 2 * math.pi * (j + 0.5) / nseg; V.append(L([x], [r * math.cos(th)], [r * math.sin(th)])[0])
    nr = len(r_list)
    for i in range(nr - 1):
        for j in range(nseg): j2 = (j + 1) % nseg; F.append([i * nseg + j, i * nseg + j2, (i + 1) * nseg + j2, (i + 1) * nseg + j])
    if caps[0]: F.append(list(range(nseg))[::-1])
    if caps[1]: F.append([(nr - 1) * nseg + j for j in range(nseg)])
    o = K.mesh_obj(nom, np.array(V), F, mat, BP, smooth=True)
    bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free()
    return _note(o, True)
def bas_poly():
    K.coll(BP); ETAT['bp'] = []; G = J['garde']; out = {}
    # lame : contour décalqué + points de l'arête centrale et des lignes de biseau (58 %) -> facettes exactes
    C = np.array(J['lame'], 'f8'); ht, bs = _chaines(); xs = np.arange(330, 1485, 45.0); inter = []
    for x in xs:
        vt = np.interp(x, ht[:, 0], ht[:, 1]); vb = np.interp(x, bs[:, 0], bs[:, 1]); vr = (vt + vb) / 2
        for f in (0.0, 0.58, -0.58):
            v = vr + f * ((vt - vr) if f > 0 else (vr - vb)); inter.append(((v) * Es, (XG - x) * Es))
    C2 = np.column_stack([C[:, 1] * Es, (XG - C[:, 0]) * Es])
    def zf(V2, sg):
        x = XG - V2[:, 1] / Es; v = V2[:, 0] / Es; h, s = hauteur(x, v, 11 if sg > 0 else 29); return sg * h * Es
    o = _prisme_bp('W22_LAME_BP', C2, lambda V2: zf(V2, 1), lambda V2: zf(V2, -1), 'M22_LAME', interieur=inter); out['lame'] = K.tris(o)
    ez = demi_ep(1300) * Es; t = ez + 0.0026
    Cf = np.array(J['fourreau'], 'f8'); o = _prisme_bp('W22_FOURREAU_BP', np.column_stack([Cf[:, 1] * Es, (XG - Cf[:, 0]) * Es]), t, -t, 'M20_PIERRE'); out['fourreau'] = K.tris(o)
    couches = {'FA1': (t, 0.0042), 'FA2': (t + 0.0016, 0.0044), 'FB': (t, 0.0046), 'FC': (t + 0.0008, 0.0050), 'DA': (t, 0.0044), 'DB': (t + 0.0014, 0.0046), 'DC': (t + 0.0006, 0.0050)}
    for vue, plaques in J['plaques'].items():
        sg = 1 if vue == 'face' else -1
        for nom, poly in plaques.items():
            P = np.array(poly, 'f8'); v = AXF - P[:, 1] if vue == 'face' else P[:, 1] - AXD; z0, ep = couches[nom]
            o = _prisme_bp('W22_PIERRE_%s_BP' % nom, np.column_stack([v * Es, (XG - P[:, 0]) * Es]), sg * (z0 + ep + 0.0008), sg * (z0 - 0.0004), 'M20_PIERRE', fond=False)
            if sg < 0:
                for p in o.data.polygons: p.flip()
            out[nom] = K.tris(o)
    x0, x1, h, w = G['barre']; _boite_bp('W22_GARDE_BARRE_BP', x0, x1, -100, 88, -w, w, 'M22_LAITON')
    x0, x1, (va, vb), w = G['chapeau_h']; _boite_bp('W22_GARDE_CHAP_H_BP', x0, x1, va, vb, -w, w, 'M22_LAITON')
    _boite_bp('W22_GARDE_EQ_H_BP', 1488, 1498, 104, 133, -44, 44, 'M22_LAITON')
    x0, x1, (va, vb), w = G['chapeau_b']; _boite_bp('W22_GARDE_CHAP_B_BP', x0, x1, vb, va, -w, w, 'M22_LAITON')
    _boite_bp('W22_GARDE_EQ_B_BP', 1488, 1498, -133, -96, -44, 44, 'M22_LAITON')
    x0, x1, (va, vb), (wa, wb) = G['traverse']; _boite_bp('W22_GARDE_TRAV_AV_BP', x0, x1, va, vb, wa, wb + 0.6, 'M22_LAITON'); _boite_bp('W22_GARDE_TRAV_AR_BP', x0, x1, -vb, -va, -wb - 0.6, -wa, 'M22_LAITON')
    x0, x1, h, w = G['contre']; _boite_bp('W22_CONTRE_BP', x0, x1, -h, h, -w, w, 'M20_POIGNEE')
    x0, x1, h, w = G['collier']; o = _boite_bp('W22_COLLIER_BP', x0, x1, -h, h, -w, w, 'M20_POIGNEE'); DT.biseau(o, 0.0045, 1, 30)
    x0, x1, r = G['virole1']; _tour_bp('W22_VIROLE1_BP', x0, x1, [(x0, r - 1), (x0 + 2, r), (x1 - 2, r), (x1, r - 1)], 'M22_LAITON')
    x0, x1, r = G['bague']; _tour_bp('W22_BAGUE_BP', x0, x1, [(x0, r), (x1, r)], 'M20_POIGNEE', caps=(False, False))
    x0, x1, r = G['poignee']; _tour_bp('W22_POIGNEE_BP', x0, x1, [(x0, r), ((2 * x0 + x1) / 3, r + 0.6), ((x0 + 2 * x1) / 3, r + 0.6), (x1, r)], 'M20_POIGNEE', caps=(False, False))
    x0, x1, r = G['virole2']; _tour_bp('W22_VIROLE2_BP', x0, x1, [(x0, r), (x1, r)], 'M22_LAITON', caps=(False, False))
    x0, x1, r = G['pommeau']; _tour_bp('W22_POMMEAU_BP', x0, x1, [(x0, r - 1.6), (x0 + 3, r), (x1 - 4, r), (x1, r - 2.4)], 'M22_LAITON', nseg=16)
    for n in ETAT['bp']:
        ob = bpy.data.objects[n]; bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.to_mesh(ob.data); bm.free()
    out['total'] = sum(K.tris(bpy.data.objects[n]) for n in ETAT['bp']); return out
