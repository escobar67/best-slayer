"""Matériaux des modèles du jeu (Python de l'éditeur Unreal), à lancer après import_models.py.

  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/setup_materials.py" -unattended -stdout -AllowCommandletRendering
(-AllowCommandletRendering est obligatoire en 5.9 : sans renderer, recompile_material lève une erreur.)

1. Crée (ou refait) le matériau maître /Game/BestSlayer/Materials/M_BS_Personnage (et sa variante double face) :
   PBR glTF (couleur, rugosité = vert / métal = bleu, normales, émission) + les réglages de rendu du jeu Godot
   (painted_look.gd) : Saturation, Tint, Brightness, RoughnessScale, MetallicScale, Glow (× GltfEmissiveStrength), Rim / RimColor.
2. Pour chaque matériau importé d'un modèle (models.json), crée MI_<modèle>_<slot> (enfant du maître), y recopie
   textures et facteurs du matériau glTF importé, puis les réglages « look » lus dans les JSON du jeu
   (une seule source : assets/data/ ; relancer ce script après un changement de look), et le pose sur le maillage.
   Les images et facteurs viennent d'abord du GLB (SourceArt/, glb_materials.py) : une instance importée qui ne se
   recharge pas ne laisse plus un personnage gris argile. Un emplacement sans texture de couleur est une ERREUR du rapport.
Rapport : BestSlayer/Saved/materiaux-modeles.json.
"""
import hashlib
import json
import os
import sys
import types

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
if TOOLS not in sys.path:
    sys.path.insert(0, TOOLS)
import glb_materials  # noqa: E402 — module voisin
import material_look  # noqa: E402 — module voisin (règles PBR de painted_look.gd, testées sans Unreal)
import matiere_noeuds  # noqa: E402 — module voisin (matière de près, V5 et V12)
import matiere_regles  # noqa: E402 — module voisin (Data/matieres.json, une matière par corps)

PROJECT = os.path.normpath(os.path.join(TOOLS, "..", "BestSlayer"))
DATA = os.path.normpath(os.path.join(TOOLS, "..", "..", "assets", "data"))
REPORT = os.path.join(PROJECT, "Saved", "materiaux-modeles.json")
MAT_DIR = "/Game/BestSlayer/Materials"
MASTER = "M_BS_Personnage"
MASTER_TWO_SIDED = "M_BS_Personnage_DoubleFace"
# Modèle découpé en pièces (models.json > split_parts) : le même, avec chute (BuildOffset, cm) et rougeoiement de soudure
# (BuildHeat × BuildHeatColor) réglés par le jeu, un matériau dynamique par pièce (BSRecyclerShow.cpp).
MASTER_PLAIN = "M_BS_Personnage_Ordinaire"   # ennemis ordinaires : matière de près allégée (matieres.json > niveau « simple »)
MASTER_PLAIN_TWO_SIDED = "M_BS_Personnage_Ordinaire_DoubleFace"
MASTER_BUILD = "M_BS_Personnage_Pieces"
# Corps qui se défait (enemy_dissolve.gdshader) : double face, découpé par un bruit de la tête aux pieds, liseré ardent et
# matière brûlée. Porté seulement pendant la dissolution, réglé par BSDissolveSkin.cpp.
MASTER_DISSOLVE = "M_BS_Personnage_Dissolution"
MEL = unreal.MaterialEditingLibrary
WHITE = "/Engine/EngineResources/WhiteSquareTexture"
BLACK = "/Engine/EngineResources/Black"
FLAT_NORMAL = "/Engine/EngineMaterials/DefaultNormal"
# Blanc par défaut de la carte rugosité/métal : linéaire et en TC_MASKS comme les cartes importées (import_models.py
# les passe en TC_MASKS). WhiteSquareTexture est sRGB : avec lui le maître ne compile pas (« Default Material »).
WHITE_MASKS = MAT_DIR + "/T_BS_BlancMasques"
# Noir linéaire : masque et planches par défaut de la matière de près (noir = aucun détail, le corps garde son rendu)
BLACK_LINEAR = MAT_DIR + "/T_BS_NoirLineaire"
NEAR_DIR = MAT_DIR + "/Matiere"   # planches et masques importés de unreal/tools/matieres/


# --- Matériau maître ---------------------------------------------------------------------------------------------

def _expr(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def _tex(mat, name, default, sampler, x, y):
    return _expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y,
                 parameter_name=name, texture=unreal.load_asset(default), sampler_type=sampler)


def _per_body(mat, name, slot, x, y):
    """Nombre propre à un corps (SetCustomPrimitiveDataFloat, posé par UBSEnemyCrowd), 0 tant que le jeu n'en pose pas."""
    return _expr(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=0.0,
                 use_custom_primitive_data=True, primitive_data_index=slot)


def _scalar(mat, name, value, x, y):
    return _expr(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def _vector(mat, name, color, x, y):
    return _expr(mat, unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=color)


def _mul(mat, a, b, x, y, a_out="", b_out=""):
    m = _expr(mat, unreal.MaterialExpressionMultiply, x, y)
    MEL.connect_material_expressions(a, a_out, m, "A")
    MEL.connect_material_expressions(b, b_out, m, "B")
    return m


def white_masks():
    """Copie de WhiteSquareTexture en linéaire / TC_MASKS (créée une fois)."""
    if not unreal.EditorAssetLibrary.does_asset_exist(WHITE_MASKS):
        tex = unreal.EditorAssetLibrary.duplicate_asset(WHITE, WHITE_MASKS)
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        unreal.EditorAssetLibrary.save_loaded_asset(tex)
    return WHITE_MASKS


def black_linear():
    """Copie du noir du moteur en linéaire (créée une fois)."""
    if not unreal.EditorAssetLibrary.does_asset_exist(BLACK_LINEAR):
        tex = unreal.EditorAssetLibrary.duplicate_asset(BLACK, BLACK_LINEAR)
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        unreal.EditorAssetLibrary.save_loaded_asset(tex)
    return BLACK_LINEAR


def _rest(kind, mat, x, y):
    """Position ou normale d'avant l'animation. Unreal ne la donne qu'au vertex shader : un VertexInterpolator la porte
    jusqu'aux pixels (branchée directement sur la couleur, elle empêche le maître de compiler)."""
    source = _expr(mat, getattr(unreal, "MaterialExpression" + kind), x, y)
    carried = _expr(mat, unreal.MaterialExpressionVertexInterpolator, x + 200, y)
    MEL.connect_material_expressions(source, "", carried, "")
    return carried


# Un nœud Custom ne peut pas déclarer de fonction, seulement une struct. Même règle que FBSDissolveLook::Threshold.
DISSOLVE_MASK = r"""
struct FBodyNoise
{
    float Hash(float3 p)
    {
        p = frac(p * 0.3183099 + 0.1);
        p *= 17.0;
        return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
    }
    float Value(float3 p)
    {
        float3 i = floor(p);
        float3 f = p - i;
        float3 u = f * f * (3.0 - 2.0 * f);
        float low = lerp(lerp(Hash(i), Hash(i + float3(1, 0, 0)), u.x), lerp(Hash(i + float3(0, 1, 0)), Hash(i + float3(1, 1, 0)), u.x), u.y);
        float high = lerp(lerp(Hash(i + float3(0, 0, 1)), Hash(i + float3(1, 0, 1)), u.x), lerp(Hash(i + float3(0, 1, 1)), Hash(i + float3(1, 1, 1)), u.x), u.y);
        return lerp(low, high, u.z);
    }
};
FBodyNoise N;
float3 rel = (Pos - Origin) / 100.0;
float3 p = rel * Noise + float3(Seed, Seed * 0.37, -Seed * 0.61);
float n = saturate((0.65 * N.Value(p) + 0.35 * N.Value(p * 2.3 + 7.1) - 0.22) / 0.56);
float h = saturate(dot(rel, Up) / max(Height, 0.05));
float v = lerp(n, 1.0 - h, HeightBias);
float cut = lerp(-(EdgeWidth + CharWidth), 1.0, Progress);
float edge = 1.0 - smoothstep(cut, cut + max(EdgeWidth, 0.0001), v);
float charred = 1.0 - smoothstep(cut + EdgeWidth, cut + EdgeWidth + max(CharWidth, 0.0001), v);
float on = step(0.0001, Progress);
// Un corps qui cache le boss s'efface en trame fine (VEIL), que l'anticrénelage temporel fond
float grain = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy + 5.588238 * View.StateFrameIndexMod8, float2(0.06711056, 0.00583715))));
return float4(Progress >= 1.0 || grain < Veil ? 0.0 : step(cut, v), edge * on, charred * on, 1.0);
"""
# Le corps ne s'ouvre que là où il couvre le boss, bord fondu : ailes, tête et pieds restent pleins à côté (FBSCrowdWindow::OpenAt).
# Pos : position relative à la caméra ; X, Y, W, H : place du boss à l'écran, en tangentes du champ.
VEIL = r"""
float3 q = float3(dot(Pos, View.ViewRight), dot(Pos, View.ViewUp), dot(Pos, View.ViewForward));
float2 s = (q.xy / max(q.z, 1.0) - float2(X, Y)) / max(float2(W, H), 0.0001);
return Veil * (1.0 - smoothstep(1.0, 1.0 + %(fondu).4f, sqrt(length(s * s))));
"""
# Saturation de painted_look.gd > adjust_albedo (Image.adjust_bcs) : sur les valeurs sRGB de la texture, vers la moyenne
# des trois canaux. Le nœud Desaturation d'Unreal travaille en linéaire vers la luminance : ennemis plus gris que dans
# Godot à réglage égal (contrôle AAA R17).
GODOT_SATURATION = r"""
float3 c = saturate(C);
float3 s = lerp(c * 12.92, 1.055 * pow(c, 1.0 / 2.4) - 0.055, step(0.0031308, c));
float m = (s.r + s.g + s.b) / 3.0;
s = saturate(lerp(float3(m, m, m), s, Sat));
return lerp(s / 12.92, pow((s + 0.055) / 1.055, 2.4), step(0.04045, s));
"""
# Un tissu rouge garde son rouge quand la désaturation des ennemis grise le reste : le Faucheur à 0,38 devenait rose et chrome.
# Sat : couleur désaturée ; Raw : texture d'origine ; Amount : enemies.json > look > rouge_franc (0 = aucun effet), ou rouge_eteint en
# négatif : ce tissu passe au brun, pour que le rouge reste celui du danger et du Faucheur.
ROUGE_FRANC = r"""
float red = saturate((Raw.r / (max(Raw.g, Raw.b) + 0.002) - 1.35) * 1.6);
return lerp(Sat, Raw.r * (Amount < 0.0 ? float3(0.34, 0.2, 0.11) : float3(0.8, 0.02, 0.014)), red * abs(Amount));
"""
# Une matière très claire garde du relief sous les lampes : au-delà de 0,28 de clarté elle est retenue, le reste ne bouge pas.
# Knee : presentation.json > readability > heroes > pale_knee (0 = aucun effet).
PALE_KNEE = "return Base * saturate(1.0 + Knee * (0.28 - Base.g));"
# Rang de lumière d'un corps dans la foule (FBSCrowdRank ; contour_personnages.json > rangs > image). Rank > 0 : recul ;
# Rank < 0 : il prépare un coup (-1), ou c'est un Élite. Les héros n'en reçoivent pas ; un boss s'éclaire par son réglage Brightness.
# clair_menage, fond_clair : une matière déjà claire monte moins, et recule davantage ; ni crème devant, ni phare au fond.
# Rest : enemies.json > look > repos, clarté propre à un type tant qu'il attend (les grandes ailes du Volant).
# Lift : clarté donnée à toute la foule quand les rangs s'écartent, pour que le fond recule sans que le premier rang s'éteigne.
RANG = r"""
float back = saturate(Rank);
float lum = dot(Base, float3(0.2126, 0.7152, 0.0722));
float up = (1.0 + saturate(-Rank) * (%(attaque_gain).4f - 1.0)) * (1.0 + Lift * (%(foule_gain).4f - 1.0));
up = 1.0 + (up - 1.0) / (1.0 + lum * %(clair_menage).4f);
float down = (1.0 + back * (%(fond_gain).4f - 1.0)) / (1.0 + back * lum * %(fond_clair).4f) * lerp(1.0, Rest, saturate(3.0 * Rank));
return lerp(Base, lum.xxx, back * %(fond_gris).4f) * (up * down);
"""
RANG_MATTE = "return lerp(Rough, 1.0, saturate(Rank) * %(fond_mat).4f + saturate(-Rank) * %(attaque_mat).4f);"
# Dans une foule, un corps de devant garde un bord de sa propre teinte ; celui du fond le perd : l'un se découpe sur l'autre.
RANG_RIM = "return Rim * (1.0 + saturate(Rank) * (%(fond_lisere).4f - 1.0) + saturate(-Rank) * (%(attaque_lisere).4f - 1.0)) * (1.0 + Lift * (%(foule_lisere).4f - 1.0));"
# Les lueurs du type montent avec le corps qui attaque ; dès qu'il attend dans la foule elles baissent : une lueur vive veut dire « il frappe »
RANG_GLOW = "return Glow * (1.0 + saturate(3.0 * Rank) * (%(fond_lueur).4f - 1.0) + saturate(-Rank) * (%(attaque_lueur).4f - 1.0));"
# Celui qui attaque devant un boss laisse voir à travers lui, mais pas son annonce : ce que la trame enlève à son liseré et à ses
# lueurs, les pixels gardés le rendent
RANG_KEEP = "return Light / (1.0 - min(Veil, 0.8) * saturate(-Rank));"
RIM_FROM_ALBEDO = r"""
float3 b = max(Base, 0.0);
float peak = max(max(b.r, b.g), max(b.b, 0.0001));
// Texel presque noir : teinte peu fiable (bruit des coutures), on revient au liseré neutre
return Rim * lerp(float3(1.0, 1.0, 1.0), b / peak, saturate(Amount) * saturate(peak * 20.0));
"""
DISSOLVE_COLOR = "return lerp(Base, Char, saturate(State.z * Strength)) * (Side < 0.0 ? Inside : 1.0);"
DISSOLVE_GLOW = "return Emission * (1.0 - State.z) + lerp(Edge, Hot, State.y * State.y) * (Energy * State.y);"


def _custom(mat, title, code, inputs, output_type, x, y):
    """Nœud HLSL ; inputs = [(nom, expression)]. Une entrée non branchée est une erreur."""
    e = _expr(mat, unreal.MaterialExpressionCustom, x, y, description=title, code=code, output_type=output_type)
    pins = []
    for pin, _ in inputs:
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", pin)
        pins.append(entry)
    e.set_editor_property("inputs", pins)
    for pin, source in inputs:
        if not MEL.connect_material_expressions(source, "", e, pin):
            raise RuntimeError("{} : entrée {} non branchée".format(title, pin))
    return e


def _veil(mat):
    """Part effacée de chaque point d'un corps devant un boss, et la position relative à la caméra qui a servi."""
    with open(os.path.join(PROJECT, "Data", "contour_personnages.json"), encoding="utf-8") as f:
        code = VEIL % json.load(f)["rangs"]["voile"]
    pos = _expr(mat, unreal.MaterialExpressionWorldPosition, 0, 1900,
                world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    pins = [("Veil", _per_body(mat, "CrowdVeil", 1, 0, 3150))] + [(pin, _per_body(mat, "CrowdWindow" + pin, 3 + i, 0, 3250 + 100 * i)) for i, pin in enumerate("XYWH")]
    return _custom(mat, "Fenetre sur le boss", code, [("Pos", pos)] + pins, unreal.CustomMaterialOutputType.CMOT_FLOAT1, 250, 3150), pos


def _dissolve(mat, base, emission, veil, pos):
    """Branche couleur, émission et découpe de la dissolution sur base et emission."""
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.5)
    # Les deux positions en espace relatif à la caméra : un nœud Custom ne reçoit pas les grandes coordonnées du monde
    origin = _expr(mat, unreal.MaterialExpressionTransformPosition, 200, 2050,
                   transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                   transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_TRANSLATED_WORLD)
    MEL.connect_material_expressions(_vector(mat, "DissolveOrigin", unreal.LinearColor(0, 0, 0, 0), 0, 2050), "", origin, "")
    dials = [("Noise", 1.6), ("Seed", 0.0), ("Height", 2.0), ("HeightBias", 0.75), ("EdgeWidth", 0.015), ("CharWidth", 0.14), ("Progress", 0.0)]
    inputs = [("Pos", pos), ("Origin", origin), ("Up", _vector(mat, "DissolveUp", unreal.LinearColor(0, 0, 1, 0), 0, 2250))]
    inputs += [(pin, _scalar(mat, "Dissolve" + pin, value, 0, 2450 + 100 * i)) for i, (pin, value) in enumerate(dials)]
    inputs.append(("Veil", veil))
    state = _custom(mat, "Dissolution", DISSOLVE_MASK, inputs, unreal.CustomMaterialOutputType.CMOT_FLOAT4, 500, 1900)
    float3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
    color = _custom(mat, "Matiere brulee", DISSOLVE_COLOR, [
        ("Base", base), ("State", state), ("Char", _vector(mat, "DissolveChar", unreal.LinearColor(0.01, 0.008, 0.007, 1), 500, 2300)),
        ("Strength", _scalar(mat, "DissolveCharStrength", 0.7, 500, 2500)), ("Inside", _scalar(mat, "DissolveInside", 0.3, 500, 2600)),
        ("Side", _expr(mat, unreal.MaterialExpressionTwoSidedSign, 500, 2700))], float3, 800, -300)
    glow = _custom(mat, "Lisere ardent", DISSOLVE_GLOW, [
        ("Emission", emission), ("State", state), ("Edge", _vector(mat, "DissolveEdge", unreal.LinearColor(1, 0.8, 0.5, 1), 500, 2800)),
        ("Hot", _vector(mat, "DissolveHot", unreal.LinearColor(1, 0.95, 0.8, 1), 500, 3000)),
        ("Energy", _scalar(mat, "DissolveEnergy", 1.0, 500, 3200))], float3, 800, 1300)
    mask = _expr(mat, unreal.MaterialExpressionComponentMask, 800, 1900, r=True, g=False, b=False, a=False)
    MEL.connect_material_expressions(state, "", mask, "")
    MEL.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(mask, "", unreal.MaterialProperty.MP_OPACITY_MASK)


def _rank(mat, base, rough):
    """Couleur et rugosité selon le rang du corps dans la foule ; rend aussi le rang et le code des lueurs et du liseré."""
    with open(os.path.join(PROJECT, "Data", "contour_personnages.json"), encoding="utf-8") as f:
        look = json.load(f)["rangs"]["image"]
    rank = _per_body(mat, "CrowdRank", 0, -200, -700)
    lift = _per_body(mat, "CrowdLift", 2, -200, -800)
    color = _custom(mat, "Rang de lumiere", RANG % look, [("Base", base), ("Rank", rank), ("Lift", lift), ("Rest", _scalar(mat, "Rest", 1.0, -200, -900))], unreal.CustomMaterialOutputType.CMOT_FLOAT3, 0, -500)
    matte = _custom(mat, "Matite du fond", RANG_MATTE % look, [("Rough", rough), ("Rank", rank)], unreal.CustomMaterialOutputType.CMOT_FLOAT1, 0, 100)
    return color, matte, rank, lift, RANG_GLOW % look, RANG_RIM % look


def _quality(mat, by_level, x, y):
    """Valeur choisie par r.MaterialQualityLevel (réglage Qualité du jeu) ; un niveau absent de by_level prend « Default »."""
    e = _expr(mat, unreal.MaterialExpressionQualitySwitch, x, y)
    for level, source in by_level.items():
        if not MEL.connect_material_expressions(source, "", e, level):
            raise RuntimeError("matière de près : niveau de qualité {} non branché".format(level))
    return e


def _near_tools():
    """Aides prêtées à matiere_noeuds.brancher."""
    linear = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    return types.SimpleNamespace(
        unreal=unreal, mel=MEL, expr=_expr, scalar=_scalar, vector=_vector, mul=_mul, custom=_custom, repos=_rest,
        qualite=_quality,
        objet_masque=lambda mat, name, x, y: _tex(mat, name, black_linear(), linear, x, y),
        objet_texture=lambda mat, name, x, y: _expr(mat, unreal.MaterialExpressionTextureObjectParameter, x, y, parameter_name=name,
                                                    texture=unreal.load_asset(black_linear()), sampler_type=linear))


def build_master(name, two_sided, pieces=False, dissolve=False, near=True, plain=False):
    """near : ajoute la matière de près (matiere_noeuds.py), éteinte tant que l'instance n'a pas de masque.
    plain : le calcul allégé des ennemis ordinaires."""
    path = "{}/{}".format(MAT_DIR, name)
    # Refait sur place : supprimer le maître laisserait sans parent les instances des modèles déjà posées.
    mat = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if mat:
        MEL.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("two_sided", two_sided)

    color = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    masks = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    normal = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL

    # Couleur : texture désaturée comme Godot (Saturation 1 = telle quelle) × facteur glTF × teinte × luminosité.
    base = _tex(mat, "BaseColor", WHITE, color, -1400, -400)
    rgb = _expr(mat, unreal.MaterialExpressionComponentMask, -1250, -400, r=True, g=True, b=True, a=False)
    MEL.connect_material_expressions(base, "", rgb, "")
    saturation = _scalar(mat, "Saturation", 1.0, -1250, -100)
    painted = _custom(mat, "Saturation Godot", GODOT_SATURATION, [("C", rgb), ("Sat", saturation)],
                      unreal.CustomMaterialOutputType.CMOT_FLOAT3, -1100, -400)
    crowd = plain or dissolve   # ce que portent les ennemis : héros et boss ne paient ni le rouge franc ni le rang
    if crowd:
        painted = _custom(mat, "Rouge franc", ROUGE_FRANC, [("Sat", painted), ("Raw", rgb), ("Amount", _scalar(mat, "RedKeep", 0.0, -1250, 0))],
                          unreal.CustomMaterialOutputType.CMOT_FLOAT3, -950, -400)
    factor = _vector(mat, "BaseColorFactor", unreal.LinearColor(1, 1, 1, 1), -1100, -150)
    desat = _mul(mat, painted, factor, -800, -300, "", "")
    tint = _vector(mat, "Tint", unreal.LinearColor(1, 1, 1, 1), -800, -100)
    tinted = _mul(mat, desat, tint, -600, -300)
    brightness = _scalar(mat, "Brightness", 1.0, -600, -100)
    # Usure d'une matière peinte (painted_look.gd > apply_wear) : bruit 3D fixé au modèle (position avant skinning, il ne
    # glisse pas pendant l'animation), salissure = couleur × [1 − Grime, 1], rugosité × [WearRoughnessMin, 1].
    # WearScale : répétitions par cm (grime_scale / 100). Grime 0 et WearRoughnessMin 1 = aucune usure.
    wear_pos = _mul(mat, _rest("PreSkinnedPosition", mat, -1100, 950),
                    _scalar(mat, "WearScale", 0.015, -900, 1050), -700, 950)
    noise = _expr(mat, unreal.MaterialExpressionNoise, -500, 950, output_min=0.0, output_max=1.0, levels=4, scale=1.0)
    MEL.connect_material_expressions(wear_pos, "", noise, "Position")
    grime = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -300, 950)
    grime_amount = _scalar(mat, "Grime", 0.0, -700, 1100)
    grime_low = _expr(mat, unreal.MaterialExpressionOneMinus, -500, 1100)
    MEL.connect_material_expressions(grime_amount, "", grime_low, "")
    MEL.connect_material_expressions(grime_low, "", grime, "A")
    MEL.connect_material_expressions(_expr(mat, unreal.MaterialExpressionConstant, -500, 1150, r=1.0), "", grime, "B")
    MEL.connect_material_expressions(noise, "", grime, "Alpha")
    final_color = _mul(mat, _mul(mat, tinted, brightness, -400, -300), grime, -250, -300)
    if not (plain or dissolve or pieces):   # les héros seuls : la foule a ses propres réglages de clarté (RANG)
        final_color = _custom(mat, "Clair retenu", PALE_KNEE, [("Base", final_color), ("Knee", _scalar(mat, "PaleKnee", 0.0, -400, -450))],
                              unreal.CustomMaterialOutputType.CMOT_FLOAT3, -150, -400)

    # Rugosité (vert) et métal (bleu) de la carte glTF, × facteurs glTF × échelles du look.
    rm = _tex(mat, "MetallicRoughness", white_masks(), masks, -1400, 150)
    rough_f = _scalar(mat, "RoughnessFactor", 1.0, -1100, 350)
    rough_s = _scalar(mat, "RoughnessScale", 1.0, -1100, 450)
    rough = _mul(mat, _mul(mat, rm, rough_f, -900, 150, "G", ""), rough_s, -700, 150)
    wear_rough = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -700, 250)
    MEL.connect_material_expressions(_scalar(mat, "WearRoughnessMin", 1.0, -900, 250), "", wear_rough, "A")
    MEL.connect_material_expressions(_expr(mat, unreal.MaterialExpressionConstant, -900, 300, r=1.0), "", wear_rough, "B")
    MEL.connect_material_expressions(noise, "", wear_rough, "Alpha")
    rough = _mul(mat, rough, wear_rough, -650, 150)
    # Plancher de rugosité remappé : lerp(RoughnessMin, 1, r) garde les variations de la carte au lieu d'aplatir tout ce
    # qui est sous le plancher (0 = aucun effet), puis bornée à [0, 1]
    rough_min = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -600, 250)
    MEL.connect_material_expressions(_scalar(mat, "RoughnessMin", 0.0, -800, 300), "", rough_min, "A")
    rough_min.set_editor_property("const_b", 1.0)
    MEL.connect_material_expressions(rough, "", rough_min, "Alpha")
    # Rugosité propre à la variante d'un ennemi (enemy_variety.gd > look > roughness_add, posée en jeu par
    # UBSModelPresenter::ApplyLook) : ajoutée avant la borne, 0 = aucun effet
    rough_add = _expr(mat, unreal.MaterialExpressionAdd, -550, 200)
    MEL.connect_material_expressions(rough_min, "", rough_add, "A")
    MEL.connect_material_expressions(_scalar(mat, "RoughnessAdd", 0.0, -700, 200), "", rough_add, "B")
    clamp_r = _expr(mat, unreal.MaterialExpressionClamp, -500, 150)
    MEL.connect_material_expressions(rough_add, "", clamp_r, "")
    metal_f = _scalar(mat, "MetallicFactor", 1.0, -1100, 600)
    metal_s = _scalar(mat, "MetallicScale", 1.0, -1100, 700)
    metal = _mul(mat, _mul(mat, rm, metal_f, -900, 600, "B", ""), metal_s, -700, 600)
    # Plancher de métal : métal uniforme d'une matière peinte (Tank 0,2) sous une carte de relief dont le bleu est nul
    metal_min = _expr(mat, unreal.MaterialExpressionMax, -500, 600)
    MEL.connect_material_expressions(metal, "", metal_min, "A")
    MEL.connect_material_expressions(_scalar(mat, "MetallicMin", 0.0, -700, 750), "", metal_min, "B")
    # Reflet des matières non métalliques (metallic_specular de Godot : 0,3 rendu peint, 0,5 cartes cuites)
    MEL.connect_material_property(_scalar(mat, "Specular", 0.5, -500, 800), "", unreal.MaterialProperty.MP_SPECULAR)

    nrm = _tex(mat, "Normal", FLAT_NORMAL, normal, -1400, 850)
    rough_out, metal_out, normal_out = clamp_r, metal_min, nrm
    if near:
        final_color, rough_out, metal_out, normal_out = matiere_noeuds.brancher(_near_tools(), mat, final_color, clamp_r, metal_min, nrm, complet=not plain)
    if crowd:
        final_color, rough_out, rank, lift, glow_code, rim_code = _rank(mat, final_color, rough_out)
    for source, target in ((final_color, unreal.MaterialProperty.MP_BASE_COLOR), (rough_out, unreal.MaterialProperty.MP_ROUGHNESS),
                           (metal_out, unreal.MaterialProperty.MP_METALLIC), (normal_out, unreal.MaterialProperty.MP_NORMAL)):
        MEL.connect_material_property(source, "", target)

    # Émission glTF × force, + liseré (Fresnel) : le « rim » du rendu Godot, pour détacher la silhouette du décor.
    emi = _tex(mat, "Emissive", BLACK, color, -1400, 1150)
    emi_f = _vector(mat, "EmissiveFactor", unreal.LinearColor(1, 1, 1, 1), -1400, 1400)
    emi_s = _mul(mat, _scalar(mat, "GltfEmissiveStrength", 1.0, -1300, 1400), _scalar(mat, "Glow", 1.0, -1300, 1500), -1100, 1400)
    emission = _mul(mat, _mul(mat, emi, emi_f, -1100, 1150, "RGB", ""), emi_s, -900, 1150)
    if crowd:
        emission = _custom(mat, "Lueurs du fond", glow_code, [("Glow", emission), ("Rank", rank)],
                           unreal.CustomMaterialOutputType.CMOT_FLOAT3, -700, 1150)
    fresnel = _expr(mat, unreal.MaterialExpressionFresnel, -900, 1500, exponent=4.0, base_reflect_fraction=0.0)
    MEL.connect_material_expressions(_scalar(mat, "RimPower", 4.0, -1100, 1600), "", fresnel, "ExponentIn")
    rim = _scalar(mat, "Rim", 0.0, -900, 1650)
    if crowd:
        rim = _custom(mat, "Lisere du rang", rim_code, [("Rim", rim), ("Rank", rank), ("Lift", lift)], unreal.CustomMaterialOutputType.CMOT_FLOAT1, -800, 1650)
    rim_color = _vector(mat, "RimColor", unreal.LinearColor(1, 1, 1, 1), -900, 1750)
    # RimAlbedo (0..1) : liseré teinté par la couleur de la matière (sa teinte, à pleine valeur) au lieu d'un voile froid
    # uniforme : la silhouette se détache sans repeindre Tireur, Tank et Pétard en bleu-gris (contrôle AAA R22).
    rim_tint = _custom(mat, "Lisere teinte", RIM_FROM_ALBEDO, [
        ("Rim", rim_color), ("Base", final_color), ("Amount", _scalar(mat, "RimAlbedo", 0.0, -900, 1850))],
        unreal.CustomMaterialOutputType.CMOT_FLOAT3, -700, 1750)
    rim_light = _mul(mat, _mul(mat, fresnel, rim, -700, 1500), rim_tint, -500, 1500)
    add = _expr(mat, unreal.MaterialExpressionAdd, -300, 1150)
    MEL.connect_material_expressions(emission, "", add, "A")
    MEL.connect_material_expressions(rim_light, "", add, "B")
    if pieces:
        heat = _mul(mat, _vector(mat, "BuildHeatColor", unreal.LinearColor(0, 0, 0, 1), -500, 1900), _scalar(mat, "BuildHeat", 0.0, -500, 2050), -300, 1900)
        hot = _expr(mat, unreal.MaterialExpressionAdd, -100, 1300)
        MEL.connect_material_expressions(add, "", hot, "A")
        MEL.connect_material_expressions(heat, "", hot, "B")
        MEL.connect_material_property(hot, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        offset = _vector(mat, "BuildOffset", unreal.LinearColor(0, 0, 0, 0), -500, 2200)
        MEL.connect_material_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    elif dissolve:
        veil, pos = _veil(mat)
        add = _custom(mat, "Annonce entiere", RANG_KEEP, [("Light", add), ("Veil", veil), ("Rank", rank)],
                      unreal.CustomMaterialOutputType.CMOT_FLOAT3, -100, 1150)
        _dissolve(mat, final_color, add, veil, pos)
    else:
        MEL.connect_material_property(add, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Usage enregistré avec l'asset : en jeu, le moteur ne l'ajoute pas et montrerait le matériau par défaut.
    # Nanite : l'import l'allume sur les accessoires fixes et les pièces de boss, qui portent les mêmes maîtres.
    for usage in ("MATUSAGE_SKELETAL_MESH", "MATUSAGE_NANITE"):
        try:
            MEL.set_material_usage(mat, getattr(unreal.MaterialUsage, usage))
        except Exception as error:  # noqa: BLE001
            unreal.log_warning("Best Slayer : usage {} non posé ({})".format(usage, error))
    MEL.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


def _statistics(mat):
    """Coût relevé par l'éditeur : {instructions, lectures, samplers}, ou None si l'éditeur ne le donne pas."""
    try:
        got = MEL.get_statistics(mat)
        return {"instructions": int(got.num_pixel_shader_instructions), "samplers": int(got.num_samplers),
                "lectures": int(got.num_pixel_texture_samples)}
    except Exception as error:  # noqa: BLE001 — propriété renommée : le rapport le dit
        unreal.log_warning("Best Slayer : coût des maîtres non relevé ({})".format(error))
        return None


def checked_master(report, name, *args, **options):
    """Maître avec la matière de près ; s'il ne compile pas, le même sans elle, et une erreur au rapport : jamais un corps gris.
    Un maître déjà chiffré prouve que l'éditeur donne ce relevé : un zéro après lui est un refus, pas un doute."""
    mat = build_master(name, *args, **options)
    cost = _statistics(mat)
    if cost and cost["instructions"] == 0:
        # Zéro : soit le maître ne compile pas, soit l'éditeur ne donne pas ce relevé. Le même sans la matière de près tranche.
        mat = build_master(name, *args, near=False, **options)
        plain = _statistics(mat)
        if plain and plain["instructions"] > 0:
            report["errors"].append("{} : ne compile pas avec la matière de près, refait sans elle".format(name))
            cost = plain
        elif any(master["cout"] for master in report["masters"]):
            report["errors"].append("{} : ne compile pas, les corps qui le portent sortiraient blancs ; lire l'erreur de shader au journal".format(name))
            cost = None
        else:
            mat = build_master(name, *args, **options)
            cost = None
    if not cost and not any(name + " :" in line for line in report["errors"]):
        report["warnings"].append("{} : compilation non vérifiée, l'éditeur ne donne aucun coût ; ouvrir le matériau et lire sa barre d'erreurs".format(name))
        unreal.log_warning("Best Slayer : " + report["warnings"][-1])
    report["masters"].append({"path": mat.get_path_name(), "cout": cost, "compilation": "vérifiée" if cost else "non vérifiée"})
    return mat


SOURCE_TAG = "BSSource"   # empreinte de l'image posée sur la texture : une image inchangée n'est pas réimportée


def import_near_textures(report):
    """Planches et masques de la matière de près (unreal/tools/matieres/) : {chemin source: texture}, en linéaire (BC7)."""
    data, out, kept = matiere_regles.charger(), {}, 0
    wanted = {matiere_regles.BRUIT: "T_BS_Bruit"}
    for model_id, own in data["modeles"].items():
        wanted[matiere_regles.masque(model_id)] = "T_Masque_" + model_id
        if own.get("pieces"):
            wanted[matiere_regles.pieces(model_id)] = "T_Pieces_" + model_id
        for slot in own["emplacements"].values():
            wanted[matiere_regles.planche(slot["planche"])] = "T_Planche_" + slot["planche"]
    for source, name in sorted(wanted.items()):
        path, texture, mark = "{}/{}".format(NEAR_DIR, name), None, ""
        if os.path.isfile(source):
            with open(source, "rb") as f:
                mark = hashlib.sha1(f.read()).hexdigest()
            if unreal.EditorAssetLibrary.does_asset_exist(path):
                texture = unreal.load_asset(path)
                if isinstance(texture, unreal.Texture2D) and unreal.EditorAssetLibrary.get_metadata_tag(texture, SOURCE_TAG) == mark:
                    out[source], kept = texture, kept + 1
                    continue
            task = unreal.AssetImportTask()
            for prop, value in (("filename", source), ("destination_path", NEAR_DIR), ("destination_name", name),
                                ("automated", True), ("replace_existing", True), ("save", True)):
                task.set_editor_property(prop, value)
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
            texture = unreal.load_asset(path)
        if not isinstance(texture, unreal.Texture2D):
            report["errors"].append("matière de près : {} non importé".format(os.path.basename(source)))
            continue
        texture.set_editor_property("srgb", False)   # des données, pas une couleur
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        unreal.EditorAssetLibrary.set_metadata_tag(texture, SOURCE_TAG, mark)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)
        out[source] = texture
    report["images"] = {"importees": len(out) - kept, "inchangees": kept}
    return out


def set_near(mi, model_id, near_textures, material_name=""):
    """Matière de près du modèle sur son instance ; False s'il n'en a pas (l'instance garde le noir : rendu d'avant)."""
    near = matiere_regles.parametres(model_id, materiau=material_name)
    if not near:
        return False
    images = {"Matiere": near_textures.get(matiere_regles.masque(model_id)), "Bruit": near_textures.get(matiere_regles.BRUIT)}
    if near["pieces"]:
        images["Pieces"] = near_textures.get(matiere_regles.pieces(model_id))
    images.update({"Planche" + slot: near_textures.get(matiere_regles.planche(name)) for slot, name in near["planches"].items()})
    if not all(images.values()):
        return False   # une image manque (déjà au rapport) : tout ou rien, jamais un corps à moitié habillé
    for name, texture in images.items():
        MEL.set_material_instance_texture_parameter_value(mi, name, texture)
    for name, value in near["scalars"].items():
        MEL.set_material_instance_scalar_parameter_value(mi, name, float(value))
    for name, value in near["vectors"].items():
        MEL.set_material_instance_vector_parameter_value(mi, name, unreal.LinearColor(value[0], value[1], value[2], 1.0))
    return True


# --- Réglages « look » lus dans les JSON du jeu ------------------------------------------------------------------

def _load(name):
    with open(os.path.join(DATA, name), encoding="utf-8") as f:
        return json.load(f)


def _tuned(name):
    """Un fichier du jeu, complété par les réglages d'Unreal (Data/reglages)."""
    def lay(base, over):
        for k, v in over.items():
            base[k] = lay(base.get(k) or {}, v) if isinstance(v, dict) else v
        return base
    with open(os.path.join(PROJECT, "Data", "reglages", name), encoding="utf-8") as f:
        return lay(_load(name), json.load(f))


def _enemies():
    """Les ennemis du bestiaire n'existent que dans les réglages d'Unreal."""
    return _tuned("enemies.json")


def _color(hex_str, default=(1, 1, 1), brightness=1.0):
    """Couleur hex sRGB → linéaire. brightness multiplie AVANT la conversion, comme albedo_color × brightness de Godot
    (painted_look.gd > albedo_factor) : 1,2 donne × 1,52 en linéaire (contrôle AAA R27)."""
    if not hex_str:
        hex_str = "#" + "".join("{:02X}".format(int(round(c * 255))) for c in default)
    lin = material_look.tint_linear(hex_str, brightness)
    return unreal.LinearColor(lin[0], lin[1], lin[2], 1)


# Liseré blanc du rendu Godot : rim × (1 − rim_tint) (fantassin.json > look > _doc). Le Fresnel d'Unreal est plus
# fort que le liseré Godot à valeur égale : RIM_TO_UNREAL est le point de départ, à régler à l'œil sur les captures.
RIM_TO_UNREAL = 0.25


def _rim(look):
    return float(look.get("rim", 0.0)) * (1.0 - float(look.get("rim_tint", 0.0))) * RIM_TO_UNREAL


def _hero_look(hero_id):
    look = _load("heroes/{}.json".format(hero_id)).get("look", {})
    return {"saturation": look.get("saturation", 1.0), "tint": look.get("tint"), "brightness": look.get("brightness", 1.0),
            "glow": look.get("glow", 1.0), "rim": _rim(look), "rim_color": None,
            "metallic_scale": look.get("metallic_scale", 1.0), "roughness_scale": look.get("roughness_scale", 1.0),
            "specular": look.get("specular", material_look.PBR_SPECULAR), "materials": look.get("materials", {})}


def _boss_look(boss_id):
    bosses = _tuned("bosses.json")
    cfg = (bosses.get(boss_id) or bosses.get("bosses", {}).get(boss_id, {})).get("model", {})
    # model > materials s'applique matériau par matériau (material_look.surface_scalars, comme painted_look.gd) : la
    # surface « contremaitre_peint » ne vise pas le robot Tripo, qui garde ses cartes (contrôle AAA R19, aspect plastique).
    return {"saturation": cfg.get("saturation", 1.0), "tint": cfg.get("tint"), "brightness": cfg.get("brightness", 1.0),
            "glow": cfg.get("glow", 1.0), "rim": 0.0, "rim_color": None, "own_rim": cfg.get("lisere"),
            "roughness_scale": cfg.get("roughness_scale", 1.0), "specular": cfg.get("specular", material_look.PBR_SPECULAR),
            "materials": cfg.get("materials", {}) or {}}


def warm_glow_for(model_id, mat_name):
    """Vrai si enemies.json > materials vise ce matériau d'un warm_glow (painted_look.gd > material_settings)."""
    block = (_enemies().get("materials", {}) or {}).get(model_id) or {}
    return bool(material_look.material_settings(block, mat_name).get("warm_glow"))


NEUTRAL_LOOK = {"saturation": 1.0, "tint": None, "brightness": 1.0, "glow": 1.0, "rim": 0.0, "rim_color": None, "raw": True}


def look_for(model_id, look_ref=None):
    """Réglages de rendu du modèle dans les JSON du jeu (mêmes règles que painted_look.gd / boss_model.gd /
    enemy_shapes.gd). look_ref = bloc « look » de models.json : file heroes/<id>.json → look du héros ; bosses.json →
    model du boss (premier mot de key) ; « aucun » → accessoire montré tel quel par le jeu (BossZones.prop, armes)."""
    look = _look_from_data(model_id, look_ref or {})
    # Plancher de rugosité propre à Unreal (models.json > look > roughness_min) : carte Tripo trop lisse (Contremaître, R19)
    if (look_ref or {}).get("roughness_min") is not None:
        look["roughness_min"] = float(look_ref["roughness_min"])
    return look


def _look_from_data(model_id, ref):
    source = ref.get("file", "")
    if source == "aucun":
        return dict(NEUTRAL_LOOK)
    if source.startswith("heroes/"):
        look = _hero_look(os.path.splitext(os.path.basename(source))[0])
        with open(os.path.join(PROJECT, "Data", "presentation.json"), encoding="utf-8") as f:
            look["pale_knee"] = json.load(f).get("readability", {}).get("heroes", {}).get("pale_knee", 0.0)
        # Couleur d'albédo imposée par le jeu à un accessoire (ivoire des remparts de Brèche, hero_hit_present.gd)
        if ref.get("albedo"):
            # Le jeu REMPLACE la couleur après PaintedLook (hero_hit_present.gd) : teinte et luminosité du look perdues
            look.update({"albedo": ref["albedo"], "tint": None, "brightness": 1.0})
        return look
    if source == "bosses.json":
        return _boss_look(ref.get("key", model_id).split(".")[0].split(" ")[0])
    if model_id == "fantassin":
        return _hero_look("fantassin")
    if model_id == "contremaitre":
        return _boss_look("contremaitre")
    enemies = _enemies()
    look = {}
    block = enemies.get("look", {})
    if block.get("enabled", False):
        for src in (block.get("default", {}), block.get("types", {}).get(model_id, {})):
            look.update({k: v for k, v in src.items() if not k.startswith("_")})
    return {"saturation": look.get("saturation", 1.0), "tint": look.get("tint"), "brightness": look.get("brightness", 1.0),
            "red_keep": look.get("rouge_franc", 0.0) - look.get("rouge_eteint", 0.0), "rest": look.get("repos", 1.0), "glow": 1.0, "rim": _rim(look), "rim_color": None,
            "materials": (enemies.get("materials", {}) or {}).get(model_id) or {}}


def readable(model_id, look):
    """Liseré propre à Unreal (presentation.json > readability) : la silhouette se détache des arcades noires. Le bloc
    REMPLACE le liseré venu de Godot (blanc, puissance 4) : c'est lui qu'on règle sur les captures Unreal ; sinon un
    bloc plus faible que le liseré du jeu resterait sans effet (contrôle AAA R22). La nature du modèle vient des JSON du jeu."""
    with open(os.path.join(PROJECT, "Data", "presentation.json"), encoding="utf-8") as f:
        cfg = json.load(f).get("readability", {})
    if model_id in _enemies().get("types", {}):
        block = cfg.get("enemies")
    elif model_id in _load("bosses.json"):
        block = cfg.get("bosses")
    elif os.path.exists(os.path.join(DATA, "heroes", model_id + ".json")):
        block = cfg.get("heroes")
    else:
        block = None
    if block:
        block = dict(block, **(look.get("own_rim") or {}))   # reglages/bosses.json > model > lisere : une couleur propre à ce boss
        look.update({"rim": block["rim"], "rim_power": block["power"], "rim_color": block["color"],
                     "rim_albedo": block.get("albedo", 0.0)})
    return look


# --- Instances par modèle ----------------------------------------------------------------------------------------

TEXTURE_KEYS = (("normal", "Normal"), ("emissive", "Emissive"), ("metallic", "MetallicRoughness"), ("rough", "MetallicRoughness"),
                ("basecolor", "BaseColor"), ("base_color", "BaseColor"), ("diffuse", "BaseColor"), ("albedo", "BaseColor"))


def _textures_in(root):
    """Textures importées du modèle : nom d'asset → texture."""
    out = {}
    for path in unreal.EditorAssetLibrary.list_assets(root, recursive=True, include_folder=False):
        short = str(path).rsplit("/", 1)[-1].split(".")[0]
        if "/Textures/" in str(path):
            tex = unreal.load_asset(str(path))
            if isinstance(tex, unreal.Texture2D):
                out[short.lower()] = tex
    return out


def _glb_values(glb, textures):
    """Mêmes clés que _source_values, d'après le GLB."""
    out = {"textures": {}, "scalars": {}, "vectors": {}}
    if glb:
        for target, image in glb["textures"].items():
            if image.lower() in textures:
                out["textures"][target] = textures[image.lower()]
        out["scalars"].update({k: float(v) for k, v in glb["scalars"].items()})
        for k, v in glb["vectors"].items():
            v = list(v) + [1.0] * (4 - len(v))
            out["vectors"][k] = unreal.LinearColor(v[0], v[1], v[2], v[3])
    return out


def _source_values(material):
    """Textures et facteurs du matériau glTF importé (noms de paramètres d'Interchange, reconnus par mot-clé)."""
    out = {"textures": {}, "scalars": {}, "vectors": {}}
    if not isinstance(material, unreal.MaterialInstance):
        return out
    for p in material.get_editor_property("texture_parameter_values") or []:
        key = str(p.parameter_info.name).lower().replace(" ", "")
        for word, target in TEXTURE_KEYS:
            if word in key and p.parameter_value and target not in out["textures"]:
                out["textures"][target] = p.parameter_value
                break
    for p in material.get_editor_property("scalar_parameter_values") or []:
        out["scalars"][str(p.parameter_info.name).lower().replace(" ", "")] = p.parameter_value
    for p in material.get_editor_property("vector_parameter_values") or []:
        out["vectors"][str(p.parameter_info.name).lower().replace(" ", "")] = p.parameter_value
    return out


def _find(values, *words):
    exact = "".join(words) + "factor"
    if exact in values:
        return values[exact]
    for key, value in values.items():
        if all(w in key for w in words):
            return value
    return None


def make_instance(model_id, slot_name, source, master, look, folder, glb, textures, relief=None, game_glb=None, near_textures=None):
    # Valeurs lues AVANT de refaire l'instance : au 2e passage la source est l'instance faite par ce script.
    src = _source_values(source)
    from_glb = _glb_values(glb, textures)
    for kind in ("textures", "scalars", "vectors"):
        src[kind].update(from_glb[kind])
    if glb and not glb["textures"] and any(glb["vectors"].get("emissivefactor", [])[:3]):
        # Lueur unie (accessoires de boss) : glTF ne donne que des facteurs ; sans image, le maître les multiplie par du noir
        for target in ("BaseColor", "Emissive"):
            src["textures"].setdefault(target, unreal.load_asset(WHITE))
    name = "MI_{}_{}".format(model_id, slot_name)[:60]
    path = "{}/{}".format(folder, name)
    mi = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if isinstance(mi, unreal.MaterialInstanceConstant):
        MEL.clear_all_material_instance_parameters(mi)
    else:
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)  # fichier illisible
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.MaterialInstanceConstant,
                                                                    unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, master)
    for target, texture in src["textures"].items():
        MEL.set_material_instance_texture_parameter_value(mi, target, texture)
    base_factor = _find(src["vectors"], "base", "color") or _find(src["vectors"], "diffuse")
    if look.get("albedo"):
        # Valeurs Godot (Color, espace sRGB) → linéaire, comme _color()
        lin = [material_look.srgb_to_linear(c) for c in look["albedo"][:3]]
        base_factor = unreal.LinearColor(lin[0], lin[1], lin[2], 1)
    if base_factor:
        MEL.set_material_instance_vector_parameter_value(mi, "BaseColorFactor", base_factor)
    emissive_factor = _find(src["vectors"], "emissive")
    if emissive_factor:
        MEL.set_material_instance_vector_parameter_value(mi, "EmissiveFactor", emissive_factor)
    strength = src["scalars"].get("gltfemissivestrength") or src["scalars"].get("emissivestrength") or 1.0
    # Rugosité, métal, reflet : règles de painted_look.gd par matériau (cuit / peint), voir material_look.py
    glb_view = glb or {"name": slot_name, "textures": {k: "" for k in src["textures"]},
                       "scalars": {"roughnessfactor": 1.0 if _find(src["scalars"], "roughness") is None else _find(src["scalars"], "roughness"),
                                   "metallicfactor": 1.0 if _find(src["scalars"], "metallic") is None else _find(src["scalars"], "metallic")}}
    pbr = material_look.surface_scalars(look, glb_view, relief, (game_glb or {}).get("scalars"))
    scalars = {
        # Luminosité portée par la teinte (convertie avec elle, comme Godot) : le paramètre Brightness reste à 1
        "Saturation": look.get("saturation", 1.0), "Brightness": 1.0, "RimAlbedo": look.get("rim_albedo", 0.0),
        "GltfEmissiveStrength": float(strength), "Glow": float(look.get("glow", 1.0)), "Rim": look.get("rim", 0.0), "RimPower": look.get("rim_power", 4.0),
    }
    if look.get("pale_knee"):
        scalars["PaleKnee"] = look["pale_knee"]
    if look.get("red_keep"):
        scalars["RedKeep"] = look["red_keep"]
    if look.get("rest", 1.0) != 1.0:
        scalars["Rest"] = look["rest"]
    scalars.update({k: v for k, v in pbr.items() if k != "baked"})
    for k, v in scalars.items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))
    MEL.set_material_instance_vector_parameter_value(mi, "Tint", _color(look.get("tint"), brightness=look.get("brightness", 1.0)))
    if look.get("rim_color"):
        MEL.set_material_instance_vector_parameter_value(mi, "RimColor", _color(look.get("rim_color")))
    near = set_near(mi, model_id, near_textures or {}, glb["name"] if glb else slot_name)
    MEL.update_material_instance(mi)
    unreal.EditorAssetLibrary.save_loaded_asset(mi)
    return mi, {"matiere_de_pres": near, "textures": sorted(src["textures"].keys()), "scalars": scalars, "tint": look.get("tint"),
                "brightness": look.get("brightness", 1.0)}


def main():
    report = {"masters": [], "models": [], "warnings": [], "errors": []}
    # Les allégés d'abord : leur coût dit si l'éditeur donne ce relevé, donc comment lire un zéro des suivants
    plain_masters = {False: checked_master(report, MASTER_PLAIN, False, plain=True), True: checked_master(report, MASTER_PLAIN_TWO_SIDED, True, plain=True)}
    masters = {False: checked_master(report, MASTER, False), True: checked_master(report, MASTER_TWO_SIDED, True)}
    plain_models = {k for k, v in matiere_regles.charger()["modeles"].items() if v.get("niveau") == "simple"}
    pieces_master = checked_master(report, MASTER_BUILD, True, pieces=True)
    config = json.load(open(os.path.join(TOOLS, "models.json"), encoding="utf-8"))
    near_textures = import_near_textures(report)
    try:
        checked_master(report, MASTER_DISSOLVE, True, dissolve=True)
    except Exception as error:  # noqa: BLE001 — sans lui le corps reste entier jusqu'à son retrait ; les modèles passent d'abord
        report["errors"].append("{} : {}".format(MASTER_DISSOLVE, error))
    for model in config["models"]:
        if model.get("shatter_of") or model.get("chain_of"):
            continue  # pièces d'un boss brisé, maillon de sa chaîne : BSBossRemains et BSBossChain leur donnent le matériau du boss
        folder, name = os.path.split(model["path"])
        root = "/Game/BestSlayer/Models/{}/{}".format(folder, name)
        look = readable(model["id"], look_for(model["id"], model.get("look")))
        entry = {"id": model["id"], "look": look, "slots": {}}
        glb_path = os.path.join(PROJECT, "SourceArt", *model["path"].split("/")) + ".glb"
        try:
            glb_mats = glb_materials.read_materials(glb_path)
        except Exception as error:  # noqa: BLE001 — repli sur les instances importées
            glb_mats = []
            entry["glb"] = "illisible : {}".format(error)
        textures = _textures_in(root)
        # GLB du jeu Godot (assets/models/), s'il existe : facteurs d'origine des matériaux, avant le relief d'Unreal
        game_path = os.path.join(DATA, "..", "models", *model["path"].split("/")) + ".glb"
        try:
            game_mats = glb_materials.read_materials(game_path) if os.path.exists(game_path) else []
        except Exception:  # noqa: BLE001 — sans lui, facteurs du GLB préparé
            game_mats = []
        for path in unreal.EditorAssetLibrary.list_assets(root, recursive=True, include_folder=False):
            mesh = unreal.load_asset(str(path))
            # SkeletalMesh (personnages, accessoires de boss) ou pièces StaticMesh (armes des héros, kind « static »)
            if isinstance(mesh, unreal.SkeletalMesh):
                slot_property = "materials"
            elif isinstance(mesh, unreal.StaticMesh) and model.get("kind") == "static":
                slot_property = "static_materials"
            else:
                continue
            slots = list(mesh.get_editor_property(slot_property))
            names = [str(s.get_editor_property("material_slot_name")) for s in slots]
            fresh = []  # liste neuve : modifier la vue sur place ne marque pas le mesh modifié, il n'était pas sauvé
            wanted = []
            for index in range(len(slots)):
                slot = slots[index].copy()
                source = slot.get_editor_property("material_interface")
                slot_name = str(slot.get_editor_property("material_slot_name"))
                glb = glb_materials.material_for_slot(glb_mats, slot_name, names)
                base = source.get_base_material() if source else None
                two_sided = glb["double_sided"] if glb else bool(base and base.get_editor_property("two_sided"))
                mi, info = make_instance(model["id"], slot_name, source, pieces_master if model.get("split_parts") else (plain_masters if model["id"] in plain_models else masters)[two_sided],
                                         look, root + "/Materiaux", glb, textures, model.get("relief"),
                                         glb_materials.material_for_slot(game_mats, slot_name, names) if game_mats else None, near_textures)
                if "BaseColor" not in info["textures"] and not glb_materials.bare_expected(model, glb["name"] if glb else slot_name):
                    report["errors"].append("{} / {} : pas de texture de couleur (gris argile)".format(model["id"], slot_name))
                if warm_glow_for(model["id"], glb["name"] if glb else slot_name) and "Emissive" not in info["textures"]:
                    report["errors"].append("{} / {} : détails chauds (warm_glow) absents : relancer prepare-models.ps1 puis "
                                            "import_models.py (matin.ps1 -Retour)".format(model["id"], slot_name))
                info["double_face"] = two_sided
                slot.set_editor_property("material_interface", mi)
                fresh.append(slot)
                wanted.append(mi.get_path_name())
                entry["slots"][slot_name] = info
            mesh.modify()
            mesh.set_editor_property(slot_property, fresh)
            if slot_property == "static_materials" and hasattr(mesh, "post_edit_change"):
                # Absent en 5.9 pour un StaticMesh : set_editor_property prévient déjà l'éditeur
                mesh.post_edit_change()  # sinon l'éditeur garde l'ancien rendu jusqu'au rechargement
            if not unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False):
                report["errors"].append("{} : {} non sauvegardé".format(model["id"], mesh.get_path_name()))
            posed = [s.get_editor_property("material_interface") for s in mesh.get_editor_property(slot_property)]
            for slot_name, want, got in zip(names, wanted, posed):
                if not got or got.get_path_name() != want:
                    report["errors"].append("{} / {} : l'emplacement pointe sur {} au lieu de {}".format(
                        model["id"], slot_name, got.get_path_name() if got else None, want))
        if not entry["slots"]:
            # Modèle absent ou import en échec : aucun maillage n'a reçu de matériau (contrôle AAA R29)
            report["errors"].append("{} : aucun maillage dans {} (import_models.py en échec ?)".format(model["id"], root))
        report["models"].append(entry)
        unreal.log("Best Slayer : matériaux de {} posés ({} emplacements)".format(model["id"], len(entry["slots"])))
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    for error in report["errors"]:
        unreal.log_error("Best Slayer : " + error)


main()
