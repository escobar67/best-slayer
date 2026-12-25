"""Accorde chaque matière de chaque corps à sa famille de finition (V16) : une seule règle pour héros, ennemis, boss et décor.

  python accorder.py <dossier des GLB préparés ou exportés> [id…]     relève les cartes, règle, vérifie ce que la matière donne APRÈS usure,
                                                                      crasse, coulures et poudre, et l'écrit
La règle est dans Data/matieres.json > familles ; les réglages trouvés dans > modeles > … > accord ; les relevés dans mesures.json (à côté),
avec une empreinte de tout ce qui les fait. check_matieres.py refuse une empreinte périmée ou une matière hors de sa famille, et refait le
calcul des boss. Besoins : numpy, pillow, scipy, g++. Les boss sont dans le dépôt : pour eux seuls, le dossier peut être « - ».
"""
import hashlib
import json
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import calcul  # noqa: E402
import cuire_masques  # noqa: E402
import matiere_regles  # noqa: E402

MESURES = os.path.join(HERE, "mesures.json")
LUM = calcul.LUM


def saturation(m):
    """Écart de couleur d'une couleur moyenne linéaire, 0 = gris : (max − min) / max."""
    return float((m.max() - m.min()) / max(m.max(), 1e-6))


def lab(lin):
    c = np.clip(lin, 0, 1)
    return cuire_masques.lab(np.where(c > 0.0031308, 1.055 * np.maximum(c, 1e-9) ** (1 / 2.4) - 0.055, 12.92 * c))


def clamp(x, lo, hi):
    return float(min(max(x, lo), hi))


def before(maps, slot_of):
    """Relevé des cartes par emplacement, avant la matière de près."""
    out = {}
    for i, slot in enumerate(matiere_regles.SLOTS):
        at = slot_of == i
        if at.mean() < 0.002:
            continue
        w = maps["poids"][at] / maps["poids"][at].sum()
        color, rough = (maps["base"][at] * w[:, None]).sum(0), float((maps["rugosite"][at] * w).sum())
        out[slot] = {"part": float(maps["poids"][at].sum() / maps["poids"][slot_of >= 0].sum()), "luminance": float(color @ LUM), "saturation": saturation(color),
                     "rugosite": rough, "ecart_rugosite": float(np.sqrt((w * (maps["rugosite"][at] - rough) ** 2).sum())), "metal": float((maps["metal"][at] * w).sum())}
    return out


def after(r):
    """Ce que la matière donne, par emplacement. Le métal mis à nu est compté à part (nu) : une écaille n'est pas de la peinture.
    teinte : part de la peau qui garde sa couleur d'origine (écart Lab a, b sous 10) ; ecart : écart Lab (a, b) des couleurs moyennes."""
    out = {}
    for i, slot in enumerate(matiere_regles.SLOTS):
        at = r["slot"] == i
        if at.mean() < 0.002:
            continue
        w = r["poids"][at] / r["poids"][at].sum()
        keep = w * (1 - r["nu"][at])
        keep = keep / max(keep.sum(), 1e-9)
        mean = lambda a, k: float((a[at] * k).sum())
        color = (r["couleur"][at] * w[:, None]).sum(0)
        old, new = lab(r["base"][at]), lab(r["couleur"][at])
        drift = np.linalg.norm((new - old)[:, 1:], axis=1)
        whole = lab(color[None])[0] - lab((r["base"][at] * w[:, None]).sum(0)[None])[0]
        out[slot] = {"luminance": float(color @ LUM), "saturation": saturation(color), "rugosite": mean(r["rug"], keep), "metal": mean(r["met"], keep),
                     "nu": mean(r["nu"], w), "coulures": mean(r["filet"], w), "teinte": float((w * (drift < 10)).sum()), "ecart": float(np.linalg.norm(whole[1:]))}
    return out


def tune(got, family, hold):
    """Premier réglage d'un emplacement, d'après ses cartes. hold (0 à 1) : part du rendu d'origine à garder (Contremaître : choix de Juan
    David) — le gain reste alors entre hold et 1 / hold."""
    low = hold or 0.4
    gain = clamp(clamp(got["luminance"], *family["luminance"]) / max(got["luminance"], 1e-4), low, 1 / low)
    # La carte garde son dessin ; un écart trop grand (zones chromées) est resserré
    scale = clamp(family["ecart_rugosite_max"] / max(got["ecart_rugosite"], 1e-3), 0.0, 1.0)
    keep = clamp(family["saturation_max"] / max(got["saturation"], 1e-3), 0.0, 1.0)
    return {"gain": round(gain, 3), "saturation": round(keep, 3), "rugosite_echelle": round(scale, 3), "rugosite_decalage": 0.0, "compense": 1.0}


def solve(model_id, path, data, passes=4):
    """Règle les accords du modèle sur ce que la matière donne vraiment. Renvoie (relevé avant, relevé après)."""
    own, families = data["modeles"][model_id], data["familles"]
    maps = calcul.game_maps(model_id, path, 512)
    for slot in own["emplacements"].values():
        slot["accord"] = {}
    first = before(maps, calcul.corps(model_id, path, data, maps=maps)["slot"])
    for name, slot in own["emplacements"].items():
        slot["accord"] = tune(first[name], families[slot["famille"]], own.get("tenue"))
    for _ in range(passes):
        got = after(calcul.corps(model_id, path, data, maps=maps))
        for name, slot in own["emplacements"].items():
            f, a, g = families[slot["famille"]], slot["accord"], got[name]
            # Usure et crasse ne doivent pas assombrir ; le métal nu des arêtes éclaire, c'est voulu
            goal = clamp(first[name]["luminance"] * a["gain"], f["luminance"][0] * 1.03, f["luminance"][1] * 0.97)
            a["compense"] = round(clamp(a["compense"] * goal / max(g["luminance"], 1e-4), 0.8, 1.7), 3)
            a["saturation"] = round(clamp(a["saturation"] * f["saturation_max"] / max(g["saturation"], 1e-3), 0.0, a["saturation"]), 3)
            centre, half = (f["rugosite"][0] + f["rugosite"][1]) / 2, (f["rugosite"][1] - f["rugosite"][0]) / 2
            a["rugosite_decalage"] = round(a["rugosite_decalage"] + 1.15 * (clamp(g["rugosite"], centre - 0.6 * half, centre + 0.6 * half) - g["rugosite"]), 3)
            # `metal` est le métal voulu une fois la crasse et la poudre posées
            a["metal"] = round(clamp(a.get("metal", slot["metal"]) * slot["metal"] / max(g["metal"], 1e-3), slot["metal"], 1.0), 3) if slot["metal"] > 0 else slot["metal"]
    return first, after(calcul.corps(model_id, path, data, maps=maps))


def stamp(model_id, data):
    """Empreinte de tout ce qui fait la matière d'un modèle : réglages, calcul, images."""
    h, own = hashlib.sha1(), data["modeles"][model_id]
    h.update(json.dumps([own, matiere_regles.parametres(model_id, data)], sort_keys=True).encode())
    files = [os.path.join(HERE, "matiere.hlsl"), matiere_regles.BRUIT, matiere_regles.masque(model_id)] + ([matiere_regles.pieces(model_id)] if own.get("pieces") else [])
    for path in files + sorted({matiere_regles.planche(s["planche"]) for s in own["emplacements"].values()}):
        with open(path, "rb") as f:
            raw = f.read()
        h.update(raw.replace(b"\r\n", b"\n") if path.endswith(".hlsl") else raw)
    return h.hexdigest()[:16]


def rounded(table):
    return {slot: {k: round(v, 3) for k, v in row.items()} for slot, row in table.items()}


def main():
    data = matiere_regles.charger()
    seen = json.load(open(MESURES, encoding="utf-8")) if os.path.exists(MESURES) else {}
    for model_id in sys.argv[2:] or list(data["modeles"]):
        ready = os.path.join(sys.argv[1], model_id + ".glb")
        path = ready if os.path.exists(ready) else cuire_masques.model_file(model_id, sys.argv[1])
        first, last = solve(model_id, path, data)
        seen[model_id] = {"avant": rounded(first), "apres": rounded(last), "empreinte": stamp(model_id, data)}
        for slot, g in last.items():
            print("{:16s} {} {:9s} lum {:.3f}→{:.3f}  rug {:.2f}→{:.2f}  métal {:.2f}→{:.2f}  nu {:.0%}  teinte gardée {:.0%} (écart {:.1f})  {}".format(
                model_id, slot, data["modeles"][model_id]["emplacements"][slot]["famille"], first[slot]["luminance"], g["luminance"], first[slot]["rugosite"],
                g["rugosite"], first[slot]["metal"], g["metal"], g["nu"], g["teinte"], g["ecart"], data["modeles"][model_id]["emplacements"][slot]["accord"]), flush=True)
    with open(matiere_regles.DATA, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent="\t")
        f.write("\n")
    with open(MESURES, "w", encoding="utf-8") as f:
        json.dump(seen, f, ensure_ascii=False, indent="\t")
        f.write("\n")


if __name__ == "__main__":
    main()
