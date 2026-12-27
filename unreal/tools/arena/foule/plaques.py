"""Où tiennent les plaques d'armure de la jauge de rupture sur chaque type d'ennemi : écrit Data/plaques_armure.json.

Quatre plaques sur le torse et quatre dans le dos, posées sur la vraie surface du modèle au repos, dans le repère de l'os du
trophée : elles suivent le buste dans toutes ses animations. À relancer quand un modèle d'ennemi change.
Usage : <python avec bpy> unreal/tools/arena/foule/plaques.py [--image dossier] [type...]
"""
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bpy  # noqa: E402
from mathutils import Vector  # noqa: E402
from mathutils.bvhtree import BVHTree  # noqa: E402

import foule  # noqa: E402

DATA = os.path.join(foule.REPO, "unreal/BestSlayer/Data/plaques_armure.json")
DOC = ("Plaques d'armure de la jauge de rupture (ABSEnemyBase::DrawPlates), écrit par unreal/tools/arena/foule/plaques.py : à relancer "
       "quand un modèle change. types > at : quatre plaques du torse puis quatre du dos, chacune [droite, dos, haut, puis la même "
       "normale] en mètres du jeu au repos, portée par `bone` ; size : demi-largeur (m).")
# Hauteur du rang de plaques, en part de la taille du modèle
CHEST = {"faucheur": .69, "tank": .67, "petard": .55, "tireur": .66, "fissureur": .6, "soigneur": .52, "volant": .55, "arpenteur": .72, "bourdon": .66, "glaneur": .5}
ANGLES = (-48, -16, 16, 48)
# Le Tank tient son bouclier à gauche : ses plaques glissent du côté découvert
TURN = {"tank": -20}
LIFT = .04


def torso(kind):
    """Surface du buste au repos, pieds à zéro, en mètres du jeu : les bras bougent sans lui, ils ne portent rien."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=foule.model(kind))
    rig = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    rig.data.pose_position = "REST"
    bpy.context.view_layer.update()
    name = foule.TROPHY["types"][kind]["bone"]
    bone = rig.data.bones.get(name) or rig.data.bones[name.replace("mixamorig:", "mixamorig_")]
    kept = {bone.name} | {b.name for b in bone.parent_recursive}
    points, faces, every = [], [], []
    dg = bpy.context.evaluated_depsgraph_get()
    for o in [o for o in bpy.data.objects if o.type == "MESH" and not o.name.startswith("Icosphere")]:
        me = o.evaluated_get(dg).to_mesh()
        names = {g.index: g.name for g in o.vertex_groups}
        own = [max(v.groups, key=lambda g: g.weight, default=None) for v in me.vertices]
        first = len(points)
        points += [o.matrix_world @ v.co for v in me.vertices]
        every += [[first + k for k in p.vertices] for p in me.polygons]
        faces += [[first + k for k in p.vertices] for p in me.polygons if all(own[k] is None or names[own[k].group] in kept for k in p.vertices)]
    low, high = min(p.z for p in points), max(p.z for p in points)
    size = foule.RULES["height_m"][kind] / (high - low)
    return [Vector((p.x, p.y, p.z - low)) * size for p in points], faces, every


def place(kind):
    points, faces, every = torso(kind)
    tall = foule.RULES["height_m"][kind]
    z = CHEST[kind] * tall
    ring = [points[k] for f in faces for k in f if abs(points[k].z - z) < .06 * tall]
    mid = Vector(((min(p.x for p in ring) + max(p.x for p in ring)) / 2, (min(p.y for p in ring) + max(p.y for p in ring)) / 2, 0))
    wide = max(p.x for p in ring) - min(p.x for p in ring)
    tree, out = BVHTree.FromPolygons(points, faces), []
    for back in (0, 180):
        ways, reach = [], []
        for a in ANGLES:
            r = math.radians(a + back + TURN.get(kind, 0) * (1 if back == 0 else -1))
            ways.append(Vector((math.sin(r), -math.cos(r), 0)))
            drop = z - .035 * tall * (abs(a) > 40)   # les plaques du bord tombent un peu, comme une épaulière
            hit = tree.ray_cast(Vector((mid.x, mid.y, drop)) + ways[-1] * 5, -ways[-1])[0]
            reach.append(max((hit - mid).dot(ways[-1]), 0) if hit else 0)
        # un rang régulier : chaque plaque aussi loin que sa jumelle, la plus sortie des deux
        for k, way in enumerate(ways):
            at = Vector((mid.x, mid.y, z - .035 * tall * (k in (0, 3)))) + way * (max(reach[k], reach[3 - k], .16 * wide) + LIFT)
            out.append([round(v, 3) for v in (*at, *(way + Vector((0, 0, .18))).normalized())])
    return {"bone": foule.TROPHY["types"][kind]["bone"], "size": round(min(max(wide * .16, .075), .16), 3), "at": out}, points, every


def show(kind, spot, points, every, folder):
    """Le modèle et ses plaques, de trois quarts devant et derrière : à regarder avant de croire les chiffres."""
    me = bpy.data.meshes.new("corps")
    me.from_pydata(points, [], every)
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    scene = bpy.context.scene
    scene.collection.objects.link(bpy.data.objects.new("corps", me))
    for x, y, z, nx, ny, nz in spot["at"]:
        n = Vector((nx, ny, nz))
        side = n.cross(Vector((0, 0, 1))).normalized() * spot["size"]
        up = side.cross(n).normalized() * spot["size"]
        q = bpy.data.meshes.new("plaque")
        c = Vector((x, y, z))
        q.from_pydata([c - side - up, c + side - up, c + side + up, c - side + up], [], [(0, 1, 2, 3)])
        o = bpy.data.objects.new("plaque", q)
        o.color = (1, .35, .1, 1)
        scene.collection.objects.link(o)
    cam = bpy.data.objects.new("vue", bpy.data.cameras.new("vue"))
    cam.data.type, cam.data.ortho_scale = "ORTHO", foule.RULES["height_m"][kind] * 1.15
    scene.collection.objects.link(cam)
    scene.camera = cam
    scene.render.engine, scene.cycles.samples, scene.cycles.device = "CYCLES", 8, "CPU"
    scene.render.resolution_x = scene.render.resolution_y = 360
    red = bpy.data.materials.new("plaque")
    red.use_nodes = True
    red.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.9, .12, .02, 1)
    for o in scene.objects:
        if o.name.startswith("plaque"):
            o.data.materials.append(red)
    scene.world = bpy.data.worlds.new("ciel")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.8, .8, .8, 1)
    for tag, a in (("devant", 25), ("dos", 205)):
        r = math.radians(a)
        way = Vector((math.sin(r), -math.cos(r), .25)).normalized()
        cam.location = Vector((0, 0, foule.RULES["height_m"][kind] / 2)) + way * 12
        cam.rotation_euler = (-way).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(folder, "{}_{}.png".format(kind, tag))
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    args = sys.argv[1:]
    folder = args[args.index("--image") + 1] if "--image" in args else ""
    wanted = [a for a in args if a in CHEST] or list(CHEST)
    old = json.load(open(DATA, encoding="utf-8"))["types"] if os.path.exists(DATA) else {}
    for kind in wanted:
        spot, points, every = place(kind)
        old[kind] = spot
        print(kind, spot["size"], flush=True)
        if folder:
            show(kind, spot, points, every, folder)
    rows = ",\n".join('\t\t"{}": {}'.format(k, json.dumps(old[k])) for k in CHEST if k in old)
    with open(DATA, "w", encoding="utf-8") as f:
        f.write('{\n\t"_doc": ' + json.dumps(DOC, ensure_ascii=False) + ',\n\t"types": {\n' + rows + "\n\t}\n}\n")
