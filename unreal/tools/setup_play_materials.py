# -*- coding: utf-8 -*-
"""Matériaux de la scène jouable de la partie courte (lancé dans l'éditeur Unreal, sans fenêtre) :

  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/setup_play_materials.py"

Crée sous /Game/BestSlayer/Materials/Play/ (chemins lus par Data/presentation.json et BSPlayActors.cpp) :
  - M_DangerZone : décalque des zones de danger du boss (UBSDangerZoneDecals). Bord organique cassé par plaques,
    jamais un cercle ou un anneau net (règle « sol sans cercles », 2026-12-10) ; remplissage du centre vers le bord
    avec Progress ; liseré lumineux. Paramètres : Color, Progress, Seed, Shape (0 disque, 1 couloir, 2 couronne), Inner.
  - M_TelegraphOverlay : surbrillance par-dessus le modèle pendant les préparations des ennemis et du boss
    (ABSEnemyBase / ABSBossBase > TelegraphOverlay ; paramètres Color, Intensity), plus forte sur les contours.
  - M_CombatFx : effets de coup (ABSCombatFx ; paramètre Gain, couleur et opacité par sommet).
  - M_Orb : orbe du Tireur (ABSPlayOrb ; paramètres Color, Intensity), énergie additive au cœur clair.
Rapport : unreal/BestSlayer/Saved/play_materials.json.
"""
import json
import os

import unreal

ROOT = "/Game/BestSlayer/Materials/Play"
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
REPORT = os.path.join(PROJECT, "Saved", "play_materials.json")

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {"materials": [], "errors": []}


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


def optional(target, prop, value):
    """Réglage de confort : son absence dans une version du moteur ne doit pas coûter le matériau."""
    try:
        target.set_editor_property(prop, value())
    except Exception as exc:  # noqa: BLE001
        report["errors"].append("{} (facultatif) : {}".format(prop, exc))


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


def finish(mat):
    if mat.get_name() == "M_TelegraphOverlay":  # surcouche posée sur les SkeletalMesh des ennemis et du boss
        mel.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat, only_if_is_dirty=False)
    report["materials"].append(mat.get_path_name())


F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

# Forme commune des zones (HLSL) : p dans [-1, 1]², bord cassé par plaques (bruit de valeur + secteurs angulaires
# décalés), couronne optionnelle, remplissage depuis le centre. Renvoie (dedans, liseré, rempli).
ZONE_SHAPE = r"""
float2 p = UV * 2.0 - 1.0;
float s = Seed * 97.0;
float2 q = p * 3.2 + s;
float2 i = floor(q);
float2 f = frac(q);
float2 u = f * f * (3.0 - 2.0 * f);
float a = frac(sin(dot(i, float2(12.9898, 78.233))) * 43758.5453);
float b = frac(sin(dot(i + float2(1, 0), float2(12.9898, 78.233))) * 43758.5453);
float c = frac(sin(dot(i + float2(0, 1), float2(12.9898, 78.233))) * 43758.5453);
float d = frac(sin(dot(i + float2(1, 1), float2(12.9898, 78.233))) * 43758.5453);
float n = lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
float dist = (Shape > 0.5 && Shape < 1.5) ? max(abs(p.x) * 0.92, abs(p.y)) : length(p);
float edge = 1.0 - 0.10 * n;
float outer = 1.0 - smoothstep(edge - 0.035, edge, dist);
float inner = 1.0;
if (Shape > 1.5)
{
    float ie = Inner * (1.0 + 0.08 * n);
    inner = smoothstep(ie - 0.035, ie, dist);
}
float inside = outer * inner;
float rim = inside * (1.0 - smoothstep(0.0, 0.07, edge - dist));
float front = Progress * (1.0 + 0.08 * (n - 0.5));
float reach = dist / max(edge, 0.01);
float fill = inside * (1.0 - smoothstep(front - 0.05, front, reach));
// Liseré qui avance avec le remplissage : il dit QUAND le coup tombe, sans noyer le sol sous un aplat
float edgeFront = inside * step(0.01, Progress) * smoothstep(front - 0.07, front - 0.02, reach) * (1.0 - smoothstep(front - 0.02, front, reach));
#if RAYHITGROUPSHADER
float3 facing = float3(0.0, 0.0, 1.0);
#else
float3 facing = cross(ddx(Where), ddy(Where));
#endif
float ground = smoothstep(0.5, 0.8, abs(facing.z) / max(length(facing), 0.000001));
"""


def danger_zone():
    mat = fresh_material("M_DangerZone")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    color = vector(mat, "Color", unreal.LinearColor(1.0, 0.12, 0.08, 1.0), -1200, 150)
    progress = scalar(mat, "Progress", 0.0, -1200, 300)
    seed = scalar(mat, "Seed", 0.0, -1200, 400)
    shape = scalar(mat, "Shape", 0.0, -1200, 500)
    inner = scalar(mat, "Inner", 0.0, -1200, 600)
    glow = scalar(mat, "Glow", 6.0, -1200, 700)
    # Relief de la surface qui reçoit la zone : elle marque le sol et les dessus, jamais les flancs des murets et rambardes
    where = expr(mat, unreal.MaterialExpressionWorldPosition, -1200, 800)
    optional(where, "world_position_shader_offset", lambda: unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    ins = [("Where", where, ""), ("UV", uv, ""), ("Progress", progress, ""), ("Seed", seed, ""), ("Shape", shape, ""), ("Inner", inner, "")]
    em = custom(mat, "Zone : lumière", ZONE_SHAPE + r"""
return Color.rgb * Glow * ground * (0.03 * inside + 0.10 * fill + 0.7 * edgeFront + 1.4 * rim);
""", ins + [("Color", color, ""), ("Glow", glow, "")], F3, -700, 100)
    op = custom(mat, "Zone : opacité", ZONE_SHAPE + r"""
return ground * saturate(0.10 * inside + 0.12 * fill + 0.4 * edgeFront + 0.6 * rim);
""", ins, F1, -700, 400)
    base = custom(mat, "Zone : sol assombri", "return Color.rgb * 0.05;", [("Color", color, "")], F3, -700, -100)
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    finish(mat)


def glow_surface(name, default_color, default_intensity, gain, core):
    """Surface additive non éclairée : Color × Intensity × Gain, renforcée sur les contours (Fresnel). Le gameplay
    pose Intensity (0 → 1 pour un télégraphe) ; Gain règle la force à l'écran. Sans core, le corps ne prend presque
    rien : la forme et les textures restent lisibles, seul le contour s'allume (captures du 2026-12-22 : aplat uni)."""
    mat = fresh_material(name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = vector(mat, "Color", default_color, -900, 0)
    intensity = scalar(mat, "Intensity", default_intensity, -900, 200)
    gain_p = scalar(mat, "Gain", gain, -900, 280)
    fresnel = expr(mat, unreal.MaterialExpressionFresnel, -900, 350)
    fresnel.set_editor_property("exponent", 3.2)
    em = custom(mat, name + " : lumière", r"""
return Color.rgb * Intensity * Gain * (%s + Rim);
""" % ("0.9" if core else "0.04"), [("Color", color, ""), ("Intensity", intensity, ""), ("Gain", gain_p, ""),
                                    ("Rim", fresnel, "")], F3, -500, 100)
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat)


def combat_fx():
    """Effets de coup (ABSCombatFx) : additif non éclairé, couleur et opacité portées par les sommets."""
    mat = fresh_material("M_CombatFx")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -900, 0)
    gain = scalar(mat, "Gain", 8.0, -900, 250)
    em = custom(mat, "M_CombatFx : lumière", "return Tint * Alpha * Gain;",
                [("Tint", vc, ""), ("Alpha", vc, "A"), ("Gain", gain, "")], F3, -500, 100)
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat)


def main():
    if not eal.does_directory_exist(ROOT):
        eal.make_directory(ROOT)
    for step in (danger_zone,
                 combat_fx,
                 lambda: glow_surface("M_TelegraphOverlay", unreal.LinearColor(1.0, 0.1, 0.05, 1.0), 0.0, 4.0, False),
                 lambda: glow_surface("M_Orb", unreal.LinearColor(0.06, 0.87, 0.02, 1.0), 8.0, 1.0, True)):
        try:
            step()
        except Exception as exc:  # le rapport garde l'erreur, les autres matériaux se font quand même
            report["errors"].append(repr(exc))
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : matériaux de la scène jouable -> " + REPORT)


main()
