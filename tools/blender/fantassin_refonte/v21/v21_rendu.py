"""Fantassin v21 : rendus avant / après du cou, depuis les GLB d'essai eux-mêmes (ce que voit Godot), pas depuis le .blend.
Chaque GLB est importé dans une scène à part (`GLB_v20`, `GLB_v21`, mêmes lumières / monde que la scène principale, Cycles).
Vues : gros plans perspective 85 mm, cible (0 ; -1 ; 152 cm), à 0,85 m, élévation 6° : face, 3/4 (35°), profil (90°), dos (180°) ;
caméra de jeu (FOV 80°, 3,9 m, tangage -10°, pivot 1,6 m : `v20_planches.camera_jeu`) en image entière 1500 x 2000 et recadrée
sur la tête (zone 0,455-0,545 x 0,44-0,535 rendue à 3x).
    import v21_rendu as RD ; RD.tout()      # écrit r21\\<v20|v21>_<vue>.png
"""
import bpy, math, os
from mathutils import Vector
import v20pc as K, v20_planches as PL

D = r"C:\Users\escoj\Documents\best-slayer\.scratch"
GLBS = {'v20': D + r"\fantassin-v20\glb\chr_fantassin_v20_test.glb", 'v21': D + r"\fantassin-v21\glb\chr_fantassin_v21_test.glb"}
R = D + r"\fantassin-v21\r21"
VUES = (('face', 0), ('34', 35), ('profil', 90), ('dos', 180))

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
        if o.type == 'MESH' and o.parent is None: o.hide_render = True          # icosphère d'os de l'import
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.cycles.device = 'GPU'; sc.cycles.use_denoising = True
    sc.view_settings.view_transform = 'AgX'; sc.view_settings.exposure = -0.3; sc.render.film_transparent = False; return sc

def _cam(sc, nom):
    c = bpy.data.objects.get(nom) or bpy.data.objects.new(nom, bpy.data.cameras.new(nom))
    if c.name not in sc.collection.objects: sc.collection.objects.link(c)
    return c
def _rendre(sc, c, chemin, res):
    sc.camera = c; sc.render.resolution_x, sc.render.resolution_y = res; sc.render.resolution_percentage = 100
    sc.render.filepath = chemin; sc.render.image_settings.file_format = 'PNG'; bpy.ops.render.render(write_still=True, scene=sc.name); return chemin

def gros_plan(sc, tag, v, az, res=(700, 700)):
    c = _cam(sc, 'C21_gp'); a, e = math.radians(az), math.radians(6); d = Vector((math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e)))
    P = Vector((0, -0.01, 1.52)); c.location = P + d * 0.85; c.rotation_euler = (P - c.location).to_track_quat('-Z', 'Y').to_euler()
    c.data.type = 'PERSP'; c.data.lens = 85; c.data.clip_start = 0.02; return _rendre(sc, c, R + '\\%s_gp_%s.png' % (tag, v), res)

def jeu(sc, tag, v, az, recadre=True):
    c = PL.camera_jeu('C21_jeu', az)
    if c.name not in sc.collection.objects: sc.collection.objects.link(c)
    if not recadre: return _rendre(sc, c, R + '\\%s_jeu_%s.png' % (tag, v), (750, 1000))
    sc.render.use_border = True; sc.render.use_crop_to_border = True
    sc.render.border_min_x, sc.render.border_max_x, sc.render.border_min_y, sc.render.border_max_y = 0.455, 0.545, 0.44, 0.535
    try: return _rendre(sc, c, R + '\\%s_jeuzoom_%s.png' % (tag, v), (4500, 6000))
    finally: sc.render.use_border = False

def tout(tags=('v20', 'v21')):
    os.makedirs(R, exist_ok=True); out = []
    for tag in tags:
        sc = scene(tag)
        for v, az in VUES: out.append(gros_plan(sc, tag, v, az)); out.append(jeu(sc, tag, v, az))
        out.append(jeu(sc, tag, 'face', 0, recadre=False))
    return out
