"""Étoffes vues comme le joueur les voit, sans Unreal : caméra du jeu (hero_controller.json > camera), lumière d'arène, vrai
modèle préparé, vrais clips, vraie simulation (cloth_scene.py). Complète render.py, qui cadre le héros seul en studio.

Usage : python vue_jeu.py <heros> <prepare.glb> <dossier> <vue> <scénario:instant> [<scénario:instant> …]
vue : jeu (caméra du joueur, recadrée sur le héros), dos (de près), cote (profil, pour lire la traînée), face (trois quarts avant gauche).
Une image par instant, `<vue>_<scénario>_<instant>.png`. Lancer plusieurs fois en même temps pour aller plus vite ; BS_BROUILLON=1 : images d'essai.
Il faut bpy, numpy et Pillow, et g++ pour la simulation.
"""
import json
import os
import sys
import tempfile

import bpy
import mathutils
import numpy as np

import render
from cloth_scene import STATURE, UNREAL, Model, simulate, to_scene, track, turn_only

RATE = 60
FOV_DEG = 70.0   # vertical (BSBossFraming.h > VerticalFovDeg)
SIZES = {"jeu": (1280, 720), "dos": (560, 720), "cote": (560, 720), "face": (560, 720)}


def camera_rule():
    path = os.path.join(UNREAL, "..", "assets", "data", "hero_controller.json")
    return json.load(open(path, encoding="utf-8"))["camera"]


def light(s):
    """Lumière d'arène : ciel sombre et froid, lune en clé qui rase le dos, four chaud en contre."""
    s.cycles.samples = 40
    s.world.node_tree.nodes["Background"].inputs[0].default_value = (0.10, 0.12, 0.17, 1)
    sun = bpy.data.objects["soleil"]
    sun.data.energy, sun.data.angle, sun.data.color = 3.4, 0.02, (0.86, 0.92, 1.0)
    sun.rotation_euler = (np.radians(46), np.radians(-24), np.radians(-58))
    warm = bpy.data.objects.new("four", bpy.data.lights.new("four", "AREA"))
    warm.data.energy, warm.data.size, warm.data.color = 130, 1.5, (1.0, 0.52, 0.24)
    warm.location = (4.5, 4.0, 2.6)
    warm.rotation_euler = (mathutils.Vector((0, 0, 1)) - warm.location).to_track_quat("-Z", "Y").to_euler()
    s.collection.objects.link(warm)
    bpy.data.materials["sol"].node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.055, 0.056, 0.064, 1)


def relief(model, source, made, folder):
    """Carte de relief du modèle : sans elle, les plis fins manquent."""
    info = source.get("normalTexture")
    if not info:
        return
    path = os.path.join(folder, "relief_{}.png".format(made.name))
    open(path, "wb").write(model.image(info))
    nodes, links = made.node_tree.nodes, made.node_tree.links
    image, turn = nodes.new("ShaderNodeTexImage"), nodes.new("ShaderNodeNormalMap")
    image.image = bpy.data.images.load(path)
    image.image.colorspace_settings.name = "Non-Color"
    links.new(image.outputs[0], turn.inputs["Color"])
    links.new(turn.outputs[0], nodes["Principled BSDF"].inputs["Normal"])


def aim(s, view, ahead, lift):
    right = mathutils.Vector((ahead.y, -ahead.x, 0))
    up = mathutils.Vector((0, 0, 1))
    if view == "jeu":
        rule = camera_rule()
        pitch = np.radians(rule["pitch_deg"])
        sight = ahead * np.cos(pitch) + up * np.sin(pitch)
        s.camera.location = up * (rule["pivot_height"] + lift) + right * rule["shoulder_offset"] - sight * rule["distance"]
        s.camera.rotation_euler = sight.to_track_quat("-Z", "Y").to_euler()
        s.camera.data.sensor_fit = "VERTICAL"
        s.camera.data.angle = np.radians(FOV_DEG)
        # Recadrage : la part de l'écran où est le héros
        s.render.use_border = s.render.use_crop_to_border = True
        s.render.border_min_x, s.render.border_max_x, s.render.border_min_y, s.render.border_max_y = 0.16, 0.54, 0.08, 0.86
        return
    look = up * (0.95 + lift)
    away = {"dos": -ahead * 2.7 + right * 0.5, "cote": -right * 2.9 - ahead * 0.7, "face": ahead * 2.6 - right * 1.0}[view]
    s.camera.location = look + away + up * 0.35
    s.camera.rotation_euler = (look - s.camera.location).to_track_quat("-Z", "Y").to_euler()


def main(hero, path, folder, view, *moments):
    os.makedirs(folder, exist_ok=True)
    with tempfile.TemporaryDirectory() as made_in:
        s = render.scene(SIZES[view])
        s.render.resolution_percentage = 150 if view == "jeu" else 100
        s.render.threads = 1
        light(s)
        if os.environ.get("BS_BROUILLON"):   # essai : quatre fois moins de points et de lumière
            s.cycles.samples, s.render.resolution_percentage = 10, s.render.resolution_percentage // 2
        model = Model(path)
        made = []
        for part in model.parts:
            made.append(render.material(model, part["material"], made_in))
            relief(model, part["material"], made[-1], made_in)
            part["triangles"] = clean(part["triangles"])
        played = {}
        for moment in moments:
            name, at = moment.split(":")
            if name not in played:
                frames = track(model, hero, name, RATE)
                played[name] = frames, simulate(model, hero, frames)[0]
            frames, poses = played[name]
            k = min(int(float(at) * RATE), len(frames) - 1)
            lift, yaw = frames[k][2][2], frames[k][3]
            body = []
            for part, mat in zip(model.parts, made):
                points, normals = model.skin(poses[k], part)
                mesh = bpy.data.meshes.new("corps")
                mesh.from_pydata(to_scene(points, (0, 0, lift), yaw, STATURE[hero]).tolist(), [], part["triangles"].tolist())
                uv = part["uv"][part["triangles"].ravel()]
                mesh.uv_layers.new().data.foreach_set("uv", np.stack([uv[:, 0], 1.0 - uv[:, 1]], 1).ravel().astype(np.float32))
                mesh.materials.append(mat)
                mesh.normals_split_custom_set_from_vertices(turn_only(normals, yaw).tolist())
                body.append(bpy.data.objects.new("corps", mesh))
                s.collection.objects.link(body[-1])
            aim(s, view, mathutils.Vector((np.cos(-yaw), np.sin(-yaw), 0)), lift * 0.8)
            s.render.filepath = os.path.join(folder, "{}_{}_{}.png".format(view, name, at))
            bpy.ops.render.render(write_still=True)
            for one in body:
                bpy.data.objects.remove(one)


def clean(triangles):
    """Triangles plats ou en double du modèle Tripo : Blender s'arrête net dessus."""
    tri = np.sort(triangles, 1)
    first = np.zeros(len(tri), bool)
    first[np.unique(tri, axis=0, return_index=True)[1]] = True
    return triangles[first & (tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2])]


if __name__ == "__main__":
    main(*sys.argv[1:])
