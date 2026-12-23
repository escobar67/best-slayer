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
COLD, GOLD, RIFT = (0.62, 0.78, 0.81), (1.0, 0.79, 0.24), (0.64, 0.36, 1.0)
PRESETS = {
    "prp_autel_pacte": ((60, 0, 200), [(43, 0, 110, 2, 134, 3.5) + COLD, (-3, 104, 95, 2, 4, 100) + COLD,
                                       (-3, -104, 95, 2, 4, 100) + COLD, (0, 0, 205, 26, 26, 26) + COLD]),
    "prp_marchand_louche": ((110, 0, 190), [(74, 92, 205, 12, 12, 18) + GOLD, (74, -92, 205, 12, 12, 18) + GOLD,
                                            (-13, 4.5, 178, 3, 4, 2) + GOLD, (-13, -4.5, 178, 3, 4, 2) + GOLD]),
    "prp_coffre_faille": ((40, 0, 90), [(0, 0, 58.2, 64, 98, 2) + GOLD, (35, 0, 32, 2, 2, 6) + GOLD,
                                        (32.5, 27, 30, 1, 3, 14) + RIFT, (32.5, -27, 30, 1, 3, 14) + RIFT]),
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
        x, y, z, sx, sy, sz, r, gg, b = g
        bpy.ops.mesh.primitive_cube_add(location=ue_to_blender(x, y, z))
        ob = bpy.context.object
        ob.scale = (sy / 200.0, sx / 200.0, sz / 200.0)
        ob.data.materials.append(material("lueur", (r, gg, b), 0.5, 8.0))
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
