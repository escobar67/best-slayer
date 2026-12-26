"""Rang de lumière d'un ennemi dans la foule : la règle de Presentation/BSCrowdRank.cpp, en Python pur, pour les aperçus.
Le test cloud BestSlayer.Crowd.Rangs.CommeLesApercus relit des cas calculés ici : les deux ne peuvent pas s'écarter.

Rang rendu : -1 en pleine lumière et un cran au-dessus (il prépare un coup), 0 pleine lumière, 1 fond de foule.
"""
import math
from collections import namedtuple

# mask : numéro ; at : milieu du corps (x, hauteur, z), m ; height : hauteur, m ; big : boss ou Élite ; ready : prépare un coup ou frappe
Foe = namedtuple("Foe", "mask at height big ready")
# ROUGE_FRANC : vert et bleu d'un tissu rouge, en part de son rouge (linéaire)
RED = (.8, .02, .014)


def linear(color):
    c = [int(color[k:k + 2], 16) / 255 for k in (1, 3, 5)]
    return tuple(v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4 for v in c)


def _smooth(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


def _seen(foe, eye, look):
    """Place à l'écran (tangentes), profondeur le long du regard, demi-hauteur apparente ; None derrière la caméra."""
    d = [p - e for p, e in zip(foe.at, eye)]
    deep = sum(a * b for a, b in zip(d, look))
    if deep < .5:
        return None
    side = (-look[2], 0.0, look[0])
    n = math.hypot(side[0], side[2])
    side = (side[0] / n, 0.0, side[2] / n)
    up = (side[1] * look[2] - side[2] * look[1], side[2] * look[0] - side[0] * look[2], side[0] * look[1] - side[1] * look[0])
    return sum(a * b for a, b in zip(d, side)) / deep, sum(a * b for a, b in zip(d, up)) / deep, deep, foe.height * .5 / deep


def force(count, cfg):
    """0 dans un duel, 1 dans une foule pleine : combien les rangs s'écartent, et de combien tous les ennemis s'éclairent."""
    return _smooth(*cfg["assez"], count)


def still(foes, eye, look, cfg):
    """{numéro: rang}, une fois la lumière posée."""
    spaced = force(len(foes), cfg)
    seen = {f.mask: _seen(f, eye, look) for f in foes}
    out = {}
    for f in foes:
        if f.ready:
            out[f.mask] = -1.0
            continue
        here = seen[f.mask]
        if f.big or here is None:
            out[f.mask] = 0.0
            continue
        # la taille à l'écran dit à la fois la distance et la stature ; l'écart sépare deux voisins de même taille
        rank = cfg["proche"] + (1 - cfg["proche"]) * (1 - _smooth(cfg["taille_fond"], cfg["taille_proche"], here[3])) + cfg["ecart"] * ((f.mask * .618034) % 1 - .5)
        # devant un ennemi qui prépare son coup : il s'efface
        for o in foes:
            there = seen[o.mask]
            if o.ready and o.mask != f.mask and there and there[2] > here[2]:
                gap = math.hypot(here[0] - there[0], here[1] - there[1])
                reach = here[3] + there[3]
                rank = max(rank, (1 - _smooth(.5 * reach, reach, gap)) * cfg["efface"])
        out[f.mask] = min(max(rank, 0.0), 1.0) * spaced
    return out
