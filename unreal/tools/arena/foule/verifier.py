"""Relit mesures.json, écrit par foule.py au rendu : la règle V8 tient dans les cinq vues de chaque arène, de nuit comme de jour.

  python3 verifier.py      0 : tenue ; 1 : ce qui ne l'est pas, une ligne par défaut
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from empreinte import stamp   # noqa: E402
PLACES = ("fonderie", "nuit", "jour", "radome")
VIEWS = ("centre", "coin_ne", "coin_se", "coin_so", "coin_no")

rule = json.load(open(os.path.join(HERE, "foule.json"), encoding="utf-8"))
kept = json.load(open(os.path.join(HERE, "mesures.json"), encoding="utf-8"))
faults = []
for place in PLACES:
    for view in VIEWS:
        got = kept.get("{}_{}".format(place, view))
        if got is None:
            faults.append("{} {} : pas mesurée".format(place, view))
            continue
        if got.get("reglages") != stamp(place):
            faults.append("{} {} : réglages changés depuis la mesure, image à refaire (foule.py)".format(place, view))
        if not any(e.get("type", "").endswith("+") for e in got["ennemis"]):
            faults.append("{} {} : aucun Élite visible".format(place, view))
        if got["noir"] > rule["dark_share"]:
            faults.append("{} {} : {:.0%} de pixels presque noirs".format(place, view, got["noir"]))
        seen = [e for e in got["ennemis"] if e["aire"] >= rule["min_pixels"]]
        held = sum(e["ok"] for e in seen)
        if held < rule["detached_share"] * len(seen):
            faults.append("{} {} : {} ennemis sur {} détachés".format(place, view, held, len(seen)))
    # à côté, la seule règle de clarté, sur tout ce qui se voit : c'est elle qui baisse quand on ne regarde que les couleurs
    small = [e["clair"] for view in VIEWS for e in kept.get("{}_{}".format(place, view), {}).get("ennemis", [])]
    if small and sum(small) < rule["twice_share"][place] * len(small):
        faults.append("{} : {:.0%} des ennemis deux fois plus clairs ou plus sombres que leur fond, {:.0%} attendus".format(place, sum(small) / len(small), rule["twice_share"][place]))
    glare = [kept[k]["reflet"] for k in kept if k.startswith(place + "_")]
    if glare and sum(glare) / len(glare) > rule["glare_share"][place]:
        faults.append("{} : {:.1%} des corps sous un reflet pâle, ils virent au chrome".format(place, sum(glare) / len(glare)))
print("\n".join(faults) or "foule : {} vues tiennent la règle".format(len(PLACES) * len(VIEWS)))
sys.exit(1 if faults else 0)
