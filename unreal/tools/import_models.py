"""Import des modèles de la mini-version dans le projet Unreal, avec contrôles (Python de l'éditeur Unreal).

Lancer (éditeur fermé) :
  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/import_models.py" -unattended -stdout
Lit unreal/tools/models.json, importe chaque GLB de BestSlayer/SourceArt/ (préparés par prepare-models.ps1)
dans /Game/BestSlayer/Models/<dossier>/<nom>/, puis contrôle chaque modèle et écrit un rapport :
BestSlayer/Saved/import-modeles.json.

Contrôles (verdict « ok » / « a_verifier » par point, le jugement final reste à l'œil sur les captures) :
- echelle : hauteur du maillage (cm) = native_height_m × 100 à ±5 % (glTF en mètres → Unreal en cm) ;
- pivot : bas du maillage à z = 0 ± 2 cm (pieds sur le sol, rotation autour des pieds) ;
- clips : tous les required_clips présents (nom d'asset = nom du clip, préfixe éventuel retiré) ;
- textures : cartes de normales et de rugosité/métal en linéaire (sRGB coupé), couleur en sRGB ;
- materiaux : nombre de matériaux du maillage.
L'échelle du jeu (models.json > game_scale) n'est PAS appliquée à l'asset : le code l'applique au composant.
"""
import json
import os

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(TOOLS, "..", "BestSlayer"))
SOURCE_ART = os.path.join(PROJECT, "SourceArt")
REPORT = os.path.join(PROJECT, "Saved", "import-modeles.json")
HEIGHT_TOLERANCE = 0.05
PIVOT_TOLERANCE_CM = 2.0
LINEAR_HINTS = ("normal", "_rm", "_orm", "roughness", "metallic", "occlusion")


def is_linear(name):
    """Carte de données (normales, rugosité/métal, occlusion) d'après son nom."""
    name = name.lower()
    return any(h in name for h in LINEAR_HINTS) or name.endswith("_n")


def model_root(path):
    folder, name = os.path.split(path)
    return "/Game/BestSlayer/Models/{}/{}".format(folder, name)


def describe(asset):
    info = {"path": asset.get_path_name(), "class": asset.get_class().get_name(), "name": asset.get_name()}
    try:
        if isinstance(asset, unreal.SkeletalMesh):
            bounds = asset.get_bounds()
            ext, org = bounds.box_extent, bounds.origin
            info["size_cm"] = [round(ext.x * 2, 1), round(ext.y * 2, 1), round(ext.z * 2, 1)]
            info["min_z_cm"] = round(org.z - ext.z, 1)
            skeleton = asset.get_editor_property("skeleton")
            info["skeleton"] = skeleton.get_path_name() if skeleton else None
            info["materials"] = [str(m.get_editor_property("material_slot_name")) for m in asset.get_editor_property("materials")]
            physics = asset.get_editor_property("physics_asset")
            info["physics_asset"] = physics.get_path_name() if physics else None
        elif isinstance(asset, unreal.AnimSequence):
            info["length_s"] = round(asset.get_play_length(), 3)
        elif isinstance(asset, unreal.Texture2D):
            info["size"] = [asset.blueprint_get_size_x(), asset.blueprint_get_size_y()]
            info["srgb"] = bool(asset.get_editor_property("srgb"))
            info["compression"] = str(asset.get_editor_property("compression_settings"))
    except Exception as error:  # le rapport doit sortir même si une propriété a changé de nom en 5.9
        info["describe_error"] = str(error)
    return info


def gltf_pipelines():
    """Pipelines glTF du moteur, réglés en mémoire (l'asset du moteur n'est pas enregistré) : les morceaux d'un même
    squelette et les maillages accrochés aux os (épée, lames du Fantassin) forment UN SkeletalMesh, comme dans
    Godot. AssetImportTask garde DO_NOT_COMBINE en 5.9 : le Fantassin sortait en 2 SkeletalMesh + 1 StaticMesh."""
    assets = unreal.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    assets.get_editor_property("mesh_pipeline").set_editor_property(
        "combine_skeletal_meshes_behavior", unreal.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON)
    assets.get_editor_property("common_meshes_properties").set_editor_property(
        "convert_statics_in_bone_hierarchy_to_skeletals", True)
    pipelines = []
    for path in ("/Interchange/Pipelines/DefaultGLTFAssetsPipeline.DefaultGLTFAssetsPipeline",
                 "/Interchange/Pipelines/DefaultGLTFPipeline.DefaultGLTFPipeline"):
        soft = unreal.SoftObjectPath()
        soft.import_text(path)
        pipelines.append(soft)
    return pipelines


def import_glb(source, destination):
    # Réimport propre : les assets d'un import précédent (autre découpage, autres noms) ne doivent pas rester.
    if unreal.EditorAssetLibrary.does_directory_exist(destination):
        unreal.EditorAssetLibrary.delete_directory(destination)
    params = unreal.ImportAssetParameters()
    params.set_editor_property("is_automated", True)
    params.set_editor_property("replace_existing", True)
    params.set_editor_property("override_pipelines", gltf_pipelines())
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    manager.import_asset(destination, unreal.InterchangeManager.create_source_data(source), params)
    unreal.EditorAssetLibrary.save_directory(destination, only_if_is_dirty=False, recursive=True)


def fix_texture(info):
    """Cartes de données (normales, rugosité/métal) en linéaire : en sRGB elles faussent l'éclairage."""
    name = info["name"].lower()
    if info["class"] != "Texture2D" or not is_linear(name):
        return None
    texture = unreal.load_asset(info["path"])
    changed = []
    if texture.get_editor_property("srgb"):
        texture.set_editor_property("srgb", False)
        changed.append("srgb=False")
    if "normal" in name or name.endswith("_n"):
        if texture.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_NORMALMAP:
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            changed.append("TC_NORMALMAP")
    elif texture.get_editor_property("compression_settings") == unreal.TextureCompressionSettings.TC_DEFAULT:
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        changed.append("TC_MASKS")
    if changed:
        unreal.EditorAssetLibrary.save_loaded_asset(texture)
        info["srgb"] = bool(texture.get_editor_property("srgb"))
        info["compression"] = str(texture.get_editor_property("compression_settings"))
    return changed or None


def clip_name(asset_name, mesh_name, file_name=""):
    """Unreal préfixe le clip par le nom du maillage, ou (Interchange glTF 5.9) par le nom du fichier collé sans
    séparateur (« enm_tank_tripo_rigidle ») : on retire ces préfixes avant de comparer."""
    prefixes = [mesh_name + "_Anim_", mesh_name + "_", "Anim_"]
    if file_name:
        prefixes += [file_name + "_Anim_", file_name + "_", file_name]
    for prefix in prefixes:
        if asset_name.startswith(prefix):
            return asset_name[len(prefix):]
    return asset_name


def check(model, entry):
    checks = {}
    meshes = [a for a in entry["assets"] if a["class"] == "SkeletalMesh"]
    entry["skeletal_meshes"] = [m["name"] for m in meshes]
    if not meshes:
        checks["maillage"] = {"verdict": "a_verifier", "detail": "aucun SkeletalMesh importé"}
        return checks
    mesh = max(meshes, key=lambda m: m.get("size_cm", [0, 0, 0])[2])
    height = mesh.get("size_cm", [0, 0, 0])[2]
    expected = model["native_height_m"] * 100
    checks["echelle"] = {
        "verdict": "ok" if abs(height - expected) <= expected * HEIGHT_TOLERANCE else "a_verifier",
        "mesure_cm": height, "attendu_cm": round(expected, 1),
        "en_jeu_cm": round(height * model["game_scale"]["value_at_export"], 1),
    }
    min_z = mesh.get("min_z_cm", 999)
    checks["pivot"] = {"verdict": "ok" if abs(min_z) <= PIVOT_TOLERANCE_CM else "a_verifier", "bas_du_maillage_cm": min_z}
    clips = {clip_name(a["name"], mesh["name"], os.path.basename(model["path"])): a for a in entry["assets"] if a["class"] == "AnimSequence"}
    entry["animations"] = {k: v.get("length_s") for k, v in sorted(clips.items())}
    missing = [c for c in model.get("required_clips", []) if not any(k == c or k.endswith("_" + c) for k in clips)]
    checks["clips"] = {"verdict": "ok" if not missing else "a_verifier", "importes": len(clips), "manquants": missing}
    textures = [a for a in entry["assets"] if a["class"] == "Texture2D"]
    wrong = [t["name"] for t in textures if is_linear(t["name"]) and t.get("srgb")]
    checks["textures"] = {"verdict": "ok" if textures and not wrong else "a_verifier", "nombre": len(textures), "srgb_a_tort": wrong}
    checks["materiaux"] = {"verdict": "ok" if mesh.get("materials") else "a_verifier", "slots": mesh.get("materials")}
    checks["physique"] = {"verdict": "ok" if mesh.get("physics_asset") else "a_verifier", "asset": mesh.get("physics_asset")}
    return checks


def main():
    config = json.load(open(os.path.join(TOOLS, "models.json"), encoding="utf-8"))
    report = {"engine": unreal.SystemLibrary.get_engine_version(), "models": []}

    for model in config["models"]:
        source = os.path.join(SOURCE_ART, model["path"] + ".glb")
        destination = model_root(model["path"])
        entry = {"id": model["id"], "source": source, "destination": destination, "assets": []}
        if not os.path.exists(source):
            entry["error"] = "GLB introuvable (lancer prepare-models.ps1)"
            report["models"].append(entry)
            continue
        import_glb(source, destination)
        for path in unreal.EditorAssetLibrary.list_assets(destination, recursive=True, include_folder=False):
            asset = unreal.load_asset(str(path))
            if asset:
                entry["assets"].append(describe(asset))
        fixed = {}
        for info in entry["assets"]:
            change = fix_texture(info)
            if change:
                fixed[info["name"]] = change
        entry["textures_corrigees"] = fixed
        entry["checks"] = check(model, entry)
        entry["verdict"] = "ok" if all(c["verdict"] == "ok" for c in entry["checks"].values()) else "a_verifier"
        report["models"].append(entry)
        unreal.log("Best Slayer : {} importé ({} assets, {})".format(model["id"], len(entry["assets"]), entry["verdict"]))

    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : rapport d'import écrit dans " + REPORT)


main()
