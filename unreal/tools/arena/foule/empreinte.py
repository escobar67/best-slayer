"""Empreinte des réglages dont dépend une mesure de foule : changer une lumière sans refaire l'image fait échouer verifier.py."""
import ast
import hashlib
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.normpath(os.path.join(HERE, "..", "..", "..", "BestSlayer", "Data"))
# lieu des aperçus : arène du contour, réglages de lumière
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
GATES = ("dark_share", "detached_share", "glare_share", "twice_share", "touch_share", "ready_touch_share", "front_share", "attack_ratio")
# rythme des rangs de lumière et effacement devant un boss : rien à voir sur une image fixe
PACE = ("monte_s", "baisse_s", "tient_s", "voile")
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


def stamp(place):
    place = place.split("_")[0]
    arena, light = PLACES[place]
    rim = _read(os.path.join(DATA, "contour_personnages.json"))
    for key in PACE:
        rim["rangs"].pop(key, None)
    seen = [rim.pop("arenes")[arena], rim, crowd(), _read(os.path.join(DATA, light)), _read(os.path.join(DATA, "trophees_elite.json")), {k: v for k, v in _read(os.path.join(HERE, "foule.json")).items() if k not in GATES}, ground(place)]
    return hashlib.sha256(json.dumps(seen, sort_keys=True, ensure_ascii=False).encode("utf-8")).hexdigest()[:16]
