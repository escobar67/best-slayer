"""Modules de props de « La Fonderie » (2026-12-10, choix de Juan David : « Blender, modèles détaillés ») : les îlots bas
du centre (lingots, creuset renversé, poutrelles, caisses) et la presse des alcôves, modélisés en volumes biseautés avec
leurs détails (chanfreins, rivets, boulons à six pans, frettes, raidisseurs, coulée de scorie bosselée).

Chaque GLB : un objet par matériau, nommé « <module>_<matériau> » ; le jeu pose ses propres matières
(`fonderie_islands.gd > MODULE_MATS`) et étire le module à la taille des données (`arena_fonderie.json > islands`).
Unités : 1 = 1 m, origine au centre du pied, longueur le long de X ; tailles nominales = `NOMINAL` ci-dessous (doivent
suivre `fonderie_islands.gd > MODULE_NOMINAL`).

Matériaux : metal (tôle PBR des îlots), rouille, acier, pierre, scorie.
Lancement : python3 tools/blender/fonderie/build_props.py
Sortie : assets/models/environment/fonderie/env_fonderie_<module>.glb
"""
import math
import os
import random

import bpy
import bmesh  # après bpy
from mathutils import Vector, noise

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT = os.path.join(ROOT, "assets", "models", "environment", "fonderie")
MATS = ["metal", "rouille", "acier", "pierre", "scorie"]
NOMINAL = {
    "lingots": (3.0, 0.8, 2.0),
    "creuset": (2.6, 0.9, 2.2),
    "poutrelles": (4.0, 0.5, 1.6),
    "caisses": (2.4, 1.0, 2.4),
    "presse": (3.8, 7.2, 2.6),
}


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name in MATS:
        bpy.data.materials.new(name)


def _mat(ob, mat):
    ob.data.materials.append(bpy.data.materials[mat])
    return ob


def box(mat, size, loc, bevel=0.0, rot=(0, 0, 0), segs=2):
    """Boîte (taille x, y, z ; Z vers le haut), centre `loc`, arêtes biseautées de `bevel` m."""
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    ob = bpy.context.active_object
    ob.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel > 0:
        m = ob.modifiers.new("bevel", "BEVEL")
        m.width = bevel
        m.segments = segs
        m.limit_method = "ANGLE"
    return _mat(ob, mat)


def taper_box(mat, size, loc, top_scale=(0.86, 0.72), bevel=0.0, rot=(0, 0, 0)):
    """Tronc de pyramide (lingot) : dessus réduit de `top_scale` (x, y)."""
    ob = box(mat, size, (0, 0, 0), bevel=0.0)
    for v in ob.data.vertices:
        if v.co.z > 0:
            v.co.x *= top_scale[0]
            v.co.y *= top_scale[1]
    if bevel > 0:
        m = ob.modifiers.new("bevel", "BEVEL")
        m.width = bevel
        m.segments = 2
        m.limit_method = "ANGLE"
    ob.location = loc
    ob.rotation_euler = rot
    return ob


def cyl(mat, radius, length, loc, axis="Z", verts=16, bevel=0.0, rot=None):
    r = rot or {"X": (0, math.pi / 2, 0), "Y": (math.pi / 2, 0, 0), "Z": (0, 0, 0)}[axis]
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius, depth=length, location=loc, rotation=r)
    ob = bpy.context.active_object
    if bevel > 0:
        m = ob.modifiers.new("bevel", "BEVEL")
        m.width = bevel
        m.segments = 2
        m.limit_method = "ANGLE"
    return _mat(ob, mat)


def bolt(loc, axis="Z", r=0.035, h=0.04, mat="acier"):
    """Tête de boulon à six pans."""
    return cyl(mat, r, h, loc, axis=axis, verts=6)


def rivet(loc, r=0.022, mat="acier"):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=6, ring_count=3, radius=r, location=loc)
    ob = bpy.context.active_object
    ob.scale = (1, 1, 0.55)
    return _mat(ob, mat)


def lathe(mat, prof, segs=24, loc=(0, 0, 0), rot=(0, 0, 0), smooth=True):
    """Solide de révolution autour de Z d'un profil [(rayon, hauteur)]."""
    me = bpy.data.meshes.new("lathe")
    bm = bmesh.new()
    rings = []
    for r, z in prof:
        ring = []
        for k in range(segs):
            a = 2 * math.pi * k / segs
            ring.append(bm.verts.new((math.cos(a) * r, math.sin(a) * r, z)))
        rings.append(ring)
    for i in range(len(rings) - 1):
        for k in range(segs):
            q = [rings[i][k], rings[i][(k + 1) % segs], rings[i + 1][(k + 1) % segs], rings[i + 1][k]]
            try:
                bm.faces.new(q)
            except ValueError:
                pass
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new("lathe", me)
    bpy.context.collection.objects.link(ob)
    for p in me.polygons:
        p.use_smooth = smooth
    ob.location = loc
    ob.rotation_euler = rot
    return _mat(ob, mat)


def blob(mat, radius, loc, scale, seed, rough=0.35):
    """Masse bosselée (scorie, coulée figée) : icosphère déformée par un bruit, aplatie par `scale`."""
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, radius=radius, location=(0, 0, 0))
    ob = bpy.context.active_object
    off = Vector((seed * 3.1, seed * 1.7, seed * 0.9))
    for v in ob.data.vertices:
        n = noise.noise(v.co * 2.2 + off) * 0.6 + noise.noise(v.co * 5.0 + off) * 0.4
        v.co *= 1.0 + rough * n
    ob.scale = scale
    ob.location = loc
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    for v in ob.data.vertices:   # pied plat, posé au sol
        v.co.z = max(v.co.z, -loc[2])
    for p in ob.data.polygons:
        p.use_smooth = True
    return _mat(ob, mat)


def finish(name):
    """Applique les modificateurs, fige les transformations, fusionne par matériau, exporte en GLB (Y vers le haut)."""
    bpy.ops.object.select_all(action="SELECT")
    for ob in bpy.context.selected_objects:
        bpy.context.view_layer.objects.active = ob
        for m in list(ob.modifiers):
            bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    groups = {}
    for ob in list(bpy.data.objects):
        if ob.type == "MESH" and ob.data.materials:
            groups.setdefault(ob.data.materials[0].name, []).append(ob)
    for mat, obs in groups.items():
        bpy.ops.object.select_all(action="DESELECT")
        for ob in obs:
            ob.select_set(True)
        bpy.context.view_layer.objects.active = obs[0]
        bpy.ops.object.join()
        obs[0].name = "%s_%s" % (name, mat)
    tris = sum(len(p.vertices) - 2 for ob in bpy.data.objects for p in ob.data.polygons)
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, "env_fonderie_%s.glb" % name)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_apply=True, export_yup=True,
                              export_materials="PLACEHOLDER")
    print("MODULE", os.path.basename(path), "triangles", tris)


# --- Modules (Blender : X = longueur, Y = profondeur, Z = haut) -------------------------------------------------------

def lingots():
    sx, sz, sy = NOMINAL["lingots"]   # x, hauteur, profondeur
    # palette : plateau de planches d'acier sur trois semelles
    for k in range(5):
        box("acier", (sx, sy / 5 - 0.03, 0.05), (0, -sy / 2 + sy / 10 + k * sy / 5, 0.135), 0.008)
    for y in (-sy * 0.4, 0, sy * 0.4):
        box("rouille", (sx * 0.98, 0.16, 0.11), (0, y, 0.055), 0.01)
    rows, base = 3, 0.16
    h = (sz - base - 0.04) / rows
    rnd = random.Random(3)
    for r in range(rows):
        along_x = r % 2 == 0
        n = 5 if along_x else 4
        span = (sy if along_x else sx) * (0.96 - 0.1 * r)
        length = (sx if along_x else sy) * (0.9 - 0.12 * r)
        w = span / n * 0.9
        for k in range(n):
            t = (k + 0.5) / n - 0.5
            jit = rnd.uniform(-0.05, 0.05)
            loc = (0, t * span, base + h * (r + 0.5)) if along_x else (t * span, 0, base + h * (r + 0.5))
            rot = (0, 0, jit) if along_x else (0, 0, math.pi / 2 + jit)
            taper_box("metal", (length, w, h * 0.96), loc, bevel=0.018, rot=rot)
            # marque de coulée en creux sur le dessus (petit plot plus sombre)
            top = (loc[0], loc[1], loc[2] + h * 0.48)
            box("acier", (0.16, 0.06, 0.01), top, rot=rot)
    # deux feuillards de cerclage par-dessus la pile, boucles serties
    for x in (-sx * 0.25, sx * 0.25):
        box("acier", (0.05, sy * 0.86, 0.012), (x, 0, sz - 0.03), 0.004)
        for y in (-sy * 0.43, sy * 0.43):
            box("acier", (0.05, 0.012, sz - 0.2), (x, y, base + (sz - 0.2) / 2), 0.004)
        box("rouille", (0.09, 0.05, 0.03), (x, sy * 0.15, sz - 0.02), 0.006)
    finish("lingots")


def creuset():
    sx, sz, sy = NOMINAL["creuset"]
    r = sz * 0.5
    ln = sx * 0.62
    prof = [(0.0, 0.0), (r * 0.7, 0.0), (r * 0.84, 0.04), (r * 0.9, ln * 0.12), (r * 0.97, ln * 0.6),
            (r, ln * 0.9), (r * 1.1, ln * 0.94), (r * 1.12, ln * 0.99), (r * 1.06, ln), (r * 0.86, ln),
            (r * 0.82, ln * 0.92), (r * 0.74, ln * 0.25), (r * 0.5, ln * 0.18), (0.0, ln * 0.17)]
    # couché sur le flanc : axe du creuset le long de +X, ouverture vers +X
    base_x = -sx * 0.5
    rot = (0, math.pi / 2, 0)
    lathe("metal", prof, 28, loc=(base_x, -sy * 0.1, r * 1.12), rot=rot)
    for t in (0.32, 0.66):   # frettes
        lathe("rouille", [(r * 0.99, 0.0), (r * 1.07, 0.02), (r * 1.07, 0.13), (r * 0.99, 0.15)], 28,
              loc=(base_x + ln * t, -sy * 0.1, r * 1.12), rot=rot)
        for k in range(8):
            a = 2 * math.pi * k / 8
            bolt((base_x + ln * t + 0.075, -sy * 0.1 + math.cos(a) * r * 1.08, r * 1.12 + math.sin(a) * r * 1.08), axis="Y",
                 r=0.03, h=0.03)
    for s in (-1, 1):   # tourillons
        cyl("acier", 0.1, 0.26, (base_x + ln * 0.5, -sy * 0.1 + s * (r + 0.12), r * 1.12), axis="Y", verts=12, bevel=0.01)
        cyl("acier", 0.16, 0.05, (base_x + ln * 0.5, -sy * 0.1 + s * (r + 0.24), r * 1.12), axis="Y", verts=12, bevel=0.008)
    # bec verseur sur la lèvre, tourné vers le sol
    box("metal", (0.3, 0.26, 0.14), (base_x + ln - 0.02, -sy * 0.1, 0.12), 0.03, rot=(0, 0.35, 0))
    # coulée figée : grosse flaque bosselée qui s'étale depuis la lèvre, éclats autour
    blob("scorie", 0.5, (base_x + ln + 0.35, -sy * 0.05, 0.02), (1.05, 0.95, 0.14), 1, 0.4)
    blob("scorie", 0.4, (base_x + ln + 0.65, sy * 0.2, 0.02), (0.8, 0.75, 0.11), 2, 0.4)
    for k in range(5):
        blob("scorie", 0.1, (base_x + ln + 0.2 + k * 0.17, -sy * 0.4 + (k % 2) * 0.2, 0.03), (1, 0.8, 0.5), 10 + k, 0.5)
    # anse de levage tordue au sol
    bpy.ops.curve.primitive_bezier_curve_add(location=(0, 0, 0))
    cu = bpy.context.active_object
    pts = cu.data.splines[0].bezier_points
    pts[0].co = Vector((base_x - 0.1, sy * 0.4, 0.05))
    pts[0].handle_left = pts[0].co + Vector((-0.2, 0, 0))
    pts[0].handle_right = pts[0].co + Vector((0.4, 0.2, 0))
    pts[1].co = Vector((base_x + ln * 0.8, sy * 0.36, 0.05))
    pts[1].handle_left = pts[1].co + Vector((-0.4, 0.25, 0))
    pts[1].handle_right = pts[1].co + Vector((0.2, 0, 0))
    cu.data.bevel_depth = 0.035
    cu.data.bevel_resolution = 2
    cu.data.resolution_u = 8
    bpy.ops.object.convert(target="MESH")
    _mat(bpy.context.active_object, "rouille")
    finish("creuset")


def _ibeam(length, h, fw, loc, rot, mat="metal"):
    """Poutrelle en I le long de X : semelles, âme, raidisseurs, plaques d'about boulonnées."""
    tf, tw = 0.03, 0.022
    parts = []
    parts.append(box(mat, (length, fw, tf), (0, 0, tf / 2), 0.006))
    parts.append(box(mat, (length, fw, tf), (0, 0, h - tf / 2), 0.006))
    parts.append(box(mat, (length, tw, h - 2 * tf), (0, 0, h / 2)))
    n = max(int(length / 0.9), 2)
    for j in range(n):
        x = -length / 2 + length * (j + 0.5) / n
        for s in (-1, 1):
            parts.append(box(mat, (0.018, fw / 2 - tw / 2, h - 2 * tf), (x, s * (fw / 4 + tw / 4), h / 2)))
    for e in (-0.5, 0.5):
        parts.append(box("rouille", (0.025, fw + 0.06, h + 0.02), (e * length + e * 0.0125, 0, h / 2 + 0.01), 0.006))
        for b in range(4):
            parts.append(bolt((e * (length + 0.045), (b % 2 - 0.5) * fw * 0.7, h * (0.22 + 0.56 * (b // 2))), axis="X",
                              r=0.028, h=0.035))
    # rangée de rivets sur la semelle haute
    for j in range(int(length / 0.25)):
        parts.append(rivet((-length / 2 + 0.12 + j * 0.25, fw * 0.3, h + 0.005), 0.014))
    for ob in parts:
        ob.location = Vector(ob.location)
    # repère : grouper par parentage, puis tourner et poser
    empty = bpy.data.objects.new("beam", None)
    bpy.context.collection.objects.link(empty)
    for ob in parts:
        ob.parent = empty
    empty.location = loc
    empty.rotation_euler = rot
    bpy.context.view_layer.update()
    for ob in parts:
        mw = ob.matrix_world.copy()
        ob.parent = None
        ob.matrix_world = mw
    bpy.data.objects.remove(empty)


def poutrelles():
    sx, sz, sy = NOMINAL["poutrelles"]
    h, fw = 0.28, 0.2
    _ibeam(sx * 0.95, h, fw, (0, sy * 0.2, 0), (0, 0, 0))
    # la seconde repose en travers sur la première, un bout au sol
    _ibeam(sx * 0.82, h, fw, (sx * 0.04, -sy * 0.12, 0.15), (0, -0.075, 0.32))
    # cales de bois brûlé sous la première
    for x in (-sx * 0.3, sx * 0.3):
        box("scorie", (0.16, fw + 0.2, 0.04), (x, sy * 0.2, 0.02), 0.01)
    finish("poutrelles")


def _crate(size, loc, rotz):
    """Caisse d'acier : panneaux nervurés en retrait, cornières sur les arêtes, rivets, oreilles de levage."""
    x, y, z = size
    parts = []
    t = 0.07
    parts.append(box("metal", (x - 0.05, y - 0.05, z - 0.04), (0, 0, z / 2), 0.01))
    # nervures horizontales embouties sur les quatre faces
    for k in range(1, 4):
        hz = z * k / 4
        parts.append(box("metal", (x - 0.12, y - 0.02, 0.05), (0, 0, hz), 0.012))
        parts.append(box("metal", (x - 0.02, y - 0.12, 0.05), (0, 0, hz), 0.012))
    # cornières : 4 montants + 8 traverses, profil en L (deux plats)
    for sx_ in (-1, 1):
        for sy_ in (-1, 1):
            cx, cy = sx_ * (x / 2 - t / 2), sy_ * (y / 2 - t / 2)
            parts.append(box("rouille", (t, 0.014, z), (cx, sy_ * (y / 2), z / 2), 0.004))
            parts.append(box("rouille", (0.014, t, z), (sx_ * (x / 2), cy, z / 2), 0.004))
    for hz in (t / 2, z - t / 2):
        for s in (-1, 1):
            parts.append(box("rouille", (x + 0.02, 0.014, t), (0, s * (y / 2), hz), 0.004))
            parts.append(box("rouille", (0.014, y + 0.02, t), (s * (x / 2), 0, hz), 0.004))
        parts.append(box("rouille", (x - 0.02, y - 0.02, 0.014), (0, 0, z + 0.004 if hz > t else 0.007), 0.004))
    # rivets le long des cornières
    for hz in (t * 0.5, z - t * 0.5):
        for j in range(int(x / 0.3) + 1):
            for s in (-1, 1):
                parts.append(rivet((-x / 2 + 0.06 + j * (x - 0.12) / max(int(x / 0.3), 1), s * (y / 2 + 0.01), hz), 0.014))
    # oreilles de levage sur le dessus
    for s in (-1, 1):
        parts.append(box("acier", (0.05, 0.14, 0.12), (s * x * 0.32, 0, z + 0.06), 0.01))
    empty = bpy.data.objects.new("crate", None)
    bpy.context.collection.objects.link(empty)
    for ob in parts:
        ob.parent = empty
    empty.location = loc
    empty.rotation_euler = (0, 0, rotz)
    bpy.context.view_layer.update()
    for ob in parts:
        mw = ob.matrix_world.copy()
        ob.parent = None
        ob.matrix_world = mw
    bpy.data.objects.remove(empty)


def caisses():
    sx, sz, sy = NOMINAL["caisses"]
    _crate((sx * 0.55, sy * 0.55, sz), (-sx * 0.2, sy * 0.2, 0), 0.05)
    _crate((sx * 0.4, sy * 0.42, sz * 0.6), (sx * 0.28, sy * 0.22, 0), -0.12)
    _crate((sx * 0.38, sy * 0.4, sz * 0.45), (sx * 0.18, -sy * 0.28, 0), 0.2)
    finish("caisses")


def presse():
    sx, sz, sy = NOMINAL["presse"]
    # massif de pierre à corniche et plinthe
    box("pierre", (3.8, 2.6, 0.9), (0, 0, 0.45), 0.04)
    box("pierre", (4.0, 2.8, 0.14), (0, 0, 0.93), 0.03)
    box("pierre", (4.0, 2.8, 0.18), (0, 0, 0.09), 0.03)
    # table d'acier à rainures en T
    box("acier", (3.2, 2.2, 0.22), (0, 0, 1.11), 0.02)
    for k in range(4):
        box("scorie", (2.9, 0.06, 0.03), (0, -0.75 + k * 0.5, 1.22))
    # colonnes tournées à bagues et chapiteaux
    col = [(0.42, 0.0), (0.42, 0.16), (0.32, 0.24), (0.26, 0.3), (0.26, 4.95), (0.34, 5.05), (0.4, 5.25), (0.0, 5.25)]
    for s in (-1, 1):
        lathe("acier", [(0.0, 0.0)] + col, 24, loc=(s * 1.45, 0, 1.22))
        for z in (2.0, 3.6, 5.2):
            lathe("rouille", [(0.26, 0.0), (0.33, 0.03), (0.33, 0.15), (0.26, 0.18)], 24, loc=(s * 1.45, 0, z))
            for k in range(6):
                a = 2 * math.pi * k / 6
                bolt((s * 1.45 + math.cos(a) * 0.34, math.sin(a) * 0.34, z + 0.09), axis="X", r=0.025, h=0.03,
                     mat="acier")
    # sommier à goussets et boulons
    box("rouille", (3.8, 1.0, 0.9), (0, 0, 6.6), 0.04)
    box("acier", (4.0, 1.2, 0.12), (0, 0, 7.11), 0.02)
    for s in (-1, 1):
        box("rouille", (0.9, 0.08, 0.7), (s * 1.0, -0.52, 6.0), 0.01, rot=(0, s * 0.6, 0))
        box("rouille", (0.9, 0.08, 0.7), (s * 1.0, 0.52, 6.0), 0.01, rot=(0, s * 0.6, 0))
        for k in range(4):
            bolt((s * (0.4 + 0.42 * k), -0.52, 6.85), axis="Y", r=0.04, h=0.05)
    # vérin : chemise à brides, tige, coulisseau à guides
    ram = 3.3
    tall = 6.15 - ram
    lathe("acier", [(0.0, 0.0), (0.18, 0.0), (0.18, tall * 0.45), (0.42, tall * 0.45), (0.42, tall * 0.5),
                    (0.36, tall * 0.52), (0.36, tall * 0.94), (0.46, tall * 0.94), (0.46, tall), (0.0, tall)], 24,
          loc=(0, 0, ram + 0.27))
    box("rouille", (2.4, 1.4, 0.55), (0, 0, ram), 0.03)
    box("acier", (2.6, 1.5, 0.1), (0, 0, ram - 0.3), 0.02)
    for s in (-1, 1):
        box("acier", (0.26, 0.5, 0.7), (s * 1.18, 0, ram), 0.02)
    # flexibles hydrauliques (courbes), boîtier de commande à manomètre
    for s, dz in ((1, 0.6), (-1, 0.9)):
        bpy.ops.curve.primitive_bezier_curve_add(location=(0, 0, 0))
        cu = bpy.context.active_object
        p = cu.data.splines[0].bezier_points
        p[0].co = Vector((s * 0.4, 0.3, ram + tall * 0.75))
        p[0].handle_right = p[0].co + Vector((s * 0.4, 0.4, 0.0))
        p[0].handle_left = p[0].co - Vector((s * 0.4, 0.4, 0.0))
        p[1].co = Vector((s * 1.8, 0.9, 1.3 + dz))
        p[1].handle_left = p[1].co + Vector((0, 0, 0.9))
        p[1].handle_right = p[1].co - Vector((0, 0, 0.9))
        cu.data.bevel_depth = 0.05
        cu.data.bevel_resolution = 2
        cu.data.resolution_u = 10
        bpy.ops.object.convert(target="MESH")
        _mat(bpy.context.active_object, "scorie")
    box("acier", (0.6, 0.35, 0.8), (1.9, 1.15, 1.9), 0.03)
    cyl("rouille", 0.13, 0.05, (1.9, 1.34, 2.05), axis="Y", verts=16, bevel=0.01)
    finish("presse")


if __name__ == "__main__":
    for fn in (lingots, creuset, poutrelles, caisses, presse):
        reset()
        fn()
