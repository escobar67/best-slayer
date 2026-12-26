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
# soixante ennemis et un boss : la foule devant soi, puis tout autour
FULL = ("sud_60", "centre_60")

rule = json.load(open(os.path.join(HERE, "foule.json"), encoding="utf-8"))
kept = json.load(open(os.path.join(HERE, "mesures.json"), encoding="utf-8"))
faults = []


def share(view_list, place, test):
    """Part des ennemis de ces vues qui passent un test ; None si on n'en voit aucun."""
    seen = [test(e) for view in view_list for e in kept.get("{}_{}".format(place, view), {}).get("ennemis", [])]
    return sum(seen) / len(seen) if seen else None


for place in PLACES:
    for view in VIEWS + FULL:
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
        if held < rule["detached_share"]["soixante" if view in FULL else "trente"] * len(seen):
            faults.append("{} {} : {} ennemis sur {} détachés".format(place, view, held, len(seen)))
    for views, tag in ((VIEWS, "trente"), (FULL, "soixante")):
        books = [kept[k] for k in ("{}_{}".format(place, v) for v in views) if k in kept]
        # à côté, la seule règle de clarté, sur tout ce qui se voit : c'est elle qui baisse quand on ne regarde que les couleurs
        clear = share(views, place, lambda e: e["clair"])
        if clear is not None and clear < rule["twice_share"][tag][place]:
            faults.append("{} à {} : {:.0%} des ennemis deux fois plus clairs ou plus sombres que leur fond, {:.0%} attendus".format(place, tag, clear, rule["twice_share"][tag][place]))
        # sans ceux qui préparent un coup : leur clarté est voulue
        pale = [e.get("reflet", 0) for b in books for e in b["ennemis"] if e.get("rang") != -1 and e["aire"] >= rule["small_pixels"]]
        glare = sum(pale) / max(len(pale), 1)
        if glare > rule["glare_share"][place]:
            faults.append("{} à {} : {:.1%} des corps sous un reflet pâle, ils virent au chrome".format(place, tag, glare))
        # deux ennemis l'un contre l'autre : la part de leur bord commun où l'œil ne trouve pas de limite
        edges = [t for b in books for t in b.get("touches", [])]
        length = sum(t[2] for t in edges)
        lost = sum(t[2] * t[4] for t in edges) / length if length else 0.0
        if lost > rule["touch_share"][tag]:
            faults.append("{} à {} : {:.0%} des bords entre ennemis se fondent, {:.0%} permis".format(place, tag, lost, rule["touch_share"][tag]))
    # à soixante : ceux qui préparent un coup ressortent, en clarté et contre leurs voisins
    books = [kept[k] for k in ("{}_{}".format(place, v) for v in FULL) if k in kept]
    ratio = sum(b.get("attaque", 0) for b in books) / max(len(books), 1)
    if ratio < rule["attack_ratio"]:
        faults.append("{} à soixante : ceux qui préparent un coup sont {:.1f} fois plus clairs que les autres, {} attendus".format(place, ratio, rule["attack_ratio"]))
    front, edges = [], []
    for b in books:
        ready = {e["id"] for e in b["ennemis"] if e.get("rang") == -1}
        front += [e["ok"] for e in b["ennemis"] if e.get("rang", 1) <= 0 and e["aire"] >= rule["min_pixels"]]
        edges += [t for t in b["touches"] if (t[0] in ready) != (t[1] in ready)]
    if sum(front) < rule["front_share"] * len(front):
        faults.append("{} à soixante : {} du premier rang détachés sur {}".format(place, sum(front), len(front)))
    lost = sum(t[2] * t[4] for t in edges) / max(sum(t[2] for t in edges), 1)
    if lost > rule["ready_touch_share"]:
        faults.append("{} à soixante : {:.0%} du bord entre un ennemi qui prépare un coup et ses voisins se fond".format(place, lost))
print("\n".join(faults) or "foule : {} vues tiennent la règle".format(len(PLACES) * len(VIEWS + FULL)))
sys.exit(1 if faults else 0)
