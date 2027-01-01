"""Matières et maillages du décor de la Fonderie dans Unreal (Python de l'éditeur ; appelé par ../build_fonderie.py).

 1. importe kit_fonderie.glb.gz (modules Blender de build_kit.py) en /Game/BestSlayer/Arena/Fonderie/Kit/SM_Fonderie_<module> ;
 2. crée les matières M_FonderieKit_* et les instances MI_FonderieKit_<emplacement>, réglées par fonderie_look.py,
    assets/data/arena_fonderie.json et Data/arena_render.json ;
 3. habille chaque emplacement de chaque module.

Les formules HLSL sont celles de preview.py (aperçu Cycles) : toute retouche se fait des deux côtés.
Sans moteur : python3 check_fonderie.py (faux module unreal, HLSL compilé par Slang).
"""
import gzip
import json
import math
import os
import sys
import tempfile

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
sys.path += [os.path.dirname(HERE), os.path.join(os.path.dirname(HERE), "usure")]
import decor_saturation   # noqa: E402
import fonderie_look as look   # noqa: E402
import usure   # noqa: E402

REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
COURT = os.path.join(REPO, "assets", "data", "arena_debordement.json")   # grande cour du PvP : même décor, autre sol
SOURCES = os.path.join(REPO, "unreal", "BestSlayer", "SourceAssets", "Fonderie")
PBR = os.path.join(REPO, "assets", "textures", "pbr")
ROOT = "/Game/BestSlayer/Arena/Fonderie/Kit"
TEX_ROOT = "/Game/BestSlayer/Textures/pbr"
EFFECTS = ("flamme", "vapeur", "cendres", "escarbilles", "ciel")   # FBSFonderieKit::IsEffect

tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
report = {"textures": [], "materials": [], "modules": {}, "warnings": [], "errors": []}

F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
F4 = unreal.CustomMaterialOutputType.CMOT_FLOAT4
GREY = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
COLOR = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
NORMAL = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
LINEAR = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
MP = unreal.MaterialProperty


def lin(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def rgb(value):
    h = value.lstrip("#")
    return tuple(lin(int(h[i:i + 2], 16) / 255.0) for i in (0, 2, 4))


def f3(v):
    """Triplet linéaire (ou « #RRGGBB ») → littéral HLSL."""
    return "float3({:.5f}, {:.5f}, {:.5f})".format(*(rgb(v) if isinstance(v, str) else v))


def num(v):
    return "{:.5f}".format(float(v))


# --------------------------------------------------------------------------------------------------------------------
# Textures
# --------------------------------------------------------------------------------------------------------------------
def import_file(source, dest_dir, name):
    task = unreal.AssetImportTask()
    for key, value in (("filename", source), ("destination_path", dest_dir), ("destination_name", name), ("automated", True),
                       ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])


def texture(source, dest_dir, name, srgb, compression, flip=False):
    path = "{}/{}".format(dest_dir, name)
    if path in report["textures"]:
        return unreal.load_asset(path)
    import_file(source, dest_dir, name)
    tex = unreal.load_asset(path)
    if tex is None:
        report["errors"].append("import en échec : " + source)
        return None
    tex.set_editor_property("srgb", srgb)
    tex.set_editor_property("compression_settings", compression)
    if flip:
        tex.set_editor_property("flip_green_channel", True)   # photos CC0 en OpenGL (Y+), Unreal lit en DirectX
    eal.save_loaded_asset(tex)
    report["textures"].append(path)
    return tex


def photo(folder):
    tc = unreal.TextureCompressionSettings
    kinds = {"albedo": (True, tc.TC_DEFAULT, False), "normal": (False, tc.TC_NORMALMAP, True), "rough": (False, tc.TC_GRAYSCALE, False)}
    return {kind: texture(os.path.join(PBR, folder, kind + ".jpg"), "{}/{}".format(TEX_ROOT, folder), kind, *args) for kind, args in kinds.items()}


# --------------------------------------------------------------------------------------------------------------------
# Petites briques de matière
# --------------------------------------------------------------------------------------------------------------------
class Mat:
    """Une matière en cours d'écriture : entrées nommées, puis nœuds HLSL branchés sur les propriétés."""

    def __init__(self, name, **props):
        path = "{}/{}".format(ROOT, name)
        if eal.does_asset_exist(path):
            eal.delete_asset(path)
        self.m = tools.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
        self.name, self.inputs, self.y = name, [], -600
        for key, value in props.items():
            self.m.set_editor_property(key, value)

    def optional(self, obj, key, value):
        """Propriété dont le nom dépend de la version du moteur : son absence est notée, pas bloquante."""
        try:
            obj.set_editor_property(key, value)
            return True
        except Exception as error:
            report["warnings"].append("{} : {} non réglé ({})".format(self.name, key, error))
            return False

    def node(self, cls, **props):
        self.y += 110
        e = mel.create_material_expression(self.m, cls, -1200, self.y)
        for key, value in props.items():
            e.set_editor_property(key, value)
        return e

    def add(self, pin, node, out=""):
        self.inputs.append((pin, node, out))
        return self

    def uv(self, pin, index=0):
        return self.add(pin, self.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=index))

    def scalar(self, pin, value):
        return self.add(pin, self.node(unreal.MaterialExpressionScalarParameter, parameter_name=pin, default_value=float(value)))

    def vector(self, pin, value):
        """float4 : la sortie par défaut d'un VectorParameter n'a que RGB, on y raccroche A."""
        e = self.node(unreal.MaterialExpressionVectorParameter, parameter_name=pin, default_value=unreal.LinearColor(*value))
        app = self.node(unreal.MaterialExpressionAppendVector)
        mel.connect_material_expressions(e, "", app, "A")
        mel.connect_material_expressions(e, "A", app, "B")
        return self.add(pin, app)

    def tex(self, pin, tex, sampler):
        return self.add(pin, self.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=pin, texture=tex, sampler_type=sampler))

    def arena_position(self, pin="Pos"):
        """Position dans le repère de l'arène, instances comprises (motifs continus d'un module à l'autre), cm."""
        e = self.node(unreal.MaterialExpressionLocalPosition)
        origins = getattr(unreal, "LocalPositionOrigin", None)
        if origins is None or not self.optional(e, "local_origin", origins.PRIMITIVE):
            report["warnings"].append(self.name + " : motifs calés sur chaque module (LocalPositionOrigin absent)")
        return self.add(pin, e)

    def time(self):
        return self.add("TimeS", self.node(unreal.MaterialExpressionTime))

    def custom(self, desc, code, output):
        self.y += 110
        e = mel.create_material_expression(self.m, unreal.MaterialExpressionCustom, -500, self.y)
        for key, value in (("description", self.name + "_" + desc), ("code", code), ("output_type", output)):
            e.set_editor_property(key, value)
        pins = []
        for pin, _, _ in self.inputs:
            ci = unreal.CustomInput()
            ci.set_editor_property("input_name", pin)
            pins.append(ci)
        e.set_editor_property("inputs", pins)
        for pin, src, out in self.inputs:
            if not mel.connect_material_expressions(src, out, e, pin):
                report["errors"].append("{}_{} : entrée {} non branchée".format(self.name, desc, pin))
        return e

    def pick(self, src, channels):
        e = self.node(unreal.MaterialExpressionComponentMask, **{c: c in channels for c in "rgba"})
        mel.connect_material_expressions(src, "", e, "")
        return e

    def out(self, node, prop, decor=False):
        """decor : couleur de pierre ou de fer, qui perd sa saturation au fil de la partie (decor_saturation.py)."""
        node = decor_saturation.fade(self.m, node, report) if decor else node
        if mel.connect_material_property(node, "", prop) is False:
            report["errors"].append("{} : sortie {} non branchée".format(self.name, prop))

    def done(self, nanite=True):
        # sans ces drapeaux, le jeu lancé hors de l'éditeur montre la matière par défaut (partie du 2026-12-22)
        usages = [unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES] + ([unreal.MaterialUsage.MATUSAGE_NANITE] if nanite else [])
        for usage in usages:
            mel.set_material_usage(self.m, usage)
        mel.recompile_material(self.m)
        eal.save_loaded_asset(self.m)
        report["materials"].append(self.m.get_path_name())
        return self.m


def instance(slot, parent, vectors=None, textures=None):
    name = "MI_FonderieKit_" + slot
    path = "{}/{}".format(ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = tools.create_asset(name, ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    for key, value in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(*value))
    for key, value in (textures or {}).items():
        if value is not None:
            mel.set_material_instance_texture_parameter_value(mi, key, value)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    report["materials"].append(mi.get_path_name())
    return mi


# --------------------------------------------------------------------------------------------------------------------
# HLSL. Bruit : 16 cellules par image (make_noise.py) ; N1 = grandes variations, N2 = salissures, N3 = bruit doux.
# --------------------------------------------------------------------------------------------------------------------
NOISE = """
#define FN_N1(p) Texture2DSample(Bruit, BruitSampler, (p) / 16.0).r
#define FN_N2(p) Texture2DSample(Bruit, BruitSampler, (p) / 16.0).g
#define FN_N3(p) Texture2DSample(Bruit, BruitSampler, (p) / 16.0).b
"""

# uv1 = (occlusion, 1 − usure), uv2 = (1 − mousse, ton de la pièce), posés par build_kit.py
MASKS = """
float ao = Uv1.x;
float worn = 1.0 - Uv1.y;
float moss = 1.0 - Uv2.x;
float tone = Uv2.y;
"""

# Abime (fonderie_look.py > damage) : x fissures et éclats, y rouille qui perce, z coulures, w répétitions du scan par mètre
SURFACE = NOISE + usure.HLSL + MASKS + """
float2 uv = Uv0 * Reglages.x;
float3 P = Pos * 0.01;
// projections du bruit : deux murs et le dessus, fondues
float side = smoothstep(0.35, 0.65, abs(VN.x) / (abs(VN.x) + abs(VN.y) + 1e-4));
float flatness = smoothstep(0.55, 0.85, abs(VN.z));
#define FN_TRI(F, s) lerp(lerp(F(P.xz * (s)), F(P.yz * (s) + 5.3), side), F(P.xy * (s) + 9.7), flatness)
float macro = FN_TRI(FN_N1, 0.35);
float spot = FN_TRI(FN_N2, 2.2);
float3 d = Texture2DSample(Albedo, AlbedoSampler, uv).rgb / Moyenne.rgb;
float grey = dot(d, float3(0.2126, 0.7152, 0.0722));
d = lerp(grey.xxx, d, Reglages.y);
float3 col = d * Teinte.rgb * (0.45 + 1.1 * macro) * (0.80 + 0.40 * tone);
// assises : rangs de hauteur fixe, blocs décalés, ton et joint propres à chaque bloc
if (Matiere.w > 0.0)
{
    float ry = (1.0 - Uv0.y) / Matiere.w;
    float row = floor(ry);
    float rx = Uv0.x / (Matiere.w * 1.9) + frac(sin(row * 12.9898) * 43758.5453);
    float column = floor(rx);
    float2 f = float2(rx - column, ry - row);
    float gap = min(min(f.x, 1.0 - f.x) * Matiere.w * 1.9, min(f.y, 1.0 - f.y) * Matiere.w) / sqrt(Matiere.w / 0.62);
    float seam = (1.0 - smoothstep(0.012, 0.045, gap)) * (1.0 - abs(VN.z));
    col *= (0.72 + 0.56 * frac(sin(row * 78.233 + column * 37.719) * 43758.5453)) * (1.0 - seam * 0.72);
}
// usure : zones lentes, plus fortes sur les arêtes et vers le sol ; chaque pièce lit un autre endroit du scan
float fissure = 0.0;
float eclat = 0.0;
float rouille = 0.0;
float2 pente = 0.0;
float fond = 0.0;     // plaque partie : gravats à nu
float ton = 1.0;
if (UsureOn > 0.5)
{
    float2 la = float2(frac(tone * 37.31), frac(tone * 71.93));
    float zone = saturate((smoothstep(""" + num(look.USURE["wall_calm"]) + """, """ + num(look.USURE["wall_torn"]) + """, FN_TRI(FN_N1, 0.23)) + 0.35 * worn + 0.45 * smoothstep(0.62, 0.95, la.y)) * Abime.x);
    float4 us = usure.lire(US_RELIEF(Uv0 * Abime.w + la), zone);
    fissure = us.x;
    eclat = us.y;
    pente = us.zw;
    float cassee = (smoothstep(""" + num(look.USURE["casse_from"]) + """, """ + num(look.USURE["casse_to"]) + """, FN_TRI(FN_N1, 0.17)) + 0.25 * worn) * Abime.x;
    float4 k = usure.casser(US_CASSE(Uv0 / """ + num(look.USURE["casse_m"]) + """ + la), US_GRAVATS(Uv0 * 0.42), saturate(cassee));
    fond = k.x;
    ton = k.y;
    pente = pente * (1.0 - fond) + k.zw;
    // coulures : l'eau part du haut et traverse les pièces, d'où la position dans l'arène
    float3 tache = US_TACHES(float2(lerp(P.x, P.y, side) * 0.24, -P.z * 0.19));
    float coule = tache.r * (1.0 - abs(VN.z)) * smoothstep(0.30, 0.62, FN_TRI(FN_N1, 0.13)) * Abime.z;
    col *= lerp(float3(1.0, 1.0, 1.0), """ + f3(look.USURE["run"]) + """, saturate(coule));
    // rouille : le métal perce sa peinture par écailles, et mange d'abord les arêtes
    float mange = saturate((smoothstep(0.36, 0.64, FN_TRI(FN_N1, 0.41)) + 0.5 * worn) * Abime.y);
    rouille = smoothstep(1.0 - mange, 1.25 - mange, US_TACHES(Uv0 * 0.62 + la).g);
}
float grime = smoothstep(0.25, 0.75, moss * 1.1 + (spot - 0.5) * 0.9 * smoothstep(0.0, 0.2, moss));
col = lerp(col, Salete.rgb * (0.4 + 0.9 * grey), grime * Salete.a);
col = lerp(col, Usure.rgb * grey, worn * smoothstep(0.30, 0.62, spot) * Usure.a);
col = lerp(col, """ + f3(look.USURE["rust"]) + """ * dot(Teinte.rgb, float3(0.333, 0.333, 0.333)) * (0.55 + 0.9 * grey) * (0.6 + 0.8 * spot), rouille);
// éclat : pierre fraîche, plus claire et mate ; fissure : creux sans lumière
col = lerp(col, Usure.rgb * """ + num(look.USURE["wall_fresh"]) + """ * (0.55 + 0.45 * grey), eclat);
col *= 1.0 - fissure * """ + num(look.USURE["wall_crack"]) + """;
col = lerp(col, Usure.rgb * """ + num(look.USURE["casse_fond"]) + """ * (0.55 + 0.45 * grey), fond) * ton;
col *= 0.35 + 0.65 * ao;
float rough = saturate(lerp(Matiere.x, Matiere.y, Texture2DSample(Rugosite, RugositeSampler, uv).r) + 0.12 * (1.0 - ao));
rough = lerp(rough, 0.95, max(max(rouille, fond), max(eclat, fissure)));
float metal = Matiere.z * (1.0 - rouille);
// brume de profondeur : le château se détache des remparts, et du ciel
float haze = smoothstep({near}, {far}, max(abs(P.x), abs(P.y))) * lerp(1.0, {top}, smoothstep({low}, {high}, P.z));
""".replace("{near}", num(look.HAZE["near"])).replace("{far}", num(look.HAZE["far"])).replace("{top}", num(look.HAZE["top"])).replace(
    "{low}", num(look.HAZE["low_m"])).replace("{high}", num(look.HAZE["high_m"]))


def surface_master(noise, render):
    first = photo("pierre_grain")
    m = Mat("M_FonderieKit")
    m.uv("Uv0").uv("Uv1", 1).uv("Uv2", 2).arena_position().add("VN", m.node(unreal.MaterialExpressionVertexNormalWS))
    m.tex("Bruit", noise, LINEAR)
    m.tex("Albedo", first["albedo"], COLOR).tex("Normale", first["normal"], NORMAL).tex("Rugosite", first["rough"], GREY)
    m.inputs += usure.noeuds(unreal, m.m, report)
    m.vector("Abime", (0.0, 0.0, 0.0, 0.4))
    m.scalar("Nuit", 1.0)   # part de jour de la brume lumineuse (mutateur Nuit Néon, BSMatchNight.cpp)
    m.vector("Moyenne", (0.16, 0.12, 0.08, 0)).vector("Teinte", (0.15, 0.15, 0.15, 0)).vector("Usure", (0.3, 0.3, 0.3, 0.5))
    m.vector("Salete", (0.05, 0.06, 0.03, 0.8)).vector("Reglages", (0.5, 0.25, 0.5, 1.0)).vector("Matiere", (0.7, 0.98, 0.0, 0.0))
    m.out(m.custom("couleur", SURFACE + "return max(col * (1.0 - haze), 0.0);", F3), MP.MP_BASE_COLOR, decor=True)
    m.out(m.custom("brume", SURFACE + "return {} * haze * {} * Nuit;".format(f3(render["fog_color"]), num(look.HAZE["gain"])), F3), MP.MP_EMISSIVE_COLOR)
    m.out(m.custom("normale", SURFACE + "float2 n = (Texture2DSample(Normale, NormaleSampler, Uv0 * Reglages.x).xy * 2.0 - 1.0) * Reglages.w;\n"
                   "n = n * (1.0 - 0.6 * eclat) + pente * " + num(look.USURE["wall_bump"]) + ";\n"
                   "return normalize(float3(n, 1.0));", F3), MP.MP_NORMAL)
    misc = m.custom("matiere", SURFACE + "return float3(rough, metal * (1.0 - haze), 0.5);", F3)
    m.out(m.pick(misc, "r"), MP.MP_ROUGHNESS)
    m.out(m.pick(misc, "g"), MP.MP_METALLIC)
    return m.done()


def surface_instance(slot, spec, parent):
    t = photo(spec["tex"])
    mean, _ = look.TEXTURES[spec["tex"]]
    return instance(slot, parent, {
        "Moyenne": mean + (0.0,), "Teinte": spec["albedo"] + (0.0,), "Usure": tuple(spec["wear"][0]) + (spec["wear"][1],),
        "Salete": tuple(spec["dirt"][0]) + (spec["dirt"][1],), "Reglages": (spec["tile"], spec["sat"], spec["streak"], spec["normal"]),
        "Abime": look.damage(slot), "Matiere": spec["rough"] + (spec["metal"], spec["course"])},
        {"Albedo": t["albedo"], "Normale": t["normal"], "Rugosite": t["rough"]})


# Parallaxe du sol (pbr_floor.gdshader > étape 2, réglage look.FLOOR["relief"]) : le grain de la pierre se creuse sous le regard.
# `slope` : mètres parcourus à plat par mètre de profondeur, le long du regard, dans le repère de l'arène. Deux corrections de la
# sécante, trois lectures. Seulement sur le dessus des dalles : les joints et les chants sont déjà creusés dans le maillage.
RELIEF = """
float2 slope = CamVec.xy / max(CamVec.z, {steep});
float hollow = 0.0;   // creux du grain : la lumière y entre moins
float deep = Joint > 0.5 ? 0.0 : {depth} * saturate(VN.z * 10.0 - 9.0);
{{
    #define FN_BAS(q) (1.0 - Texture2DSample(Hauteur, HauteurSampler, uv - (q).yx * {tile}).r)
    float b0 = FN_BAS(slope * 0.0);
    float b1 = FN_BAS(slope * deep * b0);
    float b2 = FN_BAS(slope * deep * 0.5 * (b0 + b1));
    float2 slide = slope * deep * 0.5 * (b1 + b2);
    p -= slide;
    uv -= slide.yx * {tile};   // u suit Y, v suit X
    hollow = deep > 0.0 ? smoothstep({hollow_from}, {hollow_to}, 0.5 * (b1 + b2)) * {hollow_dark} : 0.0;
}}
"""


def relief_args(f):
    """Réglages de RELIEF et de la profondeur des fissures, pour floor_code."""
    return dict(relief=RELIEF.format(depth=num(f["relief"]), steep=num(f["relief_steep"]), tile=num(f["tile"]), hollow_from=num(f["hollow"][0]),
                                     hollow_to=num(f["hollow"][1]), hollow_dark=num(f["hollow"][2])), crack_deep=num(f["crack_deep"]))


def mould_code(m=look.MOULD):
    """Moule du Contremaître incrusté dans le dallage : distance signée à la pièce la plus proche (même calcul que preview.mould)."""
    rows = [m["runner"]] + list(m["parts"])
    return """
float iron = 1e3;
float slot = 1e3;
float run = 0.0;      // le long du bord de la pièce la plus proche
float2 out_way = 0.0; // et sa sortie
{{
    static const float4 box[{n}] = {{ {boxes} }};
    static const float4 turn[{n}] = {{ {turns} }};   // cosinus, sinus, arrondi, évasement
    static const float4 cut[{ns}] = {{ {cuts} }};
    static const float2 cut_turn[{ns}] = {{ {cut_turns} }};
    float2 q = float2(p.x, abs(p.y));
    for (int k = 0; k < {n}; k++)
    {{
        float2 o = q - box[k].xy;
        float2 l = float2(turn[k].x * o.x + turn[k].y * o.y, -turn[k].y * o.x + turn[k].x * o.y);
        float2 a = abs(l) - box[k].zw * float2(1.0, 1.0 + turn[k].w * clamp(l.x / box[k].z, -1.0, 1.0)) + turn[k].z;
        float e = length(max(a, 0.0)) + min(max(a.x, a.y), 0.0) - turn[k].z;
        if (e < iron)
        {{
            iron = e;
            run = a.x > a.y ? l.y : l.x;
            float2 g = (a.x > a.y ? float2(1.0, 0.0) : float2(0.0, 1.0)) * sign(l);
            out_way = float2(turn[k].x * g.x - turn[k].y * g.y, turn[k].y * g.x + turn[k].x * g.y) * float2(1.0, p.y < 0.0 ? -1.0 : 1.0);
        }}
    }}
    for (int j = 0; j < {ns}; j++)
    {{
        float2 o = q - cut[j].xy;
        float2 a = abs(float2(cut_turn[j].x * o.x + cut_turn[j].y * o.y, -cut_turn[j].y * o.x + cut_turn[j].x * o.y)) - cut[j].zw;
        slot = min(slot, max(a.x, a.y));
    }}
}}
float hold = lerp({calm}, 1.0, smoothstep({calm_from}, {calm_to}, length(p)));
float2 stud = float2((frac(run / {bolt_step} + 0.5) - 0.5) * {bolt_step}, iron + {bolt_in});
float bolt = length(stud);
iron = min(iron, max(abs(frac(run / {lug_step}) - 0.5) * {lug_step} - {lug_half}, abs(iron - {lug_out} * 0.5) - {lug_out} * 0.6));   // ergots
float plate = smoothstep(0.008, -0.008, iron) * hold;
float head = smoothstep({bolt_r} + 0.005, {bolt_r} - 0.005, bolt) * hold;
float rim = max(smoothstep({lip_half} + 0.004, {lip_half} - 0.004, abs(iron)), smoothstep(0.014, 0.008, abs(slot - 0.012)) * step(iron, 0.0));
rim = max(rim * lerp(0.45, 1.0, smoothstep(0.38, 0.56, FN_N3(p * 1.7 + 0.6))) * hold, head * 0.75);
float dent = (iron + {groove_at}) / {groove_half};
float groove = max(smoothstep(1.1, 0.7, abs(dent)), smoothstep(0.004, -0.004, slot));
groove = max(groove, smoothstep(0.022, 0.012, abs(bolt - {bolt_r} - 0.012))) * hold;
col *= 1.0 - 0.45 * smoothstep(0.16, 0.0, iron) * step(0.0, iron) * hold;   // crasse tassée contre la fonte
// l'arête plonge vers la rainure, la tête du boulon vers son bord (même repère que les fissures)
float2 fall = -out_way * clamp(dent, -1.0, 1.0) * step(abs(dent), 1.4);
lip += {bump} * hold * fall.yx;
""".format(n=len(rows), boxes=", ".join("float4({})".format(", ".join(num(v) for v in r[:4])) for r in rows),
           turns=", ".join("float4({}, {}, {}, {})".format(num(math.cos(math.radians(r[4]))), num(math.sin(math.radians(r[4]))), num(r[5]), num(r[6])) for r in rows),
           ns=len(m["slots"]), cuts=", ".join("float4({})".format(", ".join(num(v) for v in r[:4])) for r in m["slots"]),
           cut_turns=", ".join("float2({}, {})".format(num(math.cos(math.radians(r[4]))), num(math.sin(math.radians(r[4])))) for r in m["slots"]),
           calm=num(m["calm"]), calm_from=num(m["calm_from"]), calm_to=num(m["calm_to"]),
           bolt_step=num(m["bolt"][0]), bolt_in=num(m["bolt"][1]), bolt_r=num(m["bolt"][2]), lug_step=num(m["lug"][0]), lug_half=num(m["lug"][1]), lug_out=num(m["lug"][2]),
           lip_half=num(m["lip_half"]), groove_at=num(m["groove_at"]), groove_half=num(m["groove_half"]), bump=num(m["bump"]))


def floor_code(arena, f=look.FLOOR, mould=False):
    """Dalles sombres, usées, fissurées, un peu humides ; flaques rares près des bords (même calcul que preview.floor)."""
    mean, _ = look.TEXTURES[f["tex"]]
    soot = "\n".join("soot = max(soot, 1.0 - smoothstep({}, {}, length(p - float2({}, {})) + (macro - 0.5) * 2.0));".format(
        num(r * 0.7), num(r + 2.0), num(-z), num(x))
        for (x, z), r in ((i["pos"], max(i["size"][0], i["size"][2]) * 0.5) for i in arena["islands"]["items"]))
    return NOISE + usure.HLSL + MASKS + """
float2 p = Pos.xy * 0.01;
float2 uv = Uv0 * {tile};
{relief}
float edge = max(abs(p.x), abs(p.y));
float3 d = Texture2DSample(Albedo, AlbedoSampler, uv).rgb / {mean};
float grey = dot(d, float3(0.2126, 0.7152, 0.0722));
d = lerp(grey.xxx, d, {sat});
float macro = FN_N1(p * 0.16);
float spot = FN_N2(p * 3.1);
float3 col = d * {albedo} * (1.0 - {tone} + 2.0 * {tone} * tone) * (0.55 + 0.9 * macro) * (1.0 + {drift} * 2.0 * (FN_N1(p * 0.047 + 9.4) - 0.5));
// usure : certaines dalles sont brisées, d'autres seulement ébréchées ; chacune lit un autre endroit du scan, les fissures
// s'arrêtent donc aux joints
float crack = 0.0;
float chip = 0.0;
float2 lip = 0.0;
float grease = 0.0;
float pale = 0.0;
float flake = 0.0;
float fond = 0.0;
if (UsureOn > 0.5 && Joint < 0.5)
{{
    float2 at = float2(frac(tone * 37.31), frac(tone * 71.93));
    float zone = lerp({calm}, {torn}, smoothstep({torn_from}, {torn_from} + 0.35, frac(tone * 23.57)));
    zone = saturate(zone * (0.60 + 0.80 * FN_N1(p * 0.31 + 6.2)) + 0.30 * worn);
    float2 q = Uv0 * {crack_tile} + at;
    float4 us = usure.lire(US_RELIEF(q), zone);
    crack = us.x;
    chip = us.y;
    lip = us.zw;
    // profondeur : le regard descend dans la fissure et rencontre sa paroi, plus claire que le fond
    float under = usure.lire(US_RELIEF(q - slope.yx * {crack_deep} * {crack_tile} * saturate(VN.z * 10.0 - 9.0)), zone).x;
    float side = crack * (1.0 - under);
    col = lerp(col, {wear} * {fresh} * (0.55 + 0.45 * grey), saturate(chip * {chip_gain} + side * 0.35));
    col *= 1.0 - (crack - 0.6 * side) * {crack_dark};
    col = lerp(col, {wear} * {fresh} * (0.55 + 0.45 * grey), 0.6 * usure.bord(us));
    // plaques parties : une dalle sur deux en porte, jamais au centre ; le fond descend sous le regard
    float cassee = smoothstep({casse_from}, {casse_from} + 0.25, frac(tone * 51.91)) * (0.65 + 0.9 * FN_N1(p * 0.19 + 3.3)) * smoothstep({casse_near}, {casse_far}, length(p));
    float2 k_q = Uv0 + at * 7.0;
    float4 k = usure.casser(US_CASSE(k_q / {casse_m}), US_GRAVATS((k_q - slope.yx * 0.05 * saturate(VN.z * 10.0 - 9.0)) * 0.42), saturate(cassee));
    fond = k.x;
    col = lerp(col, {wear} * {casse_fond} * (0.55 + 0.45 * grey), fond) * k.y;
    lip = lip * (1.0 - fond) + k.zw / {lip_gain};
    chip = max(chip, fond);
    // graisse tombée des machines, et sels blanchis là où l'eau a séché
    float3 tache = US_TACHES(p * 0.155);
    float where = FN_N1(p * 0.12 + 2.6);
    grease = smoothstep(0.50, 0.74, tache.b) * smoothstep(0.44, 0.60, where);
    pale = smoothstep(0.44, 0.20, tache.b) * smoothstep(0.54, 0.40, where);
    col *= (1.0 - {grease} * grease) * (1.0 + {pale} * pale);
    flake = tache.g;
}}
col = lerp(col, {wear} * grey, worn * smoothstep(0.35, 0.6, spot) * {edge_wear});
col = lerp(col, {moss}, smoothstep(0.52, 0.7, spot * 0.5 + FN_N3(p * 0.45 + 1.9) * 0.6) * smoothstep({moss_from}, {moss_to}, edge) * 0.8);
{mould}
// suie au pied des îlots
float soot = 0.0;
{soot}
col = lerp(col, {soot_color}, soot * 0.62 * (0.5 + 0.5 * spot));
if (Joint > 0.5)
{{
    col = lerp({joint}, {moss} * 0.8, smoothstep(0.45, 0.7, FN_N3(p * 0.6 + 6.1)) * smoothstep({joint_moss_from}, {joint_moss_to}, edge));
}}
float ring = smoothstep({puddle_from}, {puddle_to}, edge);
float wet = smoothstep(0.38, 0.60, FN_N1(p * 0.21 + 4.3)) * {wet_amount} * lerp({wet_centre}, 1.0, ring);
float pud = smoothstep(0.600, 0.612, FN_N3((p + float2(17.0, 5.0)) * 0.30) * (0.75 + 0.25 * ring) + (spot - 0.5) * 0.03) * smoothstep(0.35, 0.45, ring);
col *= (1.0 - wet * (1.0 - pud) * (1.0 - {wet_dark})) * (0.35 + 0.65 * ao) * (1.0 - hollow * (1.0 - pud));
float rough = lerp({r0}, {r1}, Texture2DSample(Rugosite, RugositeSampler, uv).r);
// dévers et poli propres à la dalle : les reflets se cassent d'une dalle à l'autre
float3 own = frac(tone * float3(37.31, 71.93, 113.17));
rough *= 1.0 - {gloss} + 1.5 * {gloss} * own.z;
rough = lerp(rough, {rough_wet}, wet);
rough = saturate(lerp(rough, {puddle_rough}, pud) + (crack + chip) * {harm_rough} + 0.12 * pale - 0.05 * grease + worn * {wear_rough});
{mould_rough}
""".format(mould=mould_code() + "col = lerp(col, {} * (0.7 + 0.6 * macro) * (0.75 + 0.5 * spot), plate);\ncol = lerp(col, {} * (0.6 + 0.8 * spot), plate * smoothstep(0.35, 0.75, flake * smoothstep(0.42, 0.62, FN_N1(p * 0.22 + 7.7))) * 0.85);\nlip *= 1.0 - plate;\ncol = lerp(col, {}, rim);\ncol *= 1.0 - groove * {};".format(
               f3(look.MOULD["iron"]), f3(look.MOULD["rust"]), f3(look.MOULD["lip"]), num(look.MOULD["groove"])) if mould else "",
           mould_rough="rough = lerp(lerp(lerp(rough, {} + 0.16 * spot, plate * (1.0 - pud)), {}, rim * (1.0 - pud)), 0.9, groove * (1.0 - pud));".format(num(look.MOULD["rough"]), num(look.MOULD["lip_rough"])) if mould else "",
           tile=num(f["tile"]), mean=f3(mean), sat=num(f["sat"]), albedo=f3(f["albedo"]), tone=num(f["tone"]), drift=num(f["drift"]),
           torn_from=num(1.0 - f["crack_share"]), crack_tile=num(f["crack_tile"]), crack_dark=num(1.0 - f["crack_dark"]), chip_gain=num(f["chip"]), casse_m=num(f["casse_m"]), casse_from=num(1.0 - f["casse_share"]), casse_fond=num(f["casse_fond"]), casse_near=num(f["casse_calm"][0]), casse_far=num(f["casse_calm"][1]), lip_gain=num(f["lip"]), calm=num(f["harm"][0]), torn=num(f["harm"][1]),
           fresh=num(f["fresh"]), grease=num(f["grease"]), pale=num(f["pale"]), harm_rough=num(f["harm_rough"]), edge_wear=num(f["edge_wear"]), gloss=num(f["slab_gloss"]),
           wear=f3(f["wear"]), moss=f3(f["moss"]), soot=soot, soot_color=f3(f["soot"]), joint=f3(f["joint"]),
           wet_centre=num(f["wet_centre"]), wear_rough=num(f["wear_rough"]), wet_amount=num(f["wet_amount"]), puddle_from=num(f["puddle_from"]), puddle_to=num(f["puddle_to"]), wet_dark=num(f["wet_dark"]),
           r0=num(f["rough"][0]), r1=num(f["rough"][1]), rough_wet=num(f["rough_wet"]), puddle_rough=num(f["puddle_rough"]),
           **{k: num(f[k]) for k in ("moss_from", "moss_to", "joint_moss_from", "joint_moss_to")}, **relief_args(f))


def build_floor(arena, noise):
    t = photo(look.FLOOR["tex"])
    code = floor_code(arena, mould=True)
    with open(COURT, encoding="utf-8") as f:
        court = json.load(f)
    wide = floor_code(court, look.court_floor(court))
    t["height"] = texture(os.path.join(PBR, look.FLOOR["tex"], "height.jpg"), "{}/{}".format(TEX_ROOT, look.FLOOR["tex"]), "height", False,
                          unreal.TextureCompressionSettings.TC_GRAYSCALE)
    for slot, joint, code_ in (("Dalle", 0.0, code), ("Joint", 1.0, code), ("DalleCour", 0.0, wide), ("JointCour", 1.0, wide)):
        m = Mat("M_FonderieKit_" + slot)
        m.uv("Uv0").uv("Uv1", 1).uv("Uv2", 2).arena_position().tex("Bruit", noise, LINEAR)
        m.tex("Albedo", t["albedo"], COLOR).tex("Normale", t["normal"], NORMAL).tex("Rugosite", t["rough"], GREY).scalar("Joint", joint)
        m.tex("Hauteur", t["height"], GREY)
        m.inputs += usure.noeuds(unreal, m.m, report)
        m.add("CamVec", m.node(unreal.MaterialExpressionCameraVectorWS)).add("VN", m.node(unreal.MaterialExpressionVertexNormalWS))
        m.out(m.custom("couleur", code_ + "return max(col, 0.0);", F3), MP.MP_BASE_COLOR, decor=True)
        m.out(m.custom("normale", code_ + "float2 n = (Texture2DSample(Normale, NormaleSampler, uv).xy * 2.0 - 1.0) * {} * (1.0 - pud);\n"
                       "n += (lip * {} + (own.xy - 0.5) * 2.0 * {}) * (1.0 - pud);\n"
                       "return normalize(float3(n, 1.0));".format(num(look.FLOOR["normal"]), num(look.FLOOR["lip"]), num(look.FLOOR["slab_tilt"])), F3), MP.MP_NORMAL)
        m.out(m.custom("rugosite", code_ + "return rough;", F1), MP.MP_ROUGHNESS)
        instance(slot, m.done())
    # dalles arrachées par le Fissureur (BSEnemySpecials.cpp > DressSlabs) : même pierre, projetée depuis la position dans
    # l'arène, puisque ces éclats n'ont ni les UV ni les masques du sol posé
    for slot, code_ in (("DalleLevee", code), ("DalleLeveeCour", wide)):
        torn_slab(slot, code_, t, noise)


def torn_slab(slot, code, t, noise):
    m = Mat("M_FonderieKit_" + slot)
    m.arena_position().add("VN", m.node(unreal.MaterialExpressionVertexNormalWS)).tex("Bruit", noise, LINEAR)
    m.tex("Albedo", t["albedo"], COLOR).tex("Rugosite", t["rough"], GREY).scalar("Joint", 0.0)
    m.tex("Hauteur", t["height"], GREY)
    m.inputs += usure.noeuds(unreal, m.m, report)
    torn = """float3 M = Pos * 0.01;
float3 CamVec = float3(0.0, 0.0, 1.0);   // éclat : creux ombrés, sans parallaxe (ses UV ne suivent pas les axes de l'arène)
float2 Uv0 = abs(VN.z) > 0.5 ? M.xy : (abs(VN.x) > abs(VN.y) ? M.yz : M.xz);
float2 Uv1 = float2(1.0, 1.0);
float2 Uv2 = float2(1.0, 0.5);
""" + code
    m.out(m.custom("couleur", torn + "return max(col, 0.0);", F3), MP.MP_BASE_COLOR, decor=True)
    m.out(m.custom("rugosite", torn + "return rough;", F1), MP.MP_ROUGHNESS)
    instance(slot, m.done(nanite=False))


def unlit(name, blend=None, two_sided=False):
    props = {"shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "two_sided": two_sided}
    if blend is not None:
        props["blend_mode"] = blend
    return Mat(name, **props)


def build_emissives(arena, render, noise):
    with open(COURT, encoding="utf-8") as f:
        court = json.load(f)
    for slot, (hexa, nits) in look.court_emissives(court).items():
        m = unlit("M_FonderieKit_" + slot)
        m.out(m.custom("lumiere", "return {} * {};".format(f3(hexa), num(nits)), F3), MP.MP_EMISSIVE_COLOR)
        instance(slot, m.done())

    forges = arena["forges"]
    fur = forges["furnace"]
    per = render["molten_nits_per_energy"]
    # gueule du haut-fourneau : bain au pied, langues qui montent, cadre sombre ; v = 1 au pied (UV du glTF)
    m = unlit("M_FonderieKit_Gueule")
    m.uv("Uv0").time().tex("Bruit", noise, LINEAR)
    m.out(m.custom("lumiere", NOISE + """
float up = 1.0 - Uv0.y;
float2 q = float2(Uv0.x * 3.0, up * 1.1 - TimeS * {scroll});
float n = FN_N1(q + (FN_N3(q + 7.0) - 0.5) * 0.6);
float hot = saturate((1.0 - smoothstep(0.0, 0.55, up)) * 0.5 + smoothstep(0.35, 0.7, n + 0.25 - up * 0.45) * 0.55);
float frame = smoothstep(0.0, 0.16, Uv0.x) * smoothstep(0.0, 0.16, 1.0 - Uv0.x) * smoothstep(0.0, 0.30, 1.0 - up);
hot *= 0.15 + 0.85 * frame;
float3 col = lerp(lerp({deep}, {body}, smoothstep(0.0, 0.6, hot)), {core}, smoothstep(0.6, 1.0, hot));
float pulse = 1.0 + {breathe} * (sin(TimeS * 1.3) * 0.6 + sin(TimeS * 3.1) * 0.4);
return col * (0.1 + 1.1 * hot * hot) * {nits} * pulse;
""".format(scroll=num(fur["molten_scroll"]), breathe=num(fur["breathe"]), deep=f3(fur["molten_deep"]), body=f3(fur["mouth_color"]),
           core=f3(fur["molten_core"]), nits=num(fur["mouth_energy"] * per * render["furnace_mouth_scale"])), F3), MP.MP_EMISSIVE_COLOR)
    instance("Gueule", m.done(nanite=False))

    specs = (("Braise", 5.0, 0.05, forges["ember_color"], "#3A1405", render["ember_emissive"]),
             ("Lueur", 1.5, 0.03, forges["ember_color"], "#3A1405", look.GLOW_NITS),
             ("Coulee", 2.6, 0.25, fur["mouth_color"], fur["molten_deep"], fur["run_energy"] * per))
    for slot, scale, speed, hot, deep, nits in specs:
        m = unlit("M_FonderieKit_" + slot)
        m.arena_position().time().tex("Bruit", noise, LINEAR)
        m.out(m.custom("lumiere", NOISE + """
float2 q = (Pos.xy * 0.01 + Pos.z * 0.007) * {scale} + float2(TimeS * {speed}, 0.0);
float n = FN_N2(q + (FN_N3(q * 1.3 + 7.0) - 0.5) * 1.2);
float k = smoothstep(0.38, 0.72, n);
float3 col = lerp(lerp({deep}, {hot}, k), {core}, smoothstep(0.62, 0.86, n));
return col * (0.05 + 0.95 * k) * {nits} * (0.92 + 0.08 * sin(TimeS * 1.7 + Pos.x * 0.004));
""".format(scale=num(scale), speed=num(speed), hot=f3(hot), deep=f3(deep), core=f3(fur["molten_core"]), nits=num(nits * 0.35)), F3), MP.MP_EMISSIVE_COLOR)
        instance(slot, m.done())


def build_effects(arena, noise):
    forges, fx = arena["forges"], look.EFFECTS
    # Flammes : lames croisées, additives ; chaque feu a sa propre phase
    m = unlit("M_FonderieKit_Flamme", unreal.BlendMode.BLEND_ADDITIVE, True)
    m.uv("Uv0").time().add("Rnd", m.node(unreal.MaterialExpressionPerInstanceRandom)).tex("Bruit", noise, LINEAR)
    m.out(m.custom("lumiere", NOISE + """
float up = 1.0 - Uv0.y;
float x = (Uv0.x - 0.5) * 2.0;
float t = Rnd * 40.0 + TimeS * 0.9;
float w = FN_N3(float2(Uv0.x * 2.2 + Rnd * 40.0, up * 1.6 - t)) - 0.5;
float n = FN_N1(float2(Uv0.x * 4.5 + w * 2.0 + Rnd * 40.0, up * 2.4 - t * 1.7));
float body = 1.0 - abs(x + w * up * 2.3) / (1.0 - up * 0.62);
float a = smoothstep(0.0, 0.55, body - up * 0.55 + (n - 0.5) * 2.1) * (1.0 - smoothstep(0.72, 1.0, up)) * smoothstep(0.0, 0.06, up);
float core = smoothstep(0.45, 0.95, a * (1.15 - up));
float3 col = lerp(lerp({deep}, {body}, smoothstep(0.05, 0.6, a)), {core}, core);
return col * a * {nits} * (0.35 + 0.65 * core);
""".format(deep=f3(forges["flame_deep"]), body=f3(forges["flame_colors"][0]), core=f3(forges["flame_colors"][1]), nits=num(fx["flame_nits"])), F3),
        MP.MP_EMISSIVE_COLOR)
    instance("Flamme", m.done(nanite=False))

    # Vapeur : deux nappes éclairées par la lune et les feux, fondues au contact du décor
    m = Mat("M_FonderieKit_Vapeur", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
    lighting = getattr(unreal, "TranslucencyLightingMode", None)
    if lighting is None or not m.optional(m.m, "translucency_lighting_mode", lighting.TLM_VOLUMETRIC_NON_DIRECTIONAL):
        report["warnings"].append("vapeur : mode d'éclairage par défaut")
    m.uv("Uv0").time().add("Rnd", m.node(unreal.MaterialExpressionPerInstanceRandom)).tex("Bruit", noise, LINEAR)
    alpha = m.custom("opacite", NOISE + """
float layer = floor(Uv0.x * 0.9999);
float u = Uv0.x - layer;
float v = 1.0 - Uv0.y;
float seed = Rnd * 50.0 + layer * 7.3;
float t = TimeS * 0.35;
float w = FN_N3(float2(u * 1.5 + seed, v * 1.2 - seed - t)) - 0.5;
float n = FN_N1(float2(u * 2.6 + w * 1.4 + seed, v * 2.4 - seed - t * 1.6));
float x = (u - 0.5) * 2.0 - 0.35 * v;
float a = (1.0 - smoothstep(0.0, 1.0, abs(x + w * 0.9) / (0.22 + 0.55 * v))) * smoothstep(0.28, 0.80, n) * smoothstep(0.0, 0.10, v) * (1.0 - smoothstep(0.35, 1.0, v));
return a * {};
""".format(num(fx["steam_alpha"])), F1)
    fade = m.node(unreal.MaterialExpressionDepthFade, fade_distance_default=45.0)
    if not mel.connect_material_expressions(alpha, "", fade, "Opacity"):
        report["errors"].append("vapeur : fondu de profondeur non branché")
    m.out(fade, MP.MP_OPACITY)
    m.inputs = []
    m.out(m.custom("couleur", "return {};".format(f3(fx["steam_albedo"])), F3), MP.MP_BASE_COLOR)
    m.out(m.custom("rugosite", "return 1.0;", F1), MP.MP_ROUGHNESS)
    instance("Vapeur", m.done(nanite=False))

    build_motes(arena)


MOTES = """
float4 r = float4(Uv1, Uv2);
float2 corner = Uv0 * 2.0 - 1.0;
"""


def build_motes(arena):
    """Cendres et escarbilles : quads d'un demi-millimètre dépliés face à la caméra par le shader (aucune simulation)."""
    specs = {a["node"]: a for a in arena["lighting_peint"]["atmosphere"]}
    ash, spark = specs["Cendres"], specs["Escarbilles"]
    top = ash["center"][1] + ash["extents"][1]
    moves = {
        # z replié sur la hauteur du nuage : la chute ne s'arrête jamais ; dérive de Godot (x, y, z) → (−z, x, y)
        "Cendres": """
float fall = {vy} * (0.6 + 0.8 * r.y);
float z = Pos.z * 0.01;
float z1 = frac((z + TimeS * fall) / {top} + 1000.0) * {top};
float3 offset = float3(sin(TimeS * 0.5 + r.x * 40.0) * {turb} - {vz} * sin(TimeS * 0.13 + r.y * 9.0) * 6.0, cos(TimeS * 0.43 + r.z * 40.0) * {turb} + {vx} * sin(TimeS * 0.11 + r.w * 9.0) * 6.0, z1 - z);
float s = {size} * (0.5 + 0.7 * r.z) * smoothstep(0.0, 0.6, z1) * smoothstep(0.0, 0.6, {top} - z1);
""".format(vy=num(ash["drift"][1]), vx=num(ash["drift"][0]), vz=num(ash["drift"][2]), turb=num(ash["turbulence"]), top=num(top), size=num(ash["size"])),
        "Escarbilles": """
float life = {life} * (0.7 + 0.6 * r.y);
float clock = (TimeS + Rnd * 90.0) / life + r.x;
float age = frac(clock);
float turn = floor(clock) * 2.4;
float rise = {vy} * {life} * age * (0.6 + 0.8 * r.y);
float3 offset = float3(sin(age * 9.0 + r.z * 6.0 + turn) * 0.5 * age + (frac(r.z + turn * 0.37) - 0.5) * 1.6 * age,
    cos(age * 8.0 + r.w * 6.0 + turn) * 0.5 * age + (frac(r.w + turn * 0.53) - 0.5) * 1.6 * age, rise);
float s = {size} * (1.0 - age) * (0.5 + 0.6 * r.w);
""".format(life=num(spark["lifetime"]), vy=num(spark["drift"][1]), size=num(spark["size"]))}
    for slot, spec in (("Cendres", ash), ("Escarbilles", spark)):
        lit = slot == "Cendres"
        m = Mat("M_FonderieKit_" + slot, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT) if lit \
            else unlit("M_FonderieKit_" + slot, unreal.BlendMode.BLEND_ADDITIVE, True)
        m.uv("Uv0")
        disc = "float a = 1.0 - smoothstep(0.35, 1.0, length(Uv0 * 2.0 - 1.0));\n"
        if lit:
            lighting = getattr(unreal, "TranslucencyLightingMode", None)
            if lighting is not None:
                m.optional(m.m, "translucency_lighting_mode", lighting.TLM_VOLUMETRIC_NON_DIRECTIONAL)
            m.out(m.custom("opacite", disc + "return a * {};".format(num(spec["alpha"])), F1), MP.MP_OPACITY)
            m.out(m.custom("couleur", "return {};".format(f3(spec["color"])), F3), MP.MP_BASE_COLOR)
        else:
            m.out(m.custom("lumiere", disc + "return {} * {} * a;".format(f3(spec["color"]), num(look.EFFECTS["spark_nits"])), F3), MP.MP_EMISSIVE_COLOR)
        m.uv("Uv1", 1).uv("Uv2", 2).arena_position().time().add("Rnd", m.node(unreal.MaterialExpressionPerInstanceRandom))
        for pin, axis in (("CamRight", (1.0, 0.0, 0.0, 0.0)), ("CamUp", (0.0, 1.0, 0.0, 0.0))):
            c = m.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*axis))
            t = m.node(unreal.MaterialExpressionTransform, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_VIEW,
                       transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
            mel.connect_material_expressions(c, "", t, "")
            m.add(pin, t)
        m.out(m.custom("depliage", MOTES + moves[slot] + "return (offset + (CamRight * corner.x + CamUp * corner.y) * s * 0.5) * 100.0;", F3),
              MP.MP_WORLD_POSITION_OFFSET)
        instance(slot, m.done(nanite=False))


def sun_direction(rotation_deg):
    """Direction VERS la lune, repère de Godot."""
    rx, ry = math.radians(rotation_deg[0]), math.radians(rotation_deg[1])
    return (math.cos(rx) * math.sin(ry), -math.sin(rx), math.cos(rx) * math.cos(ry))


def build_sky(arena, render):
    """Ciel de nuit couvert, peint : fonderie_ciel.gdshader + relief des nuages. Le brouillard de l'horizon est calculé ici
    (le brouillard du moteur s'arrête avant le dôme : FBSArenaRenderCalibration::FogCutoffM)."""
    sk, S, light = arena["sky"], look.SKY, arena["lighting_peint"]
    sun = sun_direction((light["moon_rotation_deg"][0], render.get("moon_yaw_deg", light["moon_rotation_deg"][1])))
    flat = math.hypot(sun[0], sun[2])
    m = unlit("M_FonderieKit_Ciel", None, True)
    m.optional(m.m, "is_sky", True)
    m.add("CamVec", m.node(unreal.MaterialExpressionCameraVectorWS)).time().scalar("Nuit", 1.0)   # 1 = jour, baissé par Nuit Néon
    m.out(m.custom("lumiere", """
struct FFonderieCiel
{{
    float hash(float2 p) {{ return frac(sin(p.x * 41.37 + p.y * 289.13) * 16743.17); }}
    float nz(float2 p)
    {{
        float2 i = floor(p);
        float2 f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(hash(i), hash(i + float2(1, 0)), f.x), lerp(hash(i + float2(0, 1)), hash(i + float2(1, 1)), f.x), f.y);
    }}
    float fbm(float2 p)
    {{
        // bruit et bourrelets (|2 b - 1| : creux fins, dômes pleins), chaque octave tournée pour ne pas voir la grille
        float s = 0.0;
        float a = 0.5;
        for (int o = 0; o < 6; ++o)
        {{
            float b = nz(p);
            s += a * lerp(b, abs(b * 2.0 - 1.0), {puff});
            p = float2(p.x * 1.62 - p.y * 1.21, p.x * 1.21 + p.y * 1.62) + 3.7;
            a *= {rough};
        }}
        return s;
    }}
}};
FFonderieCiel ciel;
float3 V = -normalize(CamVec);
float3 d = float3(V.y, V.z, -V.x);
float3 Sun = {sun};
float alt = d.y;
float veil = smoothstep(-0.01, 0.12, alt);
float3 col = lerp({horizon}, {zenith}, smoothstep(-0.02, 0.55, alt));
col = lerp(col, {ground}, 1.0 - smoothstep(-0.15, 0.0, alt));
float2 q = d.xz / max(alt + {flatten}, 0.04) * {scale} + float2({offset}, {offset} * 0.37) + float2(TimeS * 0.004, TimeS * 0.0015);
q = float2(dot(q, float2({wc}, {ws})) / {stretch}, dot(q, float2(-{ws}, {wc})));   // le vent étire les bancs
q += (float2(ciel.nz(q * 0.9 + 4.0), ciel.nz(q * 0.9 + 9.0)) - 0.5) * {warp};
float n = ciel.fbm(q);
float n2 = ciel.fbm(q * 2.3 + 11.0);
float body = n * (1.1 - {erode}) + n2 * {erode};
float c = smoothstep({thr}, {thr} + {soft}, body);
float toward = max(dot(d, Sun), 0.0);
c *= 1.0 - {clear} * smoothstep(0.96593, 0.99863, toward + (n - 0.5) * 0.03);
float relief = saturate((n - ciel.fbm(q + float2(({sx} * {wc} + {sz} * {ws}) / {stretch}, {sz} * {wc} - {sx} * {ws}))) * {relief} + 0.5);
float belly = smoothstep({thr} + {belly0}, {thr} + {belly1}, body);   // nuage épais : ventre sombre
float lit = saturate((0.15 + 0.85 * relief) * (1.0 - {belly2} * belly) * {lit} + pow(toward, 4.0) * 0.4);
col = lerp(col, lerp({dark}, {bright}, lit), c * veil) * {gain};
col += {glow} * {strength} * (pow(toward, 420.0) * 1.1 + pow(toward, 24.0) * 0.8 + pow(toward, 5.0) * 0.25) * (1.0 - c * 0.5) * veil;
// liseré : bords minces des nuages traversés par la lune ; disque voilé, mers sombres
col += {bright} * {edge} * 4.0 * c * (1.0 - c) * (0.25 + toward * toward * toward) * veil;
float mr = length(cross(d, Sun)) / {moon_sin};
if (toward > 0.9 && mr < 1.0)
{{
    float seas = smoothstep(0.42, 0.62, ciel.nz(d.xy * 75.0) * 0.65 + ciel.nz(d.xy * 170.0) * 0.35);
    col += {moon} * (1.0 - smoothstep(0.93, 1.0, mr)) * (1.0 - 0.72 * seas) * (1.0 - 0.35 * mr * mr * mr * mr) * (1.0 - 0.85 * c);
}}
// brouillard de hauteur jusqu'au dôme
float k = {fall} * alt * {far};
float h = abs(k) < 0.001 ? 0.6931 : (1.0 - exp2(-clamp(k, -30.0, 60.0))) / k;
float clear = exp2(-{dens} * exp2(-{fall} * 3.0) * h);
return max(lerp({fog}, col, clear), 0.0) * Nuit;
""".format(sun=f3(sun), horizon=f3(sk["horizon"]), zenith=f3(sk["zenith"]), ground=f3(sk["ground"]), flatten=num(S["flatten"]),
           wc=num(math.cos(math.radians(S["wind_deg"]))), ws=num(math.sin(math.radians(S["wind_deg"]))), stretch=num(S["stretch"]), erode=num(S["erode"]),
           scale=num(sk["cloud_scale"] * S["scale"]), offset=num(sk["cloud_offset"]), warp=num(S["warp"]), thr=num(S["cut"] - sk["cover"] * 0.3), puff=num(S["puff"]), rough=num(S["rough"]),
           belly0=num(S["belly"][0]), belly1=num(S["belly"][1]), belly2=num(S["belly"][2]),
           gain=num(S["gain"]), soft=num(sk["cover_softness"] * S["soft"]), sx=num(sun[0] / flat * 0.22), sz=num(sun[2] / flat * 0.22), relief=num(S["relief"]), lit=num(S["lit"]),
           dark=f3(sk["cloud_dark"]), bright=f3(sk["cloud_lit"]), glow=f3(sk["sun_glow"]), strength=num(sk["sun_strength"]), clear=num(S["moon_clear"]), edge=num(S["edge"]), moon_sin=num(math.sin(math.radians(S["moon_deg"]))),
           moon=f3(tuple(c * S["moon_nits"] for c in rgb(light["moon_color"]))),
           fall=num(render["fog_height_falloff"] * 0.1), far=num(render["fog_sky_distance_m"]),
           dens=num(light["fog_density"] * render["fog_density_scale"] * 0.1 * render["fog_sky_distance_m"]), fog=f3(render["fog_color"])), F3),
        MP.MP_EMISSIVE_COLOR)
    instance("Ciel", m.done(nanite=False))


def build_grade(profile, render):
    """Courbe `s_stops` du jeu Godot sur l'image affichée, dosée par grade_curve (arena_render.json)."""
    m = Mat("M_FonderieKit_Etalonnage", material_domain=unreal.MaterialDomain.MD_POST_PROCESS)
    places = unreal.BlendableLocation
    place = getattr(places, "BL_SCENE_COLOR_AFTER_TONEMAPPING", None) or getattr(places, "BL_AFTER_TONEMAPPING", None)
    if place is None:
        report["errors"].append("étalonnage : emplacement après la courbe du film introuvable")
    else:
        m.m.set_editor_property("blendable_location", place)
    m.add("Scene", m.node(unreal.MaterialExpressionSceneTexture, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0), "Color")
    stops = [(s[0], tuple(int(s[1][i:i + 2], 16) / 255.0 for i in (1, 3, 5))) for s in profile["s_stops"]]
    lines = ["float3 c = saturate(Scene.rgb);", "float3 o = {};".format(f3(stops[0][1]))]
    for (p0, _), (p1, value) in zip(stops, stops[1:]):
        lines.append("o = lerp(o, {}, saturate((c - {}) / {}));".format(f3(value), num(p0), num(p1 - p0)))
    lines.append("return lerp(c, o, {});".format(num(render["grade_curve"])))
    m.out(m.custom("courbe", "\n".join(lines), F3), MP.MP_EMISSIVE_COLOR)
    mel.recompile_material(m.m)
    eal.save_loaded_asset(m.m)
    instance("Etalonnage", m.m)


# --------------------------------------------------------------------------------------------------------------------
# Modules
# --------------------------------------------------------------------------------------------------------------------
def build_modules():
    with open(os.path.join(SOURCES, "kit_fonderie.json"), encoding="utf-8") as f:
        kit = json.load(f)
    glb = os.path.join(tempfile.mkdtemp(prefix="fonderie_"), "kit_fonderie.glb")
    with gzip.open(os.path.join(SOURCES, "kit_fonderie.glb.gz")) as src, open(glb, "wb") as dst:
        dst.write(src.read())
    staging = ROOT + "/Import"
    for path in eal.list_assets(ROOT, recursive=True, include_folder=False) if eal.does_directory_exist(ROOT) else []:
        name = path.split(".")[0]
        if name.startswith(staging + "/") or name.split("/")[-1].startswith("SM_Fonderie_"):
            eal.delete_asset(name)
    import_file(glb, staging, "kit_fonderie")
    meshes = {}
    for path in eal.list_assets(staging, recursive=True, include_folder=False):
        asset = unreal.load_asset(path.split(".")[0])
        if isinstance(asset, unreal.StaticMesh):
            meshes[asset.get_name().lower()] = asset
    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for module, spec in kit["modules"].items():
        found = meshes.get(module)
        if found is None:   # préfixe ajouté par l'import
            ends = [a for key, a in meshes.items() if key.endswith("_" + module)]
            found = ends[0] if len(ends) == 1 else None
        if found is None:
            report["errors"].append("module {} introuvable après import (importés : {})".format(module, sorted(meshes)))
            continue
        target = "{}/SM_Fonderie_{}".format(ROOT, module)
        eal.rename_asset(found.get_path_name().split(".")[0], target)
        mesh = unreal.load_asset(target)
        dress(mesh, module, spec, sms)
        box = mesh.get_bounding_box()
        size = [box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z]
        # dress agrandit exprès la boîte des escarbilles : la marge posée ne compte pas dans la taille du module
        more, less = (mesh.get_editor_property(p) for p in ("positive_bounds_extension", "negative_bounds_extension"))
        size = [s - e for s, e in zip(size, (more.x + less.x, more.y + less.y, more.z + less.z))]
        report["modules"][module] = [round(v, 1) for v in size]
        # repère attendu : X = x, Y = z, Z = y du module, en cm. Un import qui tourne ou change l'échelle se voit ici.
        lo, hi = spec["box"]
        want = [(hi[a] - lo[a]) * 100.0 for a in (0, 2, 1)]
        if any(abs(a - b) > max(4.0, 0.02 * b) for a, b in zip(size, want)):
            report["errors"].append("module {} : {} cm au lieu de {}, axe ou échelle de l'import changés".format(
                module, report["modules"][module], [round(v, 1) for v in want]))
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)


def dress(mesh, module, spec, sms):
    """Matières par nom d'emplacement, UV en pleine précision (masques), Nanite sauf pour les effets."""
    slots = [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("static_materials")]
    for i, slot in enumerate(slots):
        # l'import peut suffixer le nom (« Pierre_0 ») : on prend le plus long nom connu qui le commence
        known = [m for m in spec["materials"] if slot == m or slot.startswith(m + "_") or slot.endswith("_" + m)]
        slot = max(known, key=len) if known else (spec["materials"][i] if len(slots) == len(spec["materials"]) else slot)
        mi = unreal.load_asset("{}/MI_FonderieKit_{}".format(ROOT, slot))
        if mi is None:
            report["errors"].append("module {} : matière {} inconnue".format(module, slot))
            continue
        mesh.set_material(i, mi)
    try:
        build = sms.get_lod_build_settings(mesh, 0)
        for key, value in (("use_full_precision_u_vs", True), ("generate_lightmap_u_vs", False), ("remove_degenerates", False),
                           ("recompute_normals", False)):
            build.set_editor_property(key, value)
        sms.set_lod_build_settings(mesh, 0, build)
    except Exception as error:
        report["warnings"].append("{} : réglages de construction non posés ({})".format(module, error))
    try:
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", module not in EFFECTS and module not in ("gueule",))
        mesh.set_editor_property("nanite_settings", nanite)
    except Exception as error:
        report["warnings"].append("{} : Nanite non réglé ({})".format(module, error))
    if module == "escarbilles":
        # le shader fait monter les grains à ≈ 7 m : boîte agrandie, sinon le feu entier disparaît au bord de l'écran
        mesh.set_editor_property("positive_bounds_extension", unreal.Vector(200.0, 200.0, 750.0))
        mesh.set_editor_property("negative_bounds_extension", unreal.Vector(200.0, 200.0, 0.0))


def build(arena, render, profile):
    """Tout construire ; rend le rapport (matières, modules, erreurs)."""
    tc = unreal.TextureCompressionSettings
    noise = texture(os.path.join(SOURCES, "bruit_fonderie.png"), ROOT, "T_FonderieKit_Bruit", False, tc.TC_VECTOR_DISPLACEMENTMAP)

    def surfaces():
        master = surface_master(noise, render)
        for slot, spec in look.SURFACES.items():
            surface_instance(slot, spec, master)

    steps = (("surfaces", surfaces), ("sol", lambda: build_floor(arena, noise)), ("émissifs", lambda: build_emissives(arena, render, noise)),
             ("effets", lambda: build_effects(arena, noise)), ("ciel", lambda: build_sky(arena, render)),
             ("étalonnage", lambda: build_grade(profile, render)), ("modules", build_modules))
    for label, step in steps:
        try:
            step()
        except Exception as error:   # une étape en échec n'empêche ni les suivantes ni le rapport
            report["errors"].append("kit, {} : {!r}".format(label, error))
    return report
