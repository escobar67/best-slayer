"""Recettes des 24 mutations de geste de la forge : un seul objet, un seul geste, lisibles à 72 px. Voir recettes.py.

Sortie : Data/forge/mut_<nom>.png (256 px) et sa petite image. Fantassin : acier et lame ; Brèche : pierre et Faille ;
Sévère : obsidienne et feu ; Demain-9 : fer d'horloge et Faille.
"""
from recettes import (S, ancre, anneau, arc, basket, bloc, boule, botte, cadran, carte, chaine, charge, copie, cristal, cs, fissuree, goutte, lame, lueur,
                      math, plaque, pointe, poignee, pose, rempart, rivet, rivets, roue, runes, sceau, tour, tube)

VIF = 9


def mutation(nom, teinte, arriere=None, avant=None, **reglages):
    return carte("forge_" + nom, teinte, arriere, avant, **{"remplit": .90, **reglages})


def noyau(at, teinte, r=.13):
    """Le seul point clair de l'image."""
    return pose(boule(r, charge(teinte, VIF), facettes=True, sub=2), at)


# --- Fantassin -------------------------------------------------------------------------------------------------------------------------

@mutation("faille_ouverte", "lame", lambda T, A: [T.fumee((.5, .5), .40)], lambda T, A: [T.etincelles((.5, .5), 18, .40, vers=-90, ouvert=2.6)])
def _():
    # Une fente debout dans l'air, bords arrachés ; quatre lames y mordent
    g = [(0, 1.0), (-.12, .70), (-.06, .52), (-.26, .24), (-.18, .04), (-.30, -.22), (-.14, -.46), (-.16, -.68), (0, -1.0)]
    d = [(.14, -.64), (.10, -.42), (.28, -.16), (.18, .08), (.26, .30), (.08, .56), (.10, .74)]
    c = (g + d)[::-1]
    plaque([(x * .92, z * .97) for x, z in c], .06, charge("lame", VIF), 0, 0)
    plaque([(x * 1.75 + (.05 if x > 0 else -.05 if x < 0 else 0), z * 1.10) for x, z in c], .22, "sombre", .05, 0, [c[::-1]])
    for s in (-1, 1):
        for z in (1, -1):
            pose([lame(.84, .34, .13, "acier", .16 * s * z, .62), bloc(.44, .22, .15, "laiton", .03), rivet((0, -.11, 0), .05)], (s * .84, -.18, z * .62), (0, -s * (90 + 32 * z), 0))
    lueur((0, -.7, 0), "lame", 6)


@mutation("taille_croix", "lame", lambda T, A: [T.fumee((.5, .5), .44)], lambda T, A: [T.etincelles((.5, .5), 26, .48, depart=.16)])
def _():
    # Une plaque d'armure fendue en croix d'un seul coup : quatre quartiers s'écartent
    for a in (45, 135, 225, 315):
        pose(lame(1.32, .30, .10, charge("lame", 6), 0, .75, gorge=False), (0, .02, 0), (0, a, 0))
    for k in range(4):
        q = [plaque([(-.60, .72), (.60, .72), (.66, .62), (.06, .07), (-.06, .07), (-.66, .62)], .24, "fer", .05, 2), rivet((-.40, -.13, .60), .055, "laiton"), rivet((.40, -.13, .60), .055, "laiton")]
        pose(q, (0, -.06, .15), (S.R.uniform(-10, 10), S.R.uniform(-3, 3), 0))
        pose(q, tourne=(0, 90 * k, 0))
    noyau((0, -.16, 0), "lame", .15)


@mutation("lame_aimant", "lame", lambda T, A: [T.traine([(.06, x), (.20, y), (.36, z)], 40, 9) for x, y, z in ((.62, .70, .72), (.94, .84, .78))], lambda T, A: [T.etincelles((.24, .78), 14, .22)])
def _():
    # Un aimant aux deux bouts affûtés : ce qui coupe revient à lui
    m = [anneau(.56, ((-.19, -.18), (.19, -.18), (.19, .18), (-.19, .18)), "fer", 0, 180, .045, .008)]
    m += runes(.56, 5, charge("lame", 5), -.19, .17, 28, 152, .020)
    for s in (-1, 1):
        m += [pose(bloc(.38, .36, .26, "sombre", .04), (s * .56, 0, -.11)), pose(tour([(.27, 0), (.29, .02), (.29, .08), (.27, .10)], "laiton", 4, None, .015), (s * .56, 0, -.29), (0, 0, 45))]
        m.append(pose(plaque([(-.20, 0), (.20, 0), (.20, -.30), (-s * .20, -.78), (-.20, -.30)] if s < 0 else [(-.20, 0), (.20, 0), (.20, -.30), (-.20, -.78)], .30, "acier", .07, 1), (s * .56, 0, -.26)))
    pose(m, (.18, 0, .20), (6, 42, 14))
    for x, z, a in ((-.86, -.26, 118), (-.42, -.92, 20)):
        pose([lame(.40, .16, .06, "acier", 0, .7), pose(bloc(.26, .08, .07, "laiton", .015), (0, 0, 0))], (x, -.1, z), (0, a - 50, 0))
    noyau((-.50, -.10, -.50), "lame", .13)
    lueur((-.4, -.8, -.4), "lame", 7)


@mutation("lame_fendue", "lame", lambda T, A: [T.fumee((.5, .42), .36), T.eclair((.5, .60), (.5, .02), 12, 5)], lambda T, A: [T.etincelles((.5, .36), 18, .34, vers=-90, ouvert=1.4)])
def _():
    # L'épée s'ouvre en deux de la pointe à la garde
    e = []
    for s in (-1, 1):
        c = [(.02, 0), (.24, 0), (.27, .40), (.40, .86), (.72, 1.42), (.38, 1.10), (.14, .66), (.05, .32)]
        e.append(plaque([(s * x, z) for x, z in c], .15, "acier", .045, 2))
        e.append(plaque([(s * x, z) for x, z in ((.03, .02), (.08, .30), (.19, .66), (.40, 1.06), (.12, .64), (.02, .30))], .17, charge("lame", 5), .004, 0))
    e += poignee(.46, .74, "laiton", .075)
    pose(e, (0, 0, -.36), (6, 0, -12), 1.05)
    noyau((0, -.16, -.32), "lame", .12)
    lueur((0, -.6, .1), "lame", 6)


@mutation("contre_pied", "lame", lambda T, A: [T.traine(arc((.34, .52), .52, -62, 62), 90, 20)], lambda T, A: [T.etincelles((.84, .40), 16, .26, vers=0, ouvert=1.8)])
def _():
    # Un éperon-faux au talon : ce qui te suit s'y coupe
    b = botte("fer")
    b += [pose(tour([(.10, -.10), (.17, -.08), (.17, .08), (.10, .10)], "laiton", 24, 30, .015), (.32, 0, .16), (90, 0, 0)), pose(lame(1.12, .38, .12, "acier", -.34, .75), (.34, 0, .20), (0, 66, 0))]
    b.append(pose(lame(.92, .10, .15, charge("lame", 5), -.34, .75, gorge=False), (.44, 0, .22), (0, 66, 0)))
    pose(b, (-.10, 0, -.36), (0, -14, 12), 1.05)
    noyau((.22, -.30, -.20), "lame", .11)


@mutation("estoc_vide", "lame", lambda T, A: [T.traine([(.92, .06), (.74, .24), (.54, .46)], 90, 16)], lambda T, A: [T.etincelles((.50, .50), 26, .36, vers=135, ouvert=2.0, gros=1.2)], focale=44)
def _():
    # La pointe crève la plaque et ressort vers nous
    d = [tour([(.24, -.07), (.74, -.09), (.80, -.03), (.80, .05), (.74, .09), (.24, .05)], "fer", 40, 35, .02), tour([(.60, .06), (.64, .12), (.70, .12), (.74, .07)], "laiton", 40, 35, .01)]
    for k in range(8):
        x, y = cs(.22, 45 * k)
        d.append(pose(plaque([(-.11, 0), (.11, 0), (.02, .34)], .06, "fer", .015, 0), (x, y, .02), (-52, 0, 45 * k + 90)))
        d.append(rivet((*cs(.48, 45 * k + 22), .08), .05, "acier", (0, 0, 1)))
    e = [lame(1.55, .36, .14, "acier", 0, .55)] + poignee(.42, .62, "laiton", .07)
    e.append(pose(lame(1.2, .09, .17, charge("lame", 6), 0, .5, gorge=False), (0, 0, .12)))
    pose(e, (0, 0, -.34))
    pose(d + e, (.0, 0, .0), (50, 0, 0))
    pose(d + e, (0, 0, 0), (0, 226, 0))
    lueur((-.3, -1.0, -.3), "lame", 7)


# --- Brèche ------------------------------------------------------------------------------------------------------------------------------

@mutation("marteau", "faille", lambda T, A: [T.traine([(.62 + .1 * k, .02), (.60 + .08 * k, .20), (.52 + .06 * k, .40)], 60, 12) for k in range(3)], lambda T, A: [T.etincelles((.40, .80), 26, .42, vers=-90, ouvert=3.0, gros=1.2), T.eclair((.40, .82), (.03, .70), 9, 3), T.eclair((.44, .84), (.97, .80), 9, 3)])
def _():
    # Un bloc de rempart au bout d'un manche : il pilonne la dalle
    m = [bloc(.78, .60, 1.06, "pierre", .07)]
    for z in (-.40, .40):
        m.append(pose(bloc(.86, .68, .15, "fer", .035), (0, 0, z)))
        m += [rivet((x, -.35, z), .05, "laiton") for x in (-.30, .30)]
    m += [pose(bloc(.20, .66, .24, "pierre", .04), (x, 0, .62)) for x in (-.27, .02, .31)]
    m.append(pose(cristal(.40, .26, charge("faille", 5)), (0, -.32, -.19)))
    m.append(tube([(.30, .0, .06), (.90, .04, .10), (1.40, .06, .12)], .085, "bois", 12))
    m.append(pose(tour([(.0, -.02), (.13, 0), (.14, .14), (0, .16)], "fer", 12, None, .02), (1.36, .06, .12), (0, 90, 0)))
    pose(m, (-.28, 0, .06), (0, -24, 10))
    for x, z, a in ((-.86, -.80, -24), (-.28, -.94, 4), (.34, -.86, 20)):
        pose(plaque([(-.32, -.14), (.30, -.12), (.34, .08), (0, .15), (-.30, .10)], .6, "pierre", .03, 2), (x, 0, z), (0, a, 0))
    noyau((-.20, -.36, -.66), "faille", .14)
    lueur((-.2, -.8, -.6), "faille", 8)


@mutation("mur_roulant", "faille", lambda T, A: [T.traine([(1.0, y), (.80, y - .02), (.56, y - .03)], 60, 12) for y in (.30, .52, .78)], lambda T, A: [T.etincelles((.24, .88), 20, .28, vers=200, ouvert=1.4)])
def _():
    # Une roue crénelée, taillée dans le rempart
    r = [roue(.94, 9, .20, .56, .0, "pierre", .02), anneau(.60, ((-.05, -.34), (.06, -.34), (.06, -.26), (-.05, -.26)), "fer", bord=.02)]
    r.append(pose(tour([(0, 0), (.30, 0), (.32, .05), (.24, .15), (.18, .17), (0, .17)], "fer", 8, None, .02), (0, -.27, 0), (90, 0, 0)))
    r += rivets(.60, 9, -.34, .05, "laiton", 20)
    r += runes(.44, 7, charge("faille", 5), -.29, .17, 0, 360, .020)
    r.append(pose(boule(.15, charge("faille", VIF), facettes=True, sub=2), (0, -.46, 0)))
    pose(r, (0, 0, .08), (0, -14, 30))
    lueur((-.2, -1.1, .1), "faille", 6)


@mutation("dette_de_fer", "faille", lambda T, A: [T.traine([(.98, .06), (.86, .34), (.60, .56)], 110, 18)], lambda T, A: [T.etincelles((.34, .76), 20, .34, vers=160, ouvert=2.0)])
def _():
    # Le boulet qu'on traîne : chaque coup reçu l'a chargé
    b = [boule(.64, fissuree("fer", "faille", 9, 1.8, .055)), tour([(.60, -.09), (.69, -.08), (.69, .08), (.60, .09)], "sombre", 40, 30, .02)]
    b += [rivet((*cs(.69, a), 0), .055, "laiton", (*cs(1, a), 0)) for a in range(-160, 0, 28)]
    b.append(pose(anneau(.15, ((-.05, -.06), (.05, -.06), (.05, .06), (-.05, .06)), "acier", bord=.015), (0, 0, .74)))
    pose(b, (-.26, 0, -.30), (14, 34, 0))
    chaine([(.20, -.04, .36), (.46, -.10, .62), (.86, 0, .60), (.98, .1, .96)], .15, .048, "acier")
    lueur((-.4, -1.1, -.2), "faille", 5)


@mutation("epines", "faille", lambda T, A: [T.fumee((.5, .70), .36)] + [T.traine([(.5, .74), (.5 + .24 * math.sin(math.radians(a)), .74 - .24 * math.cos(math.radians(a))), (.5 + .46 * math.sin(math.radians(a)), .74 - .5 * math.cos(math.radians(a)))], 40, 8) for a in (-31, 31)], lambda T, A: [T.etincelles((.5, .66), 20, .40, vers=-90, ouvert=2.6)])
def _():
    # Du blindage frappé jaillissent cinq lances
    for k in range(5):
        a = -62 + 31 * k
        l = [tube([(0, 0, .2), (0, 0, .92)], .055, "bois", 10), plaque([(-.10, 0), (.10, 0), (.17, .16), (0, .62), (-.17, .16)], .11, "acier", .04, 1), tour([(.07, -.07), (.10, -.05), (.09, .04), (.06, .06)], "laiton", 20, 30, .01)]
        pose(l[1:], (0, 0, .88))
        pose(l, (0, -.02 * (k % 2), -.62), (0, a, 0), 1.0 if k in (1, 2, 3) else .92)
    c = [cs(.60, a) for a in range(0, 181, 15)]
    pose([plaque([(x, z) for x, z in c] + [(-.60, -.16), (.60, -.16)], .40, "pierre", .06, 2), anneau(.55, ((-.05, -.24), (.07, -.24), (.07, .20), (-.05, .20)), "fer", 0, 180, .02)], (0, -.12, -.74))
    pose(rivets(.55, 10, -.25, .042, "laiton", 18)[:5], (0, -.12, -.74))
    noyau((0, -.36, -.56), "faille", .17)
    lueur((0, -.9, -.2), "faille", 6)


@mutation("harpon", "faille", lambda T, A: [T.traine([(.90, .02), (.72, .24), (.50, .50)], 100, 18)], lambda T, A: [T.etincelles((.16, .84), 18, .26, vers=135, ouvert=1.8)], focale=60)
def _():
    # Le harpon et sa chaîne : il part, il ramène
    h = [plaque([(0, .98), (.22, .48), (.40, .04), (.13, .20), (.10, -.12), (-.10, -.12), (-.13, .20), (-.40, .04), (-.22, .48)], .17, "acier", .055, 2), plaque([(-.035, .02), (.035, .02), (.02, .66), (-.02, .66)], .20, charge("faille", 5), .004, 0),
         tour([(.10, -.26), (.16, -.24), (.16, -.08), (.11, -.05)], "laiton", 24, 30, .015), tube([(0, 0, -.10), (0, 0, -.92)], .075, "bois", 12), tour([(0, -1.02), (.12, -1.01), (.13, -.88), (.09, -.86)], "fer", 24, 30, .015),
         pose(anneau(.13, ((-.04, -.05), (.04, -.05), (.04, .05), (-.04, .05)), "fer", bord=.012), (0, 0, -1.14))]
    pose(h, (-.20, -.1, -.20), (-16, 226, 0), 1.05)
    chaine([(.60, -.02, .66), (.92, -.05, .60), (.96, 0, .24), (.62, -.10, .02), (.54, -.1, -.34), (.92, 0, -.62)], .115, .038, "fer")
    noyau((-.17, -.24, -.16), "faille", .11)
    lueur((-.4, -.9, -.4), "faille", 6)


@mutation("socle", "faille", lambda T, A: [T.fumee((.5, .60), .42), T.onde((.5, .84), .44, 12, ecrase=.26, casse=.3)], lambda T, A: [T.etincelles((.5, .80), 18, .40, vers=-90, ouvert=2.4)])
def _():
    # Le bouclier planté dans son socle
    for r, z, h in ((.92, -.96, .20), (.72, -.76, .18)):
        pose(tour([(0, 0), (r, 0), (r, h), (0, h)], "pierre", 8, None, .035), (0, 0, z), (0, 0, 22.5), (1, .75, 1))
    pose(tour([(.735, 0), (.76, .01), (.76, .06), (.735, .07)], "laiton", 8, None, .01), (0, 0, -.68), (0, 0, 22.5), (1, .75, 1))
    c = [(-.52, .86), (0, .98), (.52, .86), (.56, .20), (.44, -.36), (.26, -.66), (-.26, -.66), (-.44, -.36), (-.56, .20)]
    e = [plaque(c, .20, "pierre", .04, 2), plaque([(x * 1.10, z * 1.08) for x, z in c], .24, "fer", .04, 2, [[(x * .84, z * .86) for x, z in c][::-1]])]
    e += [rivet((x * .97, -.13, z * .97), .045, "laiton") for x, z in c]
    e.append(pose(cristal(.62, .36, charge("faille", VIF)), (0, -.12, -.14)))
    pose(e, (0, 0, .04), (0, 0, 14))
    lueur((0, -.9, .2), "faille", 6)


# --- Sévère ------------------------------------------------------------------------------------------------------------------------------

@mutation("soleil_froid", "feu", lambda T, A: [T.fumee((.5, .5), .46)] + [T.traine(arc((.5, .5), .43, a, a + 62), 40, 9) for a in (0, 90, 180, 270)], lambda T, A: [T.etincelles((.5, .5), 14, .48, depart=.36)])
def _():
    # Un soleil d'obsidienne, le cœur gelé
    for k in range(10):
        c = [(-.15, 0), (.15, .02), (.20, .20), (.10, .50 if k % 2 else .36), (-.10, .64 if k % 2 else .46), (-.02, .30)]
        x, z = cs(.42, 90 - 36 * k)
        pose(plaque(c, .13, fissuree("obsidienne", "feu", 9, 1.7, .035), .04, 1), (x, 0, z), (0, 36 * k, 0))
    anneau(.44, ((-.09, -.16), (.09, -.16), (.10, .10), (-.10, .10)), "obsidienne", bord=.03, use=.01)
    anneau(.35, ((-.03, -.15), (.03, -.15), (.03, .10), (-.03, .10)), "laiton", bord=.01)
    boule(.31, charge("froid", 7), (1, .6, 1), True, 2)
    lueur((0, -.8, 0), "froid", 4)


@mutation("nid", "feu", lambda T, A: [T.flammes((.5, .62), .50, .62, 14)], lambda T, A: [T.etincelles((.5, .40), 26, .42, vers=-90, ouvert=2.2, gros=1.2)])
def _():
    # Un nid d'éclats ; dedans, trois œufs de braise
    for x, y, z, r, f in ((-.40, -.10, .02, .30, 4), (.40, -.05, .0, .29, 4), (0, .10, .20, .33, VIF)):
        pose(boule(r, charge("feu", f) if f == VIF else fissuree("obsidienne", "feu", 9, 2.0, .06), (1, 1, 1.3), f == VIF, 3 if f != VIF else 2), (x, y, z), (0, x * 30, 0))
    for k in range(26):
        a = 360 * k / 26 + S.R.uniform(-8, 8)
        x, y = cs(.70 + .08 * (k % 3), a)
        pose(plaque([(-.36, -.05), (.10, -.09), (.40, .0), (.05, .08)], .11, "obsidienne" if k % 3 else "bois", .025, 1), (x, y * .62, -.44 + .15 * (k % 3)), (S.R.uniform(-14, 14), S.R.uniform(-20, 20), a + 90 + S.R.uniform(-16, 16)))
    tour([(0, -.72), (.40, -.70), (.70, -.46), (.60, -.30), (0, -.34)], "sombre", 24, 40).scale = (1, .62, 1)
    lueur((0, -.7, .3), "feu", 9)


@mutation("sceau_jumeau", "feu", lambda T, A: [T.fumee((.36, .64), .36), T.flammes((.66, .42), .34, .40, 10)], lambda T, A: [T.etincelles((.36, .64), 24, .40, gros=1.2)])
def _():
    # Le Sceau et son jumeau, emboîtés
    for x, y, z, t, f in ((.40, .42, .38, .74, 4), (-.32, -.25, -.30, .92, VIF)):
        p = sceau(.72, "obsidienne", "feu", 8) + [anneau(.50, ((-.03, -.10), (.04, -.10), (.04, .06), (-.03, .06)), "laiton", bord=.01), boule(.30, charge("feu", f), (1, .5, 1), True, 2)]
        pose(p, (x, y, z), (4, 0, -12), t)
        S.bpy.context.view_layer.update()
    lueur((-.3, -1.1, -.3), "feu", 7)


@mutation("sceau_prede", "feu", lambda T, A: [T.fumee((.5, .5), .48)] + [T.traine(arc((.5, .5), .47, a, a + 70, r2=.24), 44, 9) for a in (20, 140, 260)], lambda T, A: [T.etincelles((.5, .5), 14, .30, depart=.20)])
def _():
    # Le Sceau a des crocs : il boit
    sceau(.80, "obsidienne", "feu", 9)
    for k in range(9):
        x, z = cs(.66, 40 * k + 20)
        pose(tube([(0, 0, 0), (.04, -.06, .20), (.12, -.10, .42)], .115, "os", 10, [1.0, .75, .06]), (x, -.08, z), (0, -90 - 40 * k - 20, 0))
    pose(goutte(.20, "seve"), (0, -.10, -.08))
    lueur((0, -.7, 0), "seve", 3)


@mutation("trainee", "feu", lambda T, A: [T.fumee((.45, .60), .44)], lambda T, A: [T.flammes((.27, .92), .22, .38, 9, .25), T.flammes((.66, .62), .16, .28, 8, .25), T.flammes((.44, .38), .10, .20, 7, .2), T.etincelles((.36, .74), 22, .40, vers=-80, ouvert=1.8)])
def _():
    # Un sillon de braise qui serpente et s'éloigne
    pts = [(-.62, -1.0), (-.20, -.76), (.34, -.50), (.46, -.20), (.06, .06), (-.16, .30), (.10, .56), (.34, .78), (.30, 1.0)]
    larg = [1.0, .92, .80, .66, .54, .44, .34, .25, .16]
    o = tube([(x, .1 + .25 * k, z) for k, (x, z) in enumerate(pts)], .22, charge("feu", 6), 10, larg)
    o.scale = (1, .4, 1)
    for k in range(len(pts) - 1):
        (x0, z0), (x1, z1) = pts[k], pts[k + 1]
        d = math.hypot(x1 - x0, z1 - z0)
        nx, nz = -(z1 - z0) / d, (x1 - x0) / d
        t = (larg[k] + larg[k + 1]) / 2
        for j in (0, .5):
            for s in (-1, 1):
                x, z = x0 + (x1 - x0) * (j + .25) + s * nx * .34 * t, z0 + (z1 - z0) * (j + .25) + s * nz * .34 * t
                a = math.degrees(math.atan2(x1 - x0, z1 - z0))
                pose(plaque([(-.16, -.20), (.14, -.24), (.18, .16), (.02, .26), (-.18, .14)], .22, "obsidienne", .04, 1, grave=False), (x, .05 + .25 * (k + j) - .12, z), (-14, a + S.R.uniform(-12, 12), -s * 34), t * 1.05)
    lueur((-.2, -.7, -.5), "feu", 7)


@mutation("pas_de_cendre", "feu", lambda T, A: [T.fumee((.56, .40), .44, teinte="acier"), T.fumee((.46, .66), .40)], lambda T, A: [T.flammes((.36, .86), .20, .30, 8, .2), T.etincelles((.62, .30), 26, .40, vers=-50, ouvert=1.8)])
def _():
    # L'empreinte d'un pas, moulée dans la cendre : la braise est dessous, le bout s'effrite déjà
    sem = [(-.30, -.20), (-.36, .14), (-.40, .52), (-.30, .88), (-.06, 1.04), (.20, .98), (.36, .74), (.38, .40), (.28, .04), (.24, -.20)]
    tal = [(-.28, -.36), (.24, -.36), (.26, -.68), (.14, -.94), (-.04, -1.0), (-.22, -.92), (-.31, -.68)]
    p = []
    for c in (sem, tal):
        c = c[::-1] if c is sem else c
        m = (sum(x for x, _ in c) / len(c), sum(z for _, z in c) / len(c))
        gros = [(m[0] + (x - m[0]) * 1.16, m[1] + (z - m[1]) * 1.12) for x, z in c]
        p += [pose(plaque(gros, .10, charge("feu", 6), .02, 0), (0, .10, 0)), plaque(c, .24, "cendre", .06, 4)]
    for z, l in ((.74, .24), (.50, .30), (.26, .28), (.02, .24), (-.52, .20), (-.74, .17)):  # les crans de la semelle
        for s in (-1, 1):
            p.append(pose(bloc(l * 1.02, .10, .10, "cendre", .025), (s * l * .52 - .01, -.14, z), (0, s * 24, 0)))
    pose(p, (-.10, 0, -.10), (-30, 28, 0), 1.0)
    for k in range(13):
        x = S.R.uniform(.30, 1.0)
        pose(plaque([(-.10, -.07), (.08, -.10), (.11, .05), (-.03, .11)], .08, "cendre", .015, 0), (x, S.R.uniform(-.3, .2), .62 + (x - .5) * .5 + S.R.uniform(-.30, .30)), (S.R.uniform(-40, 40), S.R.uniform(0, 360), 0), 1.35 - x * .7)
    lueur((-.3, -.9, -.7), "feu", 5)


# --- Demain-9 ------------------------------------------------------------------------------------------------------------------------------

@mutation("deuxieme_passage", "faille", lambda T, A: [T.fumee((.55, .5), .44)], lambda T, A: [T.etincelles((.16, .70), 18, .28, vers=170, ouvert=1.8)], remplit=.58, doubles=[(.09, -.12, .90), (.18, -.24, .80)])
def _():
    # Le même coup de pied, une demi-seconde plus tard
    pose(basket(1.75), (0, 0, 0), (0, -18, 16))


@mutation("point_mort", "faille", lambda T, A: [T.fumee((.5, .5), .46)], lambda T, A: [T.etincelles((.47, .53), 22, .30, vers=140, ouvert=2.4), T.eclair((.46, .54), (.12, .80), 9, 3)])
def _():
    # L'horloge clouée : l'aiguille ne bougera plus
    c = [tour([(0, -.02), (.82, -.02), (.82, .08), (0, .08)], "sombre", 40, 35)]
    pose(c, (0, .12, 0), (90, 0, 0))
    c += cadran(.86, "fer", "faille", 12, (0, 90), 5)
    pose(c, (-.06, 0, -.08), (0, 0, -14))
    p = [lame(1.10, .30, .16, "acier", 0, .9)] + poignee(.40, .50, "laiton", .07)
    pose(p, (.62, -.85, .66), (18, 226, 0), 1.0)
    noyau((-.08, -.24, -.06), "faille", .13)


@mutation("couloir", "faille", lambda T, A: [T.fumee((.5, .5), .40)], lambda T, A: [T.traine([(.52, .48), (.40, .62), (.16, .94)], 90, 18), T.etincelles((.5, .5), 14, .40, depart=.10)], focale=30, remplit=.92)
def _():
    # Des portes en enfilade ; au bout, la lumière
    for k in range(5):
        c = [(-.86, -.74), (-.74, -.86), (.74, -.86), (.86, -.74), (.86, .74), (.74, .86), (-.74, .86), (-.86, .74)]
        q = [plaque(c, .22, "fer" if k % 2 == 0 else "sombre", .035, 2, [[(x * .74, z * .74) for x, z in c][::-1]])]
        if k < 3:
            q += [pose(bloc(.22, .28, .22, "laiton", .04), (sx * .74, 0, sz * .74), (0, 45, 0)) for sx in (-1, 1) for sz in (-1, 1)]
        pose(q, (0, .85 * k, 0), (0, 3 * k, 0), 1 - .03 * k)
    pose(boule(.62, charge("faille", VIF), (1, .2, 1), True, 2), (0, 4.4, 0))
    lueur((0, 3.2, 0), "faille", 30)
    lueur((0, 1.2, 0), "faille", 10)


@mutation("paradoxe", "faille", lambda T, A: [T.fumee((.5, .5), .46)], lambda T, A: [T.etincelles((.5, .5), 34, .46, gros=1.4), T.eclair((.5, .5), (.90, .20), 9, 4), T.eclair((.5, .5), (.10, .80), 9, 4)])
def _():
    # Le sablier éclate par le milieu
    def moitie(sable):
        p = [tour([(0, .72), (.46, .72), (.52, .76), (.52, .86), (.46, .92), (0, .92)], "fer", 8, None, .025), tour([(.50, .78), (.55, .79), (.55, .83), (.50, .84)], "laiton", 8, None, .008),
             tour([(0, .14), (.06, .15), (.20, .36), (.34, .56), (.35, .72), (0, .72)] if sable else [(.10, .22), (.22, .38), (.34, .56), (.35, .72), (0, .72)], charge("faille", 4) if sable else "verre", 24, 50)]
        for k in range(4):
            x, y = cs(.44, 45 + 90 * k)
            p.append(tube([(x, y, .74), (x * .98, y * .98, .40), (x * .9, y * .9, .16 + .10 * (k % 2))], .055, "laiton", 8, [1, 1, .6]))
        return p
    pose(moitie(True), (-.16, 0, .16), (10, -34, 0), 1.0)
    pose(moitie(False), (.16, 0, -.16), (-10, 146 + 22, 0), 1.0)
    for k in range(9):
        a = 40 * k + S.R.uniform(-12, 12)
        x, z = cs(S.R.uniform(.34, .62), a)
        pose(plaque([(-.07, -.05), (.07, -.05), (.0, .24)], .04, "verre", .01, 0), (x, -.45, z), (S.R.uniform(-30, 30), 90 - a, 0))
    noyau((0, -.12, 0), "faille", .19)
    lueur((0, -.7, 0), "faille", 8)


@mutation("avance_rapide", "faille", lambda T, A: [T.traine([(.0, y), (.20, y), (.44, y)], 70, 14) for y in (.26, .50, .74)], lambda T, A: [T.etincelles((.92, .5), 16, .24, vers=0, ouvert=1.8)])
def _():
    # Deux chevrons forgés, l'un poussant l'autre
    c = [(-.46, .84), (.02, .84), (.58, 0), (.02, -.84), (-.46, -.84), (.06, 0)]
    for x, y, m, f in ((-.46, .12, "sombre", 4), (.36, -.12, "fer", VIF)):
        v = [plaque(c, .30, m, .06, 2), plaque([(-.24, .72), (-.08, .72), (.40, 0), (-.08, -.72), (-.24, -.72), (.22, 0)], .33, charge("faille", f), .006, 0)]
        v += [rivet((u, -.16, w), .05, "laiton") for u, w in ((-.32, .74), (-.32, -.74))]
        pose(v, (x, y, 0), (0, 0, -24))
    lueur((.4, -.9, 0), "faille", 6)


@mutation("temps_mort", "faille", lambda T, A: [T.fumee((.5, .5), .46)], lambda T, A: [T.etincelles((.5, .82), 18, .40, vers=-90, ouvert=2.8, teinte="froid")])
def _():
    # Deux barres dressées : pause. Le givre prend à leur pied
    c = [(-.22, -.92), (.22, -.92), (.27, -.84), (.27, .84), (.22, .92), (-.22, .92), (-.27, .84), (-.27, -.84)]
    for s in (-1, 1):
        b = [plaque(c, .40, "fer", .06, 3), plaque([(-.07, -.62), (.07, -.62), (.07, .62), (-.07, .62)], .43, charge("faille", VIF if s > 0 else 5), .01, 0)]
        b += [pose(bloc(.62, .48, .15, "sombre", .03), (0, 0, z)) for z in (-.80, .80)] + [rivet((x, -.25, z), .045, "laiton") for x in (-.18, .18) for z in (-.80, .80)]
        pose(b, (s * .44, .05 * s, .04), (0, 0, 16))
    for x, y, a, l, w in ((-.86, -.2, -38, .62, .24), (-.60, -.42, -12, .50, .22), (-.14, -.40, 8, .66, .26), (.16, -.42, -10, .42, .20), (.66, -.40, 16, .56, .24), (.94, -.1, 40, .60, .22)):
        pose(cristal(l, w, "givre", 6, .25), (x, y, -1.0), (0, a, S.R.uniform(0, 60)))
    lueur((.2, -.9, .1), "faille", 6)
