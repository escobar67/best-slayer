"""Réglages de la matière de près (V5, V12, V16) : Data/matieres.json → paramètres du matériau maître. Python pur.

Une seule source pour setup_materials.py (Unreal), matieres/apercu.py (rendu hors moteur) et check_matieres.py (contrôle).
    parametres("tank")["vectors"]["APlan"] == (carreau en cm, relief, effet du ton sur la couleur)
"""
import json
import math
import os

import material_look

TOOLS = os.path.dirname(os.path.abspath(__file__))
DONNEES = os.path.normpath(os.path.join(TOOLS, "..", "BestSlayer", "Data"))
DATA = os.path.join(DONNEES, "matieres.json")
SOURCES = os.path.join(TOOLS, "matieres")
BRUIT = os.path.join(SOURCES, "bruit.png")
LOIN = {"complet": 2.5, "simple": 1.2}   # cm par pixel où la planche s'éteint
SLOTS = ("A", "B", "C")
NEUTRE = {"gain": 1.0, "saturation": 1.0, "rugosite_echelle": 1.0, "rugosite_decalage": 0.0, "compense": 1.0}


def charger():
    with open(DATA, encoding="utf-8") as f:
        return json.load(f)


def masque(model_id):
    return os.path.join(SOURCES, "masques", model_id + "_matiere.png")


def pieces(model_id):
    """Carte des pièces posées à la main (pieces.py) : pente en R et G, clair ou foncé en B, coulure ou métal nu en A."""
    return os.path.join(SOURCES, "pieces", model_id + "_pieces.png")


def planche(name):
    return os.path.join(SOURCES, "planches", name + ".jpg")


def echelle(model_id):
    """Taille en jeu d'une unité du modèle (models.json > game_scale) : les planches gardent leur taille réelle en cm."""
    with open(os.path.join(TOOLS, "models.json"), encoding="utf-8") as f:
        model = next(m for m in json.load(f)["models"] if m["id"] == model_id)
    return float((model.get("game_scale") or {}).get("value_at_export", 1.0))


def _lin(color):
    return tuple(material_look.tint_linear(color))


def parametres(model_id, data=None, materiau=""):
    """{"scalars", "vectors", "planches", "pieces"} du maître pour ce modèle, ou None s'il n'a pas de matière de près.
    materiau : nom du matériau visé ; une arme (`sauf`) n'a pas les UV du corps, donc pas son masque."""
    own = (data or charger())["modeles"].get(model_id)
    if not own or any(word.lower() in materiau.lower() for word in own.get("sauf", [])):
        return None
    vectors, planches = {}, {}
    for slot in SLOTS:
        s = own["emplacements"].get(slot)
        if not s:
            continue
        a = dict(NEUTRE, **s.get("accord", {}))
        planches[slot] = s["planche"]
        vectors.update({
            slot + "Plan": (s["carreau_cm"], s["relief"], s["ton_couleur"]),
            slot + "Accord": (a["gain"], a["saturation"], a["compense"]),
            slot + "Rug": (a["rugosite_echelle"], a["rugosite_decalage"], s["ton_rugosite"]),
            slot + "Use": (s["usure"], s["arete"], s["creux"]),
            slot + "Nu": _lin(s["nu"]["teinte"]),
            slot + "NuPbr": (s["nu"]["rugosite"], s["nu"]["metal"], a.get("metal", s["metal"]))})
    coule, poudre, macro = own["coule"], own["poudre"], own["macro"]
    # Une tôle laquée prend la place de la poudre : un corps n'a que l'une des deux
    laque = own.get("laque")
    if laque and any(poudre["force"].values()):
        raise ValueError("{} : laque et poudre se partagent une couleur".format(model_id))
    vectors.update({"CrasseTeinte": _lin(own["crasse"]), "CouleTeinte": _lin(coule["teinte"]),
                    "CouleReglage": (1.0 if laque else 0.0, coule["force"], coule["rugosite"]), "PoudreTeinte": _lin(laque or poudre["teinte"]),
                    "PoudreForce": tuple(poudre["force"].get(slot, 0.0) for slot in SLOTS),
                    # Le grain s'éteint plus tôt sur un ennemi ordinaire : il y en a soixante, et ils sont petits
                    "MacroReglage": (macro["cm"], macro["force"], LOIN[own.get("niveau", "complet")])})
    return {"scalars": {"MatiereEchelle": echelle(model_id), **({"PiecesForce": 1.0} if own.get("pieces") else {})}, "vectors": vectors, "planches": planches,
            "pieces": bool(own.get("pieces")), "niveau": own.get("niveau", "complet")}


# --- Coup reçu : où tombe l'éclat, pour l'aperçu et le contrôle ---

def _reglages(*path):
    with open(os.path.join(DONNEES, *path), encoding="utf-8") as f:
        return json.load(f)


def capsule(model_id):
    """(rayon, demi-hauteur) en m, comme BSPresentation::ApplyBody."""
    body = _reglages("presentation.json")["models"][model_id]["body"]
    return body["radius"], max(body["height"] / 2, body["radius"])


def contact(model_id, turn=0.0):
    """Point touché (m) et axe du coup, comme BSAaaWorldHits.cpp > Contact et Strike. turn : degrés autour du corps, 0 = de face."""
    radius, half = capsule(model_id)
    x, y = math.sin(math.radians(turn)), -math.cos(math.radians(turn))
    return (0.8 * radius * x, 0.8 * radius * y, half + min(0.15 * half, 0.3)), (x, y, 0.0)


def portee(model_id, rim):
    """Portée de l'éclat (cm), comme FBSAaaHitConfig::ReachOf."""
    return max(rim.get("hit_reach_cm", 0.0), rim.get("hit_reach_part", 0.0) * 200 * capsule(model_id)[1])
