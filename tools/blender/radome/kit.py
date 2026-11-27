"""Outils communs des modules Blender du Radôme 12 (2026-11-26) : volumes biseautés, cylindres, fusion par matériau,
export GLB orienté façade vers +Z (glTF/Godot), origine au pied. Utilisé par build_socle.py, build_annexe.py,
build_rochers.py, build_montagnes.py, build_breche.py.

Matériaux (noms repris par le jeu, qui pose ses propres shaders, voir RadomeDecor.MODULE_MATS) :
beton, acier, garde_corps, sombre, lampe, signal, fut, parabole, roche, herbe, neige.
"""
import math
import os

import bpy
import bmesh  # après bpy : le module bpy installe bmesh

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT = os.path.join(ROOT, "assets", "models", "environment", "radome")
MATS = ["beton", "acier", "garde_corps", "sombre", "lampe", "signal", "fut", "parabole", "roche", "herbe", "neige"]


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name in MATS:
        bpy.data.materials.new(name)


def box(name, mat, size, loc, bevel=0.0, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    ob = bpy.context.active_object
    ob.name = name
    ob.scale = size
    bpy.ops.object.transform_apply(scale=True)
    if bevel > 0:
        m = ob.modifiers.new("bevel", "BEVEL")
        m.width = bevel
        m.segments = 2
        m.limit_method = "ANGLE"
    ob.data.materials.append(bpy.data.materials[mat])
    return ob


def cyl(name, mat, radius, length, loc, axis="X", verts=12):
    rot = {"X": (0, math.pi / 2, 0), "Y": (math.pi / 2, 0, 0), "Z": (0, 0, 0)}[axis]
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius, depth=length, location=loc, rotation=rot)
    ob = bpy.context.active_object
    ob.name = name
    ob.data.materials.append(bpy.data.materials[mat])
    return ob



def beam(name, mat, a, b, w):
    """Poutre carrée entre deux points (x, y, z en Blender, Z vers le haut)."""
    ax, ay, az = a
    bx, by, bz = b
    dx, dy, dz = bx - ax, by - ay, bz - az
    length = math.sqrt(dx * dx + dy * dy + dz * dz)
    bpy.ops.mesh.primitive_cube_add(size=1, location=((ax + bx) / 2, (ay + by) / 2, (az + bz) / 2))
    ob = bpy.context.active_object
    ob.name = name
    ob.scale = (w, w, length)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)   # garder l'origine au milieu de la poutre
    ob.rotation_mode = "QUATERNION"
    from mathutils import Vector
    ob.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(Vector((dx, dy, dz)).normalized())
    ob.data.materials.append(bpy.data.materials[mat])
    return ob


def finish(path, prefix="socle_", turn=True):
    """Applique les modificateurs, fusionne par matériau, triangule, exporte."""
    bpy.ops.object.select_all(action="SELECT")
    for ob in bpy.context.selected_objects:
        bpy.context.view_layer.objects.active = ob
        for m in list(ob.modifiers):
            bpy.ops.object.modifier_apply(modifier=m.name)
    # Fige rotations et échelles avant la fusion : une poutre tournée en quaternion perdait son orientation quand
    # finish() repassait les objets en angles d'Euler (antennes en « moustaches », corrigé le 2026-11-27)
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
        obs[0].name = prefix + mat
        bm = bmesh.new()
        bm.from_mesh(obs[0].data)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
        bm.to_mesh(obs[0].data)
        bm.free()
    tris = sum(len(p.vertices) - 2 for ob in bpy.data.objects for p in ob.data.polygons)
    os.makedirs(OUT, exist_ok=True)
    # Blender est en Z vers le haut, Y vers l'arrière : l'exporteur glTF convertit (+Y Blender = −Z glTF).
    # La façade est en +Y Blender ; on la tourne vers +Z glTF (le jeu tourne chaque pan vers l'extérieur).
    if turn:
        for ob in bpy.data.objects:
            ob.rotation_mode = "XYZ"
            ob.rotation_euler[2] += math.pi
        bpy.ops.object.select_all(action="SELECT")
        bpy.ops.object.transform_apply(rotation=True)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_apply=True, export_yup=True)
    print("MODULE", os.path.basename(path), "triangles", tris)


