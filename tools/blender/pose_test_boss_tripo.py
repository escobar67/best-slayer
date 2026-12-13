"""Test de pose des squelettes de boss Tripo (rig_boss_tripo.py) : relit le GLB exporté (preuve que peau et os
passent l'export), pose le boss au repos puis dans une pose d'attaque, et rend 2 vues de chaque (Cycles CPU).

Les rotations sont données dans le repère du monde (axe, degrés) autour de la tête de l'os : indépendantes des axes
locaux choisis par l'import glTF. Usage :
  python3 tools/blender/pose_test_boss_tripo.py -- <boss> <rig.glb> <dossier_sortie>
"""
import math
import sys

import bpy
import mathutils

V = mathutils.Vector
M = mathutils.Matrix

# Poses de test : os -> liste d'opérations ("rot", axe monde, degrés) | ("move", vecteur monde en m) | ("scale", f)
POSES = {
    "arcanique": {
        "ouverte (vulnérable) + Cadran + Pendule": {
            "_petals": [("open", 38)],
            "plate_up_L": [("rot", (0, 1, 0), -55)], "plate_up_R": [("rot", (0, 1, 0), 55)],
            "plate_low_L": [("rot", (0, 1, 0), -40)], "plate_low_R": [("rot", (0, 1, 0), 40)],
            "chain_1": [("rot", (1, 0, 0), 28)],
            "ring": [("rot", (0, 0, 1), 35)],
        },
    },
    "crapaud": {
        "gueule fermée + canon rentré + gorge gonflée (Gorgée)": {
            "jaw": [("rot", (1, 0, 0), -30)],
            "canon": [("move", (0, 0.55, 0))],
            "throat": [("scale", 1.35)],
        },
        "Jet : gueule grande ouverte, tête levée": {
            "head": [("rot", (1, 0, 0), -12)],
            "jaw": [("rot", (1, 0, 0), 14)],
            "canon": [("move", (0, -0.15, 0))],
            "stack_1": [("rot", (1, 0, 0), 12)],
            "leg_F_L": [("rot", (1, 0, 0), 15)],
        },
    },
    "rouages": {
        "Griffes : pinces ouvertes, bras levé, presse abattue": {
            "claw_up_L": [("rot", (0, 1, 0), -30)], "claw_low_L": [("rot", (0, 1, 0), 30)],
            "claw_up_R": [("rot", (0, 1, 0), 30)], "claw_low_R": [("rot", (0, 1, 0), -30)],
            "shoulder_L": [("rot", (0, 1, 0), -35)],
            "fore_R": [("rot", (1, 0, 0), 35)],
            "press": [("move", (0, -0.25, -0.15))],
            "saw_L": [("rot", (0, 1, 0), 40)],
            "crane": [("rot", (1, 0, 0), -25)],
            "thigh_L": [("rot", (1, 0, 0), 25)], "shin_L": [("rot", (1, 0, 0), -35)],
        },
    },
}


def apply(arm, ops_by_bone):
    order = [b.name for b in arm.data.bones]   # parents avant enfants
    for name in order:
        ops = ops_by_bone.get(name, [])
        if name.startswith("petal_") and "_petals" in ops_by_bone:
            pb = arm.pose.bones[name]
            h, t = pb.head.copy(), pb.tail.copy()
            radial = V((t.x, t.y, 0)).normalized()
            ops = [("rot", tuple(V((0, 0, 1)).cross(radial)), ops_by_bone["_petals"][0][1])]
        if not ops:
            continue
        pb = arm.pose.bones[name]
        h = arm.matrix_world @ pb.head
        for op in ops:
            if op[0] == "rot":
                r = M.Rotation(math.radians(op[2]), 4, V(op[1]))
                pb.matrix = M.Translation(h) @ r @ M.Translation(-h) @ pb.matrix
            elif op[0] == "move":
                pb.matrix = M.Translation(V(op[1])) @ pb.matrix
            elif op[0] == "scale":
                pb.scale = pb.scale * op[1]
            bpy.context.view_layer.update()


def main():
    boss, src, out = sys.argv[-3], sys.argv[-2], sys.argv[-1]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=src)
    for o in bpy.data.objects:
        if o.type == "MESH" and o.name.startswith("Icosphere"):
            o.hide_render = True
    arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
    me = [o for o in bpy.data.objects if o.type == "MESH" and o.find_armature()][0]
    print(f"[{boss}] os : {len(arm.data.bones)}, groupes : {len(me.vertex_groups)}, dims {tuple(round(d, 2) for d in me.dimensions)}")
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 16
    sc.cycles.device = "CPU"
    sc.render.resolution_x = sc.render.resolution_y = 560
    w = bpy.data.worlds.new("w")
    sc.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[1].default_value = 1.2
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type = "ORTHO"
    hgt = max(me.dimensions)
    cam.data.ortho_scale = hgt * 1.3
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.5
    sc.collection.objects.link(sun)
    sun.rotation_euler = (0.7, 0.2, 0.6)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="POSE")
    poses = [("repos", {})] + list(POSES[boss].items())
    for pi, (label, ops) in enumerate(poses):
        for pb in arm.pose.bones:
            pb.matrix_basis = M()
        bpy.context.view_layer.update()
        apply(arm, ops)
        for vi, (ang, el) in enumerate([(0, 8), (60, 20)]):
            a, e = math.radians(ang), math.radians(el)
            # Avant du boss = +Y après import glTF (-Z glTF... l'import remet +Z glTF en -Y Blender)
            cam.location = (3 * hgt * math.sin(a) * math.cos(e), -3 * hgt * math.cos(a) * math.cos(e),
                            hgt * 0.5 + 3 * hgt * math.sin(e))
            d = V((0, 0, hgt * 0.5)) - cam.location
            cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
            sc.render.filepath = f"{out}/{boss}_pose{pi}_vue{vi}.png"
            bpy.ops.render.render(write_still=True)
        print(f"[{boss}] pose {pi} : {label}")


if __name__ == "__main__":
    main()
