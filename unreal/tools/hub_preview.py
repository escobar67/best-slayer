"""Aperçu du hub sans Unreal : géométrie des tests cloud, matières de Data/hub_materials.json, rendu Blender (Cycles).

  BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh menus
  python hub_preview.py <dossier>/hub_scene.txt <sortie.png> [vue] [heros.glb]      (Python avec bpy : pip install bpy)

Vues : depart, etabli, vestiaire, mannequin, records, et enclume2m, mannequin2m, armure2m, vasque2m, lanterne2m. L'éclairage approche celui du jeu ; les matières (texture, taille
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
# Mêmes unités que le jeu : lune en lux (puissance du soleil de Blender), lampes en candelas (4π W par candela)
CD_PER_ENERGY = 9.0
NAMES = ["Floor", "Pale", "Mid", "Dark", "Cloth", "Iron", "Bronze", "Wood", "Straw", "Slate", "Flame", "Cold", "Far", "Core", "Void", "DallePale", "Dalle", "DalleSombre"]
HUB = {"DallePale": "MI_Hub_DallePale", "Dalle": "MI_Hub_Dalle", "DalleSombre": "MI_Hub_DalleSombre", "Cloth": "MI_Hub_Drap", "Bronze": "MI_Hub_Bronze", "Wood": "MI_Hub_Bois", "Straw": "MI_Hub_Paille", "Slate": "MI_Hub_Ardoise"}
PBR = "assets/textures/pbr/"
# Matières de la Fonderie, telles que build_fonderie.py les règle (valeurs lues dans arena_fonderie.json, arrondies)
SHARED = {
    "Floor": {"dossier": PBR + "sol_dalles_chateau", "moyenne": 0.25, "motif_m": 6.0, "desaturation": 0.85, "teinte": "#464c56", "relief": 1.0, "rugosite": [0.7, 0.95], "metal": 0.0, "ao": 1.0},
    "Pale": {"dossier": PBR + "mur_grand_appareil", "moyenne": 0.3, "motif_m": 3.0, "desaturation": 0.85, "teinte": "#6d7078", "relief": 1.0, "rugosite": [0.7, 0.98], "metal": 0.0, "ao": 1.0},
    "Dark": {"dossier": PBR + "mur_chateau", "moyenne": 0.25, "motif_m": 3.0, "desaturation": 0.85, "teinte": "#3a3e46", "relief": 1.0, "rugosite": [0.8, 0.95], "metal": 0.0, "ao": 1.0},
    "Iron": {"dossier": PBR + "porte_fer_forge", "moyenne": 0.2, "motif_m": 1.5, "desaturation": 0.7, "teinte": "#3a3d42", "relief": 1.0, "rugosite": [0.4, 0.75], "metal": 0.9, "ao": 0.0, "abime": [0.0, 0.9]},
}
for _nom, _k in (("Floor", 1.0), ("Pale", 1.0), ("Dark", 1.0)):
    SHARED[_nom]["abime"] = [_k, 0.0]
SHARED["Mid"] = SHARED["Pale"]
# caméra (x, y, z de Godot), cible
VIEWS = {
    "depart": ((0.6, 2.35, 10.2), (0.0, 1.5, -8.0)),
    "etabli": ((7.4, 2.2, -1.6), (11.6, 1.0, -7.2)),
    "vestiaire": ((-6.6, 2.1, 5.2), (-12.2, 1.2, 2.6)),
    "mannequin": ((-5.6, 1.9, -1.8), (-9.6, 1.1, -5.6)),
    "records": ((7.0, 2.1, 5.4), (11.8, 1.3, 2.6)),
    # gros plans à deux mètres (contrôle AAA U46)
    "enclume2m": ((10.9, 1.65, -3.0), (12.75, 0.85, -4.3)),
    "mannequin2m": ((-7.7, 1.65, -2.7), (-9.4, 1.15, -4.8)),
    "eclair2m": ((-7.7, 1.65, -2.7), (-9.4, 1.15, -4.8)),   # à l'impact
    "armure2m": ((-11.2, 1.65, 5.2), (-13.2, 1.15, 4.6)),
    "vasque2m": ((2.4, 1.6, 0.9), (4.0, 1.25, -0.6)),
    "foyer2m": ((10.9, 1.75, -6.6), (10.9, 1.2, -9.1)),
    "lances2m": ((-12.3, 1.75, -4.0), (-14.6, 1.35, -5.3)),
    "armoire2m": ((-11.0, 1.75, 2.2), (-13.9, 1.45, 3.2)),
    "lutrin2m": ((-11.6, 1.8, -7.6), (-13.3, 1.1, -8.3)),
    "lanterne2m": ((-10.2, 1.9, -1.9), (-11.85, 2.15, -2.8)),
}


def to_blender(p):
    return Vector((p[0], -p[2], p[1]))


def linear(h):
    h = h.lstrip("#")
    c = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    return tuple(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in c)


def usure(mat, name, spec, uv, color, rough, normal):
    """Couche d'usure de arena/usure/usure.py (ARENA_SOL pour le sol, ARENA_PBR ailleurs), mêmes nombres : (couleur, rugosité, normale, métal)."""
    n, link = mat.node_tree.nodes, mat.node_tree.links.new

    def m(op, *args):
        x = n.new("ShaderNodeMath")
        x.operation = op
        for i, a in enumerate(args):
            if hasattr(a, "is_output"):
                link(a, x.inputs[i])
            else:
                x.inputs[i].default_value = a
        return x.outputs[0]

    add, sub, mul = (lambda a, b: m("ADD", a, b)), (lambda a, b: m("SUBTRACT", a, b)), (lambda a, b: m("MULTIPLY", a, b))

    def step(a, b, x):
        r = n.new("ShaderNodeMapRange")
        r.interpolation_type = "SMOOTHSTEP"
        for i, v in enumerate((x, a, b)):
            if hasattr(v, "is_output"):
                link(v, r.inputs[i])
            else:
                r.inputs[i].default_value = v
        return r.outputs[0]

    def split(v):
        x = n.new("ShaderNodeSeparateXYZ")
        link(v, x.inputs[0])
        return x.outputs[:]

    def read(sheet, u, v):
        c, t = n.new("ShaderNodeCombineXYZ"), n.new("ShaderNodeTexImage")
        link(u, c.inputs[0])
        link(v, c.inputs[1])
        t.image = bpy.data.images.load(os.path.join(REPO, "unreal/BestSlayer/SourceAssets/Usure", sheet + ".png"), check_existing=True)
        t.image.colorspace_settings.name, t.image.alpha_mode = "Non-Color", "CHANNEL_PACKED"   # A de casse.png est une donnée, pas une découpe
        link(c.outputs[0], t.inputs[0])
        return split(t.outputs[0]) + [t.outputs[1]]

    def scale(c, k):
        x = n.new("ShaderNodeVectorMath")
        x.operation = "SCALE"
        link(c, x.inputs[0])
        link(k, x.inputs["Scale"])
        return x.outputs[0]

    def mix(t, a, b, mode="MIX"):
        x = n.new("ShaderNodeMix")
        x.data_type, x.blend_type = "RGBA", mode
        for i, v in ((0, t), (6, a), (7, b)):
            if hasattr(v, "is_output"):
                link(v, x.inputs[i])
            else:
                x.inputs[i].default_value = v if i == 0 else (*v, 1)
        return x.outputs[2]

    geo = n.new("ShaderNodeNewGeometry")
    x, y, z = split(geo.outputs["Position"])
    up = split(geo.outputs["Normal"])[2]
    G = (x, z, mul(y, -1.0))   # est, haut, sud

    def slow(k, o):
        a, b, c = (add(mul(v, k), o) for v in G)
        one = m("SINE", add(mul(a, 1.7), mul(1.3, m("SINE", add(mul(b, 1.1), mul(c, 0.9))))))
        two = m("SINE", add(add(mul(c, 1.9), mul(1.4, m("SINE", sub(mul(a, 1.3), mul(b, 0.7))))), 2.1))
        return add(0.5, add(mul(one, 0.25), mul(two, 0.25)))

    stone, iron = spec.get("abime", (0.0, 0.0))
    metal, floor = spec["metal"], name == "Floor"
    lum = n.new("ShaderNodeRGBToBW")
    link(color, lum.inputs[0])
    u, v, _ = split(uv)
    flat = step(0.70, 0.72, m("ABSOLUTE", up))
    if stone > 0:
        zone = add(0.42, step(0.28, 0.56, slow(0.50, 1.7))) if floor else mul(stone, add(0.45, step(0.30, 0.60, slow(0.75, 0.0))))
        zone = m("MINIMUM", zone, 1.0)
        per_m, fresh = (0.17, 1.60) if floor else (0.19, 1.55)
        r, g, b, _ = read("relief", mul(u, per_m), mul(v, per_m))
        deep = m("MAXIMUM", sub(1.0, mul(2.0, b)), 0.0)
        edge = m("MAXIMUM", sub(1.0, zone), 0.3)
        crack = m("MAXIMUM", step(edge, add(edge, 0.30), deep), mul(mul(m("MINIMUM", deep, 0.3), 1.1), step(0.0, 0.5, zone)))
        chip = step(sub(1.15, zone), sub(1.30, zone), sub(mul(2.0, b), 1.0))
        k = step(0.0, 0.45, zone)
        px, py = mul(sub(mul(r, 2.0), 1.0), k), mul(sub(1.0, mul(g, 2.0)), k)
        plage = slow(0.23, 4.0)
        t = read("taches", mul(u, 0.14), mul(v, 0.14))
        s = 0.65 if floor else 0.6
        grease, dry = mul(step(0.50, 0.75, t[2]), step(0.45, 0.65, plage)), mul(sub(1.0, step(0.20, 0.44, t[2])), sub(1.0, step(0.35, 0.55, plage)))
        ground = mul(sub(1.0, mul(s, grease)), add(1.0, mul(0.8 * s, dry)))
        rough = add(rough, mul(flat, sub(mul(0.10, dry), mul(0.14, grease))))
        wide = read("taches", add(mul(u, 0.085), 0.37), sub(mul(v, 0.060), 0.37))[0]
        run = m("MINIMUM", mul(m("MAXIMUM", mul(read("taches", mul(u, 0.24), mul(v, 0.17))[0], step(0.35, 0.70, plage)), mul(0.85, wide)), 0.0 if floor else 1.1), 1.0)
        color = mix(flat, mix(run, color, mix(1.0, color, (0.36, 0.33, 0.30), "MULTIPLY")), scale(color, ground))
        half = mix(0.5, color, lum.outputs[0])
        color = mix(chip, color, scale(half, m("ADD", fresh, 0.0)))
        rim = mul(mul(step(0.12, 0.45, m("SQRT", add(mul(px, px), mul(py, py)))), sub(1.0, crack)), sub(1.0, mul(0.6, chip)))
        color = mix(mul(0.75, rim), color, scale(mix(0.5, color, lum.outputs[0]), m("ADD", 1.45, 0.0)))
        color = scale(color, sub(1.0, mul(0.86 if floor else 0.82, crack)))
        # usure.HLSL > casser : plaques parties, gravats au fond
        if floor:
            far = m("SQRT", add(mul(G[0], G[0]), mul(G[2], G[2])))
            torn, per_m = add(0.22, mul(mul(0.78, step(2.0, 5.5, far)), step(0.30, 0.52, slow(0.33, 2.6)))), 1 / 9.0
        else:
            torn, per_m = mul(stone, add(0.10, mul(0.90, step(0.42, 0.66, slow(0.40, 5.0))))), 1 / 9.0
        cr, cg, cb, ca = read("casse", add(mul(u, per_m), 0.60 if floor else 0.0), sub(mul(v, per_m), 0.21 if floor else 0.0))
        gr, gg, gb, _ = read("gravats", mul(u, 0.42), mul(v, 0.42))
        k = step(0.25, 0.55, torn)
        bed = mul(step(0.50, 0.80, cb), k)
        tone = mul(mul(add(1.0, mul(k, sub(mul(2.0, ca), 1.0))), add(1.0, mul(bed, sub(add(0.25, mul(1.3, gb)), 1.0)))), add(1.0, mul(mul(mul(0.16, k), step(0.15, 0.38, cb)), sub(1.0, bed))))
        tone = mul(tone, add(1.0, mul(mul(0.24, sub(mul(2.0, gb), 1.0)), sub(1.0, bed))))
        part = add(0.16, mul(0.84, bed))
        color = scale(mix(bed, color, scale(mix(0.6, color, lum.outputs[0]), m("ADD", 0.60 if floor else 0.80, 0.0))), tone)
        keep = sub(1.0, bed)
        px = add(mul(px, keep), add(mul(k, sub(mul(2.0, cr), 1.0)), mul(part, sub(mul(2.0, gr), 1.0))))
        py = add(mul(py, keep), add(mul(k, sub(1.0, mul(2.0, cg))), mul(part, sub(1.0, mul(2.0, gg)))))
        if floor:
            px, py = mul(px, 1.5), mul(py, 1.5)   # relief=1.5 ; les fissures y passent aussi, à peine plus creusées qu'en jeu
        wear = m("MAXIMUM", m("MAXIMUM", crack, chip), bed)
        rough = add(mul(rough, sub(1.0, wear)), mul(0.93, wear))
        if not floor:
            foot = mul(sub(1.0, step(0.0, 1.0, add(G[1], mul(0.7, sub(slow(1.9, 0.0), 0.5))))), sub(1.0, flat))
            color = mix(foot, color, mix(1.0, color, (0.50, 0.49, 0.44), "MULTIPLY"))
        bend = n.new("ShaderNodeCombineXYZ")
        a, b, c = split(normal)
        link(add(a, mul(px, 0.7)), bend.inputs[0])
        link(add(b, mul(py, 0.7)), bend.inputs[1])
        link(c, bend.inputs[2])
        normal = bend.outputs[0]
    if iron > 0:
        zone = m("MINIMUM", mul(iron, add(0.25, mul(0.75, step(0.35, 0.65, slow(1.1, 0.0))))), 1.0)
        rust = step(sub(1.0, zone), sub(1.25, zone), read("taches", mul(u, 0.62), mul(v, 0.62))[1])
        color = mix(rust, color, scale(mix(1.0, (0.68, 0.41, 0.27), (1.0, 1.0, 1.0), "MULTIPLY"), add(mul(0.35, lum.outputs[0]), 0.035)))
        rough = add(mul(rough, sub(1.0, rust)), mul(0.95, rust))
        metal = mul(sub(1.0, rust), spec["metal"])
    return color, rough, normal, metal


def material(name, spec):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    n, link = mat.node_tree.nodes, mat.node_tree.links.new
    bsdf = n["Principled BSDF"]
    if spec is None:
        # BSMenuHubActor.cpp > Looks : teinte et force de M_Orb (additive, non éclairée) ; 0 = matière mate
        hexa, force = {"Flame": ("#ff7612", 0.24), "Core": ("#ffbc46", 0.4), "Cold": ("#7ecedc", 1.4), "Far": ("#2c3646", 0.0), "Void": ("#030408", 0.0)}[name]
        if force > 0:
            glow, clear, both = n.new("ShaderNodeEmission"), n.new("ShaderNodeBsdfTransparent"), n.new("ShaderNodeAddShader")
            glow.inputs[0].default_value, glow.inputs[1].default_value = (*linear(hexa), 1), force
            link(glow.outputs[0], both.inputs[0])
            link(clear.outputs[0], both.inputs[1])
            link(both.outputs[0], n["Material Output"].inputs[0])
        else:
            bsdf.inputs["Base Color"].default_value = (*linear(hexa), 1)
            bsdf.inputs["Roughness"].default_value = 0.9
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
    rough = n.new("ShaderNodeMapRange")
    rough.inputs["To Min"].default_value, rough.inputs["To Max"].default_value = spec["rugosite"]
    link(image("rough", True), rough.inputs[0])
    normal = n.new("ShaderNodeNormalMap")
    normal.inputs["Strength"].default_value = spec["relief"]
    out, matte, slope, metal = usure(mat, name, spec, uv.outputs[0], out, rough.outputs[0], image("normal", True)) if any(spec.get("abime", ())) and "BS_SANS_USURE" not in os.environ \
        else (out, rough.outputs[0], image("normal", True), spec["metal"])
    link(out, bsdf.inputs["Base Color"])
    link(matte, bsdf.inputs["Roughness"])
    if hasattr(metal, "is_output"):
        link(metal, bsdf.inputs["Metallic"])
    else:
        bsdf.inputs["Metallic"].default_value = metal
    link(slope, normal.inputs["Color"])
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


TONGUE_SHEETS = ["unreal/BestSlayer/Data/hub_textures/flammes/hub_fire", "unreal/BestSlayer/Data/hub_textures/flammes/hub_candle", "unreal/BestSlayer/Data/hub_textures/flammes/hub_ember", "unreal/BestSlayer/Data/hub_textures/flammes/hub_fire"]
ADD_LOOKS, GAIN = {2: (0.45, 0.0), 3: (0.55, 0.3)}, 1.5   # braises et flammes d'ouvrage : M_AaaFlipAdd (froid, blanc)
COVER, CORE, FIRE_GAIN = 0.92, 0.95, 0.95   # feu : M_AaaFlipFire
PLACED = {"depart": (0.0, 0.0, 6.0), "mannequin": (-7.3, 0.0, -4.3)}


def put_glb(path, at, yaw, lean, loaded={}):
    """Meuble de hub_props.py posé comme PutProp : avant vers +z de Godot quand yaw = 0."""
    if not os.path.exists(path):
        print("ATTENTION : modèle absent", path)
        return
    if path not in loaded:
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=path)
        loaded[path] = [(o.data, o.matrix_world.copy()) for o in set(bpy.data.objects) - before if o.type == "MESH"]
        for o in set(bpy.data.objects) - before:
            bpy.data.objects.remove(o)
        for mesh, _ in loaded[path]:
            for m in mesh.materials:
                NAMES.append(m.name)   # la brume s'applique aussi aux meubles
    place = Matrix.Translation(to_blender(at)) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Rotation(math.radians(-lean), 4, "X")
    for mesh, local in loaded[path]:
        o = bpy.data.objects.new(mesh.name, mesh)
        o.matrix_world = place @ local
        bpy.context.collection.objects.link(o)


def flash(at):
    """ABSMenuHubDummy::Tick au premier instant du coup : surcouche M_Orb (0,05) et lampe de 17 cd devant la cible."""
    for mat in {m for o in bpy.data.objects if o.type == "MESH" and "mannequin" in o.name for m in o.data.materials}:
        n, link = mat.node_tree.nodes, mat.node_tree.links.new
        out = n["Material Output"].inputs[0]
        glow, both = n.new("ShaderNodeEmission"), n.new("ShaderNodeAddShader")
        glow.inputs[0].default_value, glow.inputs[1].default_value = (1.0, 0.86, 0.74, 1), 0.05
        link(out.links[0].from_socket, both.inputs[0])
        link(glow.outputs[0], both.inputs[1])
        link(both.outputs[0], out)
    lamp = bpy.data.lights.new("eclair", "POINT")
    lamp.color, lamp.energy, lamp.use_shadow = (1.0, 0.86, 0.6), 17 * 4 * math.pi, False
    o = bpy.data.objects.new("eclair", lamp)
    o.location = to_blender((at[0], 1.40, at[2] + 0.75))
    bpy.context.collection.objects.link(o)


def tongue_material(sheet, frame, energy, alpha, tint):
    """FLIP_ADD de setup_aaa_materials.py : R = chaleur, G = ordre d'effacement, A = masse, deux images fondues."""
    mat = bpy.data.materials.new("flamme")
    mat.use_nodes = True
    n, link = mat.node_tree.nodes, mat.node_tree.links.new
    uv = n.new("ShaderNodeUVMap").outputs[0]
    path = os.path.join(REPO, TONGUE_SHEETS[sheet] + ".png")
    img = bpy.data.images.load(path, check_existing=True)
    img.colorspace_settings.name = "Non-Color"
    img.alpha_mode = "CHANNEL_PACKED"

    def m(op, *args):
        x = n.new("ShaderNodeMath")
        x.operation = op
        for i, a in enumerate(args):
            if hasattr(a, "is_output"):
                link(a, x.inputs[i])
            else:
                x.inputs[i].default_value = a
        return x.outputs[0]

    def step(a, b, x):
        t = m("MINIMUM", m("MAXIMUM", m("DIVIDE", m("SUBTRACT", x, a), b - a), 0.0), 1.0)
        return m("MULTIPLY", m("MULTIPLY", t, t), m("SUBTRACT", 3.0, m("MULTIPLY", 2.0, t)))

    reads = []
    for i in (0, 1):
        f = min(63, int(frame) + i)
        cell = n.new("ShaderNodeMapping")
        cell.inputs["Scale"].default_value = (1 / 8, 1 / 8, 1)
        cell.inputs["Location"].default_value = ((f % 8) / 8, 1 - (f // 8 + 1) / 8, 0)
        link(uv, cell.inputs[0])
        tex = n.new("ShaderNodeTexImage")
        tex.image = img
        link(cell.outputs[0], tex.inputs[0])
        rgb = n.new("ShaderNodeSeparateColor")
        link(tex.outputs[0], rgb.inputs[0])
        reads.append((rgb.outputs[0], rgb.outputs[1], tex.outputs[1]))
    k = frame - int(frame)
    heat, order, mass = (m("ADD", m("MULTIPLY", a, 1 - k), m("MULTIPLY", b, k)) for a, b in zip(*reads))
    dens = m("MULTIPLY", mass, step(0.0, 0.18, m("ADD", m("ADD", m("MULTIPLY", order, 0.6), m("MULTIPLY", mass, 0.4)), 0.001)))
    added, cold_white = sheet in ADD_LOOKS, ADD_LOOKS.get(sheet, (0.0, 0.0))
    warm, white = step(0.0, 0.6, heat), m("MULTIPLY", step(0.65, 1.0, heat), cold_white[1])
    color = n.new("ShaderNodeCombineColor")
    for i, c in enumerate(tint):
        if added:
            base = m("ADD", c * cold_white[0], m("MULTIPLY", warm, c * (1 - cold_white[0])))
            link(m("ADD", m("MULTIPLY", base, m("SUBTRACT", 1.0, white)), white), color.inputs[i])
        else:   # FLIP_FIRE
            low, c, core = c * (0.55, 0.42, 0.10)[i], c * (0.95, 1.30, 0.30)[i], m("MULTIPLY", step(0.45, 1.0, heat), CORE)
            base = m("ADD", low, m("MULTIPLY", step(0.0, 0.50, heat), c - low))
            link(m("ADD", m("MULTIPLY", base, m("SUBTRACT", 1.0, core)), m("MULTIPLY", core, (1.25, 0.72, 0.10)[i])), color.inputs[i])
    glow, clear, both = n.new("ShaderNodeEmission"), n.new("ShaderNodeBsdfTransparent"), n.new("ShaderNodeAddShader")
    link(color.outputs[0], glow.inputs[0])
    link(m("MULTIPLY", dens, energy * (GAIN if added else FIRE_GAIN) * alpha), glow.inputs[1])
    link(glow.outputs[0], both.inputs[0])
    link(clear.outputs[0], both.inputs[1])
    if not added:
        left = n.new("ShaderNodeCombineColor")
        for i in range(3):
            link(m("SUBTRACT", 1.0, m("MINIMUM", m("MULTIPLY", dens, alpha * energy * COVER), 1.0)), left.inputs[i])
        link(left.outputs[0], clear.inputs[0])
    link(both.outputs[0], n["Material Output"].inputs[0])
    return mat


def tongue(v, eye):
    """ABSMenuHubActor::TickTongues : quadrilatère debout, tourné vers l'œil."""
    foot = to_blender(v[1:4])
    to = eye - foot
    to.z = 0
    to.normalize()
    side = Vector((-to.y, to.x, 0)) * (v[5] * 0.5)
    low, up = foot - Vector((0, 0, v[4] * 0.02)), Vector((0, 0, v[4]))
    mesh = bpy.data.meshes.new("flamme")
    mesh.from_pydata([low - side, low + side, low + side + up, low - side + up], [], [[0, 1, 2, 3]])
    layer = mesh.uv_layers.new(name="UVMap")
    for i, uv in enumerate(((0.008, 0.008), (0.992, 0.008), (0.992, 0.992), (0.008, 0.992))):
        layer.data[i].uv = uv
    mesh.materials.append(tongue_material(int(v[0]), v[6], v[7], v[8], v[9:12]))
    o = bpy.data.objects.new("flamme", mesh)
    o.visible_shadow = o.visible_diffuse = o.visible_glossy = False
    bpy.context.collection.objects.link(o)


def sky(scene, v):
    """Nuit de FBSHubNightLook : lune, dégradé, nuages, étoiles, lumière du ciel et brume (exposition rendue)."""
    colors = [tuple(v[3 + 3 * i:6 + 3 * i]) for i in range(9)]
    moon_c, zenith, horizon, ground, lit, shade, glow, lower, mist = colors
    aim = to_blender(v[30:33]).normalized()
    lux, stars, skylight, density, fog_max, exposure = v[33:39]
    rx, ry = math.radians(v[0]), math.radians(v[1])
    beam = to_blender((-math.cos(rx) * math.sin(ry), math.sin(rx), -math.cos(rx) * math.cos(ry)))
    sun = bpy.data.lights.new("lune", "SUN")
    sun.energy, sun.color, sun.angle = lux, [c ** 2.2 for c in moon_c], math.radians(0.9)
    moon = bpy.data.objects.new("lune", sun)
    moon.rotation_euler = beam.to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(moon)
    world = bpy.data.worlds.new("ciel")
    world.use_nodes = True
    n, link = world.node_tree.nodes, world.node_tree.links.new

    def node(kind, *args, **props):
        x = n.new("ShaderNode" + kind)
        for k, value in props.items():
            setattr(x, k, value)
        for i, a in enumerate(args):
            if a is None:
                continue
            if hasattr(a, "is_output"):
                link(a, x.inputs[i])
            else:
                x.inputs[i].default_value = a
        return x.outputs[0]

    def math_(op, *args):
        return node("Math", *args, operation=op)

    def blend(k, a, b, mode="MIX"):
        return node("MixRGB", k, a if hasattr(a, "is_output") else (*a, 1), b if hasattr(b, "is_output") else (*b, 1), blend_type=mode)

    ray = n.new("ShaderNodeTexCoord").outputs["Generated"]
    split = n.new("ShaderNodeSeparateXYZ")
    link(ray, split.inputs[0])
    up = split.outputs[2]
    col = blend(math_("POWER", node("Clamp", up), 0.5), horizon, zenith)
    flat = math_("DIVIDE", 0.55, math_("ADD", math_("MAXIMUM", up, 0.0), 0.12))
    plan = n.new("ShaderNodeVectorMath")
    plan.operation = "SCALE"
    link(ray, plan.inputs[0])
    link(flat, plan.inputs["Scale"])
    cloud = n.new("ShaderNodeTexNoise")
    cloud.inputs["Scale"].default_value, cloud.inputs["Detail"].default_value = 1.6, 7.0
    link(plan.outputs[0], cloud.inputs["Vector"])
    ramp = n.new("ShaderNodeMapRange")
    ramp.interpolation_type = "SMOOTHSTEP"
    for i, x in enumerate((None, 0.5, 0.68, 0.0, 0.85)):
        if x is not None:
            ramp.inputs[i].default_value = x
    link(cloud.outputs[0], ramp.inputs[0])
    cover = math_("MULTIPLY", ramp.outputs[0], node("Clamp", math_("MULTIPLY", up, 9.0)))
    toward = n.new("ShaderNodeVectorMath")
    toward.operation = "DOT_PRODUCT"
    link(ray, toward.inputs[0])
    toward.inputs[1].default_value = aim
    near = math_("MAXIMUM", toward.outputs["Value"], 0.0)
    puff = blend(node("Clamp", math_("MULTIPLY", math_("POWER", near, 5.0), 0.9)), shade, lit)
    cells = n.new("ShaderNodeTexVoronoi")
    cells.inputs["Scale"].default_value = 70.0
    link(ray, cells.inputs["Vector"])
    hue = n.new("ShaderNodeSeparateColor")
    link(cells.outputs["Color"], hue.inputs[0])
    star = math_("MULTIPLY", math_("LESS_THAN", cells.outputs["Distance"], 0.045), math_("GREATER_THAN", hue.outputs[0], 0.8))
    star = math_("MULTIPLY", star, math_("MULTIPLY", hue.outputs[1], stars))
    col = blend(math_("MULTIPLY", star, node("Clamp", math_("MULTIPLY", up, 4.0))), col, (0.85, 0.9, 1.0), "ADD")
    col = blend(cover, col, puff)
    veil = math_("SUBTRACT", 1.0, math_("MULTIPLY", cover, 0.85))
    disc = math_("MULTIPLY", math_("POWER", near, 3500.0), 2.4)
    col = blend(math_("MULTIPLY", math_("ADD", disc, math_("MULTIPLY", math_("POWER", near, 8.0), 0.12)), veil), col, glow, "ADD")
    col = blend(node("Clamp", math_("MULTIPLY", up, -4.0)), col, ground)
    # La caméra voit le ciel ; la scène en reçoit la lumière multipliée par la SkyLight
    path = n.new("ShaderNodeLightPath").outputs["Is Camera Ray"]
    ambient = blend(node("Clamp", math_("MULTIPLY", up, -8.0)), col, lower)
    back = n["Background"]
    link(blend(path, ambient, col), back.inputs[0])
    link(math_("ADD", math_("MULTIPLY", path, 1.0 - skylight), skylight), back.inputs[1])
    scene.world = world
    # Brouillard exponentiel d'Unreal : densité / 1000 par cm
    for mat in bpy.data.materials:
        if not mat.use_nodes or mat.name not in NAMES or mat.name in ("Flame", "Core", "Cold"):
            continue
        mn, ml = mat.node_tree.nodes, mat.node_tree.links.new
        out = mn["Material Output"].inputs[0]
        view, fade, cap, haze, mix = (mn.new("ShaderNode" + k) for k in ("CameraData", "Math", "Math", "Emission", "MixShader"))
        fade.operation, cap.operation = "POWER", "MINIMUM"
        fade.inputs[0].default_value = math.exp(-density * 0.1)
        ml(view.outputs["View Distance"], fade.inputs[1])
        less = mn.new("ShaderNodeMath")
        less.operation = "SUBTRACT"
        less.inputs[0].default_value = 1.0
        ml(fade.outputs[0], less.inputs[1])
        ml(less.outputs[0], cap.inputs[0])
        cap.inputs[1].default_value = fog_max
        haze.inputs[0].default_value = (*mist, 1)
        ml(cap.outputs[0], mix.inputs[0])
        ml(out.links[0].from_socket, mix.inputs[1])
        ml(haze.outputs[0], mix.inputs[2])
        ml(mix.outputs[0], out)
    return exposure


def main():
    source, target = sys.argv[1], sys.argv[2]
    view = sys.argv[3] if len(sys.argv) > 3 else "depart"
    bpy.ops.wm.read_factory_settings(use_empty=True)
    with open(os.path.join(REPO, "unreal", "BestSlayer", "Data", "hub_materials.json"), encoding="utf-8") as f:
        config = json.load(f)
    faces, night = {}, None
    for line in open(source, encoding="utf-8"):
        parts = line.split()
        if parts[0] == "stamp":
            continue
        if parts[0] == "p":
            v = [float(x) for x in parts[2:]]
            if parts[1] == "hub_mannequin":
                dummy = v[:3]
            put_glb(os.path.join(HERE, "props", parts[1] + ".glb"), v[:3], v[3], v[4])
            continue
        v = [float(x) for x in parts[1:]]
        if parts[0] == "night":
            night = v
        elif parts[0] == "t":
            tongue(v, to_blender(VIEWS[view][0]))
        elif parts[0] == "f":
            q = [v[i:i + 3] for i in (1, 4, 7, 10)]
            faces.setdefault(NAMES[int(v[0])], []).append((q[:3] if q[2] == q[3] else q, v[13]))
        else:
            lamp = bpy.data.lights.new("lampe", "POINT")
            lamp.color = [c ** 2.2 for c in v[3:6]]
            lamp.energy = v[6] * CD_PER_ENERGY * 4 * math.pi
            lamp.use_shadow = v[8] > 0  # FBSMenuHubLight::bShadow
            lamp.shadow_soft_size = 0.05
            lamp.cutoff_distance = v[7]
            lamp.use_custom_distance = True
            o = bpy.data.objects.new("lampe", lamp)
            o.location = to_blender(v[:3])
            bpy.context.collection.objects.link(o)
    for name, polys in faces.items():
        verts, index, uvs = [], [], []
        for poly, seed in polys:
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
            uvs.extend((u + seed, v - (seed * 7.31) % 12.0) for u, v in flat)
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
        place = PLACED.get(view, (0.0, 0.0, 6.0))
        for o in set(bpy.data.objects) - before:
            if o.parent is None:
                o.matrix_world = Matrix.Translation(to_blender(place)) @ Matrix.Rotation(math.pi, 4, "Z") @ o.matrix_world
    scene = bpy.context.scene
    if view == "eclair2m":
        flash(dummy)
    exposure = sky(scene, night)
    cam = bpy.data.cameras.new("cam")
    cam.angle = math.radians(70)
    eye = bpy.data.objects.new("cam", cam)
    at, look = VIEWS[view]
    eye.location = to_blender(at)
    eye.rotation_euler = (to_blender(look) - eye.location).to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(eye)
    scene.camera = eye
    scene.render.engine = "CYCLES"
    draft = float(os.environ.get("BS_HUB_DRAFT", "1"))   # 0,5 : moitié de la taille, un quart des échantillons
    scene.cycles.samples = max(8, int(48 * draft * draft))
    scene.cycles.transparent_max_bounces = 64   # flammes superposées
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = int(1280 * draft), int(720 * draft)
    # Khronos PBR Neutral garde la teinte des feux, comme la courbe filmique d'Unreal ; AgX les tirait vers le saumon
    scene.view_settings.view_transform = "Khronos PBR Neutral"
    scene.view_settings.exposure = exposure
    scene.render.filepath = os.path.abspath(target)
    bpy.ops.render.render(write_still=True)


main()
