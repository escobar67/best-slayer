"""Images de relecture d'un accessoire GLB : vue de près (3/4) et vue de jeu à 15 m (caméra d'épaule).

Lumière proche de la Fonderie : ciel très sombre, clé chaude basse, contre-jour froid ; sol de pierre mat ; une
silhouette de héros (1,8 m) à côté du modèle pour l'échelle. Les parties lumineuses posées par le jeu (`--glow`) sont
ajoutées en émissif pour juger le modèle avec elles.

Usage : python3 unreal/tools/blender/render_prop.py <modele.glb> <dossier_sortie> [--light x,y,z] [--glow x,y,z,sx,sy,sz,r,g,b ...]
Repères de --glow : centimètres Unreal du repère (X avant, Y droite, Z haut), comme BSMatchMarker::Put.
"""
import math
import os
import sys

import bpy
from mathutils import Vector


# Parties lumineuses et lumière posées par BSMatchMarker quand le modèle est là (mêmes valeurs que le C++) :
# couleur acier froid de l'autel, or des récompenses. Servent quand la ligne de commande n'en donne pas.
COLD, GOLD, RIFT = (0.34, 0.56, 0.62), (1.0, 0.79, 0.24), (0.37, 0.105, 1.0)   # sRGB du jeu en linéaire
# entrée : (x, y, z, sx, sy, sz, r, g, b[, forme, roulis°, force, tangage°]) comme BSMatchMarker::Put
# forme : 0 cube, 1 disque face à l'avant, 2 disque à plat
PRESETS = {
    "prp_autel_pacte": ((60, 0, 200), [(43, 0, 110, 2, 134, 3.5) + COLD, (0, 0, 224, 42, 42, 6) + COLD + (2, 0, 0.7)]),
    "prp_marchand_louche": ((80, 5, 200), [(74, 92, 205, 12, 12, 18) + GOLD + (0, 0, 0.7),
                                            (74, -92, 205, 12, 12, 18) + GOLD + (0, 0, 0.7),
                                            (7.4, 9.5, 178, 1.5, 2.5, 1.2) + GOLD + (0, 0, 0.5),
                                            (7.4, 0.5, 178, 1.5, 2.5, 1.2) + GOLD + (0, 0, 0.5)]),
    "prp_coffre_faille": ((40, 0, 90), [(0, 0, 58.2, 64, 98, 2.4) + RIFT + (0, 0, 1.3), (35, 0, 32, 2, 2, 6) + GOLD,
        (31.6, 40, 52, 1, 2.4, 10) + RIFT + (0, 20, 1, 0),
        (31.6, 38, 43.5, 1, 1.4, 9) + RIFT + (0, -30, 0.6, 0),
        (31.6, 40.5, 36, 1, 0.8, 7) + RIFT + (0, 10, 0.3, 0),
        (31.6, 35, 46, 1, 0.8, 6) + RIFT + (0, -60, 0.4, 0),
        (31.6, -41, 53, 1, 2.2, 8) + RIFT + (0, -15, 1, 0),
        (31.6, -43, 46, 1, 1.4, 8) + RIFT + (0, 25, 0.7, 0),
        (31.6, -41.5, 39, 1, 1, 8) + RIFT + (0, -20, 0.4, 0),
        (31.6, -42.5, 32.5, 1, 0.6, 5) + RIFT + (0, 30, 0.2, 0),
        (18, 48.8, 52, 2.4, 1, 10) + RIFT + (0, 0, 1, 20),
        (16, 48.8, 44, 1.2, 1, 8) + RIFT + (0, 0, 0.5, -35),
        (-12, -48.8, 53, 2.2, 1, 8) + RIFT + (0, 0, 0.9, -18),
        (-10.5, -48.8, 46, 1.4, 1, 8) + RIFT + (0, 0, 0.6, 22),
        (-12, -48.8, 39, 0.8, 1, 7) + RIFT + (0, 0, 0.3, -12)]),
}


def ue_to_blender(x, y, z):
    """Repère Unreal (cm, X avant) → Blender (m, avant -Y). Le côté Y Unreal correspond à -X Blender."""
    return Vector((-y / 100.0, -x / 100.0, z / 100.0))


def material(name, color, rough=0.9, emit=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = color + (1,)
    p.inputs["Roughness"].default_value = rough
    if emit > 0:
        p.inputs["Emission Color"].default_value = color + (1,)
        p.inputs["Emission Strength"].default_value = emit
    return m


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    glb, out = args[0], args[1]
    glows = []
    marker_light = None
    if "--light" in args:   # lumière du repère (BSMatchMarker > Light, sans ombre), cm Unreal
        marker_light = [float(v) for v in args[args.index("--light") + 1].split(",")]
    if "--glow" in args:
        for g in args[args.index("--glow") + 1:]:
            if g.startswith("--"):
                break
            glows.append([float(v) for v in g.split(",")])
    preset = PRESETS.get(os.path.splitext(os.path.basename(glb))[0])
    if preset and marker_light is None and not glows:
        marker_light, glows = list(preset[0]), [list(g) for g in preset[1]]
    os.makedirs(out, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=glb)
    meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    lo = Vector((min(min((o.matrix_world @ Vector(c)).x for c in o.bound_box) for o in meshes),
                 min(min((o.matrix_world @ Vector(c)).y for c in o.bound_box) for o in meshes), 0))
    hi = Vector((max(max((o.matrix_world @ Vector(c)).x for c in o.bound_box) for o in meshes),
                 max(max((o.matrix_world @ Vector(c)).y for c in o.bound_box) for o in meshes),
                 max(max((o.matrix_world @ Vector(c)).z for c in o.bound_box) for o in meshes)))
    size = hi - lo
    scene = bpy.context.scene
    # sol de pierre sombre et mat
    bpy.ops.mesh.primitive_plane_add(size=80)
    bpy.context.object.data.materials.append(material("sol", (0.02, 0.021, 0.024), 0.85))
    # héros pour l'échelle, à 1 m à droite et devant le modèle
    bpy.ops.mesh.primitive_cylinder_add(radius=0.28, depth=1.8, location=(hi.x + 1.0, lo.y - 1.0, 0.9))
    bpy.context.object.data.materials.append(material("heros", (0.09, 0.09, 0.10), 0.6))
    for g in glows:
        x, y, z, sx, sy, sz, r, gg, b = g[:9]
        roll = g[10] if len(g) > 10 else 0.0
        force = g[11] if len(g) > 11 else 1.0
        pitch = g[12] if len(g) > 12 else 0.0
        if len(g) > 9 and g[9] == 2:   # disque à plat (Cylinder sans rotation)
            bpy.ops.mesh.primitive_cylinder_add(radius=sx / 200.0, depth=sz / 100.0, location=ue_to_blender(x, y, z),
                                                vertices=24)
        elif len(g) > 9 and g[9] == 1:   # disque face à l'avant (Cylinder tourné de 90° en tangage, comme le jeu)
            bpy.ops.mesh.primitive_cylinder_add(radius=sy / 200.0, depth=sx / 100.0, location=ue_to_blender(x, y, z),
                                                rotation=(math.radians(90), 0, 0), vertices=24)
        else:
            bpy.ops.mesh.primitive_cube_add(location=ue_to_blender(x, y, z))
            bpy.context.object.scale = (sy / 200.0, sx / 200.0, sz / 200.0)
            # roulis Unreal : autour de l'avant (-Y Blender) ; tangage : autour du côté (X Blender)
            bpy.context.object.rotation_euler = (math.radians(pitch), math.radians(-roll), 0)
        # émission modérée : la teinte de la lueur reste lisible au lieu de saturer en blanc
        bpy.context.object.data.materials.append(material("lueur", (r, gg, b), 0.5, 1.1 * force))
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.012, 0.013, 0.018, 1)
    scene.world = world
    key = bpy.data.objects.new("cle", bpy.data.lights.new("cle", "SUN"))
    key.data.energy = 1.4
    key.data.color = (1.0, 0.82, 0.64)
    key.rotation_euler = (math.radians(58), 0, math.radians(-35))
    scene.collection.objects.link(key)
    rim = bpy.data.objects.new("contre", bpy.data.lights.new("contre", "SUN"))
    rim.data.energy = 1.1
    rim.data.color = (0.62, 0.74, 1.0)
    rim.rotation_euler = (math.radians(70), 0, math.radians(160))
    scene.collection.objects.link(rim)
    if marker_light:
        pt = bpy.data.objects.new("repere", bpy.data.lights.new("repere", "POINT"))
        pt.data.energy = 120.0
        pt.data.color = (1.0, 0.86, 0.62)
        pt.data.use_shadow = False
        pt.location = ue_to_blender(*marker_light)
        scene.collection.objects.link(pt)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = 0.6
    name = os.path.splitext(os.path.basename(glb))[0]
    center = Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, size.z * 0.45))
    shots = {
        # près : 3/4 face, à hauteur d'homme
        "pres": (center + Vector((0.55, -1.0, 0.25)).normalized() * max(size.x, size.z) * 1.9, center, 50, 1100, 1100),
        # jeu : œil de la caméra d'épaule (≈ 2,3 m), 15 m devant le modèle, champ de 75°
        "15m": (Vector((1.1, -15.0, 2.3)), Vector((0, 0, 1.0)), 23.5, 1600, 900),
        # profil : silhouette de côté
        "profil": (center + Vector((1.0, -0.15, 0.12)).normalized() * max(size.y, size.z) * 2.4, center, 50, 900, 900),
    }
    for shot, (eye, target, lens, w, h) in shots.items():
        cam.location = eye
        cam.rotation_euler = (target - eye).to_track_quat("-Z", "Y").to_euler()
        cam.data.lens = lens
        scene.render.resolution_x, scene.render.resolution_y = w, h
        scene.render.filepath = os.path.join(out, "%s_%s.png" % (name, shot))
        bpy.ops.render.render(write_still=True)
        print("IMAGE", scene.render.filepath)


if __name__ == "__main__":
    main()
