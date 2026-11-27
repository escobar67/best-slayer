"""Fantassin v21 : matières de `Fantassin21` (tête peinte rebranchée + peau du corps CUITE) et raccord de texture au cou.
- emplacement 0 `M21_PEAU` : atlas 2048 cuit depuis la matière procédurale `M18_PEAU` (albédo, émission des fissures, rugosité,
  normale du relief) sur un dépliage neuf des faces du corps (les UV HBM sortaient de 0-1 : jusqu'à 7,9 x 3,9) ;
- emplacement 1 `M15_TETE` (albédo / émission peints v15, ORM v13) : faces du VISAGE et du CRÂNE seulement (sommets figés, au-dessus
  de la ligne mâchoire -> oreille -> occiput `CO.ZJ_*`). Le cou de la tête (sous la mâchoire, nuque) passe avec le corps : sa texture
  v14/v15 (« peau_cou ») était striée et portait une bande sombre à la nuque ; la couture de matière remonte ainsi sous la mâchoire et
  sous la lisière des cheveux, où elle est dans l'ombre ou cachée. Les 200 faces du pont de soudure passent aussi avec le CORPS (dépliées avec lui) : avec les UV d'anneau de `v17_anatomie.uv_pont`, chaque coin bas recopiait l'UV du haut
  -> texture étirée en traits verticaux (essai v21a, rejeté) ;
- `raccord()` : sur 3,5 cm sous l'anneau, les texels du corps fondent vers la couleur de l'anneau de la tête (lissée en angle, puis
  exacte sur les 8 derniers mm) ; l'émission de l'anneau (fissures du côté consumé) se prolonge en s'éteignant sur 1 cm.
  La texture de la tête n'est pas modifiée.
    import v21_peau as PE ; PE.matieres() ; PE.deplier() ; PE.cuire() ; PE.raccord() ; PE.final()
"""
import bpy, bmesh, math, os, numpy as np
import v20pc as K, v21_cou as CO

O = 'Fantassin21'; TMP = 'PEAU21_CUISSON'; T = 2048
TX = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v21\tex21"
def nomim(c): return 'chr_fantassin_v21_peau_%s' % c
def ss(a, b, x): t = np.clip((np.asarray(x, 'f8') - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def matieres():
    o = bpy.data.objects[O]; me = o.data
    if 'M15_TETE' not in [m.name for m in me.materials if m]: me.materials.append(bpy.data.materials['M15_TETE'])
    it = [m.name for m in me.materials].index('M15_TETE'); tete = CO.masque_tete(o)
    P0 = K.wco(bpy.data.objects[CO.SRC]); zj = np.interp(P0[:, 1], CO.ZJ_Y, CO.ZJ_Z); fige = tete & (P0[:, 2] - zj > 0.003)
    mi = [it if all(fige[v] for v in p.vertices) else 0 for p in me.polygons]; me.polygons.foreach_set('material_index', mi); me.update()
    return dict(emplacements=[m.name for m in me.materials], faces_tete=sum(1 for x in mi if x == it), faces_corps=sum(1 for x in mi if x == 0))

def deplier(angle=66.0, marge=0.003):
    """Dépliage neuf des seules faces du corps (emplacement 0) ; les UV de la tête et du pont ne bougent pas."""
    o = bpy.data.objects[O]; K.ctx_obj(o); bpy.ops.object.mode_set(mode='EDIT'); bm = bmesh.from_edit_mesh(o.data)
    for f in bm.faces: f.select_set(f.material_index == 0)
    bmesh.update_edit_mesh(o.data)
    bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=marge, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode='OBJECT'); return couverture()

def _raster(tris_uv, N, fn=None):
    """Rastérise des triangles UV (n, 3, 2) ; fn(k, l1, l2, l3, rows, cols) reçoit les texels couverts."""
    cnt = np.zeros((N, N), np.int16)
    for k, (a, b, c) in enumerate(tris_uv):
        xs, ys = (a[0], b[0], c[0]), (a[1], b[1], c[1])
        x0, x1 = max(0, int(min(xs) * N)), min(N - 1, int(max(xs) * N)); y0, y1 = max(0, int(min(ys) * N)), min(N - 1, int(max(ys) * N))
        if x1 < x0 or y1 < y0: continue
        X, Y = np.meshgrid((np.arange(x0, x1 + 1) + 0.5) / N, (np.arange(y0, y1 + 1) + 0.5) / N)
        d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(d) < 1e-14: continue
        l1 = ((b[1] - c[1]) * (X - c[0]) + (c[0] - b[0]) * (Y - c[1])) / d; l2 = ((c[1] - a[1]) * (X - c[0]) + (a[0] - c[0]) * (Y - c[1])) / d; l3 = 1 - l1 - l2
        m = (l1 >= -1e-6) & (l2 >= -1e-6) & (l3 >= -1e-6); cnt[y0:y1 + 1, x0:x1 + 1] += m
        if fn is not None and m.any():
            r, cc = np.nonzero(m); fn(k, l1[r, cc], l2[r, cc], l3[r, cc], r + y0, cc + x0)
    return cnt
def _tris(o, slot):
    me = o.data; me.calc_loop_triangles(); uv = me.uv_layers.active.data; P = K.wco(o); U, V = [], []
    for t in me.loop_triangles:
        if me.polygons[t.polygon_index].material_index != slot: continue
        U.append([uv[l].uv[:] for l in t.loops]); V.append(P[list(t.vertices)])
    return np.array(U), np.array(V)
def couverture(N=512):
    U, _ = _tris(bpy.data.objects[O], 0); c = _raster(U, N)
    return dict(uv_min=U.reshape(-1, 2).min(0).round(3).tolist(), uv_max=U.reshape(-1, 2).max(0).round(3).tolist(),
                remplissage=round(float((c > 0).mean()), 3), recouvrement=round(float((c > 1).sum() / max(1, (c > 0).sum())), 4))

def _image(nom, data):
    im = bpy.data.images.get(nom)
    if im is None or tuple(im.size) != (T, T): im = bpy.data.images.new(nom, T, T, alpha=False, float_buffer=False)
    im.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; return im
def _tmp():
    """Copie de Fantassin21 réduite aux faces du corps, sans modificateur, une seule matière de cuisson (copie de M18_PEAU)."""
    K.remove(TMP); s = bpy.data.objects[O]; o = s.copy(); o.data = s.data.copy(); o.name = TMP; o.data.name = TMP
    o.modifiers.clear(); o.parent = None; o.matrix_world = s.matrix_world.copy(); K.coll('V21_TMP').objects.link(o)
    bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index != 0], context='FACES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); bm.to_mesh(o.data); bm.free()
    m = bpy.data.materials['M18_PEAU'].copy(); m.name = 'M21_PEAU_CUISSON'; o.data.materials.clear(); o.data.materials.append(m)
    for p in o.data.polygons: p.material_index = 0
    return o, m
def cuire(cartes=('normal', 'albedo', 'emission', 'rough'), marge=10):
    """Cuisson Cycles sur l'objet lui-même (pas de sélection vers actif) : la matière procédurale est évaluée en coordonnées objet."""
    o, m = _tmp(); s = bpy.context.scene; nt = m.node_tree; b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    out = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL'); em = nt.nodes.new('ShaderNodeEmission'); tex = nt.nodes.new('ShaderNodeTexImage')
    nt.nodes.active = tex; K.only(TMP); K.ctx_obj(o)
    s.render.engine = 'CYCLES'; s.cycles.samples = 1; s.cycles.device = 'GPU'; s.render.bake.margin = marge; s.render.bake.use_selected_to_active = False
    src = {l.to_socket.name: l.from_socket for l in nt.links if l.to_node == b}; res = {}
    for c in cartes:
        im = _image(nomim(c), c in ('normal', 'rough')); tex.image = im
        for l in list(out.inputs['Surface'].links): nt.links.remove(l)
        if c == 'normal':
            nt.links.new(b.outputs[0], out.inputs['Surface']); bpy.ops.object.bake(type='NORMAL', normal_space='TANGENT', margin=marge)
        else:
            sock = {'albedo': 'Base Color', 'emission': 'Emission Color', 'rough': 'Roughness'}[c]
            for l in list(em.inputs['Color'].links): nt.links.remove(l)
            if sock in src: nt.links.new(src[sock], em.inputs['Color'])
            else: v = b.inputs[sock].default_value; em.inputs['Color'].default_value = (v, v, v, 1) if isinstance(v, float) else v
            em.inputs['Strength'].default_value = 1.0; nt.links.new(em.outputs[0], out.inputs['Surface'])
            bpy.ops.object.bake(type='EMIT', margin=marge)
        os.makedirs(TX, exist_ok=True); im.filepath_raw = TX + '\\%s.png' % im.name; im.file_format = 'PNG'; im.save()
        a = np.array(im.pixels[:]).reshape(T, T, 4)[..., :3]; res[c] = [round(float(x), 3) for x in a.mean((0, 1))]
    return res

def _anneau_tete(o, sigma=20.0):  # « anneau » = ligne de couture visage-crâne / cou
    """Couleur (albédo, émission) de la tête sur l'anneau de soudure selon l'angle autour de l'axe du cou : lue sur les coins des faces
    de TÊTE qui touchent l'anneau (une couleur par coin, puis moyenne par sommet : un sommet sur une couture d'UV reste juste) ;
    renvoie positions, albédo, albédo lissé, émission."""
    me = o.data; tete = CO.masque_tete(o); P = K.wco(o); uv = me.uv_layers.active.data; it = [m.name for m in me.materials].index('M15_TETE')
    nt = bpy.data.materials['M15_TETE'].node_tree; b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    ima = next(l.from_node.image for l in nt.links if l.to_node == b and l.to_socket.name == 'Base Color')
    ime = next(l.from_node.image for l in nt.links if l.to_node == b and l.to_socket.name == 'Emission Color')
    A = np.array(ima.pixels[:]).reshape(ima.size[1], ima.size[0], 4); E = np.array(ime.pixels[:]).reshape(ime.size[1], ime.size[0], 4)
    vt = set(v for p in me.polygons if p.material_index == it for v in p.vertices); anneau = set()
    for p in me.polygons:
        if p.material_index != it: anneau.update(v for v in p.vertices if v in vt)
    def lire(I, u):
        h, w = I.shape[:2]; return np.mean([I[min(h - 1, max(0, int(u[1] * h) + dv)), min(w - 1, max(0, int(u[0] * w) + du)), :3]
                                            for du in (-1, 0, 1) for dv in (-1, 0, 1)], 0)
    ca, ce = {}, {}
    for p in me.polygons:
        if p.material_index != it: continue
        for li in p.loop_indices:
            v = me.loops[li].vertex_index
            if v in anneau: u = uv[li].uv; ca.setdefault(v, []).append(lire(A, u)); ce.setdefault(v, []).append(lire(E, u))
    vs = np.array(sorted(ca)); Pv = P[vs]; ca = np.array([np.mean(ca[v], 0) for v in vs]); ce = np.array([np.mean(ce[v], 0) for v in vs])
    # albédo lissé le long de la ligne (gaussienne de `sigma` mm en distance 3D) : la couture suit des teintes douces
    d = np.linalg.norm(Pv[:, None] - Pv[None], axis=2); g = np.exp(-0.5 * (d / (sigma / 1000)) ** 2); g /= g.sum(1, keepdims=True)
    return Pv, ca, g @ ca, ce, len(vs)

def raccord(haut=0.035, net=0.008, eteint=0.010, sigma=20.0):
    """Texels du corps (et du cou / pont) à moins de `haut` de la ligne de couture visage-crâne / cou (distance 3D) : albédo fondu
    vers la couleur lissée de la ligne, puis exacte sur `net` ; émission de la ligne prolongée en s'éteignant sur `eteint`."""
    from mathutils.kdtree import KDTree
    o = bpy.data.objects[O]; Pv, ca, cl, ce, nv = _anneau_tete(o, sigma); U, V = _tris(o, 0)
    kd = KDTree(len(Pv))
    for i, q in enumerate(Pv): kd.insert(q, i)
    kd.balance()
    keep = np.array([min(kd.find(v)[2] for v in tri) < haut + 0.03 for tri in V]); U, V = U[keep], V[keep]
    ia, ie = bpy.data.images[nomim('albedo')], bpy.data.images[nomim('emission')]
    A = np.array(ia.pixels[:]).reshape(T, T, 4); E = np.array(ie.pixels[:]).reshape(T, T, 4); n = [0]
    def fn(k, l1, l2, l3, r, c):
        Q = V[k, 0] * l1[:, None] + V[k, 1] * l2[:, None] + V[k, 2] * l3[:, None]
        res = [kd.find_n(q, 4) for q in Q]; dmin = np.array([x[0][2] for x in res]); m = dmin < haut
        if not m.any(): return
        idx = [[y[1] for y in x] for x, ok in zip(res, m) if ok]; dd = np.array([[y[2] for y in x] for x, ok in zip(res, m) if ok])
        w4 = 1 / np.maximum(dd, 1e-4); w4 /= w4.sum(1, keepdims=True); idx = np.array(idx)
        t_l = (cl[idx] * w4[..., None]).sum(1); t_a = (ca[idx] * w4[..., None]).sum(1); t_e = (ce[idx] * w4[..., None]).sum(1)
        dm = dmin[m]; w = ss(haut, 0.002, dm)[:, None]; sn = ss(net, 0.001, dm)[:, None]; tgt = t_l * (1 - sn) + t_a * sn
        A[r[m], c[m], :3] = A[r[m], c[m], :3] * (1 - w) + tgt * w
        we = ss(eteint, 0.001, dm)[:, None]; E[r[m], c[m], :3] = np.maximum(E[r[m], c[m], :3] * (1 - w), t_e * we); n[0] += int(m.sum())
    _raster(U, T, fn)
    for im, X in ((ia, A), (ie, E)): im.pixels.foreach_set(X.astype('f4').ravel()); im.save()
    return dict(texels=n[0], sommets_ligne=nv, couleur_ligne_moy=ca.mean(0).round(3).tolist())

def final():
    """M21_PEAU : albédo, ORM (R = 1, G = rugosité, B = 0), normale, émission (force 3,0 comme M18_PEAU) ; spéculaire 0,4."""
    r = np.array(bpy.data.images[nomim('rough')].pixels[:]).reshape(T, T, 4)[..., 0]
    orm = _image(nomim('orm'), True); orm.pixels.foreach_set(np.dstack([np.ones((T, T)), r, np.zeros((T, T)), np.ones((T, T))]).astype('f4').ravel())
    orm.filepath_raw = TX + '\\%s.png' % orm.name; orm.file_format = 'PNG'; orm.save()
    m = bpy.data.materials.get('M21_PEAU') or bpy.data.materials.new('M21_PEAU'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    def tex(c, data):
        n = nt.nodes.new('ShaderNodeTexImage'); n.image = bpy.data.images[nomim(c)]; n.image.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; return n
    nt.links.new(tex('albedo', False).outputs[0], b.inputs['Base Color'])
    sp = nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(tex('orm', True).outputs[0], sp.inputs[0])
    nt.links.new(sp.outputs['Green'], b.inputs['Roughness']); nt.links.new(sp.outputs['Blue'], b.inputs['Metallic'])
    nm = nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(tex('normal', True).outputs[0], nm.inputs['Color']); nt.links.new(nm.outputs[0], b.inputs['Normal'])
    nt.links.new(tex('emission', False).outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = 3.0
    b.inputs['Specular IOR Level'].default_value = 0.4
    o = bpy.data.objects[O]; o.data.materials[0] = m; K.remove(TMP); return m.name
