"""Planche avant/après d'une étoffe, rendue par Blender (bpy, Cycles) depuis la caméra de jeu : vrai modèle, vrais clips,
vraie simulation (cloth_scene.py), corps vivant compris. Rangée du haut : modèle sans os d'étoffe ; rangée du bas : modèle préparé.
Usage : python render.py <heros> <sans_etoffe.glb> <prepare.glb> <planche.jpg> [pres]   (il faut bpy, numpy, Pillow)
pres : le dos de près, au repos puis dans la foulée.
"""
import io
import os
import sys
import tempfile

import bpy
import mathutils
import numpy as np
from PIL import Image

from cloth_scene import STATURE, Model, simulate, to_scene, track, turn_only

# (scénario, instant s) : repos, course, dash, saut, coup final, virage à 300°/s, recul
MOMENTS = {
    "fantassin": [("repos", 1.5), ("course", 2.0), ("dash", 0.72), ("saut", 1.4), ("combo", 1.7), ("virage", 1.8), ("recul", 1.6)],
    "severe": [("repos", 1.5), ("course", 2.0), ("dash", 0.85), ("saut", 1.2), ("combo", 1.5), ("virage", 1.5), ("recul", 1.6)],
    "demain_9": [("repos", 1.5), ("course", 2.0), ("dash", 0.78), ("saut", 1.2), ("combo", 1.4), ("virage", 1.5), ("recul", 1.6)],
}
CLOSE = [("repos", 2.5), ("course", 1.9), ("course", 2.02), ("course", 2.15)]
SIZE = (300, 400)
RATE = 60


def scene(size):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.samples = 24
    s.cycles.use_denoising = True
    s.cycles.max_bounces = 3
    s.render.threads_mode, s.render.threads = "FIXED", 2
    s.render.resolution_x, s.render.resolution_y = size
    s.view_settings.view_transform = "AgX"
    s.world = bpy.data.worlds.new("ciel")
    s.world.use_nodes = True
    s.world.node_tree.nodes["Background"].inputs[0].default_value = (0.42, 0.47, 0.58, 1)
    sun = bpy.data.objects.new("soleil", bpy.data.lights.new("soleil", "SUN"))
    sun.data.energy, sun.data.angle = 4.0, 0.03
    sun.rotation_euler = (np.radians(48), np.radians(-14), np.radians(-40))
    s.collection.objects.link(sun)
    bpy.ops.mesh.primitive_plane_add(size=80)
    ground = bpy.data.materials.new("sol")
    ground.use_nodes = True
    ground.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.16, 0.16, 0.18, 1)
    bpy.context.object.data.materials.append(ground)
    s.camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    s.camera.data.angle = np.radians(40)
    s.collection.objects.link(s.camera)
    return s


def material(model, source, folder):
    made = bpy.data.materials.new(source.get("name", "matiere"))
    made.use_nodes = True
    made.use_backface_culling = False
    nodes, links = made.node_tree.nodes, made.node_tree.links
    shader = nodes["Principled BSDF"]
    pbr = source["pbrMetallicRoughness"]
    shader.inputs["Roughness"].default_value = max(pbr.get("roughnessFactor", 0.8), 0.6)
    for texture, slot in ((pbr.get("baseColorTexture"), "Base Color"), (source.get("emissiveTexture"), "Emission Color")):
        if texture:
            path = os.path.join(folder, "{}_{}.png".format(len(bpy.data.materials), slot[:4]))
            Image.open(io.BytesIO(model.image(texture))).convert("RGB").resize((2048, 2048)).save(path)
            node = nodes.new("ShaderNodeTexImage")
            node.image = bpy.data.images.load(path)
            links.new(node.outputs[0], shader.inputs[slot])
            if slot == "Emission Color":
                shader.inputs["Emission Strength"].default_value = 1.5
    return made


def shots(s, model, hero, alive, folder, row, moments, near):
    made = [material(model, p["material"], folder) for p in model.parts]
    for part in model.parts:   # triangles plats ou en double du modèle Tripo : Blender s'arrête net dessus
        tri = np.sort(part["triangles"], 1)
        flat = (tri[:, 0] == tri[:, 1]) | (tri[:, 1] == tri[:, 2])
        first = np.zeros(len(tri), bool)
        first[np.unique(tri, axis=0, return_index=True)[1]] = True
        part["triangles"] = part["triangles"][first & ~flat]
    out = []
    for rank, (name, at) in enumerate(moments):
        frames = track(model, hero, name, RATE)
        poses = simulate(model, hero, frames, alive=alive)[0]
        k = min(int(at * RATE), len(frames) - 1)
        place, yaw = frames[k][2], frames[k][3]
        body = []
        for part, mat in zip(model.parts, made):
            points, normals = model.skin(poses[k], part)
            mesh = bpy.data.meshes.new("corps")
            mesh.from_pydata(to_scene(points, (0, 0, place[2]), yaw, STATURE[hero]).tolist(), [], part["triangles"].tolist())
            uv = part["uv"][part["triangles"].ravel()]
            mesh.uv_layers.new().data.foreach_set("uv", np.stack([uv[:, 0], 1.0 - uv[:, 1]], 1).ravel().astype(np.float32))
            mesh.materials.append(mat)
            mesh.normals_split_custom_set_from_vertices(turn_only(normals, yaw).tolist())
            body.append(bpy.data.objects.new("corps", mesh))
            s.collection.objects.link(body[-1])
        ahead = mathutils.Vector((np.cos(-yaw), np.sin(-yaw), 0))
        look = mathutils.Vector((0, 0, (0.92 if near else 1.0) + place[2] * 0.8))
        s.camera.location = look - ahead * (1.9 if near else 3.4) + mathutils.Vector((-ahead.y, ahead.x, 0)) * (0.25 if near else 0.9) + mathutils.Vector((0, 0, 0.3 if near else 0.75))
        s.camera.rotation_euler = (look - s.camera.location).to_track_quat("-Z", "Y").to_euler()
        s.render.filepath = os.path.join(folder, "{}_{}.png".format(row, rank))
        bpy.ops.render.render(write_still=True)
        out.append(Image.open(s.render.filepath).convert("RGB"))
        for one in body:
            bpy.data.objects.remove(one)
    return out


def main(hero, before, after, target, view=""):
    near = view == "pres"
    size, moments = ((420, 560), CLOSE) if near else (SIZE, MOMENTS[hero])
    sheet = Image.new("RGB", (size[0] * len(moments), size[1] * 2))
    with tempfile.TemporaryDirectory() as folder:
        s = scene(size)
        for row, (path, alive) in enumerate(((before, False), (after, True))):
            for i, one in enumerate(shots(s, Model(path), hero, alive, folder, row, moments, near)):
                sheet.paste(one, (i * size[0], row * size[1]))
    sheet.save(target, quality=86)


if __name__ == "__main__":
    main(*sys.argv[1:6])
