"""Tete v8 : materiaux PBR (pas de contour, pas de cel-shading), yeux bas-poly, lumieres, planches."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector, Matrix
import v8pc as K, v8_forme as F
def _tex(nt, nom, cs):
    t = nt.nodes.new('ShaderNodeTexImage'); p = K.T8D + '\\chr_fantassin_v8_tete_%s.png' % nom
    old = bpy.data.images.get('v8_' + nom)
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(p); im.name = 'v8_' + nom; im.colorspace_settings.name = cs; t.image = im; return t
def mat_tete(o=None, emission=3.0):
    o = o or bpy.data.objects['T8']; m = bpy.data.materials.get('M8_TETE') or bpy.data.materials.new('M8_TETE'); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled')
    nt.links.new(b.outputs[0], out.inputs[0]); a = _tex(nt, 'albedo', 'sRGB'); n = _tex(nt, 'normal', 'Non-Color'); r = _tex(nt, 'orm', 'Non-Color'); e = _tex(nt, 'emission', 'sRGB')
    nm = nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(n.outputs[0], nm.inputs['Color']); nt.links.new(nm.outputs[0], b.inputs['Normal'])
    sp = nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(r.outputs[0], sp.inputs[0]); nt.links.new(sp.outputs[1], b.inputs['Roughness'])
    nt.links.new(a.outputs[0], b.inputs['Base Color']); nt.links.new(e.outputs[0], b.inputs['Emission Color'])
    b.inputs['Emission Strength'].default_value = emission; b.inputs['Specular IOR Level'].default_value = 0.22
    o.data.materials.clear(); o.data.materials.append(m); return m
def _rampe(nt, src, els, rmax):
    r = nt.nodes.new('ShaderNodeValToRGB')
    while len(r.color_ramp.elements) < len(els): r.color_ramp.elements.new(0.5)
    for el, (p, c) in zip(r.color_ramp.elements, els): el.position = p; el.color = c
    mp = nt.nodes.new('ShaderNodeMapRange'); mp.inputs[2].default_value = rmax; nt.links.new(src, mp.inputs[0]); nt.links.new(mp.outputs[0], r.inputs[0]); return r
def mat_oeil(nom, consume):
    m = bpy.data.materials.get(nom) or bpy.data.materials.new(nom); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    tc = nt.nodes.new('ShaderNodeTexCoord'); sx = nt.nodes.new('ShaderNodeSeparateXYZ'); nt.links.new(tc.outputs['Object'], sx.inputs[0])
    cb = nt.nodes.new('ShaderNodeCombineXYZ'); nt.links.new(sx.outputs['X'], cb.inputs[0]); nt.links.new(sx.outputs['Z'], cb.inputs[1])
    ln = nt.nodes.new('ShaderNodeVectorMath'); ln.operation = 'LENGTH'; nt.links.new(cb.outputs[0], ln.inputs[0]); R = 0.0122
    if consume:   # globe turquoise lumineux, sans pupille : coeur presque blanc, bord turquoise
        col = _rampe(nt, ln.outputs['Value'], [(0.0, (0.35, 1.0, 0.95, 1)), (0.3, (0.08, 0.9, 0.88, 1)), (0.7, (0.0, 0.5, 0.58, 1)), (1.0, (0.0, 0.22, 0.3, 1))], R)
        nt.links.new(col.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = 3.0
        b.inputs['Base Color'].default_value = (0.02, 0.2, 0.22, 1); b.inputs['Roughness'].default_value = 0.6
    else:         # iris brun fonce, pupille noire, sclere grisee (pas de blanc pur), ombre de la paupiere haute
        col = _rampe(nt, ln.outputs['Value'], [(0.0, (0.004, 0.003, 0.003, 1)), (0.15, (0.004, 0.003, 0.003, 1)), (0.19, (0.065, 0.032, 0.017, 1)), (0.36, (0.04, 0.02, 0.012, 1)),
                                                 (0.42, (0.012, 0.007, 0.006, 1)), (0.46, (0.36, 0.31, 0.29, 1)), (1.0, (0.22, 0.17, 0.165, 1))], R)
        sh = nt.nodes.new('ShaderNodeMapRange'); sh.inputs[1].default_value = -0.001; sh.inputs[2].default_value = 0.005; sh.inputs[3].default_value = 1.0; sh.inputs[4].default_value = 0.2
        nt.links.new(sx.outputs['Z'], sh.inputs[0]); mo = nt.nodes.new('ShaderNodeMixRGB'); mo.blend_type = 'MULTIPLY'; mo.inputs[0].default_value = 1.0
        nt.links.new(col.outputs[0], mo.inputs[1]); nt.links.new(sh.outputs[0], mo.inputs[2]); nt.links.new(mo.outputs[0], b.inputs['Base Color']); b.inputs['Roughness'].default_value = 0.25
    return m
def yeux(seg=10, ann=6):
    """Globes bas-poly (100 triangles chacun), pole vers -Y."""
    for n, c in (('OEIL8_R', False), ('OEIL8_L', True)):
        o = bpy.data.objects[n]; bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=ann, radius=0.0122)
        bmesh.ops.rotate(bm, verts=bm.verts[:], cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(90), 3, 'X'))
        for f in bm.faces: f.smooth = True
        bm.to_mesh(o.data); bm.free(); o.data.materials.clear(); o.data.materials.append(mat_oeil('M8_' + n, c))
    bpy.data.objects['OEIL8_R'].rotation_euler = (math.radians(-4), 0, math.radians(5)); F.yeux()
def lumieres(force=1.0):
    for o in [x for x in bpy.data.objects if x.type == 'LIGHT']: bpy.data.objects.remove(o)
    def lum(nom, loc, e, taille, col=(1, 1, 1)):
        d = bpy.data.lights.new(nom, 'AREA'); d.energy = e * force; d.size = taille; d.color = col
        o = bpy.data.objects.new(nom, d); bpy.context.scene.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, -0.03, 1.66)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    lum('LU8_cle', (-0.7, -1.5, 2.5), 26, 1.2, (1.0, 0.95, 0.9)); lum('LU8_face', (0.2, -1.9, 1.6), 7, 2.2)
    lum('LU8_rim_g', (1.0, 1.6, 2.1), 34, 0.9, (0.35, 0.75, 1.0)); lum('LU8_rim_d', (-1.0, 1.6, 2.1), 34, 0.9, (0.35, 0.75, 1.0))
    lum('LU8_bas', (0.0, -0.9, 0.9), 8, 1.5, (0.5, 0.7, 1.0))
    w = bpy.context.scene.world or bpy.data.worlds.new('W8'); bpy.context.scene.world = w; w.use_nodes = True
    bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (0.012, 0.012, 0.016, 1); bg.inputs[1].default_value = 1.0
def reglages():
    s = bpy.context.scene; s.render.engine = 'BLENDER_EEVEE_NEXT'; s.eevee.taa_render_samples = 32
    s.view_settings.view_transform = 'Standard'; s.view_settings.look = 'None'
    try: s.eevee.use_raytracing = False; s.eevee.use_shadows = True
    except Exception: pass
VUES8 = {'face': (0, 0), '34': (35, 4), '34s': (-35, 4), 'profil': (-90, 0), 'profil_c': (90, 0), 'dos': (180, 0)}
def vue(noms, v, out, k=0.5):
    reglages(); c, sc = F.cadre_illu(); cen = c if v == 'face' else (0, -0.02, c[2]); K.only(*noms)
    cam = K.cam('C8_' + v, VUES8[v], cen, sc); K.render(out, cam, (int(1199 * k), int(1312 * k)), engine='BLENDER_EEVEE_NEXT'); return out
NOMS = ('T8', 'OEIL8_L', 'OEIL8_R', 'Cheveux8')
def planche(out, vues=('face', '34', 'profil'), noms=NOMS, k=0.5, ref=True):
    """Illustration en haut (meme echelle), modele dessous."""
    noms = [n for n in noms if n in bpy.data.objects]; T = [K.img(vue(noms, v, K.R8 + '\\_p_%s.png' % v, k))[..., :3] for v in vues]
    bas = np.hstack(T); h, w = T[0].shape[:2]
    if not ref: K.save(bas, out, quality=90); return out
    r = K.img(K.REFS + '\\tete_face_illustration.png')[..., :3]; st = max(1, int(round(1 / k))); r = r[::st, ::st][:h, :w]
    fond = np.zeros((h, bas.shape[1], 3), 'f4') + np.array([0.118, 0.118, 0.137], 'f4'); x0 = (bas.shape[1] - r.shape[1]) // 2
    fond[:r.shape[0], x0:x0 + r.shape[1]] = r; K.save(np.vstack([fond, bas]), out, quality=90); return out
