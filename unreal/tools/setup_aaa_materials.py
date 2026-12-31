# -*- coding: utf-8 -*-
"""Matériaux des effets AAA (ABSAaaWorld, UBSAaaHeroLook), lancé dans l'éditeur Unreal, sans fenêtre, après setup_materials.py :

  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/setup_aaa_materials.py" -AllowCommandletRendering

1. Importe les 19 planches animées 8 × 8 du jeu Godot (assets/vfx/flipbooks/*.png : R chaleur, G ordre d'érosion,
   A densité) sous /Game/BestSlayer/Vfx/Flipbooks/T_Flip_<nom>, en linéaire.
2. Crée sous /Game/BestSlayer/Materials/Vfx/ (chemins lus par Private/Vfx/BSAaa*.cpp) :
   - M_AaaFlipAdd, M_AaaFlipMix : planches additives et éclairées (fx_flipbook.gdshader).
  - M_AaaFlipFire : feu posé vu de près (vasques, foyer, bougies du hub), lumière et couverture.
   - M_AaaBeam : une gaine du laser de la Mère-Crachat (gaine érodée, stries, anneaux qui filent, fumerolles).
   - M_AaaAir : onde d'air, elle déforme l'image derrière elle ; un voile de poussière, aucun trait.
   - M_AaaPunch : coup de poing à l'écran de l'ultime de Sévère (post-traitement).
   - M_AaaHitRim : liseré d'un coup, d'un bouclier ou d'une élite (surcouche).
   - M_AaaAura : aura de l'arme (surcouche).
   - M_AaaHeroOutline : contour du héros et silhouette à travers ce qui le cache (post-traitement).
   - M_AaaTeamOutline : contour d'équipe des autres héros du Débordement (allié fin, adversaire épais), jamais à travers un mur.
   - M_AaaScar : entaille de combat dans la dalle (décalque), sombre et mate, jamais lumineuse.
   - M_AaaFade : copie de M_BS_Personnage qui s'efface en trame, pour l'ennemi passé devant le héros.
Les formules (constantes HLSL en majuscules) sont compilées telles quelles par l'aperçu cloud (unreal/tools/aaa-preview) :
jamais de sélection à plusieurs lettres (.xy, .rgb), seulement .x .y .z .w et les constructeurs.
Rapport : unreal/BestSlayer/Saved/aaa_materials.json.
"""
import json
import os

import unreal

ROOT = "/Game/BestSlayer/Materials/Vfx"
SHEETS = "/Game/BestSlayer/Vfx/Flipbooks"
CHARACTER = "/Game/BestSlayer/Materials/M_BS_Personnage"
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCES = os.path.normpath(os.path.join(PROJECT, "..", "..", "assets", "vfx", "flipbooks"))
HUB_SOURCES = os.path.join(PROJECT, "Data", "hub_textures", "flammes")   # hub_flames.py : brasier, étincelles et bougie
REPORT = os.path.join(PROJECT, "Saved", "aaa_materials.json")

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {"materials": [], "textures": [], "errors": []}

F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F2 = unreal.CustomMaterialOutputType.CMOT_FLOAT2
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
F4 = unreal.CustomMaterialOutputType.CMOT_FLOAT4
MP = unreal.MaterialProperty

# --- Formules -------------------------------------------------------------------------------------------------------

# Un nœud Custom ne peut pas déclarer de fonction, seulement une struct
NOISE = r"""
struct FAaaNoise
{
    float Hash(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
    float Value(float2 p)
    {
        float2 i = floor(p);
        float2 f = p - i;
        float2 u = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), u.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), u.x), u.y);
    }
    float Hash3(float3 p)
    {
        p = frac(p * 0.3183099 + 0.1);
        p = p * 17.0;
        return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
    }
    float Value3(float3 p)
    {
        float3 i = floor(p);
        float3 f = p - i;
        float3 u = f * f * (3.0 - 2.0 * f);
        float low = lerp(lerp(Hash3(i), Hash3(i + float3(1, 0, 0)), u.x), lerp(Hash3(i + float3(0, 1, 0)), Hash3(i + float3(1, 1, 0)), u.x), u.y);
        float high = lerp(lerp(Hash3(i + float3(0, 0, 1)), Hash3(i + float3(1, 0, 1)), u.x), lerp(Hash3(i + float3(0, 1, 1)), Hash3(i + float3(1, 1, 1)), u.x), u.y);
        return lerp(low, high, u.z);
    }
};
FAaaNoise N;
"""

# Place d'une image de la planche 8 × 8 ; le bord garde un demi-texel pour ne pas lire la voisine
FLIP_CELL = r"""
float f = clamp(floor(Frame + Next), 0.0, 63.0);
float2 inner = clamp(UV, float2(0.008, 0.008), float2(0.992, 0.992));
return float2((f - 8.0 * floor(f / 8.0) + inner.x) / 8.0, (floor(f / 8.0) + inner.y) / 8.0);
"""

# RGB = énergie, A = opacité (fx_flipbook.gdshader)
FLIP_LOOK = r"""
float k = frac(Frame);
float heat = lerp(S0.x, S1.x, k);
float order = lerp(S0.y, S1.y, k);
float mass = lerp(A0, A1, k);
float dens = mass * smoothstep(Fade.x, Fade.x + 0.18, order * 0.6 + mass * 0.4 + 0.001);
float3 col = lerp(Tint * Look.x, Tint, smoothstep(0.0, 0.6, heat));
col = lerp(col, float3(1.0, 1.0, 1.0), smoothstep(0.65, 1.0, heat) * Look.y);
"""
FLIP_ADD = FLIP_LOOK + r"""
return col * (Fade.y * Gain * dens * Alpha * Soft);
"""
# Feu posé : bord orange sombre, corps à la teinte, cœur jaune chaud. Couvre ce qu'il cache : du feu seulement additif
# vire au rose devant une pierre claire.
FLIP_FIRE = FLIP_LOOK + r"""
// Presque pas de bleu et une lumière mesurée : trop fort, le rendu de l'écran décolore l'orange en saumon
float3 fire = lerp(Tint * float3(0.55, 0.42, 0.10), Tint * float3(0.95, 1.30, 0.30), smoothstep(0.0, 0.50, heat));
fire = lerp(fire, float3(1.25, 0.72, 0.10), smoothstep(0.45, 1.0, heat) * Look.y);
return fire * (Fade.y * Gain * dens * Alpha * Soft);
"""
FLIP_FIRE_COVER = FLIP_LOOK + r"""
return saturate(dens * Alpha * Soft * Fade.y * Look.x);
"""
FLIP_MIX_COLOR = FLIP_LOOK + r"""
return col;
"""
FLIP_MIX_GLOW = FLIP_LOOK + r"""
// Fumée : un fond propre, et la lueur du feu par-dessous (UnderColor)
return col * (Gain * Fade.y) + UnderColor * (Glow * lerp(0.35, 1.0, smoothstep(0.2, 1.0, UV.y)) * heat);
"""
FLIP_MIX_ALPHA = FLIP_LOOK + r"""
return saturate(dens * Alpha * Soft);
"""

# Laser : U autour du tube, V = part de la longueur ; Length en mètres
BEAM_SWELL = NOISE + r"""
float along = UV.y * Length;
float a = UV.x * 6.2831853;
float pinch = lerp(0.35, 1.0, smoothstep(0.0, 1.6, along));
float n = N.Value(float2(along * 0.45 - 6.0 * T + cos(a) * 1.3, sin(a) * 1.3)) - 0.5;
return Out * (Radius * (pinch * (1.0 + Wobble * n * 2.0) - 1.0));
"""
BEAM_LOOK = NOISE + r"""
float along = UV.y * Length;
float u = abs(UV.x * 2.0 - 1.0); // replié : aucune couture le long du tube
// Une gaine rongée n'a pas de contour : elle se fond bien avant sa silhouette, sinon le laser se lit comme un tube
float body = pow(max(Facing, 0.0001), EdgePower + (Erosion > 0.0 ? 1.4 : 0.6));
// Les paquets sont penchés et inégaux autour du tube : jamais une coupe droite en travers
float skew = 1.6 * sin(UV.x * 6.2831853 + along * 0.7) + 0.9 * sin(UV.x * 18.849556 - along * 0.4);
// Le cœur respire : paquets d'énergie serrés puis creux, jamais une barre blanche unie
float surge = (Erosion > 0.0 ? 1.0 : 0.55) * (0.22 + 1.1 * smoothstep(0.2, 0.8, N.Value(float2(along * 0.55 - 9.0 * T + skew, 3.1 + 2.0 * UV.x))));
// Stries fines qui filent le long du faisceau
float s = 0.6 * N.Value(float2(u * 5.0, along * 0.35 - 10.5 * T)) + 0.4 * N.Value(float2(u * 12.0, along * 0.945 - 16.8 * T));
float k = lerp(1.0, 0.25 + 1.6 * smoothstep(0.35, 0.85, s), Streaks);
// Renflements d'énergie, un tous les six mètres, qui courent vers l'impact
float ring = 1.0 + Rings * 2.0 * pow(0.5 + 0.5 * cos((along - 40.0 * T + 1.6 * skew) / 6.0 * 6.2831853), 24.0);
float wisp = 1.0;
if (Erosion > 0.0)
{
    float wq = (along - T * Speed) / max(Stretch, 0.1);
    float wn = 0.65 * N.Value(float2(u * 4.0 + N.Value(float2(wq * 0.5, u * 2.0)) * 1.5, wq)) + 0.35 * N.Value(float2(u * 9.0, wq * 2.3 + 5.0));
    wisp = smoothstep(Erosion, Erosion + 0.18, wn) * 1.8;
}
float caps = smoothstep(0.0, 0.25, along) * smoothstep(0.0, EdgePower > 1.0 ? 3.0 : 1.0, Length - along);
float close = smoothstep(2.5, 9.0, Near * 0.01);
if (Erosion > 0.0)
{
    // La gaine naît et meurt en lambeaux de longueurs inégales, jamais coupée droit ; près du héros, elle s'ouvre
    float fray = 0.6 + 2.6 * N.Value(float2(u * 6.0 + 3.0, T * 2.0));
    caps = smoothstep(0.0, fray, along) * smoothstep(0.4, 1.6 + 2.0 * fray, Length - along);
    close = 0.75 * smoothstep(4.0, 14.0, Near * 0.01);
}
// Tiré droit vers la caméra, il s'efface au lieu de blanchir l'écran
return Tint * (Intensity * Gain * body * surge * k * ring * wisp * caps * close);
"""

PUNCH_UV = r"""
float2 d = Screen - 0.5;
float2 even = float2(d.x * Aspect, d.y);
float r = length(even);
float2 dir = r > 0.0001 ? d / r : float2(0.0, 0.0);
float w = (r - WaveRadius) / 0.12;
float2 off = d * (Barrel * r) + dir * (exp(-w * w) * WaveStrength);
float ab = Aberration * (0.4 + r) * Channel;
return clamp(Screen + off + dir * ab, float2(0.001, 0.001), float2(0.999, 0.999));
"""
PUNCH_MIX = r"""
float2 d = Screen - 0.5;
float r = length(float2(d.x * Aspect, d.y));
return float3(Red, Green, Blue) * (1.0 - Vignette * smoothstep(0.35, 1.0, r));
"""

RIM_LOOK = r"""
// Reach 0 = tout le corps ; sinon l'éclat vit autour du point touché, Far = ce qui reste du liseré plus loin.
// Colonne le long du coup (Dir) : le point visé flotte devant un corps plus maigre que sa capsule, l'éclat reste sur la peau
float3 gap = P - At;
gap -= Dir * dot(gap, Dir);
float near = Reach > 1.0 ? 1.0 - smoothstep(0.3 * Reach, Reach, length(gap)) : 1.0;
return Color * (pow(saturate(1.0 - Facing), max(Sharpness, 0.1)) * Strength * lerp(Far, 1.0, near) + Core * near);
"""

# Aura : P et BladeFrom en cm relatifs à la caméra ; BladeRadius 0 = toute l'arme
AURA_LOOK = NOISE + r"""
float3 rel = P - From;
float3 axis = Axis / max(length(Axis), 0.0001);
float along = dot(rel, axis);
float3 side = rel - axis * along;
float mask = 1.0;
if (BladeRadius > 0.5)
{
    // Le héros est un seul maillage : l'aura ne prend que le cylindre de la lame
    mask = (1.0 - smoothstep(BladeRadius * 0.6, BladeRadius, length(side))) * smoothstep(MaskFrom, MaskTo, along)
        * (1.0 - smoothstep(BladeLength, BladeLength + 12.0, along));
}
float3 p = rel * (Density * 0.01) - axis * (T * Speed);
float n = N.Value3(p) * 0.65 + N.Value3(p * 2.3 + 7.0) * 0.35;
float wisps = smoothstep(0.38, 0.82, n);
float rim = pow(saturate(1.0 - Facing), 2.0);
float g = (along - Sweep) / max(GlintWidth, 0.5);
float band = BladeRadius > 0.5 ? Glint * exp(-g * g) * mask : 0.0;
float a = (0.04 + 0.96 * rim) * (0.1 + wisps) * Intensity * mask + band * (0.35 + 0.65 * rim);
return lerp(Color, Core, saturate(wisps * rim * 1.4 + band)) * (Energy * a);
"""

# Entaille de combat (fx_ground_scar.gdshader) : P et From en cm relatifs à la caméra ; x en travers, z le long, en mètres.
# Aucune lumière, aucune ramification : un seul trait dans le sens du coup.
SCAR = NOISE + r"""
float3 rel = (P - From) * 0.01;
float3 across = cross(Up, Axis);
float x = dot(rel, across);
float z = dot(rel, Axis);
float t = saturate(z / max(Long, 0.01));
// Le sol seul : ni les bords d'un îlot, ni ce qui dépasse de la dalle
float level = 1.0 - smoothstep(0.03, 0.06, abs(dot(rel, Up)));
// Profil d'un coup de lame : entrée franche, ventre au premier tiers, sortie très fine
float body = smoothstep(0.0, 0.1, t) * pow(max(1.0 - t, 0.0), 0.75) * 1.35;
body = body * (1.0 - smoothstep(Reach - 0.06, Reach + 0.02, t));
// Bord cassé par éclats de pierre, pas ondulé
float chip = N.Value(float2(z * 7.0, Seed)) * 4.0;
chip = (floor(chip) + smoothstep(0.35, 0.65, frac(chip))) / 4.0;
float w = max(CutW * body * (0.62 + 0.55 * chip), 0.0001);
float has = step(0.002, w);
float side = x - (N.Value(float2(z * 1.7, Seed + 4.0)) - 0.5) * 0.05 * smoothstep(0.0, 0.3, t);
float d = abs(side);
float inside = (1.0 - smoothstep(w * 0.55, w * 1.12, d)) * has;
// Lèvre écaillée : la pierre fraîchement cassée est plus claire que la dalle, surtout d'un côté
float lip = (1.0 - smoothstep(w, w + 0.075 * body * (0.4 + N.Value(float2(z * 11.0, Seed + 9.0))) + 0.0001, d)) * (1.0 - inside) * has;
float fleck = smoothstep(0.72, 0.8, N.Value(float2(x * 34.0 + Seed * 3.0, z * 27.0 + Seed * 3.0))) * (1.0 - smoothstep(w + 0.02, w + 0.18, d)) * body;
float soot = (1.0 - smoothstep(0.0, CutW * 2.6 * max(body, 0.001), d)) * body * Soot * (0.55 + 0.45 * N.Value(float2(x * 6.0 + Seed, z * 6.0 + Seed)));
"""
SCAR_COLOR = SCAR + r"""
float worn = 0.55 + 0.45 * N.Value(float2(x * 40.0 + Seed, z * 34.0 + Seed));
float lit = step(0.0, side);
float3 color = lerp(Deep, Fresh * (worn * (0.6 + 0.4 * lit)), max(lip, fleck));
// Creux : fond noir, une paroi qui prend le jour, l'autre dans l'ombre
float depth = saturate(1.0 - d / w);
float strata = 0.6 + 0.4 * N.Value(float2(z * 26.0 + Seed * 2.0, side * 60.0 + Seed * 2.0));
float wall = pow(1.0 - depth, 1.4) * lerp(0.62, 0.16, lit) * strata;
return lerp(color, lerp(Deep * lerp(1.5, 0.5, depth), Fresh, wall), inside);
"""
SCAR_COVER = SCAR + r"""
return saturate(max(max(soot * 0.8, lip * 0.75), max(fleck * 0.5, inside * 0.9))) * Fade * level;
"""

# Contour et rayons X : étiquettes et profondeurs des voisins, à 1,5 px et 4 px
LENS_LOOK = r"""
float at = step(abs(C0 - Stencil), 0.5);
float ring = max(max(step(abs(A0 - Stencil), 0.5), step(abs(A1 - Stencil), 0.5)), max(step(abs(A2 - Stencil), 0.5), step(abs(A3 - Stencil), 0.5)));
float gap = 4.0 - step(abs(B0 - Stencil), 0.5) - step(abs(B1 - Stencil), 0.5) - step(abs(B2 - Stencil), 0.5) - step(abs(B3 - Stencil), 0.5);
float hidden = at * step(Scene + Bias, Own);
float outline = (1.0 - at) * ring * OutlineAlpha;
// Corps caché : un voile très léger, et un bord qui monte vers la silhouette
float veil = hidden * (FillAlpha + RimAlpha * pow(saturate(gap * 0.25), 1.0 / max(RimPower * 0.5, 0.5)));
float a = saturate(max(outline, veil));
return lerp(Image, Color * Energy, a);
"""

# Étiquette d'un point, seulement si le corps qui la porte est devant le décor : un héros caché n'a pas de contour
TEAM_SEEN = r"""
return Tag * step(Own, Scene + Bias);
"""

# Contour d'équipe : allié en trait fin, adversaire deux fois plus épais (lisible sans la couleur). Il se pose sur le
# décor et les monstres, jamais sur un héros, sauf l'adversaire sur un allié.
TEAM_LOOK = r"""
float foeRing = max(max(max(step(abs(A0 - Foe), 0.5), step(abs(A1 - Foe), 0.5)), max(step(abs(A2 - Foe), 0.5), step(abs(A3 - Foe), 0.5))),
    max(max(step(abs(B0 - Foe), 0.5), step(abs(B1 - Foe), 0.5)), max(step(abs(B2 - Foe), 0.5), step(abs(B3 - Foe), 0.5))));
float allyRing = max(max(step(abs(A0 - Ally), 0.5), step(abs(A1 - Ally), 0.5)), max(step(abs(A2 - Ally), 0.5), step(abs(A3 - Ally), 0.5)));
float bare = step(C0, 0.5);
float foe = foeRing * max(bare, step(abs(C0 - Ally), 0.5)) * FoeAlpha;
float mate = allyRing * bare * AllyAlpha;
return lerp(lerp(Image, AllyColor * Energy, mate), FoeColor * Energy, foe);
"""

# Trame ordonnée 4 × 4, tournée à chaque image : l'anticrénelage temporel la fond en transparence
FADE_MASK = r"""
#if SHADOW_DEPTH_SHADER
return 1.0;
#else
float2 q = floor(Parameters.SvPosition.xy) + float2(View.StateFrameIndexMod8 * 5, View.StateFrameIndexMod8 * 3);
q = fmod(q, 4.0);
float2 lo = fmod(q, 2.0);
float2 hi = floor(q * 0.5);
float b = 4.0 * (2.0 * abs(lo.x - lo.y) + lo.y) + (2.0 * abs(hi.x - hi.y) + hi.y);
return saturate(1.0 - Veil) > (b + 0.5) / 16.0 ? 1.0 : 0.0;
#endif
"""


# --- Outils ---------------------------------------------------------------------------------------------------------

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
    e.set_editor_property("default_value", unreal.LinearColor(*color))
    return e


def scalars(mat, values, x=-1200, y=600):
    """Paramètres sous forme d'entrées de nœud, du même nom."""
    return [(name, scalar(mat, name, value, x, y + 90 * i), "") for i, (name, value) in enumerate(values)]


def coords(mat, index, x, y):
    e = expr(mat, unreal.MaterialExpressionTextureCoordinate, x, y)
    e.set_editor_property("coordinate_index", index)
    return e


def part(mat, source, channel, x, y):
    """Une composante (« r » ou « g ») d'un vecteur."""
    e = expr(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        e.set_editor_property(c, c == channel)
    join(source, "", e, "")
    return e


def join(source, output, target, pin):
    if not mel.connect_material_expressions(source, output, target, pin):
        report["errors"].append("{} > {} : liaison refusée".format(target.get_name(), pin or "entrée"))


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


def optional(target, prop, value):
    """Réglage de confort : son absence dans une version du moteur ne doit pas coûter le matériau."""
    try:
        target.set_editor_property(prop, value())
    except Exception as exc:  # noqa: BLE001
        report["errors"].append("{} > {} (facultatif) : {}".format(target.get_name(), prop, exc))


def soft_edge(mat, distance, x, y):
    e = expr(mat, unreal.MaterialExpressionDepthFade, x, y)
    e.set_editor_property("fade_distance_default", distance)
    return e


def facing(mat, x, y):
    """|normale · regard|, 1 de face."""
    n = expr(mat, unreal.MaterialExpressionVertexNormalWS, x, y)
    v = expr(mat, unreal.MaterialExpressionCameraVectorWS, x, y + 120)
    return custom(mat, "Face à la caméra", "return abs(dot(normalize(Nrm), Cam));", [("Nrm", n, ""), ("Cam", v, "")], F1, x + 250, y)


def camera_relative(mat, name, x, y):
    """Point du monde (paramètre, cm) ramené près de la caméra : un nœud Custom ne reçoit pas les grandes coordonnées."""
    e = expr(mat, unreal.MaterialExpressionTransformPosition, x + 200, y)
    e.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    e.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_TRANSLATED_WORLD)
    join(vector(mat, name, (0, 0, 0, 0), x, y), "", e, "")
    return e


def pixel_position(mat, x, y):
    e = expr(mat, unreal.MaterialExpressionWorldPosition, x, y)
    e.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    return e


def on_characters(mat):
    """Usage enregistré avec l'asset : en jeu, le moteur ne l'ajoute pas et montrerait le matériau par défaut."""
    mel.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)


def finish(mat):
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat, only_if_is_dirty=False)
    report["materials"].append(mat.get_path_name())


# --- Planches -------------------------------------------------------------------------------------------------------

def missing_sheets():
    """Planches que le jeu demande et que les dossiers n'ont pas : un fichier oublié ne laisse sinon aucune trace."""
    with open(os.path.join(SOURCES, "..", "..", "data", "feedback.json"), encoding="utf-8") as f:
        wanted = [(SOURCES, name) for name in json.load(f)["flipbooks"]["sheets"] if not name.startswith("_")]
    wanted += [(HUB_SOURCES, name) for name in ("hub_fire", "hub_candle", "hub_ember")]
    return [name for folder, name in wanted if not os.path.isfile(os.path.join(folder, name + ".png"))]


def import_sheets():
    for name in missing_sheets():
        report["errors"].append("planche {} absente du dossier".format(name))
    for folder, source in [(d, f) for d in (SOURCES, HUB_SOURCES) for f in sorted(os.listdir(d))]:
        if not source.endswith(".png"):
            continue
        name = "T_Flip_" + os.path.splitext(source)[0]
        task = unreal.AssetImportTask()
        for prop, value in (("filename", os.path.join(folder, source)), ("destination_path", SHEETS), ("destination_name", name),
                            ("automated", True), ("replace_existing", True), ("save", True)):
            task.set_editor_property(prop, value)
        tools.import_asset_tasks([task])
        texture = unreal.load_asset("{}/{}".format(SHEETS, name))
        if not isinstance(texture, unreal.Texture2D):
            report["errors"].append("planche {} non importée".format(name))
            continue
        # Des données, pas une couleur ; sans mipmaps, une image ne lit jamais sa voisine
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_EFFECTS)
        eal.save_loaded_asset(texture, only_if_is_dirty=False)
        report["textures"].append(texture.get_path_name())


def sheet_inputs(mat, extra):
    """Deux lectures de la planche (image courante et suivante) et les données des sommets."""
    uv = coords(mat, 0, -1900, -300)
    data = coords(mat, 1, -1900, -150)
    frame = part(mat, data, "r", -1700, -150)
    default = unreal.load_asset(SHEETS + "/T_Flip_fire_burst")
    reads = []
    for i in (0, 1):
        step = expr(mat, unreal.MaterialExpressionConstant, -1700, 0 + 80 * i)
        step.set_editor_property("r", float(i))
        cell = custom(mat, "Planche : image {}".format(i), FLIP_CELL, [("UV", uv, ""), ("Frame", frame, ""), ("Next", step, "")], F2, -1450, -300 + 200 * i)
        tex = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -1150, -300 + 250 * i)
        tex.set_editor_property("parameter_name", "Sheet")
        if default:
            tex.set_editor_property("texture", default)
        tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        join(cell, "", tex, "UVs")
        reads += [("S{}".format(i), tex, "RGB"), ("A{}".format(i), tex, "A")]
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -1150, 250)
    inputs = reads + [("UV", uv, ""), ("Frame", frame, ""), ("Look", coords(mat, 2, -1150, 400), ""), ("Fade", coords(mat, 3, -1150, 500), ""),
                      ("Tint", vc, ""), ("Alpha", vc, "A")]
    return inputs + extra, part(mat, data, "g", -1700, 250)


def flip_add():
    mat = fresh_material("M_AaaFlipAdd")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    ins, _ = sheet_inputs(mat, scalars(mat, [("Gain", 1.5)]) + [("Soft", soft_edge(mat, 25.0, -1150, 800), "")])
    em = custom(mat, "Planche additive : lumière", FLIP_ADD, ins, F3, -600, 0)
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_AaaFlipAdd")
    finish(mat)


def flip_fire():
    mat = fresh_material("M_AaaFlipFire")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)   # lumière + fond × (1 − couverture)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    ins, _ = sheet_inputs(mat, scalars(mat, [("Gain", 0.95)]) + [("Soft", soft_edge(mat, 12.0, -1150, 800), "")])
    link(custom(mat, "Feu posé : lumière", FLIP_FIRE, ins, F3, -600, 0), "", MP.MP_EMISSIVE_COLOR, "M_AaaFlipFire > lumière")
    link(custom(mat, "Feu posé : couverture", FLIP_FIRE_COVER, ins, F1, -600, 200), "", MP.MP_OPACITY, "M_AaaFlipFire > couverture")
    finish(mat)


def flip_mix():
    mat = fresh_material("M_AaaFlipMix")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    # Éclairage en volume : une fumée n'a pas de normale, elle prend la lumière de la scène
    optional(mat, "translucency_lighting_mode", lambda: unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    under = vector(mat, "UnderColor", (1.0, 0.27, 0.05, 1.0), -1150, 900)
    ins, glow = sheet_inputs(mat, scalars(mat, [("Gain", 0.12)]) + [("Soft", soft_edge(mat, 60.0, -1150, 800), "")])
    color = custom(mat, "Planche éclairée : couleur", FLIP_MIX_COLOR, ins, F3, -600, -200)
    em = custom(mat, "Planche éclairée : lueur", FLIP_MIX_GLOW, ins + [("Glow", glow, ""), ("UnderColor", under, "")], F3, -600, 0)
    op = custom(mat, "Planche éclairée : opacité", FLIP_MIX_ALPHA, ins, F1, -600, 200)
    rough = expr(mat, unreal.MaterialExpressionConstant, -600, 400)
    rough.set_editor_property("r", 1.0)
    link(color, "", MP.MP_BASE_COLOR, "M_AaaFlipMix > couleur")
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_AaaFlipMix > lueur")
    link(op, "", MP.MP_OPACITY, "M_AaaFlipMix > opacité")
    link(rough, "", MP.MP_ROUGHNESS, "M_AaaFlipMix > rugosité")
    finish(mat)


# --- Laser, air, écran ----------------------------------------------------------------------------------------------

def beam():
    mat = fresh_material("M_AaaBeam")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    uv = coords(mat, 0, -1200, -300)
    time = expr(mat, unreal.MaterialExpressionTime, -1200, -200)
    length = scalar(mat, "Length", 10.0, -1200, -100)
    out = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1200, 0)
    swell = custom(mat, "Laser : gonflement", BEAM_SWELL, [("UV", uv, ""), ("T", time, ""), ("Length", length, ""), ("Out", out, "")]
                   + scalars(mat, [("Radius", 40.0), ("Wobble", 0.1)], -1200, 100), F3, -600, 300)
    tint = vector(mat, "Tint", (0.35, 1.0, 0.1, 1.0), -1200, 350)
    near = expr(mat, unreal.MaterialExpressionPixelDepth, -1200, 500)
    look = custom(mat, "Laser : lumière", BEAM_LOOK, [("UV", uv, ""), ("T", time, ""), ("Length", length, ""), ("Tint", tint, ""),
                                                      ("Facing", facing(mat, -1200, 1600), ""), ("Near", near, "")]
                  + scalars(mat, [("EdgePower", 2.0), ("Streaks", 0.5), ("Rings", 0.5), ("Erosion", 0.0), ("Stretch", 3.0), ("Speed", 20.0),
                                  ("Intensity", 1.0), ("Gain", 1.0)]), F3, -600, 0)
    link(look, "", MP.MP_EMISSIVE_COLOR, "M_AaaBeam > lumière")
    link(swell, "", MP.MP_WORLD_POSITION_OFFSET, "M_AaaBeam > gonflement")
    finish(mat)


def air():
    mat = fresh_material("M_AaaAir")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    optional(mat, "refraction_method", lambda: unreal.RefractionMode.RM_2D_OFFSET)
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -900, 0)
    soft = soft_edge(mat, 30.0, -900, 200)
    op = custom(mat, "Onde d'air : voile", "return saturate(Alpha * Soft);", [("Alpha", vc, "A"), ("Soft", soft, "")], F1, -500, 100)
    em = custom(mat, "Onde d'air : poussière", "return Tint * 0.6;", [("Tint", vc, "")], F3, -500, 0)
    push = custom(mat, "Onde d'air : décalage", "return Push * Soft;", [("Push", coords(mat, 1, -900, 350), ""), ("Soft", soft, "")], F2, -500, 300)
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_AaaAir > poussière")
    link(op, "", MP.MP_OPACITY, "M_AaaAir > voile")
    link(push, "", MP.MP_REFRACTION, "M_AaaAir > décalage")
    finish(mat)


def screen_material(name):
    """Post-traitement avant l'anticrénelage temporel : contours et profondeurs tremblent alors avec l'image."""
    mat = fresh_material(name)
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    optional(mat, "blendable_location", lambda: unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_DOF)
    screen = expr(mat, unreal.MaterialExpressionScreenPosition, -2000, 0)
    return mat, screen


def scene_texture(mat, kind, uv, x, y):
    e = expr(mat, unreal.MaterialExpressionSceneTexture, x, y)
    e.set_editor_property("scene_texture_id", kind)
    if uv:
        join(uv, "", e, "")
    return e


def aspect_of(mat, image, x, y):
    return custom(mat, "Format de l'écran", "return Size.x / max(Size.y, 1.0);", [("Size", image, "Size")], F1, x, y)


def punch():
    mat, screen = screen_material("M_AaaPunch")
    source = unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0
    aspect = aspect_of(mat, scene_texture(mat, source, None, -2000, 300), -1700, 300)
    dials = scalars(mat, [("Barrel", 0.0), ("WaveRadius", 0.0), ("WaveStrength", 0.0), ("Aberration", 0.0)], -2000, 600)
    planes = []
    for i, (plane, channel, side) in enumerate((("Red", "r", 1.0), ("Green", "g", 0.0), ("Blue", "b", -1.0))):
        shift = expr(mat, unreal.MaterialExpressionConstant, -1700, 500 + 80 * i)
        shift.set_editor_property("r", side)
        uv = custom(mat, "Écran : déformation " + plane, PUNCH_UV, [("Screen", screen, ""), ("Aspect", aspect, ""), ("Channel", shift, "")] + dials,
                    F2, -1400, 200 * i)
        planes.append((plane, part(mat, scene_texture(mat, source, uv, -1100, 200 * i), channel, -800, 200 * i), ""))
    em = custom(mat, "Écran : image", PUNCH_MIX, [("Screen", screen, ""), ("Aspect", aspect, "")] + planes
                + scalars(mat, [("Vignette", 0.0)], -1100, 800), F3, -500, 0)
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_AaaPunch")
    finish(mat)


def hero_outline():
    mat, screen = screen_material("M_AaaHeroOutline")
    ids = unreal.SceneTextureId
    image = scene_texture(mat, ids.PPI_POST_PROCESS_INPUT0, None, -1600, -300)
    inputs = [("Image", part3(mat, image, -1300, -300), ""),
              ("Scene", part(mat, scene_texture(mat, ids.PPI_SCENE_DEPTH, None, -1600, -100), "r", -1300, -100), ""),
              ("Own", part(mat, scene_texture(mat, ids.PPI_CUSTOM_DEPTH, None, -1600, 100), "r", -1300, 100), ""),
              ("C0", part(mat, scene_texture(mat, ids.PPI_CUSTOM_STENCIL, None, -1600, 300), "r", -1300, 300), "")]
    for ring, pixels in (("A", 1.5), ("B", 4.0)):
        for i, (dx, dy) in enumerate(((1, 0), (-1, 0), (0, 1), (0, -1))):
            y = 500 + 200 * (i + (4 if ring == "B" else 0))
            # Taille en pixels d'une image de 1080 lignes : même épaisseur à toute définition
            uv = custom(mat, "Contour : voisin", "return Screen + float2({}, {}) * (Size.y / 1080.0) / max(Size.x, 1.0) * float2(1.0, Size.x / max(Size.y, 1.0));"
                        .format(dx * pixels, dy * pixels), [("Screen", screen, ""), ("Size", image, "Size")], F2, -1900, y)
            inputs.append((ring + str(i), part(mat, scene_texture(mat, ids.PPI_CUSTOM_STENCIL, uv, -1600, y), "r", -1300, y), ""))
    em = custom(mat, "Contour et silhouette cachée", LENS_LOOK, inputs + [("Color", vector(mat, "Color", (0.05, 0.9, 0.7, 1.0), -1000, 900), "")]
                + scalars(mat, [("Stencil", 201.0), ("OutlineAlpha", 0.35), ("FillAlpha", 0.04), ("RimAlpha", 0.45), ("RimPower", 3.0), ("Bias", 12.0),
                                ("Energy", 1.0)], -1000, 1050), F3, -500, 0)
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_AaaHeroOutline")
    finish(mat)


def team_outline():
    """Un seul matériau pour les deux équipes : deux instances d'un même maître se fondraient en une dans le post-traitement."""
    mat, screen = screen_material("M_AaaTeamOutline")
    ids = unreal.SceneTextureId
    image = scene_texture(mat, ids.PPI_POST_PROCESS_INPUT0, None, -1600, -600)
    tags = scene_texture(mat, ids.PPI_CUSTOM_STENCIL, None, -2200, -200)
    bias = scalar(mat, "Bias", 12.0, -1700, -400)

    def seen(uv, y):
        return custom(mat, "Contour d'équipe : visible", TEAM_SEEN, [
            ("Tag", part(mat, scene_texture(mat, ids.PPI_CUSTOM_STENCIL, uv, -1600, y), "r", -1300, y), ""),
            ("Own", part(mat, scene_texture(mat, ids.PPI_CUSTOM_DEPTH, uv, -1600, y + 120), "r", -1300, y + 120), ""),
            ("Scene", part(mat, scene_texture(mat, ids.PPI_SCENE_DEPTH, uv, -1600, y + 240), "r", -1300, y + 240), ""),
            ("Bias", bias, "")], F1, -1000, y)

    inputs = [("Image", part3(mat, image, -1300, -600), ""), ("C0", seen(None, -200), "")]
    for ring, pixels in (("A", 1.5), ("B", 3.2)):
        for i, (dx, dy) in enumerate(((1, 0), (-1, 0), (0, 1), (0, -1))):
            y = 300 + 400 * (i + (4 if ring == "B" else 0))
            # Pas de l'étiquette, à la définition interne du rendu : au moins un pixel (allié), deux (adversaire), même agrandi par le TSR
            uv = custom(mat, "Contour d'équipe : voisin", "return Screen + float2({}, {}) * max({} * Size.y / 1080.0, {}) / max(Size.xy, 1.0);"
                        .format(dx, dy, pixels, 1.0 if ring == "A" else 2.0), [("Screen", screen, ""), ("Size", tags, "Size")], F2, -1900, y)
            inputs.append((ring + str(i), seen(uv, y), ""))
    em = custom(mat, "Contour d'équipe", TEAM_LOOK, inputs
                + [("AllyColor", vector(mat, "AllyColor", (0.5, 0.63, 0.79, 1.0), -700, 900), ""), ("FoeColor", vector(mat, "FoeColor", (0.8, 0.36, 0.1, 1.0), -700, 1050), "")]
                + scalars(mat, [("Ally", 202.0), ("Foe", 203.0), ("AllyAlpha", 0.6), ("FoeAlpha", 0.9), ("Energy", 1.0)], -700, 1200), F3, -300, 0)
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_AaaTeamOutline")
    finish(mat)


def part3(mat, source, x, y):
    e = expr(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        e.set_editor_property(c, c != "a")
    join(source, "", e, "")
    return e


# --- Surcouches des corps -------------------------------------------------------------------------------------------

def overlay(name):
    mat = fresh_material(name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    on_characters(mat)
    return mat


def grow(mat, code, inputs, what):
    out = expr(mat, unreal.MaterialExpressionVertexNormalWS, -900, 1500)
    link(custom(mat, what, code, [("Out", out, "")] + inputs, F3, -500, 1500), "", MP.MP_WORLD_POSITION_OFFSET, what)


def hit_rim():
    mat = overlay("M_AaaHitRim")
    em = custom(mat, "Liseré : lumière", RIM_LOOK, [("Color", vector(mat, "Color", (1, 1, 1, 1), -1200, 0), ""), ("Facing", facing(mat, -1200, 200), ""),
                 ("P", pixel_position(mat, -1200, -250), ""), ("At", camera_relative(mat, "HitAt", -1400, -400), ""),
                 ("Dir", vector(mat, "HitDir", (0, 0, 0, 0), -1200, -550), "")]
                + scalars(mat, [("Strength", 0.0), ("Core", 0.0), ("Sharpness", 2.0), ("Reach", 0.0), ("Far", 1.0)]), F3, -500, 0)
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_AaaHitRim")
    grow(mat, "return Out * 0.4;", [], "Liseré : décollement")
    finish(mat)


def aura():
    mat = overlay("M_AaaAura")
    time = expr(mat, unreal.MaterialExpressionTime, -1200, -100)
    width = scalar(mat, "Width", 1.0, -1200, 1700)
    em = custom(mat, "Aura : lumière", AURA_LOOK, [
        ("P", pixel_position(mat, -1200, -250), ""), ("From", camera_relative(mat, "BladeFrom", -1400, 0), ""),
        ("Axis", vector(mat, "BladeAxis", (0, 0, 1, 0), -1200, 150), ""), ("Color", vector(mat, "Color", (0.05, 0.9, 0.7, 1), -1200, 300), ""),
        ("Core", vector(mat, "Core", (0.8, 1, 0.95, 1), -1200, 450), ""), ("T", time, ""), ("Facing", facing(mat, -1700, 600), "")]
        + scalars(mat, [("Speed", 0.6), ("Density", 6.0), ("Energy", 1.0), ("Glint", 0.0), ("GlintWidth", 8.0), ("Intensity", 0.0), ("BladeRadius", 0.0),
                        ("BladeLength", 100.0), ("MaskFrom", 0.0), ("MaskTo", 1.0), ("Sweep", 0.0)], -1200, 650), F3, -500, 0)
    link(em, "", MP.MP_EMISSIVE_COLOR, "M_AaaAura")
    grow(mat, "return Out * Width;", [("Width", width, "")], "Aura : décollement")
    finish(mat)


def fade():
    """Copie du maître des personnages : mêmes paramètres, plus Veil (0 opaque, 1 invisible)."""
    path = ROOT + "/M_AaaFade"
    if not eal.does_asset_exist(CHARACTER):
        raise RuntimeError("M_BS_Personnage absent : lancer setup_materials.py d'abord")
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = eal.duplicate_asset(CHARACTER, path)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.5)
    mask = custom(mat, "Voile en trame", FADE_MASK, scalars(mat, [("Veil", 0.0)], 0, 2000), F1, 300, 2000)
    link(mask, "", MP.MP_OPACITY_MASK, "M_AaaFade")
    on_characters(mat)
    finish(mat)


def scar():
    mat = fresh_material("M_AaaScar")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    ins = [("P", pixel_position(mat, -1200, -250), ""), ("From", camera_relative(mat, "ScarFrom", -1400, 0), ""),
           ("Axis", vector(mat, "ScarAxis", (1, 0, 0, 0), -1200, 150), ""), ("Up", vector(mat, "ScarUp", (0, 0, 1, 0), -1200, 300), "")]
    ins += scalars(mat, [("Long", 3.0), ("CutW", 0.08), ("Reach", 1.05), ("Seed", 0.0), ("Soot", 0.4)], -1200, 600)
    base = custom(mat, "Entaille : pierre", SCAR_COLOR, ins + [("Fresh", vector(mat, "Fresh", (0.11, 0.11, 0.11, 0), -1200, 1100), ""),
                                                              ("Deep", vector(mat, "Deep", (0.008, 0.008, 0.009, 0), -1200, 1250), "")], F3, -500, 0)
    cover = custom(mat, "Entaille : opacité", SCAR_COVER, ins + scalars(mat, [("Fade", 0.75)], -1200, 1400), F1, -500, 300)
    rough = expr(mat, unreal.MaterialExpressionConstant, -500, 500)
    rough.set_editor_property("r", 0.95)
    link(base, "", MP.MP_BASE_COLOR, "M_AaaScar > couleur")
    link(cover, "", MP.MP_OPACITY, "M_AaaScar > opacité")
    link(rough, "", MP.MP_ROUGHNESS, "M_AaaScar > rugosité")
    finish(mat)


def main():
    for folder in (ROOT, SHEETS):
        if not eal.does_directory_exist(folder):
            eal.make_directory(folder)
    for step in (import_sheets, flip_add, flip_fire, flip_mix, beam, air, punch, hit_rim, aura, hero_outline, team_outline, scar, fade):
        try:
            step()
        except Exception as exc:  # noqa: BLE001 — le rapport garde l'erreur, les autres se font quand même
            report["errors"].append("{} : {!r}".format(step.__name__, exc))
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    for error in report["errors"]:
        unreal.log_error("Matériau AAA : " + error)
    unreal.log("Best Slayer : matériaux des effets AAA -> " + REPORT)


main()
