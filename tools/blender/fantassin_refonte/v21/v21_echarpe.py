"""Fantassin v21 : « anneau noir » autour du cou = écharpe roulée de la cape (`C20_CAPUCHE_BP`, intégrée à `Cape20`).
Cause principale (mesurée) : le haut-poly `C20_CAPUCHE_HP` a TOUTES ses faces retournées (68 352 / 68 352, normales vers l'axe du
boudin : ordre des sommets de `v20_pieces.capuche`) alors que le bas-poly est juste -> la normale tangente cuite est inversée
(canal B moyen 0,11 sur l'écharpe ; 1,0 attendu) : la surface est éclairée « de l'intérieur », d'où le noir brillant.
Cause aggravante : l'atlas tissu v20 a été cuit avec la cage du tissu (extrusion 4,5 cm, rayon 10 cm, `v20_cuisson.CAGE['tissu']`) prévue pour
les grands plis du pantalon et de la cape ; le boudin de l'écharpe ne fait que 5 cm de diamètre : les rayons partent de l'autre côté
du tube et touchent la face opposée du haut-poly -> normale cuite retournée (canal B moyen 0,35, au lieu de ~1), albédo / AO noirs
(albédo moyen 0,09 contre 0,16 sur la cape) -> boudin noir brillant au cou.
Correction : normales du haut-poly recalculées vers l'extérieur (`retourner_hp`), puis recuisson de la SEULE écharpe (copie temporaire des faces de l'écharpe de `Cape20`, mêmes UV) depuis `C20_CAPUCHE_HP`
avec une cage de 6 mm / 1,5 cm, dans des images temporaires recopiées dans l'atlas tissu sur le masque UV de l'écharpe (+3 px) ;
le reste de l'atlas (pantalon, cape) ne change pas. Albédo assombri par l'AO comme `v20_cuisson.assombrir` ; ORM recomposé.
    import v21_echarpe as EC ; EC.copier_atlas() ; EC.diagnostic() ; EC.retourner_hp() ; EC.cuire() ; EC.diagnostic()
"""
import bpy, bmesh, os, numpy as np
from mathutils.kdtree import KDTree
import v20pc as K, v17_cuisson as C17, v21_peau as PE

CAPE, BP, HP, TMP = 'Cape20', 'C20_CAPUCHE_BP', 'C20_CAPUCHE_HP', 'ECHARPE21_CUISSON'
T = 2048; EXTR, DIST = 0.006, 0.015
def im(c): return bpy.data.images['chr_fantassin_v21_tissu_%s' % c]

def copier_atlas():
    """Les fichiers v20 restent intacts : copies `chr_fantassin_v21_tissu_*` (tex21) dans une matière `M21F_TISSU` (copie de
    M20F_TISSU) donnée à Cape20 et Vetements20 (même atlas partagé)."""
    m0 = bpy.data.materials['M20F_TISSU']; m = bpy.data.materials.get('M21F_TISSU') or m0.copy(); m.name = 'M21F_TISSU'
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image and 'v20_tissu' in n.image.name:
            nom = n.image.name.replace('v20_tissu', 'v21_tissu'); x = bpy.data.images.get(nom)
            if x is None:
                x = n.image.copy(); x.name = nom; x.pixels.foreach_set(np.array(n.image.pixels[:], 'f4'))
                os.makedirs(PE.TX, exist_ok=True); x.filepath_raw = PE.TX + '\\%s.png' % nom; x.file_format = 'PNG'; x.save()
            n.image = x
    for o in ('Cape20', 'Vetements20'):
        me = bpy.data.objects[o].data; me.materials[0] = m
    return [n.image.name for n in m.node_tree.nodes if n.type == 'TEX_IMAGE']

def faces_echarpe():
    """Faces de Cape20 dont tous les sommets coïncident avec un sommet de C20_CAPUCHE_BP (à 1 mm)."""
    b = bpy.data.objects[BP]; Pb = K.wco(b); kd = KDTree(len(Pb))
    for i, p in enumerate(Pb): kd.insert(p, i)
    kd.balance(); o = bpy.data.objects[CAPE]; P = K.wco(o); ok = np.array([kd.find(p)[2] < 1e-3 for p in P])
    return [p.index for p in o.data.polygons if all(ok[v] for v in p.vertices)]

def masque(dil=3):
    o = bpy.data.objects[CAPE]; me = o.data; me.calc_loop_triangles(); uv = me.uv_layers.active.data; f = set(faces_echarpe())
    U = np.array([[uv[l].uv[:] for l in t.loops] for t in me.loop_triangles if t.polygon_index in f]); m = PE._raster(U, T) > 0
    for _ in range(dil):
        m = m | np.roll(m, 1, 0) | np.roll(m, -1, 0) | np.roll(m, 1, 1) | np.roll(m, -1, 1)
    return m

def diagnostic():
    m = masque(0); out = {}
    for c in ('albedo', 'normal', 'orm'):
        A = np.array(im(c).pixels[:]).reshape(T, T, 4)[..., :3]; out[c] = A[m].mean(0).round(3).tolist()
    return dict(faces=len(faces_echarpe()), texels=int(m.sum()), **out)

def retourner_hp():
    o = bpy.data.objects[HP]; bm = bmesh.new(); bm.from_mesh(o.data); b = [f.normal.copy() for f in bm.faces]
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); n = sum(1 for f, x in zip(bm.faces, b) if f.normal.dot(x) < 0)
    bm.to_mesh(o.data); bm.free(); o.data.update(); return dict(faces_retournees=n, faces=len(b))

def _tmp():
    K.remove(TMP); s = bpy.data.objects[CAPE]; o = s.copy(); o.data = s.data.copy(); o.name = TMP; o.data.name = TMP
    o.modifiers.clear(); o.parent = None; o.matrix_world = s.matrix_world.copy(); K.coll('V21_TMP').objects.link(o)
    f = set(faces_echarpe()); bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.delete(bm, geom=[x for x in bm.faces if x.index not in f], context='FACES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); bm.to_mesh(o.data); bm.free()
    m = bpy.data.materials.new('M21_ECHARPE_CIBLE'); m.use_nodes = True; o.data.materials.clear(); o.data.materials.append(m)
    return o

def cuire(k_ao=0.45):
    lp = _tmp(); H = [bpy.data.objects[HP]]; s = bpy.context.scene; K.only(HP, TMP); C17._cycles(1)
    s.render.bake.use_selected_to_active = True; s.render.bake.cage_extrusion = EXTR; s.render.bake.max_ray_distance = DIST; s.render.bake.margin = 6
    tmp = {}; res = {}
    try:
        for c in ('normal', 'albedo', 'ao', 'rough'):
            t = C17._image('ECH21_' + c, T, c != 'albedo'); tmp[c] = t; C17._cible([lp], t)
            for o in bpy.data.objects: o.select_set(False)
            H[0].hide_set(False); H[0].select_set(True); lp.hide_set(False); lp.select_set(True); bpy.context.view_layer.objects.active = lp
            if c == 'normal': bpy.ops.object.bake(type='NORMAL', normal_space='TANGENT')
            elif c == 'albedo':
                C17._canal(H, 'Base Color', True)
                try: bpy.ops.object.bake(type='EMIT')
                finally: C17._canal(H, 'Base Color', False)
            elif c == 'ao':
                w = s.world; old = w.light_settings.distance; w.light_settings.distance = 0.02; s.cycles.samples = 64
                try: bpy.ops.object.bake(type='AO')
                finally: w.light_settings.distance = old; s.cycles.samples = 1
            else: bpy.ops.object.bake(type='ROUGHNESS')
    finally:
        s.render.bake.use_selected_to_active = False; C17._nettoyer([lp])
    m = masque(3); G = {c: np.array(t.pixels[:]).reshape(T, T, 4) for c, t in tmp.items()}
    A = np.array(im('albedo').pixels[:]).reshape(T, T, 4); A[m, :3] = G['albedo'][m, :3] * (1 - k_ao + k_ao * G['ao'][m, :1])
    N = np.array(im('normal').pixels[:]).reshape(T, T, 4); N[m, :3] = G['normal'][m, :3]
    O = np.array(im('orm').pixels[:]).reshape(T, T, 4); O[m, 0] = G['ao'][m, 0]; O[m, 1] = G['rough'][m, 0]; O[m, 2] = 0.0
    for c, X in (('albedo', A), ('normal', N), ('orm', O)):
        im(c).pixels.foreach_set(X.astype('f4').ravel()); im(c).save(); res[c] = X[m, :3].mean(0).round(3).tolist()
    for t in tmp.values(): bpy.data.images.remove(t)
    K.remove(TMP); bpy.data.materials.remove(bpy.data.materials['M21_ECHARPE_CIBLE']); return res
