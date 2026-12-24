"""Accorde chaque matière de chaque corps à sa famille de finition (V16) : une seule règle pour héros, ennemis, boss et décor.

  python accorder.py mesurer <dossier des GLB préparés ou exportés> [id…]   relève les cartes (après les réglages du jeu)
  python accorder.py                                                        calcule gain, saturation, rugosité et compensation de l'usure, et les écrit

La règle est dans Data/matieres.json > familles ; les relevés vont dans mesures.json (à côté), les accords dans
Data/matieres.json > modeles > … > accord. check_matieres.py refait le calcul et refuse un fichier pas à jour ou une matière
hors de sa famille. Besoins : numpy, pillow.
"""
import json
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import glb_np  # noqa: E402
import matiere_regles  # noqa: E402

MESURES = os.path.join(HERE, "mesures.json")
LUM = np.array([0.2126, 0.7152, 0.0722])


def to_linear(c):
    return np.where(c >= 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)


def saturation(lin):
    """Écart de couleur d'un jeu de pixels linéaires, 0 = gris : (max − min) / max de la couleur moyenne."""
    m = lin.mean(0)
    return float((m.max() - m.min()) / max(m.max(), 1e-6))


def measure(model_id, path):
    """Relevé par emplacement, réglages du jeu compris : luminance, saturation, rugosité (moyenne, écart), métal, part du corps."""
    import regards
    gltf, binary = glb_np.load(path)
    body = glb_np.body(gltf, binary)
    mat = body["materiau"]
    pbr = mat.get("pbrMetallicRoughness", {})
    look = regards.look(model_id, mat.get("name", ""), path)
    size = (512, 512)
    base = np.asarray(glb_np.image(gltf, binary, path, pbr.get("baseColorTexture")).convert("RGB").resize(size, Image.BOX), dtype=np.float64) / 255
    grey = base.mean(-1, keepdims=True)
    lin = to_linear(np.clip(grey + (base - grey) * look["Saturation"], 0, 1)) * np.array(look["teinte"]) * (1 - 0.5 * look["Grime"])
    rm = glb_np.image(gltf, binary, path, pbr.get("metallicRoughnessTexture"))
    rm = np.asarray(rm.convert("RGB").resize(size, Image.BOX), dtype=np.float64) / 255 if rm else np.ones((*size, 3))
    rough = np.clip(rm[..., 1] * look["RoughnessFactor"] * look["RoughnessScale"], 0, 1) * (0.5 + 0.5 * look["WearRoughnessMin"])
    rough = look["RoughnessMin"] + (1 - look["RoughnessMin"]) * rough
    metal = np.maximum(rm[..., 2] * look["MetallicFactor"] * look["MetallicScale"], look["MetallicMin"])
    zone = np.asarray(Image.open(matiere_regles.masque(model_id)).convert("RGBA").resize(size, Image.BOX), dtype=np.float64)[..., :3] / 255
    out = {}
    for c, slot in enumerate(matiere_regles.SLOTS):
        inside = zone[..., c] > 0.9
        if inside.mean() < 0.002:
            continue
        got = lin[inside]
        out[slot] = {"part": round(float(inside.mean() / max((zone.max(-1) > 0.9).mean(), 1e-6)), 3), "luminance": round(float((got @ LUM).mean()), 4),
                     "saturation": round(saturation(got), 3), "rugosite": round(float(rough[inside].mean()), 3),
                     "ecart_rugosite": round(float(rough[inside].std()), 3), "metal": round(float(metal[inside].mean()), 3)}
    return out


def clamp(x, lo, hi):
    return min(max(x, lo), hi)


def tune(got, family, hold):
    """Accord d'un emplacement : ramène le relevé dans sa famille. hold (0 à 1) : part du rendu d'origine à garder
    (Contremaître : choix de Juan David) — le gain reste alors entre hold et 1 / hold."""
    lum, sat, rough = family["luminance"], family["saturation_max"], family["rugosite"]
    low = hold or 0.4
    gain = clamp(clamp(got["luminance"], *lum) / max(got["luminance"], 1e-4), low, 1 / low)
    centre, half = (rough[0] + rough[1]) / 2, (rough[1] - rough[0]) / 2
    # La carte garde son dessin ; un écart trop grand (zones chromées) est resserré, le milieu va vers celui de la famille
    scale = clamp(family["ecart_rugosite_max"] / max(got["ecart_rugosite"], 1e-3), 0.0, 1.0)
    target = clamp(got["rugosite"], centre - 0.6 * half, centre + 0.6 * half)
    # Une saturation baissée de k baisse l'écart de couleur d'un peu moins : une seule passe suffit à 2 % près
    keep = clamp(sat / max(got["saturation"], 1e-3), 0.0, 1.0)
    return {"gain": round(gain, 3), "saturation": round(keep, 3), "rugosite_echelle": round(scale, 3),
            "rugosite_decalage": round(target - scale * got["rugosite"], 3)}


def _smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def _noise(p):
    """BsNoise de matiere.hlsl."""
    i, brew = np.floor(p), lambda v: np.modf(np.abs(v * 0.3183099 + 0.1))[0] * 17.0
    u = (p - i) ** 2 * (3 - 2 * (p - i))
    ends = (brew(i), brew(i + 1))
    out = 0
    for cx in (0, 1):
        for cy in (0, 1):
            for cz in (0, 1):
                a, b, c = ends[cx][:, 0], ends[cy][:, 1], ends[cz][:, 2]
                w = [u[:, k] if e else 1 - u[:, k] for k, e in enumerate((cx, cy, cz))]
                out = out + np.modf(a * b * c * (a + b + c))[0] * w[0] * w[1] * w[2]
    return out


def wear(model_id, slot_name, own, count=40000):
    """Part de la luminance qui reste après usure, crasse, filets et poudre : (facteur du corps, apport des autres couleurs), pour
    lum = luminance × facteur × gain + apport. Même calcul que BsBruits, BsUsure et BsCouleur, sur des points tirés au sort (graine
    fixe) : ton de la vraie planche, courbure du vrai masque."""
    rng, slot = np.random.default_rng(5), own["emplacements"][slot_name]
    mask = np.asarray(Image.open(matiere_regles.masque(model_id)).convert("RGBA").resize((512, 512), Image.BOX), dtype=np.float64) / 255
    courbe = rng.choice(mask[mask[..., matiere_regles.SLOTS.index(slot_name)] > 0.9][:, 3], count)
    ton = rng.choice(np.asarray(Image.open(matiere_regles.planche(slot["planche"])).convert("RGB"), dtype=np.float64)[..., 2].ravel(), count) / 255
    q, n = rng.uniform(0, 600, (count, 3)), rng.normal(size=(count, 3))
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    sat = lambda x: np.clip(x, 0, 1)
    m = q / own["macro"]["cm"]
    macro = sat((0.65 * _noise(m) + 0.35 * _noise(m * 2.7 + 11.3) - 0.2) / 0.6)
    fil = 0.82 * _noise(q * [1, 1, 0.10] / own["coule"]["cm"]) + 0.18 * macro
    coule = _smooth(0.56, 0.70, fil) * sat(1.15 - np.abs(n[:, 2]))
    dessus = _smooth(0.30, 0.85, n[:, 2] + 0.5 * (macro - 0.5))
    arete, creux = sat(courbe * 2 - 1), sat(1 - courbe * 2)
    part = slot["usure"] * (0.55 + 0.9 * macro) + slot["arete"] * arete * (0.35 + 0.9 * macro)
    nu = _smooth(1 - part - 0.10, 1 - part + 0.06, ton)
    crasse = sat(slot["creux"] * (creux + 0.75 * (1 - _smooth(0.12, 0.42, ton))))
    filet = own["coule"]["force"] * coule * sat(0.75 + 0.8 * creux - 0.5 * arete)
    poudre = own["poudre"]["force"] * dessus * sat(0.85 + 1.1 * (0.5 - ton) - 0.7 * arete)
    tint = lambda color: float(np.dot(matiere_regles._lin(color), LUM))
    corps = np.maximum(1 + slot["ton_couleur"] * (ton - 0.5) * 2, 0.05) * (1 + own["macro"]["force"] * (macro - 0.5) * 2) * (1 - nu)
    autre = tint(slot["nu"]["teinte"]) * (0.75 + 0.5 * ton) * nu
    sale = (1 - crasse + crasse * tint(own["crasse"])) * (1 - 0.55 * filet) * (1 - poudre)
    autre = autre * sale + tint(own["coule"]["teinte"]) * 0.55 * filet * (1 - poudre) + tint(own["poudre"]["teinte"]) * (0.8 + 0.4 * ton) * poudre
    return float((corps * sale).mean()), float(autre.mean())


def compensate(model_id, slot_name, own, luminance, gain):
    """Le détail salit et creuse : sans correction, le corps perd jusqu'à 40 % de clarté et se lit moins bien. Rend le facteur de
    couleur qui garde la luminance moyenne. Jamais sous 1 : le métal nu des arêtes éclaire, c'est voulu ; jamais plus de 1.7 : le grain
    deviendrait criard."""
    body, other = wear(model_id, slot_name, own)
    return round(clamp((gain - other / max(luminance, 1e-4)) / max(body * gain, 1e-4), 1.0, 1.7), 3)


def result(got, slot):
    """Finition obtenue en jeu (moyenne de la zone ; compense annule ce que l'usure et la crasse changent à la luminance)."""
    a = slot["accord"]
    return {"luminance": got["luminance"] * a["gain"], "saturation": got["saturation"] * a["saturation"],
            "rugosite": got["rugosite"] * a["rugosite_echelle"] + a["rugosite_decalage"],
            "ecart_rugosite": got["ecart_rugosite"] * a["rugosite_echelle"], "metal": slot["metal"]}


def main():
    data = matiere_regles.charger()
    if sys.argv[1:2] == ["mesurer"]:
        import cuire_masques
        seen = json.load(open(MESURES, encoding="utf-8")) if os.path.exists(MESURES) else {}
        for model_id in sys.argv[3:] or list(data["modeles"]):
            ready = os.path.join(sys.argv[2], model_id + ".glb")
            seen[model_id] = measure(model_id, ready if os.path.exists(ready) else cuire_masques.model_file(model_id, sys.argv[2]))
            print(model_id, json.dumps(seen[model_id]), flush=True)
        with open(MESURES, "w", encoding="utf-8") as f:
            json.dump(seen, f, ensure_ascii=False, indent="\t")
            f.write("\n")
        return
    seen = json.load(open(MESURES, encoding="utf-8"))
    for model_id, own in data["modeles"].items():
        for name, slot in own["emplacements"].items():
            slot["accord"] = tune(seen[model_id][name], data["familles"][slot["famille"]], own.get("tenue"))
            slot["accord"]["compense"] = compensate(model_id, name, own, seen[model_id][name]["luminance"], slot["accord"]["gain"])
            print("{:16s} {} {:9s} {}".format(model_id, name, slot["famille"], slot["accord"]))
    with open(matiere_regles.DATA, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent="\t")
        f.write("\n")


if __name__ == "__main__":
    main()
