# -*- coding: utf-8 -*-
"""Matériaux des effets visuels du module Vfx/ (lancé dans l'éditeur Unreal, sans fenêtre) :

  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/setup_vfx_materials.py"

Crée sous /Game/BestSlayer/Materials/Vfx/ (chemins lus par Private/Vfx/BSVfxWorld.cpp) :
  - M_VfxMark : marques d'Emprise, vues à travers les corps (pas de test de profondeur).
  - M_VfxGlow : énergie additive non éclairée, déchirée par un bruit qui défile (flammes, lames, traînes). Paramètre Gain.
  - M_VfxDust : bouffées de poussière et de fumée, éclairées par la scène, bords fondus contre le décor.
  - M_VfxSolid : dalles, débris et améthystes, éclairés, facettes nettes.
  - M_VfxCrater : décalque de choc, tache irrégulière, jamais un disque ni un anneau. Paramètres Color, Opacity, Heat, Seed.
Couleur et opacité viennent des sommets. V porte la graine : V = v + 2 × graine (BSVfxWorld.cpp > PushMesh) ; V < 0 = forme nette.
Les formules sont celles de l'aperçu cloud (unreal/tools/vfx-preview/preview.cpp) : modifier les deux ensemble.
Rapport : unreal/BestSlayer/Saved/vfx_materials.json.
"""
import json
import os

import unreal

ROOT = "/Game/BestSlayer/Materials/Vfx"
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
REPORT = os.path.join(PROJECT, "Saved", "vfx_materials.json")

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {"materials": [], "errors": []}

F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
MP = unreal.MaterialProperty


def fresh_material(name):
    path = "{}/{}".format(ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())


def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def scalar(mat, name, value, x, y):
    e = expr(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    return e


def vector(mat, name, color, x, y):
    e = expr(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", color)
    return e


def custom(mat, desc, code, inputs, output_type, x, y):
    """Nœud HLSL : inputs = [(nom, expression, sortie)]."""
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


def link(expression, output, prop, what):
    if not mel.connect_material_property(expression, output, prop):
        report["errors"].append("{} : sortie non branchée".format(what))


def optional(mat, prop, value):
    """Réglage de confort : son absence dans une version du moteur ne doit pas coûter le matériau."""
    try:
        mat.set_editor_property(prop, value())
    except Exception as exc:
        report["errors"].append("{} > {} (facultatif) : {}".format(mat.get_name(), prop, exc))


def depth_fade(mat, distance, x, y):
    e = expr(mat, unreal.MaterialExpressionDepthFade, x, y)
    e.set_editor_property("fade_distance_default", distance)
    return e


def finish(mat):
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())


# Bruit de valeur à deux octaves, écrit à plat : un nœud Custom ne peut pas déclarer de fonction, seulement une struct
NOISE = r"""
struct FVfxNoise
{
    float Hash(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
    float Value(float2 p)
    {
        float2 i = floor(p);
        float2 f = p - i;
        float2 u = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), u.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), u.x), u.y);
    }
    float Fbm(float2 p) { return 0.65 * Value(p) + 0.35 * Value(p * 2.3 + float2(5.1, 1.7)); }
};
FVfxNoise N;
"""

GLOW = NOISE + r"""
float m = 1.0;
if (UV.y >= 0.0)
{
    float cell = floor(UV.y * 0.5);
    float v = UV.y - 2.0 * cell;
    float n = N.Fbm(float2(UV.x * 1.7 + cell * 7.3, v * 5.0 - T * 3.2 + cell * 3.1));
    float across = saturate(1.0 - abs(UV.x));
    m = smoothstep(0.0, 0.4, across + (n - 0.5) * 1.1) * (0.35 + 1.1 * smoothstep(0.25, 0.75, n));
}
return Tint * Alpha * Gain * m * Soft;
"""

DUST = NOISE + r"""
float cell = floor(max(UV.y, 0.0) * 0.5);
float2 p = float2(UV.x, UV.y - 2.0 * cell) * 2.0 - 1.0;
float n = N.Fbm(p * 1.6 + float2(cell * 5.7, cell * 2.9 + T * 0.25));
float r = length(p);
float mask = smoothstep(0.0, 0.75, 1.0 - r + (n - 0.5) * 0.9) * (1.0 - smoothstep(0.8, 1.0, r)) * (0.55 + 0.7 * n);
return saturate(Alpha * mask * Soft);
"""

CRATER = NOISE + r"""
float2 p = UV * 2.0 - 1.0;
float n = N.Fbm(p * 2.4 + Seed * 3.7);
float fine = N.Fbm(p * 7.0 + Seed * 1.3);
float d = length(p);
float body = 1.0 - smoothstep(0.35, 0.95, d + (n - 0.5) * 0.7);
"""


def glow():
    mat = fresh_material("M_VfxGlow")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1100, -150)
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -1100, 0)
    gain = scalar(mat, "Gain", 8.0, -1100, 250)
    time = expr(mat, unreal.MaterialExpressionTime, -1100, 350)
    soft = depth_fade(mat, 12.0, -1100, 450)
    em = custom(mat, "M_VfxGlow : lumière", GLOW,
                [("UV", uv, ""), ("Tint", vc, ""), ("Alpha", vc, "A"), ("Gain", gain, ""), ("T", time, ""), ("Soft", soft, "")], F3, -500, 100)
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_VfxGlow")
    finish(mat)


def mark():
    """Marques d'Emprise : même lumière que M_VfxGlow, sans test de profondeur (Godot : no_depth_test), donc lisibles derrière un corps."""
    mat = fresh_material("M_VfxMark")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("disable_depth_test", True)
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -900, 0)
    gain = scalar(mat, "Gain", 8.0, -900, 250)
    em = custom(mat, "M_VfxMark : lumière", "return Tint * Alpha * Gain;", [("Tint", vc, ""), ("Alpha", vc, "A"), ("Gain", gain, "")], F3, -500, 100)
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_VfxMark")
    finish(mat)


def dust():
    mat = fresh_material("M_VfxDust")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    # Éclairage en volume : une bouffée n'a pas de normale, elle prend la lumière de la scène
    optional(mat, "translucency_lighting_mode", lambda: unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1100, -150)
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -1100, 0)
    time = expr(mat, unreal.MaterialExpressionTime, -1100, 350)
    soft = depth_fade(mat, 45.0, -1100, 450)
    op = custom(mat, "M_VfxDust : opacité", DUST, [("UV", uv, ""), ("Alpha", vc, "A"), ("T", time, ""), ("Soft", soft, "")], F1, -500, 200)
    # Une part propre de lumière : la poussière reste lisible dans les coins sombres de la Fonderie
    em = custom(mat, "M_VfxDust : fond", "return Tint * 0.12;", [("Tint", vc, "")], F3, -500, 0)
    rough = expr(mat, unreal.MaterialExpressionConstant, -500, 400)
    rough.set_editor_property("r", 1.0)
    link(vc, "", MP.MP_BASE_COLOR, "M_VfxDust > couleur")
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_VfxDust > fond")
    link(op, "", MP.MP_OPACITY, "M_VfxDust > opacité")
    link(rough, "", MP.MP_ROUGHNESS, "M_VfxDust > rugosité")
    finish(mat)


FACET = r"""
// Pas de dérivées d'écran en lancer de rayons : sans cette garde la matière ne compile pas
#if RAYHITGROUPSHADER
float3 n = V;
return n / max(length(n), 0.00001);
#else
float3 a = ddx(P);
float3 b = ddy(P);
float3 n = cross(a, b);
n = n / max(length(n), 0.00001);
n = dot(n, V) < 0.0 ? -n : n;
// Relief de la pierre cassée, posé dans le repère de la facette (tiré des UV en mètres)
float2 ua = ddx(UV);
float2 ub = ddy(UV);
float3 pb = cross(b, n);
float3 pa = cross(n, a);
float3 t = pb * ua.x + pa * ub.x;
float3 s = pb * ua.y + pa * ub.y;
float k = 1.0 / sqrt(max(max(dot(t, t), dot(s, s)), 1e-12));
float2 m = (Rock.xy * 2.0 - 1.0) * On;
n = n + (t * m.x + s * m.y) * k;
return n / max(length(n), 0.00001);
#endif
"""

# Grain des débris de pierre : seules les faces qui portent leur place en mètres (V sous -2) en reçoivent
GRAIN = r"""
float On = UV.y < -2.0 ? 1.0 : 0.0;
float K = (0.30 + 1.35 * Rock.z) * (1.0 - 0.6 * Deep);
return C * lerp(1.0, K, On);
"""


def solid():
    mat = fresh_material("M_VfxSolid")
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("tangent_space_normal", False)
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -1100, 0)
    # Normale de la facette, tirée de la position : la géométrie n'en fournit pas
    pos = expr(mat, unreal.MaterialExpressionWorldPosition, -1100, 250)
    # Relative à la caméra : un simple float3 (la position absolue est en double précision, illisible dans un nœud Custom)
    pos.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    cam = expr(mat, unreal.MaterialExpressionCameraVectorWS, -1100, 400)
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1500, 600)
    stone = rock(mat, -1100, 750)
    on = custom(mat, "M_VfxSolid : pierre ou métal", "return UV.y < -2.0 ? 1.0 : 0.0;", [("UV", uv, "")], F1, -800, 600)
    normal = custom(mat, "M_VfxSolid : facette", FACET, [("P", pos, ""), ("V", cam, ""), ("UV", uv, ""), ("Rock", stone, "RGB"), ("On", on, "")], F3, -500, 300)
    rough = expr(mat, unreal.MaterialExpressionConstant, -500, 500)
    rough.set_editor_property("r", 0.82)
    grain = custom(mat, "M_VfxSolid : grain", GRAIN, [("C", vc, ""), ("UV", uv, ""), ("Rock", stone, "RGB"), ("Deep", stone, "A")], F3, -500, 0)
    link(grain, "", MP.MP_BASE_COLOR, "M_VfxSolid > couleur")
    link(normal, "", MP.MP_NORMAL, "M_VfxSolid > normale")
    link(rough, "", MP.MP_ROUGHNESS, "M_VfxSolid > rugosité")
    finish(mat)


# Dalles brisées des dangers (Vfx/BSBrokenGround) : couleur de sommet en racine carrée, pour que la pierre sombre garde
# ses nuances sur 8 bits ; A = part incandescente ; UV en mètres, propres à chaque dalle.
SLAB = r"""
// Rock : relief (xy), clair de la pierre (z, moyenne 0,5) ; Deep : fentes. Vraie roche (ambientCG Rock030, CC0)
float3 tone = Code * Code;
"""
SLAB_BASE = SLAB + r"""
float worn = (0.30 + 1.35 * Rock.z) * (1.0 - 0.6 * Deep);
return tone * worn * (1.0 - 0.92 * saturate(Heat * 2.2));
"""
# La chaleur sort des fentes de la roche et ne gagne les plats que lorsque la dalle brûle vraiment : jamais un aplat
SLAB_GLOW = SLAB + r"""
float vein = smoothstep(0.3, 1.0, Deep + 0.35 * (Rock.z - 0.5));
// Reste de braise sur les plats : la zone garde sa couleur de loin
float ash = 0.09 * saturate(Heat * 2.0) * (0.4 + 1.2 * Rock.z);
float reach = saturate(Heat * 1.25);
float eaten = saturate(ash + vein * (0.35 + 1.1 * reach) + saturate(reach * 1.4 - 0.6) * (0.1 + 1.1 * Rock.z * Rock.z)) * saturate(Heat * 3.0);
float3 hot = tone + eaten * eaten * eaten * 0.16 * (tone.x + tone.y + tone.z) * float3(1.0, 0.5, 0.45);
return hot * eaten * (0.3 + 0.95 * reach) * Gain;
"""


ROCK_FILE = os.path.join(PROJECT, "Data", "matieres_effets", "pierre_brisee.png")
ROCK_PATH = ROOT + "/T_VfxPierre"


def import_rock():
    """Pierre cassée commune aux dalles et aux débris : relief (RG), clair (B), fentes (A)."""
    task = unreal.AssetImportTask()
    for prop, value in (("filename", ROCK_FILE), ("destination_path", ROOT), ("destination_name", "T_VfxPierre"),
                        ("automated", True), ("replace_existing", True), ("save", True)):
        task.set_editor_property(prop, value)
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(ROCK_PATH)
    if not isinstance(texture, unreal.Texture2D):
        report["errors"].append("pierre_brisee.png non importée")
        return
    texture.set_editor_property("srgb", False)   # des données, pas une couleur
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    eal.save_loaded_asset(texture, only_if_is_dirty=False)


def rock(mat, x, y):
    # Une répétition tous les 1,7 m : les fentes se lisent encore depuis la caméra de jeu
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, x - 300, y)
    uv.set_editor_property("u_tiling", 0.6)
    uv.set_editor_property("v_tiling", 0.6)
    tex = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    tex.set_editor_property("parameter_name", "Pierre")
    default = unreal.load_asset(ROCK_PATH)
    if default:
        tex.set_editor_property("texture", default)
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    if not mel.connect_material_expressions(uv, "", tex, "UVs"):
        report["errors"].append("{} : UV de la pierre non branchées".format(mat.get_name()))
    return tex


def slab():
    mat = fresh_material("M_VfxSlab")
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("tangent_space_normal", False)
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -1100, 0)
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1100, 150)
    pos = expr(mat, unreal.MaterialExpressionWorldPosition, -1100, 250)
    pos.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    cam = expr(mat, unreal.MaterialExpressionCameraVectorWS, -1100, 400)
    gain = scalar(mat, "Gain", 5.5, -1100, 550)
    stone = rock(mat, -800, 700)
    ins = [("Code", vc, ""), ("Heat", vc, "A"), ("Rock", stone, "RGB"), ("Deep", stone, "A")]
    on = expr(mat, unreal.MaterialExpressionConstant, -800, 900)
    on.set_editor_property("r", 1.0)
    base = custom(mat, "Dalle : pierre", SLAB_BASE, ins, F3, -500, 0)
    glowing = custom(mat, "Dalle : tranche incandescente", SLAB_GLOW, ins + [("Gain", gain, "")], F3, -500, 150)
    normal = custom(mat, "Dalle : facette", FACET, [("P", pos, ""), ("V", cam, ""), ("UV", uv, ""), ("Rock", stone, "RGB"), ("On", on, "")], F3, -500, 300)
    rough = expr(mat, unreal.MaterialExpressionConstant, -500, 500)
    rough.set_editor_property("r", 0.78)
    link(base, "", MP.MP_BASE_COLOR, "M_VfxSlab > couleur")
    link(glowing, "", MP.MP_EMISSIVE_COLOR, "M_VfxSlab > lumière")
    link(normal, "", MP.MP_NORMAL, "M_VfxSlab > normale")
    link(rough, "", MP.MP_ROUGHNESS, "M_VfxSlab > rugosité")
    finish(mat)


def crater():
    mat = fresh_material("M_VfxCrater")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1100, -150)
    color = vector(mat, "Color", unreal.LinearColor(0.02, 0.02, 0.02, 1.0), -1100, 0)
    opacity = scalar(mat, "Opacity", 0.75, -1100, 200)
    heat = scalar(mat, "Heat", 0.0, -1100, 300)
    seed = scalar(mat, "Seed", 0.0, -1100, 400)
    op = custom(mat, "Cratère : opacité", CRATER + "return saturate(body * (0.75 + 0.5 * fine)) * Opacity;",
                [("UV", uv, ""), ("Seed", seed, ""), ("Opacity", opacity, "")], F1, -500, 300)
    base = custom(mat, "Cratère : pierre brûlée", CRATER + "return Color.rgb * (0.6 + 0.9 * fine);",
                  [("UV", uv, ""), ("Seed", seed, ""), ("Color", color, "")], F3, -500, 0)
    # Des taches de braise au cœur, là où le bruit est haut : jamais de fissures en racine
    em = custom(mat, "Cratère : braise", CRATER + r"""
float ember = body * body * smoothstep(0.52, 0.8, fine) * (1.0 - smoothstep(0.1, 0.6, d));
return float3(1.0, 0.27, 0.05) * ember * Heat * 6.0;
""", [("UV", uv, ""), ("Seed", seed, ""), ("Heat", heat, "")], F3, -500, 150)
    rough = expr(mat, unreal.MaterialExpressionConstant, -500, 500)
    rough.set_editor_property("r", 0.95)
    link(base, "", MP.MP_BASE_COLOR, "M_VfxCrater > couleur")
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_VfxCrater > braise")
    link(op, "", MP.MP_OPACITY, "M_VfxCrater > opacité")
    link(rough, "", MP.MP_ROUGHNESS, "M_VfxCrater > rugosité")
    finish(mat)


def main():
    if not eal.does_directory_exist(ROOT):
        eal.make_directory(ROOT)
    for step in (import_rock, glow, mark, dust, solid, slab, crater):
        try:
            step()
        except Exception as exc:  # le rapport garde l'erreur, les autres matériaux se font quand même
            report["errors"].append("{} : {!r}".format(step.__name__, exc))
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : matériaux des effets -> " + REPORT)


main()
