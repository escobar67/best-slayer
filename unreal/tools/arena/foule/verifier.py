"""Relit mesures.json, écrit par foule.py au rendu : la règle V8 tient dans les six vues de chaque arène, de nuit comme de jour.

  python3 verifier.py      0 : tenue ; 1 : ce qui ne l'est pas, une ligne par défaut

Deux règles de lecture, décidées avec le coordinateur ; les seuils de foule.json, eux, ne baissent pas.

a) UN CORPS MANQUANT, toléré par lieu et par règle de comptage (détachés, premier rang, deux fois plus clair). Jamais le boss, un Élite,
   ni un attaquant de plus de 400 pixels. Raison : le premier rang compte 13 à 18 corps, un Tireur de 239 pixels au fond de la salle pèse
   donc 6 points à lui seul, plus que la marge de la règle. Ceux qui peuvent tuer le joueur, eux, doivent tous se lire. Chaque corps
   toléré est écrit à la sortie.
b) DEVANT UN CIEL CLAIR, « deux fois plus clair ou plus sombre que son fond » est aussi tenue par la couleur : 40 % du contour tranche avec
   le décor (color_share). Raison : contre un ciel clair, un corps deux fois plus clair serait lui-même un reflet pâle, que la règle des
   reflets interdit. Ciel clair : au moins la moitié de la lumière du fond, juste autour du corps, vient du ciel,
   et le double de cette lumière dépasse glare_light.

Le boss seul n'est pas jugé à sa clarté contre la foule : le pousser au-dessus de tous le changeait en porcelaine. Il doit se détacher du
décor, se voir à boss_seen et ne pas se fondre dans ses voisins (boss_touch_share). « Battre pair_share en clarté » reste la règle des Élites.
Un attaquant qui laisse voir le boss à travers lui compte comme un corps plein, tous ses bords compris.
Chaque vue à soixante est mesurée deux fois, avec deux tirages des places (« _60 », « _60b ») : un réglage ne doit pas tenir par chance.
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
TWIN = ("sud_60b", "centre_60b")
# les mêmes foules vues de côté et d'un coin : là où un ennemi proche cachait le boss. Jugées à part, elles ne diluent pas les deux autres
SIDE = ("ouest_60", "coin_se_60")
SIDE_TWIN = ("ouest_60b", "coin_se_60b")
SIXTY = ((FULL, "soixante"), (TWIN, "soixante (second tirage)"), (SIDE, "soixante, de côté"), (SIDE_TWIN, "soixante, de côté (second tirage)"))
ALL = VIEWS + sum((v for v, _ in SIXTY), ())
BIG_READY = 400        # pixels : au-dessus, un attaquant n'est jamais toléré

rule = json.load(open(os.path.join(HERE, "foule.json"), encoding="utf-8"))
kept = json.load(open(os.path.join(HERE, "mesures.json"), encoding="utf-8"))
faults, spared, spent = [], [], set()
PALE = ((rule["glare_light"] + 16) / 116) ** 3   # lumière d'un reflet pâle


def twice(e):
    """Deux fois plus clair ou plus sombre que son fond ; devant un ciel clair, la couleur du contour compte aussi (règle b)."""
    return e["clair"] or (e["ciel"] >= .5 and 2 * e["fond"] > PALE and e["contour"] >= rule["color_share"])


def enough(place, name, need, bodies, test):
    """Assez de corps passent le test, un manquant toléré par lieu et par règle (règle a). Rend le compte de ceux qui passent, et le verdict."""
    lost = [e for e in bodies if not test(e)]
    held = len(bodies) - len(lost)
    if held >= need * len(bodies):
        return held, True
    small = [e for e in lost if e["id"] != 2 and not e["type"].endswith("+") and not (attacks(e) and e["aire"] > BIG_READY)]
    if small and (place, name) not in spent and held + 1 >= need * len(bodies):
        spent.add((place, name))
        spared.append("toléré, {}, {} : un {} de {} pixels".format(place, name, small[0]["type"], small[0]["aire"]))
        return held, True
    return held, False


def attacks(e):
    return e.get("rang", 1) <= -.99 and e["id"] != 2   # 2 : le boss


def ranks(got):
    """Ce qu'une vue à soixante doit montrer d'abord : qui attaque, puis le boss et les Élites."""
    out, ready = [], [e["reflet"] for e in got["ennemis"] if attacks(e)]
    if got["attaque"] < rule["attack_ratio"]:
        out.append("ceux qui préparent un coup sont {:.2f} fois plus clairs que les autres, {} attendus".format(got["attaque"], rule["attack_ratio"]))
    if sum(ready) > rule["ready_glare_share"] * len(ready):
        out.append("{:.1%} de ceux qui préparent un coup sous un reflet pâle, {:.0%} permis".format(sum(ready) / len(ready), rule["ready_glare_share"]))
    won = got["paires"]["elites"]
    if won is not None and won < rule["pair_share"]:
        out.append("les Élites battent en clarté {:.0%} des ennemis qui attendent, {:.0%} attendus".format(won, rule["pair_share"]))
    if got["regard"]["rang"] > -.99:
        out.append("dans l'image réduite et floutée, l'œil va d'abord à un {} qui attend".format(got["regard"]["type"].rstrip("+")))
    if got["boss"]["vu"] < rule["boss_seen"]:
        out.append("{:.0%} du boss visible, {:.0%} attendus".format(got["boss"]["vu"], rule["boss_seen"]))
    if not any(e["id"] == 2 and e["ok"] for e in got["ennemis"]):
        out.append("le boss ne se détache pas du décor")
    lost = fused([t for t in got["touches"] if 2 in t[:2]])
    if lost > rule["boss_touch_share"]:
        out.append("{:.0%} du bord entre le boss et ses voisins se fond, {:.0%} permis".format(lost, rule["boss_touch_share"]))
    return out


def fused(edges):
    """Part de la longueur de ces bords où l'œil ne trouve pas de limite."""
    return sum(t[2] * t[4] for t in edges) / max(sum(t[2] for t in edges), 1)


for place in PLACES:
    for view in ALL:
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
        big = view not in VIEWS
        if big:
            faults += ["{} {} : {}".format(place, view, f) for f in ranks(got)]
        held, fine = enough(place, "détachés", rule["detached_share"]["soixante" if big else "trente"], seen, lambda e: e["ok"])
        if not fine:
            faults.append("{} {} : {} ennemis sur {} détachés".format(place, view, held, len(seen)))
    for views, tag, title in ((VIEWS, "trente", "trente"),) + tuple((v, "soixante", t) for v, t in SIXTY):
        books = [kept[k] for k in ("{}_{}".format(place, v) for v in views) if k in kept]
        # à côté, la seule règle de clarté, sur tout ce qui se voit : c'est elle qui baisse quand on ne regarde que les couleurs
        crowd = [e for b in books for e in b["ennemis"]]
        clear, fine = enough(place, "deux fois plus clairs", rule["twice_share"][tag][place], crowd, twice)
        if not fine:
            faults.append("{} à {} : {:.1%} des ennemis deux fois plus clairs ou plus sombres que leur fond, {:.0%} attendus".format(place, title, clear / len(crowd), rule["twice_share"][tag][place]))
        pale = [e.get("reflet", 0) for b in books for e in b["ennemis"] if e["aire"] >= rule["small_pixels"]]
        glare = sum(pale) / max(len(pale), 1)
        if glare > rule["glare_share"][place]:
            faults.append("{} à {} : {:.1%} des corps sous un reflet pâle, ils virent au chrome".format(place, title, glare))
        # deux ennemis l'un contre l'autre : la part de leur bord commun où l'œil ne trouve pas de limite
        # puis avec les bords qu'on voit à travers un corps effacé devant le boss
        solid = [t for b in books for t in b.get("touches", [])]
        for edges, key, what in ((solid, "touch_share", ""), (solid + [t for b in books for t in b.get("touches_voile", [])], "touch_veil_share", ", corps effacés compris")):
            lost = fused(edges)
            if lost > rule[key][tag]:
                faults.append("{} à {} : {:.0%} des bords entre ennemis se fondent{}, {:.0%} permis".format(place, title, lost, what, rule[key][tag]))
    # à soixante : ceux qui préparent un coup ressortent contre leurs voisins
    for views, title in SIXTY:
        front, edges = [], []
        for b in [kept[k] for k in ("{}_{}".format(place, v) for v in views) if k in kept]:
            ready = {e["id"] for e in b["ennemis"] if attacks(e)}
            front += [e for e in b["ennemis"] if e.get("rang", 1) <= 0 and e["aire"] >= rule["min_pixels"]]
            edges += [t for t in b["touches"] + b.get("touches_voile", []) if (t[0] in ready) != (t[1] in ready)]
        held, fine = enough(place, "premier rang détaché", rule["front_share"], front, lambda e: e["ok"])
        if not fine:
            faults.append("{} à {} : {} du premier rang détachés sur {}".format(place, title, held, len(front)))
        clear, fine = enough(place, "premier rang deux fois plus clair", rule["front_twice_share"], front, twice)
        if not fine:
            faults.append("{} à {} : {} du premier rang deux fois plus clairs que leur fond, sur {}".format(place, title, clear, len(front)))
        if fused(edges) > rule["ready_touch_share"]:
            faults.append("{} à {} : {:.0%} du bord entre un ennemi qui prépare un coup et ses voisins se fond".format(place, title, fused(edges)))
print("\n".join(spared + faults + ([] if faults else ["foule : {} vues tiennent la règle".format(len(PLACES) * len(ALL))])))
sys.exit(1 if faults else 0)
