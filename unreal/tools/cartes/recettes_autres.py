"""Recettes des mutateurs, des objets uniques, des duels et des cartes croisées. Voir recettes.py."""
from recettes import (S, ancre, anneau, arc, bloc, botte, boule, carte, chaine, charge, copie, couronne, cristal, croix, cs, epee, fissuree, goutte, lame, lueur,
                      marteau, math, modele, plaque, pointe, poignee, pose, rempart, rivet, rivets, roue, sablier, sceau, tour, tube)


# --- Objets réemployés -------------------------------------------------------------------------------------------------------

def heaume(teinte="melee", cornes=0, mat="fer", vif=6, crete=False):
    """Heaume fermé : fente en T éclairée du dedans, soudures, joues à crans ; cornes : longueur, 0 pour aucune."""
    p = [tour([(0, .72), (.26, .68), (.44, .52), (.53, .26), (.54, -.10), (.50, -.44), (.40, -.66), (.36, -.66), (.0, -.60)], mat, 20, 40, .0)]
    p.append(plaque([(-.36, .16), (-.05, .06), (.05, .06), (.36, .16), (.34, .02), (.07, -.10), (.05, -.50), (-.05, -.50), (-.07, -.10), (-.34, .02)], .05, charge(teinte, vif), 0, 0))
    pose(p[-1], (0, -.47, 0))
    for s in (-1, 1):  # deux joues qui serrent la fente
        c = [(s * .085, .10), (s * .40, .22), (s * .47, -.06), (s * .40, -.50), (s * .20, -.70), (s * .085, -.56), (s * .10, -.12), (s * .36, .0), (s * .37, .08)]
        p.append(pose(plaque(c, .10, mat, .02, 1), (s * .03, -.50, 0), (0, 0, s * 16)))
    p.append(pose(plaque([(-.46, .24), (.46, .24), (.40, .34), (.08, .30), (0, .18), (-.08, .30), (-.40, .34)], .12, "sombre", .02, 1), (0, -.46, 0)))
    p.append(tour([(.50, -.62), (.60, -.60), (.62, -.52), (.55, -.48)], "sombre", 24, 30, .012))
    for a in (-150, -120, -60, -30):
        x, y = cs(.56, a)
        p.append(rivet((x, y, .29), .032, "laiton", (x, y, 0)))
    if crete:
        p.append(pose(plaque([(-.50, .0), (-.30, .34), (.10, .44), (.44, .26), (.54, .0)], .09, mat, .02, 3), (0, 0, .46), (0, 0, 78)))
    if cornes:
        for s in (-1, 1):
            pts = [(s * (.42 + .50 * math.sin(1.7 * t) * cornes), -.05 - .10 * t, .34 + 1.0 * t ** 1.4 * cornes) for t in (k / 7 for k in range(8))]
            p.append(tube(pts, .135, "os", 10, [1.15, 1.05, .95, .82, .66, .48, .28, .06]))
            p.append(pose(tour([(.13, -.05), (.18, -.04), (.18, .05), (.13, .06)], "laiton", 14, 30, .012), (s * .45, -.05, .36), (0, s * 42, 0)))
    return p


def poing(teinte="melee", mat="fer", vif=6):
    """Gantelet fermé, phalanges vers la gauche, manchette à droite."""
    p = [bloc(.72, .66, .70, mat, .10)]
    for k in range(4):
        z = .33 - .215 * k
        p.append(pose(bloc(.34, .40, .195, mat, .055), (-.46, -.06, z), (0, 0, -8)))
        p.append(pose(plaque([(-.13, -.085), (.12, -.095), (.17, 0), (.12, .095), (-.13, .085), (-.22, 0)], .10, "acier", .025, 0), (-.40, -.32, z), (0, 0, -14)))
        p.append(pose(bloc(.05, .30, .13, fissuree(mat, teinte, vif, 5, .06), .02), (-.645, -.06, z)))
    p.append(pose(bloc(.42, .20, .22, mat, .07), (-.16, -.42, .10), (0, 34, 0)))
    for x, r in ((.42, .36), (.62, .40), (.84, .46)):
        p.append(pose(tour([(r - .05, -.12), (r, -.11), (r + .03, .08), (r - .02, .12), (r - .08, .10)], mat, 14, 30, .015), (x, 0, 0), (0, 90, 0)))
    p.append(pose(tour([(0, 0), (.40, 0), (.40, .02), (0, .03)], "sombre", 14), (.90, 0, 0), (0, 90, 0)))
    for z in (-.17, .17):
        p.append(rivet((.12, -.34, z), .045, "laiton"))
    return p


def coeur(teinte="melee", mat="fer", force=8, large=.06):
    """Cœur de fer : deux lobes martelés, une couture, trois tuyères."""
    c = [(0, -.92), (-.34, -.62), (-.66, -.20), (-.74, .18), (-.58, .48), (-.30, .56), (-.06, .40), (0, .30), (.08, .42), (.32, .58), (.60, .46), (.74, .14), (.64, -.22), (.34, -.62)]
    p = [plaque(c, .36, fissuree(mat, teinte, force, 1.9, large), .13, 1), plaque([(-.045, -.84), (.045, -.84), (.06, .34), (-.06, .34)], .44, "sombre", .02, 0)]
    for z in (-.60, -.30, .0, .24):
        p.append(pose(bloc(.26, .05, .055, "acier", .015), (0, -.23, z), (0, 12 if z in (-.60, .0) else -12, 0)))
    for x, z, a, r in ((-.24, .54, -14, .13), (.10, .46, 6, .16), (.40, .52, 26, .10)):
        p.append(pose(tour([(r, 0), (r * .92, .26), (r * 1.25, .28), (r * 1.25, .38), (r * .7, .38), (r * .6, .20), (0, .18)], mat, 16, 30, .01), (x, 0, z), (0, a, 0)))
        p.append(pose(tour([(0, .24), (r * .66, .24), (0, .30)], charge(teinte, 6), 14), (x, 0, z), (0, a, 0)))
    return p


def ecu(mat="fer", teinte=None, force=7, large=.05, echelle=1.8):
    """Écu de guerre : champ, bordure rivetée, arête, umbo."""
    c = [(-.70, .80), (0, .92), (.70, .80), (.70, .10), (.48, -.50), (0, -1.0), (-.48, -.50), (-.70, .10)]
    m = fissuree(mat, teinte, force, echelle, large) if teinte else mat
    p = [plaque([(x * .90, z * .90) for x, z in c], .12, m, .02, 1), plaque(c, .20, "sombre" if mat != "sombre" else "fer", .035, 2, [[(x * .80, z * .82) for x, z in c][::-1]])]
    p.append(plaque([(-.05, -.80), (.05, -.80), (.07, .76), (-.07, .76)], .20, mat, .03, 0))
    p.append(pose(tour([(.26, 0), (.24, .10), (.10, .20), (0, .22)], mat, 18, 40, .01), (0, -.06, .10), (90, 0, 0)))
    for x, z in c:
        p.append(rivet((x * .90, -.11, z * .905), .042, "laiton"))
    return p


def livre(ouvert=True, teinte="canal", mat="cuir"):
    """Grimoire ferré, ouvert vers nous : pages qui brillent, coins de métal."""
    p = []
    for s in (-1, 1):
        q = [plaque([(0, -.62), (s * .96, -.62), (s * .96, .62), (0, .62)], .08, mat, .02, 1)]
        q.append(pose(plaque([(s * .03, -.55), (s * .88, -.55), (s * .88, .55), (s * .03, .55)], .16, "os", .03, 0), (0, -.11, 0)))
        for k in range(6):
            l = (.62, .50, .66, .40, .58, .30)[k]
            q.append(pose(bloc(l, .02, .040, charge(teinte, 5), .006), (s * (.12 + l / 2), -.205, .38 - .15 * k)))
        for z in (-.56, .56):
            q.append(pose(plaque([(-.13, -.13), (.13, -.13), (.13, .13)] if s * z > 0 else [(-.13, .13), (.13, -.13), (.13, .13)], .12, "laiton", .015, 0), (s * .86, 0, z), (0, 0, 0), (s, 1, 1)))
        p += pose(q, (0, 0, 0), (0, 0, s * 20))
    p.append(tube([(0, .05, -.64), (0, .05, .64)], .10, mat, 12))
    return p


def carton(mat="sombre", teinte=None, vif=5, l=.95, h=1.42):
    """Dos d'une carte forgée : plaque, cadre, losange."""
    c = [(-l / 2, -h / 2 + .08), (-l / 2 + .08, -h / 2), (l / 2 - .08, -h / 2), (l / 2, -h / 2 + .08), (l / 2, h / 2 - .08), (l / 2 - .08, h / 2), (-l / 2 + .08, h / 2), (-l / 2, h / 2 - .08)]
    p = [plaque([(x * .94, z * .94) for x, z in c], .05, mat, .01, 0), plaque(c, .10, "fer", .02, 1, [[(x * .82, z * .87) for x, z in c][::-1]])]
    los = [(0, -.30), (.19, 0), (0, .30), (-.19, 0)]
    p.append(pose(plaque(los, .10, charge(teinte, vif) if teinte else "fer", .025, 0), (0, -.04, 0)))
    for z in (-.50, .50):
        p.append(pose(plaque([(x * .32, y * .32) for x, y in los], .08, charge(teinte, vif) if teinte else "fer", .012, 0), (0, -.04, z)))
    return p


def cuirasse(teinte="melee", mat="fer", force=8, large=.05):
    p = [plaque([(-.34, .74), (-.16, .60), (.16, .60), (.34, .74), (.60, .62), (.56, .20), (.62, -.10), (.44, -.62), (0, -.78), (-.44, -.62), (-.62, -.10), (-.56, .20), (-.60, .62)], .34, fissuree(mat, teinte, force, 1.9, large), .12, 1)]
    for s in (-1, 1):
        p.append(pose(plaque([(-.24, -.18), (.22, -.22), (.26, .10), (.02, .20), (-.24, .12)], .10, mat, .04, 1), (s * .26, -.21, .30), (0, s * 8, s * 14)))
        for j in range(3):
            p.append(pose(plaque([(-.22, -.08), (.24, -.10), (.25, .08), (-.21, .09)], .08, mat, .025, 1), (s * .24, -.20 + .02 * j, -.06 - .19 * j), (0, s * -12, s * 12)))
        p.append(pose(boule(.30, mat, (1, .8, .8), sub=3), (s * .72, 0, .60)))
        p.append(pose(tour([(.24, 0), (.30, .02), (.30, .09), (.24, .10)], "laiton", 20, 30, .01), (s * .76, 0, .55), (0, s * 62, 0)))
    p.append(plaque([(-.05, -.76), (.05, -.76), (.06, .58), (-.06, .58)], .46, "sombre", .025, 0))
    return p


def poids(teinte=None, r=.62):
    """Poids de fonte : tronc à huit pans, anse."""
    m = fissuree("sombre", teinte, 9, 1.7, .05) if teinte else "sombre"
    p = [tour([(0, -.70), (r * 1.10, -.70), (r * 1.16, -.60), (r * .92, .22), (r * .70, .38), (r * .34, .44), (0, .44)], m, 8, None, .04)]
    p.append(tour([(r * 1.10, -.46), (r * 1.17, -.45), (r * 1.13, -.30), (r * 1.06, -.30)], "fer", 8, None, .015))
    p.append(tube([(-.26, 0, .38), (-.33, 0, .68), (-.18, 0, .88), (.18, 0, .88), (.33, 0, .68), (.26, 0, .38)], .085, "fer", 12))
    return p


def flacon(r=.26, h=.9, teinte=None, casse=False):
    p = [tour([(0, -h / 2), (r, -h / 2), (r * 1.04, -h * .2), (r * .92, h * .12), (r * .42, h * .30), (r * .40, h * .42)], charge(teinte, 5) if teinte else "sombre", 20, 40)]
    for z in (-h * .42, -h * .02):
        p.append(tour([(r * .96, z), (r * 1.14, z + .01), (r * 1.14, z + .08), (r * .96, z + .09)], "fer", 22, 30, .01))
    p.append(tour([(0, h * .38), (r * .56, h * .38), (r * .60, h * .52), (r * .4, h * .60), (0, h * .60)], "laiton", 14, 30, .012))
    return p


def _jeter(objets):
    for o in objets:
        S.bpy.data.objects.remove(o)


def _dalles(z=-.78, n=4, t=1.0):
    for k in range(n):
        x = (-.75 + 1.5 * k / max(n - 1, 1)) * t
        s = 1 if x > 0 else -1
        c = [(-.30, -.08), (.26, -.10), (.32, .05), (.05, .11), (-.28, .07)]
        pose(plaque(c, .55, "pierre", .03, 1), (x, S.R.uniform(-.1, .15), z - .05 * abs(x)), (0, -s * S.R.uniform(6, 20), S.R.uniform(-15, 15)), S.R.uniform(.8, 1.15))


# --- Repli, puis les huit uniques : l'or des récompenses --------------------------------------------------------------------

@carte("defaut", "or", lambda T, A: [T.fumee((.5, .5), .36)], lambda T, A: [T.etincelles((.42, .34), 22, .32, vers=-80, ouvert=2.4)])
def _():
    # L'enclume : la carte n'est pas encore forgée
    c = [(-1.0, .34), (.62, .34), (.62, .06), (.26, -.02), (.18, -.30), (.42, -.52), (.42, -.70), (-.42, -.70), (-.42, -.52), (-.20, -.30), (-.28, -.02), (-.60, .08)]
    pose([plaque(c, .46, "fer", .05, 2), pose(bloc(.52, .16, .07, charge("or", 6), .02), (-.10, 0, .38), (0, 0, 20))], (0, 0, 0), (12, 0, -24))
    lueur((-.1, -.4, .7), "or", 6)


OR = dict(teinte="or")


@carte("unique_lame", "or", lambda T, A: [T.fumee((.5, .5), .42), T.traine(arc((.18, .92), .86, -70, -30), 90, 16)], lambda T, A: [T.etincelles((.62, .32), 20, .34), T.eclair((.48, .52), (.84, .14), 7, 3)])
def _():
    l = [plaque([(-.16, 0), (.16, 0), (.20, .30), (.11, .62), (.17, 1.20), (0, 1.78), (-.17, 1.20), (-.11, .62), (-.20, .30)], .10, "acier", .035, 1), plaque([(-.035, .10), (.035, .10), (.02, 1.40), (-.02, 1.40)], .13, charge("or", 7), .01, 0)]
    l += poignee(.46, .30, "laiton", .055)
    for s in (-1, 1):
        l.append(plaque([(0, -.06), (s * .24, .02), (s * .46, .24), (s * .40, .02), (s * .22, -.14)], .10, "laiton", .025, 1))
    pose(l, (-.50, 0, -.58), (6, 38, -14))


@carte("unique_sceau", "or", lambda T, A: [T.fumee((.5, .5), .46), T.onde((.5, .5), .45, 11, casse=.3)], lambda T, A: [T.etincelles((.5, .5), 18, .46, depart=.32)])
def _():
    d = tour([(0, -.10), (.62, -.10), (.78, -.04), (.80, .04), (.74, .10), (.62, .06), (0, .05)], "laiton", 40, 30, .012)
    pose(d, tourne=(90, 0, 0))
    for k in range(6):
        pose(plaque([(-.07, .20), (.07, .20), (.12, .44), (0, .60), (-.12, .44)], .08, "fer", .02, 1), (0, -.10, 0), (0, 60 * k, 0))
        pose(plaque([(-.03, .24), (.03, .24), (.04, .40), (0, .48), (-.04, .40)], .06, charge("or", 6), .008, 0), (0, -.14, 0), (0, 60 * k + 30, 0))
    cristal(.30, .26, charge("or", 8)).location = (0, -.16, -.06)
    for a in (205, 335):
        x, z = cs(.80, a)
        pose(plaque([(-.13, 0), (.13, 0), (.20, -.60), (.02, -.50), (-.16, -.62)], .04, "drap", .02, 2), (x * .6, .10, z - .1), (0, 12 if x < 0 else -12, 0))


@carte("unique_marque", "or", lambda T, A: [T.flammes((A["fer"][0][0], A["fer"][0][1] + .06), .30, .34, 10)], lambda T, A: [T.etincelles(A["fer"][0], 24, .34)])
def _():
    # Le fer à marquer, chauffé à blanc
    m = [tube([(0, 0, 0), (0, 0, 1.55)], .065, "fer", 10), tour([(0, 1.40), (.09, 1.42), (.10, 1.80), (.07, 1.95), (0, 1.96)], "bois", 12, 40)]
    m += [pose(anneau(.42, ((-.05, -.07), (.05, -.07), (.05, .07), (-.05, .07)), fissuree("fer", "or", 10, 3.0, .10), bord=.015), (0, 0, -.40)), pose(bloc(.70, .13, .09, charge("or", 7), .02), (0, 0, -.40), (0, 45, 0)), pose(bloc(.70, .13, .09, charge("or", 7), .02), (0, 0, -.40), (0, -45, 0)), pose(plaque([(-.12, -.05), (.12, -.05), (.06, .16), (-.06, .16)], .14, "fer", .02, 0), (0, 0, .02))]
    pose(m, (-.36, -.1, -.34), (0, 38, 24))
    ancre("fer", (0, 0, -.40), m[2])
    lueur((-.6, -.6, -.6), "or", 8)


@carte("unique_relique", "or", lambda T, A: [T.fumee((.5, .46), .44)] + [T.traine([(.5, .46), (.5 + .30 * c, .46 + .30 * s), (.5 + .50 * c, .46 + .50 * s)], 30, 6) for c, s in (cs(1, a) for a in (-90, -40, -140, 5, 175))], lambda T, A: [T.etincelles((.5, .44), 16, .34)])
def _():
    # Un reliquaire : la cage garde un éclat
    tour([(0, -1.0), (.52, -1.0), (.56, -.92), (.40, -.80), (.20, -.72), (.16, -.60), (.42, -.50), (.46, -.42), (0, -.42)], "laiton", 8, None, .02)
    tour([(0, .56), (.46, .56), (.50, .62), (.36, .78), (.16, .92), (.07, 1.06), (.09, 1.14), (0, 1.24)], "laiton", 8, None, .02)
    for k in range(4):
        x, y = cs(.40, 45 + 90 * k)
        tube([(x, y, -.46), (x * 1.18, y * 1.18, .05), (x, y, .60)], .05, "fer", 8)
    cristal(.44, .24, charge("or", 8)).location = (0, 0, -.12)
    lueur((0, -.7, .05), "or", 6)


@carte("unique_garde", "or", lambda T, A: [T.fumee((.5, .5), .46), T.onde((.5, .5), .46, 12, casse=.35)], lambda T, A: [T.etincelles((.5, .46), 16, .44, depart=.3)])
def _():
    e = ecu("fer", "or", 8, .045)
    e.append(pose(cristal(.30, .24, charge("or", 8)), (0, -.22, -.05)))
    for s in (-1, 1):  # deux ailes de laiton repliées
        for j in range(3):
            e.append(pose(plaque([(0, 0), (s * .20, .12), (s * .62 - s * .1 * j, .52), (s * .34, .10), (s * .10, -.10)], .07, "laiton", .02, 1), (s * .16, -.16 - .03 * j, .16 - .22 * j), (0, 0, s * 10)))
    pose(e, tourne=(0, 0, 18))


@carte("unique_coeur", "or", lambda T, A: [T.fumee((.5, .5), .48)], lambda T, A: [T.etincelles((.5, .5), 20, .44, depart=.28), T.eclair((.5, .5), (.12, .20), 7, 3), T.eclair((.5, .5), (.90, .30), 7, 3)])
def _():
    pose(coeur("or", "laiton", 9, .06), tourne=(0, 0, 14))
    lueur((0, -.9, 0), "or", 4)


@carte("unique_eclat", "or", lambda T, A: [T.fumee((.5, .5), .42), T.traine([(.5, .98), (.5, .7), (.5, .5)], 90, 12)], lambda T, A: [T.etincelles((.5, .42), 22, .40)])
def _():
    # Un éclat trop grand pour la griffe qui le tient
    pose(cristal(1.25, .52, charge("or", 5.5), 6), (0, 0, -.24), (0, 10, 0))
    for k in range(4):
        a = 90 * k + 40
        x, y = cs(1, a)
        tube([(x * .16, y * .16, -.98), (x * .50, y * .50, -.70), (x * .54, y * .54, -.30), (x * .34, y * .34, .02), (x * .26, y * .26, .10)], .08, "fer", 8, [1.2, 1.1, 1, .7, .2])
    tour([(0, -1.16), (.26, -1.14), (.30, -1.02), (.20, -.88), (0, -.86)], "laiton", 12, 30, .015)


@carte("unique_serment", "or", lambda T, A: [T.fumee((.5, .5), .44)], lambda T, A: [T.etincelles((.5, .5), 22, .34), T.onde((.5, .5), .16, 9, casse=.4)])
def _():
    # Deux anneaux de fer pris l'un dans l'autre, soudés à l'or
    c = ((-.10, -.12), (.08, -.14), (.12, .0), (.08, .14), (-.10, .12))
    pose([anneau(.60, c, "fer", bord=.02, use=.008)] + [pose(bloc(.10, .04, .05, charge("or", 5), .008), (cs(.60, a)[0], -.15, cs(.60, a)[1]), (0, -a, 0)) for a in range(0, 360, 36)], (-.36, 0, .10), (24, 0, 20))
    pose([anneau(.60, c, "laiton", bord=.02, use=.008)] + [rivet((cs(.60, a)[0], -.14, cs(.60, a)[1]), .035, "fer") for a in range(18, 378, 36)], (.36, 0, -.10), (-30, 0, 16))
    boule(.15, charge("or", 8), facettes=True, sub=2).location = (0, -.30, -.32)


# --- Mutateurs : les règles de la partie -------------------------------------------------------------------------------------

@carte("mut_gravite_lunaire", "froid", lambda T, A: [T.fumee((.5, .44), .44)] + [T.traine([(x, .98), (x + .01, .84), (x, y)], 34, 7) for x, y in ((.24, .74), (.44, .80), (.64, .78), (.82, .70))], lambda T, A: [T.etincelles((.5, .76), 14, .40, vers=-90, ouvert=1.2)])
def _():
    # Une lune de pierre soulève l'enclume et les dalles
    pose(boule(.56, "pierre", sub=4), (0, .1, .40))
    for x, z, r in ((-.20, .62, .15), (.22, .42, .20), (-.12, .22, .11), (.10, .76, .09), (-.36, .36, .09)):
        y = -math.sqrt(max(.56 ** 2 - x * x - (z - .4) ** 2, .01)) + .1
        n = S.Vector((x, y - .1, z - .4)).normalized()
        o = tour([(r, 0), (r * 1.18, .035), (r * .82, .045), (r * .70, -.01)], "pierre", 16, 60)
        o.matrix_world = S.Matrix.Translation((x, y, z)) @ n.to_track_quat("Z", "Y").to_matrix().to_4x4()
        d = tour([(0, 0), (r * .8, .012), (0, .013)], charge("froid", 2.5), 14)
        d.matrix_world = o.matrix_world.copy()
    for x, z, t, a in ((-.66, -.44, 1.0, 14), (-.10, -.62, 1.2, -8), (.58, -.42, .9, -20), (.86, -.10, .5, 30), (-.92, -.04, .5, -30)):
        pose(plaque([(-.24, -.08), (.22, -.10), (.28, .04), (.04, .10), (-.24, .07)], .40, "pierre", .03, 1), (x, 0, z), (S.R.uniform(-20, 20), a, S.R.uniform(-30, 30)), t)


@carte("mut_sang_chaud", "melee", lambda T, A: [T.fumee((.5, .30), .34), T.flammes((.5, .36), .34, .32, 11)], lambda T, A: [T.etincelles((.5, .28), 20, .32, vers=-90, ouvert=2.0)])
def _():
    # Le hanap déborde, brûlant
    tour([(0, -1.0), (.44, -1.0), (.46, -.92), (.22, -.82), (.10, -.66), (.15, -.56), (.10, -.46), (.30, -.36), (.58, -.10), (.66, .30), (.62, .46), (.56, .44), (.56, .24), (0, .24)], "fer", 24, 40, .0)
    tour([(0, .34), (.58, .34), (.60, .38), (0, .44)], charge("melee", 6), 24, 40)
    tour([(.62, -.02), (.69, .0), (.71, .14), (.66, .15)], "laiton", 30, 30, .012)
    for a, l in ((-118, .55), (-80, .85), (-50, .40), (-150, .35)):
        x, y = cs(.665, a)
        tube([(x, y, .44), (x * 1.04, y * 1.04, .30), (x * 1.02, y * 1.02, .40 - l * .8), (x * .92, y * .92, .40 - l)], .06, charge("melee", 5), 8, [1.2, .9, .7, 1.3])
    for x, z, r in ((-.24, .62, .10), (.16, .72, .13), (.34, .56, .07)):
        boule(r, charge("melee", 5), sub=3).location = (x, -.1, z)
    lueur((0, -.5, .7), "melee", 6)


@carte("mut_nuit_neon", "faille", lambda T, A: [T.fumee((.5, .54), .52)], lambda T, A: [T.etincelles((.5, .54), 12, .46, depart=.34)], expo=.80)
def _():
    # La lanterne est éteinte : ce sont les yeux qui éclairent
    tour([(0, -.96), (.50, -.96), (.54, -.86), (.44, -.78), (0, -.78)], "sombre", 6, None, .02)
    tour([(0, .56), (.50, .56), (.56, .64), (.40, .80), (.16, .94), (0, .96)], "sombre", 6, None, .02)
    for k in range(6):
        x, y = cs(.46, 60 * k)
        tube([(x, y, -.80), (x, y, .58)], .045, "fer", 8)
    tour([(.42, -.78), (.43, -.78), (.43, .56), (.42, .56)], "obsidienne", 6)
    anneau(.17, ((-.03, -.03), (.03, -.03), (.03, .03), (-.03, .03)), "fer", bord=.01).location = (0, 0, 1.12)
    for x, z, t in ((-.17, .10, 1.0), (.17, .10, 1.0), (-.20, -.42, .55), (.06, -.46, .55)):
        s = 1 if x < 0 else -1
        pose(plaque([(-.12, .03 * s + .02), (.0, .08), (.12, -.03 * s + .02), (.02, -.05)], .03, charge("faille", 9), .004, 0), (x, -.45, z), (0, s * 12, 0), t)


@carte("mut_cadence_folle", "ivoire", lambda T, A: [T.traine(arc((.5, .5), .44, 60 * k, 60 * k + 52), 60, 10) for k in range(6)], lambda T, A: [T.etincelles((.68, .34), 20, .30), T.etincelles((.32, .70), 14, .24)], doubles=[(.02, -.02, .30)])
def _():
    # Trois rouages lancés trop vite
    for x, z, r, d, a in ((-.34, -.34, .62, 11, 6), (.42, .30, .74, 13, 0), (.52, -.72, .36, 8, 14)):
        pose([roue(r, d, r * .20, .22, .40, "fer"), roue(r * .56, 6, .05, .30, .55, "laiton"), tour([(0, 0), (.09, 0), (.09, .05), (0, .08)], "acier", 12)], (x, 0, z), (0, a, 0))
        pose(boule(r * .16, charge("ivoire", 5), sub=2, facettes=True), (x, -.12, z))


@carte("mut_double_boss", "feu", lambda T, A: [T.fumee((.5, .5), .50), T.flammes((.5, .78), .80, .56, 18)], lambda T, A: [T.etincelles((.5, .70), 24, .46, vers=-90, ouvert=2.4)], remplit=.90)
def _():
    pose(heaume("feu", .80), (.46, .35, .10), (0, 8, 20), .92)
    pose(heaume("feu", .80), (-.42, -.25, -.12), (0, -8, -22), 1.0)


@carte("mut_maree", "canal", lambda T, A: [T.traine([(-.02, y), (.24, y - .10), (.50, y - .02), (.76, y - .12), (1.02, y - .04)], 90, 20) for y in (.80, .92)], lambda T, A: [T.onde((.24, .30), r, 10, casse=.3, de=130, a=290) for r in (.16, .25, .34)] + [T.etincelles((.24, .32), 14, .26, vers=200, ouvert=1.6)])
def _():
    # Le cor de guerre ne se tait plus
    pts = [(-.70 + 1.55 * t, 0, .34 - .95 * math.sin(math.pi * t * .62) + .62 * t * t) for t in (k / 11 for k in range(12))]
    tube(pts, .30, "os", 16, [1.0, .92, .84, .76, .68, .60, .52, .45, .38, .32, .26, .22])
    for i, r in ((0, .34), (3, .25), (7, .16)):
        d = S.Vector(pts[i + 1]) - S.Vector(pts[i])
        o = tour([(r - .03, -.07), (r + .03, -.06), (r + .04, .06), (r - .03, .07)], "laiton", 24, 30, .012)
        o.matrix_world = S.Matrix.Translation(pts[i]) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4()
    d = (S.Vector(pts[0]) - S.Vector(pts[1])).to_track_quat("Z", "Y").to_matrix().to_4x4()
    o = tour([(0, .02), (.27, .02), (0, .03)], charge("canal", 5), 24)
    o.matrix_world = S.Matrix.Translation(pts[0]) @ d
    chaine([(-.42, -.1, -.10), (.0, -.15, -.92), (.55, -.1, -.30)], .075, .024, "fer")


@carte("mut_poids_lourds", "melee", lambda T, A: [T.onde((.5, .86), .47, 14, ecrase=.24, casse=.25)], lambda T, A: [T.etincelles((.5, .86), 24, .44, vers=-90, ouvert=2.8)])
def _():
    pose(poids("melee"), (0, 0, .10), (0, 6, 12), 1.15)
    _dalles(-.80, 4, 1.1)


@carte("mut_fourmiliere", "faille", lambda T, A: [T.fumee((.5, .5), .46)], lambda T, A: [T.etincelles((.5, .5), 14, .46, depart=.3)], remplit=.92)
def _():
    # Une fourmi de fer, puis sa suite
    def fourmi():
        f = [boule(.30, fissuree("sombre", "faille", 9, 3.0, .07), (1.25, .95, .85), sub=3), boule(.17, "fer", (1.2, 1, .9), sub=3), boule(.21, "fer", (1.05, 1, .9), sub=3)]
        for o, x in zip(f, (.50, .06, -.32)):
            o.location = (x, 0, .06 if x == .5 else 0)
        for s in (-1, 1):
            f.append(tube([(-.44, s * .06, -.06), (-.66, s * .15, -.12), (-.74, s * .02, -.16)], .045, "acier", 6, [1.2, 1, .2]))
            f.append(tube([(-.40, s * .08, .12), (-.56, s * .16, .36), (-.80, s * .20, .34)], .022, "fer", 6))
            f.append(pose(boule(.045, charge("faille", 8), sub=2), (-.46, s * .12, .06)))
            for j, dx in enumerate((-.22, .04, .30)):
                f.append(tube([(.06, s * .10, -.02), (dx, s * .42, .24), (dx * 1.7, s * .62, -.36)], .038, "fer", 6, [1.1, .9, .3]))
        return f
    f = fourmi()
    for x, y, z, t, a in ((.62, .6, .62, .62, 14), (-.34, .5, .70, .52, -20), (.86, .1, -.14, .52, 34), (-.14, -.4, -.32, 1.35, 16)):
        pose(copie(f), (x, y, z), (26, 0, a), t)
    _jeter(f)


@carte("mut_semelles_de_plomb", "acier", lambda T, A: [T.onde((.5, .86), .46, 13, ecrase=.24, casse=.3)], lambda T, A: [T.etincelles((.5, .88), 18, .42, vers=-90, ouvert=2.8)])
def _():
    b = botte("fer")
    b += [plaque([(-1.05, -.44), (.36, -.44), (.36, -.09), (-1.0, -.09)], .56, "sombre", .05, 1), pose(boule(.05, charge("acier", 5)), (-.4, -.30, -.27))]
    for x in (-.80, -.10, .20):
        b.append(rivet((x, -.29, -.27), .06, "acier"))
    pose(b, (.20, -.1, -.16), (0, 0, 24), 1.05)
    chaine([(.45, .0, .28), (.86, .05, -.10), (.92, .1, -.52)], .09, .028, "fer")
    pose(boule(.26, "sombre", sub=3), (.92, .1, -.66))
    _dalles(-.82, 3, 1.0)


@carte("mut_pieds_brulants", "feu", lambda T, A: [T.traine([(1.0, .84), (.74, .82), (.42, .80)], 150, 24), T.flammes((.60, .84), .62, .54, 18, -.6)], lambda T, A: [T.etincelles((.44, .82), 26, .42, vers=-30, ouvert=1.6)])
def _():
    pose(botte(fissuree("fer", "feu", 9, 2.4, .06)), (.12, -.1, -.42), (0, 16, 18), 1.12)
    pose(plaque([(-.95, -.05), (.27, -.05), (.27, .03), (-.90, .03)], .34, charge("feu", 6), .01, 0), (.10, -.1, -.56), (0, 16, 18), 1.10)
    lueur((-.1, -.6, -.6), "feu", 8)


@carte("mut_grimoire_ouvert", "canal", lambda T, A: [T.fumee((.5, .36), .44)] + [T.traine([(.5, .62), (.5 + dx, .36), (.5 + 1.5 * dx, .06)], 60, 10) for dx in (-.20, 0, .20)], lambda T, A: [T.etincelles((.5, .44), 22, .40, vers=-90, ouvert=1.8)])
def _():
    pose(livre(), (0, 0, -.16), (-38, 0, 0), 1.0)
    lueur((0, -.7, .4), "canal", 7)


@carte("mut_poings_dabord", "ivoire", lambda T, A: [T.traine([(1.0, .30), (.70, .42), (.30, .50)], 160, 26)], lambda T, A: [T.etincelles((.16, .52), 26, .32, vers=180, ouvert=2.4), T.onde((.17, .52), .15, 10, casse=.35)], doubles=[(.10, -.045, .40), (.19, -.085, .20)])
def _():
    pose(poing("ivoire"), (.06, 0, -.02), (6, 14, 24), 1.05)


@carte("mut_souffle_court", "seve", lambda T, A: [T.flammes((.47, .40), .13, .30, 7, -.9), T.traine([(1.0, .22), (.78, .24), (.56, .30)], 60, 10, teinte="acier")], lambda T, A: [T.etincelles((.40, .30), 10, .22, vers=200, ouvert=1.4)])
def _():
    # Un bout de chandelle, le courant d'air est déjà là
    tour([(0, -.86), (.62, -.86), (.70, -.78), (.66, -.70), (.30, -.66), (.27, -.56), (0, -.56)], "fer", 20, 30, .015)
    tour([(0, -.58), (.27, -.58), (.28, -.10), (.24, .06), (.16, .02), (0, -.02)], "os", 16, 60)
    for a, l in ((-100, .30), (-55, .46), (-140, .38), (-20, .24)):
        x, y = cs(.275, a)
        tube([(x * .9, y * .9, .03), (x * 1.04, y * 1.04, -.06), (x * 1.06, y * 1.06, -l)], .045, "os", 8, [1, .8, 1.2])
    tube([(0, 0, -.02), (-.02, 0, .10), (-.07, 0, .18)], .022, "sombre", 6)
    pose(tour([(0, -.10), (.09, -.04), (.10, .08), (.04, .28), (0, .40)], charge("seve", 7), 16, 60), (-.06, 0, .20), (0, -34, 0), .9)
    anneau(.17, ((-.035, -.04), (.035, -.04), (.035, .04), (-.035, .04)), "fer", bord=.01).location = (.80, 0, -.68)
    lueur((-.1, -.5, .3), "seve", 6)


@carte("mut_porte_unique", "faille", lambda T, A: [T.fumee((.5, .56), .44)], lambda T, A: [T.traine([(.5, .66), (.42, .84), (.30, 1.0)], 80, 12), T.traine([(.5, .66), (.58, .84), (.72, 1.0)], 80, 12), T.etincelles((.5, .66), 18, .38, vers=90, ouvert=2.2)])
def _():
    # Une herse levée, tout passe dessous
    h = [(-.86, -.96), (-.86, .20)] + [cs(.86, a) for a in range(168, 0, -12)] + [(.86, .20), (.86, -.96)]
    h = [(x, z + (.20 if 1 < k < len(h) - 2 else 0)) for k, (x, z) in enumerate(h)]
    c = [(x * .66, z * .72 - .08 if z > -.9 else -.965) for x, z in h][::-1]
    plaque(h, .50, "pierre", .05, 3, [c])
    plaque([(x * .68, z * .72 - .06 if z > -.9 else -.95) for x, z in h], .04, charge("faille", 5), 0, 0).location = (0, .30, 0)
    for k in range(5):
        x = -.44 + .22 * k
        pose(tour([(0, -.20), (.045, -.02), (.045, .90), (0, .92)], "fer", 8), (x, -.05, -.18))
    for z in (.06, .36):
        pose(bloc(1.05, .07, .08, "fer", .02), (0, -.05, z))
    pose(plaque([(-.16, -.16), (.16, -.16), (.11, .18), (-.11, .18)], .60, "pierre", .03, 1), (0, 0, .94))


@carte("mut_tetes_couronnees", "melee", lambda T, A: [T.fumee((.5, .5), .46)], lambda T, A: [T.etincelles((.5, .30), 20, .42, vers=-90, ouvert=2.6), T.eclair((.5, .22), (.14, .10), 7, 3), T.eclair((.5, .22), (.88, .12), 7, 3)])
def _():
    pose(heaume("melee"), (0, 0, -.28), (0, 0, 16), 1.12)
    pose(couronne(.56, .52, 7, "laiton", "melee"), (0, 0, .18), (10, 0, 16), 1.05)


@carte("mut_main_forcee", "or", lambda T, A: [T.fumee((.5, .5), .44)] + [T.traine([(.5, .5), (.5 + .32 * c, .5 + .32 * s), (.5 + .52 * c, .5 + .52 * s)], 36, 6) for c, s in (cs(1, a) for a in (-60, -120, 30, 150))], lambda T, A: [T.etincelles((.5, .5), 14, .40)])
def _():
    # Une seule carte, enchaînée
    pose(carton("sombre", "or", 7), (0, 0, 0), (0, 8, -16), 1.12)
    chaine([(-.98, -.10, .52), (-.40, -.26, .30), (.40, -.24, .02), (.98, -.05, -.20)], .125, .038, "fer")
    chaine([(-.98, -.05, -.42), (-.40, -.22, -.40), (.36, -.24, -.60), (.90, -.05, -.86)], .125, .038, "fer")


@carte("mut_murs_minces", "faille", lambda T, A: [T.fumee((.5, .5), .46), T.eclair((.46, .02), (.55, .98), 26, 6)], lambda T, A: [T.etincelles((.5, .5), 22, .42), T.eclair((.50, .40), (.94, .30), 7, 3), T.eclair((.48, .62), (.06, .74), 7, 3)], remplit=.90)
def _():
    # Le mur s'écarte autour de la déchirure
    for j in range(6):
        z = -.80 + .32 * j
        bord = .09 * math.sin(2.3 * j) + (.17 if j % 2 else .10)
        for s in (-1, 1):
            x = s * bord
            for k in range(3):
                l = (.34 if (j + k) % 2 else .46) * (1 if k else S.R.uniform(.7, 1.0))
                recul = .32 * max(0, 1 - k * .7)
                pose(bloc(l * .95, .34, .28, "pierre", .045), (x + s * l / 2, -recul * .6, z + S.R.uniform(-.01, .01)), (S.R.uniform(-5, 5), s * (6 if k == 0 else 1), s * 14 * max(0, 1 - k * .6)))
                x += s * l
    for k in range(6):
        pose(boule(S.R.uniform(.05, .09), "pierre", (1.2, 1, .8), True, 1), (S.R.uniform(-.24, .24), -.5, S.R.uniform(-.8, .8)))
    lueur((0, .2, 0), "faille", 22)


@carte("mut_t_sans_repit", "feu", lambda T, A: [T.traine([(.02, .20), (.30, .10), (.62, .22), (.76, .52)], 90, 14)], lambda T, A: [T.traine([(.56, .50), (.74, .66), (.90, .94)], 70, 14), T.etincelles((.58, .52), 28, .36, vers=40, ouvert=1.8)])
def _():
    # Le sablier est couché : plus rien ne s'écoule
    pose(sablier("feu", .30), (-.05, 0, .05), (0, 58, 10), .98)
    for x, z, a in ((.34, -.18, 30), (.50, -.02, 80), (.18, -.40, 10)):
        pose(plaque([(-.08, -.07), (.10, -.05), (.02, .14)], .02, "acier", .004, 0), (x, -.5, z), (10, a, 0))


@carte("mut_t_paires", "melee", lambda T, A: [T.fumee((.5, .5), .44)], lambda T, A: [T.etincelles((.5, .62), 16, .36)], remplit=.90)
def _():
    pose(heaume("melee", crete=True), (-.52, -.1, .16), (0, -8, 18), .84)
    pose(heaume("faille", .55), (.52, .1, .0), (0, 8, -18), .84)
    chaine([(-.62, -.3, -.42), (-.25, -.45, -.86), (.25, -.45, -.88), (.62, -.2, -.52)], .11, .034, "fer")


@carte("mut_t_releve", "faille", lambda T, A: [T.flammes((.5, .80), .44, .74, 14), T.fumee((.5, .40), .40)], lambda T, A: [T.onde((.5, .86), .38, 11, ecrase=.26, casse=.3), T.etincelles((.5, .80), 20, .44, vers=-90, ouvert=1.6)])
def _():
    # Le casque tombé se relève de sa dalle
    pose(heaume("faille", vif=8), (0, -.1, .26), (-8, -7, 10), .95)
    for k in range(7):
        a = 360 * k / 7
        x, y = cs(.74, a)
        pose(plaque([(-.26, 0), (.26, 0), (.16, .24), (-.05, .32), (-.20, .20)], .16, "pierre", .03, 1), (x, y * .6, -.80), (-30, 0, a + 90))
    boule(.42, charge("faille", 6), (1.2, .8, .3), True, 2).location = (0, 0, -.76)
    lueur((0, -.4, -.3), "faille", 10)


@carte("mut_t_garde", "feu", lambda T, A: [T.fumee((.5, .5), .42), T.flammes((.5, .52), .34, .46, 11)], lambda T, A: [T.etincelles((.5, .30), 18, .36, vers=-90, ouvert=2.4)], remplit=.92)
def _():
    pose(couronne(.44, .56, 7, "laiton", "feu"), (0, .1, .16), (8, 0, 0), 1.0)
    e = ecu("fer")
    pose(copie(e), (-.56, -.2, -.20), (0, -9, -26), .80)
    pose(copie(e), (.56, -.2, -.20), (0, 9, 26), .80)
    _jeter(e)
    lueur((0, -.5, .3), "feu", 8)


@carte("mut_t_derniers_mots", "feu", lambda T, A: [T.fumee((.5, .5), .52), T.onde((.5, .52), .46, 16, casse=.22)], lambda T, A: [T.etincelles((.5, .5), 40, .50, gros=1.3, depart=.22), T.flammes((.50, .24), .22, .26, 8)])
def _():
    # Le casque éclate, la bouche encore ouverte
    pose(boule(.40, charge("feu", 7), facettes=True, sub=3), (0, .05, .02))
    h = heaume("feu", vif=8, mat="fer")
    _jeter(h[:1])
    pose(h[1:], (0, 0, -.02))
    for k in range(9):
        a = 40 * k + 10
        r = .66 + .16 * (k % 2)
        x, z = cs(r, a)
        pose(plaque([(-.20, -.13), (.16, -.17), (.22, .08), (-.02, .20), (-.21, .09)], .08, fissuree("fer", "feu", 9, 3, .08), .02, 1), (x, S.R.uniform(-.2, .3), z), (S.R.uniform(-35, 35), 90 - a, S.R.uniform(-35, 35)), S.R.uniform(.7, 1.05))
    lueur((0, -.8, 0), "feu", 10)


@carte("mut_t_face_cachee", "or", lambda T, A: [T.fumee((.5, .46), .36), T.traine([(.5, .5), (.5, .20), (.5, .0)], 50, 8)], lambda T, A: [T.etincelles((.5, .44), 14, .34)], remplit=.92)
def _():
    pose(carton("sombre"), (-.64, .2, -.05), (0, -16, -14), .92)
    pose(carton("sombre"), (.64, .2, -.05), (0, 16, 14), .92)
    pose(carton("fer", "or", 8), (0, -.2, .06), (0, 0, 0), 1.10)


@carte("mut_t_lecons", "melee", lambda T, A: [T.traine(arc((.30, .74), .66, -76, -18), 100, 18)], lambda T, A: [T.etincelles((.44, .58), 20, .30), T.eclair((.44, .58), (.80, .20), 7, 3)])
def _():
    # La lame plantée dans le livre : ils ont tout appris
    l = [plaque([(-.78, -.12), (.78, -.12), (.78, .12), (-.78, .12)], 1.0, "os", .02, 1)]
    for z in (-.17, .17):
        l.append(pose(plaque([(-.86, -.045), (.86, -.045), (.86, .045), (-.86, .045)], 1.12, "cuir", .02, 1), (0, 0, z)))
    l.append(pose(bloc(.10, 1.12, .40, "cuir", .05), (-.86, 0, 0)))
    for x in (-.70, .70):
        for y in (-.5, .5):
            l.append(pose(bloc(.24, .20, .13, "laiton", .02), (x, y, .18)))
    pose(l, (0, 0, -.52), (24, 0, 22))
    d = [lame(1.05, .22, .08, fissuree("acier", "melee", 8, 2.6, .06))] + poignee(.36, .44, "fer", .05)
    pose(d, (.38, -.18, .68), (0, 196, 14))


@carte("mut_t_derniere_chance", "melee", lambda T, A: [T.fumee((.5, .42), .34)], lambda T, A: [T.etincelles((.5, .56), 16, .30, vers=90, ouvert=1.8)])
def _():
    # Trois fioles sur le même clou : deux sont vides et cassées
    pose(flacon(.27, .98, "melee"), (0, -.2, -.08), (0, 4, 0), 1.15)
    for s in (-1, 1):
        f = [tour([(0, .0), (.24, .0), (.25, .22), (.14, .40), (.11, .50)], "sombre", 18, 40), tour([(0, .47), (.14, .47), (.15, .57), (0, .62)], "laiton", 12, 30, .01), tour([(.24, .10), (.29, .11), (.29, .19), (.24, .20)], "fer", 18, 30, .01)]
        for k in range(5):
            x, y = cs(.24, 72 * k)
            f.append(pose(plaque([(-.09, 0), (.09, 0), (.02, -.20 - .06 * (k % 2))], .025, "acier", .004, 0), (x, y, .02), (0, 0, 72 * k + 90)))
        pose(f, (s * .66, .1, -.02), (0, s * -12, 0), 1.05)
    for x, z in ((-.66, .60), (0, .64), (.66, .60)):
        chaine([(x, 0, z), (x * .45, 0, 1.05)], .060, .018, "fer")
    rivet((0, -.05, 1.08), .13, "fer")
    lueur((0, -.8, -.2), "melee", 4)


# --- Duels ------------------------------------------------------------------------------------------------------------------------

@carte("bouclier_rancune", "melee", lambda T, A: [T.fumee((.5, .5), .42)], lambda T, A: [T.eclair((.5, .44), (.10, .16), 9, 4), T.eclair((.5, .44), (.92, .22), 9, 4), T.etincelles((.5, .44), 20, .40)])
def _():
    e = ecu("fer", "melee", 9, .06)
    for a in range(20, 380, 45):
        x, z = cs(.42, a)
        e.append(pose(pointe(.42, .15, "acier"), (x, -.08, z * 1.1 + .08), (90, 0, 0)))
    pose(e, tourne=(-8, 0, 26))


@carte("pas_fossoyeur", "faille", lambda T, A: [T.traine([(1.0, .92), (.70, .90), (.30, .86)], 150, 24), T.fumee((.56, .80), .40, .6)], lambda T, A: [T.etincelles((.26, .80), 14, .28)])
def _():
    # La pelle du fossoyeur, encore pleine
    p = [tube([(0, 0, -.1), (0, 0, 1.45)], .055, "bois", 10), pose(bloc(.42, .10, .10, "bois", .04), (0, 0, 1.48)), plaque([(-.34, -.05), (.34, -.05), (.36, -.50), (.0, -.92), (-.36, -.50)], .08, "fer", .03, 2), tour([(.07, -.05), (.10, -.03), (.09, .28), (.07, .30)], "fer", 12, 30, .01)]
    for x, z, t in ((-.10, -.34, .16), (.12, -.26, .14), (.0, -.54, .13), (-.02, -.18, .12)):
        p.append(pose(boule(t, "pierre", (1.2, .9, .8), True, 1), (x, -.10, z)))
    p.append(pose(boule(.10, charge("faille", 7), facettes=True, sub=1), (.02, -.18, -.38)))
    pose(p, (-.36, 0, -.10), (14, 32, 0))


@carte("armure_colere", "melee", lambda T, A: [T.fumee((.5, .5), .48), T.onde((.5, .5), .46, 13, casse=.3)], lambda T, A: [T.etincelles((.5, .5), 22, .46, depart=.3)])
def _():
    pose(cuirasse("melee", "fer", 11, .085), (0, 0, 0), (0, 0, 14), 1.1)
    lueur((0, -.9, 0), "melee", 3)


@carte("cape_fumee", "froid", lambda T, A: [T.fumee((.62, .5), .54), T.traine([(.98, .30), (.80, .46), (.60, .60), (.66, .92)], 170, 26)], lambda T, A: [T.traine([(.30, .96), (.40, .82), (.56, .80), (.80, .92)], 110, 18), T.etincelles((.44, .40), 10, .30)])
def _():
    # Un capuchon vide, deux lueurs dedans, le reste s'en va
    o = tour([(.02, .90), (.30, .82), (.50, .58), (.56, .20), (.62, -.20), (.86, -.62), (.80, -.66), (.52, -.24), (.46, .20), (.38, .52), (.0, .70)], "drap", 26, 60)
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.y < -.10 and abs(v.co.x) < .34 and v.co.z < .56 - abs(v.co.x) * .5], context="VERTS")
    bm.to_mesh(o.data)
    bm.free()
    boule(.42, "sombre", (1, .6, 1.2), sub=3).location = (0, .16, .06)
    for s in (-1, 1):
        pose(plaque([(-.10, .01), (0, .05), (.10, -.01), (0, -.04)], .02, charge("froid", 9), .003, 0), (s * .15, -.24, .20), (0, s * 14, 0))
        tube([(s * .35, -.20, .40), (s * .40, -.28, .0), (s * .30, -.40, -.36), (0, -.48, -.46)], .055, "drap", 8)
    rivet((0, -.50, -.44), .10, "laiton")


@carte("relais_foule", "seve", lambda T, A: [T.fumee((.5, .5), .44)] + [T.traine([(x, y), ((x + .5) / 2 + .05, (y + .40) / 2 - .05), (.5, .40)], 40, 9) for x, y in ((.03, .30), (.05, .78), (.97, .26), (.95, .80))], lambda T, A: [T.etincelles((.5, .36), 18, .34)])
def _():
    # Deux mains de fer se passent la même coupe
    tour([(0, -.62), (.32, -.62), (.34, -.55), (.12, -.44), (.09, -.26), (.34, -.10), (.50, .20), (.50, .40), (.44, .40), (.43, .24), (0, .16)], "laiton", 20, 40)
    tour([(0, .28), (.46, .28), (0, .40)], charge("seve", 6), 20, 40)
    for s in (-1, 1):
        for k in range(4):
            z = .20 - .15 * k
            r = .50 - .06 * k
            tube([(s * 1.0, -.06, z - .06), (s * .66, -.22, z), (s * (r - .04), -.32, z - .02), (s * (r - .30), -.42 + .03 * k, z - .04)], .078, "fer", 8, [1.2, 1.1, 1, .8])
        pose(tour([(.18, -.16), (.25, -.15), (.31, .16), (.24, .18)], "fer", 14, 30, .015), (s * 1.10, -.05, -.10), (0, s * 90, 0))
    lueur((0, -.4, .8), "seve", 6)


@carte("sabots_foudre", "foudre", lambda T, A: [T.fumee((.5, .5), .44), T.traine([(1.0, .76), (.76, .70), (.5, .60)], 130, 18)], lambda T, A: [T.eclair((.30, .72), (.02, .94), 9, 4), T.eclair((.66, .30), (.95, .06), 9, 4), T.eclair((.34, .28), (.08, .10), 8, 3), T.etincelles((.5, .5), 20, .42)])
def _():
    # Le fer à cheval frappe la pierre
    h = []
    c = [cs(.80, a) for a in range(-52, 233, 15)] + [cs(.46, a) for a in range(226, -50, -15)]
    h.append(plaque([(x * .92, z * 1.08) for x, z in c], .20, fissuree("fer", "foudre", 8, 2.4, .05), .04, 1))
    for a in (-30, 0, 32, 64, 116, 148, 180, 210):
        x, z = cs(.63, a)
        h.append(pose(bloc(.09, .06, .12, charge("foudre", 5), .01), (x * .92, -.10, z * 1.08), (0, 90 - a, 0)))
    pose(h, (0, 0, .04), (14, 24, -20), 1.08)


@carte("dernier_elan", "ivoire", lambda T, A: [T.traine([(1.0, y), (.74, y - .03), (.40, y - .02)], 80, 16) for y in (.50, .70, .88)], lambda T, A: [T.etincelles((.24, .82), 18, .30, vers=0, ouvert=1.8)], doubles=[(.09, -.02, .35), (.18, -.035, .18)])
def _():
    b = botte("fer")
    for k in range(4):  # l'aile du talon : quatre plumes d'acier
        l = .95 - .14 * k
        b.append(pose(plaque([(-.08, 0), (.08, 0), (.14, l * .55), (.05, l), (-.10, l * .60)], .05, "acier", .015, 1), (.26, -.22 + .04 * k, .30 - .04 * k), (0, 44 + 17 * k, 0)))
    b.append(pose(boule(.09, charge("ivoire", 6), sub=2, facettes=True), (.26, -.30, .26)))
    pose(b, (-.08, 0, -.36), (0, 16, 14), 1.05)


@carte("coup_de_grace", "melee", lambda T, A: [T.traine(arc((.82, .92), .84, 200, 262), 150, 26)], lambda T, A: [T.etincelles((.34, .80), 24, .34), T.eclair((.34, .80), (.05, .62), 7, 3)])
def _():
    # L'épée du bourreau : bout carré, trois trous
    vides = [[(x * .05, .0 + z + y * .05) for x, y in (cs(1, -30 * k) for k in range(12))] for z in (1.36, 1.18, 1.0)]
    l = [plaque([(-.17, 0), (.17, 0), (.19, 1.50), (.10, 1.62), (-.14, 1.62), (-.19, 1.50)], .09, fissuree("acier", "melee", 6, 1.8, .035), .035, 2, vides)] + poignee(.50, .62, "fer", .055)
    l += [pose(anneau(.055, ((-.02, -.06), (.02, -.06), (.02, .06), (-.02, .06)), charge("melee", 6), bord=.004), (0, 0, z)) for z in (1.36, 1.18, 1.0)]
    pose(l, (.40, 0, .52), (8, 214, -10), 1.05)
    pose(bloc(.95, .60, .34, "bois", .05), (-.42, .10, -.86), (0, 6, 16))


@carte("competence_voisine", "canal", lambda T, A: [T.fumee((.5, .5), .40)], lambda T, A: [T.eclair(A["a"][0], A["b"][0], 12, 3, .12), T.eclair(A["b"][0], A["c"][0], 9, 3, .12), T.etincelles(A["b"][0], 16, .22), T.etincelles(A["c"][0], 10, .18)])
def _():
    for n, x, z, t, f in (("a", -.58, -.36, 1.0, 6), ("b", .20, .40, .78, 5), ("c", .82, -.44, .60, 4)):
        pose([cristal(.92, .32, charge("canal", f)), tour([(0, -.44), (.36, -.44), (.42, -.34), (.30, -.18), (.0, -.16)], "fer", 9, None, .025)] + [pose(pointe(.42, .12), (cs(.28, a)[0], cs(.28, a)[1], -.24), (0, 0, 0)) for a in (-150, -30, 90)], (x, 0, z), (0, -8 if n == "a" else 8, 0), t)
        ancre(n, (x, -.1, z + .15 * t))


@carte("sceau_ultime", "seve", lambda T, A: [T.fumee((.5, .5), .50), T.onde((.5, .5), .47, 14, casse=.25)], lambda T, A: [T.etincelles((.5, .5), 24, .44), T.eclair((.5, .5), (.5, .04), 8, 3), T.eclair((.5, .5), (.10, .74), 8, 3), T.eclair((.5, .5), (.90, .74), 8, 3)])
def _():
    pose(sceau(.76, "fer", "seve", 7), tourne=(-10, 0, 0))
    boule(.30, charge("seve", 6), (1, .7, 1), True, 2)
    pose(roue(.44, 7, .12, .16, .72, "laiton"), (0, .0, 0))


@carte("garde_brisee", "melee", lambda T, A: [T.onde((.5, .5), .46, 15, casse=.3)], lambda T, A: [T.eclair((.5, .5), (.62, .03), 10, 4), T.eclair((.5, .5), (.36, .97), 10, 4), T.etincelles((.5, .5), 30, .46, gros=1.2)])
def _():
    # Un écu fendu en deux par le coup
    for s, z in ((-1, .06), (1, -.06)):
        c = [(s * .72, .80), (s * .06, .90), (s * .16, .52), (s * .02, .22), (s * .18, -.16), (s * .05, -.50), (s * .10, -.98), (s * .50, -.50), (s * .72, .10)]
        p = [plaque(c, .13, fissuree("fer", "melee", 9, 2.0, .06), .03, 1)]
        for x, y in ((s * .60, .66), (s * .60, .10), (s * .38, -.48)):
            p.append(rivet((x, -.09, y), .055, "laiton"))
        p.append(pose(plaque([(s * .0, -.07), (s * .50, -.09), (s * .54, .07), (0, .08)], .10, "sombre", .02, 1), (s * .16, -.08, .38)))
        pose(p, (s * .17, 0, z), (0, s * 11, s * 16))
    for x, z, a in ((-.05, .70, 10), (.08, .05, 60), (-.04, -.52, 120)):
        pose(plaque([(-.09, -.07), (.10, -.05), (.0, .13)], .05, "acier", .01, 0), (x, -.45, z), (20, a, 0))


@carte("bouclier_dernier_coup", "acier", lambda T, A: [T.fumee((.5, .5), .46), T.onde((.5, .52), .45, 13, casse=.25)], lambda T, A: [T.etincelles((.5, .30), 16, .40, vers=-90, ouvert=2.4)])
def _():
    # L'écu planté sur la tombe, le casque de l'allié posé dessus
    pose(ecu("acier", "acier", 6, .035), (0, 0, -.14), (0, 0, 14), .95)
    pose(heaume("acier", vif=2, mat="fer"), (0, -.05, .84), (-6, 9, 20), .48)
    _dalles(-1.02, 3, .8)


@carte("ecorce_vive", "seve", lambda T, A: [T.fumee((.5, .6), .40)], lambda T, A: [T.etincelles((.5, .6), 14, .40, vers=-90, ouvert=2)])
def _():
    # Une épaulière d'écorce, enracinée
    for j in range(5):
        r = .74 - .07 * j
        z = -.40 + .27 * j
        for k in range(5):
            a = -90 + 34 * (k - 2) + 9 * (j % 2)
            x, y = cs(r, a)
            pose(plaque([(-.23, -.24), (.0, -.32), (.22, -.22), (.20, .16), (-.18, .18)], .11, fissuree("bois", "seve", 7, 2.2, .05), .03, 2), (x, y * .6, z), (18, 0, a + 90))
    for s, a in ((-1, .9), (1, .8), (-.35, 1.0), (.42, 1.05)):
        tube([(s * .40, -.25, -.55), (s * .62, -.30, -.72), (s * .70, -.20, -.92), (s * a, -.1, -1.04)], .075, "bois", 8, [1.2, 1, .7, .2])
    for x, z, a in ((-.10, 1.0, -20), (.16, .96, 26)):
        pose(plaque([(0, 0), (.13, .14), (.10, .34), (0, .48), (-.10, .34), (-.13, .14)], .03, charge("seve", 5), .006, 0), (x, -.1, z - .12), (10, a, 20))


@carte("pacte_sang", "melee", lambda T, A: [T.fumee((.5, .46), .40)], lambda T, A: [T.traine([(.5, .46), (.5, .70), (.5, .96)], 26, 9), T.etincelles((.5, .44), 16, .28)])
def _():
    # Deux dagues sur le même poignet
    for s in (-1, 1):
        d = [lame(1.0, .23, .08, fissuree("acier", "melee", 7, 2.4, .045), 0, .4)] + poignee(.40, .46, "fer" if s < 0 else "laiton", .052)
        pose(d, (s * .50, -.1 * s, -.42), (0, -s * 42, s * 10), 1.05)
    anneau(.30, ((-.05, -.10), (.05, -.10), (.07, 0), (.05, .10), (-.05, .10)), "sombre", bord=.015).location = (0, -.05, .06)
    goutte(.15, "melee").location = (0, -.22, -.30)


@carte("chaine_poids", "acier", lambda T, A: [T.traine(arc((.5, .30), .50, 150, 60), 100, 18)], lambda T, A: [T.etincelles((.70, .74), 16, .30), T.onde((.70, .76), .17, 9, casse=.4)])
def _():
    pose(poids(None, .56), (.44, -.1, -.40), (0, -22, 10), .86)
    chaine([(.16, -.05, .24), (-.20, -.1, .60), (-.66, 0, .56), (-.88, .05, .10), (-.62, -.05, -.34), (-.30, -.1, -.80)], .14, .044, "fer")
    pose([anneau(.24, ((-.05, -.07), (.05, -.07), (.05, .07), (-.05, .07)), "acier", bord=.015)], (-.22, -.12, -.92), (30, 0, 0))
    pose(bloc(.20, .06, .20, charge("acier", 4), .02), (.42, -.60, -.42), (0, 23, 10))


def _piece(r=.17):
    return pose(tour([(0, -.03), (r, -.03), (r * 1.05, 0), (r, .03), (r * .82, .02), (0, .02)], "laiton", 18, 30, .008), tourne=(S.R.uniform(50, 100), 0, S.R.uniform(-40, 40)))


@carte("poche_profonde", "or", lambda T, A: [T.fumee((.5, .62), .36)], lambda T, A: [T.etincelles((.48, .30), 22, .36, vers=-80, ouvert=2)])
def _():
    tour([(0, -.86), (.44, -.84), (.68, -.56), (.70, -.20), (.50, .16), (.26, .32), (.24, .40), (.40, .58), (.36, .60), (.18, .44), (0, .42)], "cuir", 18, 60)
    tour([(.24, .30), (.30, .31), (.30, .40), (.24, .41)], "laiton", 20, 30, .01)
    tour([(0, .50), (.30, .50), (0, .56)], charge("or", 6), 16)
    for x, z, y in ((-.26, .74, 0), (.10, .92, .1), (.38, .72, -.1), (-.04, .66, -.2), (.60, .98, 0), (-.56, .52, -.1), (.76, .44, -.1)):
        pose(_piece(), (x, y, z))
    pose(plaque([(0, -.18), (.13, 0), (0, .18), (-.13, 0)], .06, "laiton", .02, 0), (0, -.70, -.34), (14, 0, 0))
    lueur((0, -.4, .7), "or", 5)


@carte("marchand_breche", "or", lambda T, A: [T.fumee((.5, .5), .44, teinte="faille")], lambda T, A: [T.etincelles((.26, .60), 16, .26), T.etincelles((.76, .74), 12, .22, teinte="faille")])
def _():
    # La balance : un éclat de Faille contre une pièce
    tour([(0, -1.0), (.40, -1.0), (.42, -.92), (.14, -.84), (.06, -.70), (.05, .60), (.10, .66), (.06, .78), (0, .84)], "fer", 14, 40, .0)
    pose(plaque([(-.82, -.035), (-.10, -.06), (0, -.10), (.10, -.06), (.82, -.035), (.82, .035), (0, .08), (-.82, .035)], .08, "laiton", .015, 1), (0, -.05, .62), (0, 11, 0))
    for s, z in ((-1, .16), (1, -.14)):
        x = s * .79
        for a in (-90, 30, 150):
            u, v = cs(.32, a)
            tube([(x, 0, .62 - s * .155), (x + u, v, z - .34)], .012, "fer", 5)
        pose(tour([(0, -.10), (.20, -.08), (.35, .02), (.32, .03), (.18, -.04), (0, -.05)], "laiton", 20, 40), (x, 0, z - .36))
    pose(cristal(.44, .22, charge("faille", 7)), (.79, 0, -.46), (0, 14, 0))
    for k in range(4):
        pose(_piece(.15), (-.79 + .07 * (k - 1.5), -.05, -.18 + .06 * k))
    boule(.10, charge("or", 8), facettes=True, sub=2).location = (-.78, -.05, .10)


@carte("pari_combat", "melee", lambda T, A: [T.traine([(1.0, .10), (.80, .20), (.60, .40)], 110, 16), T.traine([(.0, .06), (.16, .22), (.30, .46)], 70, 12)], lambda T, A: [T.etincelles((.36, .76), 22, .36, vers=-90, ouvert=2.4)])
def _():
    # Deux dés de fer lancés
    for x, z, t, r in ((-.38, -.30, .92, (22, 18, 34)), (.50, .34, .70, (-26, 30, -30))):
        d = [bloc(1, 1, 1, "fer", .10)]
        for u, v in ((-.24, -.24), (.24, .24), (-.24, .24), (.24, -.24), (0, 0)):
            d.append(pose(boule(.095, charge("melee", 5), sub=2), (u, -.49, v), (0, 0, 0), (1, .35, 1)))
        for u, v in ((-.22, -.22), (0, 0), (.22, .22)):
            d.append(pose(boule(.095, charge("melee", 5), sub=2), (u, v, .49), (0, 0, 0), (1, 1, .35)))
            d.append(pose(boule(.095, charge("melee", 5), sub=2), (.49, u, v), (0, 0, 0), (.35, 1, 1)))
            d.append(pose(boule(.095, charge("melee", 5), sub=2), (-.49, u, v), (0, 0, 0), (.35, 1, 1)))
        pose(d, (x, 0, z), r, t)


@carte("sablier_fele", "ivoire", lambda T, A: [T.traine([(1.0, .30), (.80, .44), (.60, .60)], 90, 14)], lambda T, A: [T.eclair((.40, .60), (.62, .82), 7, 4), T.traine([(.62, .74), (.78, .84), (.96, .86)], 46, 12), T.etincelles((.64, .74), 20, .28, vers=20, ouvert=1.6)])
def _():
    pose(sablier("ivoire", .45), (0, 0, 0), (0, 10, 22), 1.0)
    for x, z, a in ((.44, -.40, 20), (.56, -.24, 70), (.62, -.52, 130)):
        pose(plaque([(-.07, -.06), (.09, -.04), (.01, .12)], .02, "acier", .004, 0), (x, -.4, z), (10, a, 0))


# --- Cartes croisées (lot économie) : l'arme d'une famille, l'accident de l'autre ------------------------------------------------------

@carte("cadence_de_guerre", "melee", lambda T, A: [T.traine(arc((.5, .5), .47, 45 * k, 45 * k + 34), 44, 9) for k in range(8)], lambda T, A: [T.etincelles((.5, .5), 22, .47, depart=.34)], remplit=.92)
def _():
    l = [lame(.66, .20, .06, "acier", 0, .45, gorge=False), pose(bloc(.24, .10, .07, "fer", .015), (0, 0, 0))]
    for k in range(8):
        x, z = cs(.36, 45 * k + 12)
        pose(copie(l), (x, 0, z), (0, 90 - 45 * k - 12, 0))
    _jeter(l)
    roue(.36, 8, .07, .20, .55, "fer")
    boule(.17, charge("melee", 7), facettes=True, sub=2)


@carte("faim_rouge", "melee", lambda T, A: [T.fumee((.5, .5), .42)], lambda T, A: [T.traine([(.03, .5), (.24, .52), (.44, .5)], 60, 12), T.etincelles((.46, .5), 18, .32)])
def _():
    # Une mâchoire de fer se referme sur la dernière goutte
    for s in (1, -1):
        m = [plaque([(-.95, .10), (-.60, .44), (.0, .62), (.62, .54), (.92, .16), (.88, -.10), (.60, .20), (.0, .24), (-.60, .14)], .46, "fer", .05, 2)]
        for k in range(6):
            x = -.76 + .27 * k
            m.append(pose(pointe((.50, .30, .34, .34, .30, .26)[k], .19, "os"), (x, -.10, .20 - .06 * abs(x)), (0, 180, 0)))
        for x in (-.4, .1, .55):
            m.append(rivet((x, -.24, .42), .05, "laiton"))
        pose(m, (0, 0, .20 * s), (0, -s * 13, 0), (1, 1, s))
    pose([bloc(.30, .56, .40, "sombre", .05), rivet((0, -.29, 0), .11, "laiton")], (.84, 0, 0))
    boule(.17, charge("melee", 7), facettes=True, sub=2).location = (-.10, -.12, 0)
    lueur((-.1, -.6, 0), "melee", 5)


@carte("poing_de_plomb", "melee", lambda T, A: [T.traine([(.5, .0), (.5, .22), (.5, .44)], 220, 26), T.onde((.5, .84), .46, 14, ecrase=.26, casse=.25)], lambda T, A: [T.etincelles((.5, .84), 28, .44, vers=-90, ouvert=2.8, gros=1.15)])
def _():
    pose(poing("melee", "sombre", 8), (0, 0, .10), (8, -90, 14), 1.02)
    _dalles(-.80, 4, 1.05)


@carte("brise_sceau", "melee", lambda T, A: [T.traine([(.02, .02), (.5, .5), (.98, .98)], 90, 14), T.traine([(.98, .02), (.5, .5), (.02, .98)], 90, 14)], lambda T, A: [T.etincelles((.5, .5), 28, .46, gros=1.15), T.eclair((.5, .5), (.50, .06), 8, 3)])
def _():
    # Deux lames en croix, le sceau vole en quartiers
    for k in range(5):
        a = 72 * k + 18
        x, z = cs(.70, a)
        c = [(-.30, -.16), (.30, -.20), (.24, .16), (-.04, .22), (-.26, .12)]
        pose([plaque(c, .14, "pierre", .035, 2), pose(bloc(.24, .05, .04, charge("melee", 4), .008), (0, -.08, 0))], (x, .12, z), (S.R.uniform(-14, 14), 90 - a, S.R.uniform(-20, 20)))
    e = epee(1.95)
    pose(copie(e), (0, -.10, 0), (0, 45, 12))
    pose(copie(e), (0, -.24, 0), (0, -45, -12))
    _jeter(e)


@carte("lame_pressee", "melee", lambda T, A: [T.traine(arc((.24, .80), .70, -78, -22), 70, 12)], lambda T, A: [T.etincelles((.62, .36), 18, .28), T.etincelles((.34, .68), 10, .18)])
def _():
    # Un ressort enroulé sur la lame la remonte
    r = [tube([(.19 * math.cos(t), .19 * math.sin(t), .12 + .98 * t / (2 * math.pi * 7)) for t in (2 * math.pi * 7 * j / 140 for j in range(141))], .036, fissuree("laiton", "melee", 7, 5, .09), 6, lisse=False)]
    pose(r, (-.34, 0, -.44), (0, 38, 14), 1.0)
    pose(epee(2.0), (.08, 0, .08), (0, 38, 14))
    pose(tour([(.10, 0), (.25, 0), (.25, .08), (.10, .09)], "fer", 8, None, .015), (.36, 0, .45), (0, 38, 14))


@carte("coeur_battant", "ivoire", lambda T, A: [T.onde((.5, .52), r, 12, casse=.28) for r in (.36, .47)], lambda T, A: [T.etincelles((.5, .5), 16, .44, depart=.3)], doubles=[(-.03, -.02, .22)])
def _():
    pose(coeur("ivoire", "rouille", 8, .05), (0, 0, 0), (0, 6, -14), .92)
    pose(roue(.30, 9, .06, .10, .45, "laiton"), (.02, -.28, -.10), (0, 0, -10))


@carte("grele_d_acier", "acier", lambda T, A: [T.traine([(x, .0), (x - .03, .20), (x - .05, y)], 110, 16) for x, y in ((.30, .60), (.62, .36), (.92, .18))], lambda T, A: [T.etincelles((.24, .86), 24, .36, vers=-90, ouvert=2.6), T.onde((.24, .87), .22, 10, ecrase=.30, casse=.3)], remplit=.90)
def _():
    c = [(-.30, -.36), (.0, -.46), (.32, -.34), (.34, .28), (.10, .40), (-.30, .32)]
    for x, z, t, a in ((-.56, -.42, 1.12, -14), (.16, .20, .98, 10), (.76, .70, .82, 22)):
        pose([plaque(c, .14, "fer", .04, 3), pose(plaque([(u * .55, v * .55) for u, v in c], .10, "acier", .03, 1), (0, -.06, 0))] + [rivet((u * .82, -.09, v * .82), .045, "laiton") for u, v in c], (x, 0, z), (16, a, 20), t)
    _dalles(-.98, 3, .9)


@carte("surchauffe", "feu", lambda T, A: [T.fumee((.5, .5), .46)] + [T.onde((.5, .56), r, 10, ecrase=.50, casse=.35) for r in (.26, .35, .44, .52)], lambda T, A: [T.flammes((.52, .50), .22, .40, 9), T.etincelles((.5, .5), 22, .40, vers=-90, ouvert=2)])
def _():
    l = [plaque([(-.19, 0), (.19, 0), (.22, .9), (.17, 1.36), (0, 1.72), (-.17, 1.36), (-.22, .9)], .11, fissuree("fer", "feu", 10, 2.6, .13), .04, 2)] + poignee(.50, .60, "fer", .055)
    pose(l, (-.08, 0, -.52), (4, 12, 18), 1.1)
    lueur((0, -.6, .3), "feu", 7)


@carte("courant_d_air", "ivoire", lambda T, A: [T.traine([(1.0, y), (.70, y - .02), (.34, yy)], 90, 16) for y, yy in ((.24, .24), (.52, .50), (.80, .78))], lambda T, A: [T.etincelles((.20, .5), 14, .32, vers=180, ouvert=1.8)], doubles=[(.10, 0, .30)])
def _():
    # Trois lames prises dans la même aile
    for k, a in enumerate((-60, -90, -120)):
        l = [lame(1.15, .26, .06, "acier", .10 * (k - 1), .5), pose(plaque([(-.14, -.10), (.14, -.10), (.10, .14), (-.10, .14)], .13, "fer", .02, 0), (0, 0, 0)), pose(bloc(.03, .02, .60, charge("ivoire", 5), .004), (0, -.05, .42))]
        x, z = math.sin(math.radians(a)), math.cos(math.radians(a))
        pose(l, (.52 + .10 * x, -.08 * k, .24 * z), (0, a, 8), 1.05)
    pose([roue(.27, 7, .06, .22, .4, "fer"), pose(boule(.11, charge("ivoire", 6), facettes=True, sub=2), (0, -.12, 0))], (.60, -.10, 0))


@carte("cuirasse_vive", "seve", lambda T, A: [T.fumee((.5, .5), .46)], lambda T, A: [T.etincelles((.5, .56), 16, .44, vers=-90, ouvert=2.2)])
def _():
    # Le fer fendu se referme par des pousses
    pose(cuirasse("seve", "fer", 9, .06), (0, 0, 0), (0, 0, -14), 1.06)
    for pts in ([(-.52, -.25, -.60), (-.30, -.42, -.30), (.05, -.44, -.10), (.30, -.42, .24), (.22, -.36, .52)], [(.44, -.25, -.62), (.34, -.42, -.36), (-.02, -.46, .08), (-.36, -.40, .26), (-.44, -.30, .62)]):
        tube(pts, .062, "bois", 8, [1.3, 1.1, 1, .8, .4])
    for x, z, a in ((.24, .56, 30), (-.46, .66, -30), (.42, .20, 80), (-.40, -.02, -70), (.14, -.24, 120)):
        pose(plaque([(0, 0), (.10, .10), (.08, .26), (0, .38), (-.08, .26), (-.10, .10)], .03, charge("seve", 5), .006, 0), (x, -.46, z), (0, a, 0))


@carte("boucle_courte", "canal", lambda T, A: [T.traine(arc((.5, .5), .45, -60, 200), 60, 12)], lambda T, A: [T.etincelles((.62, .20), 18, .28), T.eclair((.66, .20), (.40, .20), 7, 3)])
def _():
    # L'anneau se referme avant la fin du tour
    anneau(.70, ((-.11, -.13), (.09, -.15), (.13, 0), (.09, .15), (-.11, .13)), "fer", 118, 292, .02, .008)
    for k in range(10):
        a = 130 + 27 * k
        x, z = cs(.71, a)
        pose(bloc(.10, .05, .16, charge("canal", 5), .012), (x, -.15, z), (0, 90 - a, 0))
    for a, s in ((112, 1), (56, -1)):
        x, z = cs(.71, a)
        pose(plaque([(-.20, -.18), (.12, -.20), (.34, .0), (.12, .20), (-.20, .18)], .30, "acier", .04, 0), (x, 0, z), (0, -a + (90 if s > 0 else -90) , 0))
    cristal(.46, .26, charge("canal", 6)).location = (0, -.05, -.16)
    for a in (200, 340, 90):
        x, z = cs(.45, a)
        tube([(x * 1.3, 0, z * 1.3), (x * .5, -.02, z * .5)], .045, "fer", 8)


@carte("egide_renversee", "acier", lambda T, A: [T.fumee((.5, .5), .50), T.onde((.5, .5), .47, 15, casse=.2)], lambda T, A: [T.etincelles((.5, .5), 30, .47, gros=1.2)] + [T.eclair((.5, .5), q, 8, 3) for q in ((.06, .30), (.94, .36), (.40, .96))])
def _():
    # L'écu vu de dos : la violence encaissée tient dans le creux
    d = tour([(.06, .10), (.40, .06), (.74, -.10), (.90, -.32), (.98, -.32), (.96, -.24), (.80, .0), (.42, .18), (0, .24)], "fer", 30, 40)
    pose(d, tourne=(90, 0, 0))
    anneau(.93, ((-.05, -.05), (.05, -.05), (.05, .05), (-.05, .05)), "laiton", bord=.012).location = (0, -.30, 0)
    for s in (-1, 1):
        tube([(s * .30, .0, .55), (s * .34, -.24, .20), (s * .34, -.24, -.20), (s * .30, 0, -.55)], .05, "cuir", 8)
    for k in range(5):
        a = 72 * k + 20
        pose(plaque([(-.05, .16), (.06, .16), (.09, .40), (0, .62), (-.08, .42)], .06, "acier", .015, 0), (0, -.12, 0), (0, a, 0))
    boule(.26, charge("acier", 7), facettes=True, sub=2).location = (0, -.16, 0)
    lueur((0, -.8, 0), "acier", 8)
