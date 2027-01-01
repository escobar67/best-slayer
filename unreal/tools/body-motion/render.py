#!/usr/bin/env python3
"""Rend les poses de preview.cpp sur les vrais modèles (Blender, Cycles). Rendu approché, pas une capture Unreal.

    render.py <poses.json> <dossier des GLB> <dossier de sortie> [planche…]
Rangée du haut : ancien lecteur ; rangée du bas : corps vivant. Traits clairs au sol : chemin d'un pied tant qu'il touche ;
un point = pied planté, un trait = pied qui glisse.
"""
import json
import math
import os
import sys

import bpy
from mathutils import Matrix, Quaternion, Vector

FLIP = Matrix.Diagonal((1, -1, 1, 1))   # maillage d'Unreal (devant +Y) → Blender (devant −Y)
W, H = 1500, 900


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    world = bpy.data.worlds.new("monde")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.055, 0.06, 0.075, 1)
    scene.world = world
    for name, energy, color, angle in (("cle", 3.4, (1.0, 0.87, 0.72), (48, 0, 38)), ("contre", 2.6, (0.6, 0.74, 1.0), (62, 0, 200))):
        lamp = bpy.data.objects.new(name, bpy.data.lights.new(name, "SUN"))
        lamp.data.energy, lamp.data.color, lamp.data.angle = energy, color, 0.05
        lamp.rotation_euler = [math.radians(a) for a in angle]
        scene.collection.objects.link(lamp)
    box((0, 0, -0.05), (120, 120, 0.1), (0.035, 0.036, 0.042))
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 14
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = 0.55
    return scene


def material(color, glow=0.0):
    m = bpy.data.materials.new("m")
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = 0.9
    b.inputs["Emission Color"].default_value = (*color, 1)
    b.inputs["Emission Strength"].default_value = glow
    return m


def box(at, size, color, glow=0.0, yaw=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at, rotation=(0, 0, yaw))
    o = bpy.context.object
    o.scale = size
    o.data.materials.append(material(color, glow))
    return o


def pose_of(v):
    m = Matrix.LocRotScale(Vector(v[0:3]) * 0.01, Quaternion((v[6], v[3], v[4], v[5])), Vector((v[7],) * 3))
    return FLIP @ m @ FLIP


def body(glb, bones, rest, place):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=glb)
    new = [o for o in bpy.data.objects if o not in before]
    arm = next(o for o in new if o.type == "ARMATURE")
    for o in new:
        if o.name.startswith("Icosphere"):
            o.hide_render = True
    if arm.animation_data:
        arm.animation_data_clear()
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix()
    bpy.context.view_layer.update()
    # L'import tourne chaque os d'un décalage constant : lu sur la pose de repos
    names = {pb.name: next((n for n in (pb.name, pb.name.replace(":", "_")) if n in bones), None) for pb in arm.pose.bones}
    inv = arm.matrix_world.inverted()
    goal = {}
    for pb in arm.pose.bones:
        n = names[pb.name]
        if n:
            offset = pose_of(rest[n]).inverted() @ (arm.matrix_world @ pb.bone.matrix_local)
            goal[pb.name] = inv @ Matrix.Translation(place) @ pose_of(bones[n]) @ offset
    def walk(pb):
        if pb.name in goal:
            pb.matrix = goal[pb.name]
            bpy.context.view_layer.update()
        for c in pb.children:
            walk(c)
    for pb in arm.pose.bones:
        if not pb.parent:
            walk(pb)


def announce(objects, amount, climb, limbs):
    """La formule de M_TelegraphOverlay (LIMB_LIGHT), membre calculé par sommet, contour par le matériau."""
    def step(a, b, x):
        t = min(max((x - a) / (b - a), 0.0), 1.0)
        return t * t * (3 - 2 * t)
    deps = bpy.context.evaluated_depsgraph_get()
    for o in [o for o in objects if o.type == "MESH" and not o.hide_render and o.data.materials]:
        posed = o.evaluated_get(deps)
        mesh = posed.to_mesh()
        m = o.matrix_world
        near = []
        for v in mesh.vertices:
            p, best = m @ v.co, 0.0
            for a in limbs:
                s, e, r = Vector((a[0], -a[1], a[2])) * 0.01, Vector((a[3], -a[4], a[5])) * 0.01, a[6] * 0.01
                t = min(max((p - s).dot(e - s) / max((e - s).length_squared, 1e-7), 0.0), 1.0)
                n = 1 - step(0.8, 1.35, (p - s - (e - s) * t).length / r)
                best = max(best, n * (0.2 + 0.8 * (1 - step(climb * 1.25 - 0.25, climb * 1.25, t))))
            near.append(best)
        posed.to_mesh_clear()
        if len(near) != len(o.data.vertices):
            continue
        o.data.attributes.new("limb", "FLOAT", "POINT").data.foreach_set("value", near)
        for slot in o.material_slots:
            slot.material = slot.material.copy()
            t = slot.material.node_tree
            end = next(n for n in t.nodes if n.type == "OUTPUT_MATERIAL")
            skin = end.inputs["Surface"].links[0].from_socket
            add, emit = t.nodes.new("ShaderNodeAddShader"), t.nodes.new("ShaderNodeEmission")
            emit.inputs["Color"].default_value = (1.0, 0.1, 0.05, 1)
            def math_of(op, a, b):
                n = t.nodes.new("ShaderNodeMath")
                n.operation = op
                for i, x in enumerate((a, b)):
                    if isinstance(x, (int, float)):
                        n.inputs[i].default_value = x
                    else:
                        t.links.new(x, n.inputs[i])
                return n.outputs[0]
            face = t.nodes.new("ShaderNodeLayerWeight")
            face.inputs["Blend"].default_value = 0.5
            rim = math_of("POWER", face.outputs["Facing"], 3.2)
            here = t.nodes.new("ShaderNodeAttribute")
            here.attribute_name = "limb"
            light = math_of("ADD", rim, 0.04)
            if limbs:
                soft = t.nodes.new("ShaderNodeMapRange")    # l'arête seule : les pans de biais gardent leur matière
                soft.interpolation_type = "SMOOTHSTEP"
                soft.inputs["From Min"].default_value, soft.inputs["From Max"].default_value = 0.15, 0.6
                t.links.new(rim, soft.inputs["Value"])
                edge = soft.outputs["Result"]
                light = math_of("ADD", math_of("MULTIPLY", rim, 0.1), math_of("MULTIPLY", here.outputs["Fac"], math_of("ADD", math_of("MULTIPLY", math_of("MULTIPLY", rim, edge), 0.95), 0.012)))
            t.links.new(math_of("MULTIPLY", light, 4.0 * amount), emit.inputs["Strength"])
            t.links.new(skin, add.inputs[0])
            t.links.new(emit.outputs[0], add.inputs[1])
            t.links.new(add.outputs[0], end.inputs["Surface"])


def remparts(glb, run):
    """Les remparts de Brèche au repos : place, taille et ouverture de FBSBrecheKit (WallRestSide, WallRestBack, WallHeight, WallRestOpenRad)."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=glb)
    for o in [o for o in bpy.data.objects if o not in before]:
        if o.type != "MESH":
            continue
        side = 1.0 if "RempartL" in o.name else -1.0       # sa gauche est à +X, elle regarde −Y
        o.parent = None
        # En course : avancés de 18 cm et penchés de 7° (animation.json > breche > carry_*)
        o.matrix_world = Matrix.Translation((side * 0.69 * 1.075, 0.18 * 1.075 - 0.18 * run, 1.31 * 1.075)) @ Matrix.Rotation(math.radians(7 * run), 4, "X") \
            @ Matrix.Rotation(math.pi - side * 0.08, 4, "Z") @ Matrix.Scale(1.075, 4)
    for o in [o for o in bpy.data.objects if o not in before and o.type != "MESH"]:
        bpy.data.objects.remove(o)


def trail(points, place, width):
    pts = [Vector((p[0] * 0.01, -p[1] * 0.01, 0.0)) + Vector((place[0], place[1], 0.006)) for p in points]
    a, b = pts[0], pts[-1]
    d = b - a
    box((a + b) / 2, (width, max(d.length, 0) + width, 0.006), (0.95, 0.93, 0.86), 1.6, math.atan2(-d.x, d.y) if d.length > 1e-4 else 0.0)


def rest_of(path):
    """Globales au repos, depuis la sortie de glb_poses.py."""
    out, names, mats = {}, [], []
    lines = iter(open(path, encoding="utf-8"))
    n = int(next(lines).split()[1])
    for _ in range(n):
        a = next(lines).split()
        v = [float(x) for x in a[2:]]
        m = Matrix.LocRotScale(Vector(v[0:3]), Quaternion((v[6], v[3], v[4], v[5])), Vector((v[7],) * 3))
        g = m if int(a[1]) < 0 else mats[int(a[1])] @ m
        mats.append(g)
        t, q, s = g.decompose()
        out[a[0]] = [*t, q.x, q.y, q.z, q.w, s.x]
    return out


def main():
    shots = json.load(open(sys.argv[1], encoding="utf-8"))["shots"]
    models, dest = sys.argv[2], sys.argv[3]
    only = sys.argv[4:]
    sheets = {}
    for s in shots:
        sheets.setdefault(s["sheet"], []).append(s)
    for sheet, items in sheets.items():
        if only and not any(sheet.startswith(o) for o in only):
            continue
        scene = reset()
        big = next((v for k, v in (("contremaitre", 3.15), ("mere", 1.75), ("recycleur", 1.9)) if k in sheet), 1.0)
        behind = "camera" in sheet
        if behind:                                          # corps vivant seul, vu de derrière et d'un peu plus haut
            items = [dict(s, row=0) for s in items if s["row"] == 1]
        cols = max(s["col"] for s in items) + 1
        rows = max(s["row"] for s in items) + 1
        gap, deep = (3.6, 6.4) if sheet.startswith("12") else ((3.3 if "mere" in sheet else 2.6 if sheet.startswith("1") and sheet[1].isdigit() else 2.1) * big, (12.6 if sheet.startswith("6") else 9.0 if "recycleur" in sheet else 7.0 if sheet.startswith("10") else 5.6) * big)
        for s in items:
            # Profil : le corps avance vers la droite de l'image ; coups et socle de trois quarts
            place = Vector(((s["col"] - (cols - 1) / 2) * gap, -s["row"] * deep, 0))
            turned = sheet.startswith(("4", "5", "6", "10", "11", "12"))
            turn = Matrix.Rotation(math.radians(180 if behind else (90 if s["col"] < 2 else 0) if sheet.startswith("6") else 35 if turned else 90), 4, "Z")
            hold = bpy.data.objects.new("pose", None)
            scene.collection.objects.link(hold)
            before = set(bpy.data.objects)
            rest = rest_of(os.path.join(os.path.dirname(sys.argv[1]), "pose", s["model"] + ".txt"))
            body(os.path.join(models, s["model"] + ".glb"), s["bones"], rest, Vector((0, 0, 0)))
            if s["model"] == "breche":
                remparts(os.path.join(models, "wpn_remparts_breche.glb"), 1 if behind or s["row"] else 0)
            if "glow" in s:
                announce(set(bpy.data.objects) - before, s["glow"], s.get("climb", s["glow"]), s["limbs"])
            for m in s["marks"]:
                kept = [p for p in m if abs(p[1]) < gap * 48]
                if kept:
                    trail(kept, (0, 0), 0.05 * big)
            if "step" in s:
                box((0.45, 0, s["step"] * -0.01 + 0.002), (0.8, 1.0, 0.004), (0.2, 0.19, 0.18))
                box((-0.42, 0, 0.0), (0.72, 1.0, s["step"] * 0.02), (0.2, 0.19, 0.18)).location.z = -s["step"] * 0.01
            for o in set(bpy.data.objects) - before:
                if o.parent is None:
                    o.parent = hold
            hold.matrix_world = Matrix.Translation(place + Vector((0, 0, s.get("step", 0) * 0.01))) @ turn @ Matrix.Scale(s.get("zoom", 1.0), 4)
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
        scene.collection.objects.link(cam)
        scene.camera = cam
        aim = Vector((0, -(rows - 1) / 2 * deep, 0.75 * big))
        cam.location = aim + Vector((0, -20 * big, 9.5 * big))
        cam.rotation_euler = (aim - cam.location).to_track_quat("-Z", "Y").to_euler()
        cam.data.type = "ORTHO"
        cam.data.clip_end = 400
        cam.data.ortho_scale = max(cols * gap + 0.6 * big, (rows * deep * 0.45 + (1.0 if "mere" in sheet else 2.0) * big) * W / H)
        if rows == 1 and cols < 6:
            cam.data.ortho_scale = 6.4 if behind else 4.6
        if behind:
            cam.location = aim + Vector((3.2, -20, 5.2))
            cam.rotation_euler = (aim - cam.location).to_track_quat("-Z", "Y").to_euler()
        if sheet.startswith("12"):
            cam.data.ortho_scale = 14.6
        if sheet.startswith("6"):
            cam.location = aim + Vector((0, -20, 3.5))      # à hauteur d'homme : l'inclinaison se lit
            cam.rotation_euler = (aim - cam.location).to_track_quat("-Z", "Y").to_euler()
            cam.data.ortho_scale = 9.0
        scene.render.resolution_x, scene.render.resolution_y = W, W if sheet.startswith("12") else H
        scene.render.image_settings.file_format = "JPEG"
        scene.render.image_settings.quality = 88
        scene.render.filepath = os.path.join(dest, sheet + ".jpg")
        bpy.ops.render.render(write_still=True)
        print("IMAGE", scene.render.filepath)


if __name__ == "__main__":
    main()
