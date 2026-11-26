"""Fantassin v16 : bras musclés, cou puissant, trapèzes remontés (corps v5 / assemblage v15), sans toucher au visage.

Retour de Juan David sur la v15 : « Les BRAS et le COU sont vraiment bizarres. Ses CHEVEUX arrivent jusqu'à SOUS le cou. »
Principe : un CHAMP DE DÉPLACEMENT spatial (fonction de la position seule) est appliqué à tous les sommets concernés de CORPS16 (peau ET
vêtements portés sur la zone : brassards, bandes, gilet) et de T16. Les sommets de l'anneau de soudure, confondus des deux côtés, reçoivent
donc le même déplacement : la soudure reste exacte. La topologie n'est modifiée que par la subdivision des bras (`subdiviser_bras`), qui
interpole les poids de peau (groupes de sommets) : limite à 4 influences et normalisation ensuite (`limiter_poids`).
Départ : 16_modele.blend (copie de 15_modele.blend, intact). Objets neufs : CORPS16, T16, ASSEMBLAGE16 (Cheveux16 : v16_cheveux)."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v16pc as P16
K = P16.K; CO = P16.CO
CO.ECH = 1.04; CO.DZ = 152.6 - CO.PIV[2]     # réglage retenu en v15 (A.essai(1.04, 152.6)) : tête inchangée
ZC = CO.ZC                                   # anneau de soudure (152 cm)
EPAULIERE = (54, 55, 56, 57)                 # îles de CORPS15 : épaulière gauche (+x) et ses attaches
MAINS = (51, 52)                             # îles des mains

def sm(a, b, x): return CO.sm(a, b, x)
def G(t, m, w): return np.exp(-((np.asarray(t, 'f8') - m) / w) ** 2)
def articulations():
    """Épaule (tête de l'os du bras), coude, poignet, bout de la main par côté (+1 = gauche du personnage, +x), en cm."""
    a = bpy.data.objects['Fantassin_Rig']; M = a.matrix_world; J = {}
    for s, c in ((1, 'Left'), (-1, 'Right')):
        b = a.data.bones
        J[s] = [np.array(M @ b['mixamorig:%sArm' % c].head_local) * 100, np.array(M @ b['mixamorig:%sForeArm' % c].head_local) * 100,
                np.array(M @ b['mixamorig:%sHand' % c].head_local) * 100, np.array(M @ b['mixamorig:%sHand' % c].tail_local) * 100]
    return J
def repere(a, b, s):
    """u le long de l'os, f vers l'avant (-y) perpendiculaire, l vers l'extérieur (côté s)."""
    u = (b - a) / np.linalg.norm(b - a); f = np.array([0, -1.0, 0]); f = f - (f @ u) * u; f /= np.linalg.norm(f)
    l = np.array([s, 0, 0.0]); l = l - (l @ u) * u - (l @ f) * f; l /= np.linalg.norm(l); return u, f, l, float(np.linalg.norm(b - a))

# ---------------------------------------------------------------- bras
# amplitudes en cm ajoutées au rayon (repère de la section, autour du centre réel de la peau)
BRAS = dict(ampli=1.0,
            delt=1.7, delt_t=0.10, delt_w=0.19,          # deltoïde : coiffe ronde, surtout latérale, avant et arrière
            bic=1.45, bic_t=0.58, bic_w=0.20,            # biceps (avant)
            tri=1.35, tri_t=0.40, tri_w=0.24,            # triceps (arrière)
            bra=0.55, bra_t=0.62, bra_w=0.18,            # brachial (latéral bas, sillon entre biceps et triceps)
            coude=-0.25,                                 # coude net
            avb=0.85, avb_t=0.26, avb_w=0.27,            # masse des fléchisseurs / extenseurs
            brr=0.75,                                    # brachio-radial : bord latéral-avant du haut de l'avant-bras
            poig=0.45, poig_t=0.97, poig_w=0.13,         # poignet large
            main=1.07)                                   # mains plus solides (échelle autour du poignet)
def _centres(Q, msk, a, b, u, L, n=24):
    """Centre réel de la section de peau le long de l'os (décalage perpendiculaire moyen), lissé, interpolé en t."""
    t = (Q - a) @ u / L; off = Q - a - np.outer(t * L, u); ts = np.linspace(-0.3, 1.15, n); C = np.zeros((n, 3)); ok = np.zeros(n, bool)
    for i, t0 in enumerate(ts):
        m = msk & (np.abs(t - t0) < 0.08)
        if m.sum() >= 5: C[i] = off[m].mean(0); ok[i] = True
    for k in range(3): C[:, k] = np.interp(ts, ts[ok], C[ok, k])
    for _ in range(2): C[1:-1] = 0.25 * C[:-2] + 0.5 * C[1:-1] + 0.25 * C[2:]
    return lambda tt: np.stack([np.interp(tt, ts, C[:, k]) for k in range(3)], 1)
def champ_bras(Q, Qpeau, J=None, p=None):
    """Déplacement (cm) des points Q : gonflement musculaire radial autour du centre de la section. Qpeau = peau de référence (centres)."""
    p = p or BRAS; J = J or articulations(); D = np.zeros_like(Q); A = p['ampli']
    for s in (1, -1):
        e, c, w, _ = J[s]; segs = []
        for nom, a, b in (('haut', e, c), ('avant', c, w)):
            u, f, l, L = repere(a, b, s); cote = Qpeau[:, 0] * s > 15.5; cen = _centres(Qpeau, cote & (np.abs(Qpeau[:, 2] - (a[2] + b[2]) / 2) < 30), a, b, u, L)
            t = (Q - a) @ u / L; off = Q - a - np.outer(t * L, u); v = off - cen(t); r = np.linalg.norm(v, axis=1) + 1e-9; vh = v / r[:, None]
            fr = vh @ f; lt = vh @ l; dist = np.linalg.norm(off, axis=1) + np.where(t < 0, -t * L, 0) + np.where(t > 1, (t - 1) * L, 0)
            if nom == 'haut':
                d = p['delt'] * G(t, p['delt_t'], p['delt_w']) * (0.30 + 0.70 * sm(-0.6, 0.5, lt))
                d += p['bic'] * G(t, p['bic_t'], p['bic_w']) * np.maximum(fr, 0) ** 1.4
                d += p['tri'] * G(t, p['tri_t'], p['tri_w']) * np.maximum(-fr, 0) ** 1.4
                d += p['bra'] * G(t, p['bra_t'], p['bra_w']) * np.maximum(lt, 0) ** 2
                d += p['coude'] * G(t, 1.0, 0.08)
                g = sm(-0.38, -0.12, t) * (1 - sm(1.0, 1.12, t)) * (1 - sm(0.3, 0.9, -lt) * (1 - sm(0.0, 0.45, t)))   # aisselle / torse exclus en haut
            else:
                d = G(t, p['avb_t'], p['avb_w']) * (p['avb'] + p['brr'] * np.maximum(0.7 * lt + 0.7 * fr, 0) ** 1.5)
                d += p['poig'] * G(t, p['poig_t'], p['poig_w']) * (0.7 + 0.3 * np.abs(lt))
                d += p['coude'] * G(t, 0.0, 0.07)
                g = sm(-0.12, 0.02, t) * (1 - sm(1.06, 1.16, t))
            g = g * (1 - sm(9.0, 12.0, r)) * (Q[:, 0] * s > 13.0)
            segs.append((dist, A * d * g, vh))
        (d0, m0, v0), (d1, m1, v1) = segs; k = sm(-1.0, 1.0, d0 - d1)          # passage haut -> avant-bras au coude, en douceur
        D += ((1 - k) * m0)[:, None] * v0 + (k * m1)[:, None] * v1
    return D
def mains(Q, lab, J=None, p=None):
    p = p or BRAS; J = J or articulations(); Q = Q.copy()
    for i in MAINS:
        m = lab == i; s = 1 if Q[m, 0].mean() > 0 else -1; w = J[s][2]; Q[m] = w + p['main'] * (Q[m] - w)
    return Q

# ---------------------------------------------------------------- cou, trapèzes
COU = dict(gen=0.45, scm=0.55, scm_w=0.42, trap=1.5, trap_th=1.05, trap_w=0.55, nuque=0.5, zbas=144.0,
           tz=1.7, tx0=6.0, tx1=10.5, tx2=19.0, tz0=134.0, tz1=143.0, avant=0.45)
def _centre_cou():
    R = np.array(CO.anneau(bpy.data.objects['CORPS15'], ZC)); return R[:, :2].mean(0)
def champ_cou(Q, w_tete=None, c=None, p=None):
    """Cou plus large et musclé : sterno-cléido-mastoïdiens (crête oblique avant -> derrière l'oreille), trapèzes (arrière-côtés, plus forts
    en bas), nuque. w_tete : poids 0 au-dessus de la mandibule (visage intouchable). Renvoie le déplacement horizontal (cm)."""
    p = p or COU; c = _centre_cou() if c is None else c; D = np.zeros_like(Q)
    d = Q[:, :2] - c; r = np.hypot(d[:, 0], d[:, 1]) + 1e-9; th = np.arctan2(d[:, 0], -d[:, 1])     # th = 0 devant, +-pi derrière
    zj = CO.zmach(Q[:, 1]); h = np.clip((Q[:, 2] - p['zbas']) / np.maximum(zj - p['zbas'], 1), 0, 1)
    a = np.abs(th); scm_th = 0.25 + h * 1.55                                                         # angle de la crête : sternum -> mastoïde
    dr = p['gen'] + p['scm'] * np.exp(-((a - scm_th) / p['scm_w']) ** 2) * sm(0.0, 0.25, h) * (1 - sm(0.85, 1.0, h))
    dr += p['trap'] * (1 - h) ** 1.4 * np.exp(-((a - (math.pi - p['trap_th'])) / p['trap_w']) ** 2)
    dr += p['nuque'] * sm(2.2, 2.9, a) * (1 - 0.5 * h)
    g = sm(p['zbas'] - 3, p['zbas'] + 1, Q[:, 2]) * (1 - sm(7.5, 10.5, r))
    if w_tete is not None: g = g * w_tete
    D[:, :2] = (dr * g)[:, None] * (d / r[:, None]); return D
def champ_trapezes(Q, p=None):
    """Trapèzes / haut des épaules remontés (la pente cou -> acromion était basse et plate) ; plus faible devant (clavicules)."""
    p = p or COU; ax = np.abs(Q[:, 0]); D = np.zeros_like(Q)
    prof = sm(p['tx0'], p['tx1'], ax) * (1 - sm(p['tx1'] + 1.5, p['tx2'], ax))
    z = sm(p['tz0'], p['tz1'], Q[:, 2]) * (1 - sm(ZC - 3.0, ZC - 0.6, Q[:, 2]))     # nul a l'anneau (reste dans le plan de soudure)
    av = p['avant'] + (1 - p['avant']) * sm(-6.0, 2.0, Q[:, 1])
    D[:, 2] = p['tz'] * prof * z * av; return D

# ---------------------------------------------------------------- chaîne
def subdiviser_bras(o, coupe=1, lisse=1.0):
    """Une subdivision lissée de la peau des bras (|x| > 17 cm, sous l'épaule) : arrondis musculaires possibles (le maillage v5 avait 8 à 12
    sommets par section). Poids de peau et UV interpolés par bmesh."""
    bm = bmesh.new(); bm.from_mesh(o.data); lab, k = CO.peau(bm); bm.verts.ensure_lookup_table()
    F = [f for f in bm.faces if lab[f.verts[0].index] == k and all(abs(v.co.x) * 100 > 16.5 and v.co.z * 100 < 147 for v in f.verts)]
    E = list({e for f in F for e in f.edges}); n0 = len(bm.faces)
    bmesh.ops.subdivide_edges(bm, edges=E, cuts=coupe, smooth=lisse, use_grid_fill=True, use_smooth_even=True)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    bm.to_mesh(o.data); n1 = len(bm.faces); bm.free(); o.data.update(); return dict(faces_bras=len(F), faces_avant=n0, faces_apres=n1)
def limiter_poids(o, n=4):
    """Au plus n influences par sommet, normalisées (contrat GLB : 4 max)."""
    me = o.data; trop = 0; plan = []
    for v in me.vertices:
        g = sorted([(x.weight, x.group) for x in v.groups if x.weight > 0], reverse=True)
        if len(g) > n: trop += 1
        keep = g[:n]; s = sum(w for w, _ in keep) or 1.0
        plan.append((v.index, [x.group for x in v.groups], [(gi, w / s) for w, gi in keep]))
    for i, tous, keep in plan:
        for gi in tous: o.vertex_groups[gi].remove([i])
        for gi, w in keep: o.vertex_groups[gi].add([i], w, 'REPLACE')
    sans = sum(1 for v in me.vertices if not v.groups); mx = max(len(v.groups) for v in me.vertices)
    return dict(sommets_plus_de_n=trop, sans_poids=sans, influences_max=mx)
def lisser_champ(o, D, sk, Q, n=8, zone=(11.0, 25.0, 118.0, 150.0)):
    """Lissage laplacien du déplacement sur la peau à la racine du bras (aisselle, pli axillaire arrière) : pas de cassure entre le
    gonflement du bras et le torse. Les vêtements gardent leur propre déplacement."""
    x0, x1, z0, z1 = zone; ax = np.abs(Q[:, 0]); w = sk * sm(x0, x0 + 3, ax) * (1 - sm(x1 - 3, x1, ax)) * sm(z0, z0 + 4, Q[:, 2]) * (1 - sm(z1 - 3, z1, Q[:, 2]))
    E = np.array([e.vertices[:] for e in o.data.edges]); E = E[sk[E[:, 0]] & sk[E[:, 1]]]; deg = np.bincount(E.ravel(), minlength=len(Q)).astype('f8')
    D = D.copy()
    for _ in range(n):
        S = np.zeros_like(D); np.add.at(S, E[:, 0], D[E[:, 1]]); np.add.at(S, E[:, 1], D[E[:, 0]])
        M = np.where(deg[:, None] > 0, S / np.maximum(deg, 1)[:, None], D); D = D + (0.6 * w)[:, None] * (M - D)
    return D
def lisser_aisselle(o, n=12, f=0.55, zone=(13.5, 22.0, 124.0, 141.0, -1.0)):
    """Pli axillaire arrière (hérité du corps v5) : creux en coin entre triceps et dos. Lissage laplacien des POSITIONS de la peau dans la
    zone (|x| x0..x1, z z0..z1, y > y0), fondu sur les bords."""
    x0, x1, z0, z1, y0 = zone; Q = P16.P(o); sk = P16.peau(o); ax = np.abs(Q[:, 0])
    w = sk * sm(x0, x0 + 2, ax) * (1 - sm(x1 - 2, x1, ax)) * sm(z0, z0 + 3, Q[:, 2]) * (1 - sm(z1 - 3, z1, Q[:, 2])) * sm(y0, y0 + 3, Q[:, 1])
    E = np.array([e.vertices[:] for e in o.data.edges]); E = E[sk[E[:, 0]] & sk[E[:, 1]]]; deg = np.bincount(E.ravel(), minlength=len(Q)).astype('f8'); Q0 = Q.copy()
    for _ in range(n):
        S = np.zeros_like(Q); np.add.at(S, E[:, 0], Q[E[:, 1]]); np.add.at(S, E[:, 1], Q[E[:, 0]])
        M = np.where(deg[:, None] > 0, S / np.maximum(deg, 1)[:, None], Q); Q = Q + (f * w)[:, None] * (M - Q)
    P16.pose(o, Q); return dict(lisses=int((w > 0.05).sum()), max_cm=round(float(np.linalg.norm(Q - Q0, axis=1).max()), 2))
def corps(subdiv=True):
    """CORPS16 = CORPS15 + bras (subdivision, muscles, mains) + cou + trapèzes. L'épaulière suit rigidement la hauteur des trapèzes."""
    o = P16.copie('CORPS15', 'CORPS16'); r = {}
    if subdiv: r['subdiv'] = subdiviser_bras(o); r['poids'] = limiter_poids(o)
    Q = P16.P(o); lab, n = P16.iles(o); sk = lab == np.bincount(lab).argmax(); Q0 = Q.copy()
    ep = np.isin(lab, EPAULIERE) & (Q[:, 0] > 0); ref = P16.P(bpy.data.objects['CORPS15']); refsk = P16.peau(bpy.data.objects['CORPS15'])
    J = articulations(); D = champ_bras(Q, ref[refsk], J); D[ep] = 0; D = lisser_champ(o, D, sk, Q); Q = Q + D
    Q = mains(Q, lab, J)
    Dt = champ_trapezes(Q); Dc = champ_cou(Q); Dt[ep] = 0; Dc[ep] = 0; Q = Q + Dt + Dc
    # épaulière : remontée rigide de la hauteur des trapèzes sous elle (pas de pénétration)
    sous = (~ep) & (Q[:, 0] > 8) & (Q[:, 0] < 22) & (Q[:, 2] > 138) & (Q[:, 2] < 156); dz = float(Dt[sous, 2].max()) if sous.any() else 0.0
    Q[ep, 2] += 0.8 * dz
    P16.pose(o, Q); r['aisselle'] = lisser_aisselle(o); Q = P16.P(o); dd = np.linalg.norm(Q - Q0, axis=1)
    r.update(depl_max=round(float(dd.max()), 2), bras_max=round(float(np.linalg.norm(D, axis=1).max()), 2), epauliere_dz=round(0.8 * dz, 2), tris=P16.tris(o))
    return r
def tete():
    """T16 = T15 ; seul le cou sous la mandibule bouge (même champ que le corps : anneau intact)."""
    o = P16.copie('T15', 'T16'); Q = P16.P(o); w = CO.poids_cou(Q); Q0 = Q.copy()
    Q = Q + champ_trapezes(Q) * (w > 0)[:, None] * w[:, None]
    Q = Q + champ_cou(Q, w_tete=w); P16.pose(o, Q); d = np.linalg.norm(Q - Q0, axis=1)
    return dict(depl_max=round(float(d.max()), 2), visage_max=round(float(d[w == 0].max()), 5))
def ecart_anneau():
    """Écart maximal (cm) entre les anneaux de T16 et de CORPS16 (doit rester 0)."""
    a = np.array(CO.anneau(bpy.data.objects['CORPS16'], ZC)); b = np.array(CO.anneau(bpy.data.objects['T16'], ZC))
    if not len(a) or not len(b): return dict(corps=len(a), tete=len(b))
    d = np.sqrt(((b[:, None, :] - a[None, :, :]) ** 2).sum(2)).min(1)
    return dict(corps=len(a), tete=len(b), ecart_max=round(float(d.max()), 4))
def degager(marge=0.35):
    """Col et vêtements au-dessus de l'anneau entrés dans le cou élargi : repoussés hors de T16 (comme v15)."""
    o = bpy.data.objects['CORPS16']; t = bpy.data.objects['T16']; bm = bmesh.new(); bm.from_mesh(t.data); bmesh.ops.triangulate(bm, faces=bm.faces); bm.normal_update()
    bv = BVHTree.FromBMesh(bm); b2 = bmesh.new(); b2.from_mesh(o.data); lab, k = CO.peau(b2); n = 0; dm = 0.0
    for v in b2.verts:
        if lab[v.index] == k or v.co.z * 100 < ZC - 6 or v.co.z * 100 > ZC + 12 or abs(v.co.x) > 0.16: continue
        loc, nr, i, d = bv.find_nearest(v.co)
        if loc is None or d * 100 > 3: continue
        s = (v.co - loc).dot(nr)
        if s < marge / 100: q = loc + nr * (marge / 100); dm = max(dm, (q - v.co).length * 100); v.co = q; n += 1
    b2.to_mesh(o.data); b2.free(); bm.free(); o.data.update(); return dict(repousses=n, max_cm=round(dm, 2))
def penetrations(o_name='CORPS16', marge=0.05):
    """Sommets de vêtements (hors épaulière) sous la surface de la peau des bras / du cou (contrôle)."""
    o = bpy.data.objects[o_name]; bm = bmesh.new(); bm.from_mesh(o.data); lab, k = CO.peau(bm); bm.verts.ensure_lookup_table()
    sk = bmesh.new(); sk.from_mesh(o.data); lab2, _ = CO.peau(sk); bmesh.ops.delete(sk, geom=[v for v in sk.verts if lab2[v.index] != k], context='VERTS')
    bmesh.ops.triangulate(sk, faces=sk.faces); sk.normal_update(); bv = BVHTree.FromBMesh(sk); n = 0
    for v in bm.verts:
        if lab[v.index] == k or lab[v.index] in EPAULIERE or lab[v.index] in MAINS or abs(v.co.x) < 0.16: continue
        loc, nr, i, d = bv.find_nearest(v.co)
        if loc is not None and d < 0.03 and (v.co - loc).dot(nr) < -marge / 100: n += 1
    bm.free(); sk.free(); return n
def assembler():
    """ASSEMBLAGE16 = CORPS16 + T16 soudés à l'anneau (copie de CO.assembler, noms 16). Renvoie les arêtes de bord restantes (0 = aucun vide)."""
    if 'ASSEMBLAGE16' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['ASSEMBLAGE16'])
    bm = bmesh.new(); mats = []
    for nm in ('CORPS16', 'T16'):
        o = bpy.data.objects[nm]; me = o.data.copy(); k0 = len(mats); mats += list(o.data.materials)
        for p in me.polygons: p.material_index += k0
        bm.from_mesh(me); bpy.data.meshes.remove(me)
    V = [v for v in bm.verts if abs(v.co.z * 100 - ZC) < 0.02]; n0 = len(V)
    bmesh.ops.remove_doubles(bm, verts=V, dist=2e-6); bm.normal_update()
    bord = [e for e in bm.edges if e.is_boundary and all(abs(v.co.z * 100 - ZC) < 0.02 for v in e.verts)]
    me = bpy.data.meshes.new('ASSEMBLAGE16'); bm.to_mesh(me); bm.free()
    for m in mats: me.materials.append(m)
    for p in me.polygons: p.use_smooth = True
    o = bpy.data.objects.new('ASSEMBLAGE16', me); bpy.context.scene.collection.objects.link(o)
    return dict(sommets_anneau_avant=n0, bords_restants=len(bord), tris=sum(len(p.vertices) - 2 for p in me.polygons))
def tout(subdiv=True):
    r = dict(corps=corps(subdiv), tete=tete()); r['anneau'] = ecart_anneau(); r['col'] = degager(); r['penetrations'] = penetrations(); r['assemblage'] = assembler(); return r
