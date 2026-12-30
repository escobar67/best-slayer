"""Rang de lumière d'un ennemi dans la foule : la règle de Presentation/BSCrowdRank.cpp, en Python pur, pour les aperçus.
Le test cloud BestSlayer.Crowd.Rangs.CommeLesApercus relit des cas calculés ici : les deux ne peuvent pas s'écarter.

Rang rendu : -1 en pleine lumière et un cran au-dessus (il prépare un coup), entre -1 et 0 un Élite, 1 fond de foule. Un boss va de
0 à -1 avec l'effectif : c'est l'éclat de sa propre matière (rangs > boss_gain).
"""
import math
from collections import namedtuple

# mask : numéro ; at : milieu du corps (x, hauteur, z), m ; height : hauteur, m ; ready : prépare un coup ou frappe ;
# fought : frappé il y a peu, il ne s'efface pas ; near : à portée du héros, il s'efface moins ;
# wide : largeur couverte, en part de la hauteur
Foe = namedtuple("Foe", "mask at height elite boss ready fought wide near", defaults=(False, .56, False))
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

    def touch(a, b):
        """De 0 à 1, combien deux corps se touchent à l'écran."""
        reach = a[3] + b[3]
        return 1 - _smooth(.5 * reach, reach, math.hypot(a[0] - b[0], a[1] - b[1]))
    near, elite = cfg["proche"], -cfg.get("elite", 0)
    for f in foes:
        here = seen[f.mask]
        if f.ready:
            out[f.mask] = -min(2 * spaced, 1.0)
        elif f.boss or here is None:
            out[f.mask] = -spaced if f.boss else 0.0
        elif f.elite:
            out[f.mask] = elite * spaced
        else:
            # la taille à l'écran dit à la fois la distance et la stature
            rank = near + (1 - near) * (1 - _smooth(cfg["taille_fond"], cfg["taille_proche"], here[3]))
            # contre un ennemi qui prépare son coup, un Élite ou le boss : il recule à mesure qu'il le touche
            rank = max([rank] + [cfg["efface"] * touch(here, seen[o.mask]) for o in foes if (o.ready or o.elite or o.boss) and seen[o.mask]])
            # l'écart tire un corps sur deux vers la lumière, l'autre vers l'ombre, sauf devant celui qui frappe : là, chacun s'efface
            masks = max([0.0] + [cfg["efface"] * touch(here, seen[o.mask]) for o in foes if o.ready and seen[o.mask] and seen[o.mask][2] > here[2]])
            rank = max(rank + cfg["ecart"] * ((f.mask * .618034 % 1 >= .5) - rank), masks)
            out[f.mask] = min(max(rank, 0.0), 1.0) * spaced
    return out


def covers(body, foes, eye, look):
    """Part d'un boss que ce corps couvre à l'écran (FBSCrowdRank::Covers)."""
    if body.boss:
        return 0.0
    mine, most = _seen(body, eye, look), 0.0
    common = lambda a, ha, b, hb: max(min(a + ha, b + hb) - max(a - ha, b - hb), 0.0)
    for f in foes:
        boss = _seen(f, eye, look) if f.boss else None
        if mine and boss and boss[2] > mine[2]:
            wide = common(mine[0], mine[3] * body.wide, boss[0], boss[3] * f.wide)
            most = max(most, wide * common(mine[1], mine[3], boss[1], boss[3]) / (boss[3] ** 2 * 4 * f.wide))
    return min(most, 1.0)


def covered(foes, eye, look, cfg):
    """Somme de ces parts pour toute la foule (FBSCrowdRank::CoveredBy)."""
    return sum(covers(f, foes, eye, look) for f in foes) if cfg["voile"].get("part_petite", 0) else 0.0


def strength(body, veil):
    """Combien ce corps s'efface au plus (FBSCrowdRank::StepVeil)."""
    ready = veil.get("force_attaque", 0)
    return ready if body.ready else veil.get("force_pres", ready) if body.near else veil["force"]


def hides(body, foes, eye, look, cfg, total=0.0):
    """Ce qui décide de l'effacement, à comparer à voile > part (FBSCrowdRank::Hides) ; total : covered()."""
    veil = cfg["voile"]
    if body.fought or not strength(body, veil):
        return 0.0
    part, small = covers(body, foes, eye, look), veil.get("part_petite", 0)
    alone = part if body.elite or body.height >= veil["grand_m"] else 0.0
    return max(alone, min(veil["part"] * min(part / small, total / veil["part_foule"]), 1.0)) if small else alone


def window(foes, eye, look):
    """Place du boss à l'écran : milieu, demi-largeur, demi-hauteur (tangentes) ; None s'il n'est pas devant la caméra."""
    for f in foes:
        boss = _seen(f, eye, look) if f.boss else None
        if boss:
            return boss[0], boss[1], boss[3] * f.wide, boss[3]
    return None


def opening(place, x, y, soft):
    """FBSCrowdWindow::OpenAt : 1 sur le boss, 0 au-delà du bord fondu."""
    return 1 - _smooth(1.0, 1.0 + soft, (((x - place[0]) / place[2]) ** 4 + ((y - place[1]) / place[3]) ** 4) ** .25)
