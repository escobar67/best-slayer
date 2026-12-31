"""Empreinte des réglages dont dépend une mesure de foule : changer une lumière sans refaire l'image fait échouer verifier.py."""
import ast
import hashlib
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.normpath(os.path.join(HERE, "..", "..", "..", "BestSlayer", "Data"))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
HERO_GLB = os.path.expanduser("~/.cache/best-slayer/chr_fantassin_tripo_jeu.glb")
RULES = json.load(open(os.path.join(HERE, "foule.json"), encoding="utf-8"))
# lieu des aperçus : arène du contour, réglages de lumière
BOSSES = {"fonderie": "contremaitre", "nuit": "astrarique", "jour": "mere_crachat", "radome": "grand_recycleur"}
PLACES = {"fonderie": ("fonderie", "arena_render.json"), "nuit": ("cour", "arena_render_cour.json"), "jour": ("cour_jour", "arena_render_cour.json"),
          "radome": ("radome", "arena_render_radome.json")}


def _plain(node):
    """Sans les textes d'explication, qui ne changent pas l'image."""
    if isinstance(node, dict):
        return {k: _plain(v) for k, v in sorted(node.items()) if not k.startswith("_")}
    return [_plain(v) for v in node] if isinstance(node, list) else node


def _read(path):
    with open(path, encoding="utf-8") as f:
        return _plain(json.load(f))


# seuils de verifier.py : les changer ne change ni l'image ni la mesure
GATES = ("dark_share", "detached_share", "glare_share", "twice_share", "touch_share", "touch_veil_share", "ready_touch_share", "front_share", "front_twice_share", "attack_ratio", "ready_glare_share", "pair_share", "boss_seen", "boss_touch_share")
# rythme des rangs de lumière et de l'effacement : rien à voir sur une image fixe
PACE = ("monte_s", "baisse_s", "tient_s", "frappe_s", "attente_s", "pose_s", "retour_s")
# les matières du sol, écrites dans les outils des arènes : fichier, définitions, appels (fonction, nom de la matière)
COUR = ("cour/build_cour.py", ("BODY_FLOOR",), (("surface", "M_Cour_Sol"), ("make", "Sol")))
FLOORS = {"fonderie": (("fonderie/fonderie_look.py", ("FLOOR", "MOULD"), ()), ("fonderie/build_fonderie_kit.py", ("floor_code", "mould_code"), ())),
          "nuit": (COUR,), "jour": (COUR,),
          "radome": (("radome/build_radome.py", ("body_track", "TRACK_SHEEN"), (("make_instance", "Piste"),)),)}


def ground(place):
    """Texte des matières du sol, sans leurs commentaires : une dalle éclaircie change le contraste autant qu'une lampe."""
    parts = []
    for path, names, calls in FLOORS[place]:
        with open(os.path.join(HERE, "..", path), encoding="utf-8") as f:
            tree = ast.parse(f.read())
        for node in ast.walk(tree):
            if isinstance(node, ast.FunctionDef):
                title = node.name
            elif isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
                title = node.targets[0].id
            else:
                title = ""
            call = isinstance(node, ast.Call) and node.args and (getattr(node.func, "id", ""), getattr(node.args[0], "value", None)) in calls
            if title in names or call:
                parts.append(re.sub(r"//.*?(?=\\n|$)", "", ast.unparse(node), flags=re.M))
    want = sum(len(names) + len(calls) for _, names, calls in FLOORS[place])
    if len(parts) < want:
        raise SystemExit("empreinte.py : matière du sol introuvable pour {}, le nom a changé".format(place))
    return parts


def crowd():
    """Taille des Élites et couleur des ennemis (enemies.json, réglages compris), et la règle des rangs sans ses commentaires."""
    out = []
    for path in (os.path.join(DATA, "..", "..", "..", "assets", "data", "enemies.json"), os.path.join(DATA, "reglages", "enemies.json")):
        book = _read(path)
        out.append([book.get("look"), book.get("elite", {}).get("scale"), {k: v.get("elite_mods", {}).get("body_scale") for k, v in book.get("types", {}).items()}])
    with open(os.path.join(HERE, "rang.py"), encoding="utf-8") as f:
        tree = ast.parse(f.read())
    for node in ast.walk(tree):
        if isinstance(node, (ast.Module, ast.FunctionDef)) and ast.get_docstring(node):
            node.body = node.body[1:] or [ast.Pass()]
    return out + [ast.unparse(tree)]


def model(kind):
    """GLB du jeu : importé dans le dépôt, fabriqué par nos outils, ou exporté de Godot dans le cache."""
    for path in (os.path.join(REPO, "unreal/tools/props/enm_{}_tripo_rig.glb"), os.path.join(REPO, "assets/models/enemies/enm_{}_tripo_rig.glb"), os.path.join(REPO, "unreal/tools/props/enm_{}.glb"), os.path.join(REPO, "unreal/tools/props/enm_{}_jeu.glb"), os.path.expanduser("~/.cache/best-slayer/enm_{}_jeu.glb")):
        if os.path.exists(path.format(kind)):
            return path.format(kind)
    raise SystemExit("{} absent : godot --headless --path . -s unreal/tools/export_enemy_shapes_glb.gd -- {} ~/.cache/best-slayer/enm_{}_jeu.glb".format(kind, kind, kind))


def _digest(paths):
    """Empreinte du contenu, fichier par fichier ; un code y entre sans ses commentaires."""
    out = {}
    for path in paths:
        with open(path, "rb") as f:
            raw = f.read()
        if path.endswith(".hlsl"):
            raw = re.sub(rb"//[^\n]*", b"", raw)
        out[os.path.basename(path)] = hashlib.sha256(raw).hexdigest()[:16]
    return out


def bodies(place):
    """Les corps mesurés, un par un : GLB, réglages et matière de près (peau.py), masque et planches. Refaire un modèle, c'est refaire l'image.
    Un GLB du cache n'existe pas sur une machine neuve : la scène de Godot et l'outil dont il sort comptent à sa place."""
    tools, boss = os.path.join(REPO, "unreal", "tools"), BOSSES[place]
    files = {m["id"]: m for m in _read(os.path.join(tools, "models.json"))["models"]}
    matter, coats = _read(os.path.join(DATA, "matieres.json"))["modeles"], [_read(os.path.join(REPO, "assets", "data", "enemies.json")), _read(os.path.join(DATA, "reglages", "enemies.json"))]
    out = {}
    for kind in list(RULES["composition"]) + [boss, "fantassin"]:
        entry, near = files[kind], matter.get(kind, {})
        if entry.get("source") == "godot_export":
            made = [os.path.join(REPO, entry["godot_scene"].replace("res://", ""))] + [os.path.join(REPO, entry[k]) for k in ("godot_script",) if k in entry]
        else:
            made = [os.path.join(REPO, "assets", "models", "bosses", RULES["boss"][boss]["glb"]) if kind == boss else model(kind)]
        folder = os.path.join(tools, "matieres")
        made += [os.path.join(folder, "planches", s["planche"] + ".jpg") for s in near.get("emplacements", {}).values()]
        made += [path for path in (os.path.join(folder, "masques", kind + "_matiere.png"), os.path.join(folder, "pieces", kind + "_pieces.png")) if near and os.path.exists(path)]
        out[kind] = [_digest(made), near, {k: entry.get(k) for k in ("look", "relief", "game_scale")}, [c.get("materials", {}).get(kind) for c in coats]]
    out["heros et boss"] = [_read(os.path.join(REPO, "assets", "data", "heroes", "fantassin.json")).get("look"), _read(os.path.join(REPO, "assets", "data", "bosses.json")).get(boss, {}).get("model"), {k: v for k, v in _read(os.path.join(DATA, "reglages", "bosses.json")).get(boss, {}).get("model", {}).items() if k not in ("clip_alias", "shatter")}, _read(os.path.join(DATA, "presentation.json"))["readability"]]
    trophies = _read(os.path.join(DATA, "trophees_elite.json"))
    out["trophees"] = _digest(sorted({os.path.join(tools, "props", os.path.basename(t.get("mesh", trophies["mesh"]))) for t in trophies["types"].values()}))
    return [out, _digest([os.path.join(tools, "matieres", "matiere.hlsl"), os.path.join(tools, "matieres", "bruit.png")])]


def stamp(place):
    place = place.split("_")[0]
    arena, light = PLACES[place]
    rim = _read(os.path.join(DATA, "contour_personnages.json"))
    for key in PACE:
        rim["rangs"].pop(key, None)
        rim["rangs"]["voile"].pop(key, None)
    seen = [rim.pop("arenes")[arena], rim, crowd(), _read(os.path.join(DATA, light)), _read(os.path.join(DATA, "trophees_elite.json")), {k: v for k, v in _read(os.path.join(HERE, "foule.json")).items() if k not in GATES}, ground(place), bodies(place)]
    return hashlib.sha256(json.dumps(seen, sort_keys=True, ensure_ascii=False).encode("utf-8")).hexdigest()[:16]
