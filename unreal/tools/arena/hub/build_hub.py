"""Matières du hub « Parvis des Astres » dans le projet Unreal (Python de l'éditeur Unreal, éditeur fermé).

  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/arena/hub/build_hub.py" -unattended -stdout

À lancer APRÈS build_fonderie.py, qui crée le matériau maître M_ArenaPBR (matin.ps1 -Retour respecte cet ordre).
Importe les cinq matières de Data/hub_materials.json dans /Game/BestSlayer/Textures/hub/ et crée leurs instances
/Game/BestSlayer/Arena/Hub/MI_Hub_*, lues par BSMenuHubActor.cpp. Sans elles, le hub garde ses teintes unies.
Rapport : BestSlayer/Saved/hub-build.json
"""
import json
import os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
PROJECT = os.path.join(REPO, "unreal", "BestSlayer")
CONFIG = os.path.join(PROJECT, "Data", "hub_materials.json")
REPORT = os.path.join(PROJECT, "Saved", "hub-build.json")
TEX_ROOT = "/Game/BestSlayer/Textures/hub"
INST_ROOT = "/Game/BestSlayer/Arena/Hub"
MASTER = "/Game/BestSlayer/Arena/Materials/M_ArenaPBR"

tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
report = {"materials": [], "errors": []}

# carte → (paramètre de M_ArenaPBR, sRGB, compression)
KINDS = {
    "albedo": ("Albedo", True, unreal.TextureCompressionSettings.TC_DEFAULT),
    "normal": ("Normale", False, unreal.TextureCompressionSettings.TC_NORMALMAP),
    "rough": ("Rugosite", False, unreal.TextureCompressionSettings.TC_GRAYSCALE),
    "ao": ("AO", False, unreal.TextureCompressionSettings.TC_GRAYSCALE),
}


def linear(hex_color):
    h = hex_color.lstrip("#")
    c = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    c = [v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in c]
    return unreal.LinearColor(c[0], c[1], c[2], 1.0)


def import_texture(source, dest, kind):
    _, srgb, compression = KINDS[kind]
    task = unreal.AssetImportTask()
    for key, value in {"filename": source, "destination_path": dest, "destination_name": kind, "automated": True,
                       "replace_existing": True, "save": False}.items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    tex = unreal.load_asset("{}/{}".format(dest, kind))
    if tex is None:
        report["errors"].append("import en échec : " + source)
        return None
    tex.set_editor_property("srgb", srgb)
    tex.set_editor_property("compression_settings", compression)
    if kind == "normal":
        # cartes OpenGL (Y+) ; Unreal attend DirectX (Y-)
        tex.set_editor_property("flip_green_channel", True)
    eal.save_loaded_asset(tex)
    return tex


def build(name, spec, master):
    path = "{}/{}".format(INST_ROOT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = tools.create_asset(name, INST_ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    folder = os.path.join(REPO, *spec["dossier"].split("/"))
    for kind, (param, _, _) in KINDS.items():
        source = os.path.join(folder, kind + ".jpg")
        if not os.path.exists(source):
            if kind != "ao" or spec["ao"] > 0.0:
                report["errors"].append("texture absente : " + source)
            continue
        tex = import_texture(source, "{}/{}".format(TEX_ROOT, spec.get("textures", name[len("MI_Hub_"):].lower())), kind)
        if tex is not None:
            mel.set_material_instance_texture_parameter_value(mi, param, tex)
    scalars = {"Echelle": 1.0 / spec["motif_m"], "Desaturation": spec["desaturation"], "Valeur": 1.0 / spec["moyenne"],
               "Relief": spec["relief"], "RugositeMin": spec["rugosite"][0], "RugositeMax": spec["rugosite"][1],
               "Metal": spec["metal"], "ForceAO": spec["ao"]}
    for key, value in scalars.items():
        mel.set_material_instance_scalar_parameter_value(mi, key, float(value))
    mel.set_material_instance_vector_parameter_value(mi, "Teinte", linear(spec["teinte"]))
    mel.set_material_instance_vector_parameter_value(mi, "Abime", unreal.LinearColor(*spec.get("abime", (0.0, 0.0)), 0.0, 0.0))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    report["materials"].append(mi.get_path_name())


def main():
    with open(CONFIG, encoding="utf-8") as f:
        config = json.load(f)
    master = unreal.load_asset(MASTER)
    if master is None:
        report["errors"].append(MASTER + " absent : lancer build_fonderie.py d'abord")
    else:
        for name, spec in config.items():
            if not name.startswith("_"):
                build(name, spec, master)
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=1)
    for error in report["errors"]:
        unreal.log_error("Hub : " + error)
    unreal.log("Hub : {} matières, {} erreur(s)".format(len(report["materials"]), len(report["errors"])))


main()
