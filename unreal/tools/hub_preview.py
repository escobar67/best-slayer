"""Aperçu du hub sans Unreal : géométrie des tests cloud, matières de Data/hub_materials.json, rendu Blender (Cycles).

  BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh menus
  python hub_preview.py <dossier>/hub_scene.txt <sortie.png> [vue] [heros.glb]      (Python avec bpy : pip install bpy)

Vues : depart, etabli, vestiaire, mannequin, records. L'éclairage approche celui du jeu ; les matières (texture, taille
du motif, teinte, rugosité, métal) sont exactement les réglages donnés à M_ArenaPBR.
"""
import json
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
NAMES = ["Floor", "Pale", "Mid", "Dark", "Cloth", "Iron", "Bronze", "Wood", "Straw", "Slate", "Flame", "Cold", "Far", "Core"]
HUB = {"Cloth": "MI_Hub_Drap", "Bronze": "MI_Hub_Bronze", "Wood": "MI_Hub_Bois", "Straw": "MI_Hub_Paille", "Slate": "MI_Hub_Ardoise"}
PBR = "assets/textures/pbr/"
# Matières de la Fonderie, telles que build_fonderie.py les règle (valeurs lues dans arena_fonderie.json, arrondies)
SHARED = {
    "Floor": {"dossier": PBR + "sol_dalles_chateau", "moyenne": 0.25, "motif_m": 3.0, "desaturation": 0.85, "teinte": "#464c56", "relief": 1.0, "rugosite": [0.7, 0.95], "metal": 0.0, "ao": 1.0},
    "Pale": {"dossier": PBR + "mur_grand_appareil", "moyenne": 0.3, "motif_m": 3.0, "desaturation": 0.85, "teinte": "#6d7078", "relief": 1.0, "rugosite": [0.7, 0.98], "metal": 0.0, "ao": 1.0},
    "Dark": {"dossier": PBR + "mur_chateau", "moyenne": 0.25, "motif_m": 3.0, "desaturation": 0.85, "teinte": "#3a3e46", "relief": 1.0, "rugosite": [0.8, 0.95], "metal": 0.0, "ao": 1.0},
    "Iron": {"dossier": PBR + "porte_fer_forge", "moyenne": 0.2, "motif_m": 1.5, "desaturation": 0.7, "teinte": "#3a3d42", "relief": 1.0, "rugosite": [0.4, 0.75], "metal": 0.9, "ao": 0.0},
}
SHARED["Mid"] = SHARED["Pale"]
# caméra (x, y, z de Godot), cible
VIEWS = {
    "depart": ((0.6, 2.35, 10.2), (0.0, 1.5, -8.0)),
    "etabli": ((7.4, 2.2, -1.6), (11.6, 1.0, -7.2)),
    "vestiaire": ((-6.6, 2.1, 5.2), (-12.2, 1.2, 2.6)),
    "mannequin": ((-5.6, 1.9, -1.8), (-9.6, 1.1, -5.6)),
    "records": ((7.0, 2.1, 5.4), (11.8, 1.3, 2.6)),
}


def to_blender(p):
    return Vector((p[0], -p[2], p[1]))


def linear(h):
    h = h.lstrip("#")
    c = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    return tuple(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in c)


def material(name, spec):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    n, link = mat.node_tree.nodes, mat.node_tree.links.new
    bsdf = n["Principled BSDF"]
    if spec is None:
        color = {"Flame": (1.0, 0.2, 0.015), "Core": (1.0, 0.5, 0.12), "Cold": (0.21, 0.62, 0.71), "Far": linear("#2c3646")}[name]
        bsdf.inputs["Base Color"].default_value = (*color, 1)
        if name != "Far":
            bsdf.inputs["Emission Color"].default_value = (*color, 1)
            bsdf.inputs["Emission Strength"].default_value = {"Flame": 1.1, "Core": 2.6}.get(name, 1.4)
        if name == "Flame":  # M_Orb est additive : le cœur se lit au travers
            bsdf.inputs["Alpha"].default_value = 0.55
        return mat
    folder = os.path.join(REPO, spec["dossier"])
    uv = n.new("ShaderNodeUVMap")
    scale = n.new("ShaderNodeMapping")
    scale.inputs["Scale"].default_value = (1 / spec["motif_m"],) * 3
    link(uv.outputs[0], scale.inputs[0])

    def image(kind, data):
        t = n.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(os.path.join(folder, kind + ".jpg"))
        if data:
            t.image.colorspace_settings.name = "Non-Color"
        link(scale.outputs[0], t.inputs[0])
        return t.outputs[0]

    grey = n.new("ShaderNodeVectorMath")
    grey.operation = "DOT_PRODUCT"
    albedo = image("albedo", False)
    link(albedo, grey.inputs[0])
    grey.inputs[1].default_value = (0.3, 0.59, 0.11)
    mix = n.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.inputs[0].default_value = spec["desaturation"]
    link(albedo, mix.inputs[6])
    link(grey.outputs["Value"], mix.inputs[7])
    tint = n.new("ShaderNodeVectorMath")
    tint.operation = "MULTIPLY"
    link(mix.outputs[2], tint.inputs[0])
    k = 1 / spec["moyenne"]
    tint.inputs[1].default_value = tuple(c * k for c in linear(spec["teinte"]))
    out = tint.outputs[0]
    if spec["ao"] > 0:
        shade = n.new("ShaderNodeVectorMath")
        shade.operation = "MULTIPLY"
        link(out, shade.inputs[0])
        link(image("ao", True), shade.inputs[1])
        out = shade.outputs[0]
    link(out, bsdf.inputs["Base Color"])
    rough = n.new("ShaderNodeMapRange")
    rough.inputs["To Min"].default_value, rough.inputs["To Max"].default_value = spec["rugosite"]
    link(image("rough", True), rough.inputs[0])
    link(rough.outputs[0], bsdf.inputs["Roughness"])
    bsdf.inputs["Metallic"].default_value = spec["metal"]
    normal = n.new("ShaderNodeNormalMap")
    normal.inputs["Strength"].default_value = spec["relief"]
    link(image("normal", True), normal.inputs["Color"])
    link(normal.outputs[0], bsdf.inputs["Normal"])
    return mat


def planar_uv(p, n):
    """BSArenaMeshBuilder.cpp > PlanarUV, dans le repère de Godot (Unreal : X = -z, Y = x, Z = y) ; V d'Unreal descend."""
    ux, uy, uz = -p[2], p[0], p[1]
    nx, ny, nz = -n[2], n[0], n[1]
    if abs(nz) >= abs(nx) and abs(nz) >= abs(ny):
        u, v = uy, -ux
    elif abs(nx) >= abs(ny):
        u, v = uy * math.copysign(1, nx), -uz
    else:
        u, v = -ux * math.copysign(1, ny), -uz
    return u, -v


def main():
    source, target = sys.argv[1], sys.argv[2]
    view = sys.argv[3] if len(sys.argv) > 3 else "depart"
    bpy.ops.wm.read_factory_settings(use_empty=True)
    with open(os.path.join(REPO, "unreal", "BestSlayer", "Data", "hub_materials.json"), encoding="utf-8") as f:
        config = json.load(f)
    faces = {}
    for line in open(source, encoding="utf-8"):
        parts = line.split()
        v = [float(x) for x in parts[1:]]
        if parts[0] == "f":
            q = [v[i:i + 3] for i in (1, 4, 7, 10)]
            faces.setdefault(NAMES[int(v[0])], []).append(q[:3] if q[2] == q[3] else q)
        else:
            lamp = bpy.data.lights.new("lampe", "POINT")
            lamp.color = [c ** 2.2 for c in v[3:6]]
            lamp.energy = v[6] * 14.0 * 4 * math.pi / 54.0
            lamp.shadow_soft_size = 0.12
            lamp.cutoff_distance = v[7]
            lamp.use_custom_distance = True
            o = bpy.data.objects.new("lampe", lamp)
            o.location = to_blender(v[:3])
            bpy.context.collection.objects.link(o)
    for name, polys in faces.items():
        verts, index, uvs = [], [], []
        for poly in polys:
            a, b, c = (Vector(p) for p in poly[:3])
            n = (b - a).cross(c - a)
            index.append(list(range(len(verts), len(verts) + len(poly))))
            flat = [planar_uv(p, n) for p in poly]
            if name == "Cloth":
                flat = [(u, v / 1.5) for u, v in flat]
            elif name == "Wood":  # BSMenuHubActor.cpp > OrientUV : fil dans la longueur
                sides = [(flat[i + 1][0] - flat[i][0], flat[i + 1][1] - flat[i][1]) for i in (0, 1)]
                long = max(sides, key=lambda e: e[0] ** 2 + e[1] ** 2)
                if abs(long[1]) > abs(long[0]):
                    flat = [(v, -u) for u, v in flat]
            verts.extend(to_blender(p) for p in poly)
            uvs.extend(flat)
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(verts, [], index)
        layer = mesh.uv_layers.new(name="UVMap")
        for i, uv in enumerate(uvs):
            layer.data[i].uv = uv
        mesh.materials.append(material(name, config[HUB[name]] if name in HUB else SHARED.get(name)))
        bpy.context.collection.objects.link(bpy.data.objects.new(name, mesh))
    if len(sys.argv) > 4:
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=sys.argv[4])
        place = {"depart": (0.0, 0.0, 6.0), "mannequin": (-7.3, 0.0, -4.3)}.get(view, (0.0, 0.0, 6.0))
        for o in set(bpy.data.objects) - before:
            if o.parent is None:
                o.matrix_world = Matrix.Translation(to_blender(place)) @ Matrix.Rotation(math.pi, 4, "Z") @ o.matrix_world
    scene = bpy.context.scene
    world = bpy.data.worlds.new("ciel")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.055, 0.075, 0.115, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 2.2
    scene.world = world
    sun = bpy.data.lights.new("lune", "SUN")
    sun.energy, sun.color, sun.angle = 1.5, (0.72, 0.82, 1.0), 0.05
    moon = bpy.data.objects.new("lune", sun)
    moon.rotation_euler = (math.radians(48), 0, math.radians(38))
    bpy.context.collection.objects.link(moon)
    cam = bpy.data.cameras.new("cam")
    cam.angle = math.radians(70)
    eye = bpy.data.objects.new("cam", cam)
    at, look = VIEWS[view]
    eye.location = to_blender(at)
    eye.rotation_euler = (to_blender(look) - eye.location).to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(eye)
    scene.camera = eye
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = 0.9
    scene.render.filepath = os.path.abspath(target)
    bpy.ops.render.render(write_still=True)


main()
