"""Matériaux PBR et carte de La Fonderie dans le projet Unreal (Python de l'éditeur Unreal).

Lancer (éditeur fermé), au choix :
  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/arena/build_fonderie.py" -unattended -stdout
  UnrealEditor.exe "<abs>/BestSlayer.uproject" -ExecutePythonScript="<abs>/unreal/tools/arena/build_fonderie.py"
    (la seconde forme ouvre l'éditeur ; le script le ferme à la fin)

Fait, sans rien demander :
 1. importe les textures CC0 du jeu Godot (assets/textures/pbr/<matière>/albedo|normal|rough|ao.jpg)
    dans /Game/BestSlayer/Textures/pbr/<matière>/ (même arborescence que BSAssetPaths) ;
 2. crée le matériau maître M_ArenaPBR (UV en mètres du monde, teinte, désaturation, rugosité, relief, AO)
    et le matériau lumineux M_ArenaEmissive ;
 3. crée les instances lues par ABSArenaActor (/Game/BestSlayer/Arena/Fonderie/MI_Fonderie_*), réglées d'après
    assets/data/arena_fonderie.json (teintes, tailles de motif, rugosité) et unreal/BestSlayer/Data/arena_render.json ;
 4. crée (ou refait) la carte /Game/BestSlayer/Maps/L_Fonderie : l'arène (ABSArenaActor) + un PlayerStart au centre.
Rapport : BestSlayer/Saved/arena-build.json
"""
import json
import os

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(TOOLS, "..", "..", ".."))
PROJECT = os.path.join(REPO, "unreal", "BestSlayer")
DATA = os.path.join(REPO, "assets", "data")
PBR = os.path.join(REPO, "assets", "textures", "pbr")
REPORT = os.path.join(PROJECT, "Saved", "arena-build.json")

TEX_ROOT = "/Game/BestSlayer/Textures/pbr"
MAT_ROOT = "/Game/BestSlayer/Arena/Materials"
INST_ROOT = "/Game/BestSlayer/Arena/Fonderie"
MAP_PATH = "/Game/BestSlayer/Maps/L_Fonderie"

tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
report = {"engine": unreal.SystemLibrary.get_engine_version(), "textures": [], "materials": [], "errors": []}


def srgb_to_linear(hex_color):
    h = hex_color.lstrip("#")
    out = []
    for i in (0, 2, 4):
        c = int(h[i:i + 2], 16) / 255.0
        out.append(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4)
    return unreal.LinearColor(out[0], out[1], out[2], 1.0)


def dir_name(res_dir):
    """res://assets/textures/pbr/sol_dalles_chateau/ → sol_dalles_chateau"""
    return res_dir.rstrip("/").split("/")[-1]


# --------------------------------------------------------------------------------------------------------------------
# 1. Textures
# --------------------------------------------------------------------------------------------------------------------
TEX_KINDS = {
    "albedo": {"srgb": True, "compression": unreal.TextureCompressionSettings.TC_DEFAULT},
    "normal": {"srgb": False, "compression": unreal.TextureCompressionSettings.TC_NORMALMAP},
    "rough": {"srgb": False, "compression": unreal.TextureCompressionSettings.TC_GRAYSCALE},
    "ao": {"srgb": False, "compression": unreal.TextureCompressionSettings.TC_GRAYSCALE},
}


def import_textures(material_dir):
    dest = "{}/{}".format(TEX_ROOT, material_dir)
    textures = {}
    for kind, settings in TEX_KINDS.items():
        source = os.path.join(PBR, material_dir, kind + ".jpg")
        if not os.path.exists(source):
            report["errors"].append("texture absente : " + source)
            continue
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", source)
        task.set_editor_property("destination_path", dest)
        task.set_editor_property("destination_name", kind)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        tools.import_asset_tasks([task])
        tex = unreal.load_asset("{}/{}".format(dest, kind))
        if tex is None:
            report["errors"].append("import en échec : " + source)
            continue
        tex.set_editor_property("srgb", settings["srgb"])
        tex.set_editor_property("compression_settings", settings["compression"])
        if kind == "normal":
            # textures CC0 au format OpenGL (Y+) comme Godot ; Unreal attend DirectX (Y-)
            tex.set_editor_property("flip_green_channel", True)
        eal.save_loaded_asset(tex)
        textures[kind] = tex
        report["textures"].append(tex.get_path_name())
    return textures


# --------------------------------------------------------------------------------------------------------------------
# 2. Matériaux maîtres
# --------------------------------------------------------------------------------------------------------------------
def fresh_material(name):
    path = "{}/{}".format(MAT_ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, MAT_ROOT, unreal.Material, unreal.MaterialFactoryNew())


def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def scalar(mat, name, value, x, y):
    e = expr(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    return e


def vector_rgb(mat, name, color, x, y):
    e = expr(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", color)
    mask = expr(mat, unreal.MaterialExpressionComponentMask, x + 200, y)
    for c in ("r", "g", "b"):
        mask.set_editor_property(c, True)
    mask.set_editor_property("a", False)
    mel.connect_material_expressions(e, "", mask, "")
    return mask


def tex_param(mat, name, texture, sampler, uv, x, y):
    e = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("texture", texture)
    e.set_editor_property("sampler_type", sampler)
    mel.connect_material_expressions(uv, "", e, "UVs")
    return e


def lerp(mat, a, a_out, b, b_out, alpha, alpha_out, x, y):
    e = expr(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    mel.connect_material_expressions(a, a_out, e, "A")
    mel.connect_material_expressions(b, b_out, e, "B")
    mel.connect_material_expressions(alpha, alpha_out, e, "Alpha")
    return e


def multiply(mat, a, a_out, b, b_out, x, y):
    e = expr(mat, unreal.MaterialExpressionMultiply, x, y)
    mel.connect_material_expressions(a, a_out, e, "A")
    mel.connect_material_expressions(b, b_out, e, "B")
    return e


def constant(mat, value, x, y):
    e = expr(mat, unreal.MaterialExpressionConstant, x, y)
    e.set_editor_property("r", value)
    return e


def build_pbr_master(defaults):
    """UV = coordonnées en mètres du monde (posées par ABSArenaActor) × Echelle (= 1 / taille du motif en m)."""
    mat = fresh_material("M_ArenaPBR")
    uv0 = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    echelle = scalar(mat, "Echelle", 1.0 / 6.0, -1400, 120)
    uv = multiply(mat, uv0, "", echelle, "", -1200, 40)

    albedo = tex_param(mat, "Albedo", defaults["albedo"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, uv, -1000, -400)
    normal = tex_param(mat, "Normale", defaults["normal"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, uv, -1000, 0)
    rough = tex_param(mat, "Rugosite", defaults["rough"], unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, uv, -1000, 300)
    ao = tex_param(mat, "AO", defaults["ao"], unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, uv, -1000, 600)

    # couleur : albédo désaturé (DA : grandes surfaces désaturées) × teinte × valeur
    desat = expr(mat, unreal.MaterialExpressionDesaturation, -700, -400)
    mel.connect_material_expressions(albedo, "RGB", desat, "")
    mel.connect_material_expressions(scalar(mat, "Desaturation", 0.8, -900, -250), "", desat, "Fraction")
    tint = vector_rgb(mat, "Teinte", unreal.LinearColor(1, 1, 1, 1), -900, -600)
    colored = multiply(mat, desat, "", tint, "", -500, -450)
    base = multiply(mat, colored, "", scalar(mat, "Valeur", 1.0, -700, -200), "", -300, -400)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    flat = expr(mat, unreal.MaterialExpressionConstant3Vector, -700, 80)
    flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
    nrm = lerp(mat, flat, "", normal, "RGB", scalar(mat, "Relief", 1.0, -700, 160), "", -400, 40)
    mel.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)

    rgh = lerp(mat, scalar(mat, "RugositeMin", 0.6, -700, 260), "", scalar(mat, "RugositeMax", 0.95, -700, 340), "",
               rough, "R", -400, 300)
    mel.connect_material_property(rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

    occ = lerp(mat, constant(mat, 1.0, -700, 560), "", ao, "R", scalar(mat, "ForceAO", 1.0, -700, 640), "", -400, 600)
    mel.connect_material_property(occ, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    mel.connect_material_property(scalar(mat, "Metal", 0.0, -400, 800), "", unreal.MaterialProperty.MP_METALLIC)

    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())
    return mat


def build_emissive_master():
    """Braises et métal en fusion : couleur × intensité (nits), lente respiration (pas de clignotement)."""
    mat = fresh_material("M_ArenaEmissive")
    color = vector_rgb(mat, "Couleur", unreal.LinearColor(1.0, 0.3, 0.05, 1), -900, 0)
    intensity = scalar(mat, "Intensite", 40.0, -900, 150)
    time = expr(mat, unreal.MaterialExpressionTime, -1100, 300)
    speed = multiply(mat, time, "", scalar(mat, "Respiration", 1.3, -1100, 400), "", -900, 300)
    sine = expr(mat, unreal.MaterialExpressionSine, -700, 300)
    mel.connect_material_expressions(speed, "", sine, "")
    amp = multiply(mat, sine, "", constant(mat, 0.12, -700, 400), "", -500, 300)
    breathe = expr(mat, unreal.MaterialExpressionAdd, -350, 300)
    mel.connect_material_expressions(amp, "", breathe, "A")
    mel.connect_material_expressions(constant(mat, 0.88, -500, 420), "", breathe, "B")
    lit = multiply(mat, color, "", intensity, "", -600, 50)
    emissive = multiply(mat, lit, "", breathe, "", -200, 100)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    black = expr(mat, unreal.MaterialExpressionConstant3Vector, -400, -150)
    black.set_editor_property("constant", unreal.LinearColor(0.02, 0.015, 0.01, 1))
    mel.connect_material_property(black, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(constant(mat, 0.6, -400, 500), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    report["materials"].append(mat.get_path_name())
    return mat


# --------------------------------------------------------------------------------------------------------------------
# 3. Instances de la Fonderie
# --------------------------------------------------------------------------------------------------------------------
def instance(name, parent, scalars=None, vectors=None, textures=None):
    path = "{}/{}".format(INST_ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = tools.create_asset(name, INST_ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    scalars = dict(scalars or {})
    if textures is not None and parent.get_name() == "M_ArenaPBR" and "AO" not in textures:
        # matière sans carte AO (métaux) : pas d'occlusion, sinon l'AO du sol (texture par défaut) s'y imprimerait
        scalars["ForceAO"] = 0.0
    for k, v in scalars.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, float(v))
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, v)
    for k, v in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(mi, k, v)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    report["materials"].append(mi.get_path_name())
    return mi


def pbr_textures(tex):
    """Seules les cartes présentes : certaines matières CC0 n'ont pas d'AO (metal_plaques_rouille, porte_fer_forge)."""
    names = {"albedo": "Albedo", "normal": "Normale", "rough": "Rugosite", "ao": "AO"}
    return {param: tex[kind] for kind, param in names.items() if kind in tex}


def build_instances(arena, render, pbr, emissive):
    floor = arena["floor"]
    relief = arena["relief"]
    stone = relief["stone"]["scan"]
    scans = relief["scans"]
    islands = arena["islands"]

    loaded = {}

    def tex(res_dir):
        d = dir_name(res_dir)
        if d not in loaded:
            loaded[d] = import_textures(d)
        return loaded[d]

    # Sol : dalles de château, teinte froide, valeur basse (centre sombre et mat)
    t = tex(floor["stone"])
    instance("MI_Fonderie_Sol", pbr,
             {"Echelle": 1.0 / floor["stone_m"], "Desaturation": 1.0 - floor["saturation"], "Valeur": floor["value"],
              "RugositeMin": floor["rough_min"], "RugositeMax": floor["rough_max"], "Relief": floor["stone_normal_strength"],
              "ForceAO": floor["ao_strength"], "Metal": 0.0},
             {"Teinte": srgb_to_linear(floor["tint"])}, pbr_textures(t))

    # Pierre des arcades : scan ramené à sa moyenne (scan_mean) puis teinté (scan_tint), comme stone_relief.gd
    t = tex(stone["dir"])
    instance("MI_Fonderie_Pierre", pbr,
             {"Echelle": 1.0 / stone["scan_tile_m"], "Desaturation": 1.0 - stone["scan_saturation"],
              "Valeur": stone["scan_contrast"] / max(stone["scan_mean"], 0.01), "Relief": stone["scan_normal_strength"],
              "ForceAO": stone["scan_ao_strength"], "RugositeMin": 0.7, "RugositeMax": 0.98, "Metal": 0.0},
             {"Teinte": srgb_to_linear(stone["scan_tint"])}, pbr_textures(t))

    # Fond des alcôves : pierre de château, couleur de fond (alcoves.back_color)
    dark = scans["dark"]
    t = tex(dark["dir"])
    instance("MI_Fonderie_PierreSombre", pbr,
             {"Echelle": 1.0 / dark["tile_m"], "Desaturation": 0.85, "Valeur": 1.0 / max(dark["mean"], 0.01),
              "Relief": dark["normal"], "RugositeMin": arena["alcoves"]["back_roughness"] - 0.1,
              "RugositeMax": arena["alcoves"]["back_roughness"], "Metal": 0.0},
             {"Teinte": srgb_to_linear(arena["alcoves"]["back_color"])}, pbr_textures(t))

    # Fer rouillé : plaques rouillées, teinte grise des îlots (islands.metal_tint) ; la rouille reste peu saturée
    rust = scans["rust"]
    t = tex(rust["dir"])
    instance("MI_Fonderie_Rouille", pbr,
             {"Echelle": 1.0 / rust["tile_m"], "Desaturation": 0.45, "Valeur": 0.33 / max(rust["mean"], 0.01),
              "Relief": 1.0, "RugositeMin": 0.55, "RugositeMax": 0.92, "Metal": islands["metal_metallic"]},
             {"Teinte": srgb_to_linear(islands["metal_tint"])}, pbr_textures(t))

    # Acier forgé : porte de fer, métal sombre
    steel = scans["steel"]
    t = tex(steel["dir"])
    instance("MI_Fonderie_Acier", pbr,
             {"Echelle": 1.0 / steel["tile_m"], "Desaturation": 0.7, "Valeur": 0.12 / max(steel["mean"], 0.01),
              "Relief": steel["normal"], "RugositeMin": 0.35, "RugositeMax": 0.75, "Metal": floor["metal_metallic"]},
             {"Teinte": srgb_to_linear(floor["metal_tint"])}, pbr_textures(t))

    forges = arena["forges"]
    instance("MI_Fonderie_Braise", emissive, {"Intensite": render["ember_emissive"], "Respiration": 1.3},
             {"Couleur": srgb_to_linear(forges["ember_color"])})
    instance("MI_Fonderie_Fusion", emissive, {"Intensite": render["molten_emissive"], "Respiration": 0.6},
             {"Couleur": srgb_to_linear(forges["furnace"]["mouth_color"])})


# --------------------------------------------------------------------------------------------------------------------
# 4. Carte
# --------------------------------------------------------------------------------------------------------------------
def build_map(arena_data):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(MAP_PATH):
        les.load_level(MAP_PATH)
        for actor in eas.get_all_level_actors():
            if isinstance(actor, (unreal.BSArenaActor, unreal.PlayerStart, unreal.TargetPoint, unreal.NavMeshBoundsVolume)):
                eas.destroy_actor(actor)
    else:
        les.new_level(MAP_PATH)
    arena = eas.spawn_actor_from_class(unreal.BSArenaActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    arena.set_actor_label("Fonderie")
    start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 100), unreal.Rotator(0, 0, 0))
    start.set_actor_label("DepartHeros")
    # Volume de navigation : sans lui, le mode « génération autour des invocateurs » ne crée aucune donnée de
    # navigation (validation en jeu : nav_present = false). Il borne la cour + 10 m ; l'invocateur de
    # ABSArenaActor décide toujours où les tuiles sont construites.
    reach_cm = (arena_data["half"] + 10.0) * 100.0
    nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    nav.set_actor_label("NavigationCour")
    half_extent = nav.get_actor_bounds(False)[1]  # brosse cubique par défaut de la fabrique de volumes
    base = max(half_extent.x, 1.0)
    nav.set_actor_scale3d(unreal.Vector(reach_cm / base, reach_cm / base, 1000.0 / max(half_extent.z, 1.0)))
    report["nav_bounds_cm"] = [round(v, 1) for v in (nav.get_actor_bounds(False)[1].x, nav.get_actor_bounds(False)[1].y,
                                                     nav.get_actor_bounds(False)[1].z)]
    # porte de forge : point d'arrivée du boss (BossSpawnPoint de la boucle de vagues), tourné vers la cour
    door = arena.get_boss_door()
    point = eas.spawn_actor_from_class(unreal.TargetPoint, door.translation, door.rotation.rotator())
    point.set_actor_label("PorteBoss")
    point.tags = [unreal.Name("PorteBoss")]
    les.save_current_level()
    report["map"] = MAP_PATH


def main():
    arena = json.load(open(os.path.join(DATA, "arena_fonderie.json"), encoding="utf-8"))
    render = json.load(open(os.path.join(PROJECT, "Data", "arena_render.json"), encoding="utf-8"))
    floor_tex = import_textures(dir_name(arena["floor"]["stone"]))
    pbr = build_pbr_master(floor_tex)
    emissive = build_emissive_master()
    build_instances(arena, render, pbr, emissive)
    try:
        build_map(arena)
    except Exception as error:  # le rapport sort même si l'API des cartes a changé en 5.9
        report["errors"].append("carte : {}".format(error))
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : La Fonderie construite, rapport " + REPORT)


main()
# lancé avec -ExecutePythonScript (éditeur ouvert) : refermer l'éditeur une fois la carte enregistrée
if "executepythonscript" in unreal.SystemLibrary.get_command_line().lower():
    unreal.SystemLibrary.quit_editor()
