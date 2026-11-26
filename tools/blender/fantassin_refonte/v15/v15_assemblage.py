"""Assemblage v15 : proportions tete / cou / corps. Jugees sur le CORPS ENTIER (planches face, 3/4, profil, dos), jamais sur le cou seul.
Constat v14 : tete v13 = 20,1 cm (menton -> sommet du crane) sur un corps de 177,7 cm = 8,8 tetes, cou visible 11,8 cm (0,59 tete),
large de 10,6 cm seulement. Correction : la tete entiere (crane, yeux, oreilles, cheveux) est agrandie (CO.ECH) et descendue (CO.DZ),
le visage n'est pas deforme ; le corps est coupe plus bas (CO.ZC, la ou naissent les trapezes) ; le cou de la tete s'evase jusqu'a
l'anneau du corps (plus haut vers la nuque : trapezes), puis les deux anneaux sont soudes sommet a sommet (`CO.souder`).
Depart : 15_modele.blend (copie de 14_modele.blend, qui reste intact). Objets neufs : T15, OEIL15_*, OREILLE15_*, Cheveux15, CORPS15,
ASSEMBLAGE15. Chaine : `import v15_assemblage as A ; A.tout()` (quelques secondes)."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v15pc as K, v15_cou as CO, v15_rendu as RE
TETE = ('OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R', 'Cheveux15')
V14 = ('ASSEMBLAGE14', 'OEIL13_L', 'OEIL13_R', 'OREILLE13_L', 'OREILLE13_R', 'Cheveux14')
V15 = ('ASSEMBLAGE15',) + TETE
# cou : hauteur d'evasement au-dessus de l'anneau (cm) devant / supplement cotes / supplement nuque ; exposant ; epaississement general
EVASE = dict(devant=3.4, cotes=2.6, nuque=5.0, expo=1.6, gras=0.06, lisse=14)
COU_CORPS = dict(gain=0.14, devant=0.04, z0=145.5, z1=151.0, r0=11.0, r1=16.0)   # corps : elargissement radial de la base du cou (0 = corps v5 tel quel)
CHEVEUX = dict(serre=0.86, x0=7.0, x1=17.0,         # largeur laterale : x reduit progressivement au-dela de x0 (repere v14)
               zr=163.0, remonte=0.45, d1=6.0)     # meches qui pendent sous le lobe (zr, repere v14) : remontees (sinon, tete descendue, elles touchent les epaules)

def _P(o): M = np.array(o.matrix_world); return (K.co(o) @ M[:3, :3].T + M[:3, 3]) * 100
def _pose(o, P): M = np.linalg.inv(np.array(o.matrix_world)); K.set_co(o, (np.asarray(P) / 100) @ M[:3, :3].T + M[:3, 3])
def rigide(src, nom, pre=None):
    """Copie d'un objet de la tete, deplacee par la meme transformation que le crane (CO.av)."""
    o = CO.copie(src, nom); P = _P(o)
    if pre: P = pre(P)
    _pose(o, CO.av(P)); return o
def serrer(P, serre=None, x0=None, x1=None):
    """Cheveux : silhouette moins large sur les cotes (les racines, pres du crane, ne bougent pas)."""
    c = CHEVEUX; serre = serre or c['serre']; x0 = x0 or c['x0']; x1 = x1 or c['x1']; P = P.copy(); a = np.abs(P[:, 0])
    P[:, 0] *= 1 - (1 - serre) * CO.sm(x0, x1, a)
    if c['remonte']:
        # distance au crane : les racines (collees au cuir chevelu) ne bougent pas, les meches libres remontent vers le lobe
        bm = bmesh.new(); bm.from_mesh(bpy.data.objects['T13'].data); bmesh.ops.triangulate(bm, faces=bm.faces); M = np.array(bpy.data.objects['T13'].matrix_world)
        for v in bm.verts: v.co = Vector((np.array(v.co) @ M[:3, :3].T + M[:3, 3]) * 100)
        bv = BVHTree.FromBMesh(bm); dist = np.array([bv.find_nearest(Vector(p))[3] or 0.0 for p in P]); bm.free()
        d = np.maximum(c['zr'] - P[:, 2], 0); w = CO.sm(0.3, 1.5, dist); P[:, 2] = np.where(d > 0, c['zr'] - d * (1 - c['remonte'] * CO.sm(0, c['d1'], d) * w), P[:, 2])
    return P
def corps(zc=None):
    """CORPS15 = copie du corps v5 sans son ancienne tete, peau coupee au plan zc. Le corps v5 d'origine (CORPS5) n'est pas modifie."""
    zc = CO.ZC if zc is None else zc
    o = CO.copie('CORPS5', 'CORPS15'); bm = bmesh.new(); bm.from_mesh(o.data); lab, k = CO.peau(bm); P = np.array([v.co[:] for v in bm.verts]) * 100
    bm.verts.ensure_lookup_table(); suppr = [bm.verts[j] for i in range(lab.max() + 1) if i != k and P[lab == i, 2].min() > 155 and np.abs(P[lab == i, 0]).max() < 11 for j in np.where(lab == i)[0]]
    g = [v for v in bm.verts if lab[v.index] == k]; g += list({e for v in g for e in v.link_edges}) + list({f for v in g for f in v.link_faces})
    bmesh.ops.delete(bm, geom=suppr, context='VERTS'); g = [x for x in g if x.is_valid]
    bmesh.ops.bisect_plane(bm, geom=g, plane_co=Vector((0, 0, zc / 100)), plane_no=Vector((0, 0, 1)), clear_outer=True, dist=1e-6)
    # base du cou plus large (cotes et nuque : naissance des trapezes) ; les vetements proches suivent, pas l'epauliere
    if COU_CORPS['gain']:
        g = COU_CORPS; bm.verts.index_update(); lab, n = CO.iles(bm); P = np.array([v.co[:] for v in bm.verts]) * 100; kk = np.bincount(lab).argmax()
        fixe = np.zeros(len(P), bool)
        for i in range(n):
            m = lab == i
            if i != kk and np.abs(P[m, 0]).max() > 20: fixe |= m
        R = P[(np.abs(P[:, 2] - zc) < 0.02) & (lab == kk)]; c = R[:, :2].mean(0); d = P[:, :2] - c; r = np.hypot(d[:, 0], d[:, 1]); th = np.arctan2(d[:, 1], d[:, 0])
        f = g['devant'] + (g['gain'] - g['devant']) * np.maximum(np.abs(np.cos(th)), 0.5 * (1 + np.sin(th))); w = CO.sm(g['z0'], g['z1'], P[:, 2]) * (1 - CO.sm(g['r0'], g['r1'], r)) * ~fixe
        P[:, :2] = c + d * (1 + f * w)[:, None]
        for v, p in zip(bm.verts, P): v.co = Vector(p / 100)
    E = [e for e in bm.edges if e.is_boundary and all(abs(v.co.z * 100 - zc) < 0.02 for v in e.verts)]; B = sorted(CO.boucles(E), key=len); petits = [e for b in B[:-1] for e in b]
    if petits: bmesh.ops.holes_fill(bm, edges=petits, sides=0)          # crete de la nuque effleuree par le plan : petite boucle rebouchee
    bm.to_mesh(o.data); bm.free(); o.data.update(); return dict(tris=sum(len(p.vertices) - 2 for p in o.data.polygons), anneau=len(CO.anneau(o, zc)), petites_boucles=len(B) - 1)
def _rayon(R, c):
    """Rayon d'un anneau (points ordonnes) autour de c, en fonction de l'angle."""
    R = np.asarray(R); th = np.arctan2(R[:, 1] - c[1], R[:, 0] - c[0]); r = np.hypot(R[:, 0] - c[0], R[:, 1] - c[1]); i = np.argsort(th); th, r = th[i], r[i]
    return lambda t: np.interp(t, th, r, period=2 * math.pi)
def tete(zc=None):
    """T15 = T13 agrandie / descendue (visage intact), coupee a zc ; le cou s'evase jusqu'a la forme de l'anneau du corps."""
    zc = CO.ZC if zc is None else zc; e = EVASE
    o = CO.copie('T13', 'T15'); _pose(o, CO.av(_P(o))); bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.bisect_plane(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces), plane_co=Vector((0, 0, zc / 100)), plane_no=Vector((0, 0, 1)), clear_inner=True, dist=1e-6)
    bm.verts.ensure_lookup_table(); bm.verts.index_update(); P = np.array([v.co[:] for v in bm.verts]) * 100; P0 = P.copy()
    Rb = np.array(CO.anneau(bpy.data.objects['CORPS15'], zc)); ring = np.abs(P[:, 2] - zc) < 0.02; bord = np.array([any(ed.is_boundary for ed in v.link_edges) for v in bm.verts]); ring &= bord
    c = Rb[:, :2].mean(0); rb = _rayon(Rb, c); rh = _rayon(P[ring], c)
    w0 = CO.poids_cou(P); th = np.arctan2(P[:, 1] - c[1], P[:, 0] - c[0]); nuque = 0.5 * (1 + np.sin(th)); cotes = np.abs(np.cos(th))
    H = e['devant'] + e['cotes'] * cotes + e['nuque'] * nuque; t = np.clip((zc + H - P[:, 2]) / H, 0, 1); w = t ** e['expo'] * w0; w[ring] = 1.0
    k = 1 + w * (rb(th) / np.maximum(rh(th), 1e-6) - 1) + e['gras'] * w0 * (1 - w) * (0.4 + 0.6 * np.maximum(cotes, nuque))
    P[:, :2] = c + (P[:, :2] - c) * k[:, None]
    vo = [[ed.other_vert(v).index for ed in v.link_edges] for v in bm.verts]; idx = np.where((w0 > 0) & ~ring)[0]
    for _ in range(e['lisse']):
        M = np.array([P[vo[i]].mean(0) for i in idx]); P[idx] += 0.5 * w0[idx, None] * (M - P[idx])
    for v, p in zip(bm.verts, P): v.co = Vector(p / 100)
    bm.to_mesh(o.data); bm.free(); o.data.update()
    return dict(anneau_tete=int(ring.sum()), anneau_corps=len(Rb), deplacement_max_cm=round(float(np.linalg.norm(P - P0, axis=1).max()), 2), au_dessus_mandibule=round(float(np.linalg.norm(P - P0, axis=1)[w0 == 0].max()), 4))
def accessoires():
    rigide('OEIL13_L', 'OEIL15_L'); rigide('OEIL13_R', 'OEIL15_R'); rigide('OREILLE13_L', 'OREILLE15_L'); rigide('OREILLE13_R', 'OREILLE15_R')
    o = rigide('Cheveux14', 'Cheveux15', pre=serrer); return dict(cheveux_tris=sum(len(p.vertices) - 2 for p in o.data.polygons))
def degager(marge=0.35):
    """Vetements et sangles du corps (pas la peau) : les sommets entres dans le nouveau cou, plus large, sont repousses a sa surface + marge."""
    o = bpy.data.objects['CORPS15']; t = bpy.data.objects['T15']; bm = bmesh.new(); bm.from_mesh(t.data); bmesh.ops.triangulate(bm, faces=bm.faces); bm.normal_update()
    bv = BVHTree.FromBMesh(bm); b2 = bmesh.new(); b2.from_mesh(o.data); lab, k = CO.peau(b2); n = 0; dm = 0.0
    for v in b2.verts:
        if lab[v.index] == k or v.co.z * 100 < CO.ZC + 0.05 or v.co.z * 100 > CO.ZC + 12 or abs(v.co.x) > 0.16: continue
        loc, nr, i, d = bv.find_nearest(v.co)
        if loc is None: continue
        s = (v.co - loc).dot(nr)
        if s < marge / 100: q = loc + nr * (marge / 100); dm = max(dm, (q - v.co).length * 100); v.co = q; n += 1
    b2.to_mesh(o.data); b2.free(); bm.free(); o.data.update(); return dict(repousses=n, max_cm=round(dm, 2))
def degager_cheveux(marge=0.3):
    """Pointes de meches entrees dans les vetements / l'epauliere / les sangles (tete descendue) : repoussees a leur surface + marge."""
    c = bpy.data.objects['CORPS15']; bm = bmesh.new(); bm.from_mesh(c.data); lab, k = CO.peau(bm); bm.faces.ensure_lookup_table()
    for v in bm.verts: v.co = v.co * 100
    bmesh.ops.triangulate(bm, faces=bm.faces); bm.normal_update(); bv = BVHTree.FromBMesh(bm); peau = [lab[f.verts[0].index] == k for f in bm.faces]
    o = bpy.data.objects['Cheveux15']; P = _P(o); n = 0; dm = 0.0
    for i, p in enumerate(P):
        loc, nr, fi, d = bv.find_nearest(Vector(p))
        if loc is None or d > 3 or peau[fi]: continue
        sd = (Vector(p) - loc).dot(nr)
        if sd < marge: q = loc + nr * marge; dm = max(dm, (q - Vector(p)).length); P[i] = np.array(q); n += 1
    bm.free(); _pose(o, P); return dict(repousses=n, max_cm=round(dm, 2))
def materiau():
    """M15_TETE = M13_TETE avec l'albedo et l'emission v15 (raccord de teinte a l'anneau)."""
    m = bpy.data.materials.get('M15_TETE')
    if m: bpy.data.materials.remove(m)
    m = bpy.data.materials['M13_TETE'].copy(); m.name = 'M15_TETE'
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image:
            f = bpy.path.basename(n.image.filepath)
            for q in ('albedo', 'emission'):
                if f.endswith('tete_%s.png' % q):
                    cs = n.image.colorspace_settings.name; im = bpy.data.images.load(K.T9D + '\\chr_fantassin_v15_tete_%s.png' % q, check_existing=False); im.name = 'v15_tete_' + q; im.colorspace_settings.name = cs; n.image = im
    o = bpy.data.objects['T15']; o.data.materials.clear(); o.data.materials.append(m)
def lisser_normales():
    for n in ('T15',):
        for p in bpy.data.objects[n].data.polygons: p.use_smooth = True
def tout(textures=True):
    r = dict(corps=corps(), tete=tete(), soudure=CO.souder(), vetements=degager(), accessoires=accessoires(), cheveux_vetements=degager_cheveux())
    if textures:
        alb, emi, p = CO.peau_cou(); r['peau'] = dict(texels=p['texels'], rapport=p['rapport'])
        K.save(np.clip(alb, 0, 1), K.T9D + '\\chr_fantassin_v15_tete_albedo.png'); K.save(np.clip(emi, 0, 1), K.T9D + '\\chr_fantassin_v15_tete_emission.png'); materiau(); r['consume'] = consumer_corps()
    elif 'M15_TETE' in bpy.data.materials: o = bpy.data.objects['T15']; o.data.materials.clear(); o.data.materials.append(bpy.data.materials['M15_TETE'])
    lisser_normales(); r['assemblage'] = CO.assembler(); r['mesures'] = mesures(); return r

# ---------------------------------------------------------------- mesures de proportion (corps entier)
CLAV = 145.0          # creux entre les clavicules sur le corps v5 (cm), lu sur le rendu de face
def _peau(nom):
    o = bpy.data.objects[nom]; bm = bmesh.new(); bm.from_mesh(o.data); lab, k = CO.peau(bm); P = np.array([v.co[:] for v in bm.verts]) * 100; bm.free(); return P[lab == k], P
def mesures(tete='T15', corps='CORPS15', cheveux='Cheveux15', oreilles=('OREILLE15_L', 'OREILLE15_R')):
    """Hauteur totale / hauteur de tete (menton -> sommet du crane, sans cheveux), cou, epaules. Tout en cm."""
    T = _P(bpy.data.objects[tete]); S, C = _peau(corps); H = _P(bpy.data.objects[cheveux])
    m = (np.abs(T[:, 0]) < 1.5); y0 = T[m, 1].min(); menton = float(T[m & (T[:, 1] < y0 + 4.5), 2].min()); sommet = float(T[:, 2].max()); sol = float(C[:, 2].min()); ht = sommet - menton
    visage = T[T[:, 2] > menton + 0.3 * ht]; lt = float(visage[:, 0].max() - visage[:, 0].min())
    b = np.vstack([T, S]); b = b[b[:, 1] > -9.5 * (ht / 20.13)]; L = []
    for z in np.arange(150.0, menton - 0.9, 0.5):
        m = b[np.abs(b[:, 2] - z) < 0.6]
        if len(m) > 8: L.append(float(m[:, 0].max() - m[:, 0].min()))
    lcou = min(L) if L else 0.0
    acro = S[(S[:, 2] > 142) & (S[:, 2] < 146)]; bi = float(acro[:, 0].max() - acro[:, 0].min()); delt = S[(S[:, 2] > 126) & (S[:, 2] < 140) & (np.abs(S[:, 1]) < 12)]; ld = float(2 * np.percentile(np.abs(delt[:, 0]), 99.5)) if len(delt) else 0
    tot = sommet - sol; r = lambda x: round(float(x), 2)
    return dict(hauteur_totale=r(tot), avec_cheveux=r(H[:, 2].max() - sol), tete=r(ht), nb_tetes=r(tot / ht), menton_z=r(menton), sommet_z=r(sommet), largeur_tete=r(lt),
                cou_menton_clavicules=r(menton - CLAV), cou_en_tetes=r((menton - CLAV) / ht), largeur_cou=r(lcou), cou_sur_tete=r(lcou / lt),
                epaules_acromions=r(bi), epaules_sur_largeur_tete=r(bi / lt), epaules_sur_hauteur_tete=r(bi / ht), largeur_cheveux=r(H[:, 0].max() - H[:, 0].min()))
def mesures14(): return mesures('T14', 'CORPS14', 'Cheveux14')

# ---------------------------------------------------------------- rendus du corps entier
VUES = {'face': (0, 0), '34': (-35, 4), 'profil': (-90, 0), 'profil_c': (90, 0), 'dos': (180, 0), '34c': (35, 4)}
CADRE = ((0, 0, 0.90), 1.95)          # centre (m), hauteur cadree (m) : des semelles au sommet des cheveux
def corps_entier(noms=V15, pre='v15', vues=('face', '34', 'profil', 'dos'), res=(520, 1040), clay=False):
    """Une image par vue, CORPS ENTIER, dans r15 : <pre>_<vue>[_a].png. Renvoie les chemins."""
    RE.reglages(); L = []
    for v in vues:
        p = K.R9 + '\\%s_%s%s.png' % (pre, v, '_a' if clay else ''); K.only(*[n for n in noms if n in bpy.data.objects])
        K.render(p, K.cam('C15_' + v, VUES[v], CADRE[0], CADRE[1]), res, engine='BLENDER_WORKBENCH' if clay else 'BLENDER_EEVEE_NEXT', clay=clay); L.append(p)
    return L
def bande(out, noms=V15, clay=False, vues=('face', '34', 'profil', 'dos'), res=(520, 1040), pre='v15'):
    T = [K.img(p)[..., :3] for p in corps_entier(noms, pre, vues, res, clay)]; K.save(np.hstack(T), out, quality=90); return out
def buste(out, noms=V15, clay=False, vues=('face', '34', 'profil', 'profil_c', 'dos'), res=(480, 480)):
    """Controle secondaire (jamais seul) : tete + epaules."""
    RE.reglages(); T = []
    for v in vues:
        p = K.R9 + '\\_b_%s.png' % v; K.only(*[n for n in noms if n in bpy.data.objects])
        K.render(p, K.cam('C15b', VUES[v], (0, -0.02, 1.56), 0.62), res, engine='BLENDER_WORKBENCH' if clay else 'BLENDER_EEVEE_NEXT', clay=clay); T.append(K.img(p)[..., :3])
    K.save(np.hstack(T), out, quality=90); return out

# ---------------------------------------------------------------- moitie consumee prolongee du cou vers la clavicule gauche (cote +x)
CONSUME = dict(z0=141.5, z1=146.5, x0=-0.4, x1=1.6, x2=11.0, x3=15.5, S=2048)
def _tex_corps(quoi):
    m = bpy.data.objects['CORPS15'].data.materials[0]; b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); s = b.inputs[quoi]
    if not s.is_linked: return None
    n = s.links[0].from_node
    while n.type != 'TEX_IMAGE': n = next(i.links[0].from_node for i in n.inputs if i.is_linked)
    return n
def consumer_corps():
    """La peau du corps, du cou a la clavicule gauche, recoit la matiere consumee de la tete : chaque texel de peau lit la texture de la tete
    au point symetrique par rapport a l'anneau (continuite exacte a la soudure), la ou la tete est consumee ; bord irregulier.
    Le materiau et les textures du corps v5 ne sont pas modifies : copies `Fantassin15` et tex15\chr_fantassin_v15_corps_*.png."""
    import v15_peinture as PE
    g = CONSUME; S = g['S']; o = bpy.data.objects['CORPS15']; src = bpy.data.materials['Fantassin']
    old = bpy.data.materials.get('Fantassin15')
    if old: o.data.materials.clear(); o.data.materials.append(src); bpy.data.materials.remove(old)
    # peau seule (objet temporaire) pour savoir quels texels sont de la peau
    tmp = CO.copie('CORPS15', '_peau15'); bm = bmesh.new(); bm.from_mesh(tmp.data); lab, k = CO.peau(bm); bmesh.ops.delete(bm, geom=[v for v in bm.verts if lab[v.index] != k or v.co.z * 100 < g['z0'] - 2], context='VERTS'); bm.to_mesh(tmp.data); bm.free()
    pos, nor, msk = PE.raster(tmp, S); bpy.data.objects.remove(tmp)
    t = bpy.data.objects['T15']; me = t.data; me.calc_loop_triangles(); Pt = _P(t); tv = np.array([x.vertices[:] for x in me.loop_triangles]); tl = np.array([x.loops[:] for x in me.loop_triangles])
    uv = np.empty(len(me.loops) * 2, 'f4'); me.uv_layers[0].data.foreach_get('uv', uv); uv = uv.reshape(-1, 2); bv = BVHTree.FromPolygons([Vector(p) for p in Pt.tolist()], [tuple(x) for x in tv.tolist()])
    At = K.img(K.T9D + '\\chr_fantassin_v15_tete_albedo.png')[..., :3]; Et = K.img(K.T9D + '\\chr_fantassin_v15_tete_emission.png')[..., :3]; hT, wT = At.shape[:2]
    na = _tex_corps('Base Color'); ne = _tex_corps('Emission Color'); r = {}
    def lire(n):
        im = n.image; w, h = im.size; a = np.empty(w * h * 4, 'f4'); im.pixels.foreach_get(a); return a.reshape(h, w, 4)[::-1, :, :3].copy()
    A = lire(na); E = lire(ne) if ne else np.zeros_like(A)
    if A.shape[0] != S: raise RuntimeError('texture du corps %s != %d' % (A.shape, S))
    x, y, z = pos[..., 0], pos[..., 1], pos[..., 2]
    bruit = 0.5 * np.sin(x * 1.9 + z * 2.3) + 0.3 * np.sin(z * 4.1 - y * 2.7 + 1.0) + 0.2 * np.sin(x * 6.3 + y * 5.1)
    w = CO.sm(g['z0'], g['z1'], z + 1.6 * bruit) * CO.sm(g['x0'], g['x1'], x + 0.5 * bruit) * (1 - CO.sm(g['x2'], g['x3'], x + 1.2 * bruit)) * msk
    ii, jj = np.where(w > 0.01); n = 0
    for i, j in zip(ii, jj):
        p = pos[i, j].astype('f8'); q = Vector((p[0] * 0.75, p[1], 2 * CO.ZC - p[2])); loc, nr, fi, d = bv.find_nearest(q)
        if loc is None: continue
        a, b, c = Pt[tv[fi]]; v0 = b - a; v1 = c - a; v2 = np.array(loc) - a; d00 = v0 @ v0; d01 = v0 @ v1; d11 = v1 @ v1; d20 = v2 @ v0; d21 = v2 @ v1; den = d00 * d11 - d01 * d01 + 1e-18
        bb = (d11 * d20 - d01 * d21) / den; cw = (d00 * d21 - d01 * d20) / den; u = uv[tl[fi]]; U = u[0] * (1 - bb - cw) + u[1] * bb + u[2] * cw
        X = int(np.clip(U[0] * wT, 0, wT - 1)); Y = int(np.clip((1 - U[1]) * hT, 0, hT - 1)); ca = At[Y, X]; ce = Et[Y, X]
        if ca[2] <= ca[0] + 0.02 and ce.max() < 0.08: continue          # la tete n'est pas consumee a cet endroit : la peau du corps reste
        k = float(w[i, j]); A[i, j] = A[i, j] * (1 - k) + ca * k; E[i, j] = E[i, j] * (1 - k) + ce * k; n += 1
    m = src.copy(); m.name = 'Fantassin15'; o.data.materials.clear(); o.data.materials.append(m)
    for quoi, nom, arr in (('Base Color', 'albedo', A), ('Emission Color', 'emission', E)):
        nd = _tex_corps(quoi)
        if nd is None: continue
        p = K.T9D + '\\chr_fantassin_v15_corps_%s.png' % nom; K.save(np.clip(arr, 0, 1), p); cs = nd.image.colorspace_settings.name; im = bpy.data.images.load(p, check_existing=False); im.name = 'v15_corps_' + nom; im.colorspace_settings.name = cs; nd.image = im
    return dict(texels_consumes=n, texels_zone=int(len(ii)), emission_corps=ne is not None)

# ---------------------------------------------------------------- essais chiffres + planche corps entier a cote des references
def essai(ech, menton, textures=True):
    """Tete a l'echelle `ech` (autour du menton), menton pose a la hauteur `menton` (cm), puis toute la chaine."""
    CO.ECH = float(ech); CO.DZ = float(menton) - CO.PIV[2]; return tout(textures)
def _charger(path, h=None, w=None):
    im = bpy.data.images.load(path, check_existing=False)
    if h: W, H = im.size; im.scale(w or max(1, int(round(W * h / H))), h)
    W, H = im.size; a = np.empty(W * H * 4, 'f4'); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(H, W, 4)[::-1, :, :3].copy()
def _boite(a, seuil=0.10):
    """Lignes / colonnes de la silhouette (ecart au coin du fond)."""
    d = np.abs(a - a[4, 4]).sum(2) > seuil; r = np.where(d.any(1))[0]; c = np.where(d.any(0))[0]; return r.min(), r.max(), c.min(), c.max()
REF_A = ('corps_T_et_A_face.png', (1085, 0, 1774, 887))       # vue A (bras abaisses) de la planche corps
def _ref(nom, boite, haut_px, H, W):
    """Reference recadree, mise a l'echelle pour que la figure (semelle -> haut des cheveux) fasse haut_px, semelle alignee sur la ligne sol."""
    a = _charger(K.REFS + '\\' + nom)
    if boite: x0, y0, x1, y1 = boite; a = a[y0:y1, x0:x1]
    r0, r1, c0, c1 = _boite(a); k = haut_px / float(r1 - r0); h = int(round(a.shape[0] * k)); w = int(round(a.shape[1] * k))
    tmp = K.R9 + '\\_ref_tmp.png'; K.save(a, tmp); b = _charger(tmp, h, w); return b, int(round(r1 * k)), int(round((c0 + c1) / 2 * k))
def planche(out, noms=V15, pre='v15', res=(520, 1040), lignes=True):
    """Splash art + vue A de reference + corps entier face / 3-4 / profil / dos, tous a la meme hauteur (semelle -> haut des cheveux)."""
    P = corps_entier(noms, pre, ('face', '34', 'profil', 'dos'), res, clay=False); T = [K.img(p)[..., :3].copy() for p in P]; W, H = res
    m = mesures(); sol = m['sommet_z'] - m['hauteur_totale']; ppm = H / (CADRE[1] * 100)
    row = lambda z: int(round(H / 2 - (z - CADRE[0][2] * 100) * ppm)); rs, rh = row(sol), row(sol + m['avec_cheveux'])
    if lignes:
        for t in T:
            for z, c in ((m['menton_z'], (0.95, 0.3, 0.2)), (m['sommet_z'], (0.2, 0.6, 1.0)), (CLAV, (0.9, 0.85, 0.2))):
                r = row(z); t[max(r - 1, 0):r + 1, :, :] = c
    panneaux = []
    for nom, boite in (('splash_art_final.png', None), REF_A):
        b, rsol, cx = _ref(nom, boite, rs - rh, H, W); can = np.full((H, W, 3), 0.16, 'f4'); dy = rs - rsol; dx = W // 2 - cx
        ys, xs = max(0, dy), max(0, dx); ye, xe = min(H, dy + b.shape[0]), min(W, dx + b.shape[1]); can[ys:ye, xs:xe] = b[ys - dy:ye - dy, xs - dx:xe - dx]; panneaux.append(can)
    K.save(np.hstack(panneaux + T), out, quality=88); return out, m
