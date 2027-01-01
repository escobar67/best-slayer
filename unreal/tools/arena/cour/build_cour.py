"""Textures, matières et cartes de la Cour des Astres Morts et de l'observatoire (Python de l'éditeur Unreal).

Lancer (éditeur fermé) :
  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/arena/cour/build_cour.py" -unattended -stdout

Fait, sans rien demander :
 1. importe la pierre, le bruit et les dalles scannées du jeu dans /Game/BestSlayer/Textures/cour ;
 2. porte les shaders du jeu (arena_stone, arena_floor, arena_ciel, nebuleuse, arena_decor_flat) en matières maîtres
    M_Cour_* (nœuds HLSL) et crée les instances MI_Cour_<Nuit|Jour|Obs>_* lues par ABSCourArenaActor, réglées d'après
    arena_layout.json, arena_waves.json, arena_grade.json et Data/arena_render_cour.json ;
 3. crée (ou refait) les cartes L_Cour, L_CourJour et L_AstresMorts.
Rapport : BestSlayer/Saved/cour-build.json. Vérification sans moteur : python3 check_cour.py (même dossier) ; images :
python3 preview_hlsl.py (le HLSL de ce fichier, exécuté pixel par pixel sur le vrai décor).
"""
import json
import math
import os
import sys

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.dirname(TOOLS), os.path.join(os.path.dirname(TOOLS), "usure")]
import decor_saturation  # noqa: E402 — module voisin
import usure  # noqa: E402 — fissures, éclats, rouille et coulures communs aux arènes

REPO = os.path.normpath(os.path.join(TOOLS, "..", "..", "..", ".."))
PROJECT = os.path.join(REPO, "unreal", "BestSlayer")
DATA = os.path.join(REPO, "assets", "data")
REPORT = os.path.join(PROJECT, "Saved", "cour-build.json")

TEX_ROOT = "/Game/BestSlayer/Textures/cour"
COUR_ROOT = "/Game/BestSlayer/Arena/Cour"
# carte Unreal, identifiant d'arène
MAPS = (("L_Cour", "cour"), ("L_CourJour", "cour_jour"), ("L_AstresMorts", "astres_morts"))

tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
report = {"textures": [], "materials": [], "maps": [], "warnings": [], "errors": []}

F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
GREY = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
COLOR = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
LINEAR = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
NORMAL = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
MP = unreal.MaterialProperty


def lin(channel):
    return channel / 12.92 if channel <= 0.04045 else ((channel + 0.055) / 1.055) ** 2.4


def rgb(value):
    """« #RRGGBB » ou (r, g, b) sRGB de 0 à 1 → triplet linéaire."""
    if isinstance(value, str):
        h = value.lstrip("#")
        value = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    return tuple(lin(c) for c in value[:3])


def color(value):
    r, g, b = rgb(value)
    return unreal.LinearColor(r, g, b, 1.0)


# --------------------------------------------------------------------------------------------------------------------
# Textures : (fichier du jeu, sRGB, sorte)
# --------------------------------------------------------------------------------------------------------------------
TEXTURES = {
    "PierreA": ("arena/pierre_albedo.png", "color"), "PierreN": ("arena/pierre_normal.png", "normal"), "PierreR": ("arena/pierre_rough.png", "grey"),
    "Bruit": ("arena/macro.png", "linear"),
    "SolA": ("pbr/sol_dalles_cour/albedo.jpg", "color"), "SolN": ("pbr/sol_dalles_cour/normal.jpg", "normal"),
    "SolR": ("pbr/sol_dalles_cour/rough.jpg", "grey"), "SolO": ("pbr/sol_dalles_cour/ao.jpg", "grey"), "SolH": ("pbr/sol_dalles_cour/height.jpg", "grey"),
    "GrainA": ("pbr/pierre_grain/albedo.jpg", "color"), "GrainN": ("pbr/pierre_grain/normal.jpg", "normal"),   # pierre nue des dalles saines
}
SAMPLERS = {"color": COLOR, "normal": NORMAL, "grey": GREY, "linear": LINEAR}
textures = {}


def import_textures():
    kinds = unreal.TextureCompressionSettings
    settings = {"color": kinds.TC_DEFAULT, "normal": kinds.TC_NORMALMAP, "grey": kinds.TC_GRAYSCALE, "linear": kinds.TC_DEFAULT}
    for key, (path, kind) in TEXTURES.items():
        source = os.path.join(REPO, "assets", "textures", *path.split("/"))
        name = "T_Cour_" + key
        if not os.path.exists(source):
            report["errors"].append("texture absente : " + source)
            continue
        task = unreal.AssetImportTask()
        for prop, value in (("filename", source), ("destination_path", TEX_ROOT), ("destination_name", name),
                            ("automated", True), ("replace_existing", True), ("save", False)):
            task.set_editor_property(prop, value)
        tools.import_asset_tasks([task])
        tex = unreal.load_asset("{}/{}".format(TEX_ROOT, name))
        if tex is None:
            report["errors"].append("import en échec : " + source)
            continue
        tex.set_editor_property("srgb", kind == "color")
        tex.set_editor_property("compression_settings", settings[kind])
        if kind == "normal":
            tex.set_editor_property("flip_green_channel", True)   # OpenGL (Y+) → DirectX
        eal.save_loaded_asset(tex)
        textures[key] = tex
        report["textures"].append(tex.get_path_name())


# --------------------------------------------------------------------------------------------------------------------
# Outils de matières
# --------------------------------------------------------------------------------------------------------------------
def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def fresh_material(name):
    path = "{}/{}".format(COUR_ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, COUR_ROOT, unreal.Material, unreal.MaterialFactoryNew())


def optional_property(obj, name, value):
    """Propriété dont le nom dépend de la version du moteur : son absence est notée, pas bloquante."""
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as error:
        report["warnings"].append("{} : {} non réglé ({})".format(obj.get_name(), name, error))
        return False


def link(source, out, target, pin):
    """Branche deux nœuds ; un refus du moteur (nom de broche changé) devient une erreur du rapport."""
    if not mel.connect_material_expressions(source, out, target, pin):
        report["errors"].append("{} : broche {} non branchée".format(target.get_name(), pin or "par défaut"))


def result(source, prop):
    """Branche un nœud sur une sortie de la matière."""
    if not mel.connect_material_property(source, "", prop):
        report["errors"].append("{} : sortie {} non branchée".format(source.get_name(), prop))


def custom(mat, desc, code, inputs, output, x, y):
    """Nœud HLSL. inputs = [(nom, expression, sortie)] ; une texture « T » se lit avec T et TSampler."""
    e = expr(mat, unreal.MaterialExpressionCustom, x, y)
    e.set_editor_property("description", desc)
    e.set_editor_property("code", code)
    e.set_editor_property("output_type", output)
    pins = []
    for name, _, _ in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    e.set_editor_property("inputs", pins)
    for name, source, out in inputs:
        if not mel.connect_material_expressions(source, out, e, name):
            report["errors"].append("{} : entrée {} non branchée".format(desc, name))
    return e


def channel(mat, source, name, x, y):
    m = expr(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        m.set_editor_property(c, c == name)
    link(source, "", m, "")
    return m


def turned(mat, source, start, end, x, y):
    """Vecteur changé de repère : WORLD, LOCAL ou VIEW."""
    t = expr(mat, unreal.MaterialExpressionTransform, x, y)
    t.set_editor_property("transform_source_type", getattr(unreal.MaterialVectorCoordTransformSource, "TRANSFORMSOURCE_" + start))
    t.set_editor_property("transform_type", getattr(unreal.MaterialVectorCoordTransform, "TRANSFORM_" + end))
    if source is not None:
        link(source, "", t, "")
    return t


def finish(mat):
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())
    return mat


def make_instance(name, parent, scalars=None, vectors=None):
    path = "{}/MI_Cour_{}".format(COUR_ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = tools.create_asset("MI_Cour_" + name, COUR_ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    for key, value in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, key, float(value))
    for key, value in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, key, color(value) if isinstance(value, (str, tuple, list)) else value)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    report["materials"].append(mi.get_path_name())
    return mi


def parameters(mat, scalars, vectors, maps):
    """Broches des paramètres : chaque nom devient une variable du HLSL."""
    inputs = []
    for i, (pin, key) in enumerate((maps or {}).items()):
        t = expr(mat, unreal.MaterialExpressionTextureObjectParameter, -1400, 100 + i * 180)
        t.set_editor_property("parameter_name", key)
        t.set_editor_property("texture", textures.get(key))
        t.set_editor_property("sampler_type", SAMPLERS[TEXTURES[key][1]])
        inputs.append((pin, t, ""))
    for i, (key, value) in enumerate((scalars or {}).items()):
        s = expr(mat, unreal.MaterialExpressionScalarParameter, -1000, -400 + i * 90)
        s.set_editor_property("parameter_name", key)
        s.set_editor_property("default_value", float(value))
        inputs.append((key, s, ""))
    for i, (key, value) in enumerate((vectors or {}).items()):
        v = expr(mat, unreal.MaterialExpressionVectorParameter, -1000, 700 + i * 200)
        v.set_editor_property("parameter_name", key)
        v.set_editor_property("default_value", color(value))
        inputs.append((key, v, ""))
    return inputs


# --------------------------------------------------------------------------------------------------------------------
# HLSL commun. Tout se calcule dans le repère de Godot, en mètres, attaché à la pièce : G = (est, haut, sud) = (Y, Z, −X) / 100.
# VC : ton de la pierre (r), ouverture au ciel (g), phase ou souplesse (b), taille ou motif (a).
# --------------------------------------------------------------------------------------------------------------------
NOISE = """
struct FRd
{
    float hash(float3 p)
    {
        p = frac(p * 0.3183099 + 0.1);
        p *= 17.0;
        return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
    }
    float noise(float3 x)
    {
        float3 i = floor(x);
        float3 f = frac(x);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(lerp(hash(i), hash(i + float3(1, 0, 0)), f.x), lerp(hash(i + float3(0, 1, 0)), hash(i + float3(1, 1, 0)), f.x), f.y),
            lerp(lerp(hash(i + float3(0, 0, 1)), hash(i + float3(1, 0, 1)), f.x), lerp(hash(i + float3(0, 1, 1)), hash(i + float3(1, 1, 1)), f.x), f.y), f.z);
    }
    float fbm(float3 p)
    {
        float v = 0.0;
        float a = 0.5;
        for (int k = 0; k < 5; k++)
        {
            v += a * noise(p);
            p = p * 2.03 + float3(1.7, 9.2, 3.1);
            a *= 0.5;
        }
        return v;
    }
    float3 toUE(float3 g) { return float3(-g.z, g.x, g.y); }
};
FRd rd;
"""

FRAME = NOISE + usure.HLSL + """
float3 G = float3(Pos.y, Pos.z, -Pos.x) * 0.01;
float3 N = normalize(float3(VN.y, VN.z, -VN.x));
float shade = VC.r;
float open_sky = VC.g;
float3 emit = float3(0.0, 0.0, 0.0);
float ao = 1.0;
"""

OUT = {"couleur": "\ncol = lerp(dot(col, float3(0.2126, 0.7152, 0.0722)).xxx, col, Sat);\nreturn max(col, 0.0);",
       "normale": "\nreturn normalize(VN + rd.toUE(tilt));",
       "matiere": "\nreturn float3(saturate(tex_r), saturate(metal), saturate(spec));",
       "lueur": "\nreturn max(emit, 0.0);",
       "creux": "\nreturn float3(ao, ao, ao) * lerp(0.40, 1.0, open_sky);"}


def surface(name, body, scalars=None, vectors=None, maps=None, uv1=False, time=False, two_sided=False, sway=False, glow=False):
    """
    Matière opaque écrite en HLSL. `body` (après FRAME) définit col, tex_r, tilt, metal, spec ; il peut changer emit et ao.
    Les nœuds partagent le même texte : le compilateur n'évalue qu'une fois ce qu'ils ont en commun.
    """
    mat = fresh_material(name)
    mat.set_editor_property("tangent_space_normal", False)
    mat.set_editor_property("two_sided", two_sided)
    pos = expr(mat, unreal.MaterialExpressionLocalPosition, -1700, -400)
    origins = getattr(unreal, "LocalPositionOrigin", None)
    if origins is None or not optional_property(pos, "local_origin", origins.PRIMITIVE):
        report["warnings"].append(name + " : LocalPositionOrigin absent, repère par défaut du moteur")
    vertex_color = expr(mat, unreal.MaterialExpressionVertexColor, -1700, -200)
    inputs = [("Pos", pos, ""),
              ("VN", turned(mat, expr(mat, unreal.MaterialExpressionVertexNormalWS, -1900, -300), "WORLD", "LOCAL", -1700, -300), ""),
              ("VC", vertex_color, "")]
    clock = expr(mat, unreal.MaterialExpressionTime, -1700, 0) if time or sway else None
    if uv1 or sway:
        uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1700, -100)
        uv.set_editor_property("coordinate_index", 1)
        inputs.append(("Uv", uv, ""))
    # quatrième canal du sommet : la sortie par défaut du nœud s'arrête à RGB
    inputs.append(("VA", vertex_color, "A"))
    if time:
        inputs.append(("TimeS", clock, ""))
    inputs += parameters(mat, dict({"Sat": 1.0}, **(scalars or {})), vectors, maps)
    if "UsureOn" in body:
        inputs += usure.noeuds(unreal, mat, report)
    code = FRAME + body

    def node(kind, y):
        return custom(mat, "{}_{}".format(name, kind), code + OUT[kind], inputs, F3, -400, y)

    result(decor_saturation.fade(mat, node("couleur", -300), report), MP.MP_BASE_COLOR)
    result(turned(mat, node("normale", 0), "LOCAL", "WORLD", -150, 0), MP.MP_NORMAL)
    misc = node("matiere", 300)
    result(channel(mat, misc, "r", -150, 300), MP.MP_ROUGHNESS)
    result(channel(mat, misc, "g", -150, 380), MP.MP_METALLIC)
    result(channel(mat, misc, "b", -150, 460), MP.MP_SPECULAR)
    result(channel(mat, node("creux", 600), "r", -150, 600), MP.MP_AMBIENT_OCCLUSION)
    if glow:
        result(node("lueur", 900), MP.MP_EMISSIVE_COLOR)
    if sway:
        wind = custom(mat, name + "_vent", SWAY, [("Pos", pos, ""), ("VC", vertex_color, ""), ("TimeS", clock, "")], F3, -400, 1200)
        result(wind, MP.MP_WORLD_POSITION_OFFSET)
    return finish(mat)


# Les étoffes respirent : souplesse nulle à l'attache (VC.b), rafale lente qui traverse la cour
SWAY = """
float3 at = Pos * 0.01;
float gust = 0.6 + 0.4 * sin(TimeS * 0.37 + at.x * 0.05);
float wave = sin(TimeS * 1.15 + at.x * 0.21 + at.y * 0.17 - at.z * 0.55) + 0.45 * sin(TimeS * 2.3 + at.x * 0.7 + at.y * 0.9 - at.z * 1.3);
return float3(0.55, 0.8, 0.12) * wave * gust * VC.b * VC.b * 8.0;
"""


# --------------------------------------------------------------------------------------------------------------------
# Corps des matières (portage de assets/shaders/)
# --------------------------------------------------------------------------------------------------------------------
# arena_stone.gdshader : grand appareil triplanaire, suie au pied, mousse, poussière ; en plus : coulures, arête usée, grain
BODY_STONE = """
float3 w = pow(abs(N), 4.0);
w /= (w.x + w.y + w.z);
float2 ux = G.zy / Tile;
float2 uy = G.xz / Tile;
float2 uz = G.xy / Tile;
float3 col = Texture2DSample(A, ASampler, ux).rgb * w.x + Texture2DSample(A, ASampler, uy).rgb * w.y + Texture2DSample(A, ASampler, uz).rgb * w.z;
float tex_r = Texture2DSample(R, RSampler, ux).r * w.x + Texture2DSample(R, RSampler, uy).r * w.y + Texture2DSample(R, RSampler, uz).r * w.z;
float2 nx = Texture2DSample(Nm, NmSampler, ux).xy * 2.0 - 1.0;
float2 ny = Texture2DSample(Nm, NmSampler, uy).xy * 2.0 - 1.0;
float2 nz = Texture2DSample(Nm, NmSampler, uz).xy * 2.0 - 1.0;
float3 tilt = (float3(0, nx.y, nx.x) * w.x + float3(ny.x, 0, ny.y) * w.y + float3(nz.x, nz.y, 0) * w.z) * Relief;
if (Plain > 0.5)
{
    // fûts et anneaux : la photo d'appareil y dessinerait un carrelage ; même teinte, grain taillé, joints modelés
    float grain = rd.fbm(G * 5.0);
    float chisel = rd.noise(G * float3(9.0, 46.0, 9.0));
    col = Texture2DSampleLevel(A, ASampler, ux, 10.0).rgb * (0.72 + 0.5 * grain) * (0.93 + 0.14 * chisel);
    tex_r = 0.86 - 0.12 * grain;
    tilt = (float3(rd.noise(G * 21.0), rd.noise(G * 21.0 + 5.0), rd.noise(G * 21.0 + 9.0)) - 0.5) * 0.3 + float3(0.0, (chisel - 0.5) * 0.22, 0.0);
}
float m_big = Texture2DSample(Mac, MacSampler, G.xz / 31.0 + float2(G.y / 47.0, 0.0)).r;
float m_mid = Texture2DSample(Mac, MacSampler, (G.xy + G.zy) / 13.0).b;
float m_fine = Texture2DSample(Mac, MacSampler, (G.xy + G.zy * float2(1.0, 0.0)) / 2.3).b;
col *= Tint * lerp(0.8, 1.15, m_big) * lerp(0.7, 1.28, shade) * lerp(0.9, 1.1, m_fine);
// chaque bloc sculpté garde sa teinte : gris froid ou calcaire doré selon son ton
col *= lerp(float3(0.95, 0.985, 1.04), float3(1.05, 1.0, 0.93), smoothstep(0.25, 0.75, shade));
float foot = G.y - Base;
float side = 1.0 - abs(N.y);
// coulures de pluie : longues, sombres, seulement sur les faces debout et à ciel ouvert
float streak = Texture2DSample(Mac, MacSampler, float2((G.x + G.z) / 3.7, G.y / 29.0)).g;
float run = smoothstep(0.52, 0.8, streak) * side * open_sky * Weather;
col *= 1.0 - 0.38 * run;
tex_r = lerp(tex_r, 0.72, run * 0.5);
float mossy = smoothstep(0.62, 0.8, m_mid) * (1.0 - smoothstep(0.0, 3.0, foot)) * Moss * 4.0;
col = lerp(col, MOSS_C * Tint, saturate(min(mossy, 0.6)));
col *= lerp(lerp(1.0, 0.55, Weather), 1.0, smoothstep(0.0, 1.6, foot));
col *= 1.0 + Bleach * smoothstep(3.5, 6.0, foot);   // de jour : au-dessus des têtes, la pluie lave et le soleil blanchit la pierre
col = lerp(col, col * 1.35 + 0.02, smoothstep(0.6, 0.95, N.y) * Dust * 4.0 * m_mid);
col *= lerp(0.82, 1.0, open_sky);
// obstacles bas de la cour : dessus et arêtes plus clairs, on les lit à temps en se battant
float inside = 1.0 - smoothstep(Inside, Inside + 1.0, max(abs(G.x), abs(G.z)));
""" + usure.pierre("Abime * lerp(0.95, 0.62, Plain) * (0.50 + 0.50 * smoothstep(0.35, 0.60, usure.lent(G * 0.55)) + 0.60 * smoothstep(1.6, 0.0, foot))", 0.19, 1.40, 0.80, 1.4, "(1.1 * Weather)", 0.35,
                          "float2(frac(shade * 37.31), frac(shade * 71.93))",
                          casse="Abime * lerp(0.9, 0.5, Plain) * (smoothstep(0.42, 0.66, usure.lent(G * 0.43 + 3.0)) + 0.4 * smoothstep(1.4, 0.0, foot))", casse_m=8.0) + """
float bevel = smoothstep(0.15, 0.4, N.y) * (1.0 - smoothstep(0.93, 0.99, N.y));
col *= 1.0 + Edge * (smoothstep(0.35, 0.85, N.y) + bevel) * smoothstep(0.005, 0.06, G.y) * (1.0 - smoothstep(1.5, 2.2, G.y)) * inside;
float metal = 0.0;
float spec = 0.35;
"""

# arena_floor.gdshader : dalles scannées, joints en creux, centre sombre et mat, bords mouillés. Trois échelles, jamais de grille
BODY_FLOOR = """
// dallage taillé : rangs de 1,5 m, dalles de 1,3 à 2,6 m, joints un peu tors. Chaque dalle lit un autre endroit de la photo, tourné d'un
// quart de tour au hasard : ses fissures s'arrêtent à ses joints. Plus d'une dalle sur deux est restée saine.
float2 d_p = G.xz + 0.05 * (float2(rd.noise(float3(G.x * 1.1, 21.0, G.z * 1.1)), rd.noise(float3(G.x * 1.1, 27.0, G.z * 1.1))) - 0.5);
float d_rang = floor(d_p.y / 1.5);
float d_large = lerp(1.3, 2.6, rd.hash(float3(d_rang, 4.0, 1.0)));
float d_x = d_p.x / d_large + 7.0 * rd.hash(float3(d_rang, 9.0, 2.0));
float d_col = floor(d_x);
float3 d_h = float3(rd.hash(float3(d_rang, d_col, 3.0)), rd.hash(float3(d_rang, d_col, 6.0)), rd.hash(float3(d_rang, d_col, 8.0)));
float2 d_c = float2(frac(d_x) - 0.5, frac(d_p.y / 1.5) - 0.5) * float2(d_large, 1.5);   // mètres depuis le centre de la dalle
float2 d_b = 0.5 * float2(d_large, 1.5) - abs(d_c);
float d_bord = min(d_b.x, d_b.y);   // mètres jusqu'au joint
float d_casse = smoothstep(0.50, 0.66, d_h.x + 0.30 * (rd.noise(float3(G.x * 0.16, 33.0, G.z * 0.16)) - 0.5));   // dalles brisées, par foyers
float2 d_cs = d_h.y < 0.25 ? float2(1.0, 0.0) : (d_h.y < 0.5 ? float2(0.0, 1.0) : (d_h.y < 0.75 ? float2(-1.0, 0.0) : float2(0.0, -1.0)));
float2 d_uv = float2(d_cs.x * G.x + d_cs.y * G.z, -d_cs.y * G.x + d_cs.x * G.z);
float2 uv = d_uv / Tile + d_h.yz * 3.0;
float3 tex = Texture2DSample(A, ASampler, uv).rgb;
float3 flat_tone = Texture2DSampleLevel(A, ASampler, uv, 11.0).rgb / max(Texture2DSampleLevel(A, ASampler, uv, 7.0).rgb, 0.01);
float3 col = tex * clamp(flat_tone, 0.7, 1.4) * Tint * Value;
float tex_r = Texture2DSample(R, RSampler, uv).r;
float height = Texture2DSample(Hm, HmSampler, uv).r;
// dalle saine : pierre nue, taillée d'un bloc. La photo du dallage (petits pavés) ne sert plus qu'aux dalles brisées
float2 g_uv = d_uv * 0.40 + d_h.zx * 5.0;
float3 g_tex = Texture2DSample(P, PSampler, g_uv).rgb;
float g_gris = dot(g_tex, float3(0.2126, 0.7152, 0.0722)) / 0.1247;
float d_nue = 1.0 - smoothstep(0.35, 0.65, d_casse);
col = lerp(col, lerp(g_gris.xxx, g_tex / float3(0.1594, 0.1185, 0.0834), 0.35) * float3(0.198, 0.196, 0.171) * lerp(0.95, 1.05, g_gris) * Tint * Value, d_nue);
height = lerp(height, saturate(0.5 * g_gris), d_nue);
tex_r = lerp(tex_r, saturate(0.92 - 0.14 * g_gris), d_nue);
float hollow = lerp(1.0, Texture2DSample(O, OSampler, uv).r, AoStrength);
// joints de la photo : ils ne restent francs que dans une dalle brisée ; ailleurs, un grain de taille
float joint = (1.0 - smoothstep(JointLevel * 0.5, JointLevel, height)) * (1.0 - d_nue);
hollow = lerp(1.0, hollow, 1.0 - d_nue);
// joint taillé, mangé par endroits : il s'ouvre aux angles et sur les bords épaufrés
float d_ronge = 0.012 + 0.050 * smoothstep(0.50, 0.85, rd.fbm(float3(G.x * 2.3, 15.0, G.z * 2.3)) + 0.20 * smoothstep(0.22, 0.0, max(d_b.x, d_b.y)));
float d_joint = 1.0 - smoothstep(d_ronge, d_ronge + 0.014, d_bord);
joint = max(joint, d_joint);
col *= lerp(0.74, 1.26, d_h.z) * lerp(float3(1.03, 1.0, 0.95), float3(0.96, 1.0, 1.05), d_h.y);
col *= 1.0 + 0.30 * smoothstep(d_ronge + 0.05, d_ronge + 0.016, d_bord) * (1.0 - d_joint);   // arête usée, à nu
col *= hollow * lerp(1.0, 1.0 - JointDark, joint);
tex_r = lerp(tex_r, JointRough, joint);
// de jour : sable et poussière tassés dans les joints, débordant un peu sur les bords ; par plages, ailleurs le joint reste vide et noir
float d_sable = Vary * smoothstep(0.36, 0.56, rd.fbm(float3(G.x * 0.55, 17.0, G.z * 0.55)));
d_sable *= max(d_joint, 0.55 * smoothstep(d_ronge + 0.10, d_ronge, d_bord) * smoothstep(0.42, 0.60, rd.fbm(float3(G.x * 7.0, 19.0, G.z * 7.0))));
col = lerp(col, float3(0.30, 0.255, 0.195) * Value * (0.75 + 0.5 * rd.noise(float3(G.x * 60.0, 1.0, G.z * 60.0))), 0.80 * d_sable);
tex_r -= WearPolish * smoothstep(WearLevel, 1.0, height);
float2 tn = lerp(Texture2DSample(Nm, NmSampler, uv).xy * 2.0 - 1.0, (Texture2DSample(Pn, PnSampler, g_uv).xy * 2.0 - 1.0) * 1.3, d_nue);
tn = float2(d_cs.x * tn.x - d_cs.y * tn.y, d_cs.y * tn.x + d_cs.x * tn.y);
// dévers de la dalle, arête arrondie qui plonge dans le joint
tn += (d_h.xy - 0.5) * 0.10 + (d_b.x < d_b.y ? float2(sign(d_c.x), 0.0) : float2(0.0, sign(d_c.y))) * 0.75 * smoothstep(d_ronge + 0.035, d_ronge, d_bord);
float m_big = Texture2DSample(Mac, MacSampler, G.xz / 61.0).r;
float m_mid = Texture2DSample(Mac, MacSampler, G.xz / 23.0 + float2(0.37, 0.71)).b;
float m_wet = Texture2DSample(Mac, MacSampler, G.xz / 37.0 + float2(0.13, 0.29)).g;
col *= lerp(0.78, 1.18, m_big) * lerp(0.92, 1.06, m_mid);
float r = length(G.xz);
// usure large : passages polis et plaques sombres, hors du centre où l'on se bat
float worn = smoothstep(0.32, 0.68, 0.6 * Texture2DSample(Mac, MacSampler, G.zx / 29.0 + float2(0.61, 0.17)).r + 0.4 * m_mid);
col *= lerp(1.0, lerp(0.66, 1.16, worn), Patch * smoothstep(5.0, 14.0, r));
// de jour, le sol couvre la moitié de l'image : grandes plages délavées ou encrassées, dalles changées, poussière claire
float sweep_a = Texture2DSample(Mac, MacSampler, G.xz / 47.0 + float2(0.21, 0.83)).r;
float sweep_b = Texture2DSample(Mac, MacSampler, G.zx / 17.0 + float2(0.47, 0.09)).b;
float chip = 0.9 * (height - 0.5) - 0.25 * joint + 0.7 * (rd.fbm(float3(G.x * 0.9, 2.0, G.z * 0.9)) - 0.5);   // le bord suit les dalles et s'effrite : jamais une tache ronde
float plage = smoothstep(0.2, 0.8, 0.6 * sweep_a + 0.4 * sweep_b + chip);
float drain = rd.fbm(float3(G.x * 0.10 + G.z * 0.07, 5.0, G.z * 0.55 - G.x * 0.38));   // coulées de pluie en biais
// la teinte porte l'écart, pas la valeur : une plage sombre se lirait comme une ombre portée et cacherait celle des combattants
float3 aged = lerp(float3(0.78, 0.89, 0.90), float3(1.24, 1.09, 0.86), plage);
col *= lerp(float3(1.0, 1.0, 1.0), aged * lerp(0.90, 1.05, smoothstep(0.38, 0.56, drain + 0.25 * chip)), Vary);
col = lerp(col, DUST_C * Tint * (0.75 + 0.5 * m_mid), Vary * 0.5 * smoothstep(0.5, 1.0, plage) * smoothstep(0.35, 0.75, sweep_b + chip) * (1.0 - 0.5 * joint));
col *= 1.0 + 0.32 * Vary * smoothstep(9.0, 17.0, r);   // de jour, la pierre du pourtour a pâli au soleil ; le centre reste sombre et mat
// fissures et éclats scannés : larges au pourtour, plus rares au centre où l'on se bat
float3 tilt = float3(0.0, 0.0, 0.0);
""" + usure.pierre("Abime * lerp(0.18, 1.15, d_casse) * lerp(0.6, 1.0, smoothstep(4.0, 13.0, r)) * (0.45 + smoothstep(0.28, 0.58, usure.lent(G * 0.42 + 9.0)))", 0.19, 1.35, 0.72, 1.4, 0.0, 0.45, "(d_h.yz * 5.0)",
                            casse="Abime * d_casse * (0.22 + 0.78 * smoothstep(3.0, 6.5, r) * smoothstep(0.30, 0.50, usure.lent(G * 0.31 + 4.0)))", relief=1.3) + """
// le sol raconte : la méridienne de l'observatoire, son huit gravé jour après jour (l'analemme), arrêté le soir où l'étoile est morte.
// Laiton terni, jamais lumineux ; effacé au centre, où les zones de danger restent seules.
float calm = lerp(0.4, 1.0, smoothstep(4.0, 11.0, r));
float eaten = smoothstep(0.30, 0.52, 0.6 * m_mid + 0.4 * rd.fbm(float3(G.x * 0.8, 11.0, G.z * 0.8)));   // laiton arraché par endroits
float sun_s = G.z / 19.0;                                                    // -1 au nord (solstice d'été), 1 au sud
float sun_w = 15.0 * (1.0 + 0.32 * sun_s);                                   // la boucle du sud est plus large
float sun_f = G.x * G.x - sun_w * sun_w * sun_s * sun_s * (1.0 - sun_s * sun_s);
float2 sun_g = float2(2.0 * G.x, -sun_w * sun_w * (2.0 * sun_s - 4.0 * sun_s * sun_s * sun_s) / 19.0);
float loop = abs(sun_f) / max(length(sun_g), 0.6);
loop = abs(sun_s) > 1.02 ? 9.0 : loop;
float dead_day = smoothstep(-0.52, -0.60, sun_s) * step(0.0, G.x);           // passé ce jour, plus rien n'est gravé
loop += 9.0 * dead_day;
float merid = abs(G.x) + 9.0 * step(25.0, abs(G.z));
float hour = abs(frac(G.z / 3.0) - 0.5) * 3.0;                               // traits d'heure en travers, un long sur trois
float tick = max(1.5 - hour, abs(G.x) - (abs(frac(round(G.z / 3.0 - 0.5) / 3.0)) < 0.1 ? 1.5 : 0.7)) + 9.0 * step(24.0, abs(G.z));
float day_step = abs(frac(G.z / 1.5) - 0.5) * 1.5;                           // un plot par décade, au bord de la courbe
float stud = max(0.75 - day_step - 0.16, abs(loop - 0.55) - 0.16);
float brass_d = min(min(merid - 0.075, loop - 0.13), min(tick - 0.045, stud));
float brass = smoothstep(0.02, -0.02, brass_d) * eaten * calm * (1.0 - 0.7 * joint);
float groove = smoothstep(0.075, 0.03, abs(brass_d - 0.02)) * calm;
// bandeau de dalles claires sous le huit : le motif se lit de loin par la pierre, le laiton n'est que son fil
float field = smoothstep(1.35, 1.15, loop) * calm * smoothstep(0.25, 0.6, 0.5 * m_big + 0.5 * m_mid + 0.12);
col *= lerp(float3(1.42, 1.42, 1.42), float3(1.66, 1.46, 1.14), Vary * field) * field + 1.0 - field;   // de jour, le bandeau est un marbre ocre que le soleil révèle
// de jour, poussière de fer soufflée des forges : elle dort dans les joints et au pied des murs, jamais au centre
float iron = Vary * smoothstep(7.0, 16.0, r) * smoothstep(0.42, 0.66, 0.55 * sweep_b + 0.45 * rd.fbm(float3(G.x * 0.31, 13.0, G.z * 0.31)));
col = lerp(col, col * float3(1.15, 0.95, 0.76), iron * lerp(0.35, 0.9, joint));
// le soir de l'étoile : la dernière décade est brûlée, une plage de suie en éventail vers l'astrolabe
float2 last = G.xz - float2(5.8, -10.4);
float2 star = float2(last.x * 0.94 + last.y * 0.34, last.x * 0.34 - last.y * 0.94);   // en travers, vers l'astrolabe
float ray_n = rd.fbm(float3(star.x / max(star.y + 1.2, 0.6) * 5.0, 7.0, 2.0));          // rayons de suie, soufflés depuis le dernier plot
float burn = smoothstep(1.15, 0.45, abs(star.x) / max(0.9 + 0.75 * star.y, 0.4)) * smoothstep(-0.9, 0.6, star.y)
    * smoothstep(11.0, 5.0, star.y + 12.0 * (ray_n - 0.42)) * lerp(0.6, 1.0, m_mid);
col *= lerp(1.0, 0.42, burn);
// passages usés : trois siècles de pas, des galeries vers la méridienne
float path = min(abs(G.z - 3.0 * sin(G.x * 0.11)) - 1.6, abs(G.x + 9.0 + 2.0 * sin(G.z * 0.13)) - 1.2) + 1.8 * (rd.fbm(float3(G.x * 0.35, 9.0, G.z * 0.35)) - 0.5);
float trod = smoothstep(0.9, -0.7, path) * smoothstep(3.0, 9.0, r);
col = lerp(col, col * 1.28 + 0.004, trod * (1.0 - joint));
tex_r = lerp(tex_r, tex_r * 0.8, trod);
col *= 1.0 - 0.55 * groove;
col = lerp(col, float3(0.235, 0.172, 0.092) * lerp(0.55, 1.1, m_mid) * Value * 1.5, brass);
tex_r = lerp(tex_r, 0.46, brass);
float edge = smoothstep(DustEdge, DustEdge + 8.0, max(abs(G.x), abs(G.z)));
col = lerp(col, DUST_C * Tint * (0.6 + 0.4 * m_mid) * 0.5, edge * 0.35 * smoothstep(0.3, 0.7, m_mid));
// humidité : film diffus et flaques dans les creux des dalles, loin du centre ; fond des bassins
float wet_here = lerp(min(Wet, WetCenter), Wet, smoothstep(WetInner, WetOuter, r));
float film = smoothstep(0.58, 0.76, m_wet) * wet_here;   // peu de flaques, franches
float pool = smoothstep(0.62, 0.8, film) * (1.0 - smoothstep(0.45, 0.75, height));
col *= lerp(1.0, 0.62, film);
// bassins : berge humide, dépôt clair au niveau de l'eau, puis une nappe d'eau franche qui reflète le ciel
float bank = smoothstep(-0.03, -0.14, G.y);
float ripple = 0.012 * (rd.noise(float3(G.x * 1.7, 0.0, G.z * 1.7)) - 0.5);
float water = smoothstep(-0.155, -0.175, G.y + ripple);
float shore = bank * smoothstep(-0.185, -0.155, G.y + ripple);
col *= lerp(1.0, 0.62, bank);
col = lerp(col, col * 1.55 + 0.012, shore * smoothstep(0.3, 0.7, rd.noise(G * 6.0)) * 0.7);
col = lerp(col, col * 0.7 + float3(0.012, 0.016, 0.020), water);   // on voit le fond : un creux où l'on marche, pas un trou
tex_r = lerp(tex_r, WetRough, film);
tex_r = lerp(max(tex_r, min(0.4, WetRough + (1.0 - film) * 0.4)), 0.25, pool * 0.8);
tex_r = lerp(lerp(tex_r, min(tex_r, 0.45), bank), 0.14, water);
tn *= lerp(1.0, 0.3, film) * (1.0 - 0.85 * pool) * (1.0 - 0.6 * brass);
col *= lerp(CenterDark, 1.0, smoothstep(CenterRadius * 0.5, CenterRadius, r));
col *= lerp(0.8, 1.0, open_sky);
tilt = tilt * (1.0 - 0.6 * film) * (1.0 - pool) + float3(tn.x, 0.0, tn.y) * Relief * smoothstep(0.5, 0.9, N.y);
float2 lap = float2(rd.noise(G * 3.1), rd.noise(G * 3.1 + 7.0)) - 0.5;
tilt = lerp(tilt, float3(lap.x * 0.05, 1.0, lap.y * 0.05) - N, water);   // l'eau est plate, pas la cuve
ao = lerp(hollow, 1.0, water);
float metal = 0.55 * brass * (1.0 - water);
float spec = lerp(0.3, 0.38, film);
spec = lerp(spec, 0.5, water);
"""

# Bronze, fer, cire : jamais un aplat ; usure sur les arêtes de bruit, patine dans les creux
BODY_METAL = """
float a = rd.fbm(G * 1.9);
float b = rd.fbm(G * 7.5 + 3.0);
float patina = smoothstep(0.48, 0.7, a) * Wear;
float3 col = Tint * lerp(0.75, 1.25, shade) * (0.82 + 0.36 * b);
col = lerp(col, Patina * (0.75 + 0.5 * b), patina * 0.75);
float metal = Metal * (1.0 - 0.7 * patina);
float tex_r = lerp(Rough + (b - 0.5) * 0.35, 0.85, patina * 0.8);
float3 tilt = float3(rd.noise(G * 34.0) - 0.5, rd.noise(G * 34.0 + 5.0) - 0.5, rd.noise(G * 34.0 + 9.0) - 0.5) * 0.18;
""" + usure.fer("Abime * (0.30 + 0.75 * smoothstep(0.35, 0.65, a))") + """
col *= lerp(0.8, 1.0, open_sky);
emit = Glow * GlowGain * (0.7 + 0.6 * b);
float spec = 0.5;
"""

# Étoffe lourde : trame, plis poudreux, bas brûlé ; les bannières (VA) portent un croissant et un galon passés, tissés dans la masse
BODY_CLOTH = """
float weave = sin((G.x + G.z) * 420.0) * sin(G.y * 420.0);
float a = rd.fbm(G * 1.3 + 2.0);
float b = rd.fbm(G * 5.0);
float3 col = Tint * (0.75 + 0.55 * a) * (1.0 + 0.12 * weave);
col = lerp(col, Tint * 2.1, smoothstep(0.55, 0.8, b) * 0.35);
float down = Uv.y;
float2 q = float2(Uv.x, (down - 0.42) * 2.35);
float moon = smoothstep(0.02, -0.02, length(q) - 0.52) * smoothstep(-0.02, 0.02, length(q - float2(0.24, -0.02)) - 0.44);
float ray = 0.0;
for (int k = 0; k < 7; k++)
{
    float t = -1.2 + 0.4 * k;
    float2 dir = float2(sin(t), -cos(t));
    float along = dot(q, dir);
    ray = max(ray, smoothstep(0.02, 0.0, abs(q.x * dir.y - q.y * dir.x) - 0.012) * step(0.62, along) * step(along, 0.62 + (k % 2 == 0 ? 0.24 : 0.14)));
}
float trim = smoothstep(0.8, 0.83, abs(Uv.x)) * smoothstep(0.93, 0.9, abs(Uv.x));
float woven = saturate(max(moon, max(ray, trim))) * step(0.5, VA) * smoothstep(0.28, 0.5, b + 0.15) * (1.0 - 0.55 * down);
col = lerp(col, Thread * (0.8 + 0.4 * b), woven * 0.8);
col *= lerp(1.0, 0.45, smoothstep(0.78, 1.0, down) * smoothstep(0.35, 0.6, a) * step(0.5, VA));
float tex_r = 0.95 - 0.12 * woven;
float metal = 0.0;
float3 tilt = float3(weave * 0.06, (b - 0.5) * 0.2, -weave * 0.06);
col *= lerp(0.8, 1.0, open_sky);
float spec = 0.2;
"""

# Châteaux du vide : silhouettes de pierre, assises à peine lisibles, pied perdu dans la brume
BODY_FAR = """
float course = smoothstep(0.40, 0.47, abs(frac(G.y / 3.1) - 0.5));
float block = rd.noise(float3(floor((G.x + G.z) / 4.6), floor(G.y / 3.1), 1.0) * 5.3);
float3 col = Tint * lerp(0.7, 1.3, shade) * (0.82 + 0.3 * block) * (1.0 - 0.38 * course) * (0.88 + 0.24 * rd.fbm(G * 0.9));
float cleft = rd.fbm(G * float3(1.7, 0.5, 1.7) + 3.0);   // coulures fines : des taches larges faisaient de la pierre un nuage
col *= lerp(0.8, 1.06, smoothstep(0.3, 0.6, cleft));
float up = smoothstep(0.55, 0.9, N.y);
col = lerp(col, col * 1.5, up);
float sink = smoothstep(2.0, -20.0, G.y);
col = lerp(col, Mist, sink * 0.75);
emit = Mist * MistGain * sink;
float tex_r = 0.95;
float metal = 0.0;
float3 tilt = float3(rd.fbm(G * 0.6) - 0.5, (cleft - 0.5) * 0.8, rd.fbm(G * 0.6 + 7.0) - 0.5) * 1.6;
float spec = 0.2;
"""

# Fournaise derrière la grille : braise qui monte, cœur clair en bas, volutes sombres
BODY_FURNACE = """
float3 q = float3(G.x + G.z, G.y * 0.7 - TimeS * 0.55, 2.0);
float a = rd.fbm(q * 0.75);
float b = rd.fbm(q * 2.3 + float3(0.0, -TimeS * 0.4, 4.0));
float heat = saturate(1.15 - (G.y - 0.8) / 11.0) * lerp(0.35, 1.25, a) * lerp(0.6, 1.25, b);
float3 col = float3(0.02, 0.01, 0.008);
emit = lerp(FORGE_C, CORE_C, smoothstep(0.4, 1.0, heat)) * pow(saturate(heat), 1.7) * Gain;
float tex_r = 1.0;
float metal = 0.0;
float3 tilt = float3(0.0, 0.0, 0.0);
float spec = 0.0;
"""

# Fenêtres habitées : chaque chandelle a son âge, certaines vacillent
BODY_WINDOW = """
float id = rd.noise(floor(G * 0.35) * 7.1);
float beat = 1.0 + 0.12 * sin(TimeS * (2.0 + 3.0 * id) + id * 40.0) * step(0.55, id);
float3 col = float3(0.03, 0.02, 0.015);
float rose = step(shade, 0.1);   // vitrail de la rosace : une valeur par verre, teinte de lune éteinte et non de feu
emit = lerp(Glow * lerp(0.45, 1.2, id) * beat, float3(0.60, 0.64, 0.70), rose) * Gain * saturate(shade * 2.0);
float tex_r = 0.6;
float metal = 0.0;
float3 tilt = float3(0.0, 0.0, 0.0);
float spec = 0.3;
"""

# Croissant : pierre de lune grêlée, qui luit de l'intérieur, plus fort dans les mers claires
BODY_MOON = """
float seas = rd.fbm(G * 0.55 + 4.0);
float fine = rd.fbm(G * 3.1);
float pit = smoothstep(0.62, 0.72, rd.noise(G * 1.7 + 9.0)) + 0.5 * smoothstep(0.66, 0.76, rd.noise(G * 4.3));
float3 col = Tint * lerp(0.6, 1.1, seas) * (0.85 + 0.3 * fine) * (1.0 - 0.3 * saturate(pit));
emit = Glow * Gain * lerp(0.35, 1.0, smoothstep(0.3, 0.7, seas)) * (1.0 - 0.55 * saturate(pit)) * (0.8 + 0.4 * fine);
float tex_r = 0.8;
float metal = 0.0;
float3 tilt = (float3(rd.fbm(G * 3.1 + 1.0), rd.fbm(G * 3.1 + 5.0), rd.fbm(G * 3.1 + 11.0)) - 0.5) * 0.9;
float spec = 0.35;
"""


# --------------------------------------------------------------------------------------------------------------------
# Quads tournés vers la caméra : Uv = coin (−1 à 1), VC.b = phase, VA = taille / 4 m. Les coins partent du même point.
# --------------------------------------------------------------------------------------------------------------------
SPRITE_MOVE = {
    # flamme debout, large de 0,62 fois sa hauteur, pied au point d'attache
    "Flamme": """
float s = VA * 400.0;
float beat = 1.0 + 0.09 * sin(TimeS * 9.0 + VC.b * 40.0) + 0.06 * sin(TimeS * 23.0 + VC.b * 92.0);
return Right * (Uv.x * s * 0.31) + float3(0.0, 0.0, (Uv.y * 0.5 + 0.42) * s * beat);
""",
    "Bougie": """
float s = VA * 400.0;
return Right * (Uv.x * s * 0.35) + float3(0.0, 0.0, (Uv.y * 0.5 + 0.45) * s);
""",
    # cendres froides : dérive lente en boucle, fondu aux deux bouts dans le pixel
    "Poussiere": """
float s = VA * 400.0;
float age = frac(TimeS / 12.0 + VC.b) - 0.5;
float3 drift = float3(0.05, 0.2, -0.3) * (age * 1200.0);
float3 curl = float3(sin(TimeS * 0.7 + VC.b * 61.0), cos(TimeS * 0.6 + VC.b * 37.0), sin(TimeS * 0.4 + VC.b * 83.0)) * 22.0;
return drift + curl + (Right * Uv.x + Up * Uv.y) * s * 0.5;
""",
    # escarbilles : montée vive, tourbillon qui s'ouvre
    "Escarbille": """
float s = VA * 400.0;
float age = frac(TimeS / 3.5 + VC.b);
float turn = VC.b * 47.0 + age * 7.0;
float wide = 12.0 + 95.0 * age * age;
float3 rise = float3(cos(turn) * wide + 70.0 * age * age, sin(turn * 1.3) * wide, 480.0 * age * (1.15 - 0.3 * age));
return rise + (Right * Uv.x + Up * Uv.y) * s * 0.5;
""",
}
SPRITE_LOOK = {
    "Flamme": """
float2 p = float2(Uv.x, Uv.y * 0.5 + 0.5);
float t = TimeS * 1.9 + VC.b * 31.0;
float lick = rd.fbm(float3(p.x * 1.6 + VC.b * 9.0, p.y * 1.7 - t, VC.b * 5.0));
float tear = rd.fbm(float3(p.x * 4.2, p.y * 3.4 - t * 1.7, 3.0 + VC.b));
float x = p.x + (lick - 0.5) * 1.5 * p.y;
float body = 0.62 * pow(saturate(p.y * 6.0), 0.6) * pow(saturate(1.0 - p.y), 0.75);
float d = body - abs(x) + (tear - 0.5) * 0.55 * p.y;
float shape = smoothstep(0.0, 0.2, d) * smoothstep(0.0, 0.08, p.y);
float core = smoothstep(0.12, 0.42, d) * smoothstep(0.95, 0.25, p.y);
float3 fire = lerp(EMBER_C, FLAME_C, smoothstep(0.1, 0.6, d / max(body, 0.05) + 0.25 * (1.0 - p.y)));
fire = lerp(fire, CORE_C, core);
return fire * shape * lerp(1.0, 0.5, p.y) * Gain;
""",
    "Bougie": """
float2 p = float2(Uv.x, Uv.y * 0.5 + 0.5);
float flick = 0.12 * sin(TimeS * 7.0 + VC.b * 50.0) + 0.06 * sin(TimeS * 17.0 + VC.b * 90.0);
float x = p.x + flick * p.y * p.y;
float body = 0.36 * pow(saturate(p.y * 5.0), 0.7) * pow(saturate(1.0 - p.y), 0.8);
float shape = smoothstep(0.0, 0.14, body - abs(x));
float halo = exp(-dot(p - float2(0.0, 0.4), p - float2(0.0, 0.4)) * 7.0) * saturate(1.0 - dot(Uv, Uv)) * 0.16;
return (lerp(FLAME_C, CORE_C, smoothstep(0.06, 0.24, body - abs(x))) * shape + FLAME_C * halo) * Gain;
""",
    "Poussiere": """
float age = frac(TimeS / 12.0 + VC.b);
float fade = smoothstep(0.0, 0.2, age) * smoothstep(1.0, 0.8, age);
float d = saturate(1.0 - dot(Uv, Uv));
return Tint * d * d * fade * Gain;
""",
    "Escarbille": """
float age = frac(TimeS / 3.5 + VC.b);
float d = saturate(1.0 - dot(Uv, Uv));
float cool = 1.0 - age;
return lerp(EMBER_C, FLAME_C, cool) * d * d * cool * cool * smoothstep(0.0, 0.06, age) * Gain;
""",
}


def sprite(name, gain, tint=None):
    mat = fresh_material("M_Cour_" + name)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("two_sided", True)
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    uv.set_editor_property("coordinate_index", 1)
    vertex_color = expr(mat, unreal.MaterialExpressionVertexColor, -1400, 100)
    clock = expr(mat, unreal.MaterialExpressionTime, -1400, 200)
    base = [("Uv", uv, ""), ("VC", vertex_color, ""), ("VA", vertex_color, "A"), ("TimeS", clock, "")]
    axes = []
    for i, (pin, value) in enumerate((("Right", (1.0, 0.0, 0.0)), ("Up", (0.0, 1.0, 0.0)))):
        c = expr(mat, unreal.MaterialExpressionConstant3Vector, -1600, 300 + i * 150)
        c.set_editor_property("constant", unreal.LinearColor(value[0], value[1], value[2], 0.0))
        axes.append((pin, turned(mat, c, "VIEW", "WORLD", -1400, 300 + i * 150), ""))
    look = custom(mat, "M_Cour_{}_couleur".format(name), NOISE + SPRITE_LOOK[name], base + parameters(mat, {"Gain": gain}, {"Tint": tint} if tint else {}, {}), F3, -400, 0)
    result(look, MP.MP_EMISSIVE_COLOR)
    move = custom(mat, "M_Cour_{}_geste".format(name), SPRITE_MOVE[name], base + axes, F3, -400, 400)
    result(move, MP.MP_WORLD_POSITION_OFFSET)
    return finish(mat)


MIST_CODE = NOISE + """
float3 G = float3(Pos.y, Pos.z, -Pos.x) * 0.01;
float layer = VC.r;
float2 p = G.xz * 0.021 + float2(TimeS * 0.0035, TimeS * 0.0021) * (1.0 + layer) + layer * 7.3;
float2 bend = float2(rd.fbm(float3(p * 1.6, 1.0)), rd.fbm(float3(p * 1.6, 8.0))) - 0.5;
float n = rd.fbm(float3(p * 2.2 + bend * 1.7, TimeS * 0.012 + layer * 3.0));
float r = length(G.xz);
float cover = smoothstep(0.34, 0.68, n + 0.1 * smoothstep(80.0, 300.0, r)) * smoothstep(640.0, 420.0, r);
float crest = smoothstep(0.5, 0.75, n);
"""


def build_mist():
    """Mer de brume sous la cour : trois nappes translucides, fondues contre les rochers."""
    mat = fresh_material("M_Cour_Brume")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    pos = expr(mat, unreal.MaterialExpressionLocalPosition, -1400, -200)
    base = [("Pos", pos, ""), ("VC", expr(mat, unreal.MaterialExpressionVertexColor, -1400, -100), ""),
            ("TimeS", expr(mat, unreal.MaterialExpressionTime, -1400, 0), "")]
    params = parameters(mat, {"Density": 0.75}, {"Low": "#1A2130", "High": "#4A5675"}, {})
    look = custom(mat, "M_Cour_Brume_couleur", MIST_CODE + "return lerp(Low, High, crest * 0.8 + 0.2 * n);", base + params, F3, -500, 0)
    result(look, MP.MP_EMISSIVE_COLOR)
    veil = custom(mat, "M_Cour_Brume_voile", MIST_CODE + "return saturate(cover * Density).xxx;", base + params, F3, -500, 300)
    soft = expr(mat, unreal.MaterialExpressionDepthFade, -200, 300)
    soft.set_editor_property("fade_distance_default", 400.0)
    veil_r = channel(mat, veil, "r", -350, 300)
    # le nœud montre « Opacity », sa propriété C++ s'appelle InOpacity : on essaie les deux
    if not mel.connect_material_expressions(veil_r, "", soft, "Opacity"):
        link(veil_r, "", soft, "InOpacity")
    result(soft, MP.MP_OPACITY)
    return finish(mat)


# --------------------------------------------------------------------------------------------------------------------
# Ciels
# --------------------------------------------------------------------------------------------------------------------
# arena_ciel.gdshader (nuit) : plafond de nuages lourds, halo de lune derrière l'astrolabe, étoiles dans les trouées
NIGHT_CODE = NOISE + """
float3 V = -normalize(CamVec);
float3 d = float3(V.y, V.z, -V.x);
float alt = d.y;
float3 col = lerp(Horizon, Zenith, smoothstep(-0.05, 0.6, alt));
col = lerp(col, Horizon * 0.8, smoothstep(0.0, -0.2, alt));
float2 cuv = d.xz / max(d.y + 0.12, 0.05) * 1.3 + float2(TimeS * 0.0016, 0.0);
float2 warp = float2(rd.fbm(float3(cuv * 0.8, 2.0)), rd.fbm(float3(cuv * 0.8, 6.0))) - 0.5;
float c = rd.fbm(float3(cuv * 0.9 + warp * 0.9, 1.0));
float c2 = rd.fbm(float3(cuv * 2.7 + warp * 1.6 + 3.1, 4.0));
float cover = smoothstep(0.42, 0.7, c * 0.8 + c2 * 0.32) * Clouds;
float3 md = MoonDir;   // le halo est là d'où vient la lumière : ombres et ciel disent la même chose
float moon = max(dot(d, md), 0.0);
// dessous des nuages : bord éclairé du côté de la lune
float2 toward = normalize(md.xz) * 0.14;
float thick = rd.fbm(float3((cuv + toward) * 0.9 + warp * 0.9, 1.0));
float lit = saturate((c - thick) * 5.0 + 0.45);
float3 cloud = lerp(CloudDark, CloudLit, saturate(lit * 0.55 + smoothstep(0.4, 0.9, c2) * 0.35 + pow(moon, 6.0) * 0.8));
col = lerp(col, cloud, cover * smoothstep(-0.02, 0.08, alt));
col += MoonGlow * (pow(moon, 40.0) * 0.6 + pow(moon, 6.0) * 0.12) * (1.0 - cover * 0.6);
// l'astrolabe a sa propre lueur, au nord, dans la brume haute
float dead = max(dot(d, normalize(float3(0.0, 0.25, -0.97))), 0.0);
col += MoonGlow * (pow(dead, 60.0) * 0.1 + pow(dead, 9.0) * 0.05) * (1.0 - cover * 0.4);
// la lune qui éclaire : un vrai disque, là d'où partent les ombres ; les nuages la voilent sans l'éteindre
float ma = acos(clamp(dot(d, md), -1.0, 1.0));
float seas = rd.fbm(d * 70.0 + 3.0);
float disc = smoothstep(0.0345, 0.0315, ma);
col = lerp(col, MoonGlow * (2.6 - 1.5 * smoothstep(0.4, 0.65, seas)) * (1.0 - 0.35 * smoothstep(0.018, 0.033, ma)), disc * (1.0 - cover * 0.45));
// voie d'astres morts : un ruban de poussière gris-bleu, sans violet (réservé à la Faille)
float2 sph = float2(atan2(d.x, -d.z), asin(clamp(alt, -1.0, 1.0)));
float field = rd.fbm(float3(sph * float2(6.0, 9.0), 3.0));
float ribbon = sph.x - 0.34 - 0.62 * sph.y + (field - 0.5) * 0.35;
float veil = exp(-ribbon * ribbon * 26.0) * smoothstep(-0.13, 0.12, sph.y);
col += Nebula * veil * (0.25 + 1.35 * field) * Ribbon;
col += Nebula * 3.0 * exp(-abs(ribbon) * 60.0) * veil * smoothstep(0.35, 0.72, field) * Ribbon;
// la Faille : le ciel s'est déchiré au nord, du haut à droite jusqu'à l'horizon, derrière l'astrolabe (planche env_cour_des_astres_morts)
if (Rift > 0.0 && d.z < 0.15)
{
    float el = sph.y;
    float bent = (rd.fbm(float3(el * 4.0, 2.0, 9.0)) - 0.5) * 0.34 + (rd.fbm(float3(el * 15.0, 5.0, 9.0)) - 0.5) * 0.15 + (rd.fbm(float3(el * 52.0, 8.0, 9.0)) - 0.5) * 0.045;
    float across = (sph.x - 0.16 - 0.62 * el - bent) * cos(el);
    float reach = smoothstep(-0.14, -0.03, el) * smoothstep(1.15, 0.45, el);
    float rough = rd.fbm(float3(sph * float2(16.0, 11.0), 4.0));
    float gape = (0.009 + 0.075 * smoothstep(0.4, 0.72, rd.fbm(float3(el * 6.5, 1.0, 3.0)))) * (0.35 + 1.15 * rough);
    float off = abs(across);
    float breath = 0.88 + 0.12 * sin(TimeS * 0.7 + el * 6.0);
    // lèvres : les nuages déchirés prennent la lumière du dedans, plus fort là où ils sont épais
    float near = exp(-off * 7.0) * 0.65 + exp(-off * 2.4) * 0.22;
    col += RiftGlow * near * (0.3 + 1.5 * c2 * lit + 0.5 * rough) * reach * breath * Rift;
    // veines qui partent de la plaie et meurent vite
    float2 grain = float2(across * 9.0 + el * 5.0, el * 9.0 - across * 5.0);
    float vein = exp(-abs(rd.fbm(float3(grain + warp * 2.0, 7.0)) - 0.5) * 75.0) * exp(-off * 13.0) * smoothstep(0.35, 0.6, rough);
    col += lerp(RiftGlow, RiftCore, 0.45) * vein * 1.1 * reach * breath * Rift;
    // l'intérieur : clair au milieu, violet aux bords
    float inside = smoothstep(gape, gape * 0.45, off);
    float depth = rd.fbm(float3(across * 34.0, el * 13.0 - TimeS * 0.02, 15.0));   // braises qui montent dans le fond
    float hot = max(smoothstep(0.42, 0.68, depth), smoothstep(0.012, 0.003, off));
    float lip = smoothstep(0.0, 0.35, inside) * smoothstep(0.95, 0.4, inside);
    col = lerp(col, (lerp(RiftGlow * 0.75, RiftCore, hot) + RiftCore * lip * 0.45) * breath, inside * reach * Rift);
    // éboulis de ciel devant la plaie : ils lui donnent son échelle
    float chunk = smoothstep(0.575, 0.6, rd.fbm(float3(sph * float2(44.0, 60.0), 12.0))) * smoothstep(0.16, 0.03, off) * reach * Rift;
    col = lerp(col, CloudDark * 0.7 + RiftGlow * 0.07, chunk * 0.85);
}
for (int k = 0; k < 2; k++)
{
    float scale = k == 0 ? 150.0 : 310.0;
    float3 sg = d * scale;
    float3 si = floor(sg);
    float pick = rd.hash(si + k * 17.0);
    float3 off = (float3(rd.hash(si + 3.1), rd.hash(si + 7.7), rd.hash(si + 1.3)) - 0.5) * 0.6;
    float spark = step(k == 0 ? 0.985 : 0.978 - 0.05 * veil * Ribbon, pick) * smoothstep(k == 0 ? 0.16 : 0.22, 0.0, length(frac(sg) - 0.5 - off));
    col += float3(0.55, 0.6, 0.72) * spark * (k == 0 ? 1.0 : 0.4) * (0.75 + 0.25 * sin(TimeS * 1.3 + pick * 900.0)) * (1.0 - cover) * smoothstep(0.02, 0.3, alt);
}
col += Voile * float3(0.009, 0.012, 0.020);   // clarté diffuse de la lune éteinte : le zénith ne tombe jamais au noir
return max(col, 0.0);
"""

# radome_sky.gdshader (jour) : même ciel de cumulus que le Radôme, recoloré par lighting_jour > sky
SKY_CODE = NOISE + """
struct FSkyRd
{
    FRd rd;
    float worley(float2 p)
    {
        float2 i = floor(p);
        float2 f = frac(p);
        float d = 1.0;
        for (int y = -1; y <= 1; y++)
        {
            for (int x = -1; x <= 1; x++)
            {
                float2 g = float2(x, y);
                float2 o = float2(rd.hash(float3(i + g, 1.0)), rd.hash(float3(i + g, 7.0)));
                d = min(d, length(g + o - f));
            }
        }
        return d;
    }
    float clouds(float2 uv, float t)
    {
        float2 p = uv + float2(t * 0.003, 0.0);
        float shape = (1.0 - worley(p * 1.1)) * 0.65 + (1.0 - worley(p * 2.6 + float2(3.7, 1.9))) * 0.35;
        float mask = smoothstep(0.35, 0.65, rd.fbm(float3(p * 0.35, 5.0)));
        float ragged = rd.fbm(float3(p * 5.0, 2.0)) * 0.35 + (rd.fbm(float3(p * 15.0, 8.0)) - 0.5) * 0.22;   // bords déchiquetés
        return (shape - ragged) * (0.6 + 0.6 * mask);
    }
};
FSkyRd sk;
float3 V = -normalize(CamVec);
float3 d = float3(V.y, V.z, -V.x);
float h = d.y;
float sun_dot = max(dot(d, SunDir), 0.0);
float3 col = lerp(Horizon, Zenith, pow(saturate(h), 0.5));
col += LightTint * float3(1.0, 0.95, 0.88) * pow(sun_dot, 8.0) * Halo;
if (h < 0.0)
{
    col = lerp(Horizon, Ground, saturate(-h * 4.0));
}
else
{
    float2 uv = d.xz / (h + 0.12) * 0.55;
    float c = sk.clouds(uv, TimeS);
    float dens = smoothstep(Coverage, Coverage + Sharpness, c) * smoothstep(0.0, 0.1, h);
    float2 toward = normalize(SunDir.xz + 1e-4) * 0.12;
    float shadow = saturate((sk.clouds(uv + toward, TimeS) - c) * 6.0 + 0.5);
    float lit = saturate(1.0 - shadow * 0.9);
    float3 cc = lerp(CloudShade, CloudLit * CloudGain, lit * lit);
    cc += LightTint * dens * (1.0 - dens) * 4.0 * pow(sun_dot, 4.0) * 0.8;
    cc = lerp(cc, Horizon, smoothstep(0.25, 0.0, h) * 0.5);
    float ci = smoothstep(0.55, 0.85, rd.fbm(float3(uv.x * 0.4, uv.y * 2.5, 3.0))) * Cirrus * smoothstep(0.05, 0.4, h);
    col = lerp(col, float3(0.89, 0.91, 0.955), ci * (1.0 - dens));
    col = lerp(col, cc, dens);
    float3 sx = normalize(cross(SunDir, float3(0.0, 1.0, 0.0)));
    float3 sy = cross(sx, SunDir);
    float ang = atan2(dot(d, sy), dot(d, sx));
    float beams = smoothstep(0.35, 0.95, rd.fbm(float3(ang * 4.0, 0.0, 1.0))) * pow(sun_dot, 7.0);
    col += LightTint * beams * (1.0 - dens * 0.7) * Rays * smoothstep(0.0, 0.3, h + 0.2);
    float3 sg = d * 220.0;
    float3 si = floor(sg);
    float sh = rd.hash(si);
    float sd = length(frac(sg) - 0.5 - (float3(rd.hash(si + 3.1), rd.hash(si + 7.7), rd.hash(si + 1.3)) - 0.5) * 0.6);
    float star = step(0.985, sh) * smoothstep(0.12, 0.0, sd) * (0.6 + 0.4 * sin(TimeS * 1.7 + sh * 40.0));
    col += float3(0.85, 0.9, 1.0) * star * Stars * (1.0 - dens) * smoothstep(0.08, 0.35, h);
    col += LightTint * pow(sun_dot, DiscPower) * (1.0 - dens * 0.85) * DiscGain;
}
return max(col, 0.0);
"""

def sun_direction(rotation_deg):
    """Direction VERS l'astre, repère de Godot (l'inverse du sens où il éclaire)."""
    rx, ry = math.radians(rotation_deg[0]), math.radians(rotation_deg[1])
    return (math.cos(rx) * math.sin(ry), -math.sin(rx), math.cos(rx) * math.cos(ry))


def sky_material(name, code, scalars, vectors, sun=None, sun_pin="SunDir"):
    """Coque lointaine non éclairée, captée par la SkyLight (is_sky)."""
    mat = fresh_material(name)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    optional_property(mat, "is_sky", True)
    inputs = [("CamVec", expr(mat, unreal.MaterialExpressionCameraVectorWS, -1400, -300), ""),
              ("TimeS", expr(mat, unreal.MaterialExpressionTime, -1400, -200), "")]
    if sun is not None:
        v = expr(mat, unreal.MaterialExpressionVectorParameter, -1400, -100)
        v.set_editor_property("parameter_name", sun_pin)
        v.set_editor_property("default_value", unreal.LinearColor(sun[0], sun[1], sun[2], 1.0))
        inputs.append((sun_pin, v, ""))
    inputs += parameters(mat, scalars, vectors, {})
    result(custom(mat, name + "_couleur", code, inputs, F3, -300, 0), MP.MP_EMISSIVE_COLOR)
    return finish(mat)


def build_skies(day, moon, obs_moon, sun):
    night = sky_material("M_Cour_CielNuit", NIGHT_CODE, {"Clouds": 1.0, "Ribbon": 0.35, "Rift": 1.0, "Voile": 1.0},
                         {"Zenith": (0.064, 0.080, 0.130), "Horizon": (0.13, 0.15, 0.2), "CloudLit": (0.24, 0.27, 0.34),
                          "CloudDark": (0.124, 0.142, 0.194), "MoonGlow": (0.45, 0.5, 0.62), "Nebula": (0.3, 0.33, 0.42),
                          "RiftCore": (1.5, 1.05, 2.3), "RiftGlow": (0.42, 0.12, 0.74)},
                         moon, "MoonDir")
    make_instance("Nuit_Ciel", night)
    # observatoire : trouée plus large, ruban d'astres franc ; mêmes valeurs de fond que nebuleuse.gdshader
    make_instance("Obs_Ciel", night, {"Clouds": 0.45, "Ribbon": 1.0, "Rift": 1.0, "Voile": 0.0}, {"Zenith": (0.029, 0.035, 0.058), "Horizon": (0.12, 0.135, 0.17),
                                                                             "MoonDir": unreal.LinearColor(*obs_moon, 1.0)})
    sky = day["sky"]
    # horizon et dessous des nuages sont mauves dans Godot : cette couleur est réservée à la Faille, ils passent au gris-bleu
    # plus clairs que lui aussi : un plein après-midi, pas un soir ; day_sky_gain compense pour que les ombres gardent leur valeur
    vectors = {"Zenith": "#4B81DF", "Horizon": "#CEE4FD", "Ground": "#61656E", "CloudLit": "#FFEFDC",
               "CloudShade": "#A4AFC4", "LightTint": day["sun_color"]}
    scalars = {"CloudGain": 1.2 * sky["cloud_gain"], "Coverage": 0.5, "Sharpness": 0.26, "Cirrus": 0.4,
               "Rays": sky["rays"], "Halo": 0.25, "DiscPower": 1200.0, "DiscGain": 6.0, "Stars": 0.0}
    make_instance("Jour_Ciel", sky_material("M_Cour_CielJour", SKY_CODE, scalars, vectors, sun_direction(sun)))


def srgb(hex_color):
    h = hex_color.lstrip("#")
    return tuple(int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def grade_code(stops):
    """Courbe `s_stops` du profil, canal par canal sur l'image affichée (Environment.adjustment_color_correction)."""
    lines = ["float3 c = saturate(Scene.rgb);", "float3 o = float3({:.5f}, {:.5f}, {:.5f});".format(*srgb(stops[0][1]))]
    for (p0, _), (p1, hex1) in zip(stops, stops[1:]):
        r, g, b = srgb(hex1)
        lines.append("o = lerp(o, float3({:.5f}, {:.5f}, {:.5f}), saturate((c - {:.5f}) / {:.5f}));".format(r, g, b, p0, max(p1 - p0, 1e-4)))
    lines.append("return o;")
    return "\n".join(lines)


def build_grade(place, profile):
    name = "M_Cour_Etalonnage" + place
    mat = fresh_material(name)
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    places = unreal.BlendableLocation   # après le tonemapping : la courbe s'applique aux couleurs affichées, comme dans Godot
    where = getattr(places, "BL_SCENE_COLOR_AFTER_TONEMAPPING", None) or getattr(places, "BL_AFTER_TONEMAPPING", None)
    if where is None:
        report["errors"].append("étalonnage : BlendableLocation après tonemapping introuvable")
    else:
        mat.set_editor_property("blendable_location", where)
    scene = expr(mat, unreal.MaterialExpressionSceneTexture, -700, 0)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    stops = profile.get("s_stops") or [[0.0, profile["shadow"]], [profile.get("mid_at", 0.5), profile["mid"]], [1.0, profile["highlight"]]]
    if place == "Jour":
        # le bleu du profil commun voile les ombres de cette cour claire, et son blanc doré en fait une fin d'après-midi : blanc à peine chaud
        stops = [[stops[0][0], "#0A161F"], [stops[1][0], "#758290"], [stops[-1][0], "#F8EDE3"]]
    e = custom(mat, name + "_couleur", grade_code(stops), [("Scene", scene, "Color")], F3, -300, 0)
    result(e, MP.MP_EMISSIVE_COLOR)
    make_instance(place + "_Etalonnage", finish(mat))


FIRE = (("EMBER_C", (0.95, 0.24, 0.03)), ("FLAME_C", (1.0, 0.58, 0.18)), ("CORE_C", (1.0, 0.88, 0.6)))
CONSTANTS = FIRE + (("FORGE_C", (1.0, 0.46, 0.1)), ("MOSS_C", (0.19, 0.21, 0.16)), ("DUST_C", (0.30, 0.29, 0.28)))


def fill_constants(text):
    for key, value in CONSTANTS:
        text = text.replace(key, "float3({:.5f}, {:.5f}, {:.5f})".format(*rgb(value)))
    return text


def build_materials(arena, waves, grade, render):
    global BODY_STONE, BODY_FLOOR, BODY_FURNACE
    BODY_STONE, BODY_FLOOR, BODY_FURNACE = (fill_constants(b) for b in (BODY_STONE, BODY_FLOOR, BODY_FURNACE))
    for key in SPRITE_LOOK:
        SPRITE_LOOK[key] = fill_constants(SPRITE_LOOK[key])
    import_textures()

    stone_maps = {"A": "PierreA", "Nm": "PierreN", "R": "PierreR", "Mac": "Bruit"}
    stone = surface("M_Cour_Pierre", BODY_STONE, {"Tile": 6.0, "Relief": 0.7, "Base": 0.0, "Moss": 0.12, "Dust": 0.15, "Weather": 1.0, "Plain": 0.0, "Edge": 0.0, "Inside": 29.5, "Bleach": 0.0, "Abime": 1.0},
                    {"Tint": (0.55, 0.54, 0.55)}, stone_maps)
    st, wet = arena["floor_stone"], arena["floor_wet_mask"]
    floor = surface("M_Cour_Sol", BODY_FLOOR,
                    {"Tile": st["tile_m"], "Value": st["stone_value"], "AoStrength": st["ao_strength"], "JointLevel": st["joint_level"], "JointDark": st["joint_dark"],
                     "JointRough": st["joint_rough"], "WearLevel": st["wear_level"], "WearPolish": st["wear_polish"], "Relief": st["normal_strength"],
                     "Wet": 0.55, "WetRough": 0.22, "WetCenter": wet["center"], "WetInner": wet["inner"], "WetOuter": wet["outer"],
                     "CenterDark": 0.82, "CenterRadius": 16.0, "DustEdge": 22.0, "Patch": 0.25, "Vary": 0.0, "Abime": 1.0},
                    {"Tint": (0.82, 0.83, 0.85)}, {"A": "SolA", "Nm": "SolN", "R": "SolR", "O": "SolO", "Hm": "SolH", "P": "GrainA", "Pn": "GrainN", "Mac": "Bruit"})
    metal = surface("M_Cour_Metal", BODY_METAL, {"Rough": 0.5, "Metal": 0.75, "Wear": 0.5, "GlowGain": 0.0, "Abime": 0.0},
                    {"Tint": (0.32, 0.25, 0.17), "Patina": (0.24, 0.29, 0.27), "Glow": (1.0, 0.65, 0.35)}, glow=True)
    cloth = surface("M_Cour_Etoffe", BODY_CLOTH, vectors={"Tint": "#2E2522", "Thread": (0.46, 0.43, 0.37)}, uv1=True, two_sided=True, sway=True)
    far = surface("M_Cour_Lointain", BODY_FAR, {"MistGain": 0.5}, {"Tint": (0.12, 0.122, 0.13), "Mist": "#30333D"}, glow=True)
    furnace = surface("M_Cour_Braise", BODY_FURNACE, {"Gain": 6.0}, time=True, glow=True)
    window = surface("M_Cour_Fenetre", BODY_WINDOW, {"Gain": 2.2}, {"Glow": (1.0, 0.72, 0.42)}, time=True, glow=True)
    moon = surface("M_Cour_Lune", BODY_MOON, {"Gain": 1.4}, {"Tint": (0.74, 0.77, 0.8), "Glow": (0.66, 0.84, 1.0)}, glow=True)
    # gains en éclat affiché : 1 = blanc de l'écran à l'exposition de la carte ; au-delà, le halo prend le relais
    sprites = {"Flamme": sprite("Flamme", 5.0), "Bougie": sprite("Bougie", 7.0), "Poussiere": sprite("Poussiere", 0.36, "#8F9AB0"),
               "Escarbille": sprite("Escarbille", 9.0)}
    mist = build_mist()

    slabs = waves["gate_slabs"]
    day, obs = arena["lighting_jour"], render["observatoire"]
    looks = {
        "Nuit": dict(arena["lighting_peint"], fog=render["nuit"]["fog_color"], far=(0.12, 0.122, 0.13), cap=grade["profiles"]["night"].get("saturation_cap", 1.0)),
        "Jour": dict(arena["lighting_peint_jour"], fog=render["jour"]["fog_color"], far=(0.17, 0.175, 0.19), cap=grade["profiles"]["day"].get("saturation_cap", 1.0)),
        "Obs": dict(arena["lighting_peint"], fog=obs["fog_color"], far=(0.13, 0.135, 0.15), cap=1.0),
    }
    for place, look in looks.items():
        sat = {"Sat": look["cap"]}
        inside = 23.4 if place == "Obs" else 29.5   # au-delà : colonnes et murs, qui restent sombres
        lit = place != "Jour"

        def make(name, parent, scalars=None, vectors=None, keep_sat=True):
            make_instance("{}_{}".format(place, name), parent, dict(sat, **(scalars or {})) if keep_sat else scalars, vectors)

        make("Sol", floor, {"Value": st["stone_value"] * ({"Nuit": 0.83}.get(place, 1.0) if lit else 0.43), "Wet": look["floor_wet"], "WetRough": 0.22 if lit else 0.4, "Patch": 0.25 if lit else 0.35, "Vary": 0.0 if lit else 1.0}, {"Tint": look["floor_tint"] if lit else "#D0C6BC"})   # la teinte de Godot tire sur le mauve : un gris de plus
        pale, mid = look["stone_pale_tint"], look["stone_mid_tint"]
        edge, bleach = (1.7, 0.33 if place == "Nuit" else 0.0) if lit else (0.2, 0.95)   # la nuit, la lune ne lave que le haut des murs
        if not lit:   # les teintes de Godot tirent sur le mauve
            pale, mid = "#9F9482", "#7B7364"   # calcaire : le pied des murs, là où se lisent les ennemis pâles
        make("Pale", stone, {"Edge": edge, "Inside": inside, "Bleach": bleach}, {"Tint": pale})
        make("Milieu", stone, {"Dust": 0.1, "Edge": edge, "Inside": inside, "Bleach": bleach}, {"Tint": mid})
        make("Sombre", stone, {"Moss": 0.05}, {"Tint": (0.42, 0.41, 0.43) if lit else (0.58, 0.59, 0.6)})
        make("Maconnerie", stone, {"Tile": 5.0}, {"Tint": (0.6, 0.55, 0.51)})
        make("Basalte", stone, {"Tile": 9.0, "Relief": 1.2, "Moss": 0.0}, {"Tint": (0.4, 0.4, 0.45) if lit else (0.56, 0.57, 0.58)})
        make("Fut", stone, {"Plain": 1.0, "Edge": edge, "Inside": inside, "Bleach": bleach}, {"Tint": (0.6, 0.55, 0.51) if place == "Obs" else pale})
        make("PaleMobile", stone, {"Plain": 1.0, "Tile": 5.0, "Base": -40.0, "Moss": 0.0, "Dust": 0.0, "Bleach": 0.33 * bleach}, {"Tint": pale})
        make("Dalle", stone, {"Tile": 2.4, "Base": -40.0, "Moss": 0.0, "Relief": 0.5, "Weather": 0.0}, {"Tint": slabs["tint"]})
        make("Incrustation", metal, {"Rough": 0.55, "Metal": 0.6, "Wear": 0.35}, {"Tint": (0.25, 0.25, 0.24)})
        make("Bronze", metal)
        make("BronzeMobile", metal, {"Wear": 0.4, "Rough": 0.42})
        make("Fer", metal, {"Rough": 0.6, "Metal": 0.6, "Wear": 0.45, "Abime": 1.0}, {"Tint": (0.09, 0.09, 0.1), "Patina": (0.17, 0.12, 0.09)})
        make("Cire", metal, {"Rough": 0.55, "Metal": 0.0, "Wear": 0.1, "GlowGain": 0.25 if lit else 0.08}, {"Tint": (0.75, 0.70, 0.6), "Patina": (0.6, 0.54, 0.44)})
        make("Drap", cloth)
        make("Lointain", far, {"MistGain": 0.18 if lit else 0.48}, {"Tint": look["far"], "Mist": look["fog"]})
        make("Braise", furnace)
        make("Fenetre", window, {"Gain": {"Nuit": 2.2, "Jour": 0.35, "Obs": 1.3}[place]})
        make("Lune", moon, {"Gain": 0.4 if lit else 0.1}, None if lit else {"Tint": (0.8, 0.8, 0.78)})
        for name, parent in sprites.items():
            make(name, parent, keep_sat=False)
        make("Brume", mist, {"Density": 0.75 if lit else 0.6},
             {"Low": "#1A2130", "High": "#4A5675"} if place == "Nuit" else ({"Low": "#9AA6B8", "High": "#E4E6E8"} if place == "Jour" else {"Low": "#1C222E", "High": "#4E586C"}),
             keep_sat=False)
        build_grade(place, grade["profiles"]["day" if place == "Jour" else "night"])
    build_skies(day, sun_direction(arena["lighting_peint"]["moon_rotation_deg"]), sun_direction(obs["moon_rotation_deg"]),
                render["jour"]["sun_rotation_deg"])


# --------------------------------------------------------------------------------------------------------------------
# Cartes
# --------------------------------------------------------------------------------------------------------------------
def build_map(level, map_id):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    path = "/Game/BestSlayer/Maps/" + level
    if eal.does_asset_exist(path):
        les.load_level(path)
        # la navigation enregistrée part aussi : gardée, elle reste périmée en jeu (leçon de L_Fonderie)
        for actor in eas.get_all_level_actors():
            if (isinstance(actor, (unreal.BSCourArenaActor, unreal.PlayerStart, unreal.TargetPoint, unreal.NavMeshBoundsVolume))
                    or "NavMesh" in actor.get_class().get_name() or "NavData" in actor.get_class().get_name()):
                eas.destroy_actor(actor)
    else:
        les.new_level(path)
    arena = eas.spawn_actor_from_class(unreal.BSCourArenaActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    arena.set_editor_property("map_id", unreal.Name(map_id))
    arena.rebuild()
    arena.set_actor_label(level[2:])
    for i, start in enumerate(arena.get_hero_starts()):
        at = start.translation
        actor = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(at.x, at.y, at.z + 100.0), start.rotation.rotator())
        actor.set_actor_label("DepartHeros{}".format(i + 1))
    reach_cm = arena.get_play_half_cm() + 300.0
    nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    nav.set_actor_label("Navigation")
    half = nav.get_actor_bounds(False)[1]
    nav.set_actor_scale3d(unreal.Vector(reach_cm / max(half.x, 1.0), reach_cm / max(half.y, 1.0), 800.0 / max(half.z, 1.0)))
    # l'entrée du boss n'est pas figée dans la carte : sa hauteur dépend du relief de la partie (BSArenaStage la pose)
    les.save_current_level()
    report["maps"].append(path)


def main():
    def read(*parts):
        with open(os.path.join(*parts), encoding="utf-8") as f:
            return json.load(f)

    arena, waves, grade = (read(DATA, name) for name in ("arena_layout.json", "arena_waves.json", "arena_grade.json"))
    render = read(PROJECT, "Data", "arena_render_cour.json")
    steps = [("matières", lambda: build_materials(arena, waves, grade, render))]
    steps += [(level, lambda level=level, map_id=map_id: build_map(level, map_id)) for level, map_id in MAPS]
    for label, step in steps:
        try:
            step()
        except Exception as error:   # une étape en échec n'empêche ni les suivantes ni le rapport
            report["errors"].append("{} : {!r}".format(label, error))
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : Cour des Astres Morts construite, {} erreur(s), rapport {}".format(len(report["errors"]), REPORT))


main()
