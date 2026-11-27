"""Tete v9 : bas-poly H9_LO depuis H9 (cage du Human Base Mesh deformee) : suppression de l'interieur (orbites, sac de bouche),
coupe plane du cou, reduction du crane et du cou seulement (<= 5 500 triangles, globes compris), un ilot UV (couture a l'arriere), globes."""
import bpy, bmesh, heapq, math, numpy as np
from mathutils import Vector, Matrix
import v10pc as K, v10_forme as F, v10_oreilles as O
Z_COUPE = 148.3
def _act(o):
    for x in bpy.context.view_layer.objects: x.select_set(False)
    o.hide_viewport = False; o.hide_set(False); o.select_set(True); bpy.context.view_layer.objects.active = o
def lo(cible=4580):
    s = bpy.data.objects['H9']
    if 'H9_LO' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['H9_LO'])
    o = s.copy(); o.data = s.data.copy(); o.name = 'H9_LO'; bpy.context.scene.collection.objects.link(o); _act(o)
    P0 = F.base(); io, ib = F.interieur(P0); bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
    assert len(bm.verts) == len(P0)
    prot = bm.verts.layers.float.new('prot'); ore = F.oreilles(P0); E = F.aretes(bpy.data.objects['H9_BASE'])
    Qh = K.co(s) * 100; ore = ore | ((np.abs(Qh[:, 0]) > 5.2) & (Qh[:, 1] > -5.6) & (Qh[:, 1] < -0.3) & (Qh[:, 2] > 162.0) & (Qh[:, 2] < 168.6))
    for _ in range(2):                                     # pavillon + sa racine (tragus, conque) : deux couronnes de plus
        n = ore.copy(); n[E[:, 0]] |= ore[E[:, 1]]; n[E[:, 1]] |= ore[E[:, 0]]; ore = n
    for v in bm.verts:
        p = P0[v.index]; vis = ((p[1] < -7.0) and (155.0 < p[2] < 172.5)) or ((p[1] < -1.5) and (155.0 < p[2] < 164.5))
        v[prot] = 1.0 if (vis or ore[v.index]) else 0.0
    suppr = io | ib
    # pavillon d'origine : aplati en membrane (moyenne des voisins, bord fixe) au lieu d'etre coupe : aucune couture, aucun trou
    Qm = np.array([v.co[:] for v in bm.verts]); cnt = np.zeros(len(Qm)); np.add.at(cnt, E[:, 0], 1); np.add.at(cnt, E[:, 1], 1)
    for _ in range(400):
        sv = np.zeros_like(Qm); np.add.at(sv, E[:, 0], Qm[E[:, 1]]); np.add.at(sv, E[:, 1], Qm[E[:, 0]]); Qm[ore] = (sv / np.maximum(cnt, 1)[:, None])[ore]
    for v in bm.verts:
        if ore[v.index]: v.co = Qm[v.index]; v[prot] = 0.0
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if suppr[v.index]], context='VERTS')
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, Z_COUPE / 100), plane_no=(0, 0, 1), clear_inner=True)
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
    bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.verts.ensure_lookup_table(); pr = [v[prot] for v in bm.verts]
    bm.to_mesh(o.data); bm.free(); nt = len(o.data.polygons)
    if nt > cible:
        g = o.vertex_groups.new(name='reduire')
        for i, w in enumerate(pr): g.add([i], 0.02 if w > 0.5 else 1.0, 'REPLACE')
        m = o.modifiers.new('d', 'DECIMATE'); m.ratio = cible / nt; m.use_symmetry = True; m.symmetry_axis = 'X'
        m.vertex_group = 'reduire'; m.vertex_group_factor = 6.0; bpy.ops.object.modifier_apply(modifier='d')
    for p in o.data.polygons: p.use_smooth = True
    return dict(avant=nt, tris=len(o.data.polygons), sommets=len(o.data.vertices))
def uv(name='H9_LO', gamma=0.42):
    """Un seul ilot : couture sur la ligne mediane arriere, du sommet du crane au bord du cou ; loupe sur le visage."""
    o = bpy.data.objects[name]; _act(o); bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
    top = max(bm.verts, key=lambda v: v.co.z - 5 * abs(v.co.x) - 0.3 * abs(v.co.y + 0.02))
    bord = [v for v in bm.verts if v.is_boundary and v.co.z < 1.49]; bas = max(bord, key=lambda v: v.co.y - 5 * abs(v.co.x))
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
    bm.to_mesh(o.data); bm.free()
    while o.data.uv_layers: o.data.uv_layers.remove(o.data.uv_layers[0])
    o.data.uv_layers.new(name='UVMap')
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.unwrap(method='ANGLE_BASED', margin=0.01)
    try: bpy.ops.uv.minimize_stretch(iterations=60)
    except Exception: pass
    bpy.ops.object.mode_set(mode='OBJECT')
    nl = len(o.data.loops); U = np.empty(nl * 2, 'f4'); o.data.uv_layers[0].data.foreach_get('uv', U); U = U.reshape(-1, 2).astype('f8')
    P = K.co(o); nez = int(np.argmin(P[:, 1] + 50 * np.abs(P[:, 0]) + 0.5 * np.abs(P[:, 2] - 1.645)))
    li = np.empty(nl, 'i4'); o.data.loops.foreach_get('vertex_index', li); c = U[li == nez].mean(0)
    d = U - c; r = np.linalg.norm(d, axis=1); rm = r.max(); U = c + d * ((np.maximum(r, 1e-9) / rm) ** (gamma - 1))[:, None]
    U -= U.min(0); U /= U.max(0).max(); U = 0.01 + U * 0.98; o.data.uv_layers[0].data.foreach_set('uv', U.astype('f4').ravel())
    return dict(couture=n)
def yeux(seg=16, ann=12):
    """Globes (ellipsoides) : OEIL9_R = sain (-X), OEIL9_L = consume (+X). UV = projection de face (x, z) pour recevoir le dessin."""
    Q = K.co(bpy.data.objects['H9']) * 100; cx, cy, cz = F.centre_oeil(Q); E = F.OEIL; out = {}
    for n, sg in (('OEIL9_R', -1), ('OEIL9_L', 1)):
        if n in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[n])
        me = bpy.data.meshes.new(n); o = bpy.data.objects.new(n, me); bpy.context.scene.collection.objects.link(o)
        bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=ann, radius=1.0)
        bmesh.ops.rotate(bm, verts=bm.verts[:], cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(90), 3, 'X'))
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.y > 0.35], context='VERTS')
        uvl = bm.loops.layers.uv.new('UVMap')
        for f in bm.faces:
            f.smooth = True
            for l in f.loops: l[uvl].uv = (l.vert.co.x * 0.5 + 0.5, l.vert.co.z * 0.5 + 0.5)
        bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.to_mesh(me); bm.free()
        o.location = (sg * cx / 100, cy / 100, cz / 100); o.scale = (E['rx'] / 100, E['ry'] / 100, E['rz'] / 100); out[n] = len(me.polygons)
    return out
def tout(cible=4580):
    r = lo(cible); r.update(uv()); r.update(yeux()); r.update(O.construire()); r['total'] = r['tris'] + r['OEIL9_R'] + r['OEIL9_L'] + r['OREILLE10_R'] + r['OREILLE10_L']; return r
