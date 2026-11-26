"""Tete v14 : raccord du cou au buste du corps v5. Le corps (`CORPS5` = objet `Fantassin` de 05_modele.blend, pose de repos) est coupe
sous son ancienne tete par un plan horizontal (copie `CORPS14`, l'original n'est pas modifie) ; la tete (`T14`, copie de `T13`) est
coupee au meme plan, sa base est fondue sur la peau du corps (forme de l'ancien cou du corps, poids 1 a l'anneau -> 0 plus haut),
puis les deux anneaux recoivent exactement les memes sommets (chaque arete est scindee aux sommets de l'autre). Visage intouche."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v14pc as K
ZC = 152.0            # hauteur du plan de coupe (cm)
HAUT = 3.0            # hauteur de fondu au-dessus de l'anneau (cm)
def sm(a, b, x): t = np.clip((np.asarray(x, 'f8') - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def iles(bm):
    lab = [-1] * len(bm.verts); n = 0
    for v in bm.verts:
        if lab[v.index] >= 0: continue
        st = [v]; lab[v.index] = n
        while st:
            a = st.pop()
            for e in a.link_edges:
                b = e.other_vert(a)
                if lab[b.index] < 0: lab[b.index] = n; st.append(b)
        n += 1
    return np.array(lab), n
def copie(src, nom):
    if nom in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[nom])
    s = bpy.data.objects[src]; o = s.copy(); o.data = s.data.copy(); o.name = nom; o.data.name = nom; o.parent = None; o.matrix_world = s.matrix_world.copy()
    bpy.context.scene.collection.objects.link(o)
    for m in list(o.modifiers): o.modifiers.remove(m)
    return o
def peau(bm):
    bm.verts.index_update(); lab, n = iles(bm); k = np.bincount(lab).argmax(); return lab, k
def arbre_peau():
    """Peau du corps v5 d'origine (avec son ancien cou) : cible de forme pour la base du cou de la tete."""
    o = bpy.data.objects['CORPS5']; bm = bmesh.new(); bm.from_mesh(o.data); lab, k = peau(bm)
    F = [f for f in bm.faces if lab[f.verts[0].index] == k]; idx = {}; V = []
    for f in F:
        for v in f.verts:
            if v.index not in idx: idx[v.index] = len(V); V.append(v.co * 100)
    t = BVHTree.FromPolygons(V, [tuple(idx[v.index] for v in f.verts) for f in F]); bm.free(); return t
def corps(zc=ZC):
    o = copie('CORPS5', 'CORPS14'); bm = bmesh.new(); bm.from_mesh(o.data); lab, k = peau(bm); P = np.array([v.co[:] for v in bm.verts]) * 100
    bm.verts.ensure_lookup_table(); suppr = [bm.verts[j] for i in range(lab.max() + 1) if i != k and P[lab == i, 2].min() > zc + 3 and np.abs(P[lab == i, 0]).max() < 11 for j in np.where(lab == i)[0]]
    g = [v for v in bm.verts if lab[v.index] == k]; g += list({e for v in g for e in v.link_edges}) + list({f for v in g for f in v.link_faces})
    bmesh.ops.delete(bm, geom=suppr, context='VERTS')
    g = [x for x in g if x.is_valid]
    bmesh.ops.bisect_plane(bm, geom=g, plane_co=Vector((0, 0, zc / 100)), plane_no=Vector((0, 0, 1)), clear_outer=True, dist=1e-6)
    bm.to_mesh(o.data); bm.free(); o.data.update(); return dict(tris=sum(len(p.vertices) - 2 for p in o.data.polygons), anneau=len(anneau(o, zc)))
def anneau(o, zc=ZC, bm=None):
    """Sommets du bord a z = zc, ordonnes le long de la boucle."""
    own = bm is None
    if own: bm = bmesh.new(); bm.from_mesh(o.data)
    E = [e for e in bm.edges if e.is_boundary and all(abs(v.co.z * 100 - zc) < 0.02 for v in e.verts)]
    if not E: return []
    nxt = {}
    for e in E:
        for a, b in ((e.verts[0], e.verts[1]), (e.verts[1], e.verts[0])): nxt.setdefault(a, []).append(b)
    v0 = E[0].verts[0]; ring = [v0]; prev = None; cur = v0
    while True:
        c = [x for x in nxt[cur] if x is not prev]
        if not c: break
        prev, cur = cur, c[0]
        if cur is v0: break
        ring.append(cur)
    if own:
        r = [np.array(v.co) * 100 for v in ring]; bm.free(); return r
    return ring
ZM = 156.84
def zmach(y): return ZM + (np.clip(y, -12.3, -3.5) + 12.3) * 0.365        # bord inferieur de la mandibule (menton -> gonion), puis nuque
def poids_cou(P): zl = zmach(P[:, 1]); return sm(zl - 0.6, zl - 2.2, P[:, 2])
SCM = ((6.0, 0.6, 160.5), (2.0, -6.6, 150.0))          # sterno-cleido-mastoidien (cote +x ; miroir pour l'autre)
def modeler(bm, zc, lisse=18, scm=0.22, pomme=0.28):
    """Cou seulement (sous la mandibule) : lissage des plis herites, puis relief doux des sterno-cleido-mastoidiens et de la pomme d'Adam."""
    bm.verts.ensure_lookup_table(); bm.verts.index_update(); P = np.array([v.co[:] for v in bm.verts]) * 100; w = poids_cou(P)
    ring = np.abs(P[:, 2] - zc) < 0.02
    vo = [[e.other_vert(v).index for e in v.link_edges] for v in bm.verts]; idx = np.where(w > 0)[0]
    for _ in range(lisse):
        M = np.array([P[vo[i]].mean(0) for i in idx]); P[idx] += 0.5 * w[idx, None] * (M - P[idx])
    P[ring, 2] = zc
    for v, p in zip(bm.verts, P): v.co = Vector(p / 100)
    bm.normal_update(); N = np.array([v.normal[:] for v in bm.verts])
    def seg(a, b):
        a = np.array(a); b = np.array(b); ab = b - a; t = np.clip((P - a) @ ab / (ab @ ab), 0, 1); return np.linalg.norm(P - (a + t[:, None] * ab), axis=1), t
    d = np.zeros(len(P))
    for sx in (1, -1):
        a, b = SCM; dist, t = seg((a[0] * sx, a[1], a[2]), (b[0] * sx, b[1], b[2])); d += scm * np.exp(-(dist / 0.85) ** 2) * np.sin(np.pi * np.clip(t * 1.15, 0, 1)) ** 0.5
    front = np.where((np.abs(P[:, 0]) < 0.8) & (np.abs(P[:, 2] - 154.4) < 0.8) & (P[:, 1] < -4))[0]
    if len(front): c = np.array([0.0, P[front, 1].min(), 154.4]); d += pomme * np.exp(-(np.linalg.norm((P - c) * np.array([1.0, 1.0, 0.75]), axis=1) / 1.05) ** 2)
    P += N * (d * w)[:, None]
    P[ring, 2] = zc
    for v, p in zip(bm.verts, P): v.co = Vector(p / 100)
def tete(zc=ZC, haut=HAUT):
    T = arbre_peau(); o = copie('T13', 'T14'); bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.bisect_plane(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces), plane_co=Vector((0, 0, zc / 100)), plane_no=Vector((0, 0, 1)), clear_inner=True, dist=1e-6)
    modeler(bm, zc); bm.verts.ensure_lookup_table()
    dmax = 0.0; n = 0
    for v in bm.verts:
        z = v.co.z * 100
        if z > zc + haut: continue
        w = float(sm(zc + haut, zc + 0.2, z)); loc, nr, i, d = T.find_nearest(v.co * 100)
        if loc is None or d > 2.5: continue
        p = v.co * 100; q = p + (loc - p) * w
        if abs(z - zc) < 0.02: q.z = zc
        dmax = max(dmax, (q - p).length); n += 1; v.co = q / 100
    bm.to_mesh(o.data); bm.free(); o.data.update(); return dict(deplaces=n, dmax_cm=round(dmax, 2))
def _theta(p, c): return math.atan2(p[1] - c[1], p[0] - c[0])
def souder(zc=ZC, tol=0.08):
    """Meme anneau des deux cotes : chaque sommet d'un anneau est insere dans l'arete correspondante de l'autre (ou confondu a moins de tol cm)."""
    oc = bpy.data.objects['CORPS14']; ot = bpy.data.objects['T14']; bc = bmesh.new(); bc.from_mesh(oc.data); bt = bmesh.new(); bt.from_mesh(ot.data)
    rc = anneau(oc, zc, bc); rt = anneau(ot, zc, bt); c = np.mean([np.array(v.co) for v in rc], 0)
    def ordonner(r):
        r = list(r); a = [_theta(v.co, c) for v in r]
        if sum(((a[(i + 1) % len(a)] - a[i] + math.pi) % (2 * math.pi) - math.pi) for i in range(len(a))) < 0: r.reverse()
        i0 = int(np.argmin([_theta(v.co, c) for v in r])); return r[i0:] + r[:i0]
    rc = ordonner(rc); rt = ordonner(rt)
    # 1. les sommets de la tete se posent sur la courbe du corps (point le plus proche de la polyligne)
    Pc = [np.array(v.co) for v in rc]
    def proche(p):
        best = None
        for i in range(len(Pc)):
            a, b = Pc[i], Pc[(i + 1) % len(Pc)]; ab = b - a; t = float(np.clip((p - a) @ ab / (ab @ ab + 1e-18), 0, 1)); q = a + ab * t; d = float(np.linalg.norm(p - q))
            if best is None or d < best[0]: best = (d, i, t, q)
        return best
    ecart = 0.0; ins = {}                                # arete i du corps -> [(t, sommet de la tete)]
    for v in rt:
        d, i, t, q = proche(np.array(v.co)); ecart = max(ecart, d * 100); L = float(np.linalg.norm(Pc[(i + 1) % len(Pc)] - Pc[i])) * 100
        if t * L < tol: v.co = Vector(Pc[i])
        elif (1 - t) * L < tol: v.co = Vector(Pc[(i + 1) % len(Pc)])
        else: v.co = Vector(q); ins.setdefault(i, []).append((t, v))
    # 2. le corps recoit les sommets de la tete
    nc = 0
    for i, L in ins.items():
        a, b = rc[i], rc[(i + 1) % len(rc)]; cur = a; t0 = 0.0
        for t, v in sorted(L, key=lambda x: x[0]):
            e = next((e for e in cur.link_edges if e.other_vert(cur) is b), None)
            if e is None: continue
            ne, nv = bmesh.utils.edge_split(e, cur, (t - t0) / max(1 - t0, 1e-9)); nv.co = v.co.copy(); cur = nv; t0 = t; nc += 1
    # 3. la tete recoit les sommets du corps qu'elle n'a pas
    rc2 = ordonner(anneau(oc, zc, bc)); rt = ordonner(anneau(ot, zc, bt)); Pt = [np.array(v.co) for v in rt]; nt = 0; ins = {}
    for v in rc2:
        p = np.array(v.co); best = None
        for i in range(len(Pt)):
            a, b = Pt[i], Pt[(i + 1) % len(Pt)]; ab = b - a; t = float(np.clip((p - a) @ ab / (ab @ ab + 1e-18), 0, 1)); d = float(np.linalg.norm(p - (a + ab * t)))
            if best is None or d < best[0]: best = (d, i, t)
        d, i, t = best
        if min(np.linalg.norm(p - Pt[i]), np.linalg.norm(p - Pt[(i + 1) % len(Pt)])) * 100 < 1e-4: continue
        ins.setdefault(i, []).append((t, v))
    for i, L in ins.items():
        a, b = rt[i], rt[(i + 1) % len(rt)]; cur = a; t0 = 0.0
        for t, v in sorted(L, key=lambda x: x[0]):
            e = next((e for e in cur.link_edges if e.other_vert(cur) is b), None)
            if e is None: continue
            ne, nv = bmesh.utils.edge_split(e, cur, (t - t0) / max(1 - t0, 1e-9)); nv.co = v.co.copy(); cur = nv; t0 = t; nt += 1
    for bm, o in ((bc, oc), (bt, ot)):
        bmesh.ops.remove_doubles(bm, verts=[v for v in bm.verts if abs(v.co.z * 100 - zc) < 0.02 and any(e.is_boundary for e in v.link_edges)], dist=1e-7)
        big = [f for f in bm.faces if len(f.verts) > 4]
        if big: bmesh.ops.triangulate(bm, faces=big)
        bm.to_mesh(o.data); o.data.update()
    bc.free(); bt.free(); A = anneau(oc, zc); B = anneau(ot, zc)
    dd = [min(float(np.linalg.norm(a - b)) for b in B) for a in A] + [min(float(np.linalg.norm(a - b)) for b in A) for a in B]
    return dict(corps=len(A), tete=len(B), ajoutes_corps=nc, ajoutes_tete=nt, ecart_avant_cm=round(ecart, 3), ecart_max_cm=round(max(dd), 5), perimetre_cm=round(sum(float(np.linalg.norm(A[i] - A[(i + 1) % len(A)])) for i in range(len(A))), 1))
def assembler(extra=()):
    """Test d'assemblage : copie soudee tete + corps (ASSEMBLAGE14). Renvoie le nombre d'aretes de bord restantes pres de l'anneau (0 = aucun vide)."""
    if 'ASSEMBLAGE14' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['ASSEMBLAGE14'])
    bm = bmesh.new(); mats = []
    for n in ('CORPS14', 'T14'):
        o = bpy.data.objects[n]; b2 = bmesh.new(); b2.from_mesh(o.data); me = bpy.data.meshes.new('tmp'); b2.to_mesh(me); b2.free(); k0 = len(mats); mats += list(o.data.materials)
        for p in me.polygons: p.material_index += k0
        bm.from_mesh(me); bpy.data.meshes.remove(me)
    V = [v for v in bm.verts if abs(v.co.z * 100 - ZC) < 0.02]; n0 = len(V)
    bmesh.ops.remove_doubles(bm, verts=V, dist=2e-6); bm.normal_update()
    bord = [e for e in bm.edges if e.is_boundary and all(abs(v.co.z * 100 - ZC) < 0.02 for v in e.verts)]
    me = bpy.data.meshes.new('ASSEMBLAGE14'); bm.to_mesh(me); bm.free()
    for m in mats: me.materials.append(m)
    for p in me.polygons: p.use_smooth = True
    o = bpy.data.objects.new('ASSEMBLAGE14', me); bpy.context.scene.collection.objects.link(o)
    return dict(sommets_anneau_avant=n0, bords_restants=len(bord), tris=sum(len(p.vertices) - 2 for p in me.polygons))

# ---------------------------------------------------------------- textures : la peau du cou rejoint celle du corps a l'anneau
SRC13 = K.D9[:-2] + r'13\tex13\chr_fantassin_v13_tete_%s.png'
def _img_corps(quoi):
    m = bpy.data.objects['CORPS5'].data.materials[0]; b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); s = b.inputs[quoi]
    if not s.is_linked: return None
    n = s.links[0].from_node
    while n.type != 'TEX_IMAGE':
        n = next(i.links[0].from_node for i in n.inputs if i.is_linked)
    im = n.image; w, h = im.size; a = np.empty(w * h * 4, 'f4'); im.pixels.foreach_get(a); a = a.reshape(h, w, 4)[::-1, :, :3].copy()
    # Image.pixels d'une image 8 bits = valeurs du fichier (pas de conversion a faire)
    return a
def peau_cou(zc=ZC, haut=2.8, S=2048, pos=None, msk=None, alb=None, emi=None):
    """Albedo / emission de la tete : au-dessus de l'anneau, fondu vers les texels du corps (lus au point le plus proche de l'anneau du corps)
    et rapprochement doux de la teinte de la peau saine du cou. Rien n'est touche au-dessus de la mandibule."""
    import v14_peinture as PE
    o = bpy.data.objects['T14']
    if pos is None: pos, nor, msk = PE.raster(o, S)
    alb = K.img(SRC13 % 'albedo')[..., :3] if alb is None else alb; emi = K.img(SRC13 % 'emission')[..., :3] if emi is None else emi
    c = bpy.data.objects['CORPS14']; me = c.data; me.calc_loop_triangles(); Pc = K.co(c) * 100
    tv = np.array([t.vertices[:] for t in me.loop_triangles]); tl = np.array([t.loops[:] for t in me.loop_triangles]); uv = np.empty(len(me.loops) * 2, 'f4'); me.uv_layers[0].data.foreach_get('uv', uv); uv = uv.reshape(-1, 2)
    cen = Pc[tv].mean(1); near = (np.abs(cen[:, 2] - zc) < 3) & (np.abs(cen[:, 0]) < 10) & (cen[:, 1] > -10) & (cen[:, 1] < 7); ids = np.where(near)[0]
    bv = BVHTree.FromPolygons([Vector(p) for p in Pc.tolist()], [tuple(t) for t in tv[ids].tolist()])
    A = _img_corps('Base Color'); E = _img_corps('Emission Color'); hA, wA = A.shape[:2]
    sel = msk & (pos[..., 2] < zc + haut + 0.8) & (pos[..., 2] > zc - 0.5); ii, jj = np.where(sel); ca = np.zeros((len(ii), 3), 'f4'); ce = np.zeros((len(ii), 3), 'f4')
    for k, (i, j) in enumerate(zip(ii, jj)):
        p = pos[i, j].astype('f8'); q = Vector((p[0], p[1], min(p[2], zc - 0.15))); loc, nr, fi, d = bv.find_nearest(q)
        if loc is None: continue
        t = ids[fi]; a, b, cc = Pc[tv[t]]; v0 = b - a; v1 = cc - a; v2 = np.array(loc) - a; d00 = v0 @ v0; d01 = v0 @ v1; d11 = v1 @ v1; d20 = v2 @ v0; d21 = v2 @ v1; den = d00 * d11 - d01 * d01 + 1e-18
        bb = (d11 * d20 - d01 * d21) / den; cw = (d00 * d21 - d01 * d20) / den; u = uv[tl[t]]; U = u[0] * (1 - bb - cw) + u[1] * bb + u[2] * cw
        x = int(np.clip(U[0] * wA, 0, wA - 1)); y = int(np.clip((1 - U[1]) * hA, 0, hA - 1)); ca[k] = A[y, x]
        if E is not None: ce[k] = E[y, x]
    z = pos[ii, jj, 2]; P = pos[ii, jj]; n = 0.5 * np.sin(P[:, 0] * 3.1 + P[:, 1] * 1.7) + 0.5 * np.sin(P[:, 1] * 4.3 - P[:, 0] * 2.2 + 1.3)
    w = sm(zc + haut, zc + 0.3, z); a0 = alb[ii, jj]; cons = a0[:, 2] > a0[:, 0] + 0.02; wc = sm(0.42, 0.58, w + 0.22 * n * (w > 0.02) * (w < 0.98)); ww = np.where(cons, wc, w)[:, None]
    # teinte : la peau saine du cou glisse vers celle du corps (rapport borne), de la mandibule a l'anneau
    sain = ~cons & (z < zc + haut) & (z > zc + 0.5); rap = np.clip(np.median(ca[~cons & (w > 0.9)], 0) / np.maximum(np.median(a0[~cons & (w > 0.9)], 0), 1e-3), 0.8, 1.25)
    cou = msk & (pos[..., 2] < 158.5) & (pos[..., 2] >= zc - 0.5) & (alb[..., 2] <= alb[..., 0] + 0.02); zl = zmach(pos[..., 1]); g = sm(zl - 0.8, zc + 1.0, pos[..., 2]) * cou
    alb = alb * (1 + (rap - 1)[None, None] * g[..., None]); a0 = alb[ii, jj]
    alb[ii, jj] = a0 * (1 - ww) + ca * ww; emi[ii, jj] = emi[ii, jj] * (1 - ww) + ce * ww
    m = msk.astype('f4'); alb = np.where(msk[..., None], alb, PE.pyramide(alb, m))
    return alb, emi, dict(texels=int(len(ii)), rapport=[round(float(x), 3) for x in rap], pos=pos, msk=msk)
