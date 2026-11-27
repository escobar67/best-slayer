"""Fantassin v17 sur le PC (Blender 4.5.16, MCP) : chemins, accès aux sommets, objets, rendus, planches, minuteur.
`import v17pc as K` depuis la console MCP (sys.path = s17). Le fichier de travail est fantassin-v17\\17_modele.blend
(copie de 16_modele.blend, qui reste intact)."""
import bpy, bmesh, os, sys, json, math, time, traceback, numpy as np
from mathutils import Vector
D = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v17"
S, R, TX, GLB = D + r"\s17", D + r"\r17", D + r"\tex17", D + r"\glb"
REFS = r"C:\Users\escoj\Documents\best-slayer\design\art\concepts\fantassin_refs_2026-11-25"
REF_EQ = D + r"\refs\planche_equipement.png"
HBM = (r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v2\sources\blender_hbm"
       r"\human-base-meshes-bundle-v1.4.1\human_base_meshes_bundle.blend")
VUES = {'face': (0, 0), 'dos': (180, 0), 'profil': (90, 0), 'profil_d': (-90, 0), '34': (-35, 6), '34c': (35, 6), '34d': (-145, 6)}

# ---------------------------------------------------------------- sommets
def co(o):
    a = np.empty(len(o.data.vertices) * 3, 'f4'); o.data.vertices.foreach_get('co', a); return a.reshape(-1, 3).astype('f8')
def set_co(o, P):
    o.data.vertices.foreach_set('co', np.asarray(P, 'f4').ravel()); o.data.update()
def wco(o):
    M = np.array(o.matrix_world); return co(o) @ M[:3, :3].T + M[:3, 3]
def set_wco(o, P):
    M = np.linalg.inv(np.array(o.matrix_world)); set_co(o, np.asarray(P) @ M[:3, :3].T + M[:3, 3])
def tris(o): return sum(len(p.vertices) - 2 for p in o.data.polygons)
def normals(o):
    a = np.empty(len(o.data.vertices) * 3, 'f4'); o.data.vertices.foreach_get('normal', a); return a.reshape(-1, 3).astype('f8')

# ---------------------------------------------------------------- objets
def coll(name='V17'):
    c = bpy.data.collections.get(name)
    if c is None:
        c = bpy.data.collections.new(name); bpy.context.scene.collection.children.link(c)
    return c
def remove(name):
    o = bpy.data.objects.get(name)
    if o is not None:
        me = o.data if o.type == 'MESH' else None; bpy.data.objects.remove(o)
        if me is not None and me.users == 0: bpy.data.meshes.remove(me)
def mesh_obj(name, V, F, mat=None, collection='V17', smooth=True):
    """Objet maillage neuf (remplace un objet du même nom). V en mètres monde, F = listes d'indices."""
    remove(name); me = bpy.data.meshes.new(name); me.from_pydata([tuple(map(float, v)) for v in V], [], [list(map(int, f)) for f in F])
    me.validate(); me.update(); o = bpy.data.objects.new(name, me); coll(collection).objects.link(o)
    if smooth: me.shape_keys; [setattr(p, 'use_smooth', True) for p in me.polygons]
    if mat is not None: me.materials.append(mat if not isinstance(mat, str) else bpy.data.materials[mat])
    return o
def copie(src, nom, collection='V17'):
    remove(nom); s = bpy.data.objects[src]; o = s.copy(); o.data = s.data.copy(); o.name = nom; o.data.name = nom
    o.animation_data_clear(); coll(collection).objects.link(o); return o
def ctx_obj(o):
    if bpy.context.object is not None and bpy.context.object.mode != 'OBJECT': bpy.ops.object.mode_set(mode='OBJECT')
    for x in list(bpy.context.selected_objects):
        if x is not None: x.select_set(False)
    o.hide_set(False); o.hide_viewport = False; o.select_set(True); bpy.context.view_layer.objects.active = o
def appliquer_mods(o):
    ctx_obj(o)
    for m in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=m.name)
def joindre(noms, nom):
    objs = [bpy.data.objects[n] for n in noms]; ctx_obj(objs[0])
    for x in objs[1:]: x.hide_viewport = False; x.hide_set(False); x.select_set(True)
    bpy.ops.object.join(); o = bpy.context.view_layer.objects.active; o.name = nom; o.data.name = nom; return o

# ---------------------------------------------------------------- rendus
def only(*names):
    for o in bpy.data.objects:
        if o.type in ('MESH', 'CURVES', 'CURVE'):
            v = o.name in names; o.hide_render = not v; o.hide_viewport = not v
def cam(name, view, center, scale, ortho=True, dist=4.0, lens=85):
    c = bpy.data.objects.get(name)
    if c is None:
        c = bpy.data.objects.new(name, bpy.data.cameras.new(name)); bpy.context.scene.collection.objects.link(c)
    c.data.type = 'ORTHO' if ortho else 'PERSP'; c.data.ortho_scale = scale; c.data.lens = lens
    c.data.clip_start = 0.01; c.data.clip_end = 30
    az, el = VUES.get(view, view) if isinstance(view, str) else view; az, el = math.radians(az), math.radians(el)
    d = Vector((math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), math.sin(el)))
    c.location = Vector(center) + d * dist
    c.rotation_euler = (Vector(center) - c.location).to_track_quat('-Z', 'Y').to_euler(); return c
def lumieres():
    """Éclairage de planche : clé chaude 3/4 haut, contre froide, remplissage ; monde gris sombre."""
    s = bpy.context.scene; w = s.world or bpy.data.worlds.new('W17'); s.world = w; w.use_nodes = True
    bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (0.05, 0.05, 0.06, 1); bg.inputs[1].default_value = 0.55
    for n, loc, en, col, sz in (('L17_cle', (-2.2, -3.0, 3.2), 520, (1.0, 0.95, 0.88), 1.6), ('L17_contre', (2.4, 2.6, 2.6), 420, (0.7, 0.85, 1.0), 1.2),
                                 ('L17_rempl', (2.8, -2.4, 1.2), 110, (0.95, 0.95, 1.0), 2.5), ('L17_dos', (-2.5, 3.0, 1.5), 140, (1, 1, 1), 2.5)):
        l = bpy.data.objects.get(n)
        if l is None:
            l = bpy.data.objects.new(n, bpy.data.lights.new(n, 'AREA')); s.collection.objects.link(l)
        l.data.energy = en; l.data.color = col; l.data.size = sz; l.location = loc
        l.rotation_euler = (Vector((0, 0, 1.0)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
def reglages(engine='BLENDER_EEVEE_NEXT'):
    s = bpy.context.scene; s.render.engine = engine; s.view_settings.view_transform = 'AgX'; s.view_settings.look = 'None'; s.view_settings.exposure = -0.6
    try: s.eevee.taa_render_samples = 32; s.eevee.use_shadows = True
    except Exception: pass
def render(path, c, res=(512, 512), engine='BLENDER_EEVEE_NEXT', clay=False, transparent=False):
    s = bpy.context.scene; s.camera = c; s.render.resolution_x, s.render.resolution_y = res
    s.render.resolution_percentage = 100; s.render.engine = engine; s.render.filepath = path; s.render.film_transparent = transparent
    s.render.image_settings.file_format = 'PNG' if path.endswith('png') else 'JPEG'; s.render.image_settings.quality = 90
    if engine == 'BLENDER_WORKBENCH':
        sh = s.display.shading; sh.light = 'MATCAP' if clay else 'STUDIO'; sh.color_type = 'SINGLE' if clay else 'TEXTURE'
        if clay: sh.studio_light = 'clay_studio.exr'; sh.single_color = (0.8, 0.8, 0.8)
        sh.show_cavity = True; sh.cavity_type = 'BOTH'
    bpy.ops.render.render(write_still=True); return path
def img(path):
    im = bpy.data.images.load(path, check_existing=False); w, h = im.size
    a = np.empty(w * h * 4, 'f4'); im.pixels.foreach_get(a); bpy.data.images.remove(im)
    return a.reshape(h, w, 4)[::-1].copy()
def save(a, path, quality=88):
    a = np.asarray(a, 'f4')
    if a.shape[2] == 3: a = np.dstack([a, np.ones(a.shape[:2], 'f4')])
    h, w = a.shape[:2]; im = bpy.data.images.new('tmp_s', w, h, alpha=True); im.colorspace_settings.name = 'Non-Color'
    im.alpha_mode = 'STRAIGHT'; im.pixels.foreach_set(np.ascontiguousarray(a[::-1]).ravel())
    st = bpy.context.scene.render.image_settings; old = (st.file_format, st.color_mode, st.quality)
    st.file_format = 'PNG' if path.endswith('png') else 'JPEG'; st.color_mode = 'RGBA' if path.endswith('png') else 'RGB'; st.quality = quality
    vs = bpy.context.scene.view_settings; ov = (vs.view_transform, vs.look); vs.view_transform = 'Standard'; vs.look = 'None'
    im.save_render(path, scene=bpy.context.scene); vs.view_transform, vs.look = ov
    st.file_format, st.color_mode, st.quality = old; bpy.data.images.remove(im); return path
def ajuste(a, h=None, w=None, fond=0.16):
    """Redimensionne (plus proche voisin, numpy) à la hauteur h, puis centre dans une largeur w."""
    a = np.asarray(a)[..., :3]
    if h is not None and a.shape[0] != h:
        s = h / a.shape[0]; ys = np.clip((np.arange(h) / s).astype(int), 0, a.shape[0] - 1)
        nw = max(1, int(round(a.shape[1] * s))); xs = np.clip((np.arange(nw) / s).astype(int), 0, a.shape[1] - 1); a = a[ys][:, xs]
    if w is not None:
        if a.shape[1] > w: x0 = (a.shape[1] - w) // 2; a = a[:, x0:x0 + w]
        elif a.shape[1] < w:
            p = w - a.shape[1]; a = np.pad(a, ((0, 0), (p // 2, p - p // 2), (0, 0)), constant_values=fond)
    return a
def rangee(imgs, h): return np.hstack([ajuste(i, h) for i in imgs])
def empile(rows):
    w = max(r.shape[1] for r in rows); return np.vstack([ajuste(r, None, w) for r in rows])
def ref(nom, boite=None):
    p = nom if os.path.isabs(nom) else REFS + '\\' + nom; a = img(p)[..., :3]
    if boite: x0, y0, x1, y1 = boite; a = a[y0:y1, x0:x1]
    return a

# ---------------------------------------------------------------- minuteur (appels MCP limités à ~140 s)
def bg(name, fn, *a, **k):
    p = D + "\\bg_%s.json" % name
    if os.path.exists(p): os.remove(p)
    def run():
        t = time.time()
        try: r = fn(*a, **k); d = dict(ok=True, res=repr(r)[:3000], s=round(time.time() - t, 1))
        except Exception: d = dict(ok=False, err=traceback.format_exc()[-3000:], s=round(time.time() - t, 1))
        json.dump(d, open(p, 'w')); return None
    bpy.app.timers.register(run, first_interval=0.2); return p
def bg_res(name):
    p = D + "\\bg_%s.json" % name; return json.load(open(p)) if os.path.exists(p) else None
