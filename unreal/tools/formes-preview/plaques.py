#!/usr/bin/env python3
"""Fonds de l'aperçu des formes d'armes : le vrai héros dans sa vraie pose, vu par la caméra du jeu (Blender, Cycles).

    plaques.py <plan.json> <dossier de travail>
Le plan (scenes.py) donne les prises : modèle GLB, squelette en texte (body-motion/glb_poses.py), clip, instant, caméra, figurants.
Pour chacune : <nom>.rgb (flottants linéaires), <nom>.z (profondeur en cm) et <nom>.hold (repères de l'arme, des remparts, des talons…).
Rendu approché, pas une capture Unreal. Une prise déjà faite n'est pas refaite.
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

FLIP = Matrix.Diagonal((1, -1, 1, 1))   # Unreal (main gauche) → Blender
YAW = Matrix.Rotation(math.radians(-90), 4, "Z")   # maillage d'Unreal (devant +Y) → héros (devant +X), axes d'Unreal


def lire(path):
    """Repos et clips : matrices globales en cm, axes d'Unreal."""
    lines = iter(open(path, encoding="utf-8"))
    count = int(next(lines).split()[1])
    names, parents, rest, scales, clips = [], [], [], [], {}
    for _ in range(count):
        a = next(lines).split()
        names.append(a[0])
        parents.append(int(a[1]))
        v = [float(x) for x in a[2:]]
        rest.append(v[:7])
        scales.append(v[7])
    for line in lines:
        _, name, length, frames = line.split()
        clips[name] = (float(length), [[float(x) for x in next(lines).split()] for _ in range(int(frames))])
    return names, parents, rest, scales, clips


def globales(parents, locaux, scales):
    out = []
    for p, v, s in zip(parents, locaux, scales):
        m = Matrix.LocRotScale(Vector(v[0:3]), Quaternion((v[6], v[3], v[4], v[5])), Vector((s,) * 3))
        out.append(m if p < 0 else out[p] @ m)
    return out


def pose(data, clip, t):
    names, parents, rest, scales, clips = data
    if not clip:
        return globales(parents, rest, scales)
    length, frames = clips[clip]
    row = frames[min(max(round(t * 30.0), 0), len(frames) - 1)]
    return globales(parents, [row[i * 7:i * 7 + 7] for i in range(len(names))], scales)


def material(color, rough=0.9, glow=0.0):
    m = bpy.data.materials.new("m")
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Emission Color"].default_value = (*color, 1)
    b.inputs["Emission Strength"].default_value = glow
    return m


def box(at, size, mat):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at)
    o = bpy.context.object
    o.scale = size
    o.data.materials.append(mat)
    return o


def corps(glb, names, monde, repos, place):
    """Pose le modèle : chaque os va à sa place d'Unreal ; l'import de Blender les tourne d'un décalage constant, lu au repos."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=glb)
    new = [o for o in bpy.data.objects if o not in before]
    for o in new:
        if o.name.startswith("Icosphere"):
            o.hide_render = True
    arm = next((o for o in new if o.type == "ARMATURE"), None)
    if arm is None:
        for o in new:
            if o.parent is None:
                o.matrix_world = place @ o.matrix_world
        return new
    if arm.animation_data:
        arm.animation_data_clear()
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix()
    bpy.context.view_layer.update()

    def blender(m):
        t, q, s = m.decompose()
        return FLIP @ Matrix.LocRotScale(t * 0.01, q, s) @ FLIP
    at = {n: i for i, n in enumerate(names)}
    # Le GLB source n'a pas toujours la taille de l'export lu dans le squelette : sans cette mise à l'échelle, la peau s'étire entre les os
    if at:
        bouts = [next(pb for pb in arm.pose.bones if pb.name.endswith(n)) for n in ("Hips", "Head")]
        ici = [(arm.matrix_world @ pb.bone.matrix_local).to_translation() for pb in bouts]
        jeu = [blender(repos[at[pb.name] if pb.name in at else at[pb.name.replace(":", "_")]]).to_translation() for pb in bouts]
        grandir = Matrix.Scale((jeu[1] - jeu[0]).length / (ici[1] - ici[0]).length, 4)
        for o in new:
            if o.parent is None:
                o.matrix_world = grandir @ o.matrix_world
        bpy.context.view_layer.update()
    inv = arm.matrix_world.inverted()
    goal = {}
    for pb in arm.pose.bones:
        i = at.get(pb.name, at.get(pb.name.replace(":", "_")))
        if i is not None:
            offset = blender(repos[i]).inverted() @ (arm.matrix_world @ pb.bone.matrix_local)
            goal[pb.name] = inv @ blender(monde[i]) @ offset

    def walk(pb):
        if pb.name in goal:
            pb.matrix = goal[pb.name]
            bpy.context.view_layer.update()
        for c in pb.children:
            walk(c)
    for pb in arm.pose.bones:
        if not pb.parent:
            walk(pb)
    hold = bpy.data.objects.new("place", None)
    bpy.context.scene.collection.objects.link(hold)
    for o in new:
        if o.parent is None:
            o.parent = hold
    hold.matrix_world = place
    return new


def scene(jour):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    world = bpy.data.worlds.new("monde")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.34, 0.42, 0.52, 1) if jour else (0.05, 0.055, 0.07, 1)
    s.world = world
    lamps = (("cle", 3.6, (1.0, 0.9, 0.76), (48, 0, -52)), ("contre", 1.4, (0.6, 0.74, 1.0), (62, 0, 110))) if jour else \
        (("cle", 2.2, (1.0, 0.84, 0.66), (48, 0, -52)), ("contre", 1.8, (0.55, 0.7, 1.0), (62, 0, 110)))
    for name, energy, color, angle in lamps:
        lamp = bpy.data.objects.new(name, bpy.data.lights.new(name, "SUN"))
        lamp.data.energy, lamp.data.color, lamp.data.angle = energy, color, 0.05
        lamp.rotation_euler = [math.radians(a) for a in angle]
        s.collection.objects.link(lamp)
    base = 0.2 if jour else 0.075
    tones = [material((base * k, base * k * 0.97, base * k * 0.94)) for k in (0.86, 1.0, 1.14)]
    for x in range(-3, 14):
        for y in range(-9, 10):
            box((x * 2.0, y * 2.0, -0.05), (1.96, 1.96, 0.1), tones[(x * 7 + y * 3 + x * y) % 3])
    box((10, 0, -0.08), (60, 60, 0.1), material((base * 0.3,) * 3))
    s.render.engine = "CYCLES"
    s.cycles.use_denoising = True
    s.view_settings.view_transform = "Raw"
    return s


def rendre(s, path, samples):
    s.cycles.samples = samples
    s.render.image_settings.file_format = "OPEN_EXR"
    s.render.image_settings.color_depth = "32"
    s.render.filepath = path + ".exr"
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path + ".exr")
    img.colorspace_settings.name = "Non-Color"
    a = np.empty(len(img.pixels), np.float32)
    img.pixels.foreach_get(a)
    a = a.reshape(img.size[1], img.size[0], 4)[::-1, :, :3]
    bpy.data.images.remove(img)
    os.remove(path + ".exr")
    return a


def main():
    plan = json.load(open(sys.argv[1], encoding="utf-8"))
    out = sys.argv[2]
    cache = {}
    for shot in plan["prises"]:
        path = os.path.join(out, shot["nom"])
        if os.path.exists(path + ".hold") and not os.environ.get("BS_REFAIRE"):
            continue
        data = cache.setdefault(shot["squelette"], None) or lire(shot["squelette"])
        cache[shot["squelette"]] = data
        s = scene(shot.get("jour", False))
        scale = shot["taille"]
        monde, repos = pose(data, shot["clip"], shot["t"]), pose(data, None, 0)
        lift = shot.get("leve", 0.0)
        turn = Matrix.Rotation(math.radians(90), 4, "Z") @ Matrix.Scale(scale, 4)
        corps(shot["glb"], data[0], monde, repos, Matrix.Translation((0, 0, lift * 0.01)) @ turn)
        # Repères utiles, en cm, axes d'Unreal, héros aux pieds de l'origine, devant +X
        place = Matrix.Translation((0, 0, lift)) @ YAW @ Matrix.Scale(scale, 4)
        os_ = {n.split("_", 1)[-1]: place @ m for n, m in zip(data[0], monde)}
        hold = {}
        if "arme" in shot:
            hand = os_[shot["arme"]["bone"]]
            t, q, _ = hand.decompose()
            hold["garde"] = list(t + q @ (Vector(shot["arme"]["guard_m"]) * 100 * scale))
            hold["pointe"] = list(t + q @ (Vector(shot["arme"]["tip_m"]) * 100 * scale))
        for n in ("LeftFoot", "RightFoot", "LeftLeg", "RightLeg", "Spine2", "Head", "LeftHand", "RightHand", "LeftToeBase", "RightToeBase"):
            hold[n] = list(os_[n].to_translation())
        for piece in shot.get("pieces", []):
            before = set(bpy.data.objects)
            bpy.ops.import_scene.gltf(filepath=piece["glb"])
            for o in [o for o in bpy.data.objects if o not in before]:
                if o.type != "MESH" or piece["noeud"] not in o.name:
                    if o.type == "MESH":
                        o.hide_render = True
                    continue
                o.parent = None
                x, y, z = piece["at"]
                o.matrix_world = Matrix.Translation((x * 0.01, -y * 0.01, z * 0.01)) @ Matrix.Rotation(math.radians(270 - piece["lacet"]), 4, "Z") @ Matrix.Scale(piece["taille"], 4)
        for foe in shot.get("ennemis", []):
            x, y, z = foe["at"]
            corps(foe["glb"], [], [], [], Matrix.Translation((x * 0.01, -y * 0.01, z * 0.01)) @ Matrix.Rotation(math.radians(-90 - foe.get("lacet", 0)), 4, "Z"))
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
        s.collection.objects.link(cam)
        s.camera = cam
        frm, to = shot["camera"]["de"], shot["camera"]["vers"]
        cam.location = (frm[0] * 0.01, -frm[1] * 0.01, frm[2] * 0.01)
        aim = Vector((to[0] * 0.01, -to[1] * 0.01, to[2] * 0.01))
        cam.rotation_euler = (aim - cam.location).to_track_quat("-Z", "Y").to_euler()
        cam.data.sensor_fit = "HORIZONTAL"
        cam.data.angle = math.radians(shot["camera"]["fov"])
        cam.data.clip_end = 400
        s.render.resolution_x, s.render.resolution_y = plan["taille"]
        rendre(s, path, 24).tofile(path + ".rgb")
        depth = bpy.data.materials.new("profondeur")
        depth.use_nodes = True
        t = depth.node_tree
        t.nodes.clear()
        end, emit, view = (t.nodes.new("ShaderNode" + n) for n in ("OutputMaterial", "Emission", "CameraData"))
        t.links.new(view.outputs["View Z Depth"], emit.inputs["Strength"])
        t.links.new(emit.outputs[0], end.inputs[0])
        s.view_layers[0].material_override = depth
        s.cycles.use_denoising = False
        s.cycles.max_bounces = 0
        s.cycles.pixel_filter_type = "BOX"
        s.cycles.filter_width = 0.01
        s.world.node_tree.nodes["Background"].inputs[0].default_value = (1000, 1000, 1000, 1)
        (rendre(s, path, 1)[:, :, 0] * 100).astype(np.float32).tofile(path + ".z")
        json.dump(hold, open(path + ".hold", "w"))
        print("PRISE", shot["nom"], flush=True)


main()
