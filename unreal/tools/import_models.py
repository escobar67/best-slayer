"""Import d'essai des modèles de la mini-version dans le projet Unreal (Python de l'éditeur Unreal).

Lancer (éditeur fermé) :
  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/import_models.py" -unattended -stdout
Lit unreal/tools/models.json, importe chaque GLB de BestSlayer/SourceArt/ (préparés par prepare-models.ps1)
dans /Game/BestSlayer/Models/<dossier>/<nom>/, puis écrit un rapport : BestSlayer/Saved/import-modeles.json
(assets créés, hauteur en cm, os, animations et leur durée, matériaux, textures).
"""
import json
import os

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(TOOLS, "..", "BestSlayer"))
SOURCE_ART = os.path.join(PROJECT, "SourceArt")
REPORT = os.path.join(PROJECT, "Saved", "import-modeles.json")


def describe(asset):
    info = {"path": asset.get_path_name(), "class": asset.get_class().get_name()}
    try:
        if isinstance(asset, unreal.SkeletalMesh):
            bounds = asset.get_bounds()
            info["extent_cm"] = [round(bounds.box_extent.x * 2, 1), round(bounds.box_extent.y * 2, 1), round(bounds.box_extent.z * 2, 1)]
            info["origin_cm"] = [round(bounds.origin.x, 1), round(bounds.origin.y, 1), round(bounds.origin.z, 1)]
            skeleton = asset.get_editor_property("skeleton")
            info["skeleton"] = skeleton.get_path_name() if skeleton else None
            info["materials"] = len(asset.get_editor_property("materials"))
        elif isinstance(asset, unreal.AnimSequence):
            info["length_s"] = round(asset.get_play_length(), 3)
        elif isinstance(asset, unreal.Texture2D):
            info["size"] = [asset.blueprint_get_size_x(), asset.blueprint_get_size_y()]
            info["srgb"] = asset.get_editor_property("srgb")
            info["compression"] = str(asset.get_editor_property("compression_settings"))
    except Exception as error:  # le rapport doit sortir même si une propriété a changé de nom en 5.9
        info["describe_error"] = str(error)
    return info


def main():
    config = json.load(open(os.path.join(TOOLS, "models.json"), encoding="utf-8"))
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    report = {"engine": unreal.SystemLibrary.get_engine_version(), "models": []}

    for model in config["models"]:
        source = os.path.join(SOURCE_ART, model["path"] + ".glb")
        folder, name = os.path.split(model["path"])
        destination = "/Game/BestSlayer/Models/{}/{}".format(folder, name)
        entry = {"id": model["id"], "source": source, "destination": destination, "assets": []}
        if not os.path.exists(source):
            entry["error"] = "GLB introuvable (lancer prepare-models.ps1)"
            report["models"].append(entry)
            continue

        task = unreal.AssetImportTask()
        task.set_editor_property("filename", source)
        task.set_editor_property("destination_path", destination)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        tools.import_asset_tasks([task])

        paths = list(task.get_editor_property("imported_object_paths") or [])
        if not paths:
            paths = [str(p) for p in unreal.EditorAssetLibrary.list_assets(destination, recursive=True, include_folder=False)]
        for path in paths:
            asset = unreal.load_asset(str(path))
            if asset:
                entry["assets"].append(describe(asset))

        meshes = [a for a in entry["assets"] if a["class"] == "SkeletalMesh"]
        entry["skeletal_meshes"] = len(meshes)
        entry["animations"] = sorted(a["path"].rsplit(".", 1)[-1] for a in entry["assets"] if a["class"] == "AnimSequence")
        entry["textures"] = sum(1 for a in entry["assets"] if a["class"] == "Texture2D")
        if meshes and model.get("expected_height_m"):
            height_cm = meshes[0].get("extent_cm", [0, 0, 0])[2]
            entry["height_check"] = {"expected_cm": model["expected_height_m"] * 100, "measured_cm": height_cm}
        report["models"].append(entry)
        unreal.log("Best Slayer : {} importé ({} assets)".format(model["id"], len(entry["assets"])))

    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : rapport d'import écrit dans " + REPORT)


main()
