"""Tete v7 : haut-poly T7_HI (multires applique), bas-poly T7_LO (<= 5 500 triangles, un seul ilot UV, couture a
l'arriere du crane sous les cheveux), cuissons haut -> bas (normale, occlusion, courbure) et cartes position / normale."""
import bpy, bmesh, heapq, math, time, os, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v7pc as K

def _dup(src, name, evaluated=False):
    if name in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[name])
    if evaluated:
        dg = bpy.context.evaluated_depsgraph_get(); me = bpy.data.meshes.new_from_object(src.evaluated_get(dg))
        o = bpy.data.objects.new(name, me)
    else:
        o = src.copy(); o.data = src.data.copy(); o.name = name
    bpy.context.scene.collection.objects.link(o); return o
def _act(o):
    for x in bpy.context.view_layer.objects: x.select_set(False)
    o.hide_viewport = False; o.hide_set(False); o.select_set(True); bpy.context.view_layer.objects.active = o

def hi(src='T7'):
    s = bpy.data.objects[src]; s.hide_viewport = False; m = s.modifiers['Multires']; m.levels = m.total_levels
    o = _dup(s, 'T7_HI', True)
    for p in o.data.polygons: p.use_smooth = True
    return len(o.data.polygons)

def lo(src='T7', cible=5400):
    s = bpy.data.objects[src]; o = _dup(s, 'T7_LO'); _act(o)
    bpy.ops.object.multires_base_apply(modifier='Multires'); o.modifiers.clear(); o.data.materials.clear()
    # --- faces interieures (orbites derriere le globe, sac de la bouche) : invisibles de partout
    bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table(); bm.verts.ensure_lookup_table()
    V = [v.co.copy() for v in bm.verts]; F = [[v.index for v in f.verts] for f in bm.faces]
    for n in ('OEIL7_L', 'OEIL7_R'):
        e = bpy.data.objects[n]; b = len(V); V += [e.matrix_world @ v.co for v in e.data.vertices]
        F += [[b + i for i in p.vertices] for p in e.data.polygons]
    t = BVHTree.FromPolygons(V, F); gold = (1 + 5 ** 0.5) / 2; dirs = []
    for i in range(40):
        z = 1 - 2 * (i + 0.5) / 40; r = math.sqrt(1 - z * z); a = 2 * math.pi * i / gold
        dirs.append(Vector((r * math.cos(a), r * math.sin(a), z)))
    cen = Vector((0, -0.03, 1.66)); kill = []
    for f in bm.faces:
        c = f.calc_center_median(); n = f.normal; vis = False
        for d in dirs:
            if d.dot(n) < 0.15: continue
            if t.ray_cast(c + n * 0.0006, d, 0.25)[0] is None: vis = True; break
        if not vis and (c - cen).length < 0.11: kill.append(f)
    nk = len(kill); bmesh.ops.delete(bm, geom=kill, context='FACES')
    # ne garde que la plus grande composante (restes d'orbite ou de bouche detaches)
    seen = set(); comps = []
    for v in bm.verts:
        if v in seen: continue
        st = [v]; c = []
        while st:
            x = st.pop()
            if x in seen: continue
            seen.add(x); c.append(x); st += [e.other_vert(x) for e in x.link_edges]
        comps.append(c)
    comps.sort(key=len); bmesh.ops.delete(bm, geom=[v for c in comps[:-1] for v in c], context='VERTS')
    bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free()
    nt = len(o.data.polygons)
    if nt > cible:
        # le crane (sous les cheveux) et le cou paient la reduction ; visage et oreilles gardent leur maillage
        g = o.vertex_groups.new(name='reduire'); P = K.co(o)
        visage = (P[:, 1] < -0.065) & (P[:, 2] > 1.555) & (P[:, 2] < 1.725)
        oreille = (np.abs(P[:, 0]) > 0.058) & (P[:, 1] > -0.07) & (P[:, 1] < 0.005) & (P[:, 2] > 1.615) & (P[:, 2] < 1.705)
        for i in np.where(~(visage | oreille))[0]: g.add([int(i)], 1.0, 'REPLACE')
        for i in np.where(visage | oreille)[0]: g.add([int(i)], 0.02, 'REPLACE')
        m = o.modifiers.new('d', 'DECIMATE'); m.ratio = cible / nt; m.use_symmetry = True; m.symmetry_axis = 'X'
        m.vertex_group = 'reduire'; m.vertex_group_factor = 6.0
        bpy.ops.object.modifier_apply(modifier='d')
    for p in o.data.polygons: p.use_smooth = True
    return dict(interieures=nk, avant=nt, tris=len(o.data.polygons), sommets=len(o.data.vertices))

def uv(name='T7_LO', gamma=0.62):
    """Un seul ilot : couture sur la ligne mediane arriere, du sommet du crane au bord du cou."""
    o = bpy.data.objects[name]; _act(o); bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
    top = max(bm.verts, key=lambda v: v.co.z - 5 * abs(v.co.x) - 0.3 * abs(v.co.y + 0.02))
    bord = [v for v in bm.verts if v.is_boundary and v.co.z < 1.48]; bas = max(bord, key=lambda v: v.co.y - 5 * abs(v.co.x))
    dist = {top.index: 0.0}; prev = {}; h = [(0.0, top.index)]
    while h:
        d, i = heapq.heappop(h)
        if i == bas.index: break
        if d > dist.get(i, 1e9): continue
        for e in bm.verts[i].link_edges:
            w = e.other_vert(bm.verts[i]); c = e.calc_length() + 40 * abs(w.co.x) + (0.05 if w.co.y < 0 else 0)
            if d + c < dist.get(w.index, 1e9): dist[w.index] = d + c; prev[w.index] = (i, e.index); heapq.heappush(h, (d + c, w.index))
    bm.edges.ensure_lookup_table(); i = bas.index; n = 0
    for e in bm.edges: e.seam = False
    while i != top.index: j, ei = prev[i]; bm.edges[ei].seam = True; i = j; n += 1
    seen = set(); comps = []
    for f in bm.faces:
        if f in seen: continue
        st = [f]; c = []
        while st:
            x = st.pop()
            if x in seen: continue
            seen.add(x); c.append(x)
            for e in x.edges: st += [y for y in e.link_faces if y not in seen]
        comps.append(c)
    comps.sort(key=len); bmesh.ops.delete(bm, geom=[f for c in comps[:-1] for f in c], context='FACES')
    bm.to_mesh(o.data); bm.free()
    while o.data.uv_layers: o.data.uv_layers.remove(o.data.uv_layers[0])
    o.data.uv_layers.new(name='UVMap')
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.unwrap(method='ANGLE_BASED', margin=0.01)
    try: bpy.ops.uv.minimize_stretch(iterations=60)
    except Exception: pass
    bpy.ops.object.mode_set(mode='OBJECT')
    # loupe sur le visage : agrandit le centre de l'ilot (pointe du nez) pour donner la densite de texels au visage
    n = len(o.data.loops); U = np.empty(n * 2, 'f4'); o.data.uv_layers[0].data.foreach_get('uv', U); U = U.reshape(-1, 2).astype('f8')
    P = K.co(o); nez = int(np.argmin(P[:, 1] + 50 * np.abs(P[:, 0]) + 0.5 * np.abs(P[:, 2] - 1.652)))
    li = np.empty(n, 'i4'); o.data.loops.foreach_get('vertex_index', li); c = U[li == nez].mean(0)
    d = U - c; r = np.linalg.norm(d, axis=1); rm = r.max(); U = c + d * ((np.maximum(r, 1e-9) / rm) ** (gamma - 1))[:, None]
    U -= U.min(0); U /= U.max(0).max(); U = 0.01 + U * 0.98
    o.data.uv_layers[0].data.foreach_set('uv', U.astype('f4').ravel())
    # nombre d'ilots
    bm = bmesh.new(); bm.from_mesh(o.data); seen = set(); ilots = 0
    for f in bm.faces:
        if f.index in seen: continue
        ilots += 1; st = [f]
        while st:
            x = st.pop()
            if x.index in seen: continue
            seen.add(x.index)
            for e in x.edges:
                if not e.seam: st += [y for y in e.link_faces if y.index not in seen]
    bm.free(); return dict(couture=n, ilots=ilots)

def _img(name, size, is_float=False, color=(0, 0, 0, 1)):
    if name in bpy.data.images: bpy.data.images.remove(bpy.data.images[name])
    im = bpy.data.images.new(name, size, size, alpha=False, float_buffer=is_float); im.generated_color = color
    im.colorspace_settings.name = 'Non-Color'; return im
def _mat(name, o, im, emit=None):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    if emit:
        e = nt.nodes.new('ShaderNodeEmission'); g = nt.nodes.new('ShaderNodeNewGeometry')
        nt.links.new(g.outputs[emit], e.inputs[0]); nt.links.new(e.outputs[0], out.inputs[0])
    else:
        b = nt.nodes.new('ShaderNodeBsdfDiffuse'); nt.links.new(b.outputs[0], out.inputs[0])
    if im is not None:
        t = nt.nodes.new('ShaderNodeTexImage'); t.image = im; nt.nodes.active = t; t.select = True
    o.data.materials.clear(); o.data.materials.append(m); return m

def cuire(size=2048):
    t0 = time.time(); sc = bpy.context.scene; h = bpy.data.objects['T7_HI']; l = bpy.data.objects['T7_LO']
    K.only('T7_HI', 'T7_LO'); sc.render.engine = 'CYCLES'
    try:
        pr = bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type = 'OPTIX'; pr.get_devices()
        for d in pr.devices: d.use = True
        sc.cycles.device = 'GPU'
    except Exception: sc.cycles.device = 'CPU'
    sc.cycles.samples = 16; sc.render.bake.margin = 16; sc.render.bake.use_clear = True; res = {}
    def run(kind, nom, s2a, **kw):
        t = time.time()
        for o in sc.objects: o.select_set(False)
        l.select_set(True)
        if s2a: h.select_set(True)
        bpy.context.view_layer.objects.active = l
        sc.render.bake.use_selected_to_active = s2a; sc.render.bake.cage_extrusion = 0.006; sc.render.bake.max_ray_distance = 0.012
        bpy.ops.object.bake(type=kind, **kw); res[nom] = round(time.time() - t, 1)
    _mat('b7_hi', h, None)
    _mat('b7_lo', l, _img('b7_normal', size, False, (0.5, 0.5, 1, 1))); run('NORMAL', 'normal', True, normal_space='TANGENT')
    sc.cycles.samples = 48; _mat('b7_lo', l, _img('b7_ao', size, False, (1, 1, 1, 1))); run('AO', 'ao', True)
    sc.cycles.samples = 4
    _mat('b7_hi', h, None, emit='Pointiness'); _mat('b7_lo', l, _img('b7_curv', size, True)); run('EMIT', 'curv', True)
    _mat('b7_hi', h, None, emit='Position'); _mat('b7_lo', l, _img('b7_pos', size, True)); run('EMIT', 'pos', True)
    _mat('b7_hi', h, None, emit='Normal'); _mat('b7_lo', l, _img('b7_nobj', size, True)); run('EMIT', 'nobj', True)
    os.makedirs(K.D7 + r"\bakes7", exist_ok=True)
    for n in ('b7_normal', 'b7_ao', 'b7_curv', 'b7_pos', 'b7_nobj'):
        im = bpy.data.images[n]; a = np.empty(size * size * 4, 'f4'); im.pixels.foreach_get(a)
        np.save(K.D7 + "\\bakes7\\" + n + ".npy", a.reshape(size, size, 4)[::-1, :, :3].astype('f4'))
    res['total'] = round(time.time() - t0, 1); return res

def tout():
    r = dict(hi=hi()); r['lo'] = lo(); r['uv'] = uv(); r['cuisson'] = cuire(); bpy.ops.wm.save_mainfile(); return r
