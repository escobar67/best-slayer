"""Fantassin v17 : anatomie de base = Blender Studio Human Base Meshes v1.4.1 (`GEO-body_male_realistic`, CC0),
remodelée en proportions héroïques par un champ de déplacement spatial appliqué au maillage de base ; le multirésolution
(niveau 3, sculpt d'origine : muscles, tendons, clavicules, abdominaux) suit le maillage de base car ses déplacements sont
en espace tangent. Tête v16 validée (`T16`) intouchée : le cou du corps est cousu sur son anneau (z = 152 cm).

Repère : mètres, -y = avant, +x = gauche du personnage (côté épaulière / visage consumé).
Chaîne : `A.charger()` -> `A.heroique()` -> `A.cou()` -> `A.controle()`.
"""
import bpy, bmesh, numpy as np
import v17pc as K

SC = 1.028                                     # échelle globale : creux sus-sternal HBM 141 cm -> 145 cm (clavicules v15/v16)
# repères HBM (côté gauche, avant échelle), lus sur les sections du maillage
J = dict(epaule=(0.175, -0.01, 1.37), coude=(0.30, -0.01, 1.09), poignet=(0.38, -0.06, 0.86), main=(0.44, -0.11, 0.78),
         hanche=(0.095, 0.0, 0.90), genou=(0.125, 0.02, 0.48), cheville=(0.165, 0.06, 0.09))
ANNEAU_Z = 1.52                                # plan de l'anneau bas de T16 (138 sommets)
COU_Z = 1.505                                  # bord haut du cou du corps, 1,5 cm sous l'anneau (pont de raccord)

def ss(a, b, x):
    t = np.clip((np.asarray(x, 'f8') - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def bosse(x, a, b, c, d): return ss(a, b, x) * (1 - ss(c, d, x))
def _seg(P, a, b):
    a = np.asarray(a, 'f8'); b = np.asarray(b, 'f8'); u = b - a; L = np.linalg.norm(u); u = u / L
    t = (P - a) @ u; d = P - a - np.outer(t, u); return t / L, d, np.linalg.norm(d, axis=1)

def charger(neuf=False):
    """Ajoute HBM17 (copie locale de GEO-body_male_realistic, multires niveau 3) ; neuf=True : recharge depuis le bundle."""
    if neuf: K.remove('HBM17')
    o = bpy.data.objects.get('HBM17')
    if o is None:
        with bpy.data.libraries.load(K.HBM) as (src, dst): dst.objects = ['GEO-body_male_realistic']
        o = dst.objects[0]; o.name = 'HBM17'; K.coll().objects.link(o)
    o.parent = None; o.location = (0, 0, 0); o.rotation_euler = (0, 0, 0); o.scale = (1, 1, 1)
    if 'P0' not in o: o['P0'] = K.co(o).ravel().tolist()        # sommets d'origine : la chaîne repart toujours d'eux
    return o

def champ(P):
    """Déplacement héroïque (repère HBM avant échelle). Symétrique en x."""
    s = np.sign(P[:, 0]); s[s == 0] = 1; Q = P.copy(); Q[:, 0] = np.abs(Q[:, 0]); x, y, z = Q.T; D = np.zeros_like(P)
    # masque bras : seuil latéral qui s'ouvre sous l'aisselle (le bassin n'est jamais pris)
    lo = 0.13 + 0.06 * (1 - ss(1.15, 1.28, z)); w_bras = ss(lo, lo + 0.05, x) * ss(0.70, 0.75, z)
    # 1. épaules plus larges : tout le bras sort de 2,6 cm, le haut du torse suit en fondu (deltoïdes / grands dorsaux)
    w_ep = np.maximum(w_bras, ss(0.09, 0.17, x) * ss(1.12, 1.30, z))
    D[:, 0] += 0.026 * w_ep
    # 2. bras : gonflement radial autour de l'axe réel (bras / avant-bras / main)
    t1, d1, r1 = _seg(Q, J['epaule'], J['coude']); t2, d2, r2 = _seg(Q, J['coude'], J['poignet']); t3, d3, r3 = _seg(Q, J['poignet'], J['main'])
    k1 = 1 + 0.17 * bosse(t1, -0.25, 0.05, 0.55, 0.95) + 0.05 * bosse(t1, 0.3, 0.5, 0.7, 0.9)   # deltoïde + biceps / triceps
    k2 = 1 + 0.16 * bosse(t2, -0.05, 0.12, 0.40, 0.85) + 0.04 * ss(0.85, 1.0, t2)                # masse de l'avant-bras, poignet
    k3 = np.full_like(t3, 1.06)
    c1 = np.where((t1 > -0.3) & (t1 < 1.02), r1, 9); c2 = np.where((t2 > -0.02) & (t2 < 1.0), r2, 9); c3 = np.where((t3 > -0.02) & (t3 < 1.4), r3, 9)
    i = np.argmin(np.stack([c1, c2, c3]), 0); d = np.choose(i[:, None], [d1, d2, d3]); k = np.choose(i, [k1, k2, k3])
    D += d * (k - 1)[:, None] * w_bras[:, None]
    # 3. torse en V : grands dorsaux, pectoraux, trapèzes
    D[:, 0] += 0.012 * ss(0.06, 0.15, x) * bosse(z, 1.12, 1.22, 1.30, 1.36) * (1 - w_bras)
    pec = bosse(x, 0.01, 0.05, 0.12, 0.16) * bosse(z, 1.20, 1.27, 1.33, 1.38) * ss(-0.02, -0.07, y)
    D[:, 1] -= 0.009 * pec; D[:, 2] += 0.004 * pec
    trap = bosse(x, 0.04, 0.08, 0.12, 0.17) * bosse(z, 1.36, 1.40, 1.45, 1.50) * ss(-0.05, 0.0, y)
    D[:, 2] += 0.016 * trap; D[:, 1] += 0.004 * trap
    # 4. jambes : cuisses et mollets
    wj = (1 - ss(0.22, 0.27, x)) * (1 - ss(0.88, 0.97, z))
    tu, du, ru = _seg(Q, J['hanche'], J['genou']); tl, dl, rl = _seg(Q, J['genou'], J['cheville'])
    ku = 1 + 0.07 * bosse(tu, 0.0, 0.25, 0.7, 1.0); kl = 1 + 0.09 * bosse(tl, 0.05, 0.22, 0.45, 0.7)
    i = (tu > 1.0) | ((tl > 0.0) & (rl < ru)); d = np.where(i[:, None], dl, du); k = np.where(i, kl, ku)
    D += d * (k - 1)[:, None] * wj[:, None] * (1 - w_bras)[:, None]
    D[:, 0] *= s; return D

def heroique(o=None):
    o = o or charger(); P0 = np.array(o['P0']).reshape(-1, 3); P = (P0 + champ(P0)) * SC; K.set_co(o, P); return float(P[:, 2].max())

def anneau_t16():
    """Boucle basse de T16 (z = 152 cm), ordonnée par angle autour de son centre."""
    t = bpy.data.objects['T16']; P = K.wco(t); bm = bmesh.new(); bm.from_mesh(t.data)
    idx = [v.index for v in bm.verts if v.is_boundary and abs(P[v.index, 2] - ANNEAU_Z) < 0.002]; bm.free()
    R = P[idx]; c = R.mean(0); a = np.arctan2(R[:, 1] - c[1], R[:, 0] - c[0]); o = np.argsort(a); return R[o], a[o], c, np.array(idx)[o]

def cou(o=None):
    """Coupe la tête HBM sous la mâchoire (plan incliné : gorge -> nuque) et amène le bord du cou sur la forme de l'anneau T16
    (1,5 cm dessous) ; fondu vertical depuis les clavicules. Supprime aussi les yeux de la base."""
    o = o or bpy.data.objects['HBM17']; P = K.co(o)
    zc = 1.428 * SC + (1.500 - 1.428) * SC * ss(-0.06, 0.02, P[:, 1])
    bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
    tete = [v for v in bm.verts if P[v.index, 2] > zc[v.index] and abs(P[v.index, 0]) < 0.13]
    bmesh.ops.delete(bm, geom=tete, context='VERTS')
    # garder la plus grande île (yeux, dents éventuels)
    bm.verts.ensure_lookup_table(); lab = {}; n = 0
    for v in bm.verts:
        if v in lab: continue
        st = [v]; lab[v] = n
        while st:
            a = st.pop()
            for e in a.link_edges:
                b = e.other_vert(a)
                if b not in lab: lab[b] = n; st.append(b)
        n += 1
    cnt = np.bincount(list(lab.values())); big = int(np.argmax(cnt))
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if lab[v] != big], context='VERTS')
    bm.to_mesh(o.data); bm.free(); o.data.update()
    # bord du cou : boucle ordonnée par connexité, posée sur l'anneau par abscisse curviligne (jamais de croisement)
    P = K.co(o); bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
    bset = {v.index for v in bm.verts if v.is_boundary and P[v.index, 2] > 1.40}
    v0 = bm.verts[min(bset)]; loop = [v0.index]; prev = None; cur = v0
    while True:
        nxt = [e.other_vert(cur) for e in cur.link_edges if e.is_boundary and e.other_vert(cur).index in bset and e.other_vert(cur) is not prev]
        if not nxt or nxt[0].index == loop[0]: break
        prev, cur = cur, nxt[0]; loop.append(cur.index)
    bm.free(); bord = np.array(loop)
    R, aR, cR, _ = anneau_t16(); B = P[bord]
    aB = np.unwrap(np.arctan2(B[:, 1] - cR[1], B[:, 0] - cR[0]))
    if aB[-1] < aB[0]: bord = bord[::-1]; B = B[::-1]; aB = aB[::-1]
    sB = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([B, B[:1]]), axis=0), axis=1))]; sB = sB[:-1] / sB[-1]
    a0 = np.arctan2(B[0, 1] - cR[1], B[0, 0] - cR[0]); Rr = np.roll(R, -int(np.argmin(np.abs(np.angle(np.exp(1j * (aR - a0)))))), 0)
    sR = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([Rr, Rr[:1]]), axis=0), axis=1))]; LR = sR[-1]; sR = sR / LR
    RR = np.vstack([Rr, Rr[:1]]); tx = np.interp(sB, sR, RR[:, 0]); ty = np.interp(sB, sR, RR[:, 1])
    cible = np.column_stack([tx, ty, np.full(len(B), COU_Z)]); dB = cible - B; aB = np.arctan2(B[:, 1] - cR[1], B[:, 0] - cR[0])
    # propagation : chaque sommet du cou reçoit le déplacement du bord à son angle, fondu depuis 141*SC
    o2 = np.argsort(aB); aS = aB[o2]; dS = dB[o2]; zb = B[o2, 2]
    a = np.arctan2(P[:, 1] - cR[1], P[:, 0] - cR[0]); r = np.hypot(P[:, 0] - cR[0], P[:, 1] - cR[1])
    dP = np.stack([np.interp(a, aS, dS[:, j], period=2 * np.pi) for j in range(3)], 1); zbP = np.interp(a, aS, zb, period=2 * np.pi)
    w = ss(1.37 * SC, zbP, P[:, 2]) ** 0.8 * (1 - ss(0.10, 0.15, r)); w[bord] = 1.0
    P = P + dP * w[:, None]
    # lissage laplacien du cou (bord fixe) : la nappe passe en douceur des trapèzes à l'anneau
    E = np.array([e.vertices[:] for e in o.data.edges]); zone = (P[:, 2] > 1.385 * SC) & (r < 0.14); zone[bord] = False
    for _ in range(12):
        S = np.zeros_like(P); N = np.zeros(len(P))
        np.add.at(S, E[:, 0], P[E[:, 1]]); np.add.at(S, E[:, 1], P[E[:, 0]]); np.add.at(N, E[:, 0], 1); np.add.at(N, E[:, 1], 1)
        L = S / np.maximum(N, 1)[:, None]; P[zone] = P[zone] * 0.5 + L[zone] * 0.5
    K.set_co(o, P); return len(bord), len(R)

def controle(o=None):
    o = o or bpy.data.objects['HBM17']; P = K.co(o)
    m = dict(hauteur=float(P[:, 2].max()), faces=len(o.data.polygons), tris=K.tris(o))
    for nom, z in (('epaules', 1.40), ('pectoraux', 1.30), ('taille', 1.08), ('bassin', 0.95)):
        s = P[np.abs(P[:, 2] - z) < 0.008]; m[nom + '_l'] = round(float(np.ptp(s[:, 0])) * 100, 1)
    return m

def souder(corps, nom='CORPS17_SOUDE', garder_multires=False):
    """Copie du corps + copie de T16 jointes, puis pont en fermeture éclair (triangles ordonnés par angle, sans torsion) entre
    le bord du cou (z = 150,5) et l'anneau T16 (z = 152). Le visage T16 n'est pas déplacé."""
    c = K.copie(corps, nom)
    if not garder_multires: [c.modifiers.remove(m) for m in list(c.modifiers)]
    K.copie('T16', nom + '_t'); o = K.joindre([nom, nom + '_t'], nom); P = K.co(o)
    bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
    bv = [v for v in bm.verts if v.is_boundary and 1.49 < P[v.index, 2] < 1.522 and abs(P[v.index, 0]) < 0.12]
    A_ = [v for v in bv if P[v.index, 2] < 1.515]; B_ = [v for v in bv if P[v.index, 2] >= 1.515]
    c0 = np.array([P[v.index] for v in B_]).mean(0)
    ang = lambda v: float(np.arctan2(P[v.index, 1] - c0[1], P[v.index, 0] - c0[0]))
    A_.sort(key=ang); B_.sort(key=ang); aa = [ang(v) for v in A_]; ab = [ang(v) for v in B_]
    i = j = 0; nA, nB = len(A_), len(B_); faces = 0
    while i < nA or j < nB:
        ai = aa[(i + 1) % nA] + (2 * np.pi if i + 1 >= nA else 0); bj = ab[(j + 1) % nB] + (2 * np.pi if j + 1 >= nB else 0)
        if j >= nB or (i < nA and ai <= bj):
            f = (A_[i % nA], A_[(i + 1) % nA], B_[j % nB]); i += 1
        else:
            f = (A_[i % nA], B_[(j + 1) % nB], B_[j % nB]); j += 1
        try:
            nf = bm.faces.new(f); faces += 1; nf.normal_update(); cc = nf.calc_center_median()
            if nf.normal.x * (cc.x - c0[0]) + nf.normal.y * (cc.y - c0[1]) < 0: nf.normal_flip()
        except ValueError: pass
    reste = sum(1 for e in bm.edges if e.is_boundary and all(1.49 < P[v.index, 2] < 1.522 for v in e.verts if v.index < len(P)))
    bm.to_mesh(o.data); bm.free(); o.data.update()
    for p in o.data.polygons: p.use_smooth = True
    uv_pont(o)
    return dict(bord_cou=nA, anneau=nB, faces_pont=faces, bords_restants=reste)

def peau_cachee(corps='CORPS17', equip=None, portee=0.07, zmax=1.50):
    """Retire la peau entièrement couverte par l'équipement (jamais vue en jeu, et plus aucun risque qu'elle traverse un vêtement) :
    un sommet est couvert si un rayon le long de sa normale ET deux rayons inclinés touchent l'équipement à moins de `portee`.
    Une face part si tous ses sommets sont couverts. La tête (z > zmax) n'est jamais touchée."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    import v17_pieces as PI
    equip = equip or [o.name for o in bpy.data.objects if o.name.startswith('E17_') and o.type == 'MESH']
    b = BVHTree.FromPolygons(*PI._union(tuple(equip))); o = bpy.data.objects[corps]; P = K.wco(o); N = K.normals(o)
    cov = np.zeros(len(P), bool)
    for i, (p, n) in enumerate(zip(P, N)):
        if p[2] > zmax: continue
        n = Vector(n); t = n.orthogonal().normalized(); ok = True
        for d in (n, (n + t * 0.5).normalized(), (n - t * 0.5).normalized()):
            h = b.ray_cast(Vector(p) + d * 0.001, d, portee)
            if h[0] is None: ok = False; break
        cov[i] = ok
    bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
    out = [f for f in bm.faces if all(cov[v.index] for v in f.verts)]; bmesh.ops.delete(bm, geom=out, context='FACES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bm.to_mesh(o.data); bm.free(); o.data.update(); return dict(faces_retirees=len(out), tris=K.tris(o))

def uv_pont(o, z0=1.495, z1=1.525):
    """Faces du pont cou -> tête : matière de la tête, UV de chaque coin = UV de tête du sommet d'anneau le plus proche en angle
    (sinon les coins côté corps lisent un coin vide de l'atlas : liseré noir)."""
    me = o.data; P = K.co(o); uv = me.uv_layers.active.data
    it = next((i for i, m in enumerate(me.materials) if m and m.name == 'M15_TETE'), None)
    if it is None: return 0
    mi = np.zeros(len(me.polygons), int); me.polygons.foreach_get('material_index', mi)
    ring = {}                                                     # sommet d'anneau tête -> uv
    for p in me.polygons:
        if mi[p.index] != it: continue
        for li in p.loop_indices:
            v = me.loops[li].vertex_index
            if abs(P[v, 2] - 1.52) < 0.0015: ring[v] = tuple(uv[li].uv)
    if not ring: return 0
    rv = np.array(list(ring.keys())); ruv = np.array(list(ring.values())); ra = np.arctan2(P[rv, 1] + 0.02, P[rv, 0])
    n = 0
    for p in me.polygons:
        zs = P[list(p.vertices), 2]
        if zs.min() >= z0 and zs.max() <= z1 and (zs.max() - zs.min()) > 0.008:
            p.material_index = it; n += 1
            for li in p.loop_indices:
                v = me.loops[li].vertex_index; a = np.arctan2(P[v, 1] + 0.02, P[v, 0])
                k = int(np.argmin(np.abs(np.angle(np.exp(1j * (ra - a)))))); uv[li].uv = ruv[k]
    return n
