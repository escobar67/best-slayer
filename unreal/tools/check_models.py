"""Contrôle sans Unreal la cohérence des modèles (tests cloud, module « modeles ») : models.json ↔ presentation.json ↔
JSON du jeu ↔ GLB du dépôt. Sort en erreur (code 1) au premier écart listé.

- chaque modèle de presentation.json a son entrée dans models.json (même path, même tag) ;
- échelle : value_at_export de models.json = valeur lue aujourd'hui dans les JSON du jeu (heroes/<id>.json >
  stature.scale, bosses.json > <boss>.model.scale), et = scale de repli de presentation.json ;
- source : le GLB (ou la scène Godot exportée) existe dans assets/models/ ;
- GLB du dépôt (boss, ennemis, accessoires) : tous les required_clips sont dans le fichier ;
- héros : chaque clip de hero_clips est dans required_clips (donc vérifié à l'import), le script d'export existe ;
- accessoires : chaque props d'un modèle de presentation.json désigne un modèle de models.json.
Usage : python3 unreal/tools/check_models.py
"""
import json
import os
import sys

from glb_webp_to_png import read_glb

TOOLS = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(TOOLS, "..", ".."))
DATA = os.path.join(REPO, "assets", "data")


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def res_path(res):
    return os.path.join(REPO, res.replace("res://", "", 1))


def game_scale_now(model):
    ref = model.get("game_scale", {})
    source, key = ref.get("file", ""), ref.get("key", "")
    if source.startswith("heroes/") and key == "stature.scale":
        return float(load(os.path.join(DATA, source)).get("stature", {}).get("scale", 1.0))
    if source == "bosses.json" and key.endswith(".model.scale"):
        boss = key.split(".")[0]
        return float(load(os.path.join(DATA, "bosses.json"))[boss]["model"]["scale"])
    return None


def clip_names(glb_path):
    gltf, _ = read_glb(glb_path)
    return {a.get("name", "") for a in gltf.get("animations", [])}


def hero_clip_values(clips):
    for key, value in clips.items():
        if key in ("hold_from", "run_speed_ref_ms", "hold_s") or key.startswith("_"):
            continue
        for clip in value if isinstance(value, list) else [value]:
            if isinstance(clip, str) and clip:
                yield key, clip


def main():
    errors = []
    models = {m["id"]: m for m in load(os.path.join(TOOLS, "models.json"))["models"]}
    presentation = load(os.path.join(TOOLS, "..", "BestSlayer", "Data", "presentation.json"))["models"]

    for mid, entry in presentation.items():
        if mid.startswith("_"):
            continue
        model = models.get(mid)
        if model is None:
            errors.append("presentation.json > {} : absent de models.json".format(mid))
            continue
        if entry.get("path") != model["path"]:
            errors.append("{} : path {} ≠ models.json {}".format(mid, entry.get("path"), model["path"]))
        tag = model.get("tag") or mid.capitalize()
        if entry.get("tag") != tag:
            errors.append("{} : tag {} ≠ {} (import_models.py nomme SK_<tag>)".format(mid, entry.get("tag"), tag))
        now = game_scale_now(model)
        if now is not None:
            if abs(now - model["game_scale"]["value_at_export"]) > 1e-6:
                errors.append("{} : échelle du jeu {} ≠ value_at_export {}".format(mid, now, model["game_scale"]["value_at_export"]))
            if "scale" in entry and abs(now - float(entry["scale"])) > 1e-6:
                errors.append("{} : scale de repli {} ≠ échelle du jeu {}".format(mid, entry["scale"], now))
        for key, clip in hero_clip_values(entry.get("hero_clips", {})):
            if clip not in model.get("required_clips", []):
                errors.append("{} > hero_clips > {} : {} absent de required_clips".format(mid, key, clip))
        props = entry.get("props", {})
        targets = [props["model"]] if "model" in props else [v for k, v in props.items() if not k.startswith("_")]
        for target in targets:
            if target not in models:
                errors.append("{} > props : {} absent de models.json".format(mid, target))

    for mid, model in models.items():
        if model.get("source") == "godot_export":
            if not os.path.exists(res_path(model["godot_scene"])):
                errors.append("{} : scène {} introuvable".format(mid, model["godot_scene"]))
            script = model.get("godot_script", "unreal/tools/export_fantassin_glb.gd")
            if not os.path.exists(os.path.join(REPO, script)):
                errors.append("{} : script d'export {} introuvable".format(mid, script))
            continue
        glb = os.path.join(REPO, "assets", "models", model["path"] + ".glb")
        if not os.path.exists(glb):
            errors.append("{} : {} introuvable".format(mid, glb))
            continue
        if model.get("required_clips"):
            have = clip_names(glb)
            missing = [c for c in model["required_clips"] if c not in have]
            if missing:
                errors.append("{} : clips absents du GLB : {}".format(mid, ", ".join(missing)))

    for line in errors:
        print("ÉCHEC   modèles : " + line)
    print("modèles : {} entrées models.json, {} écart(s)".format(len(models), len(errors)))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
