"""Images de la Cour sans Unreal : le vrai décor C++ (preview_export.sh) habillé par le HLSL de build_cour.py.

Usage : python3 preview_hlsl.py <decor.bin> <nuit|jour|obs|radome> <dossier> [vue ...] [--px=1280] [--spp=48] [--ss=2] [--t=0] [--pos=x,y,z --to=x,y,z --fov=]
Besoins : pip install bpy slangpy OpenEXR ; apt install mesa-vulkan-drivers (Vulkan logiciel).

--sans-usure=1 montre le décor sans la couche d'usure (usure/usure.py), comme en qualité basse.

Le Radôme passe par le même outil (radome/preview_export.sh, HLSL de build_radome.py, valeurs d'arena_render_radome.json).

Trois temps : Cycles donne, par pixel, le point, la normale et les couleurs du sommet ; chaque nœud HLSL est exécuté dessus ;
Cycles éclaire la scène avec ces matières et les valeurs d'arena_render_cour.json, puis brouillard, brume, flammes, courbe
de tons et étalonnage. Approché : le tonemapping, le halo et l'éclairage indirect ne sont pas ceux d'Unreal.
"""
import json
import math
import os
import struct
import sys

import bpy
import numpy as np
import OpenEXR
import slangpy as spy
from mathutils import Vector
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
args = [a for a in sys.argv[1:] if not a.startswith("--")]
opts = dict(a[2:].split("=", 1) for a in sys.argv[1:] if a.startswith("--") and "=" in a)
sys.argv = sys.argv[:1]
sys.path.insert(0, os.path.join(HERE, "..", "foule"))
import foule   # noqa: E402
RADOME = args[1] == "radome"
if RADOME:
    sys.path.insert(0, os.path.join(HERE, "..", "radome"))
    import check_radome as built   # noqa: E402
else:
    import check_cour as built   # noqa: E402  exécute build_cour.py avec un faux moteur et garde ses nœuds

REPO, (PATH, PLACE, OUT), VIEWS = built.REPO, args[:3], args[3:]
PX, SPP, TIME, SS = int(opts.get("px", 1280)), int(opts.get("spp", 48)), float(opts.get("t", 0)), int(opts.get("ss", 2))
W, H = PX * SS, PX * SS * 9 // 16
TITLE = {"nuit": "Nuit", "jour": "Jour", "obs": "Obs", "radome": "Radome"}[PLACE]
DAY = PLACE == "jour"
TMP = os.path.join(OUT, "_travail_" + PLACE)
os.makedirs(TMP, exist_ok=True)

layout = json.load(open(os.path.join(REPO, "assets/data/arena_layout.json"), encoding="utf-8"))
render = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/arena_render_cour.json"), encoding="utf-8"))
grade = json.load(open(os.path.join(REPO, "assets/data/arena_grade.json"), encoding="utf-8"))
look = {**layout["lighting_peint"], **(({**layout["lighting_jour"], **layout["lighting_peint_jour"], **render["jour"]}) if DAY else render["observatoire"] if PLACE == "obs" else render["nuit"])}
linear = built.script["rgb"]
if RADOME:   # mêmes valeurs que ABSRadomeArenaActor::BuildLighting
    own = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/arena_render_radome.json"), encoding="utf-8"))
    arena = json.load(open(os.path.join(REPO, "assets/data/arena_radome.json"), encoding="utf-8"))
    look = {**arena["look_aaa"], **arena["look_" + arena["time_of_day"]]}
    profile = grade["profiles"][arena.get("grade_profile_" + arena["time_of_day"], arena["grade_profile"])]
    look.update(exposure=grade["tonemap"]["exposure"], fog_color=profile.get("fog_color", look.get("fog_color", "#808080")), fog_density=profile.get("fog_density_min", look.get("fog_density", .0012)),
                vignette_alpha=own["vignette_intensity"])
    render = {**own, "fog_top_m": 0}


# --- HLSL ---------------------------------------------------------------------------------------------------------------
device = spy.create_device(type=spy.DeviceType.vulkan)
USAGE = spy.BufferUsage.shader_resource | spy.BufferUsage.unordered_access


def gpu(a):
    a = np.ascontiguousarray(a, dtype="<f4").reshape(-1, 4)
    return device.create_buffer(size=a.nbytes, struct_size=16, usage=USAGE, data=a)


def load_textures():
    """Toutes les textures et leurs niveaux réduits dans un seul tampon."""
    rows, place, at = [], {}, 0
    table = {n + "_" + k: ("radome/{}_{}.png".format(n, k), kind) for n in ("asphalt", "concrete", "panel", "rock", "rust", "tundra")
             for k, kind in (("albedo", "color"), ("normal", "normal"), ("rough", "grey"))} if RADOME else built.script["TEXTURES"]
    usure = built.script["usure"]
    for key, (path, kind) in {**table, **{k: (os.path.join(usure.SOURCES, v + ".png"), "linear") for k, v in usure.PLANCHES.items()}}.items():
        im = Image.open(os.path.join(REPO, "assets/textures", path))
        alpha = np.asarray(im.getchannel("A"), dtype="f")[..., None] / 255 if im.mode == "RGBA" and kind == "linear" else None
        a = np.asarray(im.convert("RGB"), dtype="f") / 255
        if kind == "color":
            a = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
        if kind == "normal":
            a = a * (1, -1, 1) + (0, 1, 0)   # flip_green_channel
        place[key] = (at, a.shape[0])
        a = np.concatenate([a, np.ones(a.shape[:2] + (1,), "f") if alpha is None else alpha], 2)
        while True:
            rows.append(a.reshape(-1, 4))
            at += len(rows[-1])
            if a.shape[0] == 1:
                break
            a = (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2]) / 4
    return gpu(np.concatenate(rows)), place


tex_buffer, tex_place = load_textures()
PRE = """
StructuredBuffer<float4> gTex; StructuredBuffer<float4> gIn; RWStructuredBuffer<float4> gOut; uniform float gTime; uniform uint gCount;
static float gPix = 0.001;
struct Tx
{
    int at; int size; float tile;
    float4 level(float2 uv, int l)
    {
        int o = at, n = size;
        for (int k = 0; k < l && n > 1; k++) { o += n * n; n /= 2; }
        float2 p = frac(uv) * n - 0.5; int2 i = int2(floor(p)); float2 f = p - floor(p);
        int2 a = (i + n) % n, b = (i + 1 + n) % n;
        return lerp(lerp(gTex[o + a.y * n + a.x], gTex[o + a.y * n + b.x], f.x), lerp(gTex[o + b.y * n + a.x], gTex[o + b.y * n + b.x], f.x), f.y);
    }
    float4 get(float2 uv, float l) { l = clamp(l, 0.0, 11.0); return lerp(level(uv, int(l)), level(uv, int(l) + 1), frac(l)); }
    float4 pick(float2 uv) { return get(uv, log2(max(gPix / tile * size, 1.0))); }
};
#define Texture2DSample(T, S, U) T.pick(U)
#define Texture2DSampleLevel(T, S, U, L) T.get(U, L)
#define Texture2DSampleGrad(T, S, U, X, Y) T.get(U, log2(max(max(length(X), length(Y)) * T.size, 1.0)))
#define RAYHITGROUPSHADER 1
"""
PIN = {"Pos": "I[0].xyz", "VN": "I[1].xyz", "VC": "I[2].xyz", "VA": "I[2].w", "Uv": "I[3].xy", "TimeS": "gTime", "CamVec": "I[0].xyz",
       "SunDir": None, "Right": "I[4].xyz", "Up": "I[5].xyz", "Bary": "I[3].xy", "Depth": "I[3].z", "Obj": "I[5].xyz"}
ROWS = 6
kernels = {}


def instance_values(name):
    """Paramètres de l'instance, à défaut ceux de la matière maîtresse."""
    mi = "/Game/BestSlayer/Arena/Radome/MI_Radome_" + name if RADOME else "/Game/BestSlayer/Arena/Cour/MI_Cour_{}_{}".format(TITLE, name)
    parent = built.parents[mi]
    out = {}
    for (cls, mat), e in built.parameters:
        if mat == parent and "default_value" in e.props:
            out[e.props["parameter_name"]] = e.props["default_value"]
    for owner, _, key, value in built.overrides:
        if owner == mi:
            out[key] = value
    return parent, out


def run(name, data, only=None):
    """Exécute les nœuds HLSL de la matière `name` ; data = N × ROWS × 4. Renvoie {nœud : N × 3}."""
    n = len(data)
    if name not in kernels:
        parent, values = instance_values(name)
        nodes = [e for e in built.customs if e.owner == parent and e.props["description"] != "Saturation du décor" and (only is None or e.props["description"].rsplit("_", 1)[-1] in only)]
        body, calls = "", ""
        for k, e in enumerate(nodes):
            params, call, consts = [], [], ""
            for pin in e.props["inputs"]:
                key = pin.props["input_name"]
                src = e.links[key]
                if src.cls == "MaterialExpressionTextureObjectParameter":
                    at, size = tex_place[key if key.startswith("Usure") else src.props["texture"].name.split("/")[-1] if RADOME else src.props["parameter_name"]]
                    tile = {"UsureRelief": 5.5, "UsureTaches": 6.0, "UsureCasse": 10.0, "UsureGravats": 2.4}[key] if key.startswith("Usure") else 13.0 if src.props["parameter_name"] == "Bruit" else float(values["Tile"])
                    consts += "Tx {} = {{ {}, {}, {} }};\n".format(key, at, size, tile)
                elif src.cls == "MaterialExpressionQualitySwitch":
                    consts += "const float {} = {};\n".format(key, 0.0 if "sans-usure" in opts else 1.0)
                elif src.cls == "MaterialExpressionScalarParameter":
                    consts += "float {} = {};\n".format(key, float(values[key]))
                elif src.cls == "MaterialExpressionVectorParameter":
                    consts += "float3 {} = float3({}, {}, {});\n".format(key, *values[key].args[:3])
                elif src.cls == "MaterialExpressionSceneTexture":
                    params.append("float4 " + key)
                    call.append("I[0]")
                else:
                    text = "I[4].xyz" if RADOME and key == "CamVec" and name != "Ciel" else PIN[key]
                    params.append("{} {}".format("float" if text in ("gTime", "I[2].w", "I[3].z") else "float2" if text.endswith(".xy") else "float3", key))
                    call.append(text)
            body += "float3 node{}({})\n{{\n{}{}\n}}\n".format(k, ", ".join(params), consts, e.props["code"].replace("float2(0.01, 0.0) / Tile", "float2(gPix, 0.0) / Tile").replace("float2(0.0, 0.01) / Tile", "float2(0.0, gPix) / Tile"))
            calls += "    gOut[i * {} + {}] = float4(node{}({}), 1.0);\n".format(len(nodes), k, k, ", ".join(call))
        text = PRE + body + """
[shader("compute")][numthreads(64, 1, 1)] void main(uint3 id : SV_DispatchThreadID)
{{
    uint i = id.x; if (i >= gCount) return;
    float4 I[{0}]; for (int k = 0; k < {0}; k++) I[k] = gIn[i * {0} + k];
    gPix = max(I[0].w, 1e-5);
{1}}}
""".format(ROWS, calls)
        module = device.load_module_from_source("prev_" + name, text)
        kernels[name] = (device.create_compute_kernel(device.link_program([module], [module.entry_point("main")])), [{"RadomeCiel": "couleur", "RadomeEtalonnage": "couleur", "RadomeLampe": "lueur"}.get(e.props["description"], e.props["description"].rsplit("_", 1)[-1]) for e in nodes])
    kernel, names = kernels[name]
    result = np.zeros((n, len(names), 4), "f")
    for a in range(0, n, 1 << 19):
        part = data[a:a + (1 << 19)]
        out = gpu(np.zeros((len(part) * len(names), 4), "f"))
        kernel.dispatch([len(part), 1, 1], vars={"gTex": tex_buffer, "gIn": gpu(part), "gOut": out, "gTime": TIME, "gCount": len(part)})
        result[a:a + len(part)] = out.to_numpy().view("<f4").reshape(-1, len(names), 4)
    return {k: result[:, i, :3] for i, k in enumerate(names)}


def rows(n, **parts):
    data = np.zeros((n, ROWS, 4), "f")
    for key, value in parts.items():
        i = int(key[1:])
        data[:, i, :value.shape[1]] = value
    return data


# --- Décor --------------------------------------------------------------------------------------------------------------
class Reader:
    def __init__(self, path):
        self.b, self.p = open(path, "rb").read(), 0

    def take(self, kind, n):
        v = np.frombuffer(self.b, kind, n, self.p)
        self.p += 4 * n
        return v

    def i(self):
        return int(self.take("<i4", 1)[0])

    def text(self):
        n = self.i()
        self.p += n
        return self.b[self.p - n:self.p].decode()


UE2B = np.array([0.01, -0.01, 0.01])   # cm d'Unreal → m de Blender
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
view_layer = bpy.context.view_layer
AOVS = {"Loc": "loc", "LocN": "ln", "VC": "vc", "Misc": "misc"}
for name in AOVS:
    a = view_layer.aovs.add()
    a.name, a.type = name, "COLOR"
WINDOW = {}   # images plaquées à l'écran, communes à toutes les matières
for name in ("base", "misc", "normal", "emit"):
    WINDOW[name] = bpy.data.images.new("ecran_" + name, 8, 8, float_buffer=True, is_data=True)
ROUGH = {"Bronze": .5, "BronzeMobile": .45, "Fer": .6, "Sol": .6}
mean_color = {}


def material(name):
    """Rayon de caméra : matière HLSL plaquée à l'écran ; rebonds : couleur moyenne."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nodes, link = nt.nodes, nt.links.new
    far, near = nodes["Principled BSDF"], nodes.new("ShaderNodeBsdfPrincipled")
    window = nodes.new("ShaderNodeTexCoord")
    pics = {}
    for key, image in WINDOW.items():
        t = pics[key] = nodes.new("ShaderNodeTexImage")
        t.image, t.interpolation = image, "Closest"
        link(window.outputs["Window"], t.inputs[0])
    link(pics["base"].outputs[0], near.inputs["Base Color"])
    link(pics["normal"].outputs[0], near.inputs["Normal"])
    link(pics["emit"].outputs[0], near.inputs["Emission Color"])
    near.inputs["Emission Strength"].default_value = 1
    sep = nodes.new("ShaderNodeSeparateColor")
    link(pics["misc"].outputs[0], sep.inputs[0])
    for out, pin in enumerate(("Roughness", "Metallic", "Specular IOR Level")):
        link(sep.outputs[out], near.inputs[pin])
    far.inputs["Roughness"].default_value = ROUGH.get(name, .9)
    path, mix = nodes.new("ShaderNodeLightPath"), nodes.new("ShaderNodeMixShader")
    link(path.outputs["Is Camera Ray"], mix.inputs[0])
    link(far.outputs[0], mix.inputs[1])
    link(near.outputs[0], mix.inputs[2])
    link(mix.outputs[0], nodes["Material Output"].inputs[0])
    for aov, attr in AOVS.items():
        a, o = nodes.new("ShaderNodeVertexColor"), nodes.new("ShaderNodeOutputAOV")
        a.layer_name, o.aov_name = attr, aov
        link(a.outputs[0], o.inputs[0])
    m["far"] = far.name
    return m


def put(block, name, v, nm, uv, col, tris, frame, shadow):
    n = len(v)
    if name not in mats:
        mats[name] = material(name)
    index = list(mats).index(name) + 1
    me = bpy.data.meshes.new(name)
    me.vertices.add(n)
    me.vertices.foreach_set("co", ((v @ frame[:3] + frame[3]) * UE2B).astype("f").ravel())
    me.loops.add(tris.size)
    me.loops.foreach_set("vertex_index", tris.ravel())
    me.polygons.add(len(tris))
    me.polygons.foreach_set("loop_start", np.arange(0, tris.size, 3))
    me.update(calc_edges=True)
    me.normals_split_custom_set_from_vertices(((nm @ frame[:3]) * (1, -1, 1)).tolist())
    one = np.ones((n, 1), "f")
    misc = np.concatenate([uv, one * (index + 64 * (len(blocks) - 1)), one], 1)
    for attr, value in (("loc", np.concatenate([v * 0.01, one], 1)), ("ln", np.concatenate([nm, one], 1)),
                        ("vc", np.concatenate([col[:, :3], one], 1)), ("misc", misc)):
        me.color_attributes.new(attr, "FLOAT_COLOR", "POINT").data.foreach_set("color", value.astype("f").ravel())
    me.color_attributes.new("alpha", "FLOAT_COLOR", "POINT")
    me.materials.append(mats[name])
    ob = bpy.data.objects.new(block + "_" + name, me)
    ob.visible_shadow = bool(shadow) and name != "Drap"
    if block == "OmbreSud":   # bloc bShadowOnly
        ob.visible_camera = ob.visible_diffuse = ob.visible_glossy = False
    ob["alpha"] = float(col[0, 3])
    scene.collection.objects.link(ob)
    if name == "Drap":   # motif tissé : la quatrième voie voyage dans le bleu de la normale locale, inutile ici
        ln = np.concatenate([nm, one], 1)
        ln[:, 2] += 10 * (col[:, 3] > .5)
        me.color_attributes["ln"].data.foreach_set("color", ln.astype("f").ravel())


reader = Reader(PATH)
mats, blocks, sprites, mist = {}, [], [], []
for _ in range(reader.i()):
    block, shadow = reader.text(), reader.i()
    frame = reader.take("<f4", 12).reshape(4, 3).astype("d")
    blocks.append(frame)
    for _ in range(reader.i()):
        name, n = reader.text(), reader.i()
        v, nm = reader.take("<f4", 3 * n).reshape(-1, 3), reader.take("<f4", 3 * n).reshape(-1, 3)
        uv, col = reader.take("<f4", 2 * n).reshape(-1, 2), reader.take("<f4", 4 * n).reshape(-1, 4)
        tris = reader.take("<i4", reader.i()).reshape(-1, 3)
        if name == "Ciel":
            continue
        if name in ("Flamme", "Bougie", "Poussiere", "Escarbille"):
            sprites.append((name, v, uv, col))
            continue
        if name == "Brume":
            mist += sorted({(float(z), float(c)) for z, c in zip(v[:, 2], col[:, 0])})
            continue
        put(block, name, v, nm, uv, col, tris, frame, shadow)

lights = [(reader.i(), reader.take("<f4", 7 if RADOME else 3)) for _ in range(reader.i())]
if RADOME:   # modules GLB, posés comme ABSRadomeArenaActor::BuildModules
    poses = [(reader.text(), reader.take("<f4", 12).reshape(4, 3).astype("d")) for _ in range(reader.i())]
    pieces = [(reader.text(), reader.text(), reader.text(), reader.i()) for _ in range(reader.i())]
    blocks.append(np.array([[1, 0, 0], [0, 1, 0], [0, 0, 1], [0, 0, 0]], "d"))
    shapes = {}
    folder = os.path.join(REPO, "assets/models/environment")
    for path in ["radome/env_radome_{}.glb".format(n) for n in ("socle_a", "socle_b", "annexe_gauche", "annexe_droite", "breche", "montagnes", "nature")] + ["fonderie/env_fonderie_caisses.glb", "fonderie/env_fonderie_poutrelles.glb"]:
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=os.path.join(folder, path))
        view_layer.update()
        for ob in [o for o in bpy.data.objects if o not in before]:
            if ob.type == "MESH":
                me = ob.data
                me.transform(ob.matrix_world)
                me.calc_loop_triangles()
                co, no, tri = np.empty(len(me.vertices) * 3, "f"), np.empty(len(me.loops) * 3, "f"), np.empty(len(me.loop_triangles) * 3, "i4")
                me.vertices.foreach_get("co", co)
                me.corner_normals.foreach_get("vector", no)
                me.loop_triangles.foreach_get("loops", tri)
                at = np.empty(len(me.loops), "i4")
                me.loops.foreach_get("vertex_index", at)
                shapes[(path.split("_", 2)[2][:-4], ob.name.split(".")[0])] = co.reshape(-1, 3)[at] * (100, -100, 100), no.reshape(-1, 3) * (1, -1, 1), tri.reshape(-1, 3)
            bpy.data.objects.remove(ob)
    for module, node, mat, shadow in pieces:
        v, nm, tris = shapes.get((module, node)) or shapes[("nature", node)]
        where = [f for m, f in poses if m == module]
        if not where or mat == "Neige":   # plaques découpées par un masque : pas dans cet aperçu
            continue
        if mat == "Herbe":
            where = where[::2]
        big = np.concatenate([v @ f[:3] + f[3] for f in where])
        turned = np.concatenate([nm @ f[:3] for f in where])
        turned /= np.maximum(np.linalg.norm(turned, axis=1), 1e-6)[:, None]
        n, k = len(v), len(where)
        put("Module_" + node, mat, big, turned, np.zeros((n * k, 2)), np.tile([.5, 0, 0, 1], (n * k, 1)),
            np.concatenate([tris + n * i for i in range(k)]), blocks[-1], shadow and not module.startswith("montagne"))


# --- Lumières (lux et candelas de BSCourArenaActor) ---------------------------------------------------------------------
def lamp(kind, color, energy, size, direction=None, at=None, shadow=True, specular=1.0):
    li = bpy.data.lights.new("L", kind)
    li.color, li.energy, li.use_shadow = color, energy, shadow
    if kind == "SUN":
        li.angle = size
    else:
        li.shadow_soft_size = size
    ob = bpy.data.objects.new("L", li)
    ob.visible_glossy = specular >= .5   # Cycles ne dose pas le reflet d'une lampe : présent ou absent
    if at is not None:
        ob.location = at
    if direction is not None:
        ob.rotation_euler = Vector(direction).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(ob)
    return ob


def godot_to_blender(x, y, z):
    return (-z, -x, y)


sun = built.script["sun_direction"](look["sun_rotation_deg"] if RADOME or DAY else look["moon_rotation_deg"])
if RADOME:
    lamp("SUN", linear(look["sun_color"]), look["sun_energy"] * render["sun_lux_per_energy"], math.radians(look["sun_soft_deg"]), direction=[-c for c in godot_to_blender(*sun)])
    back = built.script["sun_direction"](look["rim_rotation_deg"])
    lamp("SUN", linear(look["rim_color"]), look["rim_energy"] * render["rim_lux_per_energy"], .01, direction=[-c for c in godot_to_blender(*back)], shadow=False, specular=0)
    if render.get("cold_fill_lux"):   # appoint froid du décor, à l'opposé du soleil (ColdFill)
        lamp("SUN", render["cold_fill_tint"], render["cold_fill_lux"], .01, direction=godot_to_blender(sun[0], -math.hypot(sun[0], sun[2]) * math.tan(math.radians(render["cold_fill_elevation_deg"])), sun[2]), shadow=False, specular=0)
    for kind, li in lights:
        lamp("POINT", li[3:6], math.pi * li[6] * render[("accent_cd_per_energy", "dome_cd_per_energy", "lamp_cd_per_energy")[kind]], .12, at=li[:3] * UE2B, shadow=False, specular=0)
else:
    for share, gloss in ((render["star_specular"], 1), (1 - render["star_specular"], 0)):   # SpecularScale : une part avec reflet, une part sans
        lamp("SUN", linear(look["moon_color"]), look["moon_energy"] * render["star_lux_per_energy"] * share, math.radians(look.get("moon_soft_deg", .9)),
             direction=[-c for c in godot_to_blender(*sun)], specular=gloss)
    lamp("SUN", linear((1, .87, .70) if DAY else (.80, .83, .90)), render["day_fill_lux" if DAY else "night_fill_lux"], .01, direction=godot_to_blender(sun[0], -math.hypot(sun[0], sun[2]) * math.tan(math.radians(render["fill_elevation_deg"])), sun[2]), shadow=False, specular=0)
    rim = lamp("SUN", linear(look["rim_color"]), look["rim_energy"] * render["rim_lux_per_energy"], .01, direction=(1, 0, 0), shadow=False, specular=0)
    hero_lamp = lamp("POINT", linear(look["hero_light_color"]), math.pi * look["hero_light_energy"] * render["hero_cd_per_energy"], .1,
         at=godot_to_blender(*look["hero_light_offset"]), shadow=False, specular=.2)
    CD = {0: ((1, .62, .32), look["candle_energy"] * render["candle_cd_per_energy"]), 1: (linear(look["brazier_color"]), look["brazier_energy"] * render["brazier_cd_per_energy"]),
          2: (linear(look["focal_color"]), look["focal_energy"] * render["focal_cd_per_energy"]), 3: ((1, .32, .08), render["door_spill_cd"]),
          4: (linear((1, .9, .77) if DAY else (.72, .79, .92)), render["day_gallery_cd" if DAY else "gallery_cd"]),
          5: ((.80, .87, .94), 0 if DAY else render.get("last_star_cd", 0))}
    for kind, p in lights:
        lamp("POINT", CD[kind][0], math.pi * CD[kind][1], {2: 1.2, 4: .6, 5: .5}.get(kind, .14), at=p * UE2B, shadow=kind == 1 and bool(render.get("brazier_shadows", 0)), specular=0 if kind in (0, 1, 2, 4, 5) else .5)


def sky(directions):
    """Couleur du ciel dans des directions de Blender (N × 3)."""
    ue = directions * (1, -1, 1)
    return run("Ciel", rows(len(ue), r0=-ue))["couleur"]


u, v = np.meshgrid((np.arange(1024) + .5) / 1024, (np.arange(512) + .5) / 512)
lon, lat = (u - .5) * -2 * np.pi, (v - .5) * np.pi
dome = np.stack([np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)], -1).reshape(-1, 3)
panorama = sky(dome)
if not os.environ.get("BS_GARDER_BAS"):
    panorama[dome[:, 2] < 0] = np.array(linear(look["fog_color"])) * .25   # LowerHemisphereColor
ambient = np.array(linear(look.get("ambient_color", "#FFFFFF")))
panorama *= np.array(render.get("sky_light_tint", (1, 1, 1))) * look["ambient_energy"] * render["sky_light_per_energy"] if RADOME else (ambient * .33 + ambient @ (.2126, .7152, .0722) * .67) * look["ambient_energy"] * render["sky_light_per_energy"] * render["day_sky_gain" if DAY else "night_sky_gain"] * (np.array(render["day_sky_tint"]) if DAY else 1)
env = bpy.data.images.new("ciel", 1024, 512, float_buffer=True, is_data=True)
env.pixels.foreach_set(np.concatenate([panorama, np.ones((len(panorama), 1))], 1).astype("f").ravel())
world = bpy.data.worlds.new("Ciel")
scene.world = world
world.use_nodes = True
t = world.node_tree.nodes.new("ShaderNodeTexEnvironment")
t.image = env
world.node_tree.links.new(t.outputs[0], world.node_tree.nodes["Background"].inputs[0])

HORDE = "foule" in opts   # --foule=1 : 30 ennemis, un boss et le héros, vues et mesure de foule.py
if "sans" not in opts and not HORDE:   # héros de 1,8 m au centre
    bpy.ops.mesh.primitive_cylinder_add(radius=.3, depth=1.8, location=(0, 0, .9))
    m = bpy.data.materials.new("Heros")
    m.use_nodes = True
    m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.25, .27, .3, 1)
    bpy.context.object.data.materials.append(m)

# --- Vues ---------------------------------------------------------------------------------------------------------------
CAMS = {   # (position, cible) en mètres de Godot (x, y, z), champ
    "jeu": ((0, 4.6, 9.4), (0, 1.0, -3), 70), "nord": ((1.2, 3.2, 6.5), (0, 3.6, -10), 70), "est": ((-6.5, 3.2, 1), (12, 4, 0), 70),
    "ouest": ((8, 3.2, 4), (-20, 4, -6), 70), "sud": ((0, 3.2, -8), (0, 4, 20), 70), "galerie": ((23, 2.4, -4), (33, 5, -14), 65),
    "astrolabe": ((0, 3, -14), (0, 14, -58), 60), "haut": ((0, 62, 44), (0, 0, -4), 55), "porte": ((18, 3, 3), (39, 5.4, 0), 60),
    "angle": ((14, 3, -8), (34, 8, -34), 70), "brasero": ((24, 2.6, -18), (31, 2.4, -12), 50), "sol": ((10, 2.2, 14), (20, 0, 20), 60),
}
cam_data = bpy.data.cameras.new("Cam")
cam = bpy.data.objects.new("Cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
cam_data.clip_end = 3000
scene.render.engine = "CYCLES"
c = scene.cycles
c.max_bounces, c.pixel_filter_type, c.filter_width = 3, "BOX", 0.01
c.sample_clamp_indirect = 4
scene.render.resolution_x, scene.render.resolution_y = W, H
scene.view_settings.view_transform = "Raw"
view_layer.use_pass_position = view_layer.use_pass_normal = True
image_settings = scene.render.image_settings


def shoot(path, spp, denoise):
    c.samples, c.use_denoising = spp, denoise
    c.use_adaptive_sampling = denoise
    image_settings.media_type = "MULTI_LAYER_IMAGE"
    image_settings.file_format = "OPEN_EXR_MULTILAYER"
    image_settings.color_depth = "32"
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    out = {}
    for part in OpenEXR.File(path, separate_channels=True).parts:   # une partie par passe
        for key, ch in part.channels.items():
            group, axis = key.rsplit(".", 1)
            out.setdefault(group.split(".", 1)[-1], {})[axis] = np.array(ch.pixels, dtype="f")
    return out


def own_color(passes):
    """Couleur propre de ce que voit chaque point, sans lumière."""
    return sum(stack(next(v for k, v in passes.items() if w in k), "RGB") for w in ("Diffuse Color", "Glossy Color"))


def stack(group, axes):
    return np.stack([group[a] if a in group else group[a.lower()] for a in axes], -1).reshape(-1, 3)


def show(image, data):
    """Plaque un tableau (haut en bas) sur l'image d'écran (bas en haut)."""
    full = np.ones((H, W, 4), "f")
    full[..., :3] = data.reshape(H, W, 3)
    image.scale(W, H)
    image.pixels.foreach_set(full[::-1].ravel())
    image.update()


def fog(eye, points):
    """Brouillard de hauteur d'Unreal (deux nappes), intégré en 24 pas ; transmission."""
    path = points - eye
    length = np.linalg.norm(path, axis=1)
    total = np.zeros(len(points))
    d1 = look["fog_density"] * render["fog_density_scale"] / 10
    d2, off = (0 if RADOME else .012 if DAY else .04), render["fog_top_m"] - 20
    for k in range(24):
        h = eye[2] + path[:, 2] * (k + .5) / 24
        total += (d1 * np.exp2(-render["fog_height_falloff"] * .1 * h) + d2 * np.exp2(-.2 * np.maximum(h - off, 0))) / 24
    return np.maximum(np.exp(-total * np.maximum(length - look.get("fog_start_m", 0), 0)), .15)


def draw_sprites(rgb, depth, eye, basis, focal):
    """Quads de la matière : gestes puis couleurs, ajoutés par-dessus l'image."""
    right, up, front = basis
    ue_right, ue_up = right * (1, -1, 1), up * (1, -1, 1)
    for name, v, uv, col in sprites:
        n = len(v)
        data = rows(n, r0=v, r2=col, r3=uv, r4=np.tile(ue_right, (n, 1)), r5=np.tile(ue_up, (n, 1)))
        p = (v + run(name, data)["geste"]) * UE2B - eye
        x, y, z = p @ right, p @ up, p @ front
        ok = (z.reshape(-1, 4) > .3).all(1)
        sx, sy = (x / z * focal + W / 2).reshape(-1, 4), (H / 2 - y / z * focal).reshape(-1, 4)
        where, coords, phases = [], [], []
        for q in np.nonzero(ok)[0]:
            o = np.array([sx[q, 0], sy[q, 0]])
            e = np.array([[sx[q, 1] - o[0], sx[q, 3] - o[0]], [sy[q, 1] - o[1], sy[q, 3] - o[1]]])
            if abs(np.linalg.det(e)) < .2:
                continue
            x0, x1 = max(int(sx[q].min()), 0), min(int(sx[q].max()) + 2, W)
            y0, y1 = max(int(sy[q].min()), 0), min(int(sy[q].max()) + 2, H)
            if x0 >= x1 or y0 >= y1:
                continue
            gy, gx = np.mgrid[y0:y1, x0:x1]
            ab = np.linalg.solve(e, np.stack([gx.ravel() + .5 - o[0], gy.ravel() + .5 - o[1]]))
            inside = (ab >= 0).all(0) & (ab <= 1).all(0) & (depth[gy.ravel(), gx.ravel()] > z[4 * q])
            where.append((gy.ravel() * W + gx.ravel())[inside])
            coords.append((ab.T[inside] * 2 - 1))
            phases.append(np.tile(col[4 * q], (inside.sum(), 1)))
        if where:
            at = np.concatenate(where)
            light = run(name, rows(len(at), r2=np.concatenate(phases), r3=np.concatenate(coords)))["couleur"]
            np.add.at(rgb, at, light)


def blur(a, radius):
    k = np.exp(-np.arange(-3 * radius, 3 * radius + 1) ** 2 / (2 * radius ** 2))
    k /= k.sum()
    for axis in (0, 1):
        a = np.apply_along_axis(lambda r: np.convolve(r, k)[len(k) // 2:][:len(r)], axis, a)
    return a


def far_colors(ids, base):
    """Rebonds : couleur moyenne vue à l'écran."""
    for k, name in enumerate(mats, 1):
        hit = ids == k
        if hit.sum() > 200:
            mean_color[name] = base[hit].mean(0)
        node = mats[name].node_tree.nodes[mats[name]["far"]]
        node.inputs["Base Color"].default_value = (*mean_color.get(name, (.15, .15, .15)), 1)


if "ciel" in opts:   # --ciel=12 : le ciel seul, regard au nord, à 12 degrés de hauteur
    up_deg = math.radians(float(opts["ciel"]))
    gx, gy = np.meshgrid(np.linspace(-1, 1, 1280) * math.tan(math.radians(51)), np.linspace(1, -1, 720) * math.tan(math.radians(51)) * 9 / 16)
    seen = np.stack([math.cos(up_deg) - gy * math.sin(up_deg), -gx, math.sin(up_deg) + gy * math.cos(up_deg)], -1).reshape(-1, 3)
    seen = sky(seen / np.linalg.norm(seen, axis=1)[:, None]) * .6 * 1.4
    seen = np.clip(seen * (2.51 * seen + .03) / (seen * (2.43 * seen + .59) + .14), 0, 1) ** (1 / 2.2)
    Image.fromarray((seen * 255).astype("u1").reshape(720, 1280, 3)).save(os.path.join(OUT, "ciel_{}.png".format(PLACE)))
    sys.exit(0)
if "plan" in opts:   # --plan=30 : sol vu de dessus, nord en haut, ± 30 m, sans lumière
    half, side = float(opts["plan"]), 1000
    gx, gz = np.meshgrid((np.arange(side) + .5) / side * 2 * half - half, (np.arange(side) + .5) / side * 2 * half - half)
    spots = np.stack([-gz.ravel() * 100, gx.ravel() * 100, 0 * gx.ravel(), np.full(side * side, 2 * half / side)], 1)
    flat = run("Piste" if RADOME else "Sol", rows(side * side, r0=spots, r1=np.tile([0, 0, 1], (side * side, 1)), r2=np.ones((side * side, 4)), r3=np.zeros((side * side, 4)), r4=np.tile([0, 0, 1], (side * side, 1))))["couleur"]
    Image.fromarray((np.clip(flat * 2.5, 0, 1) ** (1 / 2.2) * 255).astype("u1").reshape(side, side, 3)).save(os.path.join(OUT, "plan_{}.png".format(PLACE)))
    sys.exit(0)
crowd = foule.Crowd(26.0, 27.0 if RADOME else None, boss=foule.BOSSES.get(PLACE, "astrarique")) if HORDE else None
view_layer.use_pass_object_index = view_layer.use_pass_diffuse_color = view_layer.use_pass_glossy_color = HORDE
RIM = {"nuit": "cour", "jour": "cour_jour", "obs": "astres_morts"}.get(PLACE, PLACE)
if HORDE and not foule.rim(RIM):   # sinon le contour le remplace (BSArenaStage::SpawnCharacterFill)
    fill = {"radome": "character_fill_lux", "jour": "day_character_fill_lux"}.get(PLACE, "night_character_fill_lux")
    foule.fixed_lights(crowd.cast, [-c for c in godot_to_blender(*sun)], render.get(fill, -1), render.get(fill.replace("fill", "key"), 0), linear)
for view in VIEWS or (list(foule.MAIN) if HORDE else ["jeu", "nord", "est"]):
    pos, to, fov = CAMS.get(view, CAMS["jeu"])
    if "pos" in opts:
        pos, to = (tuple(map(float, opts[k].split(","))) for k in ("pos", "to"))
    fov = float(opts.get("fov", fov))
    eye, target = np.array(godot_to_blender(*pos)), np.array(godot_to_blender(*to))
    if HORDE:
        at, aim, _ = foule.camera(*foule.spot(view))
        eye, target, fov = np.array(at), np.array(at + aim), 102.0
        spot, _ = crowd.show(view)
        if not RADOME:
            hero_lamp.location = np.array(godot_to_blender(spot[0], 0, spot[1])) + np.array(godot_to_blender(*look["hero_light_offset"]))
        foule.follow_lights(crowd, aim, foule.rim(RIM), linear)
    quat = Vector(target - eye).to_track_quat("-Z", "Y")
    cam.location, cam.rotation_euler = eye, quat.to_euler()
    cam_data.lens_unit, cam_data.angle = "FOV", math.radians(fov)
    right, up, front = (np.array(quat @ Vector(a)) for a in ((1, 0, 0), (0, 1, 0), (0, 0, -1)))
    focal = W / 2 / math.tan(math.radians(fov) / 2)
    e = math.radians(look.get("rim_elevation_deg", 12))
    flat = Vector((-front[0], -front[1], 0)).normalized()
    if not RADOME:
        rim.rotation_euler = Vector((flat.x * math.cos(e), flat.y * math.cos(e), -math.sin(e))).to_track_quat("-Z", "Y").to_euler()

    # 1. points et sommets, un échantillon par pixel
    c.max_bounces = 0
    if HORDE:
        def numbers():
            passes = shoot(os.path.join(TMP, "i.exr"), 1, False)
            return next(iter(passes[next(k for k in passes if "Index" in k)].values()))
        foule_index, boss_seen = crowd.seen(numbers)
        for o in crowd.live:   # le décor se calcule aussi derrière un corps qui s'efface
            o.hide_render = o.pass_index in crowd.veil
    g = shoot(os.path.join(TMP, "g.exr"), 1, False)
    for o in crowd.live if HORDE else ():
        o.hide_render = False
    if HORDE and crowd.veil:   # là où ce corps reste plein, sa propre couleur et sa brume, pas celles du fond
        whole_g = shoot(os.path.join(TMP, "g2.exr"), 1, False)
    foule_own = own_color(g) if HORDE else None
    if HORDE and crowd.veil:
        foule_own = np.where(crowd.ghost.ravel()[:, None], foule_own, own_color(whole_g))
    c.max_bounces = 3
    code = np.rint(stack(g["Misc"], "RGB")[:, 2]).astype(int)
    ids, block_of = np.where(code > 0, code % 64, 0), np.maximum(code, 0) // 64
    position, normal = stack(g["Position"], "XYZ"), stack(g["Normal"], "XYZ")
    loc, ln, vc, misc = (stack(g[k], "RGB") for k in ("Loc", "LocN", "VC", "Misc"))
    motif = (ln[:, 2] > 5).astype("f")
    ln = ln - np.stack([0 * motif, 0 * motif, 10 * motif], -1)
    solid = (np.abs(normal).sum(1) > .1)
    distance = np.linalg.norm(position - eye, axis=1)

    # 2. HLSL
    base, mat3, norm, emit = np.zeros_like(loc), np.zeros_like(loc), normal.copy(), np.zeros_like(loc)
    for k, name in enumerate(mats, 1):
        hit = np.nonzero(ids == k)[0]
        if not len(hit):
            continue
        facing = np.clip(np.abs(((position[hit] - eye) * normal[hit]).sum(1)) / distance[hit], .15, 1)
        pixel = distance[hit] / focal / np.sqrt(facing) * .8
        data = rows(len(hit), r0=np.concatenate([loc[hit] * 100, pixel[:, None]], 1), r1=ln[hit],
                    r2=np.concatenate([vc[hit], motif[hit, None]], 1), r3=np.concatenate([misc[hit, :2], distance[hit, None] * 100], 1),
                    r4=(eye - position[hit]) / distance[hit, None] * (1, -1, 1))
        out = run(name, data)
        # occlusion de matière : elle n'assombrit que l'indirect dans Unreal ; ici, moitié sur la couleur
        base[hit] = out["couleur"] * (1 - .5 * (1 - out["creux"][:, :1])) if "creux" in out else out.get("couleur", 0)
        mat3[hit] = out.get("matiere", (.6, 0, .4))
        emit[hit] = out.get("lueur", out.get("reflet", 0))
        turned = out.get("normale", ln[hit])
        world_n = np.zeros_like(turned)
        for b in np.unique(block_of[hit]):
            s = block_of[hit] == b
            world_n[s] = turned[s] @ blocks[b][:3]
        world_n *= (1, -1, 1)
        back = ((position[hit] - eye) * world_n).sum(1) > 0
        flip = ((position[hit] - eye) * normal[hit]).sum(1) > 0
        if name == "Drap":
            world_n[back] *= -1
        norm[hit] = world_n
    far_colors(ids, base)
    show(WINDOW["base"], np.clip(base, 0, 1))
    show(WINDOW["misc"], mat3)
    show(WINDOW["normal"], norm)
    show(WINDOW["emit"], emit)

    # 3. lumière
    lit = shoot(os.path.join(TMP, "l.exr"), SPP, True)
    rgb = stack(lit["Combined"], "RGB")
    ray = (np.stack(np.meshgrid(np.arange(W) + .5 - W / 2, H / 2 - np.arange(H) - .5), -1) / focal).reshape(-1, 2)
    ray = ray[:, :1] * right + ray[:, 1:] * up + front
    ray /= np.linalg.norm(ray, axis=1)[:, None]
    seen_at = position
    worn = np.isin(crowd.cover.ravel(), list(crowd.veil)) if HORDE else np.zeros(len(rgb), bool)   # points d'un corps effacé, même en partie
    if worn.any():
        seen_at = np.where((worn & (crowd.clear.ravel() < .5))[:, None], stack(whole_g["Position"], "XYZ"), position)
    fogged = fog(eye, seen_at)[:, None]
    fog_c = np.array(linear(look["fog_color"]))
    body = rgb * fogged + fog_c * (1 - fogged)
    rgb = np.where(solid[:, None], body, 0)
    empty = np.nonzero(~solid)[0]
    if len(empty):
        rgb[empty] = sky(ray[empty])
        if HORDE:
            thin = empty[worn[empty]]   # Blender a mis derrière lui son ciel d'ambiance : on le remplace par le vrai
            r = ray[thin]
            at = ((np.arcsin(np.clip(r[:, 2], -1, 1)) / np.pi + .5) * 512).astype(int).clip(0, 511) * 1024 + ((.5 - np.arctan2(r[:, 1], r[:, 0]) / 2 / np.pi) * 1024).astype(int).clip(0, 1023)
            clear = crowd.clear.ravel()[thin, None]
            rgb[thin] = np.maximum(body[thin] - panorama[at] * clear, 0) + rgb[thin] * clear
    depth = np.where(solid, (position - eye) @ front, 1e9).reshape(H, W)
    for level, layer in sorted(mist):   # de la plus basse à la plus haute, vue du dessus
        t = (level * .01 - eye[2]) / np.where(np.abs(ray[:, 2]) < 1e-5, 1e-5, ray[:, 2])
        full = np.where(solid, distance, 1e9)
        hit = np.nonzero((t > 0) & (t < full) & (t < 900))[0]
        if not len(hit):
            continue
        p = (eye + ray[hit] * t[hit, None]) / UE2B
        n = run("Brume", rows(len(hit), r0=p, r2=np.tile([layer, 1, 0, 0], (len(hit), 1))))
        a = n["voile"][:, :1] * np.clip((full[hit] - t[hit]) / 4, 0, 1)[:, None]
        through = fog(eye, eye + ray[hit] * t[hit, None])[:, None]
        rgb[hit] = rgb[hit] * (1 - a) + (n["couleur"] * through + fog_c * (1 - through)) * a
    draw_sprites(rgb, depth, eye, (right, up, front), focal)

    # 4. image : exposition, halo, tons, étalonnage
    image = rgb.reshape(H // SS, SS, W // SS, SS, 3)
    image = (image / (1 + image)).mean((1, 3))   # moyenne pondérée : pas d'escalier autour des flammes
    image = image / (1 - np.minimum(image, .999))
    exposure = look.get("exposure", 1.05 if PLACE == "obs" else layout.get("lighting_jour" if DAY else "lighting_peint").get("tonemap_exposure", 1.15))
    image *= 2 ** render["exposure_ev"] * exposure
    if RADOME:   # contraste et saturation du post-traitement, comme l'acteur
        grey = (image @ np.array([.2722, .6741, .0537]))[..., None]
        image = (np.maximum(grey + (image - grey) * look["saturation"], 0) / .18) ** look["contrast"] * .18
    small = image[: H // SS // 4 * 4, : W // SS // 4 * 4].reshape(H // SS // 4, 4, W // SS // 4, 4, 3).mean((1, 3))
    halo = sum(blur(np.minimum(small, 20), r * PX / 1280) for r in (2, 6, 16)) / 3
    halo = np.stack([np.asarray(Image.fromarray(halo[..., k].astype("f")).resize((W // SS, H // SS), Image.BICUBIC)) for k in range(3)], -1)
    image = image * (1 - .08 * look["glow_intensity"]) + halo * .08 * look["glow_intensity"]
    yy, xx = np.mgrid[-1:1:image.shape[0] * 1j, -1:1:image.shape[1] * 1j]
    image *= (1 / (1 + look["vignette_alpha"] * .35 * (xx ** 2 + yy ** 2)) ** 2)[..., None]
    x = np.maximum(image, 0) * .6
    image = np.clip(x * (2.51 * x + .03) / (x * (2.43 * x + .59) + .14), 0, 1)
    image = np.where(image <= .0031308, image * 12.92, 1.055 * image ** (1 / 2.4) - .055)
    flat_rows = rows(image.shape[0] * image.shape[1], r0=image.reshape(-1, 3))
    image = run("Etalonnage", flat_rows)["couleur"].reshape(image.shape)
    path = os.path.join(OUT, "{}{}_{}.png".format("foule_" * HORDE, PLACE, opts.get("nom", view)))
    Image.fromarray((np.clip(image, 0, 1) * 255 + .5).astype("u1")).save(path)
    print("écrit", path, flush=True)
    if HORDE:
        m = foule.measure(np.clip(image, 0, 1), foule_index.reshape(H, W)[::SS, ::SS], foule_own.reshape(H, W, 3)[::SS, ::SS], crowd.who, crowd.ranks, boss_seen, crowd.ghost.reshape(H, W)[::SS, ::SS],
                          sky=~solid.reshape(H, W)[::SS, ::SS])
        if "fond" in opts:   # --fond=fichier : pour la mêlée d'aaa-preview
            foule.backdrop(opts["fond"], crowd, np.clip(image, 0, 1), position.reshape(H, W, 3)[::SS, ::SS], foule_index.reshape(H, W)[::SS, ::SS], eye, aim, *foule.spot(view))
        foule.record(os.path.join(OUT, "mesures.json"), PLACE + "_" + view, m)
        print(foule.tell(PLACE + " " + view, m), flush=True)
