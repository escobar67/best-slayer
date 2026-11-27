"""Fantassin v22 : rendus de l'épée (haut-poly ou bas-poly cuit) dans une scène à part `EPEE22`, caméras orthographiques calées
pixel pour pixel sur les recadrages de la planche `epee_3_vues.png` (face / dos / profil : 1575 px de large, x image 300-1875),
plus 3/4 et gros plans comme `epee_3q_gros_plans.png`. Fond transparent : l'alpha sert de silhouette pour l'IoU (cloud).
    import v22_epee_rendu as ER ; ER.scene(['V22_HP']) ; ER.vue('face', 'hp')
"""
import bpy, math, os, numpy as np
from mathutils import Vector, Matrix
import v22pc as K, v22_epee as EP

NOM = 'EPEE22'
CADRE = {'face': (1575, 282, 141.0), 'dos': (1575, 278, 421.0), 'profil': (1575, 164, 642.0)}
AXE_PROFIL = 631.0
def scene(colls, objets=()):
    sc = bpy.data.scenes.get(NOM)
    if sc is None:
        sc = bpy.data.scenes.new(NOM)
    for c in list(sc.collection.children): sc.collection.children.unlink(c)
    for o in list(sc.collection.objects): sc.collection.objects.unlink(o)
    for c in colls: sc.collection.children.link(bpy.data.collections[c])
    for n in objets: sc.collection.objects.link(bpy.data.objects[n])
    w = bpy.data.worlds.get('W_EPEE22') or bpy.data.worlds.new('W_EPEE22'); w.use_nodes = True
    bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (0.03, 0.03, 0.036, 1); bg.inputs[1].default_value = 1.0; sc.world = w
    for nom, loc, e, taille in (('L22_cle', (0.55, 0.35, 0.9), 260.0, 0.6), ('L22_contre', (-0.6, 0.2, -0.5), 90.0, 0.8),
                                ('L22_haut', (0.0, 0.5, 1.2), 120.0, 1.2), ('L22_bas', (0.2, -0.3, -1.0), 50.0, 1.0)):
        l = bpy.data.objects.get(nom)
        if l is None: l = bpy.data.objects.new(nom, bpy.data.lights.new(nom, 'AREA'))
        if l.name not in sc.collection.objects: sc.collection.objects.link(l)
        l.data.energy = e; l.data.size = taille; l.location = loc; l.rotation_euler = (Vector((0, 0.35, 0)) - l.location).to_track_quat('-Z', 'Y').to_euler()
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 64; sc.cycles.device = 'GPU'; sc.cycles.use_denoising = True
    sc.view_settings.view_transform = 'AgX'; sc.view_settings.exposure = 0.0; sc.render.film_transparent = True; return sc
def _cam(sc):
    c = bpy.data.objects.get('C22_epee') or bpy.data.objects.new('C22_epee', bpy.data.cameras.new('C22_epee'))
    if c.name not in sc.collection.objects: sc.collection.objects.link(c)
    sc.camera = c; return c
def vue(v, tag, echelle=2, samples=64):
    sc = bpy.data.scenes[NOM]; c = _cam(sc); W, H, yc = CADRE[v]; xc = 300 + W / 2
    if v == 'face': X, Y, Z = (0, -1, 0), (1, 0, 0), (0, 0, 1); p = EP.L([xc], [EP.AXF - yc], [400])[0]
    elif v == 'dos': X, Y, Z = (0, -1, 0), (-1, 0, 0), (0, 0, -1); p = EP.L([xc], [yc - EP.AXD], [-400])[0]
    else: X, Y, Z = (0, -1, 0), (0, 0, 1), (-1, 0, 0); p = EP.L([xc], [-400], [AXE_PROFIL - yc])[0]
    m = Matrix((X, Y, Z)).transposed().to_4x4(); m.translation = Vector(p); c.matrix_world = m
    c.data.type = 'ORTHO'; c.data.ortho_scale = W * EP.Es; c.data.sensor_fit = 'HORIZONTAL'; c.data.clip_end = 10
    sc.render.resolution_x, sc.render.resolution_y = W * echelle, H * echelle; sc.render.resolution_percentage = 100; sc.cycles.samples = samples
    f = os.path.join(K.R, 'epee_%s_%s.png' % (tag, v)); sc.render.filepath = f; sc.render.image_settings.file_format = 'PNG'
    sc.render.image_settings.color_mode = 'RGBA'; bpy.ops.render.render(write_still=True, scene=sc.name); return f
def trois_quarts(tag, nom='34', cible=(0.0, 0.40, 0.0), d=(0.55, -0.25, 0.80), dist=1.25, lens=50, res=(1774, 900), samples=64):
    sc = bpy.data.scenes[NOM]; c = _cam(sc); P = Vector(cible); D = Vector(d).normalized(); c.location = P + D * dist
    c.rotation_euler = (P - c.location).to_track_quat('-Z', 'Y').to_euler(); c.rotation_euler.rotate_axis('Z', math.radians(0))
    c.data.type = 'PERSP'; c.data.lens = lens; c.data.sensor_fit = 'AUTO'; c.data.clip_start = 0.01
    sc.render.resolution_x, sc.render.resolution_y = res; sc.cycles.samples = samples
    f = os.path.join(K.R, 'epee_%s_%s.png' % (tag, nom)); sc.render.filepath = f; sc.render.image_settings.color_mode = 'RGBA'
    bpy.ops.render.render(write_still=True, scene=sc.name); return f
