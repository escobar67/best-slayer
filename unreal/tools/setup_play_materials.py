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
  - M_OrbAcid : orbe du Tireur (ABSPlayOrb ; Color, Intensity), acide qui bout : veines claires, masse sombre, bord irrégulier.
  - M_Orb : énergie additive unie des repères et des facettes (Color, Intensity).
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

# Le sol sous les dalles brisées d'une zone (HLSL, en mètres). La zone, sa limite et l'attente se lisent dans la pierre
# levée (Vfx/BSBrokenGround) ; ce décalque ne pose que la suie et la chaleur qui rampent entre les dalles. Il ne trace
# aucun bord, aucun rayon, aucun centre, et ne fait rien au soleil : là, seules les dalles levées prennent la teinte.
ZONE_SHAPE = r"""
struct FZoneNoise
{
    float Hash(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
    float Value(float2 p)
    {
        float2 i = floor(p);
        float2 f = p - i;
        float2 u = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(Hash(i), Hash(i + float2(1.0, 0.0)), u.x), lerp(Hash(i + float2(0.0, 1.0)), Hash(i + float2(1.0, 1.0)), u.x), u.y);
    }
    float Fbm(float2 p) { return 0.62 * Value(p) + 0.38 * Value(p * 2.3 + float2(5.1, 1.7)); }
};
FZoneNoise N;
float2 p = float2((UV.x * 2.0 - 1.0) * (Size.x + Pad), (UV.y * 2.0 - 1.0) * (Size.y + Pad));
float r = length(p);
// Profondeur sous la limite, en mètres
float deep = Size.x - r;
if (Shape > 0.5) { deep = min(Size.x - abs(p.x), Size.y - abs(p.y)); }
if (Shape > 1.5) { deep = min(Size.x - r, r - Size.z); }
float s = Seed * 37.0;
float patch = N.Fbm(p * 1.3 + float2(s, s * 0.7));
float fine = N.Fbm(p * 4.7 + float2(s * 1.9, s));
// La tache s'éteint avant la limite, à une distance qui change partout : elle ne dessine pas la forme
float soot = smoothstep(0.1 + 0.5 * patch, 0.75 + 0.6 * patch, deep) * smoothstep(0.22, 0.62, patch * 0.7 + fine * 0.4);
float keep = 1.0 - smoothstep(0.1, 0.9, Release);
#if RAYHITGROUPSHADER
float3 facing = float3(0.0, 0.0, 1.0);
#else
float3 facing = cross(ddx(Where), ddy(Where));
#endif
float ground = smoothstep(0.5, 0.8, abs(facing.z) / max(length(facing), 0.000001)) * (1.0 - Day);
"""

ZONE_LIGHT = ZONE_SHAPE + r"""
float crawl = N.Fbm(p * 2.1 + float2(T * 0.13, s - T * 0.09));
float warm = soot * smoothstep(0.42, 0.8, crawl) * (0.004 + 0.016 * Progress * Progress + 0.016 * Pulse * Breath + 0.05 * Flash * Release * keep);
return Color * Glow * warm * keep * ground;
"""

ZONE_COVER = ZONE_SHAPE + r"""
return ground * keep * soot * (0.30 + 0.25 * Progress + 0.1 * (Pattern - 1.0) * (Pattern - 1.0));
"""

ZONE_PAINT = r"""
return float3(0.012, 0.011, 0.010) + Color * 0.01 * (1.0 - Day);
"""


def danger_zone():
    """Décalque des zones de danger (fx_telegraph_decal.gdshader). Tailles en mètres, posées par BSAaaZoneDecal ; les
    formules sont relues telles quelles par l'aperçu cloud (unreal/tools/aaa-preview)."""
    mat = fresh_material("M_DangerZone")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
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
                                       ("Release", 0.0), ("Pulse", 0.0), ("Flash", 1.6), ("Breath", 1.0), ("Day", 0.0))):
        ins.append((name, scalar(mat, name, value, -1200, 350 + 100 * i), ""))
    em = custom(mat, "Zone : lumière", ZONE_LIGHT, ins + [("Color", color, ""), ("Glow", glow, "")], F3, -700, 100)
    op = custom(mat, "Zone : opacité", ZONE_COVER, ins + [("Color", color, "")], F1, -700, 400)
    base = custom(mat, "Zone : pigment du sol", ZONE_PAINT, [("Color", color, ""), ins[-1]], F3, -700, -100)
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    finish(mat)


# Annonce sur le membre qui frappe : la même formule que BSStrikeGlowMath::Light (vérifiée au cloud). A et B bornent le membre
# dans le repère du modèle ; rayon 0 : pas de membre connu, tout le contour s'allume comme avant.
# Climb = avancée vraie de l'annonce, à part d'Intensity : la surbrillance d'un boss est pleine dès le quart.
LIMB_LIGHT = r"""
float light = Rim * 0.10;
float3 ends[4] = { A1, B1, A2, B2 };
float2 radius = float2(R1, R2);
for (int i = 0; i < 2; ++i)
{
    float3 along = ends[i * 2 + 1] - ends[i * 2];
    float3 rel = P - ends[i * 2];
    float t = saturate(dot(rel, along) / max(dot(along, along), 0.001));
    float lit = radius[i] > 0.0 ? 1.0 - smoothstep(0.8, 1.35, length(rel - along * t) / radius[i]) : 0.0;
    float climb = 1.0 - smoothstep(Climb * 1.25 - 0.25, Climb * 1.25, t);
    light = max(light, Rim * 0.10 + lit * (0.2 + 0.8 * climb) * (0.012 + 0.95 * Rim * smoothstep(0.15, 0.6, Rim)));
}
if (R1 + R2 <= 0.0) { light = 0.04 + Rim; }
return Color.rgb * Intensity * Gain * light;
"""


def limb_inputs(mat):
    """Point du modèle et bouts des deux membres. Le passage monde → modèle se fait hors du nœud HLSL (grandes coordonnées)."""
    world = expr(mat, unreal.MaterialExpressionWorldPosition, -1300, 500)
    local = expr(mat, unreal.MaterialExpressionTransformPosition, -1100, 500)
    local.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    local.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    if not mel.connect_material_expressions(world, "", local, ""):
        report["errors"].append("M_TelegraphOverlay : position non branchée")
    ins = [("P", local, "")]
    for i, name in enumerate(("A1", "B1", "A2", "B2")):
        p = vector(mat, "Limb" + name, unreal.LinearColor(0.0, 0.0, 0.0, 0.0), -900, 500 + 150 * i)
        ins.append((name, p, ""))
        if name[0] == "A":
            ins.append(("R" + name[1], p, "A"))
    return ins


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
    ins = [("Color", color, ""), ("Intensity", intensity, ""), ("Gain", gain_p, ""), ("Rim", fresnel, "")]
    code = "return Color.rgb * Intensity * Gain * (0.9 + Rim);"
    if not core:
        code = LIMB_LIGHT
        ins += limb_inputs(mat) + [("Climb", scalar(mat, "Climb", 1.0, -900, 420), "")]
    em = custom(mat, name + " : lumière", code, ins, F3, -500, 100)
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat)


ACID_BOIL = """float3 p = N * 3.2 - float3(0.0, 0.0, T * 1.7);
p += 0.65 * sin(p.yzx * 1.9 + T * 2.3);
float boil = 0.5 + 0.5 * sin(p.x * 1.8 + sin(p.y * 2.4) + sin(p.z * 2.0));
"""


def acid_orb():
    """Orbe du Tireur. Une boule unie brûlait en disque blanc : le liquide bout, seules ses veines et son bord brillent."""
    mat = fresh_material("M_OrbAcid")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = vector(mat, "Color", unreal.LinearColor(0.06, 0.87, 0.02, 1.0), -900, 0)
    intensity = scalar(mat, "Intensity", 1.5, -900, 200)
    normal = expr(mat, unreal.MaterialExpressionVertexNormalWS, -900, 300)
    view = expr(mat, unreal.MaterialExpressionCameraVectorWS, -900, 380)
    time = expr(mat, unreal.MaterialExpressionTime, -900, 460)
    em = custom(mat, "M_OrbAcid : lumière", ACID_BOIL + """float rim = 1.0 - saturate(dot(N, V));
float vein = smoothstep(0.60, 0.96, boil);
return Color.rgb * Intensity * (0.22 + 1.1 * rim * rim + 2.2 * vein * (0.45 + 0.55 * rim));""",
                [("Color", color, ""), ("Intensity", intensity, ""), ("N", normal, ""), ("V", view, ""), ("T", time, "")], F3, -500, 100)
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    push = custom(mat, "M_OrbAcid : relief", ACID_BOIL + "return N * (boil - 0.45) * 9.0;",
                  [("N", normal, ""), ("T", time, "")], F3, -500, 400)
    mel.connect_material_property(push, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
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
                 acid_orb,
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
