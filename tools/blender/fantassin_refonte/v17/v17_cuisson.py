"""Fantassin v17 : regroupement des pièces, dépliage UV, cuisson Cycles des matières procédurales en atlas 2048
(albédo sRGB, normale tangente OpenGL, ORM = occlusion / rugosité / métal, émission), matériaux finaux à images (ceux du GLB).
Atlas : PEAU (peau du corps, normale cuite depuis le multirésolution HBM niveau 3), CUIR (cuir, laiton, semelles, bandages),
DRAP (pantalon, jupe de drap, cape + doublure, dalles de pierre de l'épaulière).
"""
import bpy, bmesh, os, numpy as np
import v17pc as K

GROUPES = {
    'Equipement': ('M17_CUIR', 'M17_LAITON', 'M17_SEMELLE', 'M17_BANDE'),
    'Vetements': ('M17_TISSU',),
}
def _mats(o): return {m.name for m in o.data.materials if m}
def regrouper():
    """Objets finaux : Equipement (cuir/laiton/semelles/bandages), Vetements (pantalon + lanières de drap de la jupe),
    Cape (cape seule : os de cape), Epauliere (dalles de pierre : os epauliere). Les pièces E17_* restent dans le fichier (copies)."""
    E = [o for o in bpy.data.objects if o.name.startswith('E17_') and o.type == 'MESH']
    tri = {'Equipement': [], 'Vetements': [], 'Cape': [], 'Epauliere': []}
    for o in E:
        if o.name == 'E17_CAPE': tri['Cape'].append(o)
        elif o.name.startswith('E17_DALLE'): tri['Epauliere'].append(o)
        elif o.name == 'E17_PANTALON' or o.name.startswith('E17_JUPE_DRAP'): tri['Vetements'].append(o)
        else: tri['Equipement'].append(o)
    out = {}
    for g, objs in tri.items():
        K.remove(g); cs = []
        for o in objs:
            c = o.copy(); c.data = o.data.copy(); c.name = 'tmp_' + o.name; K.coll('V17_FINAL').objects.link(c); cs.append(c.name)
        j = K.joindre(cs, g) if len(cs) > 1 else bpy.data.objects[cs[0]]
        j.name = g; j.data.name = g; out[g] = (len(objs), K.tris(j))
    return out

def deplier(noms, marge=0.004, angle=60.0):
    """Dépliage par projection intelligente de chaque objet puis empaquetage commun (un atlas pour tous les objets donnés)."""
    objs = [bpy.data.objects[n] for n in noms]
    for o in objs: o.hide_viewport = False; o.hide_set(False)          # un objet masqué n'entre pas en édition : îlots superposés
    for o in objs:
        while len(o.data.uv_layers) > 1: o.data.uv_layers.remove(o.data.uv_layers[-1])
        if not o.data.uv_layers: o.data.uv_layers.new(name='UVMap')
    K.ctx_obj(objs[0])
    for o in objs[1:]: o.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=np.radians(angle), island_margin=marge, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.pack_islands(udim_source='CLOSEST_UDIM', rotate=True, margin=marge)
    bpy.ops.object.mode_set(mode='OBJECT')
    return chevauchement(noms)
def chevauchement(noms, n=512):
    """Part des texels couverts par au moins deux triangles UV (rastérisation grossière 512 ; 0 = aucun îlot superposé)."""
    G = np.zeros((n, n), np.int32)
    for nm in noms:
        o = bpy.data.objects[nm]; uv = o.data.uv_layers.active.data; o.data.calc_loop_triangles()
        for t in o.data.loop_triangles:
            U = np.array([uv[i].uv[:] for i in t.loops]) * n; x0, y0 = np.floor(U.min(0)).astype(int); x1, y1 = np.ceil(U.max(0)).astype(int)
            xs, ys = np.meshgrid(np.arange(max(x0, 0), min(x1, n)) + 0.5, np.arange(max(y0, 0), min(y1, n)) + 0.5)
            if xs.size == 0: continue
            a, b, c = U; d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
            if abs(d) < 1e-12: continue
            l1 = ((b[1] - c[1]) * (xs - c[0]) + (c[0] - b[0]) * (ys - c[1])) / d; l2 = ((c[1] - a[1]) * (xs - c[0]) + (a[0] - c[0]) * (ys - c[1])) / d
            m = (l1 >= 0) & (l2 >= 0) & (l1 + l2 <= 1); G[ys[m].astype(int), xs[m].astype(int)] += 1
    return round(float((G > 1).sum()) / max(1, (G > 0).sum()), 3)
def repacker(nom, marge=0.003):
    """Garde les îlots UV existants (peau HBM) et les réempaquette pour remplir l'atlas."""
    o = bpy.data.objects[nom]; K.ctx_obj(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.average_islands_scale(); bpy.ops.uv.pack_islands(rotate=True, margin=marge)
    bpy.ops.object.mode_set(mode='OBJECT')

# ---------------------------------------------------------------- cuisson
def _image(nom, taille, data=False):
    im = bpy.data.images.get(nom)
    if im is None or tuple(im.size) != (taille, taille):
        if im: bpy.data.images.remove(im)
        im = bpy.data.images.new(nom, taille, taille, alpha=False, float_buffer=False)
    im.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; return im
def _cible(objs, im):
    for o in objs:
        for m in o.data.materials:
            nt = m.node_tree; n = nt.nodes.get('CIBLE17') or nt.nodes.new('ShaderNodeTexImage'); n.name = 'CIBLE17'; n.image = im
            n.location = (1200, 400); nt.nodes.active = n; n.select = True
def _nettoyer(objs):
    for o in objs:
        for m in o.data.materials:
            n = m.node_tree.nodes.get('CIBLE17')
            if n: m.node_tree.nodes.remove(n)
def _cycles(samples=8):
    s = bpy.context.scene; s.render.engine = 'CYCLES'; s.cycles.samples = samples; s.cycles.use_denoising = False
    try:
        pr = bpy.context.preferences.addons['cycles'].preferences; pr.get_devices()
        if any(d.type != 'CPU' for d in pr.devices): s.cycles.device = 'GPU'
    except Exception: pass
    s.render.bake.margin = 8; s.render.bake.use_clear = True; s.render.bake.use_selected_to_active = False; s.render.bake.target = 'IMAGE_TEXTURES'
def _selection(objs, actif=None):
    K.ctx_obj(objs[0])
    for o in objs[1:]: o.select_set(True)
    if actif is not None:
        actif.hide_set(False); actif.hide_viewport = False; actif.hide_render = False; actif.select_set(True); bpy.context.view_layer.objects.active = objs[0]
def _canal(objs, entree, on):
    """Remplace temporairement la sortie de chaque matière par une émission = valeur / couleur branchée sur `entree` du BSDF
    (cuisson EMIT : albédo exact même pour les métaux, rugosité, métal)."""
    for o in objs:
        for m in o.data.materials:
            nt = m.node_tree; out = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL'); b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
            if on:
                e = nt.nodes.new('ShaderNodeEmission'); e.name = 'CANAL17'; s_ = b.inputs[entree]; e.inputs['Strength'].default_value = 1.0
                if s_.links: nt.links.new(s_.links[0].from_socket, e.inputs['Color'])
                else:
                    v = s_.default_value; e.inputs['Color'].default_value = tuple(v) if hasattr(v, '__len__') else (v, v, v, 1)
                nt.links.new(e.outputs[0], out.inputs['Surface'])
            else:
                e = nt.nodes.get('CANAL17')
                if e: nt.nodes.remove(e)
                nt.links.new(b.outputs[0], out.inputs['Surface'])
def _metal_swap(objs, on):
    """Remplace temporairement la sortie de chaque matière par une émission = valeur de métal (cuisson EMIT -> canal B de l'ORM)."""
    for o in objs:
        for m in o.data.materials:
            nt = m.node_tree; out = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL'); b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
            if on:
                e = nt.nodes.new('ShaderNodeEmission'); e.name = 'METAL17'; v = b.inputs['Metallic'].default_value
                e.inputs['Color'].default_value = (v, v, v, 1); e.inputs['Strength'].default_value = 1.0; nt.links.new(e.outputs[0], out.inputs['Surface'])
            else:
                e = nt.nodes.get('METAL17')
                if e: nt.nodes.remove(e)
                nt.links.new(b.outputs[0], out.inputs['Surface'])
def _bake(objs, haut=None, **kw):
    """bpy.ops.object.bake avec un contexte explicite (le minuteur n'a pas de sélection)."""
    sel = list(objs) + ([haut] if haut is not None else [])
    win = bpy.context.window_manager.windows[0]; area = next((a for a in win.screen.areas if a.type == 'VIEW_3D'), win.screen.areas[0])
    with bpy.context.temp_override(window=win, area=area, selected_objects=sel, selected_editable_objects=sel, active_object=objs[0], object=objs[0]):
        return bpy.ops.object.bake(**kw)
ETAPES = ('albedo', 'rough', 'emission', 'metal', 'normal', 'ao', 'orm')
def cuire(nom_atlas, noms, etapes=ETAPES, taille=2048, haut=None, extr=0.02, dist=0.06):
    """Cuisson d'un atlas pour les objets `noms` (UV déjà faits), étape par étape (un appel MCP par étape lourde : < 140 s).
    haut = objet haute définition (normale cuite depuis lui, sélection vers actif)."""
    objs = [bpy.data.objects[n] for n in noms]; _cycles(8); out = {}
    for o in objs: o.hide_set(False); o.hide_viewport = False; o.hide_render = False
    nomim = lambda suf: 'chr_fantassin_v17_%s_%s' % (nom_atlas, suf)
    def sauver(im): im.filepath_raw = K.TX + '\\%s.png' % im.name; im.file_format = 'PNG'; im.save()
    def bake(typ, im, **kw):
        _cible(objs, im); _selection(objs, None); bpy.ops.object.bake(type=typ, use_selected_to_active=False, **kw); sauver(im)
    for e in etapes:
        if e == 'albedo':
            _canal(objs, 'Base Color', True)
            try: bake('EMIT', _image(nomim(e), taille))
            finally: _canal(objs, 'Base Color', False)
        elif e == 'rough': bake('ROUGHNESS', _image(nomim(e), taille, True))
        elif e == 'emission': bake('EMIT', _image(nomim(e), taille))
        elif e == 'metal':
            _metal_swap(objs, True)
            try: bake('EMIT', _image(nomim(e), taille, True))
            finally: _metal_swap(objs, False)
        elif e == 'normal':
            im = _image(nomim(e), taille, True)
            if haut:
                h = bpy.data.objects[haut]; _cible(objs, im); _selection(objs, h); bpy.context.view_layer.objects.active = objs[0]
                bpy.ops.object.bake(type='NORMAL', normal_space='TANGENT', use_selected_to_active=True, cage_extrusion=extr, max_ray_distance=dist); sauver(im)
            else: bake('NORMAL', im, normal_space='TANGENT')
        elif e == 'ao':
            w = bpy.context.scene.world; old = w.light_settings.distance; w.light_settings.distance = 0.06     # AO de contact (6 cm), pas 10 m
            bpy.context.scene.cycles.samples = 16
            try: bake('AO', _image(nomim(e), taille, True))
            finally: w.light_settings.distance = old
        elif e == 'orm':
            def px(n):
                im = bpy.data.images[nomim(n)]; return np.array(im.pixels[:]).reshape(taille, taille, 4)
            orm = np.dstack([px('ao')[..., 0], px('rough')[..., 0], px('metal')[..., 0], np.ones((taille, taille))])
            O = _image(nomim('orm'), taille, True); O.pixels.foreach_set(orm.astype('f4').ravel()); sauver(O)
        out[e] = nomim(e)
    _nettoyer(objs); return out

def materiau_final(nom_atlas, emission_force=3.0):
    """Principled à images : albédo, ORM (G rugosité, B métal ; R occlusion lu par l'exporteur glTF), normale, émission."""
    nom = 'M17F_' + nom_atlas.upper(); m = bpy.data.materials.get(nom) or bpy.data.materials.new(nom); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new('ShaderNodeOutputMaterial'); out.location = (900, 0)
    b = nt.nodes.new('ShaderNodeBsdfPrincipled'); b.location = (500, 0); nt.links.new(b.outputs[0], out.inputs[0])
    def tex(suf, y, data):
        n = nt.nodes.new('ShaderNodeTexImage'); n.location = (-500, y); n.image = bpy.data.images['chr_fantassin_v17_%s_%s' % (nom_atlas, suf)]
        n.image.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; return n
    a = tex('albedo', 400, False); nt.links.new(a.outputs[0], b.inputs['Base Color'])
    o = tex('orm', 100, True); sp = nt.nodes.new('ShaderNodeSeparateColor'); sp.location = (-150, 100); nt.links.new(o.outputs[0], sp.inputs[0])
    nt.links.new(sp.outputs[1], b.inputs['Roughness']); nt.links.new(sp.outputs[2], b.inputs['Metallic'])
    nn = tex('normal', -200, True); nm = nt.nodes.new('ShaderNodeNormalMap'); nm.location = (-150, -200); nt.links.new(nn.outputs[0], nm.inputs['Color']); nt.links.new(nm.outputs[0], b.inputs['Normal'])
    e = tex('emission', -500, False); nt.links.new(e.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = emission_force
    return m
def appliquer_final(noms, nom_atlas, garder=('M15_TETE',)):
    m = materiau_final(nom_atlas)
    for n in noms:
        o = bpy.data.objects[n]
        for i, mm in enumerate(o.data.materials):
            if mm is None or mm.name not in garder: o.data.materials[i] = m
        # une seule matière finale par objet (hors tête) : fusion des emplacements identiques
        K.ctx_obj(o); bpy.ops.object.material_slot_remove_unused()
    return m.name

def preparer(cible_equipement=12000):
    """Objets finaux depuis les pièces E17_* (matières procédurales) : regroupement, réduction de l'équipement (dissolution planaire
    puis effondrement jusqu'à `cible_equipement` triangles), dépliage UV des atlas CUIR et DRAP, réempaquetage de la peau."""
    r = regrouper(); o = bpy.data.objects['Equipement']
    m = o.modifiers.new('dec', 'DECIMATE'); m.decimate_type = 'DISSOLVE'; m.angle_limit = 0.035; m.use_dissolve_boundaries = False; K.appliquer_mods(o)
    if K.tris(o) > cible_equipement:
        m = o.modifiers.new('dec', 'DECIMATE'); m.ratio = cible_equipement / K.tris(o); K.appliquer_mods(o)
    deplier(['Equipement']); deplier(['Vetements', 'Cape', 'Epauliere'])
    p = bpy.data.objects['PEAU17']
    for i, mm in enumerate(p.data.materials): p.data.materials[i] = bpy.data.materials['M17_PEAU']
    r['Equipement'] = K.tris(o); return r

def refaire_drap():
    """Recrée Vetements / Cape / Epauliere depuis les pièces E17 (matières procédurales), les déplie (atlas DRAP), sans toucher
    Equipement ni Fantassin. Poids à refaire ensuite (v17_rig.transferer / cape / epauliere)."""
    E = [o for o in bpy.data.objects if o.name.startswith('E17_') and o.type == 'MESH']
    tri = {'Vetements': [o for o in E if o.name == 'E17_PANTALON' or o.name.startswith('E17_JUPE_DRAP')],
           'Cape': [o for o in E if o.name == 'E17_CAPE'], 'Epauliere': [o for o in E if o.name.startswith('E17_DALLE')]}
    for g, objs in tri.items():
        K.remove(g); cs = []
        for o in objs:
            c = o.copy(); c.data = o.data.copy(); c.name = 'tmp_' + o.name; K.coll('V17_FINAL').objects.link(c); cs.append(c.name)
        j = K.joindre(cs, g) if len(cs) > 1 else bpy.data.objects[cs[0]]; j.name = g; j.data.name = g
        bm = bmesh.new(); bm.from_mesh(j.data); bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4]); bm.to_mesh(j.data); bm.free()
    deplier(['Vetements', 'Cape', 'Epauliere']); return {g: K.tris(bpy.data.objects[g]) for g in tri}
def fusionner_emplacements(nom):
    """Une seule matière finale : tous les emplacements pointent la même matière -> indices à 0, emplacements vides retirés."""
    o = bpy.data.objects[nom]; me = o.data
    if all(m == me.materials[0] for m in me.materials):
        me.polygons.foreach_set('material_index', [0] * len(me.polygons)); K.ctx_obj(o); bpy.ops.object.material_slot_remove_unused()
    return len(me.materials)
