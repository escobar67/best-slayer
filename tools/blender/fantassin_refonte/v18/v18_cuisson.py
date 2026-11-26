"""Fantassin v18 : cuisson haut-poly -> bas-poly (Cycles, GPU), atlas 2048 par pièce : albédo (sRGB), normale tangente OpenGL,
AO de contact (2 cm), courbure (pointiness du haut-poly), rugosité, métal, ORM (R = AO, G = rugosité, B = métal), émission.
Toutes les cartes viennent du HAUT-POLY (sélection -> actif, cage d'extrusion `extr`, rayon max `dist`) : relief, craquelures, rivets,
points de couture, perforations et biseaux sont cuits, rien n'est peint à plat. Un appel MCP par carte (< 140 s).
    import v18_cuisson as CU
    CU.preparer('gilet', bp_noms)          # objet bas-poly unique `Gilet18`, UV (projection intelligente + empaquetage), recouvrement
    for c in CU.CARTES: CU.cuire('gilet', hp_noms, c)
    CU.orm('gilet'); CU.final('gilet')
"""
import bpy, numpy as np
import v18pc as K
import v17_cuisson as C

CARTES = ('albedo', 'normal', 'ao', 'courbure', 'rough', 'metal', 'emission')
OBJ = {'gilet': 'Gilet18', 'epauliere': 'Epauliere18'}
def nomim(at, c): return 'chr_fantassin_v18_%s_%s' % (at, c)

def preparer(atlas, bp, marge=0.004, angle=66.0):
    nom = OBJ[atlas]; K.remove(nom); cs = []
    for n in bp:
        o = bpy.data.objects[n]; c = o.copy(); c.data = o.data.copy(); c.name = 'tmp_' + n; K.coll('V18_FINAL').objects.link(c); cs.append(c.name)
    j = K.joindre(cs, nom) if len(cs) > 1 else bpy.data.objects[cs[0]]; j.name = nom; j.data.name = nom
    import bmesh
    bm = bmesh.new(); bm.from_mesh(j.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bm.to_mesh(j.data); bm.free()   # sangles : faces retournées sinon (cuisson noire)
    for p in j.data.polygons: p.use_smooth = True
    j.data.set_sharp_from_angle(angle=np.radians(50)) if hasattr(j.data, 'set_sharp_from_angle') else None
    ov = C.deplier([nom], marge=marge, angle=angle); return dict(tris=K.tris(j), recouvrement=ov)

def _sel(hp, lp):
    for o in bpy.data.objects: o.select_set(False)
    for n in hp:
        o = bpy.data.objects[n]; o.hide_set(False); o.hide_viewport = False; o.hide_render = False; o.select_set(True)
    lp.hide_set(False); lp.hide_viewport = False; lp.hide_render = False; lp.select_set(True); bpy.context.view_layer.objects.active = lp
def _courbure(objs, on):
    for o in objs:
        for m in o.data.materials:
            nt = m.node_tree; out = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL'); b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
            if on:
                g = nt.nodes.new('ShaderNodeNewGeometry'); g.name = 'COURB18_g'; r = nt.nodes.new('ShaderNodeMapRange'); r.name = 'COURB18_r'
                r.inputs[1].default_value = 0.40; r.inputs[2].default_value = 0.60
                e = nt.nodes.new('ShaderNodeEmission'); e.name = 'COURB18_e'; nt.links.new(g.outputs['Pointiness'], r.inputs[0]); nt.links.new(r.outputs[0], e.inputs['Color'])
                nt.links.new(e.outputs[0], out.inputs['Surface'])
            else:
                for k in ('COURB18_g', 'COURB18_r', 'COURB18_e'):
                    x = nt.nodes.get(k)
                    if x: nt.nodes.remove(x)
                nt.links.new(b.outputs[0], out.inputs['Surface'])

def cuire(atlas, hp, carte, taille=2048, extr=0.008, dist=0.025):
    lp = bpy.data.objects[OBJ[atlas]]; H = [bpy.data.objects[n] for n in hp]; C._cycles(4); s = bpy.context.scene
    s.render.bake.use_selected_to_active = True; s.render.bake.cage_extrusion = extr; s.render.bake.max_ray_distance = dist; s.render.bake.margin = 12
    data = carte not in ('albedo', 'emission'); im = C._image(nomim(atlas, carte), taille, data); C._cible([lp], im); _sel(hp, lp)
    try:
        if carte == 'albedo':
            C._canal(H, 'Base Color', True)
            try: bpy.ops.object.bake(type='EMIT')
            finally: C._canal(H, 'Base Color', False)
        elif carte == 'normal': bpy.ops.object.bake(type='NORMAL', normal_space='TANGENT')
        elif carte == 'ao':
            w = s.world; old = w.light_settings.distance; w.light_settings.distance = 0.02; s.cycles.samples = 64
            try: bpy.ops.object.bake(type='AO')
            finally: w.light_settings.distance = old
        elif carte == 'courbure':
            _courbure(H, True)
            try: bpy.ops.object.bake(type='EMIT')
            finally: _courbure(H, False)
        elif carte == 'rough': bpy.ops.object.bake(type='ROUGHNESS')
        elif carte == 'metal':
            C._metal_swap(H, True)
            try: bpy.ops.object.bake(type='EMIT')
            finally: C._metal_swap(H, False)
        elif carte == 'emission':
            old = {}
            for o in H:
                for m in o.data.materials:
                    b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); old[m.name] = b.inputs['Emission Strength'].default_value
                    b.inputs['Emission Strength'].default_value = 1.0 if old[m.name] > 0 else 0.0
            try: bpy.ops.object.bake(type='EMIT')
            finally:
                for o in H:
                    for m in o.data.materials:
                        next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED').inputs['Emission Strength'].default_value = old[m.name]
    finally:
        C._nettoyer([lp]); s.render.bake.use_selected_to_active = False
    im.filepath_raw = K.TX + '\\%s.png' % im.name; im.file_format = 'PNG'; im.save()
    a = np.array(im.pixels[:]).reshape(taille, taille, 4)[..., :3]; return dict(carte=carte, moyenne=[round(float(x), 3) for x in a.mean((0, 1))])

def orm(atlas, taille=2048):
    def px(c): return np.array(bpy.data.images[nomim(atlas, c)].pixels[:]).reshape(taille, taille, 4)
    o = np.dstack([px('ao')[..., 0], px('rough')[..., 0], px('metal')[..., 0], np.ones((taille, taille))])
    im = C._image(nomim(atlas, 'orm'), taille, True); im.pixels.foreach_set(o.astype('f4').ravel())
    im.filepath_raw = K.TX + '\\%s.png' % im.name; im.file_format = 'PNG'; im.save(); return im.name

def final(atlas, emission_force=4.0):
    """Matière du jeu : albédo, ORM, normale, émission (images cuites) ; un seul emplacement."""
    nom = 'M18F_' + atlas.upper(); m = bpy.data.materials.get(nom) or bpy.data.materials.new(nom); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new('ShaderNodeOutputMaterial'); out.location = (900, 0)
    b = nt.nodes.new('ShaderNodeBsdfPrincipled'); b.location = (500, 0); nt.links.new(b.outputs[0], out.inputs[0])
    def tex(c, y, data):
        n = nt.nodes.new('ShaderNodeTexImage'); n.location = (-500, y); n.image = bpy.data.images[nomim(atlas, c)]
        n.image.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; return n
    a = tex('albedo', 400, False); nt.links.new(a.outputs[0], b.inputs['Base Color'])
    o = tex('orm', 100, True); sp = nt.nodes.new('ShaderNodeSeparateColor'); sp.location = (-150, 100); nt.links.new(o.outputs[0], sp.inputs[0])
    nt.links.new(sp.outputs[1], b.inputs['Roughness']); nt.links.new(sp.outputs[2], b.inputs['Metallic'])
    nn = tex('normal', -200, True); nm = nt.nodes.new('ShaderNodeNormalMap'); nm.location = (-150, -200); nt.links.new(nn.outputs[0], nm.inputs['Color']); nt.links.new(nm.outputs[0], b.inputs['Normal'])
    e = tex('emission', -500, False); nt.links.new(e.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = emission_force
    lp = bpy.data.objects[OBJ[atlas]]; lp.data.materials.clear(); lp.data.materials.append(m); return m.name
