"""Relit mesures.json, écrit par foule.py au rendu : la règle V8 tient dans les six vues de chaque arène, de nuit comme de jour.

  python3 verifier.py      0 : tenue ; 1 : ce qui ne l'est pas, une ligne par défaut
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from empreinte import stamp   # noqa: E402
PLACES = ("fonderie", "nuit", "jour", "radome")
VIEWS = ("centre", "sud", "coin_ne", "coin_se", "coin_so", "coin_no")
# soixante ennemis et un boss : la foule devant soi, puis tout autour
FULL = ("sud_60", "centre_60")

rule = json.load(open(os.path.join(HERE, "foule.json"), encoding="utf-8"))
kept = json.load(open(os.path.join(HERE, "mesures.json"), encoding="utf-8"))
faults = []


def share(view_list, place, test):
    """Part des ennemis de ces vues qui passent un test ; None si on n'en voit aucun."""
    seen = [test(e) for view in view_list for e in kept.get("{}_{}".format(place, view), {}).get("ennemis", [])]
    return sum(seen) / len(seen) if seen else None


def attacks(e):
    return e.get("rang", 1) <= -.99 and e["id"] != 2   # 2 : le boss


def ranks(got):
    """Ce qu'une vue à soixante doit montrer d'abord : qui attaque, puis le boss et les Élites."""
    out, ready = [], [e["reflet"] for e in got["ennemis"] if attacks(e)]
    if got["attaque"] < rule["attack_ratio"]:
        out.append("ceux qui préparent un coup sont {:.2f} fois plus clairs que les autres, {} attendus".format(got["attaque"], rule["attack_ratio"]))
    if sum(ready) > rule["ready_glare_share"] * len(ready):
        out.append("{:.1%} de ceux qui préparent un coup sous un reflet pâle, {:.0%} permis".format(sum(ready) / len(ready), rule["ready_glare_share"]))
    for key, name in (("boss", "le boss bat"), ("tous", "le boss et les Élites battent")):
        won = got["paires"][key]
        if won is not None and won < rule["pair_share"]:
            out.append("{} en clarté {:.0%} des ennemis qui attendent, {:.0%} attendus".format(name, won, rule["pair_share"]))
    if got["regard"]["rang"] > -.99:
        out.append("dans l'image réduite et floutée, l'œil va d'abord à un {} qui attend".format(got["regard"]["type"].rstrip("+")))
    if got["boss"]["vu"] < rule["boss_seen"]:
        out.append("{:.0%} du boss visible, {:.0%} attendus".format(got["boss"]["vu"], rule["boss_seen"]))
    return out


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
        if view in FULL:
            faults += ["{} {} : {}".format(place, view, f) for f in ranks(got)]
        if held < rule["detached_share"]["soixante" if view in FULL else "trente"] * len(seen):
            faults.append("{} {} : {} ennemis sur {} détachés".format(place, view, held, len(seen)))
    for views, tag in ((VIEWS, "trente"), (FULL, "soixante")):
        books = [kept[k] for k in ("{}_{}".format(place, v) for v in views) if k in kept]
        # à côté, la seule règle de clarté, sur tout ce qui se voit : c'est elle qui baisse quand on ne regarde que les couleurs
        clear = share(views, place, lambda e: e["clair"])
        if clear is not None and clear < rule["twice_share"][tag][place]:
            faults.append("{} à {} : {:.0%} des ennemis deux fois plus clairs ou plus sombres que leur fond, {:.0%} attendus".format(place, tag, clear, rule["twice_share"][tag][place]))
        pale = [e.get("reflet", 0) for b in books for e in b["ennemis"] if e["aire"] >= rule["small_pixels"]]
        glare = sum(pale) / max(len(pale), 1)
        if glare > rule["glare_share"][place]:
            faults.append("{} à {} : {:.1%} des corps sous un reflet pâle, ils virent au chrome".format(place, tag, glare))
        # deux ennemis l'un contre l'autre : la part de leur bord commun où l'œil ne trouve pas de limite
        # puis avec les bords qu'on voit à travers un corps effacé devant le boss
        solid = [t for b in books for t in b.get("touches", [])]
        for edges, key, what in ((solid, "touch_share", ""), (solid + [t for b in books for t in b.get("touches_voile", [])], "touch_veil_share", ", corps effacés compris")):
            lost = sum(t[2] * t[4] for t in edges) / max(sum(t[2] for t in edges), 1)
            if lost > rule[key][tag]:
                faults.append("{} à {} : {:.0%} des bords entre ennemis se fondent{}, {:.0%} permis".format(place, tag, lost, what, rule[key][tag]))
    # à soixante : ceux qui préparent un coup ressortent contre leurs voisins
    books = [kept[k] for k in ("{}_{}".format(place, v) for v in FULL) if k in kept]
    front, edges = [], []
    for b in books:
        ready = {e["id"] for e in b["ennemis"] if attacks(e)}
        front += [e for e in b["ennemis"] if e.get("rang", 1) <= 0 and e["aire"] >= rule["min_pixels"]]
        edges += [t for t in b["touches"] + b.get("touches_voile", []) if (t[0] in ready) != (t[1] in ready)]
    held, clear = sum(e["ok"] for e in front), sum(e["clair"] for e in front)
    if held < rule["front_share"] * len(front):
        faults.append("{} à soixante : {} du premier rang détachés sur {}".format(place, held, len(front)))
    if clear < rule["front_twice_share"] * len(front):
        faults.append("{} à soixante : {} du premier rang deux fois plus clairs que leur fond, sur {}".format(place, clear, len(front)))
    lost = sum(t[2] * t[4] for t in edges) / max(sum(t[2] for t in edges), 1)
    if lost > rule["ready_touch_share"]:
        faults.append("{} à soixante : {:.0%} du bord entre un ennemi qui prépare un coup et ses voisins se fond".format(place, lost))
print("\n".join(faults) or "foule : {} vues tiennent la règle".format(len(PLACES) * len(VIEWS + FULL)))
sys.exit(1 if faults else 0)
