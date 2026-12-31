"""Écrit en C++ les formules HLSL des matériaux AAA : extract.py <fichier .h de sortie>. Lu par preview.cpp."""
import ast
import os
import sys

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FUNCTIONS = [  # (constante, type rendu, entrées)
    ("setup_play_materials.py", "ZONE_LIGHT", "float3", "float3 Where, float2 UV, float3 Size, float T, float Progress, float Seed, float Shape, float Pad, float Pattern, float Release, float Pulse, float Flash, float Breath, float Day, float3 Color, float Glow"),
    ("setup_play_materials.py", "ZONE_COVER", "float", "float3 Where, float2 UV, float3 Size, float T, float Progress, float Seed, float Shape, float Pad, float Pattern, float Release, float Pulse, float Flash, float Breath, float Day, float3 Color"),
    ("setup_play_materials.py", "ZONE_PAINT", "float3", "float3 Color, float Day"),
    ("setup_vfx_materials.py", "SLAB_BASE", "float3", "float3 Code, float Heat, float2 UV"),
    ("setup_vfx_materials.py", "SLAB_GLOW", "float3", "float3 Code, float Heat, float2 UV, float Gain"),
    ("setup_aaa_materials.py", "FLIP_CELL", "float2", "float2 UV, float Frame, float Next"),
    ("setup_aaa_materials.py", "FLIP_ADD", "float3", "float3 S0, float A0, float3 S1, float A1, float2 UV, float Frame, float2 Look, float2 Fade, float3 Tint, float Alpha, float Gain, float Soft"),
    ("setup_aaa_materials.py", "FLIP_MIX_COLOR", "float3", "float3 S0, float A0, float3 S1, float A1, float2 UV, float Frame, float2 Look, float2 Fade, float3 Tint, float Alpha, float Gain, float Soft"),
    ("setup_aaa_materials.py", "FLIP_MIX_GLOW", "float3", "float3 S0, float A0, float3 S1, float A1, float2 UV, float Frame, float2 Look, float2 Fade, float3 Tint, float Alpha, float Gain, float Soft, float Glow, float3 UnderColor"),
    ("setup_aaa_materials.py", "FLIP_MIX_ALPHA", "float", "float3 S0, float A0, float3 S1, float A1, float2 UV, float Frame, float2 Look, float2 Fade, float3 Tint, float Alpha, float Gain, float Soft"),
    ("setup_aaa_materials.py", "BEAM_SWELL", "float3", "float2 UV, float T, float Length, float3 Out, float Radius, float Wobble"),
    ("setup_aaa_materials.py", "BEAM_LOOK", "float3", "float2 UV, float T, float Length, float3 Tint, float Facing, float Near, float EdgePower, float Streaks, float Rings, float Erosion, float Stretch, float Speed, float Intensity, float Gain"),
    ("setup_aaa_materials.py", "RIM_LOOK", "float3", "float3 Color, float Facing, float3 P, float3 At, float3 Dir, float Strength, float Core, float Sharpness, float Reach, float Far"),
    ("setup_aaa_materials.py", "AURA_LOOK", "float3", "float3 P, float3 From, float3 Axis, float3 Color, float3 Core, float T, float Facing, float Speed, float Density, float Energy, float Glint, float GlintWidth, float Intensity, float BladeRadius, float BladeLength, float MaskFrom, float MaskTo, float Sweep"),
    ("setup_aaa_materials.py", "SCAR_COLOR", "float3", "float3 P, float3 From, float3 Axis, float3 Up, float Long, float CutW, float Reach, float Seed, float Soot, float3 Fresh, float3 Deep"),
    ("setup_aaa_materials.py", "SCAR_COVER", "float", "float3 P, float3 From, float3 Axis, float3 Up, float Long, float CutW, float Reach, float Seed, float Soot, float Fade"),
    ("setup_aaa_materials.py", "LENS_LOOK", "float3", "float3 Image, float Scene, float Own, float C0, float A0, float A1, float A2, float A3, float B0, float B1, float B2, float B3, float3 Color, float Stencil, float OutlineAlpha, float FillAlpha, float RimAlpha, float RimPower, float Bias, float Energy"),
    ("setup_aaa_materials.py", "TEAM_SEEN", "float", "float Tag, float Own, float Scene, float Bias"),
    ("setup_aaa_materials.py", "TEAM_LOOK", "float3", "float3 Image, float C0, float A0, float A1, float A2, float A3, float B0, float B1, float B2, float B3, float3 AllyColor, float3 FoeColor, float Ally, float Foe, float AllyAlpha, float FoeAlpha, float Energy"),
]


def text_of(node, known):
    if isinstance(node, ast.Constant) and isinstance(node.value, str):
        return node.value
    if isinstance(node, ast.Name):
        return known[node.id]
    if isinstance(node, ast.BinOp):
        return text_of(node.left, known) + text_of(node.right, known)
    raise KeyError


def constants(path):
    known = {}
    with open(path, encoding="utf-8") as f:
        for node in ast.parse(f.read()).body:
            if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
                try:
                    known[node.targets[0].id] = text_of(node.value, known)
                except KeyError:
                    pass
    return known


cache = {}
with open(sys.argv[1], "w", encoding="utf-8") as out:
    out.write("// Écrit par extract.py : ne pas modifier\n")
    for script, name, kind, params in FUNCTIONS:
        if script not in cache:
            cache[script] = constants(os.path.join(TOOLS, script))
        out.write("inline {} {}({})\n{{\n{}\n}}\n".format(kind, name, params, cache[script][name]))
