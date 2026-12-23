# -*- coding: utf-8 -*-
"""Matériaux de la scène jouable de la partie courte (lancé dans l'éditeur Unreal, sans fenêtre) :

  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/setup_play_materials.py"

Crée sous /Game/BestSlayer/Materials/Play/ (chemins lus par Data/presentation.json et BSPlayActors.cpp) :
  - M_DangerZone : décalque de toutes les zones de danger (posé par BSAaaZoneDecal::Apply). Bord organique cassé par
    plaques, jamais un cercle ou un anneau net (règle « sol sans cercles », 2026-12-10) : il ondule de 30 cm au plus
    vers l'extérieur de la zone qui frappe, jamais en deçà. Tailles en mètres : Size (demi-longueur, demi-largeur, rayon
    intérieur), Pad ; Shape (0 disque, 1 couloir, 2 couronne), Pattern (0 braise, 1 acide, 2 énergie), Progress, Pulse
    (battement final), Release (0 vivante, 1 consumée), Flash, Seed, Color, Glow.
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

# Forme commune des zones (HLSL), en mètres : bord ondulé vers l'extérieur et cassé par plaques, remplissage par plaques
# (disque, couronne) ou front qui court (couloir), matière selon Pattern, combustion finale selon Release.
ZONE_SHAPE = r"""
struct FZoneNoise
{
    float Hash(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
    float Value(float2 p)
    {
        float2 i = floor(p);
        float2 f = p - i;
        float2 u = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), u.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), u.x), u.y);
    }
    float Fbm(float2 p) { return 0.62 * Value(p) + 0.38 * Value(p * 2.3 + float2(5.1, 1.7)); }
    // Distance au centre de bulle le plus proche (cellules de Voronoi)
    float Cell(float2 p)
    {
        float2 i = floor(p);
        float best = 9.0;
        for (int y = -1; y <= 1; ++y)
        {
            for (int x = -1; x <= 1; ++x)
            {
                float2 c = i + float2(x, y);
                float2 d = c + float2(0.15 + 0.7 * Hash(c), 0.15 + 0.7 * Hash(c + float2(7.3, 2.1))) - p;
                best = min(best, length(d));
            }
        }
        return best;
    }
};
FZoneNoise N;
// Mètres : x le long de la zone, y en travers. Size = demi-longueur, demi-largeur, rayon intérieur
float2 p = float2((UV.x * 2.0 - 1.0) * (Size.x + Pad), (UV.y * 2.0 - 1.0) * (Size.y + Pad));
float2 s = float2(Seed * 97.0, Seed * 41.0);
float corridor = (Shape > 0.5 && Shape < 1.5) ? 1.0 : 0.0;
float r = length(p);
// Le bord ondule vers l'extérieur seulement : aucun trait de lumière en deçà de la limite qui frappe
float wob = 0.10 + (Pad - 0.12) * smoothstep(0.22, 0.78, N.Fbm(p * 1.15 + s + float2(T * 0.22, -T * 0.17)));
float d = corridor > 0.5 ? max(abs(p.x) - Size.x, abs(p.y) - Size.y) : r - Size.x;
float edge = wob - d;
if (Shape > 1.5)
{
    edge = min(edge, r - Size.z + wob);
}
float inside = smoothstep(0.0, 0.05, edge);
// Plaques qui allument et éteignent le bord : jamais un cercle tracé
float crackle = smoothstep(0.42, 0.62, N.Fbm(p * 0.85 + s * 1.7 + float2(-T * 0.10, T * 0.13)));
float rim = inside * (1.0 - smoothstep(0.05, 0.13, edge)) * (0.10 + 0.90 * crackle);
float halo = inside * (1.0 - smoothstep(0.0, 0.45, edge)) * (0.25 + 0.75 * crackle);
float live = step(0.999, Progress);
float grain = smoothstep(0.24, 0.76, N.Fbm(p * 0.9 + s * 2.3));
float fill = 0.0;
float front = 0.0;
float chevron = 0.0;
if (corridor > 0.5)
{
    // Couloir : un front cassé court vers le bout, des chevrons disent le sens
    float u = p.x + Size.x + (N.Fbm(p * 1.6 + s) - 0.5) * 1.1;
    float at = Progress * (Size.x * 2.0 + 0.6);
    fill = inside * (1.0 - smoothstep(at - 0.35, at, u)) * (1.0 - 0.45 * saturate((at - u) / 3.0));
    front = inside * smoothstep(at - 0.7, at - 0.1, u) * (1.0 - smoothstep(at - 0.1, at, u)) * step(0.01, Progress) * (1.0 - live);
    float c = frac((p.x + abs(p.y) * 0.9) / 1.5 - T * 0.9);
    chevron = inside * smoothstep(0.62, 0.8, c) * (1.0 - smoothstep(0.92, 1.0, c)) * smoothstep(0.3, 0.6, N.Fbm(p * 2.1 + s)) * (1.0 - live);
}
else
{
    // Disque et couronne : la surface prend par plaques, elle est pleine au coup
    float take = Progress * 1.18;
    fill = inside * smoothstep(grain - 0.02, grain + 0.16, take);
    front = inside * smoothstep(grain - 0.02, grain + 0.05, take) * (1.0 - smoothstep(grain + 0.05, grain + 0.20, take)) * step(0.01, Progress);
}
fill = max(fill, inside * live);
// Matière : 0 braises, 1 bulles d'acide, 2 nappes d'énergie
float body = 0.0;
if (Pattern < 0.5)
{
    float e = N.Fbm(p * 3.1 + s + float2(T * 0.12, T * 0.09));
    body = smoothstep(0.56, 0.74, e) * (0.6 + 0.4 * sin(T * 5.0 + e * 40.0));
}
else if (Pattern < 1.5)
{
    float2 q = p * 2.1 + s + float2(0.0, T * 0.10);
    float b = N.Cell(q);
    float pop = 0.5 + 0.5 * sin(T * 2.4 + 9.0 * N.Hash(floor(q)));
    body = smoothstep(0.30, 0.38, b) * (1.0 - smoothstep(0.40, 0.50, b)) * pop + 0.35 * (1.0 - smoothstep(0.0, 0.34, b));
}
else
{
    float2 w = float2(N.Fbm(p * 0.8 + s + T * 0.35), N.Fbm(p * 0.8 - s - T * 0.28));
    body = smoothstep(0.46, 0.72, N.Fbm(p * 0.7 + w * 3.2));
}
body *= inside * (0.25 + 0.75 * fill);
// Fin : éclat, puis elle se consume par plaques, un liseré de braise sur le bord brûlé
float keep = 1.0;
float ember = 0.0;
float flash = 0.0;
if (Release > 0.0)
{
    float burn = smoothstep(0.2, 0.8, N.Fbm(p * 2.4 + s * 3.1));
    float gone = Release * 1.25 - 0.12;
    keep = smoothstep(gone, gone + 0.10, burn);
    ember = inside * keep * (1.0 - smoothstep(gone + 0.10, gone + 0.30, burn));
    flash = Flash * exp(-Release * 9.0) * inside;
}
float3 facing = cross(ddx(Where), ddy(Where));
float ground = smoothstep(0.5, 0.8, abs(facing.z) / max(length(facing), 0.000001));
"""

ZONE_LIGHT = ZONE_SHAPE + r"""
float light = 0.03 * inside + 0.02 * fill + 0.30 * body + 1.5 * rim + 0.22 * halo + 0.75 * front + 0.38 * chevron
    + 0.02 * live * inside + Pulse * (0.03 * inside + 0.25 * body + 1.2 * rim) + 0.9 * ember + 0.8 * flash;
// Le cœur blanchit un peu : vif, sans aplat
float white = 0.35 * saturate(rim * 0.6 + front * 0.5 + body * 0.3 + flash);
return lerp(Color, float3(1.0, 1.0, 1.0) * max(Color.x, max(Color.y, Color.z)), white) * Glow * light * keep * ground;
"""

ZONE_COVER = ZONE_SHAPE + r"""
float cover = 0.18 * inside + 0.22 * fill + 0.20 * body + 0.55 * rim + 0.10 * halo + 0.30 * front + 0.16 * chevron
    + 0.06 * live * inside + 0.05 * Pulse * inside + 0.35 * ember + 0.25 * flash;
return ground * keep * min(cover, 0.85);
"""


def danger_zone():
    """Décalque des zones de danger (fx_telegraph_decal.gdshader). Tailles en mètres, posées par BSAaaZoneDecal ; les
    formules sont relues telles quelles par l'aperçu cloud (unreal/tools/aaa-preview)."""
    mat = fresh_material("M_DangerZone")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    color = vector(mat, "Color", unreal.LinearColor(1.0, 0.12, 0.08, 1.0), -1200, 150)
    size = vector(mat, "Size", unreal.LinearColor(2.0, 2.0, 0.0, 0.0), -1200, 250)
    glow = scalar(mat, "Glow", 6.0, -1200, 1300)
    time = expr(mat, unreal.MaterialExpressionTime, -1200, 1400)
    # Relief de la surface qui reçoit la zone : elle marque le sol et les dessus, jamais les flancs des murets et rambardes
    where = expr(mat, unreal.MaterialExpressionWorldPosition, -1200, 1500)
    optional(where, "world_position_shader_offset", lambda: unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    ins = [("Where", where, ""), ("UV", uv, ""), ("Size", size, ""), ("T", time, "")]
    for i, (name, value) in enumerate((("Progress", 0.0), ("Seed", 0.0), ("Shape", 0.0), ("Pad", 0.3), ("Pattern", 0.0),
                                       ("Release", 0.0), ("Pulse", 0.0), ("Flash", 1.6))):
        ins.append((name, scalar(mat, name, value, -1200, 350 + 100 * i), ""))
    em = custom(mat, "Zone : lumière", ZONE_LIGHT, ins + [("Color", color, ""), ("Glow", glow, "")], F3, -700, 100)
    op = custom(mat, "Zone : opacité", ZONE_COVER, ins, F1, -700, 400)
    base = custom(mat, "Zone : sol assombri", "return Color * 0.05;", [("Color", color, "")], F3, -700, -100)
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
