"""Outils communs de la tete v7 (bpy 5.3 sans interface, cloud).
Repere : Z haut, visage vers -Y, cote consume = +X (gauche du personnage)."""
import bpy, numpy as np, os, math
from mathutils import Vector, Matrix
W7 = r'C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v7\s7'
REFS = r'C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v7\refs'

def co(o):
    a = np.empty(len(o.data.vertices) * 3, 'f4'); o.data.vertices.foreach_get('co', a); return a.reshape(-1, 3).astype('f8')

def set_co(o, P):
    o.data.vertices.foreach_set('co', np.asarray(P, 'f4').ravel()); o.data.update()

def only(*names):
    """Ne rend que les objets nommes."""
    for o in bpy.data.objects:
        if o.type in ('MESH', 'CURVES', 'CURVE'):
            v = o.name in names
            o.hide_render = not v; o.hide_viewport = not v

def cam_ortho(name, view, center, scale):
    """view : face | gauche (cote consume, camera en +X) | droit (camera en -X) | (az, el) en degres."""
    c = bpy.data.objects.get(name)
    if c is None:
        c = bpy.data.objects.new(name, bpy.data.cameras.new(name)); bpy.context.scene.collection.objects.link(c)
    c.data.type = 'ORTHO'; c.data.ortho_scale = scale; c.data.clip_start = 0.01; c.data.clip_end = 20
    az, el = {'face': (0, 0), 'gauche': (90, 0), 'droit': (-90, 0)}.get(view, view)
    az, el = math.radians(az), math.radians(el)
    d = Vector((math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), math.sin(el)))
    c.location = Vector(center) + d * 3
    c.rotation_euler = (Vector(center) - c.location).to_track_quat('-Z', 'Y').to_euler()
    return c

def render(path, cam, res=(512, 512), engine='BLENDER_WORKBENCH', samples=16, clay=True, transparent=False):
    s = bpy.context.scene
    s.camera = cam; s.render.resolution_x, s.render.resolution_y = res; s.render.resolution_percentage = 100
    s.render.engine = engine; s.render.filepath = path; s.render.film_transparent = transparent
    s.render.image_settings.file_format = 'PNG' if path.endswith('png') else 'JPEG'
    if engine == 'BLENDER_WORKBENCH':
        sh = s.display.shading
        sh.light = 'MATCAP' if clay else 'STUDIO'; sh.color_type = 'SINGLE' if clay else 'TEXTURE'
        if clay: sh.studio_light = 'clay_studio.exr'; sh.single_color = (0.8, 0.8, 0.8)
        sh.show_cavity = True; sh.cavity_type = 'BOTH'
    elif engine == 'CYCLES':
        s.cycles.device = 'CPU'; s.cycles.samples = samples; s.cycles.use_denoising = True
    bpy.ops.render.render(write_still=True)

def rendu_grille(obj_names, out, view, center, scale, res=900, pas=0.01, pts=None, clay=True, engine='BLENDER_WORKBENCH'):
    """Rendu orthographique avec grille en cm (coordonnees monde) ; pts = {nom: (x, y, z)} projetes."""
    from PIL import Image, ImageDraw
    only(*obj_names); cam = cam_ortho('C_g', view, center, scale); render(out, cam, (res, res), clay=clay, engine=engine)
    im = Image.open(out).convert('RGB'); d = ImageDraw.Draw(im)
    k = res / scale
    hax = {'face': 0, 'gauche': 1, 'droit': 1}[view]; sgn = {'face': 1, 'gauche': 1, 'droit': -1}[view]
    def px(p): return ((p[hax] - center[hax]) * sgn * k + res / 2, res / 2 - (p[2] - center[2]) * k)
    n = int(scale / pas / 2) + 1
    for i in range(-n, n + 1):
        h = round(center[hax] / pas) * pas + i * pas; z = round(center[2] / pas) * pas + i * pas
        X = (h - center[hax]) * sgn * k + res / 2; Y = res / 2 - (z - center[2]) * k
        maj = round(h / pas) % 5 == 0
        d.line([(X, 0), (X, res)], fill=(255, 255, 0) if maj else (120, 120, 120)); 
        if maj: d.text((X + 2, 2), f'{h*100:.0f}', fill=(255, 255, 0))
        maj = round(z / pas) % 5 == 0
        d.line([(0, Y), (res, Y)], fill=(255, 255, 0) if maj else (120, 120, 120)); 
        if maj: d.text((2, Y + 2), f'{z*100:.0f}', fill=(255, 255, 0))
    for nm, p in (pts or {}).items():
        X, Y = px(p); d.ellipse([X - 3, Y - 3, X + 3, Y + 3], outline=(255, 0, 0), width=2); d.text((X + 5, Y - 5), nm, fill=(255, 0, 0))
    im.save(out)
