"""Lieux des écrans : l'étal du Marchand Louche, l'atelier du Banc d'épreuve, le buste de Vulcain 2.0. Bâtis avec les vrais
objets du jeu (unreal/tools/props) et rendus une fois : l'écran pose dessus ses textes et ses boutons.

  python3 unreal/tools/render_lieux.py [etal] [banc] [vulcain]      (demande le paquet bpy)

Écrit unreal/BestSlayer/Data/lieux/<nom>.jpg (2560 × 1080, le centre 1440 suffit en 4:3) et vulcain.png (fond transparent).
"""
import math
import random
import sys
from pathlib import Path

import bpy
from mathutils import Vector
from PIL import Image

REPO = Path(__file__).resolve().parents[2]
PROPS, PBR, OUT = REPO / "unreal/tools/props", REPO / "assets/textures/pbr", REPO / "unreal/BestSlayer/Data/lieux"
WARM, COLD = (1.0, 0.62, 0.30), (0.45, 0.62, 1.0)


def fresh(world, strength):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    w = bpy.data.worlds.new("nuit")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (*world, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = strength
    bpy.context.scene.world = w


def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def prop(name, at=(0, 0, 0), turn=0.0, size=1.0):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(PROPS / f"{name}.glb"))
    hold = link(bpy.data.objects.new(name, None))
    for obj in set(bpy.data.objects) - before:
        if obj.type == "MESH" and obj.name.startswith("Icosphere"):
            obj.hide_render = True
        if obj.parent is None and obj is not hold:
            obj.parent = hold
    hold.location, hold.rotation_euler, hold.scale = at, (0, 0, math.radians(turn)), (size,) * 3
    return hold


def area(at, aim, energy, size, color):
    data = bpy.data.lights.new("lampe", "AREA")
    data.energy, data.size, data.color = energy, size, color
    obj = link(bpy.data.objects.new("lampe", data))
    obj.location = at
    obj.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat("-Z", "Y").to_euler()


def flame(at, energy, color=WARM, radius=0.05):
    data = bpy.data.lights.new("flamme", "POINT")
    data.energy, data.shadow_soft_size, data.color = energy, radius, color
    link(bpy.data.objects.new("flamme", data)).location = at


def skin(name, folder=None, scale=1.0, tint=(1, 1, 1), metal=0.0, rough=0.7, glow=0.0, bump=0.4):
    """Matière : une planche CC0 du dépôt posée en trois axes, ou une couleur unie."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    tree = mat.node_tree
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    shader.inputs["Metallic"].default_value, shader.inputs["Roughness"].default_value = metal, rough
    shader.inputs["Base Color"].default_value = (*tint, 1)
    if glow > 0:
        shader.inputs["Emission Color"].default_value = (*tint, 1)
        shader.inputs["Emission Strength"].default_value = glow
    if folder:
        where = tree.nodes.new("ShaderNodeTexCoord")
        fit = tree.nodes.new("ShaderNodeMapping")
        fit.inputs["Scale"].default_value = (scale,) * 3
        tree.links.new(where.outputs["Object"], fit.inputs["Vector"])
        image = tree.nodes.new("ShaderNodeTexImage")
        image.image = bpy.data.images.load(str(folder / "albedo.jpg"), check_existing=True)
        image.projection, image.projection_blend = "BOX", 0.2
        tree.links.new(fit.outputs["Vector"], image.inputs["Vector"])
        mix = tree.nodes.new("ShaderNodeMix")
        mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
        mix.inputs["Factor"].default_value = 1.0
        tree.links.new(image.outputs["Color"], mix.inputs[6])
        mix.inputs[7].default_value = (*tint, 1)
        tree.links.new(mix.outputs[2], shader.inputs["Base Color"])
        rise = tree.nodes.new("ShaderNodeBump")
        rise.inputs["Strength"].default_value, rise.inputs["Distance"].default_value = bump, 0.02
        tree.links.new(image.outputs["Color"], rise.inputs["Height"])
        tree.links.new(rise.outputs["Normal"], shader.inputs["Normal"])
    return mat


def shaped(mat, soft=0.0):
    obj = bpy.context.object
    obj.data.materials.append(mat)
    if soft > 0:
        round_ = obj.modifiers.new("arrondi", "BEVEL")
        round_.width, round_.segments = soft, 3
    for face in obj.data.polygons:
        face.use_smooth = True
    if soft > 0:
        obj.modifiers.new("faces", "WEIGHTED_NORMAL")
    return obj


def block(mat, at, size, turn=(0, 0, 0), soft=0.01):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at, rotation=[math.radians(a) for a in turn])
    obj = bpy.context.object
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return shaped(mat, soft)


def tube(mat, at, radius, depth, turn=(0, 0, 0), top=None, sides=48, soft=0.008):
    bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=radius, radius2=radius if top is None else top, depth=depth, location=at, rotation=[math.radians(a) for a in turn])
    return shaped(mat, soft)


def ring(mat, at, radius, thick, turn=(0, 0, 0)):
    bpy.ops.mesh.primitive_torus_add(major_radius=radius, minor_radius=thick, major_segments=64, minor_segments=12, location=at, rotation=[math.radians(a) for a in turn])
    return shaped(mat)


def ball(mat, at, radius, squash=(1, 1, 1)):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=40, ring_count=24, radius=radius, location=at)
    bpy.context.object.scale = squash
    return shaped(mat)


def patch(mat, keep):
    """Un morceau de peau tendu sur le ventre de la chaudière."""
    bpy.ops.mesh.primitive_uv_sphere_add(segments=320, ring_count=200, radius=0.62, location=(0, 0, 0.18))
    obj = bpy.context.object
    obj.scale = (1.085, 0.835, 0.885)
    import bmesh
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    gone = [v for v in mesh.verts if not keep(v.co.x * 1.085, v.co.y * 0.835, v.co.z * 0.885)]
    bmesh.ops.delete(mesh, geom=gone, context="VERTS")
    mesh.to_mesh(obj.data)
    mesh.free()
    calm = obj.modifiers.new("bord", "SMOOTH")
    calm.factor, calm.iterations = 0.5, 14
    thick = obj.modifiers.new("épaisseur", "SOLIDIFY")
    thick.thickness = 0.022
    return shaped(mat)


def shot(name, eye, aim, lens, size, samples=96, focus=None, stop=2.0, clear=False, shift=(0, 0)):
    scene = bpy.context.scene
    data = bpy.data.cameras.new("vue")
    data.lens, data.shift_x, data.shift_y = lens, *shift
    if focus is not None:
        data.dof.use_dof, data.dof.focus_distance, data.dof.aperture_fstop = True, focus, stop
    cam = link(bpy.data.objects.new("vue", data))
    cam.location = eye
    cam.rotation_euler = (Vector(aim) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = samples, True
    scene.render.threads_mode, scene.render.threads = "FIXED", 3
    scene.render.film_transparent = clear
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA" if clear else "RGB"
    scene.view_settings.view_transform, scene.view_settings.look = "AgX", "AgX - Medium High Contrast"
    OUT.mkdir(parents=True, exist_ok=True)
    raw = OUT / f"{name}.png"
    scene.render.filepath = str(raw)
    bpy.ops.render.render(write_still=True)
    if clear:
        im = Image.open(raw).convert("RGBA")
        im.crop(im.getchannel("A").point(lambda a: 255 * (a > 12)).getbbox()).save(raw, optimize=True)
    else:
        Image.open(raw).convert("RGB").save(OUT / f"{name}.jpg", quality=88, optimize=True)
        raw.unlink()
    print("lieu", name)


QUICK = "--vite" in sys.argv


def wide(name, eye, aim, lens, **more):
    size = (1280, 540) if QUICK else (2560, 1080)
    shot(name, eye, aim, lens, size, samples=24 if QUICK else 64, **more)


def etal():
    """Le marchand de face, derrière son comptoir : le haut de l'écran est à lui, le bas aux cartes."""
    fresh((0.05, 0.07, 0.12), 0.35)
    prop("prp_marchand_louche")
    wall = skin("mur", PBR / "pierre_blocs_medievaux", 0.45, (0.25, 0.28, 0.36))
    block(wall, (0, 3.2, 2), (14, 0.2, 8), soft=0)
    flame((-0.95, -0.75, 2.05), 60)
    flame((1.0, -0.75, 2.05), 48)
    area((-0.5, -2.2, 1.9), (0, 0.2, 1.7), 105, 0.7, (1.0, 0.74, 0.48))
    area((-3.5, -2.5, 3.6), (0, 0, 1.2), 60, 2.0, COLD)
    area((3.0, 2.2, 3.4), (0, 0.2, 1.8), 120, 1.2, COLD)
    # Décalé vers le haut : le masque et le chapeau passent au-dessus des cartes posées sur le comptoir
    wide("etal", (0.02, -3.5, 1.80), (0.02, 0, 1.50), 33, shift=(0, -0.078))


def banc():
    """L'atelier d'épreuve : râtelier, enclume et établi flous derrière les plaques, une lanterne à gauche."""
    fresh((0.05, 0.07, 0.11), 0.4)
    floor = skin("sol", PBR / "sol_dalles_chateau", 0.4, (0.4, 0.42, 0.5))
    wall = skin("mur", PBR / "pierre_blocs_medievaux", 0.45, (0.45, 0.47, 0.55))
    block(floor, (0, 0, -0.1), (16, 10, 0.2), soft=0)
    block(wall, (0, 1.5, 2.5), (16, 0.2, 7), soft=0)
    prop("hub_ratelier", (1.6, 1.2, 0.35))
    prop("hub_etabli", (0.9, 0.3, 0), 4)
    prop("hub_enclume", (-2.15, -0.35, 0), -16, 1.25)
    prop("hub_armure", (-3.5, 0.7, 0), 22, 1.1)
    prop("hub_bouclier", (3.7, 1.3, 2.0), 0, 1.0)
    prop("hub_trempe", (3.35, 0.1, 0), 0, 1.0)
    prop("hub_lanterne", (-1.15, 0.2, 2.45), 20, 1.0)
    flame((-1.15, 0.2, 2.2), 95)
    flame((-2.05, -0.95, 1.75), 26, (1.0, 0.42, 0.14), 0.08)
    area((4.5, -2.5, 3.8), (1, 0.5, 1), 90, 2.4, COLD)
    wide("banc", (0.1, -4.4, 1.75), (0.1, 0.4, 1.30), 30)


def vulcain():
    """Vulcain 2.0, l'automate forgeron : une chaudière pour buste, une porte de foyer pour bouche, une loupe sur l'œil droit."""
    fresh((0.10, 0.13, 0.18), 0.7)
    iron = skin("fonte", PBR / "metal_plaques_rouille", 1.6, (0.50, 0.50, 0.55), 0.75, 0.5, bump=0.6)
    dark = skin("fer noir", None, 1, (0.035, 0.035, 0.04), 0.85, 0.45)
    copper = skin("cuivre", PBR / "cuivre_patine", 1.8, (1.0, 0.78, 0.62), 0.9, 0.38, bump=0.4)
    hide = skin("cuir", None, 1, (0.050, 0.021, 0.010), 0.0, 0.55)
    fire = skin("feu", None, 1, (1.0, 0.16, 0.008), 0, 1, 1.5)
    glass = skin("loupe", None, 1, (1.0, 0.30, 0.03), 0.1, 0.1, 1.2)
    rng = random.Random(20)
    # Buste : un ventre de chaudière cerclé
    ball(iron, (0, 0, 0.18), 0.62, (1.06, 0.80, 0.86))
    for z, r in ((0.09, 0.645), (0.40, 0.595)):
        obj = ring(copper, (0, 0, z), r, 0.022)
        obj.scale = (1.06, 0.80, 1)
    for k in range(18):
        a = math.tau * k / 18
        ball(copper, (0.655 * math.cos(a), 0.50 * math.sin(a), 0.225 + 0.004 * rng.uniform(-1, 1)), 0.021)
    # Tablier de cuir et sa bretelle, en travers comme celle d'un forgeron pressé
    patch(hide, lambda x, y, z: y < 0 and abs(x) < 0.37 - 0.25 * max(z + 0.05, 0) and z < 0.07 + 0.02 * math.sin(9 * x))
    patch(hide, lambda x, y, z: y < 0.1 and abs(x + 0.02 + 0.62 * (z - 0.02)) < 0.045 and z > 0.02)
    # Épaules inégales : la gauche a été remplacée
    ball(iron, (-0.74, 0, 0.44), 0.235, (1, 0.95, 0.9))
    ball(copper, (0.74, 0, 0.40), 0.205)
    ring(dark, (0.74, 0, 0.40), 0.21, 0.02, (0, 78, 0))
    tube(iron, (-0.93, -0.02, 0.10), 0.115, 0.5, (0, 14, 0))
    tube(dark, (0.90, -0.02, 0.10), 0.085, 0.5, (0, -12, 0))
    # Cou en soufflet
    for k in range(5):
        ring(hide, (0, -0.01, 0.70 + 0.036 * k), 0.185 - 0.006 * (k % 2) * 3, 0.026)
    # Tête : un petit foyer couché, sa porte pour bouche
    tube(iron, (0, -0.02, 1.13), 0.30, 0.46, (90, 0, 0), 0.285, soft=0.03)
    ring(copper, (0, -0.255, 1.13), 0.298, 0.022, (90, 0, 0))
    for k in range(12):
        a = math.tau * (k + 0.5) / 12
        ball(dark, (0.262 * math.cos(a), -0.262, 1.13 + 0.262 * math.sin(a)), 0.014)
    block(fire, (0, -0.258, 1.015), (0.27, 0.02, 0.115), soft=0.004)
    for k in range(6):
        block(dark, (-0.125 + 0.05 * k + 0.004 * rng.uniform(-1, 1), -0.275, 1.015), (0.014, 0.022, 0.135), (0, rng.uniform(-3, 3), 0), 0.004)
    block(dark, (0, -0.277, 1.083), (0.31, 0.024, 0.018), soft=0.005)
    block(dark, (0, -0.277, 0.947), (0.31, 0.024, 0.018), soft=0.005)
    # Yeux : une fente à gauche, une loupe d'horloger à droite
    ball(dark, (-0.115, -0.25, 1.205), 0.062, (1, 0.5, 1))
    ball(glass, (-0.115, -0.283, 1.20), 0.026)
    block(iron, (-0.12, -0.285, 1.262), (0.15, 0.05, 0.024), (0, 14, 0), 0.006)
    tube(copper, (0.118, -0.315, 1.21), 0.078, 0.15, (90, 0, 0), 0.066)
    tube(glass, (0.118, -0.392, 1.21), 0.052, 0.008, (90, 0, 0), soft=0)
    ring(dark, (0.118, -0.394, 1.21), 0.066, 0.011, (90, 0, 0))
    # Cheminée tordue, le chapeau de travers
    tube(dark, (0.10, 0.02, 1.52), 0.072, 0.30, (0, 9, 0))
    tube(copper, (0.128, 0.02, 1.70), 0.135, 0.075, (0, 17, 0), 0.03)
    # Marteau sur l'épaule
    tube(skin("manche", REPO / "unreal/BestSlayer/Data/hub_textures/bois", 2.0, (0.8, 0.65, 0.5)), (-0.80, -0.14, 0.86), 0.026, 1.0, (10, -20, 0))
    block(iron, (-0.965, -0.055, 1.33), (0.36, 0.17, 0.17), (10, -20, 0), 0.02)
    # La forge éclaire d'en bas à droite, la nuit dans le dos
    area((1.5, -1.5, 0.1), (0, 0, 0.8), 60, 0.8, WARM)
    area((-1.6, -1.7, 2.2), (0, 0, 0.8), 55, 1.2, (0.85, 0.90, 1.0))
    area((-1.2, 1.7, 1.8), (0, 0, 0.9), 90, 0.8, COLD)
    flame((0, -0.42, 1.0), 1.6, (1.0, 0.36, 0.08), 0.06)
    shot("vulcain", (0.75, -3.9, 1.05), (0, 0, 0.78), 70, (560, 620) if QUICK else (840, 930), 40 if QUICK else 80, clear=True)


if __name__ == "__main__":
    names = [a for a in sys.argv[1:] if not a.startswith("--")] or ["etal", "banc", "vulcain"]
    for one in names:
        {"etal": etal, "banc": banc, "vulcain": vulcain}[one]()
