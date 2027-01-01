"""Matériaux PBR et carte de La Fonderie dans le projet Unreal (Python de l'éditeur Unreal).

Lancer (éditeur fermé), au choix :
  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/arena/build_fonderie.py" -unattended -stdout
  UnrealEditor.exe "<abs>/BestSlayer.uproject" -ExecutePythonScript="<abs>/unreal/tools/arena/build_fonderie.py"
    (la seconde forme ouvre l'éditeur ; le script le ferme à la fin)

Fait, sans rien demander :
 1. importe les textures CC0 du jeu Godot (assets/textures/pbr/<matière>/albedo|normal|rough|ao.jpg)
    dans /Game/BestSlayer/Textures/pbr/<matière>/ (même arborescence que BSAssetPaths) ;
 2. crée le matériau maître M_ArenaPBR (UV en mètres du monde, teinte, désaturation, rugosité, relief, AO)
    et le matériau lumineux M_ArenaEmissive ;
 3. crée les instances lues par ABSArenaActor (/Game/BestSlayer/Arena/Fonderie/MI_Fonderie_*), réglées d'après
    assets/data/arena_fonderie.json (teintes, tailles de motif, rugosité) et unreal/BestSlayer/Data/arena_render.json ;
 4. importe le décor modélisé et ses matières (fonderie/build_fonderie_kit.py) : /Game/BestSlayer/Arena/Fonderie/Kit ;
 5. crée (ou refait) la carte /Game/BestSlayer/Maps/L_Fonderie : l'arène (ABSArenaActor) + un PlayerStart au départ du héros (9 m au sud).
Rapport : BestSlayer/Saved/arena-build.json
"""
import json
import os
import sys

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(TOOLS, "fonderie"), TOOLS, os.path.join(TOOLS, "usure")]
import decor_saturation  # noqa: E402 — module voisin
import usure  # noqa: E402 — fissures, éclats, rouille et coulures

REPO = os.path.normpath(os.path.join(TOOLS, "..", "..", ".."))
PROJECT = os.path.join(REPO, "unreal", "BestSlayer")
DATA = os.path.join(REPO, "assets", "data")
PBR = os.path.join(REPO, "assets", "textures", "pbr")
REPORT = os.path.join(PROJECT, "Saved", "arena-build.json")

TEX_ROOT = "/Game/BestSlayer/Textures/pbr"
MAT_ROOT = "/Game/BestSlayer/Arena/Materials"
INST_ROOT = "/Game/BestSlayer/Arena/Fonderie"
MAP_PATH = "/Game/BestSlayer/Maps/L_Fonderie"

tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
report = {"engine": unreal.SystemLibrary.get_engine_version(), "textures": [], "materials": [], "errors": []}


def srgb_to_linear(hex_color):
    h = hex_color.lstrip("#")
    out = []
    for i in (0, 2, 4):
        c = int(h[i:i + 2], 16) / 255.0
        out.append(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4)
    return unreal.LinearColor(out[0], out[1], out[2], 1.0)


def dir_name(res_dir):
    """res://assets/textures/pbr/sol_dalles_chateau/ → sol_dalles_chateau"""
    return res_dir.rstrip("/").split("/")[-1]


# --------------------------------------------------------------------------------------------------------------------
# 1. Textures
# --------------------------------------------------------------------------------------------------------------------
TEX_KINDS = {
    "albedo": {"srgb": True, "compression": unreal.TextureCompressionSettings.TC_DEFAULT},
    "normal": {"srgb": False, "compression": unreal.TextureCompressionSettings.TC_NORMALMAP},
    "rough": {"srgb": False, "compression": unreal.TextureCompressionSettings.TC_GRAYSCALE},
    "ao": {"srgb": False, "compression": unreal.TextureCompressionSettings.TC_GRAYSCALE},
    "height": {"srgb": False, "compression": unreal.TextureCompressionSettings.TC_GRAYSCALE},
    "metal": {"srgb": False, "compression": unreal.TextureCompressionSettings.TC_GRAYSCALE},
}
# cartes que toutes les matières n'ont pas : leur absence n'est pas une erreur
OPTIONAL_KINDS = ("ao", "height", "metal")


def import_textures(material_dir):
    dest = "{}/{}".format(TEX_ROOT, material_dir)
    textures = {}
    for kind, settings in TEX_KINDS.items():
        source = os.path.join(PBR, material_dir, kind + ".jpg")
        if not os.path.exists(source):
            if kind not in OPTIONAL_KINDS:
                report["errors"].append("texture absente : " + source)
            continue
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", source)
        task.set_editor_property("destination_path", dest)
        task.set_editor_property("destination_name", kind)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        tools.import_asset_tasks([task])
        tex = unreal.load_asset("{}/{}".format(dest, kind))
        if tex is None:
            report["errors"].append("import en échec : " + source)
            continue
        tex.set_editor_property("srgb", settings["srgb"])
        tex.set_editor_property("compression_settings", settings["compression"])
        if kind == "normal":
            # textures CC0 au format OpenGL (Y+) comme Godot ; Unreal attend DirectX (Y-)
            tex.set_editor_property("flip_green_channel", True)
        eal.save_loaded_asset(tex)
        textures[kind] = tex
        report["textures"].append(tex.get_path_name())
    return textures


# --------------------------------------------------------------------------------------------------------------------
# 2. Matériaux maîtres
# --------------------------------------------------------------------------------------------------------------------
def fresh_material(name):
    path = "{}/{}".format(MAT_ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, MAT_ROOT, unreal.Material, unreal.MaterialFactoryNew())


def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def scalar(mat, name, value, x, y):
    e = expr(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    return e


def vector_rgb(mat, name, color, x, y):
    e = expr(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", color)
    mask = expr(mat, unreal.MaterialExpressionComponentMask, x + 200, y)
    for c in ("r", "g", "b"):
        mask.set_editor_property(c, True)
    mask.set_editor_property("a", False)
    mel.connect_material_expressions(e, "", mask, "")
    return mask


def tex_param(mat, name, texture, sampler, uv, x, y):
    e = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("texture", texture)
    e.set_editor_property("sampler_type", sampler)
    mel.connect_material_expressions(uv, "", e, "UVs")
    return e


def lerp(mat, a, a_out, b, b_out, alpha, alpha_out, x, y):
    e = expr(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    mel.connect_material_expressions(a, a_out, e, "A")
    mel.connect_material_expressions(b, b_out, e, "B")
    mel.connect_material_expressions(alpha, alpha_out, e, "Alpha")
    return e


def multiply(mat, a, a_out, b, b_out, x, y):
    e = expr(mat, unreal.MaterialExpressionMultiply, x, y)
    mel.connect_material_expressions(a, a_out, e, "A")
    mel.connect_material_expressions(b, b_out, e, "B")
    return e


def constant(mat, value, x, y):
    e = expr(mat, unreal.MaterialExpressionConstant, x, y)
    e.set_editor_property("r", value)
    return e


def build_pbr_master(defaults):
    """UV = coordonnées en mètres du monde (posées par ABSArenaActor) × Echelle (= 1 / taille du motif en m)."""
    mat = fresh_material("M_ArenaPBR")
    uv0 = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    echelle = scalar(mat, "Echelle", 1.0 / 6.0, -1400, 120)
    uv = multiply(mat, uv0, "", echelle, "", -1200, 40)

    albedo = tex_param(mat, "Albedo", defaults["albedo"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, uv, -1000, -400)
    normal = tex_param(mat, "Normale", defaults["normal"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, uv, -1000, 0)
    rough = tex_param(mat, "Rugosite", defaults["rough"], unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, uv, -1000, 300)
    ao = tex_param(mat, "AO", defaults["ao"], unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, uv, -1000, 600)

    # couleur : albédo désaturé (DA : grandes surfaces désaturées) × teinte × valeur
    desat = expr(mat, unreal.MaterialExpressionDesaturation, -700, -400)
    mel.connect_material_expressions(albedo, "RGB", desat, "")
    mel.connect_material_expressions(scalar(mat, "Desaturation", 0.8, -900, -250), "", desat, "Fraction")
    tint = vector_rgb(mat, "Teinte", unreal.LinearColor(1, 1, 1, 1), -900, -600)
    colored = multiply(mat, desat, "", tint, "", -500, -450)
    base = multiply(mat, colored, "", scalar(mat, "Valeur", 1.0, -700, -200), "", -300, -400)
    flat = expr(mat, unreal.MaterialExpressionConstant3Vector, -700, 80)
    flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
    nrm = lerp(mat, flat, "", normal, "RGB", scalar(mat, "Relief", 1.0, -700, 160), "", -400, 40)
    rgh = lerp(mat, scalar(mat, "RugositeMin", 0.6, -700, 260), "", scalar(mat, "RugositeMax", 0.95, -700, 340), "",
               rough, "R", -400, 300)
    # couche d'usure (usure/usure.py) par-dessus : Abime = (pierre abîmée, métal rouillé), nulle par défaut
    inputs = [("Base", base, ""), ("Rgh", rgh, ""), ("Met", scalar(mat, "Metal", 0.0, -400, 800), ""), ("Uv", uv0, ""),
              ("Pos", expr(mat, unreal.MaterialExpressionLocalPosition, -1400, 900), ""), ("VN", expr(mat, unreal.MaterialExpressionVertexNormalWS, -1400, 1000), ""),
              ("Abime", vector_rgb(mat, "Abime", unreal.LinearColor(0, 0, 0, 0), -1400, 1100), "")] + usure.noeuds(unreal, mat, report)
    col = custom(mat, "PbrCouleur", usure.ARENA_PBR + "return max(col, 0.0);", inputs, F3, -100, -400)
    mel.connect_material_property(decor_saturation.fade(mat, col, report), "", unreal.MaterialProperty.MP_BASE_COLOR)
    worn = custom(mat, "PbrNormale", usure.ARENA_PBR + "return normalize(float3(Nrm.xy + tilt.xy, max(Nrm.z, 0.2)));", inputs + [("Nrm", nrm, "")], F3, -100, 40)
    mel.connect_material_property(worn, "", unreal.MaterialProperty.MP_NORMAL)
    misc = custom(mat, "PbrRugositeMetal", usure.ARENA_PBR + "return float3(saturate(tex_r), saturate(metal), 0.0);", inputs, F3, -100, 300)
    mel.connect_material_property(mask(mat, misc, "r", 200, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(mask(mat, misc, "g", 200, 400), "", unreal.MaterialProperty.MP_METALLIC)

    occ = lerp(mat, constant(mat, 1.0, -700, 560), "", ao, "R", scalar(mat, "ForceAO", 1.0, -700, 640), "", -400, 600)
    mel.connect_material_property(occ, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)

    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())
    return mat


def build_emissive_master():
    """Braises et métal en fusion : couleur × intensité (nits), lente respiration (pas de clignotement)."""
    mat = fresh_material("M_ArenaEmissive")
    color = vector_rgb(mat, "Couleur", unreal.LinearColor(1.0, 0.3, 0.05, 1), -900, 0)
    intensity = scalar(mat, "Intensite", 40.0, -900, 150)
    time = expr(mat, unreal.MaterialExpressionTime, -1100, 300)
    speed = multiply(mat, time, "", scalar(mat, "Respiration", 1.3, -1100, 400), "", -900, 300)
    sine = expr(mat, unreal.MaterialExpressionSine, -700, 300)
    mel.connect_material_expressions(speed, "", sine, "")
    amp = multiply(mat, sine, "", constant(mat, 0.12, -700, 400), "", -500, 300)
    breathe = expr(mat, unreal.MaterialExpressionAdd, -350, 300)
    mel.connect_material_expressions(amp, "", breathe, "A")
    mel.connect_material_expressions(constant(mat, 0.88, -500, 420), "", breathe, "B")
    lit = multiply(mat, color, "", intensity, "", -600, 50)
    emissive = multiply(mat, lit, "", breathe, "", -200, 100)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    black = expr(mat, unreal.MaterialExpressionConstant3Vector, -400, -150)
    black.set_editor_property("constant", unreal.LinearColor(0.02, 0.015, 0.01, 1))
    mel.connect_material_property(black, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(constant(mat, 0.6, -400, 500), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())
    return mat


def import_single(source, dest_dir, name, srgb):
    """Texture isolée (bruits du jeu Godot) : linéaire, sans compression de normale."""
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", dest_dir)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    tex = unreal.load_asset("{}/{}".format(dest_dir, name))
    if tex is None:
        report["errors"].append("import en échec : " + source)
        return None
    tex.set_editor_property("srgb", srgb)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    eal.save_loaded_asset(tex)
    report["textures"].append(tex.get_path_name())
    return tex


def tex_object(mat, name, texture, sampler, x, y):
    e = expr(mat, unreal.MaterialExpressionTextureObjectParameter, x, y)
    e.set_editor_property("parameter_name", name)
    if texture is not None:
        e.set_editor_property("texture", texture)
    e.set_editor_property("sampler_type", sampler)
    return e


def custom(mat, desc, code, inputs, output_type, x, y):
    """Nœud HLSL : inputs = [(nom, expression, sortie)] ; une texture d'entrée « T » se lit avec T et TSampler."""
    e = expr(mat, unreal.MaterialExpressionCustom, x, y)
    e.set_editor_property("description", desc)
    e.set_editor_property("code", code)
    e.set_editor_property("output_type", output_type)
    pins = []
    for name, _, _ in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        pins.append(ci)
    e.set_editor_property("inputs", pins)
    for name, src, out in inputs:
        if not mel.connect_material_expressions(src, out, e, name):
            report["errors"].append("{} : entrée {} non branchée".format(desc, name))
    return e


def mask(mat, src, channels, x, y):
    m = expr(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        m.set_editor_property(c, c in channels)
    mel.connect_material_expressions(src, "", m, "")
    return m


GREY = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
COLOR = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
NORMAL = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
LINEAR = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
F4 = unreal.CustomMaterialOutputType.CMOT_FLOAT4

# Sol de pierre : portage de assets/shaders/pbr_floor.gdshader (étapes 1, 3 et 4 ; pas les plaques encastrées ni le
# parallaxe). Repère : p = (x, z) de Godot en m = (Y, -X) d'Unreal / 100, centre de la cour à l'origine de l'acteur.
FLOOR_PROLOGUE = usure.HLSL + """
float2 p = float2(Pos.y, -Pos.x) * 0.01;
float m_big = Texture2DSample(Macro, MacroSampler, p / 47.0).r;
float m_mix = Texture2DSample(Macro, MacroSampler, p / 13.0 + float2(0.41, 0.17)).b;
float m_wet = Texture2DSample(Macro, MacroSampler, p / 9.0 + float2(0.13, 0.29)).g;
float2 ua = p / StoneM;
float2 ub = float2(p.y, -p.x) / (StoneM * 1.13) + float2(0.37, 0.61);
float ha = Texture2DSample(StoneHgt, StoneHgtSampler, ua).r;
float hb = Texture2DSample(StoneHgt, StoneHgtSampler, ub).r;
float wb = smoothstep(0.35, 0.65, m_mix);
float k = smoothstep(-0.08, 0.08, hb * wb - ha * (1.0 - wb));
float3 col = lerp(Texture2DSample(StoneAlb, StoneAlbSampler, ua).rgb, Texture2DSample(StoneAlb, StoneAlbSampler, ub).rgb, k);
float3 colm = lerp(Texture2DSampleLevel(StoneAlb, StoneAlbSampler, ua, 8.0).rgb, Texture2DSampleLevel(StoneAlb, StoneAlbSampler, ub, 8.0).rgb, k);
float edge_d = max(abs(p.x), abs(p.y));
col = lerp(colm, col, lerp(Contrast.x, Contrast.y, smoothstep(Contrast.z, Contrast.w, edge_d)));
float rough = lerp(Texture2DSample(StoneRgh, StoneRghSampler, ua).r, Texture2DSample(StoneRgh, StoneRghSampler, ub).r, k);
float ao = lerp(Texture2DSample(StoneAO, StoneAOSampler, ua).r, Texture2DSample(StoneAO, StoneAOSampler, ub).r, k);
float height = lerp(ha, hb, k);
float2 na = Texture2DSample(StoneNrm, StoneNrmSampler, ua).xy * 2.0 - 1.0;
float2 nb = Texture2DSample(StoneNrm, StoneNrmSampler, ub).xy * 2.0 - 1.0;
// normales importées en DirectX (vert inversé) ; inclinaisons de Godot (A : u -> +x ; B tournée de 90 degrés) en axes d'Unreal
float3 tilt = lerp(float3(-na.y, na.x, 0.0), float3(-nb.x, -nb.y, 0.0), k) * Tone.w;
rough = lerp(Rough.x, Rough.y, rough);
const float3 LUMA = float3(0.2126, 0.7152, 0.0722);
col = lerp(dot(col, LUMA).xxx, col, Tone.x) * Tint * Tone.y;
col *= 1.0 + (m_big - 0.5) * 2.0 * Tone.z;
col *= lerp(1.0, 1.0 - Wear.x, smoothstep(0.55, 0.85, m_mix) * (1.0 - height));
if (Wear.y > 0.0)
{
    float t1 = Texture2DSample(Macro, MacroSampler, p / 3.1 + float2(0.71, 0.05)).r - 0.5;
    float t2 = Texture2DSample(Macro, MacroSampler, p / 1.3 + float2(0.23, 0.83)).b - 0.5;
    float tv = (t1 * 1.4 + t2 * 0.6) * Wear.y;
    float3 hue = lerp(float3(0.97, 1.0, 1.04), float3(1.05, 1.0, 0.93), saturate(0.5 + t1 * 3.0));
    col *= (1.0 + tv) * lerp(float3(1.0, 1.0, 1.0), hue, min(Wear.y * 4.0, 1.0));
}
float crev = Wear.z * smoothstep(Wear.w, Wear.w * 0.45, height);
col = lerp(col, col * CrevTint * 0.55, crev);
rough = lerp(rough, 1.0, crev);
ao *= 1.0 - crev * 0.5;
float polish = Rough.z * smoothstep(0.62, 0.85, height) * smoothstep(0.3, 0.7, m_big);
rough = lerp(rough, rough * 0.55, polish);
col *= 1.0 + polish * 0.12;
""" + usure.ARENA_SOL + """
if (Edge.x > 0.0)
{
    col *= lerp(1.0, Edge.z, smoothstep(Edge.x - Edge.y, Edge.x, edge_d));
}
float wet_here = lerp(min(Wet.x, Wet.y), Wet.x, smoothstep(Wet.z, max(Wet.w, Wet.z + 0.001), edge_d));
float damp = wet_here * smoothstep(0.2, 0.5, m_wet);
float level = wet_here * (Puddle.x + (m_wet - 0.5) * Puddle.y);
float puddle = smoothstep(-0.02, 0.04, level - height);
col *= lerp(1.0, Damp.x, damp);
rough = lerp(rough, min(rough, Damp.y), damp);
col *= lerp(1.0, Puddle.z, puddle);
rough = lerp(rough, Puddle.w, puddle);
tilt *= 1.0 - puddle * 0.95;
float ao_out = lerp(1.0, ao, Rough.w);
"""


def vec4_param(mat, name, values, x, y):
    """Paramètre vecteur à 4 composantes : la sortie par défaut d'un VectorParameter n'a que RGB (float3), d'où
    l'erreur « swizzle 'w' out of bounds » (PC, 2026-12-21) ; on y raccroche A par un AppendVector."""
    e = expr(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(*values))
    app = expr(mat, unreal.MaterialExpressionAppendVector, x + 220, y)
    mel.connect_material_expressions(e, "", app, "A")
    mel.connect_material_expressions(e, "A", app, "B")
    return app


def build_floor_master(tex, macro):
    """M_ArenaFloor : sol de pierre du jeu (pbr_floor.gdshader) ; réglages groupés en vecteurs (instance MI_Fonderie_Sol)."""
    mat = fresh_material("M_ArenaFloor")
    mat.set_editor_property("tangent_space_normal", False)
    pos = expr(mat, unreal.MaterialExpressionLocalPosition, -1600, -200)
    vn = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1600, 0)
    t = {
        "StoneAlb": tex_object(mat, "Albedo", tex.get("albedo"), COLOR, -1600, 200),
        "StoneNrm": tex_object(mat, "Normale", tex.get("normal"), NORMAL, -1600, 400),
        "StoneRgh": tex_object(mat, "Rugosite", tex.get("rough"), GREY, -1600, 600),
        "StoneAO": tex_object(mat, "AO", tex.get("ao"), GREY, -1600, 800),
        "StoneHgt": tex_object(mat, "Hauteur", tex.get("height"), GREY, -1600, 1000),
        "Macro": tex_object(mat, "Bruit", macro, LINEAR, -1600, 1200),
    }
    v = {
        "Contrast": vec4_param(mat, "Contraste", (0.5, 0.85, 8.0, 18.0), -1300, -400),
        "Tone": vec4_param(mat, "Ton", (0.18, 0.42, 0.16, 1.15), -1300, -300),
        "Wear": vec4_param(mat, "Usure", (0.3, 0.22, 0.8, 0.52), -1300, -200),
        "Rough": vec4_param(mat, "Rugosites", (0.6, 0.95, 0.4, 1.0), -1300, -100),
        "Edge": vec4_param(mat, "Bordure", (25.0, 7.0, 0.7, 0.0), -1300, 0),
        "Wet": vec4_param(mat, "Eau", (1.0, 0.0, 12.0, 18.0), -1300, 100),
        "Damp": vec4_param(mat, "Humide", (0.78, 0.4, 0.0, 0.0), -1300, 200),
        "Puddle": vec4_param(mat, "Flaques", (0.78, 0.8, 0.5, 0.04), -1300, 300),
    }
    tint = vector_rgb(mat, "Teinte", unreal.LinearColor(1, 1, 1, 1), -1300, 400)
    crev = vector_rgb(mat, "TeinteJoints", unreal.LinearColor(0.55, 0.5, 0.45, 1), -1300, 500)
    # StoneM : taille d'une dalle (m), entrée oubliée au premier passage (« undeclared identifier 'StoneM' », PC 21/12)
    stone_m = scalar(mat, "TailleDalle", 6.0, -1300, 600)
    inputs = [("Pos", pos, ""), ("VN", vn, ""), ("Tint", tint, ""), ("CrevTint", crev, ""), ("StoneM", stone_m, "")]
    inputs += [(k, e, "") for k, e in t.items()]
    inputs += [(k, e, "") for k, e in v.items()] + usure.noeuds(unreal, mat, report)
    col = custom(mat, "SolCouleur", FLOOR_PROLOGUE + "return col;", inputs, F3, -700, -300)
    nrm = custom(mat, "SolNormale", FLOOR_PROLOGUE + "return normalize(VN + tilt);", inputs, F3, -700, 0)
    misc = custom(mat, "SolRugositeAO", FLOOR_PROLOGUE + "return float3(rough, ao_out, 0.0);", inputs, F3, -700, 300)
    mel.connect_material_property(decor_saturation.fade(mat, col, report), "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(mask(mat, misc, "r", -400, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(mask(mat, misc, "g", -400, 400), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    mel.connect_material_property(constant(mat, 0.0, -400, 500), "", unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())
    return mat


# Métal en fusion : portage de assets/shaders/fonderie_molten.gdshader (mode 0 gueule, 1 coulée ; sans parallaxe).
# UV = repère de la boîte posé par FBSArenaMeshBuilder::AddBoxUV (gueule : 0-1, bas = 0 ; coulée : travers, long).
MOLTEN_PROLOGUE = """
float t = TimeS * Anim.x + Anim.w;
float pulse = 1.0 + Anim.y * (sin(TimeS * 1.3 + Anim.w * 7.0) * 0.6 + sin(TimeS * 3.1 + Anim.w) * 0.4);
float hot = 0.0;
float open = 1.0;
if (Anim.z < 0.5)
{
    float a = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 0.9, UV.y * 0.5 - t)).r;
    float b = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 1.9 + 0.31, UV.y * 1.1 - t * 1.6)).b;
    float rise = a * 0.6 + b * 0.4;
    float bath = 1.0 - smoothstep(0.05, 0.4, UV.y);
    float tongues = smoothstep(0.3, 0.6, rise + bath * 0.3 - UV.y * 0.18);
    float veins = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 0.7 + 0.12, UV.y * 0.45 - t * 0.5)).g;
    hot = saturate(0.18 + bath * 0.5 + tongues * 0.5 + smoothstep(0.55, 0.9, veins) * 0.25);
    float frame = smoothstep(0.0, 0.14, UV.x) * smoothstep(1.0, 0.86, UV.x) * smoothstep(1.0, 0.7, UV.y);
    hot *= lerp(0.15, 1.0, frame);
}
else
{
    float flow = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 0.6, UV.y * 0.3 + t)).r * 0.6
        + Texture2DSample(Noise, NoiseSampler, float2(UV.x * 1.4 + 0.5, UV.y * 0.7 + t * 1.6)).b * 0.4;
    float3 c = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 0.5 + 0.2, UV.y * 0.25 + t * 0.5)).rgb;
    open = max(smoothstep(0.45, 0.8, c.g), 1.0 - smoothstep(Crust - 0.1, Crust + 0.1, c.r));
    float center = 1.0 - abs(UV.x - 0.5) * 2.0;
    hot = saturate(flow * 0.6 + center * 0.45) * lerp(0.1, 1.0, open);
}
float3 ramp = lerp(Deep, Body, smoothstep(0.0, 0.6, hot));
ramp = lerp(ramp, Core, smoothstep(0.6, 1.0, hot));
float shape = Anim.z < 0.5 ? (0.1 + hot * hot * 1.1) : hot;
"""


def build_molten_master(noise):
    mat = fresh_material("M_ArenaMolten")
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1400, -200)
    time = expr(mat, unreal.MaterialExpressionTime, -1400, -100)
    inputs = [
        ("UV", uv, ""), ("TimeS", time, ""),
        ("Noise", tex_object(mat, "Bruit", noise, LINEAR, -1400, 0), ""),
        ("Anim", vec4_param(mat, "Animation", (0.35, 0.18, 0.0, 0.0), -1400, 200), ""),
        ("Crust", scalar(mat, "Croute", 0.55, -1400, 300), ""),
        ("Energy", scalar(mat, "Intensite", 60.0, -1400, 400), ""),
        ("Deep", vector_rgb(mat, "Profond", unreal.LinearColor(0.04, 0.007, 0.0015, 1), -1400, 500), ""),
        ("Body", vector_rgb(mat, "Corps", unreal.LinearColor(1.0, 0.2, 0.025, 1), -1400, 600), ""),
        ("Core", vector_rgb(mat, "Coeur", unreal.LinearColor(1.0, 0.77, 0.34, 1), -1400, 700), ""),
        ("CrustCol", vector_rgb(mat, "TeinteCroute", unreal.LinearColor(0.05, 0.035, 0.03, 1), -1400, 800), ""),
    ]
    em = custom(mat, "FusionEmission", MOLTEN_PROLOGUE + "return ramp * shape * Energy * pulse;", inputs, F3, -800, -100)
    base = custom(mat, "FusionCroute", MOLTEN_PROLOGUE + "return float4(lerp(CrustCol, 0.0, open), lerp(0.85, 0.3, open));",
                  inputs, F4, -800, 200)
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(mask(mat, base, "rgb", -500, 200), "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(mask(mat, base, "a", -500, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())
    return mat


# Fer de la porte : triplanaire dans le repère du modèle (StandardMaterial3D triplanaire local de forge_door.gd).
TRI_PROLOGUE = """
float3 w = pow(abs(LN), 4.0);
w /= max(w.x + w.y + w.z, 1e-4);
float3 q = LP * Par.x;
float2 uvx = q.yz, uvy = q.xz, uvz = q.xy;
float3 col = Texture2DSample(Alb, AlbSampler, uvx).rgb * w.x + Texture2DSample(Alb, AlbSampler, uvy).rgb * w.y + Texture2DSample(Alb, AlbSampler, uvz).rgb * w.z;
float rgh = Texture2DSample(Rgh, RghSampler, uvx).r * w.x + Texture2DSample(Rgh, RghSampler, uvy).r * w.y + Texture2DSample(Rgh, RghSampler, uvz).r * w.z;
float mtl = Texture2DSample(Mtl, MtlSampler, uvx).r * w.x + Texture2DSample(Mtl, MtlSampler, uvy).r * w.y + Texture2DSample(Mtl, MtlSampler, uvz).r * w.z;
float occ = Texture2DSample(AO, AOSampler, uvx).r * w.x + Texture2DSample(AO, AOSampler, uvy).r * w.y + Texture2DSample(AO, AOSampler, uvz).r * w.z;
float2 nx = (Texture2DSample(Nrm, NrmSampler, uvx).xy * 2.0 - 1.0) * Par.w;
float2 ny = (Texture2DSample(Nrm, NrmSampler, uvy).xy * 2.0 - 1.0) * Par.w;
float2 nz = (Texture2DSample(Nrm, NrmSampler, uvz).xy * 2.0 - 1.0) * Par.w;
// mélange « whiteout » : chaque projection incline la normale du modèle dans son plan
float3 tx = float3(abs(LN.x), nx.x + LN.y, nx.y + LN.z) * float3(sign(LN.x), 1.0, 1.0);
float3 ty = float3(ny.x + LN.x, abs(LN.y), ny.y + LN.z) * float3(1.0, sign(LN.y), 1.0);
float3 tz = float3(nz.x + LN.x, nz.y + LN.y, abs(LN.z)) * float3(1.0, 1.0, sign(LN.z));
float3 nl = normalize(tx * w.x + ty * w.y + tz * w.z);
"""


def build_triplanar_master(defaults):
    mat = fresh_material("M_ArenaTriplanar")
    mat.set_editor_property("tangent_space_normal", False)
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -1600, -300)
    vn = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1800, -150)
    ln = expr(mat, unreal.MaterialExpressionTransform, -1600, -150)
    ln.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD)
    ln.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    mel.connect_material_expressions(vn, "", ln, "")
    inputs = [
        ("LP", lp, ""), ("LN", ln, ""),
        ("Alb", tex_object(mat, "Albedo", defaults.get("albedo"), COLOR, -1600, 0), ""),
        ("Nrm", tex_object(mat, "Normale", defaults.get("normal"), NORMAL, -1600, 200), ""),
        ("Rgh", tex_object(mat, "Rugosite", defaults.get("rough"), GREY, -1600, 400), ""),
        ("Mtl", tex_object(mat, "Metal", defaults.get("metal"), GREY, -1600, 600), ""),
        ("AO", tex_object(mat, "AO", defaults.get("ao") or defaults.get("rough"), GREY, -1600, 800), ""),
        # x : répétitions par cm du modèle (Godot : uv1_scale par m / 100) ; y : métal ; z : rugosité ; w : relief
        ("Par", vec4_param(mat, "Reglages", (0.0045, 0.55, 0.85, 1.4), -1600, 1000), ""),
        ("UseAO", scalar(mat, "ForceAO", 1.0, -1600, 1100), ""),
        ("Tint", vector_rgb(mat, "Teinte", unreal.LinearColor(1, 1, 1, 1), -1600, 1200), ""),
    ]
    col = custom(mat, "FerCouleur", TRI_PROLOGUE + "return col * Tint;", inputs, F3, -800, -200)
    nrm = custom(mat, "FerNormale", TRI_PROLOGUE + "return nl;", inputs, F3, -800, 100)
    misc = custom(mat, "FerReglages", TRI_PROLOGUE + "return float3(rgh * Par.z, mtl * Par.y, lerp(1.0, occ, UseAO));",
                  inputs, F3, -800, 400)
    to_world = expr(mat, unreal.MaterialExpressionTransform, -500, 100)
    to_world.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    to_world.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    mel.connect_material_expressions(nrm, "", to_world, "")
    mel.connect_material_property(decor_saturation.fade(mat, col, report), "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(to_world, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(mask(mat, misc, "r", -500, 400), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(mask(mat, misc, "g", -500, 500), "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(mask(mat, misc, "b", -500, 600), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    # Battants de la porte importés en SkeletalMesh, cadre en Nanite : sans ces drapeaux, le jeu lancé hors de l'éditeur
    # les montre avec le matériau par défaut (partie du 2026-12-22 : porte grise et lisse).
    for usage in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_NANITE):
        mel.set_material_usage(mat, usage)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())
    return mat


# --------------------------------------------------------------------------------------------------------------------
# 3. Instances de la Fonderie
# --------------------------------------------------------------------------------------------------------------------
def instance(name, parent, scalars=None, vectors=None, textures=None):
    path = "{}/{}".format(INST_ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = tools.create_asset(name, INST_ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    scalars = dict(scalars or {})
    if textures is not None and parent.get_name() == "M_ArenaPBR" and "AO" not in textures:
        # matière sans carte AO (métaux) : pas d'occlusion, sinon l'AO du sol (texture par défaut) s'y imprimerait
        scalars["ForceAO"] = 0.0
    for k, v in scalars.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, float(v))
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, v)
    for k, v in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(mi, k, v)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    report["materials"].append(mi.get_path_name())
    return mi


def pbr_textures(tex):
    """Seules les cartes présentes : certaines matières CC0 n'ont pas d'AO (metal_plaques_rouille, porte_fer_forge)."""
    names = {"albedo": "Albedo", "normal": "Normale", "rough": "Rugosite", "ao": "AO"}
    return {param: tex[kind] for kind, param in names.items() if kind in tex}


def build_instances(arena, render, pbr, emissive, floor_mat, molten, noise):
    floor = arena["floor"]
    relief = arena["relief"]
    stone = relief["stone"]["scan"]
    scans = relief["scans"]
    islands = arena["islands"]

    loaded = {}

    def tex(res_dir):
        d = dir_name(res_dir)
        if d not in loaded:
            loaded[d] = import_textures(d)
        return loaded[d]

    # Sol : le sol de pierre du jeu (pbr_floor.gdshader), réglé par arena_fonderie.json > floor, valeur pour valeur :
    # double lecture tournée + bruit à grande échelle (plus de répétition), contraste bas au centre, joints, usure,
    # suie au pied des murs, humidité et flaques en bordure seulement (centre mat)
    # Corrections propres à Unreal (arena_render.json > floor_*) : sous Lumen et l'exposition fixe, le sol de Godot
    # ressortait gris clair, bruité et brillant ; la cour doit rester sombre et mate (art bible, relecture du 2026-12-22).
    f = dict(floor)
    f["value"] = floor["value"] * render.get("floor_value_scale", 1.0)
    f["stone_normal_strength"] = floor["stone_normal_strength"] * render.get("floor_normal_scale", 1.0)
    f["rough_min"] = max(floor["rough_min"], render.get("floor_rough_min", 0.0))
    f["rough_max"] = max(floor["rough_max"], f["rough_min"])
    f["wear_polish"] = floor["wear_polish"] * render.get("floor_polish_scale", 1.0)
    f["stain_dark"] = floor["stain_dark"] * render.get("floor_stain_scale", 1.0)
    f["macro_variation"] = floor["macro_variation"] * render.get("floor_macro_scale", 1.0)
    L = unreal.LinearColor
    instance("MI_Fonderie_Sol", floor_mat, {"TailleDalle": f["stone_m"]},
             {"Teinte": srgb_to_linear(f["tint"]), "TeinteJoints": srgb_to_linear(f["crevice_tint"]),
              "Contraste": L(f["center_contrast"], f["edge_contrast"], f["contrast_inner"], f["contrast_outer"]),
              "Ton": L(f["saturation"], f["value"], f["macro_variation"], f["stone_normal_strength"]),
              "Usure": L(f["stain_dark"], f["tone_variation"], f["crevice_dark"], f["crevice_height"]),
              "Rugosites": L(f["rough_min"], f["rough_max"], f["wear_polish"], f["ao_strength"]),
              "Bordure": L(arena["half"] + f["edge_offset"], f["edge_width"], f["edge_dark"], 0.0),
              # eau : atténuée sous Lumen (arena_render.json > floor_wet_scale, floor_puddle_dark_min)
              "Eau": L(f["wet_amount"] * render.get("floor_wet_scale", 1.0), f["wet_center"], f["wet_inner"], f["wet_outer"]),
              "Humide": L(f["damp_dark"], f["damp_rough"], 0.0, 0.0),
              "Flaques": L(f["puddle_level"], f["puddle_spread"], max(f["puddle_dark"], render.get("floor_puddle_dark_min", 0.0)),
                           f["puddle_rough"])})

    # Pierre des arcades : scan ramené à sa moyenne (scan_mean) puis teinté (scan_tint), comme stone_relief.gd
    t = tex(stone["dir"])
    instance("MI_Fonderie_Pierre", pbr,
             {"Echelle": 1.0 / stone["scan_tile_m"], "Desaturation": 1.0 - stone["scan_saturation"],
              "Valeur": stone["scan_contrast"] / max(stone["scan_mean"], 0.01), "Relief": stone["scan_normal_strength"],
              "ForceAO": stone["scan_ao_strength"], "RugositeMin": 0.7, "RugositeMax": 0.98, "Metal": 0.0},
             {"Teinte": srgb_to_linear(stone["scan_tint"]), "Abime": L(1.0, 0.0, 0.0, 0.0)}, pbr_textures(t))

    # Fond des alcôves : pierre de château, couleur de fond (alcoves.back_color)
    dark = scans["dark"]
    t = tex(dark["dir"])
    instance("MI_Fonderie_PierreSombre", pbr,
             {"Echelle": 1.0 / dark["tile_m"], "Desaturation": 0.85, "Valeur": 1.0 / max(dark["mean"], 0.01),
              "Relief": dark["normal"], "RugositeMin": arena["alcoves"]["back_roughness"] - 0.1,
              "RugositeMax": arena["alcoves"]["back_roughness"], "Metal": 0.0},
             {"Teinte": srgb_to_linear(arena["alcoves"]["back_color"]), "Abime": L(1.0, 0.0, 0.0, 0.0)}, pbr_textures(t))

    # Fer rouillé : plaques rouillées, teinte grise des îlots (islands.metal_tint) ; la rouille reste peu saturée
    rust = scans["rust"]
    t = tex(rust["dir"])
    instance("MI_Fonderie_Rouille", pbr,
             {"Echelle": 1.0 / rust["tile_m"], "Desaturation": 0.45, "Valeur": 0.33 / max(rust["mean"], 0.01),
              "Relief": 1.0, "RugositeMin": 0.55, "RugositeMax": 0.92, "Metal": islands["metal_metallic"]},
             {"Teinte": srgb_to_linear(islands["metal_tint"]), "Abime": L(0.0, 0.7, 0.0, 0.0)}, pbr_textures(t))

    # Acier forgé : porte de fer, métal sombre
    steel = scans["steel"]
    t = tex(steel["dir"])
    instance("MI_Fonderie_Acier", pbr,
             {"Echelle": 1.0 / steel["tile_m"], "Desaturation": 0.7, "Valeur": 0.2 / max(steel["mean"], 0.01),
              "Relief": steel["normal"], "RugositeMin": 0.35, "RugositeMax": 0.75, "Metal": floor["metal_metallic"]},
             {"Teinte": srgb_to_linear(floor["metal_tint"]), "Abime": L(0.0, 0.9, 0.0, 0.0)}, pbr_textures(t))

    forges = arena["forges"]
    instance("MI_Fonderie_Braise", emissive, {"Intensite": render["ember_emissive"], "Respiration": 1.3},
             {"Couleur": srgb_to_linear(forges["ember_color"])})
    # métal en fusion : gueule (mode 0) et coulée (mode 1), énergies de Godot × nits par unité d'énergie
    fur = forges["furnace"]
    nits = render["molten_nits_per_energy"]
    colors = {"Profond": srgb_to_linear(fur["molten_deep"]), "Corps": srgb_to_linear(fur["mouth_color"]),
              "Coeur": srgb_to_linear(fur["molten_core"])}
    for name, mode, energy, scroll in (("MI_Fonderie_Gueule", 0.0, fur["mouth_energy"], fur["molten_scroll"]),
                                       ("MI_Fonderie_Coulee", 1.0, fur["run_energy"], fur["molten_scroll"] * 0.6)):
        vec = dict(colors)
        vec["Animation"] = unreal.LinearColor(scroll, fur["breathe"], mode, 0.0)
        # la gueule a sa propre atténuation (arena_render.json > furnace_mouth_scale) : à pleine valeur, le four brûlait au
        # blanc depuis la caméra de jeu et perdait ses langues de chaleur (relecture du 2026-12-22)
        scale = render.get("furnace_mouth_scale", 1.0) if mode == 0.0 else 1.0
        instance(name, molten, {"Intensite": energy * nits * scale, "Croute": fur["crust"]}, vec)


# --------------------------------------------------------------------------------------------------------------------
# 3 bis. Porte de forge (modèle du jeu Godot, présentation seulement)
# --------------------------------------------------------------------------------------------------------------------
DOOR_GLB = os.path.join(REPO, "assets", "models", "environment", "env_porte_forge.glb")
DOOR_ROOT = "/Game/BestSlayer/Arena/Fonderie/Porte"
DOOR_PIECES = ("Cadre", "BattantG", "BattantD", "BarreG", "BarreD")


def build_door(tri):
    """Importe env_porte_forge.glb, renomme ses maillages SM_Porte_<nœud> (lus par ABSArenaActor) et habille ses
    emplacements de matière comme forge_door.gd > _dress (porte_fer = tôle, porte_cadre = cadre, le reste = ferrures)."""
    look = json.load(open(os.path.join(DATA, "bosses.json"), encoding="utf-8"))["contremaitre"]["arrival"]["door"]
    scale = look.get("tex_scale", 0.45) / 100.0
    rough = look.get("roughness", 0.85)

    def mi(name, folder, tint, metal, uv_scale):
        t = import_textures(folder)
        tex = {"Albedo": t.get("albedo"), "Normale": t.get("normal"), "Rugosite": t.get("rough")}
        if "metal" in t:
            tex["Metal"] = t["metal"]
        scalars = {"ForceAO": 1.0 if "ao" in t else 0.0}
        if "ao" in t:
            tex["AO"] = t["ao"]
        return instance(name, tri, scalars,
                        {"Teinte": srgb_to_linear(tint),
                         "Reglages": unreal.LinearColor(uv_scale, metal if "metal" in t else metal * 0.6, rough, 1.4)},
                        {k: v for k, v in tex.items() if v is not None})

    mats = {
        "porte_fer": mi("MI_Porte_Tole", "metal_plaques_rouille", look.get("plate_tint", "#6E655C"), look.get("plate_metal", 0.3), scale),
        "porte_cadre": mi("MI_Porte_Cadre", "porte_fer_forge", look.get("frame_tint", "#4A4744"), 0.8, scale),
        "": mi("MI_Porte_Ferrures", "porte_fer_rouille", look.get("iron_tint", "#3A3634"), look.get("iron_metal", 0.5), scale * 1.6),
    }
    if not os.path.exists(DOOR_GLB):
        report["errors"].append("porte : modèle absent " + DOOR_GLB)
        return
    for path in eal.list_assets(DOOR_ROOT, recursive=True, include_folder=False) if eal.does_directory_exist(DOOR_ROOT) else []:
        eal.delete_asset(path.split(".")[0])
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", DOOR_GLB)
    task.set_editor_property("destination_path", DOOR_ROOT + "/Import")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    # Les battants ont des clés de forme (« bombe1 », « bombe2 ») : l'import glTF en fait des maillages squelettiques.
    # On garde les deux sortes (SM_Porte_* statiques, SK_Porte_* squelettiques, lues par ABSArenaActor) ; la première
    # version ne cherchait que des StaticMesh (PC du 2026-12-21 : SM_Porte_BattantG absent, vantail de blocage).
    meshes = {}
    found = []
    for path in eal.list_assets(DOOR_ROOT + "/Import", recursive=True, include_folder=False):
        a = unreal.load_asset(path.split(".")[0])
        found.append("{} ({})".format(a.get_name(), a.get_class().get_name()) if a else path)
        if isinstance(a, (unreal.StaticMesh, unreal.SkeletalMesh)):
            for piece in DOOR_PIECES:
                if piece.lower() in a.get_name().lower():
                    # un StaticMesh l'emporte sur un SkeletalMesh du même nœud
                    if piece not in meshes or isinstance(a, unreal.StaticMesh):
                        meshes[piece] = a
    door_report = {"imported": found}
    for piece in DOOR_PIECES:
        a = meshes.get(piece)
        if a is None:
            report["errors"].append("porte : maillage {} introuvable après import (assets : {})".format(piece, found))
            continue
        skeletal = isinstance(a, unreal.SkeletalMesh)
        target = "{}/{}_Porte_{}".format(DOOR_ROOT, "SK" if skeletal else "SM", piece)
        eal.rename_asset(a.get_path_name().split(".")[0], target)
        a = unreal.load_asset(target)
        names = []

        def pick(slot_name):
            low = slot_name.lower()
            return mats["porte_fer" if low == "porte_fer" else ("porte_cadre" if "cadre" in low else "")]

        if skeletal:
            slots = list(a.get_editor_property("materials"))
            for slot in slots:
                slot_name = str(slot.get_editor_property("material_slot_name"))
                names.append(slot_name)
                slot.set_editor_property("material_interface", pick(slot_name))
            a.modify()
            a.set_editor_property("materials", slots)
            box = a.get_bounds()
            o, e = box.origin, box.box_extent
            lo, hi = (o.x - e.x, o.y - e.y, o.z - e.z), (o.x + e.x, o.y + e.y, o.z + e.z)
        else:
            for i, slot in enumerate(a.get_editor_property("static_materials")):
                slot_name = str(slot.get_editor_property("material_slot_name"))
                names.append(slot_name)
                a.set_material(i, pick(slot_name))
            bb = a.get_bounding_box()
            lo, hi = (bb.min.x, bb.min.y, bb.min.z), (bb.max.x, bb.max.y, bb.max.z)
        eal.save_loaded_asset(a, only_if_is_dirty=False)
        door_report[piece] = {"asset": target, "slots": names,
                              "min_cm": [round(v, 1) for v in lo], "max_cm": [round(v, 1) for v in hi]}
    report["door"] = door_report


# --------------------------------------------------------------------------------------------------------------------
# 4. Carte
# --------------------------------------------------------------------------------------------------------------------
def build_map(arena_data):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(MAP_PATH):
        les.load_level(MAP_PATH)
        # La navigation enregistrée dans la carte (RecastNavMesh) part aussi : gardée d'une construction à l'autre, elle
        # reste périmée en jeu (PC du 2026-12-21 : centre absent, socle ignoré, 13 trajets porte → centre refusés).
        for actor in eas.get_all_level_actors():
            if (isinstance(actor, (unreal.BSArenaActor, unreal.PlayerStart, unreal.TargetPoint, unreal.NavMeshBoundsVolume))
                    or "NavMesh" in actor.get_class().get_name() or "NavData" in actor.get_class().get_name()):
                eas.destroy_actor(actor)
    else:
        les.new_level(MAP_PATH)
    arena = eas.spawn_actor_from_class(unreal.BSArenaActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    arena.set_actor_label("Fonderie")
    start = eas.spawn_actor_from_class(unreal.PlayerStart, arena.get_hero_start().translation + unreal.Vector(0, 0, 100), unreal.Rotator(0, 0, 0))   # 9 m au sud, face au nord
    start.set_actor_label("DepartHeros")
    # le repère de départ ne doit pas percer la navigation (sonde rouge : 13 trajets vers le centre refusés)
    for shape in start.get_components_by_class(unreal.PrimitiveComponent):
        shape.set_editor_property("can_ever_affect_navigation", False)
    # Volume de navigation : sans lui, le mode « génération autour des invocateurs » ne crée aucune donnée de
    # navigation (validation en jeu : nav_present = false). Il borne la cour + 10 m ; l'invocateur de
    # ABSArenaActor décide toujours où les tuiles sont construites.
    reach_cm = (arena_data["half"] + 10.0) * 100.0
    nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    nav.set_actor_label("NavigationCour")
    half_extent = nav.get_actor_bounds(False)[1]  # brosse cubique par défaut de la fabrique de volumes
    base = max(half_extent.x, 1.0)
    nav.set_actor_scale3d(unreal.Vector(reach_cm / base, reach_cm / base, 1000.0 / max(half_extent.z, 1.0)))
    report["nav_bounds_cm"] = [round(v, 1) for v in (nav.get_actor_bounds(False)[1].x, nav.get_actor_bounds(False)[1].y,
                                                     nav.get_actor_bounds(False)[1].z)]
    # porte de forge : point d'arrivée du boss (BossSpawnPoint de la boucle de vagues), tourné vers la cour
    door = arena.get_boss_door()
    point = eas.spawn_actor_from_class(unreal.TargetPoint, door.translation, door.rotation.rotator())
    point.set_actor_label("PorteBoss")
    point.tags = [unreal.Name("PorteBoss")]
    les.save_current_level()
    report["map"] = MAP_PATH


def main():
    arena = json.load(open(os.path.join(DATA, "arena_fonderie.json"), encoding="utf-8"))
    render = json.load(open(os.path.join(PROJECT, "Data", "arena_render.json"), encoding="utf-8"))
    floor_tex = import_textures(dir_name(arena["floor"]["stone"]))
    macro = import_single(os.path.join(REPO, "assets", "textures", "arena", "macro.png"), TEX_ROOT + "/bruits", "macro", False)
    noise = import_single(os.path.join(REPO, "assets", "vfx", "textures", "fx_noise.png"), TEX_ROOT + "/bruits", "fx_noise", False)
    pbr = build_pbr_master(floor_tex)
    emissive = build_emissive_master()
    floor_mat = build_floor_master(floor_tex, macro)
    molten = build_molten_master(noise)
    build_instances(arena, render, pbr, emissive, floor_mat, molten, noise)
    try:
        tri = build_triplanar_master(import_textures("porte_fer_forge"))
        build_door(tri)
    except Exception as error:
        report["errors"].append("porte : {}".format(error))
    try:
        import build_fonderie_kit
        grade = json.load(open(os.path.join(DATA, "arena_grade.json"), encoding="utf-8"))["profiles"]["fonderie"]
        kit = build_fonderie_kit.build(arena, {**render, **render["kit"]}, grade)
        report["errors"] += kit["errors"]
        report["kit"] = {k: v for k, v in kit.items() if k != "errors"}
    except Exception as error:
        report["errors"].append("kit : {!r}".format(error))
    try:
        build_map(arena)
    except Exception as error:  # le rapport sort même si l'API des cartes a changé en 5.9
        report["errors"].append("carte : {}".format(error))
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : La Fonderie construite, rapport " + REPORT)


main()
# lancé avec -ExecutePythonScript (éditeur ouvert) : refermer l'éditeur une fois la carte enregistrée
if "executepythonscript" in unreal.SystemLibrary.get_command_line().lower():
    unreal.SystemLibrary.quit_editor()
