"""Planches d'aperçu du corps des ennemis (R69, R70, R71), sans moteur : pose sur les vrais modèles des ennemis ce que
le code du jeu (BSEnemyBodyFx, via dump.cpp) leur fait faire. Rendu Cycles approché, pas une capture Unreal.

Usage : python3 unreal/tools/body-preview/render.py <body.json> <dossier_sortie>
(preview.sh enchaîne dump.cpp puis ce script.)

Repères : Godot (x droite, y haut, z arrière) → Blender (x, −z, y). L'ennemi regarde la caméra (le héros) ; le modèle
importé regarde +Y de Blender, d'où le demi-tour de base.
"""
import json
import math
import os
import sys

import bpy
from mathutils import Vector

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
GLB = {t: os.path.join(REPO, "assets/models/enemies/enm_%s_tripo_rig.glb" % t) for t in ("faucheur",)}
GLB.update({t: os.path.join(REPO, "unreal/tools/props/enm_%s_tripo_rig.glb" % t) for t in ("tank", "tireur", "petard")})   # refaits : blender/enemy_trio.py
FPS = 24.0


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.03, 0.032, 0.04, 1)
    scene.world = world
    key = bpy.data.objects.new("cle", bpy.data.lights.new("cle", "SUN"))
    key.data.energy = 2.2
    key.data.color = (1.0, 0.86, 0.7)
    key.rotation_euler = (math.radians(50), 0, math.radians(-30))
    scene.collection.objects.link(key)
    rim = bpy.data.objects.new("contre", bpy.data.lights.new("contre", "SUN"))
    rim.data.energy = 1.6
    rim.data.color = (0.62, 0.74, 1.0)
    rim.rotation_euler = (math.radians(65), 0, math.radians(165))
    scene.collection.objects.link(rim)
    bpy.ops.mesh.primitive_plane_add(size=80, location=(0, 0, 0))
    floor = bpy.context.object
    mat = bpy.data.materials.new("sol")
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (0.05, 0.05, 0.055, 1)
    bsdf.inputs["Roughness"].default_value = 0.9
    floor.data.materials.append(mat)
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 40
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = 0.4
    return scene


def mark(x, color=(0.85, 0.65, 0.25)):
    """Repère au sol : où se tenait l'ennemi (pour lire le recul et la glissade)."""
    bpy.ops.mesh.primitive_cylinder_add(radius=0.06, depth=0.01, location=(x, 0, 0.005), vertices=16)
    m = bpy.data.materials.new("repere")
    m.use_nodes = True
    m.node_tree.nodes["Principled BSDF"].inputs["Emission Color"].default_value = (*color, 1)
    m.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 2.0
    bpy.context.object.data.materials.append(m)


def instance(kind, x, action, t, tint=None, rough=0.0, scale=(1, 1, 1)):
    """Un ennemi : parent « corps » (lacet, glissade) > « modèle » (bascule, recul) > armature du GLB."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=GLB[kind])
    new = [o for o in bpy.data.objects if o not in before]
    for o in new:
        if o.type == "MESH" and o.name.startswith("Icosphere"):
            o.hide_render = True
    corpse = bpy.data.objects.new("corps", None)
    model = bpy.data.objects.new("modele", None)
    bpy.context.scene.collection.objects.link(corpse)
    bpy.context.scene.collection.objects.link(model)
    glb = bpy.data.objects.new("glb", None)
    bpy.context.scene.collection.objects.link(glb)
    model.parent = corpse
    glb.parent = model
    corpse.location = (x, 0, 0)
    corpse.rotation_euler = (0, 0, math.pi)
    # Le GLB regarde −Y de Blender (+Z de Godot) : demi-tour pour qu'il regarde −Z de Godot, l'avant du jeu
    glb.rotation_euler = (0, 0, math.pi)
    for o in new:
        if o.parent is None:
            o.parent = glb
    # Godot (large, haut, large) → Blender (x, y larges ; z haut)
    model.scale = (scale[0], scale[2], scale[1])
    arm = next((o for o in new if o.type == "ARMATURE"), None)
    if arm and action in bpy.data.actions:
        arm.animation_data_create()
        act = bpy.data.actions[action]
        arm.animation_data.action = act
        if hasattr(arm.animation_data, "action_slot") and getattr(act, "slots", None):
            arm.animation_data.action_slot = act.slots[0]   # actions à emplacements (Blender 4.4 et plus)
        frame = act.frame_range[0] + min(t * FPS, act.frame_range[1] - act.frame_range[0])
        arm["bs_frame"] = frame
    if tint is not None or rough:
        for o in new:
            for slot in getattr(o, "material_slots", []):
                if slot.material and slot.material.use_nodes:
                    paint(slot.material, tint or (1, 1, 1), rough)
    return corpse, model, arm


def paint(mat, tint, rough):
    """Teinte × couleur de base, rugosité + écart (comme le paramètre Tint et RoughnessAdd du maître Unreal)."""
    tree = mat.node_tree
    bsdf = next((n for n in tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if not bsdf:
        return
    base = bsdf.inputs["Base Color"]
    mul = tree.nodes.new("ShaderNodeMix")
    mul.data_type = "RGBA"
    mul.blend_type = "MULTIPLY"
    mul.inputs["Factor"].default_value = 1.0
    if base.is_linked:
        tree.links.new(base.links[0].from_socket, mul.inputs[6])
    else:
        mul.inputs[6].default_value = base.default_value
    mul.inputs[7].default_value = (*tint, 1)
    tree.links.new(mul.outputs[2], base)
    r = bsdf.inputs["Roughness"]
    add = tree.nodes.new("ShaderNodeMath")
    add.operation = "ADD"
    add.use_clamp = True
    if r.is_linked:
        tree.links.new(r.links[0].from_socket, add.inputs[0])
    else:
        add.inputs[0].default_value = r.default_value
    add.inputs[1].default_value = rough
    tree.links.new(add.outputs[0], r)


def shoot(scene, path, xs, height, w=1900, h=520):
    """Caméra du jeu : derrière le héros, un peu au-dessus, regard légèrement plongeant (orthographique pour la rangée)."""
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    cx = (min(xs) + max(xs)) / 2
    target = Vector((cx, 0, height * 0.5))
    eye = target + Vector((0, -12, 4.6))
    cam.location = eye
    cam.rotation_euler = (target - eye).to_track_quat("-Z", "Y").to_euler()
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = max(max(xs) - min(xs) + 4.0, (height + 1.2) * w / h)
    scene.render.resolution_x, scene.render.resolution_y = w, h
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    print("IMAGE", path)


def bake_pose(arm):
    if arm is None or "bs_frame" not in arm:
        return
    f = arm["bs_frame"]
    bpy.context.scene.frame_set(int(math.floor(f)), subframe=f - math.floor(f))
    mats = {pb.name: pb.matrix_basis.copy() for pb in arm.pose.bones}
    arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.matrix_basis = mats[pb.name]
    del arm["bs_frame"]


def main():
    data = json.load(open(sys.argv[1], encoding="utf-8"))
    out = sys.argv[2]
    os.makedirs(out, exist_ok=True)
    # R71 : une vague de six par type, deux de chaque variante
    for kind, looks in data["looks"].items():
        scene = reset()
        xs = []
        for i, lk in enumerate(looks):
            x = (i - 2.5) * 2.4
            xs.append(x)
            _, _, arm = instance(kind, x, "idle", 0.3 * i, lk["tint"], lk["rough"], lk["scale"])
            bake_pose(arm)
        shoot(scene, os.path.join(out, "variantes_%s.png" % kind), xs, 2.2)
    # R70 : coup léger, coup lourd, coup de côté ; cinq instants
    for n, hit in enumerate(data["hits"]):
        scene = reset()
        xs = []
        for i, fr in enumerate(hit["frames"]):
            x = (i - 2) * 2.6
            xs.append(x)
            mark(x)
            _, model, arm = instance("faucheur", x, "hit", fr["t"])
            bake_pose(arm)
            lx, ly = fr["lean"]
            ox, oy, oz = fr["off"]
            model.rotation_euler = (lx, -ly, 0)
            model.location = (ox, -oz, oy)
        shoot(scene, os.path.join(out, "coup_%d.png" % n), xs, 2.2)
    # R69 : quatre morts, cinq instants
    for death in data["deaths"]:
        scene = reset()
        xs = []
        for i, fr in enumerate(death["frames"]):
            x = (i - 2) * 4.4
            xs.append(x)
            mark(x)
            corpse, model, arm = instance("faucheur", x, "death", fr["clip"])
            bake_pose(arm)
            sx, sz = fr["slide"]
            corpse.location = (x + sx, -sz, fr["lift"])
            corpse.rotation_euler = (0, 0, math.pi + fr["yaw"])
            model.rotation_euler = (death["tip"] * fr["tipk"], 0, 0)
            kx, kz = fr["shake"]
            model.location = (kx, -kz, 0)
        shoot(scene, os.path.join(out, "mort_%s.png" % death["style"]), xs, 2.2)




def sheet(out):
    """Une planche par sujet : rangées titrées (PIL)."""
    from PIL import Image, ImageDraw, ImageFont
    try:
        font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 30)
    except OSError:
        font = ImageFont.load_default()
    groups = {
        "R71_variantes": [("variantes_%s.png" % k, "%s : six ennemis de la même vague (deux par variante)" % k.capitalize())
                           for k in ("faucheur", "tank", "tireur", "petard")],
        "R70_coup": [("coup_0.png", "Coup léger de face : 0 / 0,04 / 0,10 / 0,18 / 0,30 s (bascule 0,2 rad, recul 8 cm)"),
                     ("coup_1.png", "Coup lourd de face : bascule 0,42 rad, recul 15 cm, retour avec rebond"),
                     ("coup_2.png", "Coup lourd de côté : bascule et recul vers la droite")],
        "R69_morts": [("mort_%s.png" % k, t) for k, t in (
            ("chute", "Chute en arrière (coup normal, 40 %) : 0 / 0,12 / 0,3 / 0,6 / 1,2 s"),
            ("avant", "Chute en avant (coup normal, 30 %)"),
            ("projete", "Projeté (coup lourd, 70 %) : soulevé, jeté loin en tournant"),
            ("agonie", "Agonie (coup normal, 30 %) : tressaute au ralenti, puis lâche"))],
    }
    for name, rows in groups.items():
        imgs = [(Image.open(os.path.join(out, f)), t) for f, t in rows if os.path.exists(os.path.join(out, f))]
        if not imgs:
            continue
        w = max(i.width for i, _ in imgs)
        h = sum(i.height + 50 for i, _ in imgs)
        board = Image.new("RGB", (w, h), (14, 15, 19))
        d = ImageDraw.Draw(board)
        y = 0
        for img, title in imgs:
            d.text((20, y + 10), title, fill=(225, 220, 210), font=font)
            board.paste(img, (0, y + 50))
            y += img.height + 50
        board.save(os.path.join(out, name + ".png"))
        print("PLANCHE", os.path.join(out, name + ".png"))


if __name__ == "__main__":
    main()
    sheet(sys.argv[2])
