"""Fantassin v22 : rendus de contrôle DEPUIS LES GLB d'essai (ce que voit Godot). Scène `GLB_<tag>` par GLB (lumières et monde
de la scène principale, Cycles GPU 48 échantillons, AgX -0,3).
    import v22_rendu as RD ; sc = RD.scene('v21') ; RD.vue(sc, 'v21', 'poing_face', RD.cible(sc, 'main'), 0, 5, 0.55)
"""
import bpy, math, os
from mathutils import Vector
import v22pc as K, v20_planches as PL
D = r"C:\Users\escoj\Documents\best-slayer\.scratch"
GLBS = {'v21': D + r"\fantassin-v21\glb\chr_fantassin_v21_test.glb", 'v22': D + r"\fantassin-v22\glb\chr_fantassin_v22_test.glb"}
R = K.R

def scene(tag):
    main = bpy.data.scenes['Scene']; nom = 'GLB_' + tag; sc = bpy.data.scenes.get(nom)
    if sc is not None:
        for o in list(sc.collection.all_objects):
            if o.name not in main.collection.all_objects: bpy.data.objects.remove(o)
        bpy.data.scenes.remove(sc)
    sc = bpy.data.scenes.new(nom); sc.world = main.world; win = bpy.context.window; old = win.scene; win.scene = sc
    try: bpy.ops.import_scene.gltf(filepath=GLBS[tag])
    finally: win.scene = old
    for o in main.collection.all_objects:
        if o.type == 'LIGHT': sc.collection.objects.link(o)
    for o in sc.collection.all_objects:
        if o.type == 'MESH' and o.parent is None: o.hide_render = True
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.cycles.device = 'GPU'; sc.cycles.use_denoising = True
    sc.view_settings.view_transform = 'AgX'; sc.view_settings.exposure = -0.3; sc.render.film_transparent = False; return sc

def montrer(sc):
    """Rend visibles les objets du GLB importé (K.only de la cuisson les masque), sauf l'icosphère d'os."""
    for o in list(sc.collection.all_objects):
        if o is not None and o.type == 'MESH': o.hide_render = o.parent is None; o.hide_viewport = False
def os_monde(sc, os_):
    rg = next(o for o in sc.collection.all_objects if o.type == 'ARMATURE'); b = rg.pose.bones[os_]
    return rg.matrix_world @ b.head, rg.matrix_world @ b.tail
CIBLES = {'botte_d': Vector((-0.20, -0.06, 0.13)), 'botte_g': Vector((0.20, -0.06, 0.13)), 'bottes': Vector((0.0, -0.06, 0.16)),
          'bras': Vector((-0.30, -0.04, 1.12))}
def cible(sc, nom):
    if nom == 'main':
        h, t = os_monde(sc, 'mixamorig:RightHand'); return h + (t - h) * 0.6
    return CIBLES[nom].copy()
def _cam(sc, nom):
    c = bpy.data.objects.get(nom) or bpy.data.objects.new(nom, bpy.data.cameras.new(nom))
    if c.name not in sc.collection.objects: sc.collection.objects.link(c)
    return c
def _rendre(sc, c, chemin, res):
    montrer(sc); sc.camera = c; sc.render.resolution_x, sc.render.resolution_y = res; sc.render.resolution_percentage = 100
    sc.render.filepath = chemin; sc.render.image_settings.file_format = 'PNG'; bpy.ops.render.render(write_still=True, scene=sc.name); return chemin
def vue(sc, tag, nom, P, az, el, dist, lens=85, res=(800, 800)):
    """Caméra perspective visant P : azimut 0 = face (-y), 90 = côté droit du personnage (-x), 180 = dos."""
    c = _cam(sc, 'C22_v'); a, e = math.radians(az), math.radians(el)
    d = Vector((-math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e))); c.location = P + d * dist
    c.rotation_euler = (P - c.location).to_track_quat('-Z', 'Y').to_euler(); c.data.type = 'PERSP'; c.data.lens = lens; c.data.clip_start = 0.01
    c.data.sensor_fit = 'AUTO'; return _rendre(sc, c, os.path.join(R, '%s_%s.png' % (tag, nom)), res)
def jeu(sc, tag, v, az, res=(750, 1000)):
    c = PL.camera_jeu('C22_jeu', az)
    if c.name not in sc.collection.objects: sc.collection.objects.link(c)
    return _rendre(sc, c, os.path.join(R, '%s_jeu_%s.png' % (tag, v)), res)

VUES_POING = (('poing_ext', 90, 8), ('poing_face', 20, 5), ('poing_dessus', 60, 55))
def bottes(sc, tag):
    P = cible(sc, 'bottes'); P.z = 0.20; return [vue(sc, tag, n, P, az, el, 1.9, 85, (900, 800)) for n, az, el in (('bottes_face', 0, 8), ('bottes_34', 35, 10), ('bottes_profil', 90, 5))]
def poing(sc, tag):
    P = cible(sc, 'main'); return [vue(sc, tag, n, P, az, el, 0.55, 85, (700, 700)) for n, az, el in VUES_POING]
def bras(sc, tag):
    P = Vector((-0.27, -0.02, 1.16)); return [vue(sc, tag, n, P, az, el, 1.5, 85, (700, 900)) for n, az, el in (('bras_face', 15, 5), ('bras_ext', 90, 5), ('bras_dos', 160, 5))]
def corps(sc, tag):
    return [jeu(sc, tag, v, az) for v, az in (('face', 0), ('34', 35), ('dos', 180))]
