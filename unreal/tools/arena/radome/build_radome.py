"""Textures, matières, modules et carte du Radôme 12 dans le projet Unreal (Python de l'éditeur Unreal).

Lancer (éditeur fermé) :
  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/arena/radome/build_radome.py" -unattended -stdout

Fait, sans rien demander :
 1. importe les textures du Radôme (assets/textures/radome/*.png) dans /Game/BestSlayer/Textures/radome ;
 2. porte les shaders du jeu (assets/shaders/radome/*.gdshader) en matières maîtres M_Radome_* (nœuds HLSL) et crée les
    instances MI_Radome_* lues par ABSRadomeArenaActor, réglées d'après arena_radome.json et arena_grade.json ;
 3. importe les modules GLB du jeu (dôme, annexes, montagnes, nature, îlots) en /Game/BestSlayer/Arena/Radome/Modules ;
 4. crée (ou refait) la carte /Game/BestSlayer/Maps/L_Radome.
Rapport : BestSlayer/Saved/radome-build.json. Vérification sans moteur : python3 check_radome.py (même dossier).
"""
import json
import math
import os
import sys
import struct
import tempfile

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.dirname(TOOLS), os.path.join(os.path.dirname(TOOLS), "usure")]
import decor_saturation  # noqa: E402 — module voisin
import usure  # noqa: E402 — fissures, éclats, rouille et coulures communs aux arènes

REPO = os.path.normpath(os.path.join(TOOLS, "..", "..", "..", ".."))
PROJECT = os.path.join(REPO, "unreal", "BestSlayer")
DATA = os.path.join(REPO, "assets", "data")
MODELS = os.path.join(REPO, "assets", "models", "environment")
REPORT = os.path.join(PROJECT, "Saved", "radome-build.json")

TEX_ROOT = "/Game/BestSlayer/Textures/radome"
RADOME_ROOT = "/Game/BestSlayer/Arena/Radome"
MODULE_ROOT = RADOME_ROOT + "/Modules"
MAP_PATH = "/Game/BestSlayer/Maps/L_Radome"

tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
report = {"textures": [], "materials": [], "modules": {}, "warnings": [], "errors": []}

F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
GREY = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
COLOR = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
NORMAL = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
MP = unreal.MaterialProperty


def lin(channel):
    return channel / 12.92 if channel <= 0.04045 else ((channel + 0.055) / 1.055) ** 2.4


def rgb(value):
    """« #RRGGBB » ou (r, g, b) sRGB de 0 à 1 → triplet linéaire."""
    if isinstance(value, str):
        h = value.lstrip("#")
        value = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    return tuple(lin(c) for c in value[:3])


def color(value):
    r, g, b = rgb(value)
    return unreal.LinearColor(r, g, b, 1.0)


def f3(value):
    """Couleur sRGB → littéral HLSL linéaire."""
    return "float3({:.5f}, {:.5f}, {:.5f})".format(*rgb(value))


# --------------------------------------------------------------------------------------------------------------------
# Textures
# --------------------------------------------------------------------------------------------------------------------
def import_asset(source, dest_dir, name):
    task = unreal.AssetImportTask()
    for key, value in (("filename", source), ("destination_path", dest_dir), ("destination_name", name),
                       ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])


def import_textures(name):
    """Jeu cuit dans Blender : {"A": albédo, "N": normale, "R": rugosité}."""
    compression = unreal.TextureCompressionSettings
    kinds = {"A": ("albedo", True, compression.TC_DEFAULT), "N": ("normal", False, compression.TC_NORMALMAP),
             "R": ("rough", False, compression.TC_GRAYSCALE)}
    out = {}
    for key, (kind, srgb, setting) in kinds.items():
        asset = "{}_{}".format(name, kind)
        source = os.path.join(REPO, "assets", "textures", "radome", asset + ".png")
        if not os.path.exists(source):
            report["errors"].append("texture absente : " + source)
            continue
        import_asset(source, TEX_ROOT, asset)
        tex = unreal.load_asset("{}/{}".format(TEX_ROOT, asset))
        if tex is None:
            report["errors"].append("import en échec : " + source)
            continue
        tex.set_editor_property("srgb", srgb)
        tex.set_editor_property("compression_settings", setting)
        if kind == "normal":
            tex.set_editor_property("flip_green_channel", True)   # cuites en OpenGL (Y+), Unreal lit en DirectX
        eal.save_loaded_asset(tex)
        out[key] = tex
        report["textures"].append(tex.get_path_name())
    return out


# --------------------------------------------------------------------------------------------------------------------
# Outils de matières
# --------------------------------------------------------------------------------------------------------------------
def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def fresh_material(name):
    path = "{}/{}".format(RADOME_ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, RADOME_ROOT, unreal.Material, unreal.MaterialFactoryNew())


def optional_property(obj, name, value):
    """Propriété dont le nom dépend de la version du moteur : son absence est notée, pas bloquante."""
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as error:
        report["warnings"].append("{} : {} non réglé ({})".format(obj.get_name(), name, error))
        return False


def custom(mat, desc, code, inputs, output, x, y):
    """Nœud HLSL. inputs = [(nom, expression, sortie)] ; une texture « T » se lit avec T et TSampler."""
    e = expr(mat, unreal.MaterialExpressionCustom, x, y)
    e.set_editor_property("description", desc)
    e.set_editor_property("code", code)
    e.set_editor_property("output_type", output)
    pins = []
    for name, _, _ in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    e.set_editor_property("inputs", pins)
    for name, source, out in inputs:
        if not mel.connect_material_expressions(source, out, e, name):
            report["errors"].append("{} : entrée {} non branchée".format(desc, name))
    return e


def channel(mat, source, name, x, y):
    m = expr(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        m.set_editor_property(c, c == name)
    mel.connect_material_expressions(source, "", m, "")
    return m


def finish(mat):
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())
    return mat


def make_instance(name, parent, scalars=None, vectors=None):
    path = "{}/MI_Radome_{}".format(RADOME_ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = tools.create_asset("MI_Radome_" + name, RADOME_ROOT, unreal.MaterialInstanceConstant,
                            unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    for key, value in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, key, value)
    for key, value in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, key, value)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    report["materials"].append(mi.get_path_name())
    return mi


# --------------------------------------------------------------------------------------------------------------------
# HLSL commun. Tout se calcule dans le repère de Godot, en mètres : G = (est, haut, sud) = (Y, Z, −X) / 100.
# --------------------------------------------------------------------------------------------------------------------
NOISE = """
struct FRd
{
    float hash(float3 p)
    {
        p = frac(p * 0.3183099 + 0.1);
        p *= 17.0;
        return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
    }
    float noise(float3 x)
    {
        float3 i = floor(x);
        float3 f = frac(x);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(lerp(hash(i), hash(i + float3(1, 0, 0)), f.x), lerp(hash(i + float3(0, 1, 0)), hash(i + float3(1, 1, 0)), f.x), f.y),
            lerp(lerp(hash(i + float3(0, 0, 1)), hash(i + float3(1, 0, 1)), f.x), lerp(hash(i + float3(0, 1, 1)), hash(i + float3(1, 1, 1)), f.x), f.y), f.z);
    }
    float fbm(float3 p)
    {
        float v = 0.0;
        float a = 0.5;
        for (int k = 0; k < 5; k++)
        {
            v += a * noise(p);
            p = p * 2.03 + float3(1.7, 9.2, 3.1);
            a *= 0.5;
        }
        return v;
    }
    float3 toUE(float3 g) { return float3(-g.z, g.x, g.y); }
};
FRd rd;
"""

FRAME = NOISE + usure.HLSL + """
float3 G = float3(Pos.y, Pos.z, -Pos.x) * 0.01;
float3 N = normalize(float3(VN.y, VN.z, -VN.x));
float shade = VC.r;
"""

# Lecture triplanaire de A (albédo), R (rugosité), Nm (normale) à la taille `Tile` : col, tex_r, tilt (pente, repère G)
TRIPLANAR = """
float3 w = pow(abs(N), 4.0);
w /= (w.x + w.y + w.z);
float2 ux = G.zy / Tile;
float2 uy = G.xz / Tile;
float2 uz = G.xy / Tile;
float3 col = Texture2DSample(A, ASampler, ux).rgb * w.x + Texture2DSample(A, ASampler, uy).rgb * w.y + Texture2DSample(A, ASampler, uz).rgb * w.z;
float tex_r = Texture2DSample(R, RSampler, ux).r * w.x + Texture2DSample(R, RSampler, uy).r * w.y + Texture2DSample(R, RSampler, uz).r * w.z;
float2 nx = Texture2DSample(Nm, NmSampler, ux).xy * 2.0 - 1.0;
float2 ny = Texture2DSample(Nm, NmSampler, uy).xy * 2.0 - 1.0;
float2 nz = Texture2DSample(Nm, NmSampler, uz).xy * 2.0 - 1.0;
float3 tilt = float3(0, nx.y, nx.x) * w.x + float3(ny.x, 0, ny.y) * w.y + float3(nz.x, nz.y, 0) * w.z;
float metal = 0.0;
"""

OUT_COLOR = "\nreturn max(col, 0.0);"
OUT_NORMAL = "\nreturn normalize(VN + rd.toUE(tilt));"
OUT_MISC = "\nreturn float3(saturate(tex_r), saturate(metal), saturate(spec));"


def module_usage(mat):
    """Modules posés en instances, Nanite possible : sans ces drapeaux, le jeu lancé hors éditeur les montre en gris."""
    for key in ("used_with_instanced_static_meshes", "used_with_nanite"):
        optional_property(mat, key, True)


def surface(name, body, textures=None, scalars=None, vectors=None, extra=None, two_sided=False, masked=False, uses_uv1=False, sheen=None):
    """
    Matière opaque écrite en HLSL. `body` (après FRAME) doit définir col, tex_r, tilt, metal, spec, et mask_out si
    masked. Trois nœuds partagent le même texte (couleur, normale, rugosité / métal / spéculaire). `sheen` = (code,
    teinte, force) : un quatrième nœud, émissif, qui reçoit aussi SkyTint, Sheen et CamVec.
    """
    mat = fresh_material(name)
    mat.set_editor_property("tangent_space_normal", False)
    mat.set_editor_property("two_sided", two_sided)
    module_usage(mat)
    if masked:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    # position dans le repère de l'arène, instances comprises (pas celui de chaque module) : motifs continus
    pos = expr(mat, unreal.MaterialExpressionLocalPosition, -1200, -400)
    origins = getattr(unreal, "LocalPositionOrigin", None)
    if origins is None or not optional_property(pos, "local_origin", origins.PRIMITIVE):
        report["warnings"].append(name + " : motifs calés sur chaque module (LocalPositionOrigin absent)")
    inputs = [("Pos", pos, ""), ("VN", expr(mat, unreal.MaterialExpressionVertexNormalWS, -1200, -300), ""),
              ("VC", expr(mat, unreal.MaterialExpressionVertexColor, -1200, -200), "")]
    if uses_uv1:
        uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1200, -100)
        uv.set_editor_property("coordinate_index", 1)
        inputs.append(("Bary", uv, ""))
    if textures:
        for i, (pin, key, sampler) in enumerate((("A", "A", COLOR), ("Nm", "N", NORMAL), ("R", "R", GREY))):
            t = expr(mat, unreal.MaterialExpressionTextureObjectParameter, -1200, 100 + i * 180)
            t.set_editor_property("parameter_name", {"A": "Albedo", "N": "Normale", "R": "Rugosite"}[key])
            t.set_editor_property("texture", textures.get(key))
            t.set_editor_property("sampler_type", sampler)
            inputs.append((pin, t, ""))
    for i, (key, value) in enumerate((scalars or {}).items()):
        s = expr(mat, unreal.MaterialExpressionScalarParameter, -900, -400 + i * 90)
        s.set_editor_property("parameter_name", key)
        s.set_editor_property("default_value", value)
        inputs.append((key, s, ""))
    for i, (key, value) in enumerate((vectors or {}).items()):
        v = expr(mat, unreal.MaterialExpressionVectorParameter, -900, 500 + i * 200)
        v.set_editor_property("parameter_name", key)
        v.set_editor_property("default_value", color(value))
        inputs.append((key, v, ""))   # sortie par défaut = RGB
    if "UsureOn" in body:
        inputs += usure.noeuds(unreal, mat, report)
    for key, cls in (extra or {}).items():
        inputs.append((key, expr(mat, cls, -900, 900), ""))
    code = FRAME + body
    couleur = custom(mat, name + "_couleur", code + OUT_COLOR, inputs, F3, -400, -300)
    mel.connect_material_property(decor_saturation.fade(mat, couleur, report), "", MP.MP_BASE_COLOR)
    mel.connect_material_property(custom(mat, name + "_normale", code + OUT_NORMAL, inputs, F3, -400, 0), "", MP.MP_NORMAL)
    misc = custom(mat, name + "_matiere", code + OUT_MISC, inputs, F3, -400, 300)
    mel.connect_material_property(channel(mat, misc, "r", -150, 300), "", MP.MP_ROUGHNESS)
    mel.connect_material_property(channel(mat, misc, "g", -150, 380), "", MP.MP_METALLIC)
    mel.connect_material_property(channel(mat, misc, "b", -150, 460), "", MP.MP_SPECULAR)
    if sheen:
        tint = expr(mat, unreal.MaterialExpressionVectorParameter, -900, 1100)
        tint.set_editor_property("parameter_name", "SkyTint")
        tint.set_editor_property("default_value", color(sheen[1]))
        force = expr(mat, unreal.MaterialExpressionScalarParameter, -900, 1300)
        force.set_editor_property("parameter_name", "Sheen")
        force.set_editor_property("default_value", float(sheen[2]))
        view = expr(mat, unreal.MaterialExpressionCameraVectorWS, -900, 1400)
        glow = custom(mat, name + "_reflet", code + sheen[0], inputs + [("SkyTint", tint, ""), ("Sheen", force, ""), ("CamVec", view, "")], F3, -400, 900)
        if not mel.connect_material_property(glow, "", MP.MP_EMISSIVE_COLOR):
            report["errors"].append(name + " : reflet non branché")
    if masked:
        cut = custom(mat, name + "_decoupe", code + "\nreturn float3(mask_out, mask_out, mask_out);", inputs, F3, -400, 600)
        mel.connect_material_property(channel(mat, cut, "r", -150, 600), "", MP.MP_OPACITY_MASK)
    return finish(mat)


# --------------------------------------------------------------------------------------------------------------------
# Corps des shaders (portage de assets/shaders/radome/)
# --------------------------------------------------------------------------------------------------------------------
def soot_code(islands):
    """Suie sous chaque îlot (`fonderie_islands.gd > _soot`) : dégradé doux calculé dans la matière de la piste."""
    margin = float(islands.get("soot_margin", 1.6))
    lines = ["float soot = 0.0;"]
    for item in islands["items"]:
        a = math.radians(float(item["rot_deg"]))
        c, s = math.cos(a), math.sin(a)
        lines.append("{{ float2 q = G.xz - float2({:.4f}, {:.4f}); q = float2(q.x * {:.5f} - q.y * {:.5f}, q.x * {:.5f} + q.y * {:.5f}) / float2({:.4f}, {:.4f});"
                     .format(float(item["pos"][0]), float(item["pos"][1]), c, s, s, c,
                             float(item["size"][0]) * 0.5 + margin, float(item["size"][2]) * 0.5 + margin))
        lines.append("  float e = length(q) + 1.5 * (rd.fbm(p * 0.9 + 5.0) - 0.5); soot = max(soot, e < 0.55 ? lerp(1.0, 0.55, saturate(e / 0.55)) : 0.55 * saturate((1.0 - e) / 0.45)); }")
    lines.append("col = lerp(col, {}, soot * {:.3f});".format(f3(islands.get("soot_color", "#000000")), float(islands.get("soot_alpha", 0.55))))
    return "\n".join(lines) + "\n"


# Flaques : seul le ciel doré s'y reflète, en rasant. Les lumières froides (contre-jour, projecteurs) y laisseraient une
# traînée blanc-violet, couleur réservée à la Faille, et le soleil une tache dorée qui concurrence les récompenses.
TRACK_SHEEN = """
float graze = pow(1.0 - saturate(CamVec.z), 3.0);
return SkyTint * Sheen * pud * graze * (0.65 + 0.5 * rd.fbm(p * 0.9 + 3.0));
"""


def body_track(paver_inner, paver_width, track):
    """
    radome_asphalt.gdshader : asphalte mat, fissures, anneaux peints usés, pavés, flaques en périphérie seulement.
    `track` (arena_render_radome.json) : clarté, matité et force des fissures propres à Unreal.
    """
    return ("""
float3 p = float3(G.x, 0.0, G.z);
float n = rd.fbm(p * 0.35);
// chaque plaque relit la photo tournée et décalée au hasard : les mêmes fissures ne reviennent pas tous les 5 m
float patch_id = rd.fbm(p * 0.13 + 17.0) * 14.0;
float patch_mix = smoothstep(0.35, 0.65, frac(patch_id));
// pas de dérivée d'écran dans un shader de lancer de rayons (Lumen matériel) : pas fixe d'environ 1 cm
#if RAYHITGROUPSHADER
float2 gx = float2(0.01, 0.0) / Tile;
float2 gy = float2(0.0, 0.01) / Tile;
#else
float2 gx = ddx(G.xz) / Tile;
float2 gy = ddy(G.xz) / Tile;
#endif
float3 fine = 0.0, broad = 0.0, near_mean = 0.0, mean = 0.0;
float tex_r = 0.0;
float2 na = 0.0;
for (int k = 0; k < 2; k++)
{
    float part = k == 0 ? 1.0 - patch_mix : patch_mix;
    float key = floor(patch_id) + k;
    float turn = rd.hash(float3(key, 3.0, 9.0)) * 6.2831853;
    float ct = cos(turn), st = sin(turn);
    float2 uv = float2(ct * G.x + st * G.z, -st * G.x + ct * G.z) / Tile + float2(rd.hash(float3(key, 5.0, 2.0)), rd.hash(float3(key, 8.0, 4.0)));
    float2 dx = float2(ct * gx.x + st * gx.y, -st * gx.x + ct * gx.y);
    float2 dy = float2(ct * gy.x + st * gy.y, -st * gy.x + ct * gy.y);
    fine += part * Texture2DSampleGrad(A, ASampler, uv, dx * 2.0, dy * 2.0).rgb;
    broad += part * Texture2DSampleGrad(A, ASampler, uv, dx * 8.0, dy * 8.0).rgb;
    near_mean += part * Texture2DSampleLevel(A, ASampler, uv, 6.0).rgb;
    mean += part * Texture2DSampleLevel(A, ASampler, uv, 12.0).rgb;
    tex_r += part * Texture2DSampleGrad(R, RSampler, uv, dx * 2.0, dy * 2.0).r;
    float2 nk = Texture2DSampleGrad(Nm, NmSampler, uv, dx * 2.0, dy * 2.0).xy * 2.0 - 1.0;
    na += part * float2(ct * nk.x - st * nk.y, st * nk.x + ct * nk.y);   // pente ramenée dans le repère de la piste
}
// la moyenne locale est ramenée à celle de la photo : pas de taches qui se répètent
float3 col = lerp(broad, fine, 0.5) * clamp(mean / max(near_mean, 0.01), 0.6, 1.6) * (1.15 + 0.35 * n) * GAIN;
tex_r = lerp(tex_r, 1.0, MATTE);
float3 tilt = float3(na.x, 0.0, na.y) * 0.5;
float3 crack = CRACK;
// fissures de la photo : le creux est noirci, pour rester lisible sous une lumière rasante et de loin
// dalles presque intactes et zones très abîmées : pas un semis régulier de fissures
float worn = smoothstep(0.46, 0.58, rd.fbm(p * 0.14 + 31.0)) * lerp(0.55, 1.0, smoothstep(6.0, 18.0, length(G.xz)));
float hollow = dot(fine, 0.333) / max(dot(near_mean, 0.333), 0.01);
col = lerp(col, crack * 0.5, smoothstep(0.72, 0.42, hollow) * CRACKS * worn);
// grandes fissures de la dalle : cœur noir, lèvres épaufrées un peu plus claires, largeur qui varie
float c = abs(rd.fbm(p * 0.5 + 4.0) - 0.5);
float broken = smoothstep(0.42, 0.5, rd.noise(p * 0.3)) * lerp(0.45, 1.0, worn);
float width = (0.0016 + 0.0032 * rd.noise(p * 1.3 + 2.0)) * lerp(0.8, 1.7, worn);
col *= 1.0 + 0.22 * CRACKS * broken * smoothstep(width * 4.0, width * 1.5, c);
float open_crack = smoothstep(width, width * 0.35, c) * broken;
col = lerp(col, crack * (0.55 + 1.3 * smoothstep(0.50, 0.72, rd.noise(p * 31.0))), open_crack * CRACKS);   // au fond, des cailloux prennent encore le jour
float r = length(G.xz);
float metal = 0.0;
// bitume éclaté : fissures et nids-de-poule scannés, à la suite des grandes fissures
""" + usure.pierre("0.25 * broken + lerp(0.62, 1.0, smoothstep(5.0, 14.0, r)) * (0.35 + smoothstep(0.28, 0.58, usure.lent(G * 0.38 + 3.0)))", 0.15, 1.20, 0.82, 0.60, 0.0, 0.40, "0.61",
                            casse="0.20 + 0.80 * smoothstep(5.0, 10.0, r) * smoothstep(0.38, 0.58, usure.lent(G * 0.29 + 6.0))", fond="float3(1.95, 1.78, 1.5)") + """
// la piste a été coulée par bandes de 5 m, sciée en travers tous les 7,5 m : joints droits, garnis de bitume, rongés et arrachés par endroits.
// Ils donnent l'échelle, et les fissures s'y arrêtent : chaque panneau a son ton
float2 pn_p = float2(G.x + 0.02 * (rd.noise(p * 0.9) - 0.5), -G.z + 0.02 * (rd.noise(p * 0.9 + 5.0) - 0.5));
float2 pn_c = floor(pn_p / float2(5.0, 7.5) + 0.5);
float2 pn_d = abs(frac(pn_p / float2(5.0, 7.5) + 0.5) - 0.5);
pn_d = (0.5 - pn_d) * float2(5.0, 7.5);
float pn_bord = min(pn_d.x, pn_d.y);
col *= lerp(0.82, 1.20, rd.hash(float3(pn_c, 3.0)));
float pn_large = 0.010 + 0.042 * smoothstep(0.52, 0.72, rd.fbm(p * 1.7 + 51.0));   // lèvre arrachée
float pn_joint = 1.0 - smoothstep(pn_large, pn_large + 0.010, pn_bord);
col *= 1.0 + 0.35 * smoothstep(pn_large + 0.05, pn_large + 0.012, pn_bord) * (1.0 - pn_joint);
col = lerp(col, crack * (0.50 + 1.2 * smoothstep(0.55, 0.72, rd.noise(p * 27.0))), 0.90 * pn_joint);
tilt += (pn_d.x < pn_d.y ? float3(sign(frac(pn_p.x / 5.0 + 0.5) - 0.5), 0.0, 0.0) : float3(0.0, 0.0, -sign(frac(pn_p.y / 7.5 + 0.5) - 0.5))) * 0.45 * smoothstep(pn_large + 0.03, pn_large, pn_bord) * (1.0 - pn_joint);
// sable soufflé de la toundra, tassé dans le joint et débordé autour, par longueurs ; ailleurs le bitume est resté noir
float pn_sable = smoothstep(0.44, 0.58, rd.fbm(p * 0.45 + 57.0)) * max(pn_joint, 0.6 * smoothstep(pn_large + 0.16, pn_large, pn_bord) * smoothstep(0.42, 0.60, rd.fbm(p * 6.0 + 9.0)));
col = lerp(col, float3(0.085, 0.072, 0.055) * (0.7 + 0.6 * rd.noise(p * 63.0)), 0.75 * pn_sable);
us_fente = max(us_fente, pn_joint);
col *= float3(1.16, 1.02, 0.86);   // bitume cuit par le soleil : sous le ciel doré, un gris neutre tournait au violet, couleur de la Faille
float wear = smoothstep(0.35, 0.6, rd.fbm(p * 1.4));
float ring = 1.0 - smoothstep(LINE_W * 0.5, LINE_W * 0.5 + 0.02, abs(r - LINE_R));
ring += (1.0 - smoothstep(INNER_W * 0.5, INNER_W * 0.5 + 0.02, abs(r - INNER_R))) * 0.8;
col = lerp(col, PAINT, saturate(ring) * wear * (1.0 - us_fente));
// le sol raconte : le « 12 » géant de la station, au pochoir, lisible en arrivant ; la ligne qui mène au dôme ; et ce qui est
// sorti par la brèche, traîné en travers du chiffre. Peinture morte, effacée au centre où les zones de danger restent seules.
float2 q = float2(G.x, -G.z);
float2 one = abs(q - float2(-6.2, 0.0)) - float2(1.15, 7.6);
float sten = max(max(one.x, one.y), 0.34 - abs(q.y + 1.2));
float2 fa = q - float2(-6.6, 6.9), fb = float2(-2.6, -2.7);
sten = min(sten, length(fa - fb * saturate(dot(fa, fb) / dot(fb, fb))) - 0.85);
float2 pa = q - float2(3.4, 3.35);
float bow = abs(length(pa) - 3.1) - 1.15;
bow = (pa.y > 0.0 || (pa.x > 0.0 && pa.y > -0.85 * pa.x)) ? bow : 9.0;
float2 da = q - float2(5.7, 1.2), db = float2(-5.6, -7.2);
float diag = length(da - db * saturate(dot(da, db) / dot(db, db))) - 1.15;
float2 foot = abs(q - float2(3.4, -6.45)) - float2(4.3, 1.15);
float two = min(bow, min(diag, max(foot.x, foot.y)));
sten = min(sten, max(two, 0.34 - abs(q.x - 3.4)));                      // ponts du pochoir
float lead = max(abs(q.x - 1.4 * sin((q.y - 9.0) * 0.13)) - 0.16, max(9.4 - q.y, abs(frac(q.y / 3.2) - 0.5) * 3.2 - 1.05));
float2 stop_bar = abs(q - float2(0.0, 9.6)) - float2(2.6, 0.16);
lead = min(lead, max(stop_bar.x, stop_bar.y));
// quatre places de véhicules autour du centre, équerres au sol et numéro en barres ; les gommes noires disent comment ils sont
// partis : tous d'un coup, dos à la brèche
float bay = 9.0;
float skid = 0.0;
for (int b = 0; b < 4; b++)
{
    static const float4 place[4] = { float4(9.6, 8.0, 0.88, 0.47), float4(-10.4, 7.2, 0.80, -0.60), float4(-9.8, -8.2, 0.94, 0.34), float4(10.2, -7.4, 0.77, -0.64) };
    float2 o = q - place[b].xy;
    float2 l = float2(place[b].z * o.x + place[b].w * o.y, -place[b].w * o.x + place[b].z * o.y);
    float2 a = abs(l) - float2(1.7, 2.9);
    float frame = abs(max(a.x, a.y)) - 0.085;
    bay = min(bay, max(frame, -max(a.x, a.y) > 1.0 ? 9.0 : max(-1.1 - a.x, -1.1 - a.y)));   // seuls les coins restent
    float bars = max(abs(l.y + 2.2) - 0.32, abs(frac((l.x + 1.0) / 0.42) - 0.5) * 0.42 - 0.10);
    bay = min(bay, max(bars, max(-1.0 - l.x, l.x + 1.0 - 0.42 * float(b + 1))));
    float t = 2.2 - l.y;   // mètres depuis le démarrage
    float gum = abs(abs(l.x + 0.018 * t * t * (b % 2 == 0 ? 1.0 : -1.0)) - 0.86) - lerp(0.13, 0.09, saturate(t / 4.0));
    skid = max(skid, smoothstep(0.02, -0.02, gum) * step(0.0, t) * smoothstep(10.0, 4.0, t));
}
// peinture écaillée : bords francs, mordus par les gravillons ; dessous, le bitume est resté plus noir
float bite = 0.10 * (rd.fbm(p * 5.0 + 3.0) - 0.42);
float coat = min(min(sten, lead), bay) + bite;
float keep = 0.62 * rd.fbm(p * 0.75 + 5.0) + 0.38 * rd.fbm(p * 3.4 + 9.0);
float flake = smoothstep(0.435, 0.45, keep) * (1.0 - 0.9 * open_crack) * (1.0 - us_fente);
float quiet = lerp(0.55, 1.0, smoothstep(3.0, 8.0, r));
float inside = smoothstep(0.012, -0.012, coat);
col *= 1.0 - 0.30 * inside * (1.0 - flake) * quiet;
float grimy = smoothstep(0.30, 0.66, 0.6 * rd.fbm(p * 1.1 + 27.0) + 0.4 * rd.fbm(p * 6.0 + 2.0));   // peinture encrassée par plaques, pas un aplat blanc
col = lerp(col, PAINT * lerp(float3(0.34, 0.31, 0.27), float3(0.86, 0.84, 0.80), grimy) * (0.82 + 0.36 * rd.noise(p * 7.0)), inside * flake * lerp(0.48, 0.66, smoothstep(9.0, 16.0, r)) * quiet);
// épaisseur de l'écaille : sa tranche au jour, et son ombre sur le bitume juste à côté
float shell = inside * quiet * (1.0 - us_fente);
col *= 1.0 - 0.45 * shell * smoothstep(0.418, 0.436, keep) * (1.0 - smoothstep(0.436, 0.444, keep));
col *= 1.0 + 0.40 * shell * smoothstep(0.444, 0.450, keep) * (1.0 - smoothstep(0.450, 0.470, keep));
tex_r = lerp(tex_r, 0.62, inside * flake * quiet);
// la couche de peinture est mince et sèche : elle lisse l'enrobé, et les gravillons la percent un à un
float coated = inside * flake * quiet;
float pips = smoothstep(0.50, 0.82, 0.55 * rd.noise(p * 41.0) + 0.45 * rd.noise(p * 87.0 + 3.0)) * smoothstep(0.40, 0.72, rd.fbm(p * 1.3 + 19.0));
col = lerp(col, crack * (1.1 + 1.6 * rd.noise(p * 71.0)), 0.55 * pips * coated);
tilt = tilt * (1.0 - 0.65 * coated) + float3(rd.noise(p * 52.0) - 0.5, 0.0, rd.noise(p * 52.0 + 9.0) - 0.5) * 0.22 * coated;
col = lerp(col, crack * 0.32, skid * (0.55 + 0.45 * rd.noise(p * 9.0)) * 0.85 * quiet);
// usure large : dalles refaites plus sombres, plages poncées par le vent
float wide_wear = rd.fbm(p * 0.075 + 23.0);
col *= lerp(0.80, 1.20, smoothstep(0.36, 0.64, wide_wear));
// traînée venue de la brèche (nord-est) : quatre sillons larges et parallèles, courbes, qui s'éteignent avant le centre
float2 way = float2(0.883, 0.469);
float far_on = dot(q, way), across = dot(q, float2(-way.y, way.x)) - 0.018 * (far_on - 26.0) * (far_on - 26.0) + 2.0;
float rut = abs(frac(across / 1.7) - 0.5) * 1.7 + 0.5 * (rd.fbm(float3(far_on * 0.4, across, 3.0)) - 0.5);
float torn = 0.30 + 0.12 * (rd.fbm(p * 2.6 + 6.0) - 0.45);   // bord arraché par mottes, jamais au cordeau
float lane = step(abs(across), 3.4) * smoothstep(5.5, 9.0, far_on) * smoothstep(30.5, 28.0, r);
float haul = smoothstep(torn + 0.012, torn - 0.03, rut) * lane;
// au fond, la couche de base : bitume noir et cailloux mis à nu ; sur la lèvre, l'enrobé soulevé, plus clair
float stones = smoothstep(0.56, 0.66, rd.noise(p * 11.0));
col = lerp(col, crack * lerp(0.42, 1.7, stones), haul * 0.88);
float ridge = smoothstep(torn + 0.16, torn + 0.05, rut) * smoothstep(torn, torn + 0.02, rut) * lane * smoothstep(0.38, 0.5, rd.fbm(p * 1.7 + 12.0));
col = lerp(col, col * 1.35 + 0.035, ridge);
float bank = clamp((rut - torn * 0.55) / (torn * 0.45), 0.0, 1.0) * haul - 0.6 * ridge;   // pente des bords
tilt += float3(-way.y, 0.0, -way.x) * (frac(across / 1.7) < 0.5 ? 1.0 : -1.0) * bank * 0.55 + float3(0.0, 0.0, 0.25) * (rd.noise(p * 11.0 + 0.7) - 0.5) * haul;
tex_r = lerp(tex_r, 0.9, haul);
// rustines d'enrobé : on a rebouché la piste par carrés, plus noirs et plus lisses, cernés d'un cordon de goudron. Rien au centre
float2 lot = floor((q + 3.0) / 6.0);
float2 at_lot = (lot + 0.5) * 6.0 - 3.0 + 2.2 * (float2(rd.hash(float3(lot, 1.0)), rd.hash(float3(lot, 2.0))) - 0.5);
float askew = 0.5 * (rd.hash(float3(lot, 4.0)) - 0.5);
float2 on_lot = q - at_lot;
on_lot = float2(on_lot.x + askew * on_lot.y, on_lot.y - askew * on_lot.x);
float2 side = abs(on_lot) - float2(0.7 + 1.1 * rd.hash(float3(lot, 5.0)), 0.6 + 0.9 * rd.hash(float3(lot, 6.0)));
// coins ronds et bord mordu : le rouleau a étalé l'enrobé, il ne l'a pas coupé
float mend = length(max(side + 0.35, 0.0)) + min(max(side.x, side.y) + 0.35, 0.0) - 0.35 + 0.42 * (rd.fbm(p * 1.3 + 8.0) - 0.45) + 0.10 * (rd.fbm(p * 5.0 + 4.0) - 0.45);
mend = rd.hash(float3(lot, 7.0)) < 0.42 ? mend : 9.0;
float around_mid = smoothstep(9.0, 13.0, r) * (1.0 - haul);
float mended = smoothstep(0.05, -0.12, mend) * around_mid;
col = lerp(col, crack * (1.35 + 0.6 * rd.noise(p * 26.0)), mended * 0.52);
col = lerp(col, crack * 0.6, smoothstep(0.08, 0.03, abs(mend)) * around_mid * 0.45 * smoothstep(0.36, 0.56, rd.fbm(p * 1.9 + 15.0)));   // cordon de goudron, usé par endroits
// givre : il tient dans les creux et le long des fissures, là où le soleil ne passe plus ; poudre mate, gris-bleu, mordue par les pas
float cold = smoothstep(0.50, 0.66, rd.fbm(p * 0.22 + 41.0)) * smoothstep(7.5, 15.0, r);
float grit = rd.fbm(p * 6.5 + 2.0);
float hug = max(smoothstep(0.022, 0.004, c) * broken, smoothstep(0.92, 0.60, hollow));
float rime = saturate(cold * smoothstep(0.44, 0.62, grit + 0.22 * hug) + 0.55 * hug * cold);
col = lerp(col, float3(0.30, 0.345, 0.40) * (0.75 + 0.5 * grit), rime * 0.62 * (1.0 - skid));
tex_r = lerp(tex_r, 0.95, rime);
float pv = step(PAVER_R, r) * step(r, PAVER_R + PAVER_W);
if (pv > 0.0)
{
    float ang = atan2(G.z, G.x) * (PAVER_R + PAVER_W * 0.5);
    float row = floor((r - PAVER_R) / 0.45);
    float u = frac((ang + row * 0.3) / 0.9);
    float v = frac((r - PAVER_R) / 0.45);
    float joint = 1.0 - smoothstep(0.0, 0.04, min(min(u, 1.0 - u) * 0.9, min(v, 1.0 - v) * 0.45));
    float tint = rd.noise(float3(floor((ang + row * 0.3) / 0.9), row, 0.0) * 3.7);
    col = lerp(PAVER * (0.82 + 0.3 * tint) * (0.85 + 0.25 * n), crack, joint * 0.8);
    tex_r = lerp(0.82, 0.95, joint);
}
// flaques : quasi miroirs au bord, jamais au centre (les zones de danger y restent lisibles)
float fp = rd.fbm(p * 0.28 + 11.0);
float wet_here = lerp(min(WetAmount, WetCenter), WetAmount, smoothstep(WetInner, WetOuter, r));
float pud = smoothstep(WetLevel, WetLevel + 0.05, fp) * wet_here * (1.0 - pv);
float damp = smoothstep(WetLevel - 0.07, WetLevel, fp) * wet_here * (1.0 - pv);
col *= (1.0 - 0.38 * damp) * (1.0 - 0.45 * pud);
tilt *= 1.0 - pud;
tex_r = lerp(lerp(tex_r, tex_r * 0.6, damp), WetRough, pud);
float spec = SPEC_DRY * (1.0 - max(damp, pud));   // asphalte sec presque sans reflet : le contre-jour ne dore pas le centre
""").replace("GAIN", "{:.4f}".format(float(track.get("albedo_gain", 1.0)))).replace("MATTE", "{:.4f}".format(float(track.get("matte", 0.0)))) \
        .replace("SPEC_DRY", "{:.4f}".format(float(track.get("specular", 0.3)))) \
        .replace("CRACKS", "{:.4f}".format(float(track.get("cracks", 0.45)))) \
        .replace("LINE_R", "28.1").replace("LINE_W", "0.28").replace("INNER_R", "26.0").replace("INNER_W", "0.08") \
        .replace("PAVER_R", "{:.4f}".format(paver_inner)).replace("PAVER_W", "{:.4f}".format(paver_width)) \
        .replace("PAVER *", f3((0.5, 0.49, 0.46)) + " *").replace("PAINT", f3((0.62, 0.62, 0.58))).replace("CRACK", f3((0.07, 0.07, 0.075)))


BODY_TUNDRA = """
float3 p = float3(G.x, 0.0, G.z);
float3 wide = lerp(GRASS, MOSS, smoothstep(0.35, 0.65, rd.fbm(p * 0.25)));
float3 base = lerp(wide, GRAVEL, smoothstep(0.55, 0.75, rd.fbm(p * 0.4 + 7.0)) * 0.7) * (0.85 + 0.25 * rd.noise(p * 6.0));
// deux échelles tournées, fondues par un bruit large. La photo ne donne que son grain : chaque texel est divisé par sa
// moyenne locale, sinon ses taches de neige et ses touffes se répètent en grille vues de haut
float2 u1 = G.xz / Tile;
float2 u2 = float2(0.8 * G.x + 0.6 * G.z, -0.6 * G.x + 0.8 * G.z) / (Tile * 1.7) + float2(0.37, 0.11);
float bl = smoothstep(0.35, 0.65, rd.fbm(p * 0.05 + 4.0));
float3 lum = float3(0.333, 0.333, 0.333);
float d1 = dot(Texture2DSample(A, ASampler, u1).rgb, lum) / max(dot(Texture2DSampleLevel(A, ASampler, u1, 4.0).rgb, lum), 0.01);
float d2 = dot(Texture2DSample(A, ASampler, u2).rgb, lum) / max(dot(Texture2DSampleLevel(A, ASampler, u2, 4.0).rgb, lum), 0.01);
float3 col = base * clamp(lerp(d1, d2, bl), 0.55, 1.5) * lerp(0.75, 1.2, rd.fbm(p * 0.9 + 21.0));
float grey = (col.r + col.g + col.b) / 3.0;
col = lerp(float3(grey, grey, grey), col, 0.6);
float tex_r = lerp(Texture2DSample(R, RSampler, u1).r, Texture2DSample(R, RSampler, u2).r, bl);
float2 na = lerp(Texture2DSample(Nm, NmSampler, u1).xy, Texture2DSample(Nm, NmSampler, u2).xy, bl) * 2.0 - 1.0;
float away = smoothstep(35.0, 90.0, Depth * 0.01);
col = lerp(col, wide * (0.85 + 0.25 * rd.noise(p * 0.6)), away);
float3 tilt = float3(na.x, 0.0, na.y) * 0.6 * (1.0 - away);
float s = smoothstep(0.7, 0.76, rd.fbm(p * 0.18 + 2.0));
col = lerp(col, SNOW, s);
tex_r = lerp(tex_r, 0.6, s);
float metal = 0.0;
float spec = 0.4;
""".replace("GRASS_REF", "float3(0.10, 0.09, 0.05)").replace("GRASS", f3((0.34, 0.32, 0.25))).replace("MOSS", f3((0.27, 0.29, 0.22))) \
    .replace("GRAVEL", f3((0.34, 0.34, 0.33))).replace("SNOW", f3((0.86, 0.88, 0.92)))

BODY_CONCRETE = (TRIPLANAR + """
col *= lerp(0.72, 1.06, shade) * (1.15 + 0.25 * rd.fbm(G * 0.4));
// normale de détail : grain fin visible de près
float2 du = w.y > 0.5 ? G.xz : (w.x > w.z ? G.zy : G.xy);
float2 nd = Texture2DSample(Nm, NmSampler, du / (Tile * 0.21) + 0.37).xy * 2.0 - 1.0;
tilt += (w.y > 0.5 ? float3(nd.x, 0, nd.y) : (w.x > w.z ? float3(0, nd.y, nd.x) : float3(nd.x, nd.y, 0))) * 0.6;
if (abs(N.y) < 0.6)
{
    float u = abs(N.x) > abs(N.z) ? G.z : G.x;
    float streak = rd.fbm(float3(u * 1.4, G.y * 0.15, 0.0));
    col = lerp(col, DIRT, smoothstep(0.5, 0.85, streak) * 0.6);
    col = lerp(col, MOSS, smoothstep(1.2, 0.0, G.y) * 0.45 * rd.noise(G * 2.0));
    col *= lerp(0.65, 1.0, smoothstep(0.0, 1.4, G.y));
}
else
{
    col = lerp(col, DIRT, smoothstep(0.45, 0.75, rd.fbm(G * 0.5)) * 0.5);
}
""" + usure.pierre("0.50 + 0.50 * smoothstep(0.32, 0.60, usure.lent(G * 0.62)) + 0.25 * smoothstep(1.4, 0.0, G.y)", 0.17, 1.35, 0.80, 1.1, 0.95, 0.40, "float2(frac(shade * 37.31), frac(shade * 71.93))", "float3(0.44, 0.33, 0.25)",
                                casse="smoothstep(0.42, 0.66, usure.lent(G * 0.47 + 1.0)) + 0.35 * smoothstep(1.2, 0.0, G.y)", casse_m=7.0) + """
float spec = 0.4;
""").replace("DIRT", f3((0.24, 0.24, 0.22))).replace("MOSS", f3((0.30, 0.33, 0.22)))

BODY_PANEL = TRIPLANAR + """
float edge = min(Bary.x, min(Bary.y, 1.0 - Bary.x - Bary.y));
col *= lerp(1.0, 0.82, shade);
tilt *= 0.8;
float streak = rd.fbm(float3(G.x * 0.9, G.y * 0.12, G.z * 0.9));
col = lerp(col, GRIME, smoothstep(0.4, 0.78, streak) * 0.7);
col = lerp(col, GRIME, smoothstep(0.55, 0.0, (Bary.x + Bary.y) * 0.5 + 0.15 * rd.noise(G * 3.0)) * 0.25);
col *= 0.9 + 0.12 * rd.fbm(G * 2.3);
float h = saturate(G.y / TopY);
float seam = 1.0 - smoothstep(0.0, 0.06, edge);
col = lerp(col, RUST, seam * (0.45 + 0.4 * (1.0 - h)) * step(0.3, rd.noise(G * 1.7)));
float drip = smoothstep(0.82, 0.95, rd.noise(float3(G.x * 6.0, G.y * 0.6, G.z * 6.0))) * (1.0 - smoothstep(0.0, 0.35, edge));
col = lerp(col, RUST * 0.9, drip * 0.6);
col = lerp(col, RUST, smoothstep(0.72, 0.9, rd.fbm(float3(G.x * 3.0, G.y * 0.25, G.z * 3.0))) * 0.5);
float lichen = smoothstep(0.62, 0.72, rd.fbm(G * 0.35 + 13.0)) * (0.55 + 0.45 * (1.0 - h));
col = lerp(col, LICHEN, lichen * 0.55);
col = lerp(col, MOSS, smoothstep(0.35, 0.0, h) * smoothstep(0.4, 0.75, rd.fbm(G * 0.6)) * 0.6);
col *= lerp(0.55, 1.0, smoothstep(0.0, 0.025, edge));
float spec = 0.4;
""".replace("GRIME", f3((0.33, 0.31, 0.27))).replace("RUST", f3((0.42, 0.27, 0.16))).replace("LICHEN", f3((0.55, 0.52, 0.3))) \
    .replace("MOSS", f3((0.45, 0.42, 0.24)))

# Rochers et montagnes : même shader, réglages différents (Unit = échelle des bruits, Snow* = neige)
BODY_ROCK = TRIPLANAR + """
float3 p = G / Unit;
col *= 0.85 + 0.3 * rd.fbm(p * 0.8);
tilt *= Relief;
col = lerp(col, LICHEN, smoothstep(0.6, 0.8, rd.fbm(p * 1.5 + 3.0)) * 0.5);
float upf = smoothstep(0.2, 0.75, N.y);
float m = upf * smoothstep(0.42, 0.58, rd.fbm(G * 2.2 + 7.0) + upf * 0.25) * MossAmount;
float3 mc = lerp(MOSS_A, MOSS_B, smoothstep(0.4, 0.7, rd.fbm(G * 6.0)));
col = lerp(col, mc * (0.8 + 0.4 * rd.noise(G * 25.0)), m);
float fr = smoothstep(0.62, 0.75, rd.fbm(G * 4.5 + 2.0)) * FrostAmount * (0.4 + 0.6 * upf);
col = lerp(col, FROST, fr);
float up = smoothstep(SnowSlope - 0.1, SnowSlope + 0.1, N.y);
float high = smoothstep(SnowLine - 6.0, SnowLine + 6.0, G.y + (rd.fbm(p * 0.3) - 0.5) * 30.0);
float s = saturate(max(up * smoothstep(0.3, 0.5, rd.fbm(p * 0.7)), high * (0.75 + 0.25 * up)));
col = lerp(col, SNOW_C, s);
tex_r = lerp(tex_r, 0.55, s);
float spec = 0.4;
""".replace("LICHEN", f3((0.42, 0.40, 0.26))).replace("MOSS_A", f3((0.34, 0.36, 0.26))).replace("MOSS_B", f3((0.48, 0.45, 0.34))) \
    .replace("SNOW_C", f3((0.88, 0.9, 0.94))).replace("FROST,", f3((0.8, 0.83, 0.88)) + ",")

# Charpente rouillée : texture du jeu, un peu désaturée (l'orange vif est réservé au feu)
BODY_RUST = TRIPLANAR + """
float grey = dot(col, float3(0.2126, 0.7152, 0.0722));
col = lerp(float3(grey, grey, grey), col, Saturation);
col *= lerp(0.7, 1.1, shade) * (0.8 + 0.4 * rd.fbm(G * 0.7));
metal = 0.3 * (1.0 - smoothstep(0.35, 0.65, rd.fbm(G * 2.1)));
""" + usure.fer("0.75 * smoothstep(0.35, 0.65, usure.lent(G * 0.9))", 0.8) + """
float spec = 0.5;
"""

# Couleur unie vivante : usure, crasse au pied, arêtes de bruit ; jamais un aplat
BODY_PLAIN = """
float a = rd.fbm(G * 1.7);
float b = rd.fbm(G * 6.5 + 3.0);
float3 col = Tint * lerp(0.75, 1.1, shade) * (0.78 + 0.44 * a);
col = lerp(col, Dirt, smoothstep(0.5, 0.72, b) * Wear);
col *= lerp(1.0 - 0.45 * Wear, 1.0, smoothstep(0.0, 0.5, G.y));
float tex_r = Rough + (b - 0.5) * 0.3;
float metal = Metal * (1.0 - smoothstep(0.5, 0.72, b) * Wear);
float3 tilt = float3(rd.noise(G * 40.0) - 0.5, 0.0, rd.noise(G * 40.0 + 9.0) - 0.5) * Bump;
""" + usure.fer("Abime * Wear * (0.7 + 1.1 * smoothstep(0.35, 0.65, usure.lent(G * 1.3)))") + """
float spec = 0.45;
"""

BODY_HAZARD = """
float s = step(0.5, frac((G.x + G.y + G.z) * 1.5));
float3 col = lerp(BLACK_C, YELLOW_C, s);
col = lerp(col, WORN_C, smoothstep(0.55, 0.8, rd.fbm(G * 3.0)) * 0.6);
float tex_r = 0.8;
float metal = 0.0;
float3 tilt = float3(0.0, 0.0, 0.0);
float spec = 0.4;
""".replace("BLACK_C", f3((0.07, 0.07, 0.07))).replace("YELLOW_C", f3((0.68, 0.55, 0.16))).replace("WORN_C", f3((0.3, 0.29, 0.27)))

# Plaques de neige : bord déchiqueté selon la distance au centre du disque (Obj = position dans le module, cm)
BODY_SNOW = """
float n = rd.fbm(G * 1.6);
float holes = rd.fbm(G * 5.0 + 3.0);
float rad = length(Obj.xy) * 0.01 / 2.0;
float mask_out = (rad + (n - 0.5) * 0.9 > 0.55 || holes > 0.7) ? 0.0 : 1.0;
float3 col = lerp(SNOW_C, DIRTY_C, smoothstep(0.45, 0.75, rd.fbm(G * 3.0 + 9.0)) * 0.6);
col *= 0.9 + 0.12 * rd.noise(G * 30.0);
float tex_r = 0.7;
float metal = 0.0;
float3 tilt = float3(rd.noise(G * 14.0) - 0.5, 0.0, rd.noise(G * 14.0 + 5.0) - 0.5) * 0.35;
float spec = 0.35;
""".replace("SNOW_C", f3((0.8, 0.83, 0.88))).replace("DIRTY_C", f3((0.55, 0.55, 0.53)))

BODY_GRASS = """
float n = rd.noise(floor(G * 0.8) * 3.1);
float3 col = lerp(lerp(GRASS_A, GRASS_B, n), GRASS_C, smoothstep(0.45, 0.7, rd.fbm(G * 0.35)));
col *= lerp(0.45, 1.1, saturate(G.y / 0.45));
float tex_r = 0.95;
float metal = 0.0;
float3 tilt = float3(0.0, 0.0, 0.0);
float spec = 0.2;
""".replace("GRASS_A", f3((0.38, 0.37, 0.33))).replace("GRASS_B", f3((0.5, 0.49, 0.44))).replace("GRASS_C", f3((0.31, 0.32, 0.29)))

BODY_LAKE = """
float2 q = G.xz * 0.6;
float3 col = LAKE_C;
float tex_r = 0.08;
float metal = 0.0;
float3 tilt = float3(rd.noise(float3(q.x + TimeS * 0.25, q.y, 1.0)) - 0.5, 0.0, rd.noise(float3(q.x, q.y + TimeS * 0.2, 5.0)) - 0.5) * 0.06;
float spec = 0.5;
""".replace("LAKE_C", f3((0.2, 0.25, 0.3)))

SKY_CODE = NOISE + """
struct FSkyRd
{
    FRd rd;
    float worley(float2 p)
    {
        float2 i = floor(p);
        float2 f = frac(p);
        float d = 1.0;
        for (int y = -1; y <= 1; y++)
        {
            for (int x = -1; x <= 1; x++)
            {
                float2 g = float2(x, y);
                float2 o = float2(rd.hash(float3(i + g, 1.0)), rd.hash(float3(i + g, 7.0)));
                d = min(d, length(g + o - f));
            }
        }
        return d;
    }
    float clouds(float2 uv, float t)
    {
        float2 p = uv + float2(t * 0.003, 0.0);
        float shape = (1.0 - worley(p * 1.1)) * 0.65 + (1.0 - worley(p * 2.6 + float2(3.7, 1.9))) * 0.35;
        float mask = smoothstep(0.35, 0.65, rd.fbm(float3(p * 0.35, 5.0)));
        return (shape - rd.fbm(float3(p * 5.0, 2.0)) * 0.35) * (0.6 + 0.6 * mask);
    }
};
FSkyRd sk;
float3 V = -normalize(CamVec);
float3 d = float3(V.y, V.z, -V.x);
float h = d.y;
float sun_dot = max(dot(d, SunDir), 0.0);
float3 col = lerp(Horizon, Zenith, pow(saturate(h), 0.5));
col += LightTint * float3(1.0, 0.95, 0.88) * pow(sun_dot, 8.0) * Halo;
if (h < 0.0)
{
    col = lerp(Horizon, Ground, saturate(-h * 4.0));
}
else
{
    float2 uv = d.xz / (h + 0.12) * 0.55;
    float c = sk.clouds(uv, TimeS);
    float dens = smoothstep(Coverage, Coverage + Sharpness, c) * smoothstep(0.0, 0.1, h);
    float2 toward = normalize(SunDir.xz + 1e-4) * 0.12;
    float shadow = saturate((sk.clouds(uv + toward, TimeS) - c) * 6.0 + 0.5);
    float lit = saturate(1.0 - shadow * 0.9);
    // volume : bourrelets clairs, creux plus sombres, au lieu d'un aplat jaune
    float puffs = rd.fbm(float3(uv * 3.2, 8.0)) * 0.65 + (1.0 - sk.worley(uv * 5.5)) * 0.35;
    float core = smoothstep(0.02, 0.4, c - Coverage);
    lit *= lerp(1.0, lerp(0.62, 1.08, smoothstep(0.32, 0.68, puffs)) * lerp(1.06, 0.84, core), Volume);
    // l'ombre des nuages garde du brun doré de l'horizon : pas de trous violets dans le ciel
    float3 shade_c = lerp(CloudShade, Horizon * 0.62, 0.6 * Volume);
    float3 cc = lerp(shade_c, CloudLit * CloudGain, lit * lerp(lit, 1.0, 0.35 * Volume));
    cc += LightTint * dens * (1.0 - dens) * 4.0 * pow(sun_dot, 4.0) * 0.8;
    cc = lerp(cc, Horizon, smoothstep(0.25, 0.0, h) * 0.5);
    float ci = smoothstep(0.55, 0.85, rd.fbm(float3(uv.x * 0.4, uv.y * 2.5, 3.0))) * Cirrus * smoothstep(0.05, 0.4, h);
    col = lerp(col, float3(0.89, 0.91, 0.955), ci * (1.0 - dens));
    col = lerp(col, cc, dens);
    // bancs bas, étirés, frangés d'or par le soleil rasant : entre le dôme et les montagnes, dans la vue de jeu
    float az = atan2(d.z, d.x);
    float3 bp = float3(cos(az) * 2.6, h * 17.0, sin(az) * 2.6);
    float drift_b = rd.fbm(bp * 0.8 + float3(TimeS * 0.002, 0.0, 6.0));
    float bank = rd.fbm(bp + float3(0.0, drift_b * 1.4, TimeS * 0.004));
    float bank_up = rd.fbm(bp + float3(0.0, drift_b * 1.4 + 0.55, TimeS * 0.004));
    float bank_d = smoothstep(0.5, 0.66, bank) * smoothstep(0.03, 0.1, h) * smoothstep(0.5, 0.24, h) * Banks * (1.0 - dens);
    float rim_lit = saturate((bank - bank_up) * 5.0 + 0.5);
    float3 bank_c = lerp(lerp(CloudShade, Horizon, 0.45), CloudLit * CloudGain * 0.95, rim_lit * rim_lit);
    col = lerp(col, lerp(bank_c, Horizon, smoothstep(0.14, 0.03, h) * 0.6), bank_d);
    dens = max(dens, bank_d);
    float3 sx = normalize(cross(SunDir, float3(0.0, 1.0, 0.0)));
    float3 sy = cross(sx, SunDir);
    float ang = atan2(dot(d, sy), dot(d, sx));
    float beams = smoothstep(0.35, 0.95, rd.fbm(float3(ang * 4.0, 0.0, 1.0))) * pow(sun_dot, 7.0);
    col += LightTint * beams * (1.0 - dens * 0.7) * Rays * smoothstep(0.0, 0.3, h + 0.2);
    float3 sg = d * 220.0;
    float3 si = floor(sg);
    float sh = rd.hash(si);
    float sd = length(frac(sg) - 0.5 - (float3(rd.hash(si + 3.1), rd.hash(si + 7.7), rd.hash(si + 1.3)) - 0.5) * 0.6);
    float star = step(0.985, sh) * smoothstep(0.12, 0.0, sd) * (0.6 + 0.4 * sin(TimeS * 1.7 + sh * 40.0));
    col += float3(0.85, 0.9, 1.0) * star * Stars * (1.0 - dens) * smoothstep(0.08, 0.35, h);
    col += LightTint * pow(sun_dot, DiscPower) * (1.0 - dens * 0.85) * DiscGain;
}
return max(col, 0.0);
"""


def sun_direction(rotation_deg):
    """Direction VERS le soleil, repère de Godot (l'inverse du sens où il éclaire)."""
    rx, ry = math.radians(rotation_deg[0]), math.radians(rotation_deg[1])
    return (math.cos(rx) * math.sin(ry), -math.sin(rx), math.cos(rx) * math.cos(ry))


def build_sky(look, extra):
    """
    radome_sky.gdshader : coque lointaine non éclairée, captée par la SkyLight (is_sky). `extra` (arena_render_radome.json
    > sky) : bancs de nuages bas dorés dans le champ de la caméra de jeu, et volume des nuages.
    """
    sky = look.get("sky", {})
    mat = fresh_material("M_Radome_Ciel")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    optional_property(mat, "is_sky", True)
    inputs = [("CamVec", expr(mat, unreal.MaterialExpressionCameraVectorWS, -1000, -300), ""),
              ("TimeS", expr(mat, unreal.MaterialExpressionTime, -1000, -200), "")]
    d = sun_direction(look["sun_rotation_deg"])
    # défauts du shader Godot, recouverts par look_<heure> > sky
    vectors = {"Zenith": ("zenith", (0.08, 0.23, 0.55)), "Horizon": ("horizon", (0.68, 0.76, 0.86)), "Ground": ("ground", (0.33, 0.35, 0.36)),
               "CloudLit": ("cloud_lit", (1.0, 0.98, 0.95)), "CloudShade": ("cloud_shade", (0.33, 0.37, 0.45)),
               "LightTint": ("light_tint", (1.0, 0.95, 0.85))}
    scalars = {"CloudGain": ("cloud_gain", 1.6), "Coverage": ("coverage", 0.36), "Sharpness": ("sharpness", 0.1), "Cirrus": ("cirrus", 0.35),
               "Rays": ("rays", 0.18), "Halo": ("halo", 0.25), "DiscPower": ("disc_power", 1200.0), "DiscGain": ("disc_gain", 6.0),
               "Stars": ("stars", 0.0)}
    scalars["Banks"], scalars["Volume"] = ("banks", float(extra.get("banks", 0.0))), ("volume", float(extra.get("volume", 0.0)))
    values = {pin: color(sky.get(key, default)) for pin, (key, default) in vectors.items()}
    values["SunDir"] = unreal.LinearColor(d[0], d[1], d[2], 1.0)
    for i, (pin, value) in enumerate(values.items()):
        v = expr(mat, unreal.MaterialExpressionVectorParameter, -1000, i * 180)
        v.set_editor_property("parameter_name", pin)
        v.set_editor_property("default_value", value)
        inputs.append((pin, v, ""))
    for i, (pin, (key, default)) in enumerate(scalars.items()):
        s = expr(mat, unreal.MaterialExpressionScalarParameter, -700, i * 100)
        s.set_editor_property("parameter_name", pin)
        s.set_editor_property("default_value", float(sky.get(key, default)))
        inputs.append((pin, s, ""))
    mel.connect_material_property(custom(mat, "RadomeCiel", SKY_CODE, inputs, F3, -300, 0), "", MP.MP_EMISSIVE_COLOR)
    make_instance("Ciel", finish(mat))


MOTE_MOTION = """
float turns = TimeS / Life + Seed.x;
float cycle = floor(turns);
float age = turns - cycle;
"""

# Même calcul que FBSRadomeDust::PositionAt (BSRadomeDust.cpp) ; rend le centre du grain, repère de l'arène, cm
MOTE_CENTER = NOISE + MOTE_MOTION + """
float3 birth = float3(Pos.y, Pos.z, -Pos.x) * 0.01;
float3 box = max(Extents, 0.001);
birth = Center + (frac((birth - Center) / (2.0 * box) + 0.5 + cycle * float3(0.618034, 0.754878, 0.569840)) - 0.5) * 2.0 * Extents;
float angle = age * 6.2831853 + Seed.x * 40.0;
float swirl = VelB.y;
float3 at = birth + float3(VelA.x, VelA.y, VelB.x) * age * Life
    + swirl * float3(sin(angle), 0.35 * sin(angle * 1.7), cos(angle));
return rd.toUE(at) * 100.0;
"""

# Le carré s'ouvre face à la caméra. Jamais plus fin que MinPixel × distance : un grain lointain ne scintille pas.
MOTE_OPEN = """
float size = max(Size * Seed.y * 100.0, max(ViewPos.z, 0.0) * MinPixel);
// étiré dans le sens du vent vu à l'écran : une poussière portée, pas un point rond
float3 wind = float3(-VelB.x, VelA.x, VelA.y);
float2 along = float2(dot(wind, Right), dot(wind, Up)) + float2(0.0001, 0.0);
along /= length(along);
float2 c = (Corner - 0.5) * float2(Stretch, 1.0 / sqrt(Stretch));
float2 q = along * c.x + float2(-along.y, along.x) * c.y;
return (Mid - Pos) + (Right * q.x + Up * q.y) * size;
"""

# Additif, rond et doux (fx_mote.gdshader). Discret dos au soleil, il s'allume à contre-jour ; s'efface contre l'objectif.
MOTE_COLOR = MOTE_MOTION + """
float fade = saturate(age / 0.15) * saturate((1.0 - age) / 0.25);
float d = length(Corner - 0.5) * 2.0;
float disc = 1.0 - smoothstep(1.0 - Softness, 1.0, d);
float real = Size * Seed.y * 100.0;
float thin = min(real / max(Depth * MinPixel, 0.001), 1.0);
float3 to_sun = float3(-SunDir.z, SunDir.x, SunDir.y);
float toward = saturate(dot(-normalize(CamVec), to_sun));
float glow = Ambient + (1.0 - Ambient) * pow(toward, 6.0);
float close = smoothstep(250.0, 600.0, Depth) * (1.0 - smoothstep(1400.0, 3000.0, Depth));
float own = frac(Seed.x * 57.0);   // peu de grains vifs, beaucoup de grains ternes : de la poussière, pas de la neige
return pow(max(Tint, 0.0001), 2.6) * lerp(0.2, 1.0, own * own) * Energy * Opacity * fade * disc * thin * thin * glow * close;
"""


def build_motes(system, look, tuning):
    """
    Particules d'ambiance d'un système `atmosphere` (arena_atmosphere.gd). Le C++ pose quatre sommets confondus par grain ;
    ici la matière les ouvre face à la caméra et les fait dériver : rien à calculer côté processeur.
    """
    name = str(system.get("node", "Particules"))
    mat = fresh_material("M_Radome_" + name)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("two_sided", True)

    def scalar(key, value, y):
        s = expr(mat, unreal.MaterialExpressionScalarParameter, -1200, y)
        s.set_editor_property("parameter_name", key)
        s.set_editor_property("default_value", float(value))
        return (key, s, "")

    def vector(key, value, y):
        v = expr(mat, unreal.MaterialExpressionVectorParameter, -1200, y)
        v.set_editor_property("parameter_name", key)
        v.set_editor_property("default_value", unreal.LinearColor(float(value[0]), float(value[1]), float(value[2]), 1.0))
        return (key, v, "")

    def coords(key, index, y):
        t = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1200, y)
        t.set_editor_property("coordinate_index", index)
        return (key, t, "")

    def link(done, what):
        """Un branchement refusé laisserait des grains invisibles sans rien dire."""
        if not done:
            report["errors"].append("{} : {} non branché".format(name, what))

    def view_axis(key, axis, y):
        """Axe de l'écran dans le monde (l'arène n'est jamais tournée)."""
        c = expr(mat, unreal.MaterialExpressionConstant3Vector, -1400, y)
        c.set_editor_property("constant", unreal.LinearColor(axis[0], axis[1], axis[2], 0.0))
        t = expr(mat, unreal.MaterialExpressionTransform, -1200, y)
        t.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_VIEW)
        t.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        link(mel.connect_material_expressions(c, "", t, ""), key)
        return (key, t, "")

    pos = ("Pos", expr(mat, unreal.MaterialExpressionLocalPosition, -1200, -900), "")
    origins = getattr(unreal, "LocalPositionOrigin", None)
    if origins is not None:
        optional_property(pos[1], "local_origin", origins.PRIMITIVE)
    clock = ("TimeS", expr(mat, unreal.MaterialExpressionTime, -1200, -800), "")
    corner, seed = coords("Corner", 0, -700), coords("Seed", 1, -600)
    life = scalar("Life", max(float(system.get("lifetime", 8.0)), 0.1), -500)
    size = scalar("Size", float(system.get("size", 0.06)) * float(tuning.get("size_scale", 1.0)), -400)
    pixel = scalar("MinPixel", tuning.get("min_pixel", 0.0022), -300)
    vel_a, vel_b = coords("VelA", 2, -200), coords("VelB", 3, -100)
    center = custom(mat, name + "_centre", MOTE_CENTER, [pos, clock, seed, life, vel_a, vel_b,
        vector("Center", system.get("center", [0.0, 3.0, 0.0]), 0), vector("Extents", system.get("extents", [20.0, 3.0, 20.0]), 200)], F3, -800, -700)
    seen = expr(mat, unreal.MaterialExpressionTransformPosition, -600, -500)
    seen.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    seen.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_VIEW)
    link(mel.connect_material_expressions(center, "", seen, ""), "position vue")
    offset = custom(mat, name + "_carre", MOTE_OPEN, [pos, ("Mid", center, ""), ("ViewPos", seen, ""), corner, seed, size, pixel,
        ("VelA", vel_a[1], ""), ("VelB", vel_b[1], ""), scalar("Stretch", max(float(tuning.get("stretch", 1.0)), 1.0), 100),
        view_axis("Right", (1.0, 0.0, 0.0), 400), view_axis("Up", (0.0, 1.0, 0.0), 600)], F3, -300, -600)
    link(mel.connect_material_property(offset, "", MP.MP_WORLD_POSITION_OFFSET), "déplacement")
    glow = custom(mat, name + "_lueur", MOTE_COLOR, [clock, corner, seed, life, size, pixel,
        ("CamVec", expr(mat, unreal.MaterialExpressionCameraVectorWS, -1200, 800), ""),
        ("Depth", expr(mat, unreal.MaterialExpressionPixelDepth, -1200, 900), ""),
        vector("Tint", rgb(system.get("color", "#FFFFFF")), 1000), vector("SunDir", sun_direction(look["sun_rotation_deg"]), 1200),
        scalar("Energy", float(system.get("energy", 1.0)) * float(tuning.get("gain", 1.0)), 1400), scalar("Opacity", system.get("alpha", 0.6), 1500),
        scalar("Softness", tuning.get("softness", 0.8), 1600), scalar("Ambient", tuning.get("ambient", 0.2), 1700)], F3, -300, 800)
    link(mel.connect_material_property(glow, "", MP.MP_EMISSIVE_COLOR), "lueur")
    make_instance(name, finish(mat))


def build_lamp(nits):
    mat = fresh_material("M_Radome_Lampe")
    module_usage(mat)
    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -700, 0)
    tint.set_editor_property("parameter_name", "Teinte")
    tint.set_editor_property("default_value", color((1.0, 0.86, 0.62)))
    power = expr(mat, unreal.MaterialExpressionScalarParameter, -700, 200)
    power.set_editor_property("parameter_name", "Nits")
    power.set_editor_property("default_value", nits)
    e = custom(mat, "RadomeLampe", "return Teinte * Nits;", [("Teinte", tint, ""), ("Nits", power, "")], F3, -300, 0)
    mel.connect_material_property(e, "", MP.MP_EMISSIVE_COLOR)
    make_instance("Lampe", finish(mat))


def grade_code(stops):
    """Courbe `s_stops` du profil, canal par canal sur l'image affichée (Environment.adjustment_color_correction)."""
    lines = ["float3 c = saturate(Scene.rgb);", "float3 o = {};".format("float3({:.5f}, {:.5f}, {:.5f})".format(*srgb(stops[0][1])))]
    for (p0, _), (p1, hex1) in zip(stops, stops[1:]):
        r, g, b = srgb(hex1)
        lines.append("o = lerp(o, float3({:.5f}, {:.5f}, {:.5f}), saturate((c - {:.5f}) / {:.5f}));".format(r, g, b, p0, max(p1 - p0, 1e-4)))
    lines.append("return o;")
    return "\n".join(lines)


def srgb(hex_color):
    h = hex_color.lstrip("#")
    return tuple(int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def build_grade(profile):
    mat = fresh_material("M_Radome_Etalonnage")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    # après le tonemapping : la courbe s'applique aux couleurs affichées, comme dans Godot
    places = unreal.BlendableLocation
    place = getattr(places, "BL_SCENE_COLOR_AFTER_TONEMAPPING", None) or getattr(places, "BL_AFTER_TONEMAPPING", None)
    if place is None:
        report["errors"].append("étalonnage : BlendableLocation après tonemapping introuvable")
    else:
        mat.set_editor_property("blendable_location", place)
    scene = expr(mat, unreal.MaterialExpressionSceneTexture, -700, 0)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    stops = profile.get("s_stops") or [[0.0, profile["shadow"]], [profile.get("mid_at", 0.5), profile["mid"]], [1.0, profile["highlight"]]]
    e = custom(mat, "RadomeEtalonnage", grade_code(stops), [("Scene", scene, "Color")], F3, -300, 0)
    mel.connect_material_property(e, "", MP.MP_EMISSIVE_COLOR)
    make_instance("Etalonnage", finish(mat))


def build_materials(arena, look, profile, render):
    detail = arena["decor_detail"]
    tex = {name: import_textures(name) for name in ("asphalt", "concrete", "panel", "rock", "rust", "tundra")}
    puddles = {"amount": 0.5, "level": 0.68, "rough": 0.03, "center": 1.0, "inner": 0.0, "outer": 1.0}   # défauts du shader Godot
    puddles.update({k: float(v) for k, v in detail.get("puddles", {}).items() if not k.startswith("_")})
    track = render.get("track", {})
    puddles["level"] += float(track.get("puddle_level_offset", 0.0))   # seuil plus bas : flaques plus grandes
    pavers = detail.get("pavers", {})

    make_instance("Piste", surface("M_Radome_Piste", body_track(float(pavers.get("inner", 30.0)), float(pavers.get("width", 0.0)), track) + soot_code(arena["islands"]), tex["asphalt"],
        {"Tile": 5.0, "WetAmount": puddles["amount"], "WetLevel": puddles["level"], "WetRough": puddles["rough"] + float(track.get("puddle_rough_offset", 0.0)),
         "WetCenter": puddles["center"] * float(track.get("puddle_center_scale", 1.0)), "WetInner": puddles["inner"], "WetOuter": puddles["outer"]},
        sheen=(TRACK_SHEEN, look.get("sky", {}).get("horizon", "#808080"), track.get("puddle_sky", 0.0))))
    make_instance("Toundra", surface("M_Radome_Toundra", BODY_TUNDRA, tex["tundra"],
        {"Tile": 7.0}, extra={"Depth": unreal.MaterialExpressionPixelDepth}))
    make_instance("Beton", surface("M_Radome_Beton", BODY_CONCRETE, tex["concrete"], {"Tile": 3.0}))
    dome = detail["dome"]
    make_instance("Panneau", surface("M_Radome_Panneau", BODY_PANEL, tex["panel"],
        {"Tile": 3.5, "TopY": float(dome["center_y"]) + float(dome["radius"])}, two_sided=True, uses_uv1=True))
    rock = surface("M_Radome_Roche", BODY_ROCK, tex["rock"],
        {"Tile": 2.5, "Unit": 1.0, "Relief": 1.0, "MossAmount": 0.0, "FrostAmount": 0.0, "SnowSlope": 0.97, "SnowLine": 1.0e6})
    make_instance("Roche", rock, {"MossAmount": float(detail.get("rock_moss", 0.85)), "FrostAmount": float(detail.get("rock_frost", 0.5))})
    make_instance("Montagne", rock, {"Tile": 60.0, "Unit": 12.0, "Relief": 0.6, "SnowLine": float(detail.get("snow_line", 55.0)),
                                     "SnowSlope": float(detail.get("snow_slope", 0.8))})
    make_instance("Rouille", surface("M_Radome_Rouille", BODY_RUST, tex["rust"], {"Tile": 1.5, "Saturation": 0.72}))
    make_instance("Danger", surface("M_Radome_Danger", BODY_HAZARD))
    make_instance("Neige", surface("M_Radome_Neige", BODY_SNOW, extra={"Obj": unreal.MaterialExpressionLocalPosition}, two_sided=True, masked=True))
    make_instance("Herbe", surface("M_Radome_Herbe", BODY_GRASS, two_sided=True))
    make_instance("Lac", surface("M_Radome_Lac", BODY_LAKE, extra={"TimeS": unreal.MaterialExpressionTime}))

    plain = surface("M_Radome_Uni", BODY_PLAIN, scalars={"Rough": 0.7, "Metal": 0.0, "Wear": 0.35, "Bump": 0.12, "Abime": 1.0},
                    vectors={"Tint": (0.5, 0.5, 0.5), "Dirt": (0.16, 0.14, 0.12)}, two_sided=True)
    islands = arena["islands"]
    slabs = json.load(open(os.path.join(DATA, "arena_maps.json"), encoding="utf-8"))["maps"]["radome"]["arena_overrides"]["gate_slabs"]
    #        teinte, rugosité, métal, usure (bornes communes : Data/matieres.json > familles ; tôle peinte = métal 0,1 au plus)
    flat = {
        "Caniveau": ((0.22, 0.22, 0.23), 0.55, 0.6, 0.5),
        "Acier": (islands["steel_color"], 0.6, 0.4, 0.35),
        "Metal": ("#5F6367", 0.55, float(islands["metal_metallic"]), 0.5),   # metal_tint × plaque salie du jeu
        "GardeCorps": ((0.62, 0.5, 0.18), 0.7, 0.1, 0.55),
        "Sombre": ((0.05, 0.05, 0.055), 0.6, 0.5, 0.0),
        "Bache": ((0.5, 0.47, 0.39), 0.95, 0.0, 0.4),
        "Fut": ((0.28, 0.3, 0.26), 0.7, 0.4, 0.45),
        "Parabole": ((0.78, 0.78, 0.76), 0.6, 0.1, 0.4),
        "Peinture": ((0.7, 0.68, 0.62), 0.85, 0.0, 0.6),
        "Dalle": (slabs["tint"], 0.85, 0.0, 0.45),
        "Bronze": (slabs["inlay_color"], 0.55, 0.6, 0.3),
    }
    for name, (tint, rough, metal, wear) in flat.items():
        make_instance(name, plain, {"Rough": rough, "Metal": metal, "Wear": wear, "Abime": 0.0 if name in ("Bache", "Sombre", "Dalle", "Peinture") else 1.0}, {"Tint": color(tint)})
    build_lamp(float(render.get("lamp_nits", 12.0)))
    build_sky(look, render.get("sky", {}))
    for system in look.get("atmosphere", []):
        build_motes(system, look, render.get("dust", {}))
    build_grade(profile)


# --------------------------------------------------------------------------------------------------------------------
# Modules GLB
# --------------------------------------------------------------------------------------------------------------------
MODULE_FILES = [("radome", name) for name in ("socle_a", "socle_b", "annexe_gauche", "annexe_droite", "breche", "montagnes", "nature")]
MODULE_FILES += [("fonderie", "caisses"), ("fonderie", "poutrelles")]


def rename_glb_meshes(source, target):
    """
    Copie un GLB en donnant à chaque maillage le nom de son nœud, et rend ces noms. Les modèles du jeu gardent des noms
    de Blender (« Cylinder », « Cube ») que l'import d'Unreal donnerait aux assets : pièces impossibles à reconnaître.
    """
    with open(source, "rb") as f:
        data = f.read()
    size = struct.unpack("<I", data[12:16])[0]
    doc = json.loads(data[20:20 + size].decode("utf-8"))
    names = []
    for node in doc["nodes"]:
        if "mesh" in node:
            doc["meshes"][node["mesh"]]["name"] = node["name"]
            names.append(node["name"])
    head = json.dumps(doc, separators=(",", ":")).encode("utf-8")
    head += b" " * (-len(head) % 4)
    rest = data[20 + size:]
    with open(target, "wb") as f:
        f.write(data[:8] + struct.pack("<II", 20 + len(head) + len(rest), len(head)) + b"JSON" + head + rest)
    return names


def build_modules():
    """Importe les GLB et renomme leurs maillages SM_<module>_<nœud> (ABSRadomeArenaActor::ModulePath)."""
    if eal.does_directory_exist(MODULE_ROOT):
        for path in eal.list_assets(MODULE_ROOT, recursive=True, include_folder=False):
            eal.delete_asset(path.split(".")[0])
    for folder, name in MODULE_FILES:
        source = os.path.join(MODELS, folder, "env_{}_{}.glb".format(folder, name))
        if not os.path.exists(source):
            report["errors"].append("module absent : " + source)
            continue
        staging = "{}/Import_{}".format(MODULE_ROOT, name)
        renamed = os.path.join(tempfile.mkdtemp(prefix="radome_"), "env_{}.glb".format(name))
        nodes = rename_glb_meshes(source, renamed)
        import_asset(renamed, staging, "env_" + name)
        meshes = {}
        for path in eal.list_assets(staging, recursive=True, include_folder=False):
            asset = unreal.load_asset(path.split(".")[0])
            if isinstance(asset, unreal.StaticMesh):
                meshes[asset.get_name().lower()] = asset
        for node in nodes:
            # nom exact, sinon un nom qui finit par celui du nœud (préfixe du fichier ajouté par l'import)
            found = meshes.get(node.lower())
            if found is None:
                ends = [m for key, m in meshes.items() if key.endswith("_" + node.lower())]
                found = ends[0] if len(ends) == 1 else None
            if found is None:
                report["errors"].append("module {} : maillage {} introuvable (importés : {})".format(name, node, sorted(meshes)))
                continue
            module = node if name == "nature" else name   # rochers, touffes, neige : un module par nœud
            target = "{}/SM_{}_{}".format(MODULE_ROOT, module, node)
            eal.rename_asset(found.get_path_name().split(".")[0], target)
            mesh = unreal.load_asset(target)
            # pièces de quelques milliers de triangles, herbe et neige découpées : Nanite n'apporte rien ici
            try:
                nanite = mesh.get_editor_property("nanite_settings")
                nanite.set_editor_property("enabled", False)
                mesh.set_editor_property("nanite_settings", nanite)
            except Exception as error:   # propriété déplacée selon la version : le drapeau used_with_nanite suffit
                report["warnings"].append("{} : Nanite non réglé ({})".format(target, error))
            box = mesh.get_bounding_box()
            eal.save_loaded_asset(mesh)
            size = [round(box.max.x - box.min.x, 1), round(box.max.y - box.min.y, 1), round(box.max.z - box.min.z, 1)]
            report["modules"][target.split("/")[-1]] = size
            if node == "socle_beton" and not 500.0 < size[2] < 900.0:   # 7 m attendus : sinon l'échelle ou l'axe a changé
                report["errors"].append("socle_beton : {} cm au lieu de 7 m de haut, vérifier l'import glTF".format(size))


# --------------------------------------------------------------------------------------------------------------------
# Carte
# --------------------------------------------------------------------------------------------------------------------
def build_map(arena_data):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(MAP_PATH):
        les.load_level(MAP_PATH)
        # la navigation enregistrée part aussi : gardée, elle reste périmée en jeu (leçon de L_Fonderie)
        for actor in eas.get_all_level_actors():
            if (isinstance(actor, (unreal.BSRadomeArenaActor, unreal.PlayerStart, unreal.TargetPoint, unreal.NavMeshBoundsVolume))
                    or "NavMesh" in actor.get_class().get_name() or "NavData" in actor.get_class().get_name()):
                eas.destroy_actor(actor)
    else:
        les.new_level(MAP_PATH)
    arena = eas.spawn_actor_from_class(unreal.BSRadomeArenaActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    arena.set_actor_label("Radome12")
    for i, start in enumerate(arena.get_hero_starts()):
        at = start.translation
        actor = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(at.x, at.y, at.z + 100.0), start.rotation.rotator())
        actor.set_actor_label("DepartHeros{}".format(i + 1))
    reach_cm = (float(arena_data["play_radius"]) + 10.0) * 100.0
    nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    nav.set_actor_label("NavigationPiste")
    half = nav.get_actor_bounds(False)[1]
    nav.set_actor_scale3d(unreal.Vector(reach_cm / max(half.x, 1.0), reach_cm / max(half.y, 1.0), 1000.0 / max(half.z, 1.0)))
    door = arena.get_boss_door()
    point = eas.spawn_actor_from_class(unreal.TargetPoint, door.translation, door.rotation.rotator())
    point.set_actor_label("PorteBoss")
    point.tags = [unreal.Name("PorteBoss")]
    les.save_current_level()
    report["map"] = MAP_PATH


def main():
    def read(*parts):
        with open(os.path.join(*parts), encoding="utf-8") as f:
            return json.load(f)

    arena = read(DATA, "arena_radome.json")
    grade = read(DATA, "arena_grade.json")
    render = read(PROJECT, "Data", "arena_render_radome.json")
    hour = arena.get("time_of_day", "day")
    look = dict(arena["look_aaa"])
    look.update(arena.get("look_" + hour, {}))
    profile = grade["profiles"][arena.get("grade_profile_" + hour, arena["grade_profile"])]
    for label, step in (("matières", lambda: build_materials(arena, look, profile, render)), ("modules", build_modules),
                        ("carte", lambda: build_map(arena))):
        try:
            step()
        except Exception as error:   # une étape en échec n'empêche ni les suivantes ni le rapport
            report["errors"].append("{} : {!r}".format(label, error))
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : Radôme 12 construit, {} erreur(s), rapport {}".format(len(report["errors"]), REPORT))


main()
