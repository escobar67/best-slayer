"""Empreinte des réglages dont dépend une mesure de foule : changer une lumière sans refaire l'image fait échouer verifier.py."""
import hashlib
import json
import os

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
GATES = ("dark_share", "detached_share", "glare_share")


def stamp(place):
    arena, light = PLACES[place]
    rim = _read(os.path.join(DATA, "contour_personnages.json"))
    seen = [rim.pop("arenes")[arena], rim, _read(os.path.join(DATA, light)), _read(os.path.join(DATA, "trophees_elite.json")), {k: v for k, v in _read(os.path.join(HERE, "foule.json")).items() if k not in GATES}]
    return hashlib.sha256(json.dumps(seen, sort_keys=True, ensure_ascii=False).encode("utf-8")).hexdigest()[:16]
