"""Aperçu du décor de la Cour sans Unreal : rend le binaire de preview_export.sh avec Cycles.

Usage : python3 preview_cour.py <decor.bin> <nuit|jour|obs> <dossier> [vue ...] [--px 1280] [--spp 48]
Matières simplifiées (mêmes textures, mêmes teintes) : l'aperçu juge les formes, l'échelle et la lumière, pas les shaders.
"""
import json
import math
import os
import struct
import sys

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "../../../.."))
args = [a for a in sys.argv[1:] if not a.startswith("--")]
opts = {a.split("=")[0][2:]: a.split("=")[1] for a in sys.argv[1:] if a.startswith("--")}
PATH, PLACE, OUT = args[:3]
VIEWS = args[3:]
PX, SPP = int(opts.get("px", 1280)), int(opts.get("spp", 48))


class Reader:
    def __init__(self, path):
        self.b, self.p = open(path, "rb").read(), 0

    def i(self):
        v = struct.unpack_from("<i", self.b, self.p)[0]
        self.p += 4
        return v

    def f(self, n):
        v = np.frombuffer(self.b, "<f4", n, self.p)
        self.p += 4 * n
        return v

    def ints(self, n):
        v = np.frombuffer(self.b, "<i4", n, self.p)
        self.p += 4 * n
        return v

    def text(self):
        n = self.i()
        v = self.b[self.p:self.p + n].decode()
        self.p += n
        return v


def lin(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def godot(v):
    """Point d'Unreal (cm) → Blender (m), miroir de l'axe Y."""
    return (v[0] / 100, -v[1] / 100, v[2] / 100)


bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
layout = json.load(open(os.path.join(REPO, "assets/data/arena_layout.json")))
render = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/arena_render_cour.json")))
night = PLACE != "jour"
TEX = os.path.join(REPO, "assets/textures")


def tex(nodes, path, scale, colorspace):
    n = nodes.new("ShaderNodeTexImage")
    n.image = bpy.data.images.load(os.path.join(TEX, path), check_existing=True)
    n.image.colorspace_settings.name = colorspace
    n.projection = "BOX"
    n.projection_blend = 0.3
    g = nodes.new("ShaderNodeNewGeometry")
    m = nodes.new("ShaderNodeVectorMath")
    m.operation = "SCALE"
    m.inputs["Scale"].default_value = 1 / scale
    return n, g, m


def material(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nodes, link = nt.nodes, nt.links.new
    bsdf = nodes["Principled BSDF"]

    def rgb(c, rough=0.9, metal=0.0):
        bsdf.inputs["Base Color"].default_value = (*c, 1)
        bsdf.inputs["Roughness"].default_value = rough
        bsdf.inputs["Metallic"].default_value = metal

    def emit(c, s):
        rgb((0, 0, 0))
        bsdf.inputs["Emission Color"].default_value = (*c, 1)
        bsdf.inputs["Emission Strength"].default_value = s

    stone = {"Pale": (.50, .475, .44), "Milieu": (.30, .285, .27), "Sombre": (.15, .145, .155), "PaleMobile": (.46, .45, .44),
             "Maconnerie": (.42, .37, .32), "Basalte": (.24, .24, .29), "Dalle": (.12, .115, .11)}
    if name in stone or name == "Sol":
        floor = name == "Sol"
        t, g, s = tex(nodes, "pbr/sol_dalles_cour/albedo.jpg" if floor else "arena/pierre_albedo.png", 5.5 if floor else 6, "sRGB")
        link(g.outputs["Position"], s.inputs[0])
        link(s.outputs[0], t.inputs["Vector"])
        attr = nodes.new("ShaderNodeVertexColor")
        attr.layer_name = "Ton"
        sep = nodes.new("ShaderNodeSeparateColor")
        link(attr.outputs[0], sep.inputs[0])
        tone = nodes.new("ShaderNodeMapRange")
        link(sep.outputs[0], tone.inputs[0])
        tone.inputs["To Min"].default_value, tone.inputs["To Max"].default_value = (0.9, 1.1) if floor else (0.62, 1.3)
        bw = nodes.new("ShaderNodeRGBToBW")
        link(t.outputs[0], bw.inputs[0])
        gain = nodes.new("ShaderNodeMath")
        gain.operation = "MULTIPLY"
        link(bw.outputs[0], gain.inputs[0])
        gain.inputs[1].default_value = 2.2 if floor else 2.4
        mul = nodes.new("ShaderNodeMath")
        mul.operation = "MULTIPLY"
        link(gain.outputs[0], mul.inputs[0])
        link(tone.outputs[0], mul.inputs[1])
        col = nodes.new("ShaderNodeVectorMath")
        col.operation = "SCALE"
        col.inputs[0].default_value = (.085, .083, .09) if floor else stone[name]
        link(mul.outputs[0], col.inputs["Scale"])
        link(col.outputs[0], bsdf.inputs["Base Color"])
        bump = nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.5
        bump.inputs["Distance"].default_value = 0.03
        link(bw.outputs[0], bump.inputs["Height"])
        link(bump.outputs[0], bsdf.inputs["Normal"])
        bsdf.inputs["Roughness"].default_value = 0.55 if floor else 0.88
    elif name == "Lointain":
        rgb((.05, .053, .06) if night else (.3, .33, .38), 1)
    elif name == "Drap":
        rgb((.028, .019, .017), .95)
    elif name in ("Bronze", "BronzeMobile"):
        rgb((.32, .22, .12), .42, .8)
    elif name == "Fer":
        rgb((.05, .05, .055), .55, .7)
    elif name == "Cire":
        rgb((.6, .52, .4), .6)
        bsdf.inputs["Emission Color"].default_value = (.8, .4, .15, 1)
        bsdf.inputs["Emission Strength"].default_value = .4
    elif name == "Braise":
        emit((1, .25, .05), 6)
    elif name == "Fenetre":
        emit((1, .5, .18), 1.6)
    elif name == "Incrustation":
        rgb((.22, .2, .17), .6)
    elif name == "Brume":
        nt.nodes.remove(bsdf)
        e, tr, mix = nodes.new("ShaderNodeEmission"), nodes.new("ShaderNodeBsdfTransparent"), nodes.new("ShaderNodeMixShader")
        e.inputs[0].default_value = (.035, .045, .07, 1) if night else (.5, .58, .66, 1)
        noise = nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = .03
        noise.inputs["Detail"].default_value = 5
        ge = nodes.new("ShaderNodeNewGeometry")
        link(ge.outputs["Position"], noise.inputs["Vector"])
        r = nodes.new("ShaderNodeMapRange")
        link(noise.outputs[0], r.inputs[0])
        r.inputs[1].default_value, r.inputs[2].default_value, r.inputs[4].default_value = .35, .7, .75
        link(r.outputs[0], mix.inputs[0])
        link(tr.outputs[0], mix.inputs[1])
        link(e.outputs[0], mix.inputs[2])
        link(mix.outputs[0], nodes["Material Output"].inputs[0])
    return m


def add_mesh(name, verts, normals, tris, colors, mat, shadow):
    me = bpy.data.meshes.new(name)
    v = verts.reshape(-1, 3) * (0.01, -0.01, 0.01)
    t = tris.reshape(-1, 3)   # le miroir de l'axe Y rend l'ordre d'Unreal direct
    me.from_pydata([], [], [])
    me.vertices.add(len(v))
    me.vertices.foreach_set("co", v.astype("f").ravel())
    me.loops.add(t.size)
    me.loops.foreach_set("vertex_index", t.ravel())
    me.polygons.add(len(t))
    me.polygons.foreach_set("loop_start", np.arange(0, t.size, 3))
    me.update(calc_edges=True)
    me.normals_split_custom_set_from_vertices((normals.reshape(-1, 3) * (1, -1, 1)).tolist())
    layer = me.color_attributes.new("Ton", "FLOAT_COLOR", "POINT")
    layer.data.foreach_set("color", colors)
    me.materials.append(mat)
    o = bpy.data.objects.new(name, me)
    scene.collection.objects.link(o)
    o.visible_shadow = shadow
    return o


r = Reader(PATH)
mats, sprites = {}, []
for _ in range(r.i()):
    block, shadow = r.text(), r.i()
    ax = np.array([r.f(3) for _ in range(4)], dtype="d")
    for _ in range(r.i()):
        name = r.text()
        n = r.i()
        v, nm, uv, col = r.f(3 * n), r.f(3 * n), r.f(2 * n), r.f(4 * n)
        t = r.ints(r.i())
        if name in ("Ciel", "Poussiere", "Escarbille"):
            continue
        v = v.reshape(-1, 3) @ ax[:3] + ax[3]
        nm = nm.reshape(-1, 3) @ ax[:3]
        if name in ("Flamme", "Bougie"):
            sprites += [(name, v[k], col[4 * k + 3] * 4) for k in range(0, n, 4)]
            continue
        if name not in mats:
            mats[name] = material(name)
        add_mesh(f"{block}_{name}", v, nm, t, col, mats[name], bool(shadow) and name != "Brume")

flame = bpy.data.materials.new("Flamme")
flame.use_nodes = True
flame.node_tree.nodes["Principled BSDF"].inputs["Emission Color"].default_value = (1, .38, .08, 1)
flame.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 7
for name, p, size in sprites:
    big = name == "Flamme"
    bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=1, location=(p[0] / 100, -p[1] / 100, p[2] / 100 - (.2 if big else -.08)))
    o = bpy.context.object
    o.scale = (.24 * size, .24 * size, .6 * size) if big else (.016, .016, .06)
    o.data.materials.append(flame)
    o.visible_shadow = False

obs = render["observatoire"]
look = layout["lighting_peint"] if night else {**layout["lighting_jour"], **layout.get("lighting_peint_jour", {})}
fire_e = float(look.get("brazier_energy", obs["brazier_energy"])) if PLACE != "obs" else obs["brazier_energy"]
kinds = {0: ((1, .5, .2), 40), 1: ((1, .42, .14), 55 * fire_e), 2: ((.4, .75, 1), 2500 if night else 0), 3: ((1, .35, .08), 500)}
for _ in range(r.i()):
    kind, p = r.i(), r.f(3)
    c, w = kinds[kind]
    li = bpy.data.lights.new("L", "POINT")
    li.color, li.energy, li.shadow_soft_size = c, w, .25
    o = bpy.data.objects.new("L", li)
    o.location = godot(p)
    scene.collection.objects.link(o)

rot = (obs["moon_rotation_deg"] if PLACE == "obs" else look.get("sun_rotation_deg", look.get("moon_rotation_deg", [-40, 28, 0])))
pitch, yaw = math.radians(rot[0]), math.radians(rot[1])
# lumière de Godot : −Z tourné ; est = −Y de Blender, nord = +X
gx, gy, gz = -math.cos(pitch) * math.sin(yaw), math.sin(pitch), -math.cos(pitch) * math.cos(yaw)
from mathutils import Vector
sun = bpy.data.lights.new("Astre", "SUN")
sun.color, sun.energy, sun.angle = ((.72, .8, 1), 1.6, .02) if night else ((1, .93, .82), 4, .02)
o = bpy.data.objects.new("Astre", sun)
o.rotation_euler = Vector((-gz, -gx, gy)).to_track_quat("-Z", "Y").to_euler()
scene.collection.objects.link(o)

w = bpy.data.worlds.new("Ciel")
scene.world = w
w.use_nodes = True
nt = w.node_tree
co, sepn, ramp = nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeSeparateXYZ"), nt.nodes.new("ShaderNodeValToRGB")
nt.links.new(co.outputs["Generated"], sepn.inputs[0])
nt.links.new(sepn.outputs["Z"], ramp.inputs[0])
nt.links.new(ramp.outputs[0], nt.nodes["Background"].inputs[0])
lo, hi = ((.06, .075, .11, 1), (.012, .016, .03, 1)) if night else ((.62, .7, .78, 1), (.16, .3, .55, 1))
ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = lo, hi
ramp.color_ramp.elements[1].position = .5
nt.nodes["Background"].inputs[1].default_value = 1.6 if night else 1

# repères d'échelle : héros (1,8 m), au centre
if "sans" not in opts:
    bpy.ops.mesh.primitive_cylinder_add(radius=.32, depth=1.8, location=(0, 0, .9))
    hero = bpy.data.materials.new("Heros")
    hero.use_nodes = True
    hero.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.03, .16, .2, 1)
    bpy.context.object.data.materials.append(hero)

# vues : (position, cible) en mètres de Godot (x, y, z), champ
CAMS = {
    "nord": ((1.2, 3.2, 6.5), (0, 3.6, -10), 70), "est": ((-6.5, 3.2, 1), (12, 4, 0), 70), "ouest": ((8, 3.2, 4), (-20, 4, -6), 70),
    "sud": ((0, 3.2, -8), (0, 4, 20), 70), "galerie": ((23, 2.4, -4), (33, 5, -14), 65), "astrolabe": ((0, 3, -14), (0, 14, -58), 60),
    "haut": ((0, 62, 44), (0, 0, -4), 55), "porte": ((18, 3, 3), (39, 5.4, 0), 60), "socle": ((0, 2.6, 0), (0, 0, 0), 50),
    "angle": ((14, 3, -8), (34, 8, -34), 70), "brasero": ((24, 2.6, -18), (31, 2.4, -12), 50),
}
cam = bpy.data.cameras.new("Cam")
co = bpy.data.objects.new("Cam", cam)
scene.collection.objects.link(co)
scene.camera = co
scene.render.engine = "CYCLES"
scene.cycles.samples = SPP
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 3
scene.cycles.transparent_max_bounces = 12
scene.render.resolution_x, scene.render.resolution_y = PX, PX * 9 // 16
scene.view_settings.view_transform = "AgX"
scene.view_settings.exposure = float(opts.get("ev", 1.2 if night else -.3))
cam.clip_end = 2000
os.makedirs(OUT, exist_ok=True)
for name in VIEWS or ["nord", "est", "haut"]:
    pos, to, fov = CAMS[name]
    if "pos" in opts:
        pos, to = (tuple(map(float, opts[k].split(","))) for k in ("pos", "to"))
    a, b = Vector((-pos[2], -pos[0], pos[1])), Vector((-to[2], -to[0], to[1]))
    co.location = a
    co.rotation_euler = (b - a).to_track_quat("-Z", "Y").to_euler()
    cam.lens_unit, cam.angle = "FOV", math.radians(fov)
    scene.render.filepath = os.path.join(OUT, f"{PLACE}_{name}.png")
    bpy.ops.render.render(write_still=True)
    print("écrit", scene.render.filepath)
