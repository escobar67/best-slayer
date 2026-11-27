"""Fantassin v21 : RÉPARATION DU COU (tête / corps), sur une copie `Fantassin21` de `Fantassin20` (poids de peau gardés).
Visage, cheveux, yeux, oreilles : intouchés (masque `fige` : tout sommet de T16 au-dessus de la ligne de la mâchoire / de l'oreille /
de l'occiput a un déplacement nul, vérifié par `controle()`). Échelle et position de la tête : inchangées.

Diagnostic v20 (`diagnostic()`), trois causes distinctes :
 1. TÊTE SANS TEXTURE : `CORPS18` (= HBM18 + T16 joints puis soudés) n'a plus qu'un emplacement de matière, `M18_PEAU`
    (procédurale : l'export glTF n'en garde que la couleur de base, blanche) ; les 4 234 faces de la tête et les 200 faces du
    pont ont perdu `M15_TETE` (albédo / émission peints v15). Toute la chaîne v18 -> v20 (POIDS20, Fantassin20) en hérite.
 2. COU ÉNORME : la base du cou de T16 avait été évasée (v15 « jusqu'à l'anneau du corps », v16 « élargissement général ») :
    16,8 cm de large à l'anneau (z = 152) et 17 à 19 cm dessous, plus que la mâchoire (11,5) et que le crâne (14,8) ;
    la nuque fait une marche (étagère) au pont 62 -> 138 sommets (z 150,5 -> 152).
 3. ANNEAU NOIR : l'écharpe roulée de la cape (`C20_CAPUCHE_BP`, dans `Cape20`) a été cuite avec la cage du tissu (4,5 cm /
    10 cm) plus épaisse que le boudin (Ø ≈ 5 cm) : les rayons ressortent de l'autre côté du tube, normale cuite retournée
    (canal B moyen 0,35 au lieu de ~1) -> noir brillant. Corrigé par `v21_echarpe`.

    import v21_cou as CO ; CO.diagnostic() ; CO.reparer() ; CO.controle()
"""
import bpy, bmesh, math, numpy as np
from mathutils.kdtree import KDTree
import v20pc as K

SRC, DST, COLL = 'Fantassin20', 'Fantassin21', 'V21_FINAL'
YC = -0.014                       # axe du cou (y), mesuré au centre des sections 149-152 cm
# section cible du cou (cm -> m) : demi-largeur a, demi-profondeur avant bf (vers -y) et arrière bb (vers +y), selon z
ZT = np.array([1.440, 1.460, 1.480, 1.490, 1.500, 1.515, 1.530, 1.545, 1.560, 1.600])
AT = np.array([0.095, 0.085, 0.072, 0.067, 0.064, 0.0625, 0.0615, 0.0605, 0.060, 0.060])
BF = np.array([0.072, 0.068, 0.064, 0.0625, 0.0615, 0.060, 0.060, 0.060, 0.060, 0.060])
BB = np.array([0.075, 0.068, 0.060, 0.057, 0.054, 0.051, 0.049, 0.047, 0.045, 0.045])
# ligne mâchoire -> oreille -> occiput (profil, y -> z) : au-dessus = visage / crâne figés
ZJ_Y = np.array([-0.20, -0.075, -0.045, -0.025, 0.020, 0.100])
ZJ_Z = np.array([1.518, 1.522, 1.555, 1.585, 1.585, 1.572])

def ss(a, b, x): t = np.clip((np.asarray(x, 'f8') - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def masque_tete(o, ref='T16'):
    """Sommets de `o` venus de T16 (même position à 1e-5 m près) : la tête validée. Sur Fantassin21, lu dans l'attribut `tete`
    (écrit par `reparer`, car les sommets du cou de la tête bougent)."""
    a = o.data.attributes.get('tete')
    if a is not None:
        v = np.zeros(len(o.data.vertices), int); a.data.foreach_get('value', v); return v.astype(bool)
    t = bpy.data.objects[ref]; PT = K.wco(t); kd = KDTree(len(PT))
    for i, p in enumerate(PT): kd.insert(p, i)
    kd.balance(); return np.array([kd.find(p)[2] < 1e-5 for p in K.wco(o)])

def col(gilet='Gilet20', nb=72):
    """Hauteur du bord haut du col du gilet par angle autour de l'axe du cou (lissée)."""
    P = K.wco(bpy.data.objects[gilet]); d = np.hypot(P[:, 0], P[:, 1] - YC)
    m = (d < 0.115) & (P[:, 2] > 1.43); Q = P[m]; a = np.arctan2(Q[:, 1] - YC, Q[:, 0])
    b = ((a + np.pi) / (2 * np.pi) * nb).astype(int) % nb; z = np.full(nb, np.nan)
    for k in range(nb):
        if (b == k).any(): z[k] = Q[b == k, 2].max()
    ok = ~np.isnan(z); idx = np.arange(nb); z = np.interp(idx, idx[ok], z[ok], period=nb)
    z = np.convolve(np.r_[z[-2:], z, z[:2]], np.ones(5) / 5, 'valid'); return z
def ztop(z_col, ang):
    nb = len(z_col); u = (ang + np.pi) / (2 * np.pi) * nb - 0.5; return np.interp(u, np.arange(nb), z_col, period=nb)

def rayon_cible(z, ang):
    """Rayon de l'ellipse cible (avant / arrière asymétriques) dans la direction `ang` (0 = +x, -pi/2 = avant)."""
    a = np.interp(z, ZT, AT); bf = np.interp(z, ZT, BF); bb = np.interp(z, ZT, BB)
    b = np.where(np.sin(ang) < 0, bf, bb); c, s = np.cos(ang), np.sin(ang)
    return 1.0 / np.sqrt((c / a) ** 2 + (s / b) ** 2)

def poids(o, tete):
    """w_forme : part du rétrécissement vers l'ellipse ; w_lisse : lissage. 0 sur le visage / crâne (fige)."""
    P = K.wco(o); z = P[:, 2]; ang = np.arctan2(P[:, 1] - YC, P[:, 0])
    zj = np.interp(P[:, 1], ZJ_Y, ZJ_Z); fige = np.where(tete, ss(-0.004, 0.003, z - zj), 0.0)
    fige = np.where(tete & (z - zj > 0.003), 1.0, fige)
    # le cou est ramené sur l'ellipse jusque DANS le col (le col montant du gilet reste tel quel, debout autour du cou comme
    # sur les références) ; sous 148,5 cm la forme rejoint progressivement les trapèzes / clavicules d'origine
    t = ss(1.452, 1.485, z)
    zone = ss(1.435, 1.455, z) * (1 - ss(1.60, 1.62, z)) * (np.hypot(P[:, 0], P[:, 1] - YC) < 0.13)
    return (1 - fige) * t * zone, (1 - fige) * zone * ss(1.445, 1.47, z), fige, ang

def voisins(o):
    me = o.data; n = len(me.vertices); E = np.empty(len(me.edges) * 2, int); me.edges.foreach_get('vertices', E); E = E.reshape(-1, 2)
    L = [[] for _ in range(n)]
    for a, b in E: L[a].append(b); L[b].append(a)
    return L

def taubin(P, L, w, it=10, lam=0.5, mu=-0.53):
    idx = np.nonzero(w > 1e-4)[0]
    for k in range(it * 2):
        f = lam if k % 2 == 0 else mu; Q = P.copy()
        for i in idx:
            if L[i]: Q[i] = P[i] + f * w[i] * (P[L[i]].mean(0) - P[i])
        P = Q
    return P

def reparer(it=10):
    """Fantassin21 = copie de Fantassin20 ; cou ramené sur l'ellipse cible au-dessus du col, lissé (Taubin, sans retrait)."""
    o = K.copie(SRC, DST, COLL); o.data = o.data.copy(); o.data.name = DST
    tete = masque_tete(o); P0 = K.wco(o); wf, wl, fige, ang = poids(o, tete)
    a = o.data.attributes.new('tete', 'INT', 'POINT'); a.data.foreach_set('value', tete.astype(int))
    r = np.hypot(P0[:, 0], P0[:, 1] - YC); rc = rayon_cible(P0[:, 2], ang)
    k = np.where(r > 1e-6, 1 - wf * np.clip(r - rc, 0, None) / np.maximum(r, 1e-6), 1.0)   # seulement rétrécir
    P = P0.copy(); P[:, 0] *= k; P[:, 1] = YC + (P0[:, 1] - YC) * k
    P = taubin(P, voisins(o), wl, it=it)
    P = np.where(fige[:, None] > 0.999, P0, P)
    K.set_wco(o, P)
    for p in o.data.polygons: p.use_smooth = True
    d = np.linalg.norm(P - P0, axis=1)
    return dict(deplaces=int((d > 1e-4).sum()), max_cm=round(float(d.max()) * 100, 2),
                visage_max_mm=round(float(d[fige > 0.999].max()) * 1000, 4) if (fige > 0.999).any() else 0.0)

# ---------------------------------------------------------------- mesures et contrôles
def section(o, z, xlim=0.10):
    """Boucle de coupe du cou à la hauteur z (composante centrée sur l'axe) : largeur x, profondeur y, périmètre (cm)."""
    bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(o.matrix_world)
    r = bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, z), plane_no=(0, 0, 1))
    cut = [e for e in r['geom_cut'] if isinstance(e, bmesh.types.BMEdge)]; adj = {}
    for e in cut:
        a, b = e.verts; adj.setdefault(a, []).append(b); adj.setdefault(b, []).append(a)
    seen = set(); best = None
    for v in adj:
        if v in seen: continue
        st = [v]; seen.add(v); comp = []
        while st:
            x = st.pop(); comp.append(x)
            for y in adj[x]:
                if y not in seen: seen.add(y); st.append(y)
        C = np.array([[q.co.x, q.co.y] for q in comp])
        if len(C) > 6 and abs(C[:, 0].mean()) < 0.03 and (best is None or len(C) > len(best[0])): best = (C, comp)
    out = None
    if best:
        C, comp = best; cs = set(comp); per = sum((e.verts[0].co - e.verts[1].co).length for e in cut if e.verts[0] in cs)
        out = dict(z=round(z * 100, 1), largeur=round((C[:, 0].max() - C[:, 0].min()) * 100, 1),
                   profondeur=round((C[:, 1].max() - C[:, 1].min()) * 100, 1), perimetre=round(per * 100, 1))
    bm.free(); return out

def menton(o, tete):
    P = K.wco(o); Q = P[tete & (np.abs(P[:, 0]) < 0.01) & (P[:, 1] < -0.09)]; return float(Q[:, 2].min())
def creux_sus_sternal(src='POIDS20'):
    """Fourchette sternale sur le corps complet (point de la ligne médiane avant le plus en retrait entre 140 et 149 cm ;
    la gorge v18 penche vers l'avant en montant : 6,7 cm à 141-143 -> 8,6 cm à 152)."""
    P = K.wco(bpy.data.objects[src]); m = (np.abs(P[:, 0]) < 0.012) & (P[:, 2] > 1.40) & (P[:, 2] < 1.49) & (P[:, 1] < 0)
    Q = P[m]; zs = np.arange(1.40, 1.49, 0.004); best = None
    for z in zs:
        s = Q[np.abs(Q[:, 2] - z) < 0.003]
        if len(s): y = s[:, 1].min(); best = (z, y) if best is None or y > best[1] else best
    return best[0]

def pont(o, tete):
    """Faces du pont (sommets tête ET corps), sommets d'anneau des deux côtés, arêtes de bord dans la zone de soudure."""
    me = o.data; P = K.wco(o); bm = bmesh.new(); bm.from_mesh(me); bm.verts.ensure_lookup_table()
    mixte = [f for f in bm.faces if any(tete[v.index] for v in f.verts) and not all(tete[v.index] for v in f.verts)]
    rt = {v.index for f in mixte for v in f.verts if tete[v.index]}; rc = {v.index for f in mixte for v in f.verts if not tete[v.index]}
    zt = P[list(rt), 2]; zc = P[list(rc), 2]; z0, z1 = zc.min() - 0.01, zt.max() + 0.01
    bord = sum(1 for e in bm.edges if e.is_boundary and all(z0 < P[v.index, 2] < z1 for v in e.verts) and all(abs(P[v.index, 0]) < 0.12 for v in e.verts))
    bm.free()
    return dict(faces_pont=len(mixte), anneau_tete=len(rt), anneau_corps=len(rc), z_anneau_tete_cm=[round(zt.min() * 100, 2), round(zt.max() * 100, 2)],
                bords_soudure=bord)

def normales(o, zmin=1.40, zmax=1.60):
    """Arêtes du cou dont les deux faces ont des normales opposées (pli / face retournée), faces dont la normale regarde l'axe."""
    bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(o.matrix_world); bm.normal_update(); plis = 0; dedans = 0; inco = 0
    for e in bm.edges:
        z = (e.verts[0].co.z + e.verts[1].co.z) / 2
        if not (zmin < z < zmax) or len(e.link_faces) != 2: continue
        a, b = e.link_faces
        if a.normal.dot(b.normal) < 0: plis += 1
        la, lb = e.link_loops
        if la.vert == lb.vert: inco += 1
    for f in bm.faces:
        c = f.calc_center_median()
        if zmin < c.z < min(zmax, 1.535) and math.hypot(c.x, c.y - YC) < 0.12:
            r = np.array([c.x, c.y - YC, 0]); n = np.array(f.normal)
            if n @ r < -0.2 * np.linalg.norm(r): dedans += 1
    bm.free(); return dict(plis=plis, enroulement_incoherent=inco, faces_vers_axe_sous_menton=dedans)

def mesures(nom=DST):
    o = bpy.data.objects[nom]; tete = masque_tete(o); m = menton(o, tete); cs = creux_sus_sternal()
    S = {z: section(o, z) for z in (1.48, 1.50, 1.52, 1.535, 1.545, 1.555)}
    return dict(menton_cm=round(m * 100, 2), fourchette_sternale_cm=round(cs * 100, 2), cou_visible_cm=round((m - cs) * 100, 1),
                sous_oreille=S[1.545], sections=S, pont=pont(o, tete), normales=normales(o))

def controle(nom=DST, src=SRC):
    """Visage / crâne : déplacement max des sommets de T16 au-dessus de la ligne mâchoire-oreille-occiput (doit être 0)."""
    o, s = bpy.data.objects[nom], bpy.data.objects[src]; tete = masque_tete(s); P0 = K.wco(s); P1 = K.wco(o)
    zj = np.interp(P0[:, 1], ZJ_Y, ZJ_Z); fige = tete & (P0[:, 2] - zj > 0.003); d = np.linalg.norm(P1 - P0, axis=1)
    return dict(sommets_figes=int(fige.sum()), deplacement_max_visage_mm=round(float(d[fige].max()) * 1000, 4),
                deplacement_max_cou_cm=round(float(d.max()) * 100, 2), tris=K.tris(o))

def diagnostic():
    f = bpy.data.objects[SRC]; tete = masque_tete(f); me = f.data
    return dict(matieres=[m.name for m in me.materials], faces_tete=sum(1 for p in me.polygons if all(tete[v] for v in p.vertices)),
                pont=pont(f, tete), sections={z: section(f, z) for z in (1.50, 1.52, 1.545)}, normales=normales(f))
