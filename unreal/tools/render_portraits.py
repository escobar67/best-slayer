"""Portraits des ennemis et des boss pour les écrans (chargement, fin de partie) : leur modèle du jeu, dans une pose
d'attaque, éclairé comme une scène de nuit (clé chaude de côté, contre-jour froid), fond transparent.

  python3 unreal/tools/render_portraits.py [identifiant …]      (demande le paquet bpy)

Écrit unreal/BestSlayer/Data/portraits/<id>.png. Le Soigneur et le Volant sont bâtis par le jeu Godot : leur GLB sort de
export_enemy_shapes_glb.gd, dans le dossier BS_ENEMY_GLB (par défaut ~/.cache/best-slayer).
"""
import math
import os
import sys
from pathlib import Path

import bpy
from mathutils import Vector
from PIL import Image

REPO = Path(__file__).resolve().parents[2]
BUILT = Path(os.environ.get("BS_ENEMY_GLB", Path.home() / ".cache/best-slayer"))
OUT = REPO / "unreal/BestSlayer/Data/portraits"
FOES, BOSSES, OWN = REPO / "assets/models/enemies", REPO / "assets/models/bosses", REPO / "unreal/tools/props"
SIZE = (640, 760)
# identifiant : (modèle, clip, part du clip, angle autour de lui en degrés, saturation de presentation)
SHOTS = {
    "faucheur": (FOES / "enm_faucheur_tripo_rig.glb", "attack_windup", 0.45, -24, 0.55),
    "tireur": (FOES / "enm_tireur_tripo_rig.glb", "attack_windup", 1.0, 38, 0.65),
    "tank": (FOES / "enm_tank_tripo_rig.glb", "idle", 0.3, 12, 0.6),
    "petard": (FOES / "enm_petard_tripo_rig.glb", "attack_windup", 0.6, 28, 0.7),
    "fissureur": (FOES / "enm_fissureur_tripo_rig.glb", "attack_windup", 0.8, 30, 0.8),
    "soigneur": (BUILT / "enm_soigneur_jeu.glb", "attack_windup", 1.0, 30, 0.7),
    "volant": (BUILT / "enm_volant_jeu.glb", "attack_windup", 0.7, 34, 0.7),
    "arpenteur": (OWN / "enm_arpenteur.glb", "attack_windup", 1.0, 34, 0.7),
    "bourdon": (OWN / "enm_bourdon.glb", "attack_windup", 1.0, 30, 0.7),
    "glaneur": (OWN / "enm_glaneur.glb", "attack_windup", 1.0, 40, 0.7),
    "contremaitre": (BOSSES / "bos_contremaitre_robot.glb", "windup_hook", 1.0, 32, 0.8),
    "mere_crachat": (BOSSES / "bos_mere_crachat_tripo.glb", "idle", 0.4, 32, 0.8),
    "grand_recycleur": (BOSSES / "bos_grand_recycleur_tripo.glb", "windup_claws", 1.0, 28, 0.8),
    "astrarique": (BOSSES / "bos_astrarique_tripo.glb", "windup_dial", 1.0, 28, 0.85),
}


# Le casque du tank est enfoncé entre ses épaules : vu d'en bas il paraît sans tête, l'objectif passe au-dessus
RISE = {"tank": 0.36}
# Sa tôle claire vire à l'orange sous la clé des autres
KEY = {"tank": (0.86, 0.90, 1.0)}


def lamp(at, aim, energy, size, color):
    data = bpy.data.lights.new("lampe", "AREA")
    data.energy, data.size, data.color = energy, size, color
    obj = bpy.data.objects.new("lampe", data)
    obj.location = at
    obj.rotation_euler = (aim - at).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(obj)


def pose(name, share):
    """Joue `name` sur l'armature et rend l'image choisie du clip."""
    clips = [a for a in bpy.data.actions if a.name.split(".")[0] == name]
    if not clips:
        raise SystemExit(f"clip {name} absent : {[a.name for a in bpy.data.actions]}")
    for rig in (o for o in bpy.data.objects if o.animation_data):
        for track in rig.animation_data.nla_tracks:
            track.mute = True
        if rig.type == "ARMATURE":
            rig.animation_data.action = clips[0]
            if hasattr(rig.animation_data, "action_slot") and clips[0].slots:
                rig.animation_data.action_slot = clips[0].slots[0]
    first, last = clips[0].frame_range
    bpy.context.scene.frame_set(int(first + (last - first) * share))


def points():
    deps = bpy.context.evaluated_depsgraph_get()
    out = []
    for obj in bpy.data.objects:
        if obj.type != "MESH" or obj.hide_render:
            continue
        ready = obj.evaluated_get(deps)
        mesh = ready.to_mesh()
        step = max(len(mesh.vertices) // 4000, 1)
        out += [ready.matrix_world @ v.co for v in list(mesh.vertices)[::step]]
        ready.to_mesh_clear()
    return out


def shoot(name):
    glb, clip, share, angle, saturation = SHOTS[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(glb))
    for obj in bpy.data.objects:  # l'importeur ajoute une boule pour dessiner les os
        if obj.type == "MESH" and obj.name.startswith("Icosphere"):
            obj.hide_render = True
    pose(clip, share)
    for mat in bpy.data.materials:
        if not mat.use_nodes:
            continue
        shader = next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
        base = shader.inputs["Base Color"] if shader else None
        if base is not None and base.is_linked:
            source = base.links[0].from_socket
            tint = mat.node_tree.nodes.new("ShaderNodeHueSaturation")
            tint.inputs["Saturation"].default_value = saturation
            mat.node_tree.links.new(source, tint.inputs["Color"])
            mat.node_tree.links.new(tint.outputs["Color"], base)

    cloud = points()
    low = Vector([min(p[i] for p in cloud) for i in range(3)])
    high = Vector([max(p[i] for p in cloud) for i in range(3)])
    mid, tall = (low + high) / 2, max(high.z - low.z, 0.5)
    turn = math.radians(angle)
    # Avant du modèle : -Y ; l'objectif est un peu sous le regard, l'ennemi domine
    way = Vector((math.sin(turn), -math.cos(turn), RISE.get(name, -0.05))).normalized()
    side = way.cross(Vector((0, 0, 1))).normalized()

    scene = bpy.context.scene
    lens = bpy.data.cameras.new("vue")
    lens.lens = 70
    eye = bpy.data.objects.new("vue", lens)
    scene.collection.objects.link(eye)
    scene.camera = eye
    scene.render.resolution_x, scene.render.resolution_y = SIZE
    # Recule jusqu'à ce que toute la silhouette tienne dans le cadre, marge de 4 %
    far = tall * 1.2
    eye.rotation_euler = (-way).to_track_quat("-Z", "Y").to_euler()
    from bpy_extras.object_utils import world_to_camera_view as seen
    centre = mid.copy()
    for _ in range(80):
        eye.location = centre + way * far
        bpy.context.view_layer.update()
        spots = [seen(scene, eye, p) for p in cloud]
        xs, ys = [s.x for s in spots], [s.y for s in spots]
        if max(xs) - min(xs) <= 0.92 and max(ys) - min(ys) <= 0.92:
            break
        far *= 1.04
    lens.shift_x = ((max(xs) + min(xs)) / 2 - 0.5) * SIZE[0] / max(SIZE)
    lens.shift_y = ((max(ys) + min(ys)) / 2 - 0.5) * SIZE[1] / max(SIZE)

    k = tall * tall * (1.8 if name in ("faucheur", "fissureur") else 1.0)  # très sombres : il leur faut plus de lumière
    lamp(mid + way * tall * 1.2 - side * tall * 1.3 + Vector((0, 0, tall * 0.9)), mid, 95 * k, tall * 0.9, KEY.get(name, (1.0, 0.80, 0.62)))
    lamp(mid - way * tall * 1.3 + side * tall * 1.1 + Vector((0, 0, tall * 0.8)), mid, 150 * k, tall * 0.7, (0.62, 0.78, 1.0))
    lamp(mid - way * tall * 1.1 - side * tall * 1.2 + Vector((0, 0, tall * 0.3)), mid, 60 * k, tall * 0.6, (0.62, 0.78, 1.0))
    world = bpy.data.worlds.new("nuit")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.10, 0.13, 0.17, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 1.0
    scene.world = world
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 40
    scene.cycles.use_denoising = True
    scene.render.threads_mode, scene.render.threads = "FIXED", 2
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    OUT.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(OUT / f"{name}.png")
    bpy.ops.render.render(write_still=True)
    trim(OUT / f"{name}.png")
    print("portrait", name)


def trim(path):
    """Coupe au ras de la silhouette (l'écran pose les pieds sur sa ligne)."""
    im = Image.open(path).convert("RGBA")
    im.crop(im.getchannel("A").point(lambda a: 255 * (a > 12)).getbbox()).save(path, optimize=True)


if __name__ == "__main__":
    for one in sys.argv[1:] or SHOTS:
        shoot(one)
