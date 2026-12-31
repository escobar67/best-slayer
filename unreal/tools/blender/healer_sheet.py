"""Planches du Soigneur, sans moteur : rendu Blender d'un ou plusieurs GLB, posés sur un clip, vus de la caméra du jeu.

Usage : python3 healer_sheet.py <image.png> <vue> <modèle[@clip:t][,x,y,tour]>...
        vue : jeu (caméra du héros, 9 m) | loin (16 m) | face | dos | cote | pres | tete | contour (noir sur clair, sans relief)
Options d'environnement : LARGE, HAUT (pixels), ECH (échantillons).
Lumière neutre et sombre de la Fonderie, approchée : ce n'est PAS le rendu d'Unreal.
"""
import math
import os
import sys

import bpy
from mathutils import Vector


def load(spec, i, count):
    head, *rest = spec.split(",")
    path, _, pose = head.partition("@")
    before = set(bpy.data.objects)
    acts = set(bpy.data.actions)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    rig = next((o for o in new if o.type == "ARMATURE"), None)
    for o in new:
        if o.type == "MESH" and o.name.startswith("Icosphere"):
            o.hide_render = True
    x, y, turn = ([float(v) for v in rest] + [0, 0, 0])[:3] if rest else ((i - (count - 1) / 2) * 2.4, 0, 0)
    root = bpy.data.objects.new("pose%d" % i, None)
    bpy.context.scene.collection.objects.link(root)
    for o in new:
        if o.parent is None:
            o.parent = root
    root.location, root.rotation_euler = (x, y, 0), (0, 0, math.radians(turn))
    if rig:
        if rig.animation_data:
            for t in rig.animation_data.nla_tracks:
                t.mute = True
        clip, _, t = pose.partition(":")
        act = next((a for a in bpy.data.actions if a not in acts and a.name.split(".")[0].replace("_Rig", "") == clip), None) if clip else None
        rig.animation_data_create()
        rig.animation_data.action = act
        if act:
            rig.animation_data.action_slot = act.slots[0]
            a, b = act.frame_range
            return rig, a + (b - a) * float(t or 0)
    return rig, None


def freeze(rig, at):
    """Fige la pose : chaque modèle a son propre instant."""
    bpy.context.scene.frame_set(int(at), subframe=at % 1)
    keep = [(b, b.location.copy(), b.rotation_quaternion.copy(), b.scale.copy()) for b in rig.pose.bones]
    rig.animation_data.action = None
    for b, p, q, s in keep:
        b.rotation_mode = "QUATERNION"
        b.location, b.rotation_quaternion, b.scale = p, q, s


def lamp(kind, at, energy, colour, size=2.0, aim=(0, 0, 1.2)):
    data = bpy.data.lights.new(kind, kind)
    data.energy, data.color = energy, colour
    if kind == "AREA":
        data.size = size
    if kind == "POINT":
        data.shadow_soft_size = .15
    ob = bpy.data.objects.new(kind, data)
    ob.location = at
    ob.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(ob)


def main():
    out, view, *specs = sys.argv[1:]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    rigs = [load(p, i, len(specs)) for i, p in enumerate(specs)]
    for rig, at in rigs:
        if at is not None:
            freeze(rig, at)
    bpy.context.view_layer.update()
    flat = view == "contour"
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (.80, .80, .80, 1) if flat else (.030, .034, .045, 1)
    s.world = world
    if flat:
        ink = bpy.data.materials.new("encre")
        ink.use_nodes = True
        nt = ink.node_tree
        nt.nodes.clear()
        o, e = nt.nodes.new("ShaderNodeOutputMaterial"), nt.nodes.new("ShaderNodeEmission")
        e.inputs[0].default_value = (.012, .012, .014, 1)
        nt.links.new(e.outputs[0], o.inputs[0])
        for ob in bpy.data.objects:
            if ob.type == "MESH":
                for slot in ob.material_slots:
                    slot.material = ink
    else:
        bpy.ops.mesh.primitive_plane_add(size=60)
        m = bpy.data.materials.new("sol")
        m.use_nodes = True
        m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.040, .036, .036, 1)
        m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = .75
        bpy.context.object.data.materials.append(m)
        lamp("AREA", (-4, -5, 7), 620, (1, .95, .88), 3.5)
        lamp("AREA", (5, 3.5, 4.5), 520, (.62, .74, 1), 2.5)
        lamp("AREA", (-5, 5, 3), 260, (1, .62, .36), 2.5)
        for rig, _ in rigs:   # lampe du jeu, au creuset
            if rig and "Lantern" in rig.pose.bones:
                lamp("POINT", rig.matrix_world @ rig.pose.bones["Lantern"].head + Vector((0, -.32, .10)), 36 * (rig.pose.bones["Pearl"].scale.x ** 2 if "Pearl" in rig.pose.bones else 1), (.72, 1, .86))
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    s.collection.objects.link(cam)
    s.camera = cam
    wide, high = int(os.environ.get("LARGE", 1200)), int(os.environ.get("HAUT", 900))
    aim, at, lens = {"jeu": ((0, 0, 1.25), (0, -9.0, 3.4), 24), "loin": ((0, 0, 1.2), (0, -16, 4.6), 24), "face": ((0, 0, 1.4), (1.6, -6.2, 1.9), 55), "dos": ((0, 0, 1.4), (-2.0, 6.0, 2.1), 55),
                     "cote": ((0, 0, 1.4), (6.4, -.9, 1.7), 55), "pres": ((0, 0, 1.75), (1.1, -3.7, 1.9), 50), "tete": ((0, -.2, 1.70), (.75, -2.0, 1.75), 60), "contour": ((0, 0, 1.62), (0, -30, 4.0), 24)}[view]
    cam.location = at
    cam.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    if flat:
        cam.data.type, cam.data.ortho_scale = "ORTHO", len(specs) * 2.4 + .6 if wide / high < 5 else 15
    r = s.render
    r.engine, s.cycles.device, s.cycles.samples, s.cycles.use_denoising = "CYCLES", "CPU", 1 if flat else int(os.environ.get("ECH", 24)), not flat
    s.cycles.max_bounces = 4
    r.resolution_x, r.resolution_y, r.filepath = wide, high, os.path.abspath(out)
    s.view_settings.view_transform = "Standard" if flat else "AgX"
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main()
