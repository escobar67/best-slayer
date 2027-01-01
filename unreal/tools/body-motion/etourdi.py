#!/usr/bin/env python3
"""Rend les poses d'etourdi.cpp sur les vrais modèles (Blender, Cycles) : vue de la caméra de jeu, héros devant, puis profil.

    etourdi.py <poses.json> <dossier des textes de pose> <dossier des GLB> <dossier de sortie> <étiquette> [boss…]
Rendu approché, pas une capture Unreal. Une image par boss, par moment et par vue : <étiquette>_<boss>_<moment>_<vue>.png.
"""
import json
import math
import os
import sys

import bpy
from mathutils import Vector

from render import body, box, reset, rest_of

SIZE = (440, 400)
HERO_M = 1.8


def aim(cam, at, to):
    cam.location = Vector(at)
    cam.rotation_euler = (Vector(to) - cam.location).to_track_quat("-Z", "Y").to_euler()


def main():
    shots = json.load(open(sys.argv[1], encoding="utf-8"))["shots"]
    poses, models, dest, tag, only = sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5], sys.argv[6:]
    tall = {s["boss"]: s["high"] * 0.01 for s in shots if s["name"] == "debout"}
    moments = os.environ.get("MOMENTS", "").split()  # vide : tous
    for s in shots:
        if (only and s["boss"] not in only) or (moments and s["name"] not in moments):
            continue
        scene = reset()
        scene.cycles.samples = 10
        scene.render.resolution_x, scene.render.resolution_y = SIZE
        body(os.path.join(models, s["model"] + ".glb"), s["bones"], rest_of(os.path.join(poses, s["model"] + ".txt")), Vector((0, 0, 0)))
        high = tall[s["boss"]]
        # Héros à portée de lame, caméra d'épaule du jeu
        front = -0.36 * high - 1.6
        bpy.ops.mesh.primitive_cylinder_add(radius=0.22, depth=HERO_M, location=(0.0, front, HERO_M / 2))
        bpy.context.object.data.materials.append(bpy.data.materials.new("heros"))
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
        scene.collection.objects.link(cam)
        scene.camera = cam
        cam.data.clip_end = 400
        for view in ("jeu", "profil"):
            if view == "jeu":
                cam.data.type, cam.data.angle = "PERSP", math.radians(78)
                aim(cam, (-0.7, front - 4.2, 2.3), (-0.3, 0, 0.42 * high))
            else:
                cam.data.type, cam.data.ortho_scale = "ORTHO", high * 1.5
                aim(cam, (-40, -0.1 * high, 0.55 * high + 3), (0, -0.1 * high, 0.5 * high))
            scene.render.filepath = os.path.join(dest, "%s_%s_%s_%s.png" % (tag, s["boss"], s["name"], view))
            bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main()
