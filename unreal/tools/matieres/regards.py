"""Réglages de rendu d'un modèle hors d'Unreal : rejoue look_for, readable et surface_scalars de setup_materials.py.

setup_materials.py importe `unreal` : on charge ses fonctions avec un faux module, sans lancer main().
"""
import os
import sys
import types

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
if TOOLS not in sys.path:
    sys.path.insert(0, TOOLS)
import glb_materials  # noqa: E402
import material_look  # noqa: E402

_SPACE = {}


def setup():
    """Espace de noms de setup_materials.py, sans éditeur."""
    if not _SPACE:
        class Names(types.ModuleType):
            def __getattr__(self, key):
                return Names(key)
        kept = sys.modules.get("unreal")
        sys.modules["unreal"] = Names("unreal")
        path = os.path.join(TOOLS, "setup_materials.py")
        with open(path, encoding="utf-8") as f:
            source = f.read().rsplit("\nmain()", 1)[0]
        _SPACE.update({"__file__": path, "__name__": "setup_materials"})
        exec(compile(source, path, "exec"), _SPACE)
        if kept:
            sys.modules["unreal"] = kept
        else:
            del sys.modules["unreal"]
    return _SPACE


def model(model_id):
    import json
    with open(os.path.join(TOOLS, "models.json"), encoding="utf-8") as f:
        return next(m for m in json.load(f)["models"] if m["id"] == model_id)


def look(model_id, mat_name, glb_path):
    """Paramètres du maître pour un matériau du modèle : ceux de make_instance, plus teinte et liseré en linéaire."""
    s, cfg = setup(), model(model_id)
    lk = s["readable"](model_id, s["look_for"](model_id, cfg.get("look")))
    mats = glb_materials.read_materials(glb_path)
    mat = next((m for m in mats if m["name"] == mat_name), mats[0])
    game = os.path.join(TOOLS, "..", "..", "assets", "models", *cfg["path"].split("/")) + ".glb"
    game_mats = glb_materials.read_materials(game) if os.path.exists(game) else []
    has = "MetallicRoughness" in mat["textures"]
    out = material_look.surface_scalars(lk, mat, cfg.get("relief") if has else None, game_mats[0]["scalars"] if game_mats else None)
    factor = (mat["vectors"].get("basecolorfactor") or [1, 1, 1])[:3]
    if lk.get("albedo"):
        factor = [material_look.srgb_to_linear(c) for c in lk["albedo"][:3]]
    tint = material_look.tint_linear(lk.get("tint"), lk.get("brightness", 1.0))
    out.update({"Saturation": float(lk.get("saturation", 1.0)), "teinte": tuple(a * b for a, b in zip(tint, factor)), "base": (1, 1, 1),
                "glow": float(lk.get("glow", 1.0)), "rim": float(lk.get("rim", 0.0)), "rim_color": material_look.tint_linear(lk.get("rim_color"))})
    return out
