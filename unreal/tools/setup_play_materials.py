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
    // Écart entre les deux centres les plus proches : 0 sur une fissure, grand au milieu d'une plaque
    float Crack(float2 p)
    {
        float2 i = floor(p);
        float a = 9.0;
        float b = 9.0;
        for (int y = -1; y <= 1; ++y)
        {
            for (int x = -1; x <= 1; ++x)
            {
                float2 c = i + float2(x, y);
                float d = length(c + float2(0.1 + 0.8 * Hash(c), 0.1 + 0.8 * Hash(c + float2(7.3, 2.1))) - p);
                b = min(b, max(a, d));
                a = min(a, d);
            }
        }
        return b - a;
    }
    // Tirage propre à la plaque la plus proche : tout l'éclat de pierre partage la même valeur
    float Plate(float2 p)
    {
        float2 i = floor(p);
        float best = 9.0;
        float pick = 0.0;
        for (int y = -1; y <= 1; ++y)
        {
            for (int x = -1; x <= 1; ++x)
            {
                float2 c = i + float2(x, y);
                float d = length(c + float2(0.1 + 0.8 * Hash(c), 0.1 + 0.8 * Hash(c + float2(7.3, 2.1))) - p);
                pick = d < best ? Hash(c + float2(3.1, 9.7)) : pick;
                best = min(best, d);
            }
        }
        return pick;
    }
};
FZoneNoise N;
// Mètres : x le long de la zone, y en travers. Size = demi-longueur, demi-largeur, rayon intérieur
float2 p = float2((UV.x * 2.0 - 1.0) * (Size.x + Pad), (UV.y * 2.0 - 1.0) * (Size.y + Pad));
float2 s = float2(Seed * 97.0, Seed * 41.0);
float corridor = (Shape > 0.5 && Shape < 1.5) ? 1.0 : 0.0;
float r = length(p);
// Le bord ondule vers l'extérieur seulement : aucun trait de lumière en deçà de la limite qui frappe
float slick = step(0.5, Pattern) * step(Pattern, 1.5) * step(Shape, 0.5);
// Contour cassé : des plaques entières débordent de 0 à 26 cm, la bile coule en lobes. Le compas ne se voit plus
float wob = lerp(0.02 + 0.24 * N.Plate(p * 1.25 + s), 0.02 + 0.26 * smoothstep(0.25, 0.75, N.Value(p * 1.15 + s)), slick);
float d = corridor > 0.5 ? max(abs(p.x) - Size.x, abs(p.y) - Size.y) : r - Size.x;
float edge = wob - d;
if (Shape > 1.5)
{
    edge = min(edge, r - Size.z + wob);
}
// Échancrures : sur un tiers du tour, la matière recule et le bord se fond ; ailleurs, la limite exacte est vive
// Une petite flaque a autant de ruptures qu'une grande zone : la fréquence suit sa taille
float fine = clamp(2.6 / max(min(Size.x, Size.y), 0.3), 1.0, 2.6);
float notch = smoothstep(0.45, 0.58, N.Fbm(p * 0.75 * fine + s * 2.9));
float inside = smoothstep(0.0, lerp(0.05, 0.42, notch), edge);
// Plaques qui allument et éteignent le bord : jamais un cercle tracé
// Grandes baies : un bon tiers du tour, deux à quatre par zone
float2 way = corridor > 0.5 ? float2(p.x * 0.40, p.y > 0.0 ? 6.0 : -6.0) : p / max(r, 0.01) * 1.0;
float open = smoothstep(0.44, 0.56, 0.75 * N.Value(way * 1.3 + s * 5.3) + 0.25 * N.Value(way * 4.1 - s * 3.7));
float crackle = (1.0 - open) * smoothstep(0.53, 0.68, N.Fbm(p * 0.8 * fine + s * 1.7 + float2(-T * 0.10, T * 0.13)));
// Tant qu'elle dure, c'est la matière qui dit la limite ; le trait vif est pour l'annonce
crackle *= (1.0 - 0.85 * notch) * (1.0 - 0.6 * step(0.999, Progress));
float torn = N.Fbm(p * 4.3 + s * 0.7 + float2(T * 0.3, 0.0));
// Bile : elle blesse tant qu'elle est là, sa berge reste continue ; l'épaisseur varie, donc jamais un anneau
float bile = step(0.5, Pattern) * step(Pattern, 1.5) * (1.0 - corridor) * step(Shape, 0.5);
float bank = smoothstep(0.34, 0.62, N.Value(p * 1.4 + s * 2.1));
float shore = bile * inside * (1.0 - smoothstep(0.02, 0.05 + 0.10 * torn + 0.55 * bank, edge)) * (0.10 + 0.75 * bank * torn);
// Braise de limite : cassée en morceaux d'épaisseur inégale, jamais éteinte. Elle dit au pas près où le coup s'arrête
float brink = inside * (1.0 - smoothstep(0.02, 0.07 + 0.12 * torn, edge)) * (0.16 + 0.84 * smoothstep(0.38, 0.62, N.Fbm(p * 2.7 + s * 3.7))) * (1.0 - bile);
float rim = inside * (1.0 - smoothstep(0.02, 0.05 + 0.16 * torn, edge)) * crackle;
float halo = inside * (1.0 - smoothstep(0.0, 0.7, edge)) * (0.06 + 0.94 * crackle) * (0.4 + 0.9 * torn) * (1.0 - 0.7 * notch) * (1.0 - 0.9 * open);
// Le bord de la matière est rongé : elle prend dès la limite ici, 60 cm plus loin là. Aucune découpe nette au compas
// Trois à cinq grandes baies par tour, creusées jusqu'à un quart du rayon : la lumière n'y est plus un disque.
// La zone qui blesse ne change pas : la pierre y reste noircie jusqu'à la limite (scorch, inside).
float bay = open * min(0.26 * (corridor > 0.5 ? Size.y : (Shape > 1.5 ? Size.x - Size.z : Size.x)), 2.4);
bay *= 0.55 + 0.9 * N.Fbm(p * 2.1 + s * 1.1);
// Le coup approche : les baies se resserrent sans se fermer. Même au dernier instant, ni disque plein ni anneau complet
bay *= 1.0 - 0.45 * smoothstep(0.55, 0.92, Progress);
float gnaw = smoothstep(0.0, 1.0, (edge - 0.75 * smoothstep(0.35, 0.65, torn) - 0.8 * notch * smoothstep(0.25, 0.6, torn) - bay) / 0.22) * inside;
float scorch = inside * (1.0 - smoothstep(0.05, 0.35 + 0.7 * torn, edge)) * smoothstep(0.30, 0.60, torn);
// Le sol éclate en éventail depuis le point d'impact : des quartiers de dalle de force inégale, donc ni disque plein ni anneau
float shatter = (1.0 - corridor) * (1.0 - slick);
float2 fan = way * 1.9 + p * 0.22 + s * 1.3;
// Avant le coup, un quartier sur deux seulement prend feu ; le coup en lève d'autres : le changement se voit d'un seul regard
float live = step(0.999, Progress);
float raised = lerp(0.56, 0.38, live);
float quarter = lerp(1.0, 0.08 + 0.92 * smoothstep(raised, raised + 0.08, N.Plate(fan)), shatter);
float seam = shatter * (1.0 - smoothstep(0.015, 0.05 + 0.10 * torn, N.Crack(fan))) * smoothstep(0.25, 0.9, r) * inside;
float grain = smoothstep(0.24, 0.76, N.Fbm(p * 0.9 + s * 2.3));
float fill = 0.0;
float front = 0.0;
float chevron = 0.0;
if (corridor > 0.5)
{
    // Couloir : un front cassé court vers le bout, des lambeaux filent dans le sens du coup
    float u = p.x + Size.x + (N.Fbm(p * 1.6 + s) - 0.5) * 1.1;
    float at = Progress * (Size.x * 2.0 + 0.6);
    fill = gnaw * (1.0 - smoothstep(at - 0.35, at, u)) * (1.0 - 0.45 * saturate((at - u) / 3.0));
    front = inside * smoothstep(at - 0.7, at - 0.1, u) * (1.0 - smoothstep(at - 0.1, at, u)) * step(0.01, Progress) * (1.0 - live) * (0.25 + 0.75 * smoothstep(0.35, 0.65, torn));
    float run = N.Fbm(float2(p.x * 0.55 - T * 1.7, p.y * 3.4) + s);
    chevron = inside * smoothstep(0.60, 0.80, run) * (1.0 - live);
}
else
{
    // Disque et couronne : la surface prend par plaques, elle est pleine au coup
    float take = Progress * 1.18;
    fill = gnaw * smoothstep(grain - 0.02, grain + 0.16, take);
    front = 0.55 * inside * smoothstep(grain - 0.02, grain + 0.10, take) * (1.0 - smoothstep(grain + 0.10, grain + 0.34, take)) * step(0.01, Progress) * smoothstep(0.42, 0.66, torn);
}
fill = max(fill, gnaw * live) * quarter;
// La montée finale vit dans les quartiers levés seulement : les autres restent sombres, la forme n'est jamais pleine
float lift = lerp(1.0, quarter * quarter, 1.0 - live);
// Un quartier éteint frappe autant que les autres : la couleur du danger le couvre, jamais une allée qui paraîtrait sûre
float asleep = (1.0 - quarter) * inside * smoothstep(0.05, 0.5, Progress);
halo *= quarter;
brink *= 0.35 + 0.65 * quarter;
brink *= 1.0 - 0.6 * open * (1.0 - corridor);
// Matière : 0 braises, 1 bulles d'acide, 2 nappes d'énergie
float body = 0.0;
if (Pattern < 0.5)
{
    // Dalles fendues par la chaleur : la lumière vit dans les fissures, d'épaisseur inégale, la pierre reste sombre
    float2 bend = float2(N.Fbm(p * 1.3 + s), N.Fbm(p * 1.3 - s + 4.0)) - 0.5;
    float heat = N.Fbm(p * 0.8 + s + float2(T * 0.25, -T * 0.2));
    float wide = 0.03 + 0.16 * smoothstep(0.35, 0.75, heat);
    float c = N.Crack(p * 0.85 + s + bend * 1.1);
    float thin = N.Crack(p * 2.3 - s + bend * 1.6);
    body = (1.0 - smoothstep(wide * 0.35, wide, c)) * (0.35 + 1.1 * smoothstep(0.3, 0.7, heat))
        + 0.35 * (1.0 - smoothstep(0.02, 0.09, thin)) * smoothstep(0.45, 0.7, heat);
    body *= 1.5;
}
else if (Pattern < 1.5)
{
    // Bile épaisse : nappes luisantes qui glissent, bulles inégales et déformées, jamais des ronds au compas
    float2 bend = float2(N.Fbm(p * 1.7 + s + T * 0.12), N.Fbm(p * 1.7 - s * 1.3 - T * 0.10)) - 0.5;
    float2 q = p * 2.4 + s + bend * 1.5;
    float big = N.Value(q * 0.45 + float2(3.7, T * 0.18));
    float b = N.Cell(q) + 0.10 * (torn - 0.5);
    float dome = 1.0 - smoothstep(0.05, 0.10 + 0.30 * big, b);
    float shine = 1.0 - smoothstep(0.0, 0.10, abs(N.Fbm(p * 1.3 + bend * 2.4 + s) - 0.52));
    body = dome * smoothstep(0.42, 0.7, big) * 0.75 + 0.45 * shine * shine;
}
else
{
    float2 w = float2(N.Fbm(p * 0.8 + s + T * 0.35), N.Fbm(p * 0.8 - s - T * 0.28));
    body = smoothstep(0.46, 0.72, N.Fbm(p * 0.7 + w * 3.2));
}
body = body * gnaw * (0.12 + 0.88 * fill) + 0.9 * seam * (0.25 + 0.75 * smoothstep(0.0, 0.5, Progress)) * (0.3 + 0.7 * smoothstep(0.35, 0.65, torn));
// Fin : éclat, puis elle se consume par plaques, un liseré de braise sur le bord brûlé
float keep = 1.0;
float ember = 0.0;
float flash = 0.0;
if (Release > 0.0)
{
    float burn = smoothstep(0.2, 0.8, N.Fbm(p * 2.4 + s * 3.1));
    float gone = Release * 1.25 - 0.12;
    keep = smoothstep(gone, gone + 0.10, burn);
    ember = inside * keep * (1.0 - smoothstep(gone + 0.10, gone + 0.36, burn)) * smoothstep(0.36, 0.66, torn);
    flash = Flash * exp(-Release * 9.0) * gnaw * (0.12 + 0.88 * smoothstep(0.38, 0.72, N.Fbm(p * 1.4 + s * 0.6)));
}
#if RAYHITGROUPSHADER
float3 facing = float3(0.0, 0.0, 1.0);
#else
float3 facing = cross(ddx(Where), ddy(Where));
#endif
float ground = smoothstep(0.5, 0.8, abs(facing.z) / max(length(facing), 0.000001));
"""

ZONE_LIGHT = ZONE_SHAPE + r"""
float light = 0.006 * inside + 0.024 * fill * smoothstep(0.25, 0.75, N.Fbm(p * 0.7 + s * 1.9)) + 0.26 * body + 1.4 * rim + 0.20 * halo + 0.55 * front + 0.22 * chevron
    + 0.01 * live * gnaw + Pulse * (0.035 * gnaw * lift + 0.30 * body * lift + 1.2 * rim + 0.25 * halo) + 0.8 * ember + 0.42 * flash + 0.85 * shore + 0.55 * brink
    + 0.022 * asleep;
// Bientôt, puis maintenant : la surface retient son souffle juste avant le coup (le bord reste allumé), puis s'embrase d'un seul bloc
float hush = smoothstep(0.76, 0.84, Progress) * (1.0 - smoothstep(0.88, 0.93, Progress));
float surge = smoothstep(0.90, 0.96, Progress) * (1.0 - live);
light = light * (1.0 - 0.62 * hush * Breath) + 0.5 * hush * Breath * brink + surge * Breath * (0.10 * fill + 0.45 * body * lift + 0.6 * brink);
// Au dernier instant, la surface gagne en étendue et en couleur : la lumière plafonne au lieu de brûler en blanc
float crest = 0.50 + 0.40 * saturate(brink + rim);
light = lerp(light, crest * (1.0 - exp(-light / crest)), surge);
// Le cœur blanchit un peu : vif, sans aplat
float white = 0.22 * saturate(rim * 0.6 + front * 0.4 + body * 0.2 + 0.5 * flash) * (1.0 - 0.7 * surge);
// Au soleil (feedback.json > telegraph.decal.profiles.day) : moins de lumière et de blanc, c'est le pigment qui dit la couleur
white *= lerp(1.0, 0.24, Day);
light *= lerp(1.0, 0.45, Day);
// Un bleu clair ressemble à une dalle au soleil : il s'approfondit au lieu de briller (V92)
float cold = Day * smoothstep(0.35, 0.75, Color.z - Color.x) * smoothstep(0.0, 0.2, Color.y - Color.x);
// Le violet de la Faille perd son vert : il reste loin du bleu (V98)
float rift = Day * smoothstep(0.0, 0.2, Color.x - Color.y) * smoothstep(0.35, 0.75, Color.z - Color.y);
float3 hue = Color * lerp(float3(1.0, 1.0, 1.0), float3(0.35, 0.6, 1.0), cold) * lerp(float3(1.0, 1.0, 1.0), float3(1.0, 0.3, 0.8), rift);
return lerp(hue, float3(1.0, 1.0, 1.0) * max(hue.x, max(hue.y, hue.z)), white) * Glow * light * keep * ground;
"""

ZONE_COVER = ZONE_SHAPE + r"""
float cover = (0.05 + 0.16 * open) * inside + 0.12 * gnaw + 0.30 * fill + 0.40 * scorch + 0.20 * body + 0.55 * rim + 0.10 * halo + 0.25 * front + 0.12 * chevron
    + 0.06 * live * gnaw + 0.05 * Pulse * gnaw + 0.35 * ember + 0.25 * flash + 0.45 * shore + 0.40 * brink + 0.34 * bile * inside + 0.22 * asleep;
// Au soleil, la lumière seule se perd : la matière se teinte, plus dense là où le coup est monté, jamais un aplat égal
cover += Day * ((0.20 + 0.18 * torn) * inside + 0.16 * fill + 0.10 * asleep + 0.12 * brink + 0.14 * smoothstep(0.35, 0.75, Color.z - Color.x) * inside);
return ground * keep * min(cover, 0.85 + 0.03 * Day);
"""

ZONE_PAINT = r"""
float cold = Day * smoothstep(0.35, 0.75, Color.z - Color.x) * smoothstep(0.0, 0.2, Color.y - Color.x);
float rift = Day * smoothstep(0.0, 0.2, Color.x - Color.y) * smoothstep(0.35, 0.75, Color.z - Color.y);
return Color * lerp(0.05, 0.42, Day) * lerp(float3(1.0, 1.0, 1.0), float3(0.1, 0.3, 0.95), cold) * lerp(float3(1.0, 1.0, 1.0), float3(1.0, 0.3, 0.8), rift);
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
