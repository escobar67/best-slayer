"""Recettes des pièces de kit : les vraies armes des quatre héros, au moment où la carte agit. Voir recettes.py."""
from recettes import (S, ancre, anneau, arc, basket, bloc, boule, buche, cadran, carte, chaine, charge, copie, couronne, cristal, croix, cs, eclat, epee, fissuree,
                      lame, lueur, math, plaque, pointe, poignee, pose, rempart, rivet, rivets, sablier, sceau, soufflet, tour, tube)

# --- Fantassin : bleu-vert de ses lames ----------------------------------------------------------------------------------------


@carte("boomerang_jumeau", "lame", lambda T, A: [T.traine(arc((.36, .40), .34, 100, 330), 60, 14), T.traine(arc((.64, .62), .34, -80, 150), 60, 14)], lambda T, A: [T.etincelles((.5, .5), 14, .40)], remplit=.90)
def _():
    pose(croix(1.45), (-.34, .10, .32), (12, -18, -16))
    pose(croix(1.45), (.36, -.12, -.34), (-8, 24, 18))


@carte("blade_count_epique", "lame", lambda T, A: [T.traine([(.50, .98), (x, .62), (x2, .30)], 60, 11) for x, x2 in ((.30, .14), (.5, .5), (.70, .86))], lambda T, A: [T.etincelles((.5, .80), 14, .30, vers=-90, ouvert=2)], remplit=.92)
def _():
    # Éventail : deux lames, et celle qui s'ajoute devant
    pose(croix(1.05), (-.62, .20, .30), (10, 30, -20))
    pose(croix(1.05), (.62, .20, .30), (10, -30, 20))
    pose(croix(1.35), (0, -.15, .02), (0, 0, 0))


@carte("tranchant_de_retour", "lame", lambda T, A: [T.traine([(.04, .20), (.40, .02), (.92, .22), (.86, .66), (.52, .62)], 100, 26)], lambda T, A: [T.etincelles((.42, .64), 16, .28, vers=160, ouvert=1.8), T.traine([(.95, .40), (.86, .66), (.56, .70)], 34, 8)], remplit=.72)
def _():
    pose(croix(1.7), (-.20, 0, -.20), (26, 30, -24))


def _morsure(n):
    # La lame mord : des crocs d'énergie fermés sur le fil, deux marques par rangée
    pose(epee(2.1), (0, 0, 0), (0, -38, 20))
    for k in range(2 * n):
        s = 1 if k % 2 else -1
        d = .26 + .36 * (k // 2)
        c = [(-.03, .0), (.10, .08), (.40, .02), (.50, -.10), (.34, -.09), (.12, -.07)]
        x, z = -math.sin(math.radians(38)) * d, math.cos(math.radians(38)) * d
        pose(plaque(c, .06, charge("lame", 5), .015, 0), (x + s * .16 * .79, -.2, z + s * .16 * .62), (0, -38 + (0 if s > 0 else 180), 0), 1.0 if n == 1 else 1.12)


@carte("recall_rust_marks_rare", "lame", lambda T, A: [T.traine([(.98, .80), (.72, .62), (.46, .40)], 60, 12)], lambda T, A: [T.etincelles((.36, .32), 14, .28)])
def _():
    _morsure(1)


@carte("recall_rust_marks_epique", "lame", lambda T, A: [T.fumee((.38, .36), .40), T.traine([(.98, .80), (.72, .62), (.46, .40)], 110, 20), T.onde((.36, .32), .28, 11, casse=.4)], lambda T, A: [T.etincelles((.36, .32), 28, .36, gros=1.2), T.eclair((.36, .32), (.05, .60), 9, 4), T.eclair((.36, .32), (.72, .06), 9, 4)])
def _():
    _morsure(2)


def _rallonge(l):
    pose(epee(1.35), (-.34, 0, -.46), (0, 38, 18))
    x, z = math.sin(math.radians(38)), math.cos(math.radians(38))
    c = lame(l, .19, .07, charge("lame", 5), 0, .5, gorge=False)
    pose(c, (-.34 + x * .52, .02, -.46 + z * .52), (0, 38, 18))
    ancre("bout", (-.34 + x * (.52 + l), 0, -.46 + z * (.52 + l)))
    ancre("joint", (-.34 + x * .56, -.1, -.46 + z * .56))


@carte("sword_reach_mult_rare", "lame", None, lambda T, A: [T.etincelles(A["joint"][0], 14, .20), T.eclair(A["joint"][0], A["bout"][0], 6, 3, .10)])
def _():
    _rallonge(.55)


@carte("sword_reach_mult_epique", "lame", lambda T, A: [T.fumee(A["bout"][0], .30), T.traine(arc((.28, .74), .74, -95, -48), 80, 16)], lambda T, A: [T.eclair(A["joint"][0], A["bout"][0], 9, 5, .16), T.eclair(A["joint"][0], (.20, .20), 7, 3), T.eclair(A["bout"][0], (.97, .40), 7, 3), T.etincelles(A["bout"][0], 20, .26)])
def _():
    _rallonge(1.25)


@carte("pointe_plongeante", "lame", lambda T, A: [T.traine([(.5, .0), (.5, .24), (.5, .48)], 120, 18), T.onde((.5, .82), .40, 11, ecrase=.28, casse=.3)], lambda T, A: [T.etincelles((.5, .82), 22, .36, vers=-90, ouvert=2.4), T.onde((.5, .82), .24, 8, ecrase=.28, casse=.4)])
def _():
    pose(epee(1.9), (0, 0, .18), (-14, 180, 24))
    for x, z, a in ((-.42, -.78, -14), (.40, -.80, 13)):
        pose(plaque([(-.34, -.09), (.32, -.10), (.34, .05), (.10, .09), (-.32, .07)], .6, "pierre", .03, 2), (x, .1, z), (0, a, 0))


@carte("rust_marks_add_super_rare", "lame", lambda T, A: [T.fumee((.5, .5), .40)], lambda T, A: [T.eclair((.5, .5), (.10, .82), 8, 3), T.eclair((.5, .5), (.92, .26), 8, 3), T.etincelles((.5, .5), 14, .38)])
def _():
    # L'emprise : la croix tient sa proie enchaînée, un tour de plus
    pose(croix(2.0), (0, 0, 0), (0, 12, 0))
    chaine([(-1.05, -.16, -.62), (-.45, -.24, -.20), (0, -.26, .0), (.45, -.24, .22), (1.05, -.16, .66)], .125, .036, "fer")
    chaine([(-1.0, -.22, .64), (-.40, -.34, .22), (.05, -.36, -.02), (.42, -.32, -.26), (.98, -.20, -.70)], .125, .036, "fer")
    pose([anneau(.20, ((-.05, -.06), (.05, -.06), (.05, .06), (-.05, .06)), "sombre", bord=.02), boule(.14, charge("lame", 6), facettes=True, sub=2)], (0, -.42, 0))


@carte("tempete_elargie", "lame", lambda T, A: [T.onde((.5, .5), .47, 16, casse=.25), T.onde((.5, .5), .30, 10, casse=.4)], lambda T, A: [T.etincelles((.5, .5), 18, .48, depart=.38)] + [T.eclair((.5, .5), (.5 + .30 * c, .5 + .30 * s), 6, 2) for c, s in (cs(1, 20), cs(1, 140), cs(1, 260))], remplit=.94)
def _():
    # Douze lames : huit dehors, quatre qui entrent dans la ronde
    e = epee(.62)
    for k in range(12):
        dehors = k % 3 != 2
        x, z = cs(.82 if dehors else .44, 30 * k)
        pose(copie(e), (x, 0 if dehors else -.1, z), (0, 90 - 30 * k + 62, 0), 1.0 if dehors else 1.1)
    for o in e:
        S.bpy.data.objects.remove(o)


@carte("storm_rust_legendaire", "lame", lambda T, A: [T.fumee((.5, .5), .50)] + [T.traine(arc((.5, .5), .46, 60 * k, 60 * k + 100, r2=.14), 54, 10) for k in range(6)], lambda T, A: [T.eclair((.5, .5), (.05, .20), 11, 5), T.eclair((.5, .5), (.95, .74), 11, 5), T.eclair((.5, .5), (.76, .05), 9, 4), T.etincelles((.5, .5), 30, .47, gros=1.2)], remplit=.90)
def _():
    # La tempête reprend et repose l'emprise : la croix au cœur, six lames aspirées
    e = epee(.80)
    for k in range(6):
        x, z = cs(.74, 60 * k + 20)
        pose(copie(e), (x, .1, z), (0, 90 - 60 * k - 20 + 128, 0))
    for o in e:
        S.bpy.data.objects.remove(o)
    pose(croix(1.15), (0, -.25, 0), (0, 10, 0))
    boule(.13, charge("lame", 8), facettes=True, sub=2).location = (0, -.42, 0)


@carte("storm_undertow", "lame", lambda T, A: [T.traine([(.02, .90), (.18, .40), (.50, .16), (.84, .30), (.80, .60), (.58, .62)], 190, 40), T.traine([(.10, .98), (.30, .62), (.54, .40), (.72, .46)], 110, 20)], lambda T, A: [T.etincelles((.70, .26), 26, .34, vers=-30, ouvert=2.6)], remplit=.80)
def _():
    # Le ressac : une vague d'acier roule quatre lames vers toi
    e = epee(1.05)
    for x, z, a, t in ((-.62, -.40, -8, 1.05), (-.22, .14, 26, 1.1), (.34, .30, 72, 1.0), (.60, -.18, 142, .9)):
        pose(copie(e), (x, -.1, z), (0, a, 14), t)
    for o in e:
        S.bpy.data.objects.remove(o)


# --- Brèche : la pierre des remparts, le violet de la Faille ------------------------------------------------------------------------------

def _belier(mat="pierre", force=8):
    """Tête de bélier taillée dans la pierre du rempart : front, museau, deux cornes en volute."""
    f = fissuree(mat, "faille", force, 2.2, .05)
    p = [plaque([(-.30, .52), (.30, .52), (.36, .10), (.20, -.62), (.0, -.78), (-.20, -.62), (-.36, .10)], .42, f, .10, 2), plaque([(-.13, .56), (.13, .56), (.10, -.30), (-.10, -.30)], .60, mat, .06, 1), plaque([(-.17, -.42), (.17, -.42), (.13, -.74), (-.13, -.74)], .56, mat, .05, 0)]
    for s in (-1, 1):
        pts, ep = [], []
        for k in range(13):
            t = k / 12
            r = .56 * (1 - .60 * t)
            a = 100 - 390 * t
            x, z = cs(r, a)
            pts.append((s * (.52 + x * .84), -.05 - .30 * t, .16 + z * .92))
            ep.append(1.0 - .72 * t)
        p.append(tube(pts, .165, "os", 12, ep))
        p.append(pose(boule(.07, charge("faille", 7)), (s * .21, -.24, .16), (0, s * 20, 0), (1.3, .7, .75)))
    return p


@carte("ram_wave_mult_rare", "faille", lambda T, A: [T.onde((.5, .55), .47, 14, casse=.3)], lambda T, A: [T.etincelles((.5, .80), 14, .30)])
def _():
    pose(_belier(), tourne=(8, 0, 22))


@carte("ram_wave_mult_epique", "faille", lambda T, A: [T.fumee((.5, .5), .52)] + [T.onde((.5, .52), .30 + .09 * k, 14, casse=.22) for k in range(3)], lambda T, A: [T.etincelles((.5, .82), 28, .42, gros=1.2), T.eclair((.40, .42), (.04, .18), 9, 4), T.eclair((.62, .42), (.97, .16), 9, 4)], remplit=.74)
def _():
    b = _belier(force=14)
    pose(b, tourne=(16, 0, 0))
    lueur((0, -.9, 0), "faille", 6)


@carte("belier_de_siege", "faille", lambda T, A: [T.traine([(.02, .30), (.30, .36), (.60, .46)], 110, 14)], lambda T, A: [T.etincelles(A["choc"][0], 20, .30), T.onde(A["choc"][0], .13, 8, casse=.5)])
def _():
    # Le tronc ferré, pendu à ses chaînes
    b = buche(1.7, .25) + [tour([(.27, z), (.31, z + .01), (.31, z + .12), (.27, z + .13)], "fer", 24, 30, .012) for z in (-.62, -.10, .42)]
    b += [tour([(0, .72), (.33, .72), (.36, .80), (.30, 1.0), (.16, 1.22), (0, 1.30)], "fer", 8, None, .035)]
    b += [rivet((.315 * math.cos(a), .315 * math.sin(a), z), .045, "fer", (math.cos(a), math.sin(a), 0)) for z in (-.56, -.04, .48) for a in (-2.4, -1.57, -.75)]
    pose(b, (-.18, 0, -.18), (-16, 104, 0))
    for x in (-.62, .30):
        chaine([(x, .0, .18 - .25 * (x + .62)), (x * .75 - .05, .05, 1.0)], .085, .026, "fer")
    ancre("choc", (0, 0, 1.30), b[0])


@carte("ligne_de_remparts", "faille", lambda T, A: [T.traine([(.02, .92), (.40, .82), (.98, .70)], 60, 12)], lambda T, A: [T.etincelles((.5, .84), 16, .42, vers=-90, ouvert=2.8)], remplit=.92)
def _():
    r = rempart(1.15)
    for k in range(4):
        pose(copie(r), (-.80 + .50 * k, .30 - .22 * k, .24 - .14 * k), (0, 0, 24), 1.0 + .06 * k)
    for o in r:
        S.bpy.data.objects.remove(o)


@carte("armor_power_mult_epique", "faille", lambda T, A: [T.fumee((.5, .5), .46)], lambda T, A: [T.eclair((.5, .5), (.92, .30), 8, 3), T.eclair((.5, .5), (.10, .74), 8, 3), T.etincelles((.5, .5), 18, .46, depart=.32)])
def _():
    # L'acier pousse comme une chair : des lames de métal s'enroulent autour d'un cœur violet
    boule(.34, charge("faille", 6), (1, .8, 1.1), True, 2)
    for k in range(7):
        a = 360 * k / 7
        pts, ep = [], []
        for j in range(8):
            t = j / 7
            x, z = cs(.34 + .56 * math.sin(math.pi * t * .62), a + 150 * t)
            pts.append((x, -.28 + .34 * t + .10 * math.sin(k), z))
            ep.append(.35 + 1.0 * math.sin(math.pi * (t * .85 + .10)))
        tube(pts, .115, "fer" if k % 2 else fissuree("fer", "faille", 9, 2.2, .06), 10, ep)
    lueur((0, -.7, 0), "faille", 6)


def _garde_boulonnee(n):
    r = rempart(1.75)
    pose(r, (-.12 if n < 3 else -.2, 0, 0), (0, 0, 14))
    h = [(-.20, -.24), (.20, -.24), (.26, .0), (.18, .26), (-.18, .26), (-.26, .0)]
    lieux = ((.30, -.10, 16), (.18, .46, -8), (.10, -.62, 30), (.52, .28, 4))[:n]
    for j, (x, z, a) in enumerate(lieux):
        pose([plaque(h, .13, fissuree("fer", "faille", 9, 2.6, .05) if j == 0 else "fer", .035, 1)] + [rivet((u * .74, -.07, v * .74), .036, "laiton") for u, v in h], (x, -.42 - .05 * j, z), (0, a, 12), 1.15)


@carte("guard_armor_add_rare", "faille", lambda T, A: [T.traine([(.98, .12), (.84, .24), (.70, .36)], 50, 9)], lambda T, A: [T.etincelles((.64, .52), 16, .26)])
def _():
    _garde_boulonnee(2)


@carte("guard_armor_add_epique", "faille", lambda T, A: [T.fumee((.55, .5), .46)] + [T.traine([(.99, y), (.84, y + .04), (.70, y + .08)], 50, 9) for y in (.10, .34, .62)], lambda T, A: [T.etincelles((.62, .46), 26, .34, gros=1.15), T.eclair((.62, .46), (.95, .84), 8, 3)])
def _():
    _garde_boulonnee(4)


def _parade(grand):
    pose(rempart(1.8), (-.30, .10, 0), (0, 0, 30))
    e = [lame(1.20, .24, .07, "acier")] + poignee(.36, .40, "fer")
    pose(e, (1.05, -.42, .66), (10, 246, 0))
    ancre("choc", (.08, -.5, .18))
    if grand:
        for x, z, a in ((-.02, .62, 20), (.18, .52, 70), (.14, -.22, 150)):
            pose(plaque([(-.07, -.10), (.08, -.08), (.03, .16)], .05, "acier", .012, 0), (x, -.6, z), (20, a, 0))


@carte("perfect_guard_rare", "faille", None, lambda T, A: [T.etincelles(A["choc"][0], 22, .28), T.onde(A["choc"][0], .15, 9, casse=.4)])
def _():
    _parade(False)


@carte("perfect_guard_epique", "faille", lambda T, A: [T.fumee(A["choc"][0], .42), T.onde(A["choc"][0], .40, 15, casse=.25)], lambda T, A: [T.etincelles(A["choc"][0], 40, .44, gros=1.3), T.onde(A["choc"][0], .18, 13, casse=.3), T.eclair(A["choc"][0], (.93, .92), 10, 4), T.eclair(A["choc"][0], (.62, .03), 9, 4)])
def _():
    _parade(True)


def _tour_forte(h=1.5, r=.50, inverse=False):
    """Donjon de Brèche : fût cannelé de pierre, créneaux, meurtrières éclairées."""
    p = [tour([(0, 0), (r * 1.12, 0), (r * 1.14, .10), (r, .16), (r * .92, h * .80), (r * 1.10, h * .86), (r * 1.16, h * .94), (r * .80, h * .95), (0, h * .92)], "pierre", 12, None, .02)]
    for k in range(6):
        a = 360 * k / 6 + 15
        x, y = cs(r * 1.02, a)
        p.append(pose(bloc(.24, .20, .24, "pierre", .03), (x, y, h * 1.02), (0, 0, a + 90)))
    for a, z in ((-90, .42), (-52, .72), (-128, .72), (-90, 1.0)):
        x, y = cs(r * .95, a)
        p.append(pose(plaque([(-.06, -.13), (.06, -.13), (.06, .06), (0, .15), (-.06, .06)], .06, charge("faille", 7), .008, 0), (x, y, z * h / 1.5 + .04), (0, 0, a + 90)))
    for z in (.30, .84):
        p.append(tour([(r * .97, z * h / 1.5), (r * 1.06, z * h / 1.5 + .01), (r * 1.05, z * h / 1.5 + .08), (r * .95, z * h / 1.5 + .09)], "fer", 30, 30, .01))
    return p


@carte("citadel_charged_legendaire", "faille", lambda T, A: [T.fumee((.5, .46), .52), T.onde((.5, .78), .46, 15, ecrase=.30, casse=.2)], lambda T, A: [T.eclair((.5, .18), (.10, .06), 10, 4), T.eclair((.5, .18), (.92, .08), 10, 4), T.eclair((.30, .76), (.04, .56), 8, 3), T.eclair((.70, .76), (.97, .52), 8, 3), T.etincelles((.5, .30), 26, .44, gros=1.2)], remplit=.84)
def _():
    pose(_tour_forte(1.35, .44), (0, .15, -.62))
    r = rempart(.95)
    for a in (-150, -90, -30, 20, 160):
        x, y = cs(.80, a)
        pose(copie(r), (x, y * .6, -.48), (0, 0, a + 180))
    for o in r:
        S.bpy.data.objects.remove(o)
    cristal(.62, .30, charge("faille", 9)).location = (0, .15, .62)
    lueur((0, -.6, .9), "faille", 8)


@carte("citadel_gravity", "faille", lambda T, A: [T.fumee((.5, .70), .42)] + [T.traine(p, 60, 11) for p in ([(.02, .28), (.14, .62), (.42, .80)], [(.98, .28), (.86, .62), (.58, .80)], [(.02, .98), (.22, .96), (.44, .88)], [(.98, .98), (.78, .96), (.56, .88)])], lambda T, A: [T.etincelles((.5, .86), 24, .40, depart=.20), T.onde((.5, .86), .20, 12, ecrase=.35, casse=.3)], remplit=.84)
def _():
    # La citadelle inversée : elle tombe la tête en bas et avale le sol
    pose(_tour_forte(1.45, .50), (0, 0, .92), (0, 180, 0))
    for x, z, t in ((-.74, -.52, .15), (.72, -.44, .17), (-.52, .02, .10), (.60, .14, .11), (-.84, .10, .08), (.30, -.88, .10)):
        pose(boule(t, "pierre", (1.2, .9, .8), True, 1), (x, -.1, z), (0, 40, 0))
    pose(cristal(.52, .30, charge("faille", 9)), (0, 0, -.52), (180, 0, 0))
    lueur((0, -.7, -.7), "faille", 8)


# --- Sévère : obsidienne et braise ---------------------------------------------------------------------------------------------------------

@carte("crescent_count_epique", "feu", lambda T, A: [T.traine(arc((.5, .95), r, 205, 335), 44, 10) for r in (.46, .64, .82)], lambda T, A: [T.etincelles((.5, .30), 20, .42, vers=-90, ouvert=2.8)], remplit=.90)
def _():
    e = eclat(1.55)
    for z, t, a in ((-.52, .82, 0), (.0, 1.0, 0), (.54, 1.16, 0)):
        pose(copie(e), (0, -.1 * z, z), (0, a, 0), t)
    for o in e:
        S.bpy.data.objects.remove(o)


def _flammeche(x, z, t, y=-.2):
    pose(tour([(0, -.20), (.13, -.14), (.17, .02), (.11, .22), (.04, .40), (0, .50)], charge("feu", 6), 16, 60), (x, y, z), (0, S.R.uniform(-14, 14), 0), t)


@carte("ember_count_add_rare", "feu", lambda T, A: [T.flammes((A["f"][0][0], A["f"][0][1] + .06), .16, .28, 7), T.traine([(.40, .62), (.56, .46), A["f"][0]], 36, 8)], lambda T, A: [T.etincelles(A["f"][0], 14, .20)])
def _():
    pose(sceau(.56, crans=7), (-.26, 0, -.24), (28, 0, -10))
    _flammeche(.58, .46, 1.0)
    ancre("f", (.58, -.2, .52))
    lueur((-.26, -.3, -.24), "feu", 6)


@carte("ember_count_add_epique", "feu", lambda T, A: [T.fumee((.44, .60), .34)] + [T.flammes((q[0], q[1] + .06), .19, .34, 8) for q in A["f"]] + [T.traine([(.44, .62), ((.44 + q[0]) / 2 + .03, (.62 + q[1]) / 2 - .02), q], 40, 9) for q in A["f"]], lambda T, A: [T.etincelles(q, 16, .22) for q in A["f"]] + [T.onde((.44, .62), .30, 8, ecrase=.6, casse=.5)])
def _():
    pose(sceau(.60, crans=8), (-.12, 0, -.36), (34, 0, 0))
    for x, z, t in ((-.62, .52, 1.1), (.64, .42, 1.25)):
        _flammeche(x, z, t)
        ancre("f", (x, -.2, z + .05))
    boule(.17, charge("feu", 8), facettes=True, sub=2).location = (-.12, -.05, -.36)
    lueur((-.12, -.4, -.30), "feu", 8)


def _tessons(n, l):
    for k in range(n):
        a = 45 + (k - (n - 1) / 2) * (30 if n == 2 else 24)
        d = .10 + (.10 if k % 2 else 0)
        x, z = math.sin(math.radians(a)), math.cos(math.radians(a))
        c = [(-.13, 0), (.10, .05), (.17, l * .45), (.02, l), (-.10, l * .52)]
        pose(plaque(c, .14, fissuree("obsidienne", "feu", 12, 2.8, .09), .035, 1), (-.66 + x * d * 3, -.05 * k, -.66 + z * d * 3), (S.R.uniform(-8, 8), a, S.R.uniform(-20, 20)), 1.0 + (.12 if k == n // 2 else 0))
    ancre("pied", (-.72, 0, -.72))


@carte("shard_count_add_rare", "feu", lambda T, A: [T.traine([A["pied"][0], (.42, .50), (.80, .18)], 90, 14)], lambda T, A: [T.etincelles(A["pied"][0], 16, .40, vers=-45, ouvert=1.4)])
def _():
    _tessons(2, 1.10)


@carte("shard_count_add_epique", "feu", lambda T, A: [T.fumee((.36, .64), .44), T.flammes((A["pied"][0][0] + .05, A["pied"][0][1] + .06), .30, .40, 10, .4)], lambda T, A: [T.etincelles(A["pied"][0], 34, .78, vers=-45, ouvert=1.7, gros=1.1)])
def _():
    _tessons(5, 1.25)
    lueur((-.6, -.6, -.6), "feu", 7)


@carte("couronne_echo_mult_legendaire", "feu", lambda T, A: [T.fumee((.5, .5), .52), T.flammes((.5, .66), .62, .60, 20), T.onde((.5, .80), .47, 14, ecrase=.26, casse=.25)], lambda T, A: [T.etincelles((.5, .40), 34, .47, vers=-90, ouvert=2.8, gros=1.15), T.onde((.5, .72), .34, 9, ecrase=.24, casse=.45)], remplit=.80)
def _():
    pose(couronne(.92, .62, 9, fissuree("obsidienne", "feu", 9, 2.0, .06)), (0, 0, -.66), (14, 0, 0))
    pose(couronne(.56, .66, 7, fissuree("obsidienne", "feu", 12, 2.4, .09)), (0, 0, -.02), (14, 0, 10))
    lueur((0, -.2, .2), "feu", 10)
    lueur((0, .0, -.4), "feu", 10)


@carte("braise_pulses_add_rare", "feu", lambda T, A: [T.flammes((A["b"][0][0] - .10, A["b"][0][1] + .10), .22, .26, 8, -.5)], lambda T, A: [T.etincelles(A["b"][0], 16, .24, vers=190, ouvert=1.6)])
def _():
    pose(soufflet(24), (.34, 0, .22), (-24, -26, 12))
    boule(.24, charge("feu", 7), facettes=True, sub=2).location = (-.84, -.1, -.56)
    ancre("b", (-.84, -.1, -.56))
    lueur((-.7, -.6, -.4), "feu", 6)


@carte("braise_pulses_add_epique", "feu", lambda T, A: [T.fumee(A["b"][0], .40), T.flammes((A["b"][0][0] + .02, A["b"][0][1] + .10), .36, .46, 14, -.25), T.onde(A["b"][0], .22, 11, casse=.4), T.onde(A["b"][0], .32, 9, casse=.5)], lambda T, A: [T.etincelles(A["b"][0], 32, .40, gros=1.2)])
def _():
    pose(soufflet(46), (.34, 0, .22), (-24, -26, 12))
    pose(sceau(.30, crans=6), (-.94, -.1, -.62), (22, 0, 0))
    boule(.17, charge("feu", 9), facettes=True, sub=2).location = (-.94, -.15, -.62)
    ancre("b", (-.94, -.1, -.60))
    lueur((-.8, -.6, -.5), "feu", 8)


def _griffes(n, r):
    boule(r, fissuree("obsidienne", "feu", 16, 1.8, .22), facettes=True, sub=3)
    for k in range(n):
        a = 360 * k / n + 12
        pts = []
        for j in range(6):
            t = j / 5
            x, z = cs(.98 - .74 * t, a + 26 * t)
            pts.append((x, .15 - .72 * math.sin(math.pi * t * .62), z))
        tube(pts, .115, "fer", 8, [1.2, 1.15, 1.0, .8, .5, .1])
    anneau(.96, ((-.07, -.09), (.07, -.09), (.09, .0), (.07, .09), (-.07, .09)), "sombre", use=.01).location = (0, .16, 0)
    for o in rivets(.96, n, .05, .05, "laiton", de=12 + 180 / n):
        pass


@carte("seal_contained_rare", "feu", lambda T, A: [T.fumee((.5, .5), .34)], lambda T, A: [T.etincelles((.5, .5), 12, .40, depart=.24)])
def _():
    _griffes(4, .40)
    lueur((0, -.7, 0), "feu", 3)


@carte("seal_contained_epique", "feu", lambda T, A: [T.fumee((.5, .5), .52), T.flammes((.5, .62), .50, .58, 16)], lambda T, A: [T.etincelles((.5, .5), 32, .47, gros=1.2, depart=.24), T.eclair((.5, .5), (.10, .16), 8, 3), T.eclair((.5, .5), (.90, .20), 8, 3)])
def _():
    _griffes(6, .54)
    lueur((0, -.8, 0), "feu", 6)


@carte("air_detonate_rare", "feu", lambda T, A: [T.traine([(.98, .02), (.80, .22), (.58, .44)], 180, 26), T.flammes((.62, .50), .22, .42, 9, .8)], lambda T, A: [T.onde((.40, .84), .38, 13, ecrase=.30, casse=.3), T.etincelles((.42, .80), 22, .36, vers=-90, ouvert=2.6)])
def _():
    pose(eclat(1.35), (.10, -.1, .28), (0, 48, 10))
    pose(sceau(.62, crans=8), (-.22, 0, -.66), (64, 0, 0))
    boule(.12, charge("feu", 9), facettes=True, sub=2).location = (-.22, 0, -.62)
    lueur((-.1, -.5, -.3), "feu", 6)


@carte("eruption_ardente", "feu", lambda T, A: [T.flammes((.5, .74), .30, .66, 14), T.fumee((.5, .34), .32)], lambda T, A: [T.etincelles((.5, .56), 34, .52, vers=-90, ouvert=1.3, gros=1.2)])
def _():
    # La dalle crève : un cratère d'obsidienne
    for k in range(9):
        a = 360 * k / 9
        x, y = cs(.62, a)
        h = .62 + .22 * S.R.random()
        c = plaque([(-.26, 0), (.26, 0), (.18, h * .6), (.03, h), (-.16, h * .55)], .20, fissuree("obsidienne", "feu", 10, 2.4, .07), .03, 1)
        pose(c, (x, y * .55, -.72), (-34, 0, a + 90))
    for x, z, t in ((-.50, .34, .13), (.46, .50, .15), (.10, .78, .10), (-.22, .66, .08)):
        pose(boule(t, fissuree("obsidienne", "feu", 10, 4, .10), facettes=True, sub=1), (x, -.1, z))
    boule(.36, charge("feu", 8), (1.2, .8, .5), True, 2).location = (0, 0, -.52)
    lueur((0, -.3, -.2), "feu", 10)


@carte("fournaise_royale", "feu", lambda T, A: [T.fumee((.5, .42), .46)], lambda T, A: [T.flammes((.5, .74), .34, .34, 13), T.etincelles((.5, .56), 20, .40, vers=-90, ouvert=2.0)])
def _():
    # La gueule du four porte la couronne
    voute = [(-.76, -.92), (-.76, .10)] + [cs(.76, a) for a in range(172, 0, -12)] + [(.76, .10), (.76, -.92)]
    voute = [(x, z + (.10 if 0 < k < len(voute) - 1 else 0)) for k, (x, z) in enumerate(voute)]
    creux = [(x * .60, z * .66 - .14) for x, z in voute][::-1]
    plaque(voute, .50, "fer", .05, 3, [creux])
    plaque([(x * .60, z * .66 - .14) for x, z in voute], .04, charge("feu", 5), 0, 0).location = (0, .24, 0)
    for k in range(5):
        x = -.36 + .18 * k
        plaque([(x - .035, -.72), (x + .035, -.72), (x + .035, .20 - abs(k - 2) * .10), (x, .32 - abs(k - 2) * .10), (x - .035, .20 - abs(k - 2) * .10)], .08, "sombre", .012, 0).location = (0, -.20, 0)
    for k in range(5):
        a = 90 + 36 * (k - 2)
        x, z = cs(.80, a)
        pose([plaque([(-.13, 0), (.13, 0), (.09, .16), (0, .40 if k == 2 else .30), (-.09, .16)], .16, "laiton", .025, 0), pose(boule(.05, charge("feu", 6), facettes=True, sub=1), (0, -.10, .08))], (x, -.05, z + .20), (0, 90 - a, 0))
    for x, z in ((-.62, -.70), (.62, -.70), (-.62, -.10), (.62, -.10)):
        rivet((x, -.26, z), .055)
    lueur((0, -.6, -.3), "feu", 5)


@carte("crown_pyres", "feu", lambda T, A: [T.fumee((.5, .40), .46)] + [T.flammes((q[0], q[1] + .04), .20, .36, 9) for q in A["b"]] + [T.flammes((.5, .40), .40, .36, 13)], lambda T, A: [T.etincelles(q, 10, .22, vers=-90, ouvert=1.8) for q in A["b"]] + [T.etincelles((.5, .30), 18, .36, vers=-90, ouvert=2.2)], remplit=.86)
def _():
    # Une couronne, trois bûchers prêts
    pose(couronne(.62, .60, 7, fissuree("obsidienne", "feu", 10, 2.2, .07)), (0, .2, .10), (12, 0, 0))
    for x, y, z in ((-.74, -.1, -.62), (.74, -.1, -.62), (0, -.5, -.86)):
        for a, d in ((38, 0), (-38, .02), (4, .06)):
            pose(buche(.62, .075), (x, y + d, z), (12, a, 0))
        boule(.14, charge("feu", 8), (1.2, .8, .7), True, 1).location = (x, y - .06, z + .10)
        ancre("b", (x, y, z + .16))
    lueur((0, -.2, .3), "feu", 8)


# --- Demain-9 : l'horloge et la basket ----------------------------------------------------------------------------------------------------------

def _metronome(a):
    p = [plaque([(-.62, -.92), (.62, -.92), (.30, .86), (-.30, .86)], .60, "fer", .05, 2), plaque([(-.46, -.62), (.46, -.62), (.22, .74), (-.22, .74)], .62, "sombre", .02, 0), plaque([(-.74, -1.02), (.74, -1.02), (.70, -.84), (-.70, -.84)], .80, "fer", .04, 1)]
    for k in range(7):
        w = .16 if k % 2 else .10
        p.append(pose(bloc(w, .03, .028, charge("faille", 4), .006), (0, -.325, -.30 + .15 * k)))
    b = [tube([(0, 0, 0), (0, 0, 1.55)], .032, "acier", 8), plaque([(-.15, 1.02), (.15, 1.02), (.19, 1.26), (-.19, 1.26)], .14, "laiton", .025, 0), pose(boule(.05, charge("faille", 7)), (0, -.08, 1.14))]
    pose(b, (0, -.40, -.62), (0, a, 0))
    p.append(rivet((0, -.42, -.62), .08, "laiton"))
    return p + b


@carte("kick_cooldown_cut_rare", "faille", lambda T, A: [T.traine(arc((.5, .82), .60, -112, -68), 60, 12)], lambda T, A: [T.etincelles((.74, .22), 12, .20)])
def _():
    pose(_metronome(22), tourne=(0, 0, 18))


@carte("kick_cooldown_cut_epique", "faille", lambda T, A: [T.fumee((.5, .40), .44)] + [T.traine(arc((.5, .82), r, -138, -42), 70, 14) for r in (.50, .70)], lambda T, A: [T.etincelles((.86, .30), 20, .24), T.eclair((.86, .32), (.52, .10), 8, 3), T.onde((.86, .32), .13, 8, casse=.4)], doubles=())
def _():
    pose(_metronome(42), tourne=(0, 0, -16))
    for a in (14, -14):
        b = [tube([(0, 0, 0), (0, 0, 1.5)], .026, charge("faille", 2.0), 8), plaque([(-.14, 1.02), (.14, 1.02), (.18, 1.24), (-.18, 1.24)], .10, charge("faille", 2.0), .02, 0)]
        pose(b, (0, -.36, -.62), (0, a, -16))


@carte("outbound_mark_rare", "faille", lambda T, A: [T.traine([(.99, .60), (.80, .58), (.60, .56)], 110, 16)], lambda T, A: [T.onde((.26, .84), .20, 10, ecrase=.32, casse=.25), T.etincelles((.30, .80), 14, .26, vers=200, ouvert=2)])
def _():
    pose(basket(1.75), (0, 0, .05), (0, -10, 18))


@carte("outbound_mark_epique", "faille", lambda T, A: [T.fumee((.38, .60), .44), T.traine([(.99, .44), (.74, .46), (.50, .52)], 190, 30)], lambda T, A: [T.onde((x, y), .15, 9, ecrase=.34, casse=.2) for x, y in ((.20, .88), (.52, .93), (.84, .88))] + [T.eclair((.24, .70), (.03, .36), 9, 4), T.etincelles((.24, .72), 28, .36, vers=190, ouvert=2.4, gros=1.2)], doubles=[(.13, -.035, .45), (.25, -.05, .22)])
def _():
    pose(basket(1.6), (-.12, 0, .16), (0, 14, 22))


def _boucle(n, vif):
    # Un anneau de rouages qui se mord la queue ; l'aiguille revient toujours
    pts, ep = [], []
    for k in range(97):
        t = 2 * math.pi * k / 96
        pts.append((.92 * math.sin(t), .26 * math.cos(t), .56 * math.sin(2 * t)))
    tube(pts, .125, "fer", 10, lisse=False)
    tube([(x, y - .135, z) for x, y, z in pts], .030, charge("faille", vif), 6, lisse=False)
    for k in range(n):
        i = int(96 * (k + .5) / n)
        x, y, z = pts[i]
        d = S.Vector(pts[i + 1]) - S.Vector(pts[i - 1])
        o = tour([(.13, -.06), (.17, -.05), (.17, .05), (.13, .06)], "laiton", 12, 30, .012)
        o.matrix_world = S.Matrix.Translation((x, y, z)) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4()
    pose([plaque([(-.05, -.16), (.05, -.16), (.07, .40), (0, .62), (-.07, .40)], .05, "acier", .014, 0), rivet((0, -.04, 0), .09, "laiton")], (0, -.42, 0), (0, 52, 0))


@carte("return_skill_refund_super_rare", "faille", lambda T, A: [T.traine(arc((.28, .5), .26, 40, 320), 44, 10)], lambda T, A: [T.etincelles((.5, .5), 14, .30)])
def _():
    _boucle(6, 4)


@carte("return_skill_refund_legendaire", "faille", lambda T, A: [T.fumee((.5, .5), .52, .7), T.traine(arc((.28, .5), .27, 40, 320), 70, 16), T.traine(arc((.72, .5), .27, 220, 500), 70, 16)], lambda T, A: [T.eclair((.5, .5), (.10, .10), 9, 4), T.eclair((.5, .5), (.92, .90), 9, 4), T.eclair((.5, .5), (.84, .06), 8, 3), T.etincelles((.5, .5), 28, .46, gros=1.2)], remplit=.90)
def _():
    _boucle(12, 7)
    pose(boule(.16, charge("faille", 9), facettes=True, sub=2), (0, -.36, 0))
    for a in (128, 200, 290):
        pose(plaque([(-.04, .10), (.04, .10), (.05, .40), (0, .54), (-.05, .40)], .04, charge("faille", 3), .01, 0), (0, -.40, 0), (0, a, 0))


@carte("return_reserve_rare", "faille", lambda T, A: [T.fumee((.5, .74), .28)], lambda T, A: [T.etincelles((.5, .5), 12, .30, vers=-90, ouvert=1.0)])
def _():
    pose(sablier("faille", .12, "laiton"), tourne=(6, -10, 0))


@carte("return_reserve_epique", "faille", lambda T, A: [T.fumee((.5, .5), .46), T.traine([(.12, .96), (.04, .56), (.26, .22), (.46, .16)], 60, 14), T.traine([(.88, .96), (.96, .56), (.74, .22), (.54, .16)], 60, 14)], lambda T, A: [T.etincelles((.5, .22), 22, .32, gros=1.1), T.eclair((.5, .64), (.5, .30), 8, 3)])
def _():
    pose(sablier("faille", .85, "laiton"), tourne=(6, 10, 0))
    for x, z, t in ((-.62, .10, .09), (.64, .22, .10), (-.56, .52, .07), (.52, -.30, .07)):
        pose(boule(t, charge("faille", 5), facettes=True, sub=1), (x, -.1, z))


@carte("echo_marks_legendaire", "faille", lambda T, A: [T.fumee((.5, .5), .52), T.traine([(.04, .22), (.36, .40), (.70, .72)], 130, 22)], lambda T, A: [T.eclair((.24, .24), (.50, .47), 10, 3), T.eclair((.50, .47), (.76, .74), 10, 3), T.etincelles((.76, .74), 26, .30, gros=1.2), T.onde((.74, .72), .25, 11, casse=.35)], remplit=.92)
def _():
    # Trois temps : trois cadrans, chacun plus grand et plus chargé que le précédent
    for x, y, z, t, a in ((-.66, .35, .62, .44, (330, 200)), (-.14, .12, .10, .60, (50, 200)), (.46, -.25, -.44, .84, (0, 120))):
        pose(cadran(.80, "fer", "faille", 12, a), (x, y, z), (0, 0, 0), t)


@carte("contrebas", "faille", lambda T, A: [T.traine([(.84, .0), (.70, .26), (.52, .52)], 150, 22), T.onde((.36, .88), .34, 11, ecrase=.28, casse=.3)], lambda T, A: [T.etincelles((.34, .84), 22, .34, vers=-90, ouvert=2.6)])
def _():
    pose(basket(1.65), (0, 0, .12), (0, -52, 16))


@carte("repli_anticipe", "faille", lambda T, A: [T.traine([(.06, .86), (.62, .98), (.99, .62), (.80, .20), (.44, .16)], 90, 22)], lambda T, A: [T.traine([(.90, .34), (.72, .16), (.42, .17)], 40, 9), T.etincelles((.36, .20), 12, .20, vers=190, ouvert=1.4)], remplit=.74)
def _():
    # Elle est déjà repartie dans l'autre sens
    b = basket(1.6)
    pose(b, (-.10, 0, .0), (0, 0, 0), (-1, 1, 1))
    pose(b, tourne=(8, -14, -20))


@carte("zero_point", "faille", lambda T, A: [T.fumee((.5, .5), .54)] + [T.traine(arc((.5, .5), .48, 45 * k, 45 * k + 88, r2=.10), 46, 9) for k in range(8)], lambda T, A: [T.etincelles((.5, .5), 34, .48, gros=1.25, depart=.12), T.eclair((.5, .5), (.08, .24), 10, 4), T.eclair((.5, .5), (.93, .68), 10, 4)], remplit=.88)
def _():
    # Le cadran s'effondre sur son centre
    for k in range(12):
        a = 30 * k + 6
        r = .84 - .05 * (k % 3)
        x, z = cs(r, a)
        c = [cs(.80, d) for d in range(-13, 14, 5)] + [cs(.58, d) for d in range(12, -14, -5)]
        c = [(u - .70, v) for u, v in c]
        pose([plaque(c, .14, "fer", .03, 1), pose(bloc(.13, .05, .04, charge("faille", 5), .008), (0, -.08, 0))], (x, .25 * (k % 2) - .1, z), (S.R.uniform(-24, 24), -a, S.R.uniform(-28, 28)))
    boule(.21, "sombre").location = (0, 0, 0)
    anneau(.27, ((-.03, -.03), (.03, -.03), (.03, .03), (-.03, .03)), charge("faille", 10), bord=.01)
    for a in (40, 215):
        pose(plaque([(-.05, .30), (.05, .30), (.06, .56), (0, .74), (-.06, .56)], .05, "acier", .012, 0), (0, -.12, 0), (0, a, 0))
    lueur((0, -.6, 0), "faille", 10)
