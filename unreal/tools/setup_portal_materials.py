# -*- coding: utf-8 -*-
"""Matériaux des portails (lancé dans l'éditeur Unreal, sans fenêtre) :

  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/setup_portal_materials.py"

Crée sous /Game/BestSlayer/Materials/Vfx/ (chemins lus par Private/Vfx/BSPortalPane.cpp) :
  - M_PortailArene : la brèche de la Porte de l'Arène, avec la vraie arène derrière (T_Portail_fonderie).
  - M_PortailSouffle : lueur, nuées et brume devant ses pierres.
  - M_PortailPlaie : portes des vagues et Faille.
Le dessin est portail-preview/portail.hlsl, aussi rendu au cloud par portail-preview/ombre.py : une seule source.
Vérifié sans Unreal par aaa-preview/check_materials.py. Rapport : unreal/BestSlayer/Saved/portal_materials.json.
"""
import json
import os
import re

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = "/Game/BestSlayer/Materials/Vfx"
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
REPORT = os.path.join(PROJECT, "Saved", "portal_materials.json")
NOISE = "T_PortailBruit"
ARENA = "T_Portail_fonderie"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {"materials": [], "errors": []}
F4 = unreal.CustomMaterialOutputType.CMOT_FLOAT4
MP = unreal.MaterialProperty


def library():
    """portail.hlsl rangé dans une struct : un nœud Custom ne peut pas déclarer de fonction. Une fonction membre ne voit pas
    les textures du nœud : elles sont ajoutées aux paramètres de chaque fonction qui les lit, directement ou non."""
    with open(os.path.join(HERE, "portail-preview", "portail.hlsl"), encoding="utf-8") as f:
        source = re.sub(r"//[^\n]*", "", f.read())
    parts = re.split(r"(?m)^(?=float[234]? \w+\()", source)
    bodies = {re.match(r"float[234]? (\w+)\(", p).group(1): p for p in parts if p.strip()}
    for texture in ("Bruit", "Arene"):
        users = {n for n, b in bodies.items() if re.search(r"TEXL?\({},".format(texture), b)}
        grew = True
        while grew:
            more = {n for n, b in bodies.items() if n not in users and any(re.search(r"\b{}\(".format(u), b) for u in users)}
            users |= more
            grew = bool(more)
        for name, body in bodies.items():
            head, rest = body.split("(", 1)
            for user in users:
                rest = re.sub(r"\b{}\(".format(user), "{}({}, {}Sampler, ".format(user, texture, texture), rest)
            if name in users:
                rest = "Texture2D {0}, SamplerState {0}Sampler, {1}".format(texture, rest)
            bodies[name] = head + "(" + rest
    text = re.sub(r"(TEXL?)\((\w+), ", r"\1(\2, \2Sampler, ", "".join(bodies.values()))
    return ("struct FPortail\n{\nfloat Calme, Pixel, Grain;\nfloat2 Vu;\n"
            "float4 TEX(Texture2D t, SamplerState s, float2 uv) { return t.SampleLevel(s, uv, 0.0); }\n"
            "float4 TEXL(Texture2D t, SamplerState s, float2 uv, float n) { return t.SampleLevel(s, uv, n); }\n" + re.sub(r"\n\s*\n+", "\n", text) + "};\nFPortail P;\n"
            # Un tirage par pixel et par image : l'antialiasing temporel en fait la moyenne
            "P.Calme = Calme; P.Pixel = Pixel; P.Vu = float2(Bas, Haut);\n"
            "P.Grain = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy + 5.588 * float(View.StateFrameIndexMod8), float2(0.06711056, 0.00583715))));\n"
            # Point de la vitre (m) et œil, dans le repère du portail : x à droite, y en haut, z vers l'autre côté
            "float2 p = float2((UV.x - 0.5) * Large, UV.y * Long - Dessous) / Taille;\n"
            "float3 rel = Pos * 0.01 / Taille;\n"
            "float3 oeil = float3(p, 0.0) - float3(dot(rel, Cote), rel.z, -dot(rel, Face));\n"
            "oeil.z = min(oeil.z, -0.05);\n")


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
    e.set_editor_property("default_value", unreal.LinearColor(color[0], color[1], color[2], 1.0))
    return e


def join(src, out, dst, pin):
    if not mel.connect_material_expressions(src, out, dst, pin):
        report["errors"].append("entrée {} non branchée".format(pin))


def texture(mat, name, asset, kind, x, y):
    e = expr(mat, unreal.MaterialExpressionTextureObjectParameter, x, y)
    e.set_editor_property("parameter_name", name)
    image = unreal.load_asset("{}/{}".format(ROOT, asset))
    if image:
        e.set_editor_property("texture", image)
    else:
        report["errors"].append("{} absente".format(asset))
    e.set_editor_property("sampler_type", kind)
    return e


def import_texture(folder, source, name, exact):
    task = unreal.AssetImportTask()
    for prop, value in (("filename", os.path.join(PROJECT, "Data", folder, source)), ("destination_path", ROOT), ("destination_name", name),
                        ("automated", True), ("replace_existing", True), ("save", True)):
        task.set_editor_property(prop, value)
    tools.import_asset_tasks([task])
    image = unreal.load_asset("{}/{}".format(ROOT, name))
    if not isinstance(image, unreal.Texture2D):
        report["errors"].append("{} non importée".format(source))
        return
    image.set_editor_property("srgb", False)   # lues telles quelles : portail.hlsl passe lui-même l'arène en lumière
    image.set_editor_property("never_stream", True)
    if exact:
        image.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        # Le bruit se lit au texel près : la moindre compression y met des marches
        image.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    eal.save_loaded_asset(image, only_if_is_dirty=False)


def pane(name, call, extra, arena=False, soft=30.0):
    """Vitre non éclairée : lumière déjà multipliée + fond × (1 − couverture). Posée et réglée par UBSPortalPane."""
    path = "{}/{}".format(ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = tools.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    pos = expr(mat, unreal.MaterialExpressionWorldPosition, -1400, -300)
    pos.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    fade = expr(mat, unreal.MaterialExpressionDepthFade, -1400, -150)
    fade.set_editor_property("fade_distance_default", soft)
    inputs = [("UV", expr(mat, unreal.MaterialExpressionTextureCoordinate, -1400, -450), ""), ("Pos", pos, ""), ("Soft", fade, ""),
              ("Cote", vector(mat, "Cote", (0, 1, 0), -1400, 0), ""), ("Face", vector(mat, "Face", (-1, 0, 0), -1400, 150), ""),
              ("Teinte", vector(mat, "Teinte", (0.2, 0.62, 0.72), -1400, 300), ""),
              ("Bruit", texture(mat, "Bruit", NOISE, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, -1800, 0), "")]
    if arena:
        inputs.append(("Arene", texture(mat, "Arene", ARENA, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, -1800, 200), ""))
    shared = [("Temps", 0.0), ("Large", 6.0), ("Long", 6.0), ("Dessous", 0.0), ("Taille", 1.0), ("Calme", 0.0), ("Pixel", 0.0013), ("Bas", 0.0), ("Haut", 1.0),
              ("Force", 1.0), ("Gain", 1.0)]
    for i, (key, value) in enumerate(shared + extra):
        inputs.append((key, scalar(mat, key, value, -1700, 400 + 80 * i), ""))
    node = expr(mat, unreal.MaterialExpressionCustom, -700, 0)
    node.set_editor_property("description", name)
    node.set_editor_property("code", library() + "float4 o = P.{};\nreturn float4(max(o.rgb, 0.0) * Gain, saturate(o.a)) * Force * Soft;\n".format(call))
    node.set_editor_property("output_type", F4)
    pins = []
    for key, _, _ in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", key)
        pins.append(pin)
    node.set_editor_property("inputs", pins)
    for key, src, out in inputs:
        join(src, out, node, key)
    for channels, prop, y in (("rgb", MP.MP_EMISSIVE_COLOR, -100), ("a", MP.MP_OPACITY, 100)):
        mask = expr(mat, unreal.MaterialExpressionComponentMask, -350, y)
        for c in "rgba":
            mask.set_editor_property(c, c in channels)
        join(node, "", mask, "")
        if not mel.connect_material_property(mask, "", prop):
            report["errors"].append("{} : sortie {} non branchée".format(name, channels))
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat, only_if_is_dirty=False)
    report["materials"].append(mat.get_path_name())


def textures():
    import_texture("matieres_effets", "portail_bruit.png", NOISE, True)
    import_texture("matieres_effets", "portail_fonderie.jpg", ARENA, False)


def arene():
    pane("M_PortailArene", "PorteArene(Bruit, BruitSampler, Arene, AreneSampler, p, float2(DemiX, DemiY), oeil, Temps, Teinte)",
         [("DemiX", 3.5), ("DemiY", 3.0)], arena=True, soft=4.0)


def souffle():
    pane("M_PortailSouffle", "PorteSouffle(Bruit, BruitSampler, p, float2(DemiX, DemiY), Temps, Teinte)", [("DemiX", 3.5), ("DemiY", 3.0)], soft=60.0)


def plaie():
    pane("M_PortailPlaie", "Dechirure(Bruit, BruitSampler, p, oeil, Temps, Teinte, Hauteur, Demi, Ouvert, Elan, Graine)",
         [("Hauteur", 4.7), ("Demi", 1.25), ("Ouvert", 1.0), ("Elan", 0.0), ("Graine", 3.0)], soft=12.0)


def main():
    if not eal.does_directory_exist(ROOT):
        eal.make_directory(ROOT)
    for step in (textures, arene, souffle, plaie):
        try:
            step()
        except Exception as exc:  # le rapport garde l'erreur, les autres matériaux se font quand même
            report["errors"].append("{} : {!r}".format(step.__name__, exc))
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : matériaux des portails -> " + REPORT)


main()
