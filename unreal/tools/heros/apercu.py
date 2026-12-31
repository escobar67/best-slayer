"""Planche d'un héros préparé dans ses gestes, sans Unreal (Blender, Cycles) : contrôle des plis, de la prise et des appuis.

Usage : python3 apercu.py <heros.glb> <planche.jpg> <vue> <geste:instant> [...]     instant : 0 à 1 ; « bind » = bras en croix
vue : dos (trois quarts dos), face, jeu (caméra du joueur), main, paume, dessous (prise de l'épée), buste, nuque, hanche, hanche_dos.
Il faut bpy, numpy, Pillow. BS_COTE = côté d'une vignette (420).
"""
import io
import os
import sys
import tempfile

import bpy
import mathutils
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(os.path.dirname(HERE), "cloth-preview"), os.path.dirname(HERE)]
import render  # noqa: E402
from cloth_scene import Model, to_scene, turn_only  # noqa: E402

SCALE = 1.088


def matter(model, source, folder):
    made = bpy.data.materials.new(source["name"])
    nodes, links = made.node_tree.nodes, made.node_tree.links
    shader = nodes["Principled BSDF"]
    pbr = source["pbrMetallicRoughness"]

    def texture(info, data):
        path = os.path.join(folder, "{}_{}.png".format(source["name"], info["index"]))
        Image.open(io.BytesIO(model.image(info))).convert("RGB").save(path)
        node = nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(path)
        if data:
            node.image.colorspace_settings.name = "Non-Color"
        return node.outputs[0]
    links.new(texture(pbr["baseColorTexture"], False), shader.inputs["Base Color"])
    if "metallicRoughnessTexture" in pbr:
        split = nodes.new("ShaderNodeSeparateColor")
        links.new(texture(pbr["metallicRoughnessTexture"], True), split.inputs[0])
        links.new(split.outputs[1], shader.inputs["Roughness"])
        links.new(split.outputs[2], shader.inputs["Metallic"])
    if "normalTexture" in source:
        turn = nodes.new("ShaderNodeNormalMap")
        links.new(texture(source["normalTexture"], True), turn.inputs["Color"])
        links.new(turn.outputs[0], shader.inputs["Normal"])
    if "emissiveTexture" in source:
        links.new(texture(source["emissiveTexture"], False), shader.inputs["Emission Color"])
        shader.inputs["Emission Strength"].default_value = source.get("extensions", {}).get("KHR_materials_emissive_strength", {}).get("emissiveStrength", 1)
    return made


def light(s):
    s.cycles.samples = int(os.environ.get("BS_ECHANTILLONS", "24"))
    s.render.threads = int(os.environ.get("BS_FILS", "1"))
    s.world.node_tree.nodes["Background"].inputs[0].default_value = (0.2, 0.22, 0.28, 1)
    bpy.data.objects["soleil"].data.energy = 3.2
    for name, at, colour, power in (("chaud", (4, 3.5, 2.6), (1, .56, .3), 220), ("froid", (-3.5, -3, 3.2), (.6, .78, 1), 200)):
        lamp = bpy.data.objects.new(name, bpy.data.lights.new(name, "AREA"))
        lamp.data.energy, lamp.data.size, lamp.data.color, lamp.location = power, 1.6, colour, at
        lamp.rotation_euler = (mathutils.Vector((0, 0, 1)) - lamp.location).to_track_quat("-Z", "Y").to_euler()
        s.collection.objects.link(lamp)


def aim(s, view, places):
    hand = places["mixamorig_RightHandMiddle1"]
    look, away, lens = {"dos": ((0, 0, .95), (-3.0, -1.5, .7), 40), "face": ((0, 0, .95), (3.1, 1.3, .35), 40),
                        "jeu": ((1.2, -.55, 1.35), (-5.2, 0, 1.3), 38), "buste": ((0, 0, 1.45), (1.5, .75, .15), 38), "hanche": ((0, -.05, .85), (.9, 1.3, .1), 38), "hanche_dos": ((0, -.05, .85), (-1.2, 1.0, .1), 38), "nuque": ((0, 0, 1.35), (-1.7, -.8, .3), 38),
                        "main": (hand, (.45, -.5, .2), 34), "paume": (hand, (.35, .55, .1), 34), "dessous": (hand, (-.2, .3, -.5), 34)}[view]
    look, away = mathutils.Vector(look), mathutils.Vector(away)
    s.camera.location, s.camera.data.angle = look + away, np.radians(lens)
    s.camera.rotation_euler = (-away).to_track_quat("-Z", "Y").to_euler()


def main(path, target, view, *moments):
    side = int(os.environ.get("BS_COTE", "420"))
    model = Model(path)
    with tempfile.TemporaryDirectory() as folder:
        s = render.scene((side, side))
        light(s)
        made = [matter(model, p["material"], folder) for p in model.parts]
        shots = []
        for moment in moments:
            name, _, at = moment.partition(":")
            if name == "bind":
                pose = model.rest
            else:
                model.clip(name, 0, False)
                pose = model.clip(name, float(at) * model.tracks[name][1], False)
            body = []
            for part, mat in zip(model.parts, made):
                points, normals = model.skin(pose, part)
                mesh = bpy.data.meshes.new("corps")
                tri = np.unique(np.sort(part["triangles"], 1), axis=0, return_index=True)[1]
                tri = part["triangles"][np.sort(tri)]
                tri = tri[(tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2])]      # Blender plante sinon
                mesh.from_pydata(to_scene(points, (0, 0, 0), 0, SCALE).tolist(), [], tri.tolist())
                uv = part["uv"][tri.ravel()]
                mesh.uv_layers.new().data.foreach_set("uv", np.stack([uv[:, 0], 1 - uv[:, 1]], 1).ravel().astype(np.float32))
                mesh.materials.append(mat)
                mesh.normals_split_custom_set_from_vertices(turn_only(normals, 0).tolist())
                body.append(bpy.data.objects.new("corps", mesh))
                s.collection.objects.link(body[-1])
            places = dict(zip(model.names, to_scene(model.globals(pose)[:, :3, 3], (0, 0, 0), 0, SCALE)))
            aim(s, view, places)
            s.render.filepath = os.path.join(folder, "{}.png".format(len(shots)))
            bpy.ops.render.render(write_still=True)
            shots.append(Image.open(s.render.filepath).convert("RGB"))
            for one in body:
                bpy.data.objects.remove(one)
    wide = min(len(shots), 4)
    sheet = Image.new("RGB", (side * wide, side * -(-len(shots) // wide)))
    for i, one in enumerate(shots):
        sheet.paste(one, (i % wide * side, i // wide * side))
    sheet.save(target, quality=90)


if __name__ == "__main__":
    main(*sys.argv[1:])
