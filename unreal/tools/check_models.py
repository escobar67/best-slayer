"""Contrôle sans Unreal la cohérence des modèles (tests cloud, module « modeles ») : models.json ↔ presentation.json ↔
JSON du jeu ↔ GLB du dépôt. Sort en erreur (code 1) au premier écart listé.

- chaque modèle de presentation.json a son entrée dans models.json (même path, même tag) ;
- échelle : value_at_export de models.json = valeur lue aujourd'hui dans les JSON du jeu (heroes/<id>.json >
  stature.scale, bosses.json > <boss>.model.scale), et = scale de repli de presentation.json ;
- source : le GLB (ou la scène Godot exportée) existe dans assets/models/ ;
- GLB du dépôt (boss, ennemis, accessoires) : tous les required_clips sont dans le fichier ;
- héros : chaque clip de hero_clips est dans required_clips (donc vérifié à l'import), le script d'export existe ;
- accessoires : chaque props d'un modèle de presentation.json désigne un modèle de models.json ;
- corps : capsule valide (rayon ≤ demi-hauteur) ; body.shape = forme du .tscn du jeu (type, tailles, centre) ;
- boss : bosses.json > <boss> > model > scene et > props = path des modèles de models.json ;
- GLB du dépôt : native_height_m et pivot_bottom_m mesurés à ±5 % / ±2 cm, parts = nœuds maillés du GLB.
Usage : python3 unreal/tools/check_models.py
"""
import json
import os
import re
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
    if source.startswith("heroes/") and key.startswith("orbit."):  # éclats de Sévère : orbit.size_first
        return float(load(os.path.join(DATA, source))["orbit"][key.split(".", 1)[1]])
    if source == "bosses.json" and key.endswith(".model.scale"):
        boss = key.split(".")[0]
        return float(load(os.path.join(DATA, "bosses.json"))[boss]["model"]["scale"])
    return None


def clip_names(glb_path):
    gltf, _ = read_glb(glb_path)
    return {a.get("name", "") for a in gltf.get("animations", [])}


def hero_clip_values(clips):
    for key, value in clips.items():
        if key in ("run_speed_ref_ms", "hold_s") or key.endswith("_from") or key.startswith("_"):
            continue
        for clip in value if isinstance(value, list) else [value]:
            if isinstance(clip, str) and clip:
                yield key, clip


def tscn_body(path):
    """Forme du CollisionShape3D posé sur la racine d'une scène .tscn : type, tailles, centre en hauteur (m)."""
    text = open(path, encoding="utf-8").read()
    node = re.search(r'\[node name="[^"]+" type="CollisionShape3D" parent="\."\]\n(.*?)(?:\n\n|\n\[)', text, re.S)
    if node is None:
        raise ValueError("aucun CollisionShape3D posé sur la racine de " + path)
    body = node.group(1)
    shape_id = re.search(r'shape = SubResource\("([^"]+)"\)', body).group(1)
    center = 0.0
    m = re.search(r"position = Vector3\(([^)]*)\)", body) or re.search(r"transform = Transform3D\(([^)]*)\)", body)
    if m:
        values = [float(v) for v in m.group(1).split(",")]
        center = values[1] if len(values) == 3 else values[10]
    sub = re.search(r'\[sub_resource type="(\w+)" id="%s"\]\n(.*?)(?:\n\n|\n\[|$)' % re.escape(shape_id), text, re.S)
    kind = {"BoxShape3D": "box", "CylinderShape3D": "cylinder", "CapsuleShape3D": "capsule"}.get(sub.group(1), sub.group(1))
    props = dict(re.findall(r"^(\w+) = (.+)$", sub.group(2), re.M))
    out = {"type": kind, "center_y": center}
    if "size" in props:
        out["size"] = [float(v) for v in re.search(r"\(([^)]*)\)", props["size"]).group(1).split(",")]
    for key in ("radius", "height"):
        if key in props:
            out[key] = float(props[key])
    return out


def glb_bounds(path):
    """(bas, haut) en m du corps du GLB (même calcul que import_models.py > body_bounds)."""
    sys.modules.setdefault("unreal", type(sys)("unreal"))
    namespace = {"__file__": os.path.join(TOOLS, "import_models.py")}
    source = open(os.path.join(TOOLS, "import_models.py"), encoding="utf-8").read().replace("\nmain()\n", "\n")
    exec(compile(source, "import_models.py", "exec"), namespace)  # noqa: S102 — fichier du dépôt, sans main()
    low, high = namespace["body_bounds"](path)
    return low / 100.0, high / 100.0


def glb_mesh_nodes(path):
    gltf, _ = read_glb(path)
    return {n.get("name") for n in gltf.get("nodes", []) if "mesh" in n}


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
        body = entry.get("body")
        if body:
            if body["radius"] > body["height"] / 2 + 1e-6:
                errors.append("{} : capsule invalide, rayon {} > demi-hauteur (ApplyBody en ferait une sphère)".format(mid, body["radius"]))
            shape = body.get("shape")
            if shape:
                try:
                    real = tscn_body(os.path.join(REPO, shape["from"]))
                except (OSError, ValueError, AttributeError) as error:
                    errors.append("{} > body.shape : {}".format(mid, error))
                    continue
                for key, value in real.items():
                    mine = shape.get(key)
                    same = mine == value if isinstance(value, str) else (
                        mine is not None and all(abs(a - b) < 1e-3 for a, b in zip(
                            mine if isinstance(mine, list) else [mine], value if isinstance(value, list) else [value])))
                    if not same:
                        errors.append("{} > body.shape.{} : {} ≠ {} dans {}".format(mid, key, mine, value, shape["from"]))
        props = entry.get("props", {})
        targets = [v for k, v in props.items() if not k.startswith("_")]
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
        if model.get("kind") == "static":
            missing = [p for p in model.get("parts", []) if p not in glb_mesh_nodes(glb)]
            if missing:
                errors.append("{} : parts sans maillage dans le GLB : {}".format(mid, ", ".join(missing)))
        elif "native_height_m" in model:
            low, high = glb_bounds(glb)
            bottom = float(model.get("pivot_bottom_m", 0.0))
            top = model["native_height_m"] + bottom
            if abs(low - bottom) > 0.02 or abs(high - top) > max(0.05 * model["native_height_m"], 0.02):
                errors.append("{} : GLB de {:.3f} à {:.3f} m, attendu {:.3f} à {:.3f} m".format(mid, low, high, bottom, top))
        if model.get("required_clips"):
            have = clip_names(glb)
            missing = [c for c in model["required_clips"] if c not in have]
            if missing:
                errors.append("{} : clips absents du GLB : {}".format(mid, ", ".join(missing)))

    bosses = load(os.path.join(DATA, "bosses.json"))
    by_path = {"res://assets/models/{}.glb".format(m["path"]): mid for mid, m in models.items() if m.get("source") != "godot_export"}
    for mid, entry in presentation.items():
        if mid in bosses and isinstance(bosses[mid], dict) and "model" in bosses[mid]:
            scene = bosses[mid]["model"].get("scene", "")
            if by_path.get(scene) != mid:
                errors.append("{} : bosses.json > model > scene {} ≠ path de models.json".format(mid, scene))
            for role, res in (bosses[mid].get("props") or {}).items():
                if role.startswith("_"):
                    continue
                if (entry.get("props") or {}).get(role) != by_path.get(res):
                    errors.append("{} > props > {} : {} non importé ou mal relié".format(mid, role, res))

    for line in errors:
        print("ÉCHEC   modèles : " + line)
    print("{}  modèles : {} entrées models.json, {} écart(s)".format("ok     " if not errors else "ÉCHEC  ", len(models), len(errors)))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
