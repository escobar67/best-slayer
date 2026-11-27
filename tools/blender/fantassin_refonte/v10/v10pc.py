"""Tete v8 sur le PC (Blender 4.5 avec interface) : rendus, planches, sculpt par pinceau, minuteur."""
import bpy, os, sys, json, math, time, traceback, numpy as np
from mathutils import Vector
from bpy_extras.view3d_utils import location_3d_to_region_2d
D9 = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v10"
S9, R9, T9D, REFS = D9 + r"\s10", D9 + r"\r10", D9 + r"\tex10", r"C:\Users\escoj\Documents\best-slayer\design\art\concepts\fantassin_refs_2026-11-25"
CADRE = {'face': ((0, 0, 1.655), 0.24), 'droit': ((0, -0.065, 1.645), 0.27), 'gauche': ((0, -0.065, 1.645), 0.27)}
VUES = {'face': (0, 0), 'gauche': (90, 0), 'droit': (-90, 0), '34s': (-35, 5), '34c': (35, 5), 'splash': (-8, -22)}

def co(o):
    a = np.empty(len(o.data.vertices) * 3, 'f4'); o.data.vertices.foreach_get('co', a); return a.reshape(-1, 3).astype('f8')
def set_co(o, P):
    o.data.vertices.foreach_set('co', np.asarray(P, 'f4').ravel()); o.data.update()
def only(*names):
    for o in bpy.data.objects:
        if o.type in ('MESH', 'CURVES', 'CURVE'):
            v = o.name in names; o.hide_render = not v; o.hide_viewport = not v
def cam(name, view, center, scale, ortho=True, dist=3.0, lens=85):
    c = bpy.data.objects.get(name)
    if c is None:
        c = bpy.data.objects.new(name, bpy.data.cameras.new(name)); bpy.context.scene.collection.objects.link(c)
    c.data.type = 'ORTHO' if ortho else 'PERSP'; c.data.ortho_scale = scale; c.data.lens = lens
    c.data.clip_start = 0.01; c.data.clip_end = 20
    az, el = VUES.get(view, view); az, el = math.radians(az), math.radians(el)
    d = Vector((math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), math.sin(el)))
    c.location = Vector(center) + d * dist
    c.rotation_euler = (Vector(center) - c.location).to_track_quat('-Z', 'Y').to_euler(); return c
def render(path, c, res=(512, 512), engine='BLENDER_WORKBENCH', clay=True, transparent=False):
    s = bpy.context.scene; s.camera = c; s.render.resolution_x, s.render.resolution_y = res
    s.render.resolution_percentage = 100; s.render.engine = engine; s.render.filepath = path
    s.render.film_transparent = transparent
    s.render.image_settings.file_format = 'PNG' if path.endswith('png') else 'JPEG'; s.render.image_settings.quality = 90
    if engine == 'BLENDER_WORKBENCH':
        sh = s.display.shading; sh.light = 'MATCAP' if clay else 'STUDIO'; sh.color_type = 'SINGLE' if clay else 'TEXTURE'
        if clay: sh.studio_light = 'clay_studio.exr'; sh.single_color = (0.8, 0.8, 0.8)
        sh.show_cavity = True; sh.cavity_type = 'BOTH'
    bpy.ops.render.render(write_still=True)
def vue(noms, path, v, res=512, engine='BLENDER_WORKBENCH', clay=True, cadre=None):
    only(*noms)
    if v in CADRE and cadre is None: c, s = CADRE[v]
    else: c, s = cadre or ((0, -0.03, 1.66), 0.34)
    render(path, cam('C_' + v, v, c, s), (res, res), engine=engine, clay=clay); return path
def img(path):
    im = bpy.data.images.load(path, check_existing=False); w, h = im.size
    a = np.empty(w * h * 4, 'f4'); im.pixels.foreach_get(a); bpy.data.images.remove(im)
    return a.reshape(h, w, 4)[::-1].copy()
def save(a, path, quality=88, srgb=False):
    """Ecrit les valeurs telles quelles (K.img rend les valeurs du fichier, deja encodees sRGB pour les couleurs)."""
    a = np.asarray(a, 'f4')
    if a.shape[2] == 3: a = np.dstack([a, np.ones(a.shape[:2], 'f4')])
    a = a.copy()
    if srgb: c = np.clip(a[..., :3], 0, 1); a[..., :3] = np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)
    h, w = a.shape[:2]; im = bpy.data.images.new('tmp_s', w, h, alpha=True); im.colorspace_settings.name = 'Non-Color'
    im.alpha_mode = 'STRAIGHT'; im.pixels.foreach_set(np.ascontiguousarray(a[::-1]).ravel())
    s = bpy.context.scene.render.image_settings; old = (s.file_format, s.color_mode, s.quality)
    s.file_format = 'PNG' if path.endswith('png') else 'JPEG'; s.color_mode = 'RGBA' if path.endswith('png') else 'RGB'; s.quality = quality
    vs = bpy.context.scene.view_settings; ov = (vs.view_transform, vs.look); vs.view_transform = 'Raw'; vs.look = 'None'
    im.save_render(path, scene=bpy.context.scene); vs.view_transform, vs.look = ov
    s.file_format, s.color_mode, s.quality = old; bpy.data.images.remove(im)
def grille(paths, out, cols=None):
    A = [img(p)[:, :, :3] if isinstance(p, str) else np.asarray(p)[:, :, :3] for p in paths]; h = min(a.shape[0] for a in A)
    A = [a[:h, :int(a.shape[1])] for a in A]; cols = cols or len(A); rows = []
    for i in range(0, len(A), cols):
        r = A[i:i + cols]; rows.append(np.hstack(r))
    w = max(r.shape[1] for r in rows); rows = [np.pad(r, ((0, 0), (0, w - r.shape[1]), (0, 0))) for r in rows]
    save(np.vstack(rows), out); return out
def planche(noms, out, vues=('face', 'gauche', 'droit', '34s', '34c'), res=512, **kw):
    ps = [vue(noms, R9 + '\\_t_%s.png' % v, v, res, **kw) for v in vues]; return grille(ps, out)
# ---------------------------------------------------------------- minuteur
def bg(name, fn, *a, **k):
    p = D9 + "\\bg_%s.json" % name
    if os.path.exists(p): os.remove(p)
    def run():
        t = time.time()
        try: r = fn(*a, **k); d = dict(ok=True, res=repr(r)[:3000], s=round(time.time() - t, 1))
        except Exception: d = dict(ok=False, err=traceback.format_exc()[-3000:], s=round(time.time() - t, 1))
        json.dump(d, open(p, 'w')); return None
    bpy.app.timers.register(run, first_interval=0.2); return p
def bg_res(name):
    p = D9 + "\\bg_%s.json" % name; return json.load(open(p)) if os.path.exists(p) else None
# ---------------------------------------------------------------- sculpt par pinceau
BR = {'Draw': 'Draw', 'Grab': 'Grab', 'Smooth': 'Smooth', 'Crease': 'Crease Sharp', 'CreaseP': 'Crease Polish', 'Blob': 'Blob',
      'Inflate': 'Inflate/Deflate', 'Clay': 'Clay Strips', 'Flatten': 'Flatten/Contrast', 'Pinch': 'Pinch/Magnify',
      'Scrape': 'Scrape/Fill', 'DrawSharp': 'Draw Sharp', 'Elastic': 'Elastic Grab', 'Fill': 'Fill/Deepen'}
DIRS = {'front': (0, -1, 0), 'left': (1, 0, 0), 'right': (-1, 0, 0), '3ql': (0.6, -0.8, 0), '3qr': (-0.6, -0.8, 0), 'low': (0, -0.85, -0.5),
        'top': (0, -0.5, 0.85)}
LOG = []
def v3d():
    for w in bpy.context.window_manager.windows:
        for a in w.screen.areas:
            if a.type == 'VIEW_3D':
                for r in a.regions:
                    if r.type == 'WINDOW': return w, a, r, a.spaces.active.region_3d
def set_view(d, target, dist=0.6):
    w, a, r, rv = v3d(); d = Vector(d).normalized()
    rv.view_perspective = 'ORTHO'; rv.view_rotation = (-d).to_track_quat('-Z', 'Z'); rv.view_location = Vector(target)
    rv.view_distance = dist; rv.update(); a.spaces.active.shading.type = 'SOLID'; a.spaces.active.overlay.show_overlays = False
def sculpt_on(name, level=None, sym=True):
    o = bpy.data.objects[name]; w, a, r, rv = v3d()
    with bpy.context.temp_override(window=w, area=a, region=r):
        if bpy.context.object and bpy.context.object.mode != 'OBJECT': bpy.ops.object.mode_set(mode='OBJECT')
        for x in bpy.context.view_layer.objects: x.select_set(False)
        o.hide_viewport = False; o.hide_set(False); o.select_set(True); bpy.context.view_layer.objects.active = o
        m = next((x for x in o.modifiers if x.type == 'MULTIRES'), None)
        if m and level is not None: m.sculpt_levels = level; m.levels = level
        bpy.ops.object.mode_set(mode='SCULPT')
    o.data.use_mirror_x = sym; ups = bpy.context.scene.tool_settings.unified_paint_settings
    ups.use_unified_size = True; ups.use_unified_strength = False; ups.use_locked_size = 'SCENE'; return o
def sculpt_off():
    w, a, r, rv = v3d()
    with bpy.context.temp_override(window=w, area=a, region=r): bpy.ops.object.mode_set(mode='OBJECT')
def brush(kind):
    w, a, r, rv = v3d()
    with bpy.context.temp_override(window=w, area=a, region=r):
        bpy.ops.brush.asset_activate(asset_library_type='ESSENTIALS', asset_library_identifier='',
            relative_asset_identifier='brushes\\essentials_brushes-mesh_sculpt.blend\\Brush\\' + BR[kind])
    return bpy.context.scene.tool_settings.sculpt.brush
def stroke(kind, pts, radius, strength=0.5, mode='NORMAL', view='front', sym=None, auto_smooth=None, note=''):
    """Un trait de pinceau : pts = points 3D monde (au moins 2), radius en metres."""
    w, a, r, rv = v3d(); d = DIRS[view] if isinstance(view, str) else view
    P = [Vector(p) for p in pts]; cen = sum(P, Vector()) / len(P); set_view(d, cen)
    o = bpy.context.view_layer.objects.active
    if sym is not None: o.data.use_mirror_x = sym
    b = brush(kind); ups = bpy.context.scene.tool_settings.unified_paint_settings
    ups.unprojected_radius = radius; b.unprojected_radius = radius; b.strength = strength
    if auto_smooth is not None: b.auto_smooth_factor = auto_smooth
    st = radius * 0.25; Q = [P[0]]
    for i in range(1, len(P)):
        n = max(1, int(math.ceil((P[i] - P[i - 1]).length / st)))
        for k in range(1, n + 1): Q.append(P[i - 1].lerp(P[i], k / n))
    S = []
    for i, q in enumerate(Q):
        m = location_3d_to_region_2d(r, rv, q)
        S.append(dict(name='s', location=q[:], mouse=(m.x, m.y), mouse_event=(m.x, m.y), is_start=(i == 0), pressure=1.0,
                      size=ups.size, time=float(i) * 0.02, x_tilt=0.0, y_tilt=0.0))
    with bpy.context.temp_override(window=w, area=a, region=r):
        res = bpy.ops.sculpt.brush_stroke(stroke=S, mode=mode)
    LOG.append(dict(kind=kind, pts=[tuple(round(c, 4) for c in p) for p in P], radius=radius, strength=strength, mode=mode,
                    view=view if isinstance(view, str) else tuple(view), note=note, n=len(S)))
    return res
def save_log():
    p = D9 + "\\sculpt_log_v9.json"; old = json.load(open(p)) if os.path.exists(p) else []
    json.dump(old + LOG, open(p, 'w')); n = len(old) + len(LOG); LOG.clear(); return n
