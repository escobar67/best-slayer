"""Materiaux (tete, yeux), lumieres et rendus EEVEE de la tete v7."""
import bpy, math, numpy as np
import v7pc as K

def _tex(nt, nom, cs):
    t = nt.nodes.new('ShaderNodeTexImage'); p = K.T7D + '\\chr_fantassin_v7_tete_%s.png' % nom
    old = bpy.data.images.get('v7_' + nom)
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(p); im.name = 'v7_' + nom; im.colorspace_settings.name = cs; t.image = im; return t
def mat_tete(o, emission=6.0):
    m = bpy.data.materials.get('M7_TETE') or bpy.data.materials.new('M7_TETE'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    a = _tex(nt, 'albedo', 'sRGB'); n = _tex(nt, 'normal', 'Non-Color'); r = _tex(nt, 'orm', 'Non-Color'); e = _tex(nt, 'emission', 'sRGB')
    nm = nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(n.outputs[0], nm.inputs['Color']); nt.links.new(nm.outputs[0], b.inputs['Normal'])
    sp = nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(r.outputs[0], sp.inputs[0]); nt.links.new(sp.outputs[1], b.inputs['Roughness'])
    mx = nt.nodes.new('ShaderNodeMixRGB'); mx.blend_type = 'MULTIPLY'; mx.inputs[0].default_value = 0.6
    nt.links.new(a.outputs[0], mx.inputs[1]); nt.links.new(sp.outputs[0], mx.inputs[2]); nt.links.new(mx.outputs[0], b.inputs['Base Color'])
    nt.links.new(e.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = emission
    b.inputs['Subsurface Weight'].default_value = 0.0
    o.data.materials.clear(); o.data.materials.append(m); return m
def mat_oeil(nom, consume):
    """Oeil procedural : sclere, iris, pupille autour du pole avant (-Y local). Cote consume : iris turquoise lumineux."""
    m = bpy.data.materials.get(nom) or bpy.data.materials.new(nom); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    tc = nt.nodes.new('ShaderNodeTexCoord'); sx = nt.nodes.new('ShaderNodeSeparateXYZ'); nt.links.new(tc.outputs['Object'], sx.inputs[0])
    cb = nt.nodes.new('ShaderNodeCombineXYZ'); nt.links.new(sx.outputs['X'], cb.inputs[0]); nt.links.new(sx.outputs['Z'], cb.inputs[1])
    ln = nt.nodes.new('ShaderNodeVectorMath'); ln.operation = 'LENGTH'; nt.links.new(cb.outputs[0], ln.inputs[0])
    def rampe(els, src=None):
        r = nt.nodes.new('ShaderNodeValToRGB'); r.color_ramp.interpolation = 'LINEAR'
        while len(r.color_ramp.elements) < len(els): r.color_ramp.elements.new(0.5)
        for el, (p, c) in zip(r.color_ramp.elements, els): el.position = p; el.color = c
        mp = nt.nodes.new('ShaderNodeMapRange'); mp.inputs[2].default_value = 0.0122
        nt.links.new(ln.outputs['Value'], mp.inputs[0]); nt.links.new(mp.outputs[0], r.inputs[0]); return r
    if consume:
        col = rampe([(0.0, (0.02, 0.10, 0.10, 1)), (0.10, (0.02, 0.16, 0.16, 1)), (0.14, (0.05, 0.42, 0.40, 1)), (0.44, (0.03, 0.30, 0.30, 1)), (0.50, (0.01, 0.035, 0.045, 1)), (1.0, (0.01, 0.03, 0.04, 1))])
        emi = rampe([(0.0, (0.25, 0.9, 0.85, 1)), (0.11, (0.2, 0.85, 0.8, 1)), (0.15, (0.6, 1.0, 0.95, 1)), (0.40, (0.05, 0.9, 0.8, 1)), (0.49, (0.0, 0.25, 0.25, 1)), (0.56, (0, 0.02, 0.02, 1))])
        nt.links.new(emi.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = 5.0
    else:
        col = rampe([(0.0, (0.004, 0.003, 0.003, 1)), (0.12, (0.004, 0.003, 0.003, 1)), (0.16, (0.075, 0.035, 0.015, 1)), (0.36, (0.045, 0.02, 0.01, 1)), (0.42, (0.01, 0.006, 0.005, 1)), (0.47, (0.36, 0.30, 0.27, 1)), (1.0, (0.26, 0.19, 0.17, 1))])
    # ombre de la paupiere haute sur le globe
    sh = nt.nodes.new('ShaderNodeMapRange'); sh.inputs[1].default_value = 0.0005; sh.inputs[2].default_value = 0.0065
    sh.inputs[3].default_value = 1.0; sh.inputs[4].default_value = 0.25; nt.links.new(sx.outputs['Z'], sh.inputs[0])
    mo = nt.nodes.new('ShaderNodeMixRGB'); mo.blend_type = 'MULTIPLY'; mo.inputs[0].default_value = 1.0
    nt.links.new(col.outputs[0], mo.inputs[1]); nt.links.new(sh.outputs[0], mo.inputs[2]); col = mo
    nt.links.new(col.outputs[0], b.inputs['Base Color']); b.inputs['Roughness'].default_value = 0.12
    return m
def yeux():
    for n, c in (('OEIL7_R', False), ('OEIL7_L', True)):
        o = bpy.data.objects[n]; o.data.materials.clear(); o.data.materials.append(mat_oeil('M7_' + n, c))
def lumieres(force=1.0):
    for o in [x for x in bpy.data.objects if x.name.startswith('LU7_')]: bpy.data.objects.remove(o)
    def lum(nom, loc, e, taille, col=(1, 1, 1)):
        d = bpy.data.lights.new(nom, 'AREA'); d.energy = e * force; d.size = taille; d.color = col
        o = bpy.data.objects.new(nom, d); bpy.context.scene.collection.objects.link(o); o.location = loc
        from mathutils import Vector
        o.rotation_euler = (Vector((0, -0.03, 1.65)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    lum('LU7_cle', (-0.5, -1.6, 2.3), 55, 1.4); lum('LU7_face', (0.0, -1.8, 1.65), 30, 2.0)
    lum('LU7_g', (1.8, -0.3, 1.8), 30, 1.6); lum('LU7_d', (-1.8, -0.3, 1.8), 30, 1.6); lum('LU7_dos', (0.2, 1.6, 2.2), 30, 1.2, (0.8, 0.9, 1.0))
    w = bpy.context.scene.world or bpy.data.worlds.new('W7'); bpy.context.scene.world = w; w.use_nodes = True
    bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (0.19, 0.19, 0.2, 1); bg.inputs[1].default_value = 1.0
def reglages():
    s = bpy.context.scene; s.render.engine = 'BLENDER_EEVEE_NEXT'; s.eevee.taa_render_samples = 32
    s.view_settings.view_transform = 'Standard'; s.view_settings.look = 'None'
    try: s.eevee.use_raytracing = False
    except Exception: pass
def planche(noms, out, vues=('face', 'gauche', 'droit', '34s', '34c'), res=640, cadres=None):
    reglages(); ps = []
    for v in vues:
        cad = (cadres or {}).get(v) or (K.CADRE[v] if v in K.CADRE else ((0, -0.03, 1.655), 0.30))
        ps.append(K.vue(noms, K.R7 + '\\_r_%s.png' % v, v, res, engine='BLENDER_EEVEE_NEXT', cadre=cad))
    return K.grille(ps, out)

def ref_cadre(v, res, cadre=None):
    """Reference reechantillonnee dans le cadre orthographique du rendu (memes transformations que le calage)."""
    import v7_50_peinture as PE
    (cx, cy, cz), sc = cadre or K.CADRE[v]; T = PE.transfos()[v]; RF = PE.refs()[v][0]
    jj, ii = np.meshgrid(np.arange(res), np.arange(res)); a = (jj / res - 0.5) * sc * 100; z = cz * 100 - (ii / res - 0.5) * sc * 100
    P = np.zeros((res, res, 3))
    if v == 'face': P[..., 0] = cx * 100 + a
    elif v == 'droit': P[..., 1] = cy * 100 - a          # camera en -X : l'avant (-Y) est a droite de l'image
    else: P[..., 1] = cy * 100 + a
    P[..., 2] = z; px, py = T(P); h, w = RF.shape[:2]
    out = PE.samp(RF, px, py); out[(px < 0) | (px > w - 1) | (py < 0) | (py > h - 1)] = 0.2; return out
def comparaison(noms, out, res=640, cadres=None):
    """Planche : references (face, profil gauche consume, profil droit sain) | modele aux memes cadres | fondu 50 %."""
    reglages(); R1, R2, R3 = [], [], []
    for v in ('face', 'gauche', 'droit'):
        cad = (cadres or {}).get(v) or K.CADRE[v]
        m = K.img(K.vue(noms, K.R7 + '\\_c_%s.png' % v, v, res, engine='BLENDER_EEVEE_NEXT', cadre=cad))[..., :3]
        r = ref_cadre(v, res, cad); R1.append(r); R2.append(m); R3.append(r * 0.5 + m * 0.5)
    K.save(np.vstack([np.hstack(R1), np.hstack(R2), np.hstack(R3)]), out); return out

def livraison(noms, out, res=640):
    """Planche de livraison : references (face, profil gauche consume, profil droit sain) ; modele aux memes cadres ;
    puis 3/4 sain, 3/4 consume et portrait a l'angle du splash (contre-plongee)."""
    reglages(); cad = {'face': ((0, 0, 1.672), 0.33), 'gauche': ((0, -0.035, 1.665), 0.36), 'droit': ((0, -0.035, 1.665), 0.36)}
    R1 = [ref_cadre(v, res, cad[v]) for v in ('face', 'gauche', 'droit')]
    R2 = [K.img(K.vue(noms, K.R7 + '\\_v_%s.png' % v, v, res, engine='BLENDER_EEVEE_NEXT', cadre=cad[v]))[..., :3] for v in ('face', 'gauche', 'droit')]
    R3 = [K.img(K.vue(noms, K.R7 + '\\_v_%s.png' % v, v, res, engine='BLENDER_EEVEE_NEXT', cadre=((0, -0.03, 1.668), 0.36)))[..., :3] for v in ('34s', '34c', 'splash')]
    K.save(np.vstack([np.hstack(R1), np.hstack(R2), np.hstack(R3)]), out, quality=90); return out
