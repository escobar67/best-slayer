"""Une recette par image : l'objet (Blender) et ce que l'énergie lui fait (peinture).

Règle : un seul objet, pris au moment exact où son effet se produit ; une seule énergie, à la couleur réservée du jeu.
Deux raretés d'une même carte montrent le même objet, plus chargé ou plus nombreux : le nombre peint est celui de l'effet.
`arriere` se peint derrière l'objet, `avant` devant. Points de l'image : fractions 0..1, x vers la droite, y vers le bas ;
A["nom"] donne les points posés par ancre().
"""
import math

RECETTES = {}
try:
    import studio as S
    from studio import (ancre, anneau, bloc, boule, chaine, charge, copie, cristal, fissuree, lame, lueur, modele, plaque, poignee, pose, rivet, rivets, roue,
                        runes, teindre, tour, tube)
except ImportError:  # peindre sans Blender
    S = None


def carte(nom, teinte, arriere=None, avant=None, **reglages):
    def garde(f):
        RECETTES[nom] = {"objet": f, "teinte": teinte, "arriere": arriere, "avant": avant, **reglages}
        return f
    return garde


def cs(r, deg):
    return r * math.cos(math.radians(deg)), r * math.sin(math.radians(deg))


def arc(c, r, de, a, n=9, ecrase=1.0, r2=None):
    """Chemin en arc dans l'image, degrés dans le sens des aiguilles depuis la droite."""
    r2 = r if r2 is None else r2
    return [(c[0] + (r + (r2 - r) * k / (n - 1)) * math.cos(math.radians(de + (a - de) * k / (n - 1))),
             c[1] + (r + (r2 - r) * k / (n - 1)) * math.sin(math.radians(de + (a - de) * k / (n - 1))) * ecrase) for k in range(n)]


# --- Objets réemployés -------------------------------------------------------------------------------------------------

def epee(taille=2.0):
    """La vraie épée du Fantassin, pointe en haut."""
    return modele("assets/models/weapons/wpn_epee_fantassin.glb", None, taille, 1.7)


def croix(taille=1.8):
    """La vraie Lame boomerang : quatre crocs en croix."""
    return modele("assets/models/characters/chr_fantassin_lames.glb", None, taille, 1.9)


def rempart(taille=1.7, cote="RempartR"):
    return modele("unreal/tools/props/wpn_remparts_breche.glb", [cote], taille, 0.85)


def eclat(taille=1.6):
    """Le vrai croissant de Sévère, couché dans l'image."""
    return pose(modele("unreal/tools/props/wpn_severe_eclats.glb", ["Fragment"], taille, 1.5)[:1], tourne=(0, 0, 90))


def basket(taille=1.7):
    """La vraie basket de Demain-9, coupée à la cheville, de profil, pointe à gauche."""
    import bmesh
    from mathutils import Matrix, Vector
    o = modele("assets/models/characters/chr_demain_9_tripo.glb", None, 2)[0]
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.transform(o.matrix_world)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.x < 0.02 or v.co.z > -0.855], context="VERTS")
    lo = [min(v.co[i] for v in bm.verts) for i in range(3)]
    hi = [max(v.co[i] for v in bm.verts) for i in range(3)]
    bm.transform(Matrix.Rotation(math.radians(-90), 4, "Z") @ Matrix.Scale(taille / (hi[1] - lo[1]), 4) @ Matrix.Translation(-(Vector(lo) + Vector(hi)) / 2))
    o.data = o.data.copy()
    bm.to_mesh(o.data)
    bm.free()
    o.matrix_world = Matrix.Identity(4)
    trou = boule(0.20 * taille, "sombre", (1, 0.62, 0.30))
    trou.location = (0.25 * taille, 0, 0.17 * taille)
    S.bpy.context.view_layer.update()
    return [o, trou]


def botte(mat="fer"):
    """Soleret et jambière à lames, pointe à gauche, talon à l'origine."""
    p = [plaque([(-.16, .16), (.22, .12), (.30, .86), (-.30, .90)], .34, mat, .05, 2)]
    for k in range(4):
        x = -.05 - .20 * k
        h = .30 - .055 * k
        p.append(pose(plaque([(-.17, -.02), (.17, -.02), (.16, h * .82), (.02, h), (-.17, h * .72)], .36 - .03 * k, mat, .035, 1), (x, 0, -.02), (0, -4 * k, 0)))
    p.append(plaque([(-.95, -.10), (.27, -.10), (.27, .02), (-.80, .02)], .30, "sombre", .03, 0))
    p.append(plaque([(.08, -.02), (.30, .0), (.30, .28), (.06, .24)], .38, mat, .04, 1))
    for z in (.32, .62):
        p.append(plaque([(-.27, z), (.28, z - .03), (.29, z + .07), (-.28, z + .10)], .40, "sombre", .02, 0))
        p.append(rivet((.02, -.21, z + .035), .035))
    return p


def pointe(long=0.5, large=0.16, mat="fer"):
    return tour([(large / 2, 0), (large / 2 * 0.72, long * .35), (large / 2 * .36, long * .72), (0, long)], mat, 7, None, .008)


def couronne(rayon=.72, haut=.62, pointes=7, mat="obsidienne", dedans="feu"):
    p = [tour([(rayon * .96, 0), (rayon, .02), (rayon, .20), (rayon * .97, .22), (rayon * .86, .20), (rayon * .84, 0), (rayon * .96, 0)], mat, 40, 30, .012)]
    for k in range(pointes):
        a = 360 * k / pointes + 90 / pointes
        x, y = cs(rayon * .92, a)
        h = haut * (1.0 if k % 2 == 0 else .74)
        c = plaque([(-.17, 0), (.17, 0), (.12, h * .4), (.02, h), (-.12, h * .38)], .10, mat, .02, 1)
        p.append(pose(c, (x, y, .16), (-8, 0, a + 90)))
    for k in range(pointes):
        x, y = cs(rayon * 1.0, 360 * k / pointes + 270 / pointes)
        b = boule(.055, charge(dedans, 6), facettes=True, sub=1)
        b.location = (x, y, .11)
        p.append(b)
    S.bpy.context.view_layer.update()
    return p


def cadran(r=.80, mat="sombre", trait="faille", heures=12, aiguilles=(20, 250)):
    """Horloge de Demain-9 : un cadran forgé, ses marques et ses aiguilles éclairées."""
    p = [anneau(r, ((-.09, -.07), (-.02, -.12), (.07, -.10), (.09, .07), (-.09, .07)), mat, use=.006)]
    for k in range(heures):
        x, z = cs(r * .74, 360 * k / heures)
        g = k % 3 == 0
        p.append(pose(bloc(.19 if g else .10, .05, .055 if g else .032, charge(trait, 4), .008), (x, 0, z), (0, -360 * k / heures, 0)))
    for a, l, w in zip(aiguilles, (.60, .42), (.085, .11)):
        n = plaque([(-w * .5, -.12), (w * .5, -.12), (w * .62, l * .55), (0, l), (-w * .62, l * .55)], .05, "acier", .014, 0)
        p.append(pose(n, (0, -.08, 0), (0, a, 0)))
    p.append(rivet((0, -.10, 0), .075, "laiton"))
    return p


def sablier(bas="faille", haut_plein=.35, mat="fer"):
    p = []
    for z in (-.86, .74):
        p.append(tour([(.0, z), (.50, z), (.54, z + .03), (.52, z + .10), (.40, z + .13), (0, z + .13)] if z < 0 else [(0, z), (.40, z), (.52, z + .03), (.54, z + .10), (.50, z + .13), (0, z + .13)], mat, 8, None, .02))
    for k in range(4):
        x, y = cs(.42, 45 + 90 * k)
        p.append(tube([(x, y, -.74), (x * .86, y * .86, 0), (x, y, .76)], .045, mat, 8))
    # Le verre se devine à ses deux arêtes éclairées : une paroi transparente donnerait un rendu piqué
    for x in (-1, 1):
        p.append(tube([(x * r, -.02, z) for r, z in ((.29, -.71), (.325, -.45), (.17, -.14), (.055, 0), (.17, .14), (.325, .45), (.29, .73))], .016, "acier", 8))
    p.append(tour([(0, -.70), (.27, -.69), (.29, -.50), (.18, -.30), (0, -.18)], charge(bas, 5), 24, 50))
    h = .06 + .5 * haut_plein
    p.append(tour([(0, .05), (.05, .06), (.05 + .24 * min(h / .4, 1), h), (0, h + .02)], charge(bas, 5), 24, 50))
    return p


def goutte(r=.16, mat="seve"):
    return tour([(0, -r), (r * .62, -r * .80), (r * .96, -r * .28), (r * .92, r * .22), (r * .55, r * .95), (r * .18, r * 1.75), (0, r * 2.2)], charge(mat, 5) if mat in S.TEINTES else mat, 26, 60)


def sceau(r=.78, mat="obsidienne", teinte="feu", crans=8):
    """Sceau de braise de Sévère : éclats d'obsidienne serrés en anneau autour d'un foyer."""
    p = []
    for k in range(crans):
        a = 360 * k / crans
        x, z = cs(r, a)
        c = [(-.20, -.13), (.22, -.17), (.27, .06), (.05, .20), (-.24, .12)]
        p.append(pose(plaque(c, .20, fissuree(mat, teinte, 7, 2.6, .05), .03, 1), (x, 0, z), (0, 90 - a, S.R.uniform(-9, 9))))
    return p


def marteau():
    t = [bloc(.95, .46, .46, fissuree("fer", "melee", 7, 1.7, .035), .07), plaque([(-.17, -.29), (.17, -.29), (.17, .29), (-.17, .29)], .54, "sombre", .03, 0)]
    for s in (-1, 1):
        t.append(pose(bloc(.13, .54, .54, "acier", .05), (s * .47, 0, 0)))
        t.append(rivet((s * .10, -.28, .0), .045))
    t.append(tube([(0, 0, .30), (0, 0, -.6), (0, 0, -1.25)], .065, "bois", 12))
    t.append(tour([(.0, -1.34), (.09, -1.33), (.10, -1.20), (.085, -1.14), (0, -1.14)], "fer", 14))
    return t


def soufflet(ouvert=26):
    """Soufflet de forge : deux planches, cuir plissé, tuyère."""
    p = []
    for s in (1, -1):
        c = [(-.95, .0), (-.72, .10), (-.30, .34), (.18, .42), (.48, .30), (.56, .0), (.48, -.30), (.18, -.42), (-.30, -.34), (-.72, -.10)]
        pl = plaque(c, .07, "bois", .02, 1)
        p.append(pose([pl, pose(rivet((.05, -.045, 0), .05, "laiton"), (0, 0, 0))], (0, 0, 0), (0, 0, 0)))
    haut, bas = p
    pose(haut, (0, 0, 0), (90, 0, 0))
    pose(bas, (0, 0, 0), (90, 0, 0))
    pose(haut, (.0, 0, .0), (0, -ouvert / 2, 0))
    pose(bas, (.0, 0, .0), (0, ouvert / 2, 0))
    out = haut + bas
    for k in range(5):
        a = -ouvert / 2 + ouvert * (k + .5) / 5
        c = [(-.70, .08), (-.30, .29), (.18, .37), (.44, .26), (.51, .0), (.44, -.26), (.18, -.37), (-.30, -.29), (-.70, -.08)]
        out.append(pose(pose(plaque(c, .055, "cuir", .02, 0), tourne=(90, 0, 0)), tourne=(0, a, 0)))
    out.append(pose(tour([(.11, 0), (.10, .30), (.065, .55), (.075, .58), (.03, .58)], "fer", 16, 30), (-.72, 0, 0), (0, -90, 0)))
    out.append(pose(tube([(0, 0, 0), (.42, 0, 0)], .04, "bois"), (.52, 0, .12), (0, -ouvert / 2, 0)))
    out.append(pose(tube([(0, 0, 0), (.42, 0, 0)], .04, "bois"), (.52, 0, -.12), (0, ouvert / 2, 0)))
    return out


def buche(l=1.2, r=.16):
    return [tour([(0, -l / 2), (r * .9, -l / 2), (r, -l / 2 + .04), (r * .96, 0), (r, l / 2 - .04), (r * .9, l / 2), (0, l / 2)], "bois", 9, None, .02)]


# --- Puissance : rouge, le corps à corps ------------------------------------------------------------------------------------

@carte("puissance_rare", "melee",
       lambda T, A: [T.traine(arc((.62, .74), .56, 196, 268, r2=.60), 130, 26)],
       lambda T, A: [T.etincelles(A["choc"][0], 24, .36), T.eclair(A["choc"][0], (.93, .30), 7, 3), T.eclair(A["choc"][0], (.62, .06), 7, 3)])
def _():
    m = marteau()
    pose(m, tourne=(6, 38, -26))
    ancre("choc", (.60, -.2, -.02), m[0])


@carte("oeil_chasseur", "melee", lambda T, A: [T.fumee((.5, .5), .40, .8)],
       lambda T, A: [T.traine([(.5, .5), (.75, .5), (.99, .5)], 16, 7, inverse=True), T.traine([(.5, .5), (.25, .5), (.01, .5)], 16, 7, inverse=True), T.etincelles((.5, .5), 14, .44, depart=.30)])
def _():
    # Un œil de fer aux paupières blindées : elles se ferment sur la proie
    anneau(.86, ((-.10, -.08), (0, -.15), (.10, -.08), (.10, .10), (-.10, .10)), "fer", use=.01)
    for k in range(4):
        x, z = cs(1.0, 45 + 90 * k)
        pose(plaque([(-.12, -.08), (.12, -.08), (.07, .16), (-.07, .16)], .22, "fer", .025, 1), (x, 0, z), (0, 45 - 90 * k, 0))
    for s in (1, -1):
        bord = [(-.80, .0), (-.45, s * .30), (0, s * .40), (.45, s * .30), (.80, .0)]
        for j, (recul, m) in enumerate(((0, "fer"), (.15, "sombre"), (.29, "fer"))):
            haut = [cs(.80, (180 - 20 * k) * s) for k in range(1, 9)][::-1]
            pl = plaque([(x * (1 - recul * .1), z + s * recul) for x, z in bord if abs(x) < .8 - recul * .7] + [q for q in haut if abs(q[1]) > .30 + recul], .10, m, .03, 2)
            pose(pl, (0, .06 - .07 * (2 - j), 0), (-s * 10, 0, 0))
        for x in (-.42, 0, .42):
            rivet((x, -.20, s * (.50 - .12 * abs(x))), .045)
    boule(.40, charge("melee", 5), (1, .5, 1)).location = (0, .14, 0)
    for r, y in ((.29, -.07), (.17, -.11)):
        anneau(r, ((-.016, -.02), (.016, -.02), (.016, .02), (-.016, .02)), "sombre", bord=.004).location = (0, y, 0)
    plaque([(0, .36), (.075, .10), (.075, -.10), (0, -.36), (-.075, -.10), (-.075, .10)], .05, "sombre", .01, 0).location = (0, -.13, 0)
    lueur((0, -.5, 0), "melee", 4)


@carte("finisher_explosif", "feu", lambda T, A: [T.fumee(A["trois"][0], .42), T.flammes((A["trois"][0][0], A["trois"][0][1] + .13), .34, .46, 13)],
       lambda T, A: [T.etincelles(A["trois"][0], 34, .42, gros=1.25), T.onde(A["trois"][0], .24, 12, casse=.55)])
def _():
    # Trois coins de fer : deux enfoncés, le troisième éclate
    for k, (x, z, h) in enumerate(((-.78, -.30, .62), (-.26, -.24, .78))):
        pose([tour([(0, -.45), (.055, -.32), (.11, h * .5), (.12, h), (0, h)], "fer", 6, None, .015), pose(tour([(.17, 0), (.20, .03), (.18, .11), (0, .13)], "acier", 8, None, .02), (0, 0, h))], (x, 0, z), (4, -6 + 4 * k, 0))
    for k in range(7):
        a = 180 + 200 * (k / 6 - .5) + 90
        x, z = cs(S.R.uniform(.26, .46), a)
        pose(plaque([(-.09, -.13), (.08, -.16), (.12, .05), (.0, .18), (-.10, .08)], .13, fissuree("fer", "feu", 9, 3.4, .08), .02, 1), (.48 + x, S.R.uniform(-.2, .1), .30 + z), (S.R.uniform(-30, 30), S.R.uniform(0, 360), S.R.uniform(-40, 40)))
    boule(.20, charge("feu", 9), facettes=True, sub=2).location = (.48, 0, .30)
    pose(plaque([(-1.1, -.10), (1.0, -.12), (.92, .06), (.5, .10), (.1, .05), (-.5, .09), (-1.0, .05)], .5, "bois", .03, 3), (0, .05, -.62))
    ancre("trois", (.48, -.1, .30))
    lueur((.48, -.5, .3), "feu", 8)


@carte("coeur_reacteur_maudit", "feu", lambda T, A: [T.fumee((.5, .5), .46)],
       lambda T, A: [T.eclair((.5, .47), (.16, .10), 9, 4), T.eclair((.5, .5), (.88, .14), 9, 4), T.etincelles((.5, .5), 22, .47, depart=.30)])
def _():
    # Une cuve blindée dont le cœur pousse les plaques : dedans, un visage de fissures ; autour, la chaîne qui la maudit
    boule(.52, fissuree("obsidienne", "feu", 9, 1.6, .11), facettes=True, sub=3)
    for k in range(5):
        a = 360 * k / 5 + 18
        x, z = cs(.70, a)
        pose([plaque([(-.36, -.10), (.36, -.10), (.28, .20), (0, .28), (-.28, .20)], .30, "fer", .035, 2), rivet((-.22, -.16, .03), .04), rivet((.22, -.16, .03), .04)], (x, 0, z), (0, 90 - a, S.R.uniform(-6, 6)))
    chaine([(-1.0, -.42, .52), (-.4, -.60, .12), (.35, -.58, -.20), (1.0, -.40, -.66)], .10, .032, "rouille")
    lueur((0, -.75, 0), "feu", 6)


@carte("puissance_super_rare", "melee", lambda T, A: [T.traine([(.02, .30), (.25, .33), (.50, .40), (.74, .52)], 150, 26), T.traine([(.04, .66), (.30, .62), (.60, .66)], 80, 12)],
       lambda T, A: [T.etincelles(A["fil"][0], 20, .34, vers=20, ouvert=1.6)])
def _():
    # La hache du bourreau en pleine glissade
    m = [plaque([(-.10, .20), (-.10, -.20), (.18, -.24), (.40, -.62), (.66, -.40), (.76, .05), (.66, .46), (.36, .74), (.20, .24)], .13, "fer", .06, 3), plaque([(.44, -.52), (.62, -.36), (.72, .05), (.62, .42), (.42, .64), (.74, .40), (.84, .05), (.74, -.42)], .05, "acier", .015, 2),
         tube([(0, 0, -1.2), (.04, 0, -.4), (0, 0, .52)], .06, "bois", 12), bloc(.30, .26, .50, "sombre", .04), rivet((0, -.14, .13)), rivet((0, -.14, -.13)), pose(pointe(.30, .14), (0, 0, .50))]
    pose(m, tourne=(10, 28, 18))
    ancre("fil", (.80, 0, .05), m[1])


@carte("puissance_epique", "melee", lambda T, A: [T.traine([(.40, .40), (.22, .30), (.05, .10)], 60, 12), T.traine([(.60, .38), (.80, .26), (.96, .12)], 60, 12)],
       lambda T, A: [T.etincelles((.5, .44), 26, .40, gros=1.1), T.eclair((.5, .5), (.44, .20), 7, 2)])
def _():
    # Le billot : la lame s'y brise, deux éclats partent vers les voisins
    tour([(0, -1.0), (.62, -1.0), (.66, -.92), (.58, -.45), (.62, -.06), (.56, .0), (0, .02)], "bois", 14, None, .03)
    for z in (-.80, -.22):
        tour([(.60, z), (.66, z + .01), (.66, z + .10), (.60, z + .11)], "fer", 28, 30, .01)
    m = plaque([(-.40, -.10), (.36, -.12), (.42, .20), (.25, .34), (.12, .22), (-.02, .44), (-.18, .26), (-.36, .36)], .10, fissuree("acier", "melee", 7, 2.4, .05), .03, 1)
    pose(m, (0, -.05, .14), (0, 10, -14))
    pose(plaque([(-.20, -.12), (.18, -.16), (.26, .06), (.0, .26)], .10, fissuree("acier", "melee", 7, 2.4, .05), .025, 1), (-.74, -.1, .84), (10, -42, 20))
    pose(plaque([(-.18, -.16), (.22, -.10), (.12, .22), (-.10, .16)], .10, fissuree("acier", "melee", 7, 2.4, .05), .025, 1), (.76, -.1, .78), (-14, 38, -18))


@carte("puissance_legendaire", "melee", lambda T, A: [T.fumee((.55, .42), .50), T.traine(arc((.42, .80), .62, 215, 330, r2=.66), 120, 26)],
       lambda T, A: [T.etincelles((.62, .34), 40, .44, gros=1.3), T.eclair((.56, .44), (.93, .52), 9, 4), T.eclair((.60, .30), (.40, .03), 9, 4)])
def _():
    # Le couperet du Carnage : dos à crocs, fil rougi, garde en mâchoire
    fendu = fissuree("fer", "melee", 9, 1.5, .045)
    l = [plaque([(-.20, 0), (.24, 0), (.34, .42), (.42, .95), (.40, 1.42), (.02, 1.80), (-.16, 1.52), (-.36, 1.46), (-.20, 1.22), (-.40, 1.10), (-.22, .88), (-.42, .74), (-.22, .54), (-.38, .38)], .15, fendu, .05, 3),
         plaque([(.24, .06), (.34, .42), (.42, .95), (.40, 1.42), (.10, 1.74), (.48, 1.44), (.51, .95), (.43, .40), (.32, .04)], .05, "acier", .015, 3)]
    l += pose(poignee(.52, .30, "fer", .055), (0, 0, 0))
    for s in (-1, 1):
        l.append(tube([(0, 0, 0), (s * .26, -.04, .02), (s * .42, -.04, .20)], .075, "fer", 8, [1.2, 1, .15]))
    pose(l, (-.45, 0, -.72), (6, 30, -14))
    lueur((.4, -.7, .4), "melee", 3)


# --- Vitalité : la sève ------------------------------------------------------------------------------------------------------

@carte("vitalite_rare", "seve", lambda T, A: [T.fumee((.5, .55), .40)], lambda T, A: [T.etincelles((.5, .30), 14, .34, vers=-90, ouvert=1.4), T.onde((.5, .60), .44, 9, ecrase=.32, casse=.6)])
def _():
    # Deux outres de verre sanglées : la seconde réserve
    for x, y, h, t in ((-.36, .12, 1.0, .92), (.34, -.12, .86, 1.0)):
        g = [tour([(0, -.72), (.30, -.70), (.40, -.40), (.38, .0), (.20, .34), (.13, .44), (.13, .62)], charge("seve", 4.2), 26, 50), tour([(.12, .50), (.20, .52), (.20, .62), (.14, .66), (.13, .78), (0, .80)], "laiton", 18, 30, .012)]
        for z, r in ((-.52, .39), (-.02, .405)):
            g.append(tour([(r - .02, z), (r + .035, z + .01), (r + .035, z + .10), (r - .02, z + .11)], "fer", 30, 30, .01))
        for k in range(5):
            u, v = cs(.41, -90 + 36 * (k - 2))
            g.append(tube([(u * .72, v * .72, -.70), (u, v, -.40), (u * 1.0, v * 1.0, .0), (u * .62, v * .62, .33)], .03, "fer", 6))
        pose(g, (x, y, h - .95), (0, 9 if x > 0 else -9, 0), t)
    lueur((0, -.8, -.2), "seve", 4)


@carte("vampirisme_rouille", "melee", lambda T, A: [T.fumee((.5, .55), .36)], lambda T, A: [T.etincelles((.5, .62), 12, .30, vers=90, ouvert=1.8), T.traine([(.20, .92), (.34, .78), (.46, .66)], 34, 8), T.traine([(.80, .92), (.66, .78), (.54, .66)], 34, 8)])
def _():
    # Un piège à mâchoires rouillé qui boit
    for s in (0, 180):
        a = anneau(.78, ((-.05, -.07), (.06, -.07), (.06, .07), (-.05, .07)), "rouille", 8, 172, .02, .012)
        pose(a, (0, 0, .06 if s == 0 else -.06), (-16 if s == 0 else 16, s, 0))
        for k in range(6):
            t = 22 + 27 * k
            x, z = cs(.72, t)
            c = pointe(.40 if k in (1, 4) else .27, .15, "rouille")
            pose(c, (x, 0, z), (0, -90 - t, 0))
            pose(c, (0, 0, .06 if s == 0 else -.06), (-16 if s == 0 else 16, s, 0))
    for s in (-1, 1):
        pose([bloc(.24, .30, .34, "fer"), rivet((0, -.16, 0), .07)], (s * .84, 0, 0))
    goutte(.17, "melee").location = (0, -.1, -.08)
    lueur((0, -.6, 0), "melee", 3)


@carte("vitalite_super_rare", "seve", lambda T, A: [T.fumee((.42, .62), .34)], lambda T, A: [T.traine([(A["bec"][0][0], A["bec"][0][1]), (A["bec"][0][0] - .01, .72), (A["bec"][0][0] - .005, .93)], 26, 9), T.etincelles((A["bec"][0][0], .90), 14, .20, vers=-90, ouvert=2.2)])
def _():
    # On perce le tronc : le bec de fer laisse couler la sève
    b = tour([(0, -.98), (.50, -1.0), (.53, -.6), (.49, .1), (.54, .62), (.50, .98), (.42, 1.0), (.40, .90), (0, .88)], "bois", 16, None, .03)
    b.location = (.32, .25, 0)
    for z, l in ((.35, .34), (-.42, .26)):
        pose(plaque([(-l, 0), (-.05, .055), (l, .01), (.05, -.05)], .06, charge("seve", 5), .01, 0), (.30, -.27, z), (0, 22, 0))
    e = lame(1.05, .22, .07, "acier")
    pose([e] + poignee(.40, .44, "fer"), (.98, -.55, .92), (24, 226, 0))
    bec = [pose(tour([(.10, 0), (.085, .50), (.11, .52), (.11, .60), (.05, .60)], "fer", 14, 30), (-.02, -.20, .10), (0, -112, 0)), pose(tour([(.13, 0), (.15, .03), (.13, .10), (.09, .11)], "laiton", 14, 30), (-.0, -.22, .10), (0, -112, 0))]
    ancre("bec", (-.60, -.25, -.16))
    goutte(.13).location = (-.60, -.25, -.40)
    lueur((-.5, -.7, -.3), "seve", 4)


@carte("vitalite_epique", "seve", lambda T, A: [T.onde((.5, .5), .43, 13, casse=.35), T.fumee((.5, .52), .36)], lambda T, A: [T.etincelles((.5, .5), 18, .46, depart=.36)])
def _():
    # Le collier de la meute : cinq crocs, une goutte
    anneau(.62, ((-.07, -.13), (.05, -.13), (.07, 0), (.05, .13), (-.07, .13)), "cuir", bord=.02, use=.01)
    for k in range(5):
        a = -90 + 72 * k
        x, z = cs(.62, a)
        pose([tour([(.13, 0), (.15, .05), (.12, .12), (0, .13)], "fer", 10, 30, .01), tube([(0, 0, .08), (.03, 0, .26), (.10, 0, .44), (.20, 0, .56)], .10, "os", 10, [1.0, .85, .5, .05])], (x, -.05, z), (0, 90 - a, 0))
        for d in (-14, 14, 36):
            u, v = cs(.62, a + d)
            if d == 36:
                rivet((u, -.14, v), .045, "laiton")
    goutte(.24).location = (0, -.05, -.10)
    lueur((0, -.6, 0), "seve", 5)


@carte("vitalite_legendaire", "seve", lambda T, A: [T.fumee((.5, .5), .52), T.onde((.5, .52), .46, 12, casse=.4)], lambda T, A: [T.eclair((.46, .5), (.14, .74), 8, 3), T.eclair((.54, .5), (.88, .70), 8, 3), T.etincelles((.5, .5), 22, .47, depart=.32)])
def _():
    # Cœur de titan : un vrai cœur, en plaques boulonnées, artères de fonte
    f = fissuree("fer", "seve", 12, 1.5, .075)
    c = S.boule(.62, f, (1.0, .72, 1.12))
    for v in c.data.vertices:
        z = v.co.z / .70
        v.co.x = v.co.x * (1.02 if z > 0 else 1 - .55 * z * z) + (-.12 * z * z if z < 0 else 0)
    b = boule(.42, f, (1, .8, .9))
    b.location = (.36, -.10, .28)
    for (x, z, r, l, a) in ((-.18, .60, .17, .46, -14), (.16, .66, .20, .42, 8), (.50, .52, .13, .40, 34)):
        pose([tour([(r, 0), (r * .92, l * .7), (r * 1.25, l * .72), (r * 1.25, l * .95), (r * .8, l * .96), (r * .74, l * .6)], "fer", 18, 30, .015)], (x, 0, z - .05), (0, a, 0))
    for pts in ([(-.62, -.25, .22), (-.2, -.50, .10), (.25, -.52, -.12), (.52, -.30, -.25)], [(-.05, -.42, .52), (.02, -.52, .1), (-.02, -.46, -.38), (-.10, -.18, -.72)]):
        tube(pts, .055, "sombre", 6)
        for p in pts[:-1]:
            rivet((p[0], p[1] - .05, p[2]), .05, "laiton")
    lueur((0, -.9, 0), "seve", 5)


# --- Cadence : l'acier en mouvement ---------------------------------------------------------------------------------------------

@carte("frenesie", "ivoire", lambda T, A: [T.traine(arc((.5, .5), .43, 150, 330), 60, 16), T.traine(arc((.5, .5), .43, -30, 150), 60, 16)],
       lambda T, A: [T.etincelles(A["bout"][0], 20, .28)])
def _():
    # Un ressort bandé à fond contre son butoir, prêt à claquer
    n = 7
    pts = [(.34 * math.cos(t), .34 * math.sin(t), -.62 + 1.05 * t / (2 * math.pi * n)) for t in (2 * math.pi * n * k / 150 for k in range(151))]
    m = [tube(pts, .055, "acier", 8, lisse=False), tour([(0, -.86), (.46, -.86), (.50, -.82), (.50, -.70), (.44, -.66), (0, -.66)], "fer", 8, None, .03), tour([(0, .44), (.44, .44), (.50, .48), (.50, .60), (.30, .68), (.16, .92), (0, .96)], "fer", 8, None, .03), tube([(0, 0, -1.02), (0, 0, .5)], .11, "sombre", 10)]
    pose(m, tourne=(-10, 40, 0))
    ancre("bout", (0, 0, .96), m[2])


@carte("gant_surcharge", "foudre", lambda T, A: [T.fumee((.52, .34), .36)],
       lambda T, A: [T.eclair(A["doigt"][k], A["doigt"][k + 1], 8, 2, .24) for k in range(4)] + [T.eclair(A["doigt"][2], (.96, .05), 9, 4), T.eclair(A["doigt"][0], (.04, .22), 8, 3)])
def _():
    # Main de fer ouverte, la foudre saute d'un doigt à l'autre
    p = [plaque([(-.34, -.30), (.30, -.32), (.40, .10), (.34, .34), (-.30, .36), (-.40, .05)], .24, "fer", .05, 2), plaque([(-.22, -.18), (.18, -.18), (.22, .16), (-.20, .18)], .32, fissuree("sombre", "foudre", 9, 3, .07), .03, 0)]
    for k, (x, a, l) in enumerate(((-.27, -17, .21), (-.08, -5, .25), (.12, 6, .24), (.30, 18, .19))):
        q = []
        for j in range(3):
            w = .155 - .016 * j
            q.append(pose(plaque([(-w / 2, 0), (w / 2, 0), (w * .46, l * .92), (0, l * (1.12 if j < 2 else 1.35)), (-w * .46, l * .92)], .17 - .02 * j, "fer", .022, 0), (0, -.045 * j * j, l * j * 1.04), (-9 * j, 0, 0)))
        ancre("doigt", (0, -.2, l * 3.35), None)
        pose(q, (x, -.02, .36), (0, a, 0))
        X, Z = x + math.sin(math.radians(a)) * l * 3.3, .36 + math.cos(math.radians(a)) * l * 3.3
        S.ancres["doigt"][-1] = (None, S.Vector((X, -.25, Z)))
    pouce = [pose(plaque([(-.09, 0), (.09, 0), (.07, .24), (0, .30), (-.07, .24)], .18, "fer", .022, 0), (0, 0, .25 * j), (0, 0, 0), 1 - .1 * j) for j in range(2)]
    pose(pouce, (.36, -.06, -.12), (0, 58, 0))
    S.ancres["doigt"].append((None, S.Vector((.88, -.25, .20))))
    p.append(tour([(.30, -.62), (.40, -1.0), (.46, -1.02), (.44, -.92), (.35, -.56), (.36, -.30), (.28, -.28)], "fer", 14, None, .02))
    p.append(tour([(.36, -.52), (.42, -.50), (.42, -.40), (.36, -.38)], "laiton", 24, 30, .012))
    lueur((0, -.9, .3), "foudre", 6)


@carte("cadence_super_rare", "ivoire", lambda T, A: [T.traine([(.50, .86), (x, .42), (x2, .06)], 46, 11) for x, x2 in ((.28, .06), (.5, .5), (.72, .94))],
       lambda T, A: [T.etincelles((.5, .82), 16, .30, vers=-90, ouvert=2.0)])
def _():
    # Trois couteaux lancés en éventail
    for a in (-38, 38, 0):
        k = [lame(1.05, .25, .08, "acier", 0, .45), pose(tour([(.05, 0), (.16, .02), (.16, .09), (.05, .11)], "fer", 10, 30, .012), (0, 0, -.08)), tube([(0, 0, 0), (0, 0, -.32)], .05, "cuir", 10), pose(anneau(.10, ((-.03, -.03), (.03, -.03), (.03, .03), (-.03, .03)), "fer", bord=.008), (0, 0, -.44))]
        pose(k, (0, 0, .40), (8, 0, 0))
        pose(k, (0, -.10 if a == 0 else .06, -.75), (0, a, 0))


@carte("cadence_epique", "ivoire", lambda T, A: [T.traine(arc((.5, .5), .45, 72 * k, 72 * k + 74), 44, 9) for k in range(5)], lambda T, A: [T.etincelles((.5, .5), 18, .49, depart=.42)])
def _():
    # Cinq lames courbes sur un moyeu : elles tournent
    for k in range(5):
        c = [(-.10, .14), (.10, .10), (.26, .34), (.30, .62), (.20, .98), (.10, .72), (-.02, .48)]
        pose([plaque(c, .07, "acier", .03, 2), plaque([(-.12, .10), (.11, .06), (.17, .26), (-.03, .36)], .15, "fer", .025, 0)], tourne=(8, 72 * k, 0))
    pose([tour([(0, 0), (.25, 0), (.27, .05), (.22, .14), (.12, .17), (.10, .24), (0, .26)], "fer", 10, None, .02)], (0, .02, 0), (90, 0, 0))
    rivets(.17, 5, -.13, .028, "laiton")


@carte("cadence_legendaire", "ivoire", lambda T, A: [T.traine(arc((.30, .58), .60, -88, 48), 150, 34), T.traine(arc((.18, .62), .48, -80, 40), 90, 18)],
       lambda T, A: [T.traine(arc((.38, .55), .56, -72, 40), 60, 12), T.etincelles((.86, .34), 24, .28, vers=-20, ouvert=1.8)])
def _():
    # Lame-tempête : le sabre lâche l'onde qui file droit devant
    l = [lame(1.55, .30, .08, "acier", .20, .5)] + poignee(.50, .20, "fer", .05)
    l += [tour([(.05, -.03), (.27, -.02), (.30, .02), (.27, .06), (.05, .07)], "laiton", 18, 30, .012)]
    pose(l, (-.62, 0, -.62), (10, 32, -10))


# --- Canalisation : le turquoise des cristaux ----------------------------------------------------------------------------------------

@carte("canalisation_rare", "canal", lambda T, A: [T.fumee((.5, .42), .44)], lambda T, A: [T.eclair((.5, .40), (.90, .16), 8, 3), T.eclair((.46, .44), (.10, .24), 8, 3), T.etincelles((.5, .35), 16, .42, depart=.22)])
def _():
    # Une grappe de cristaux tenue par trois griffes
    for x, a, h, l in ((0, 0, 1.25, .40), (-.24, -24, .86, .30), (.26, 22, .92, .30), (-.05, 8, .62, .26), (.12, -10, .70, .24)):
        pose(cristal(h, l, "canal"), (x, -.12 if h < .8 else .05, -.42), (0, a, S.R.uniform(0, 60)))
    tour([(0, -.98), (.42, -.98), (.50, -.90), (.40, -.74), (.30, -.66), (.42, -.46), (.38, -.42), (0, -.44)], "fer", 12, None, .03)
    for a in (-155, -90, -25):
        x, y = cs(1, a)
        tube([(x * .34, y * .34, -.66), (x * .66, y * .66, -.42), (x * .62, y * .62, -.02), (x * .32, y * .32, .22)], .085, "fer", 8, [1.1, 1.0, .8, .12])
    lueur((0, -.9, .1), "canal", 5)


@carte("lame_affutee", "feu", lambda T, A: [T.fumee((.58, .36), .36), T.flammes((A["tison"][0][0], A["tison"][0][1] + .05), .24, .34, 9)], lambda T, A: [T.etincelles(A["tison"][0], 22, .30, vers=-80, ouvert=2.4)])
def _():
    # Un tison tenu à la pince : le geste qui rallume
    t = [tour([(0, -.10), (.13, -.08), (.15, .30), (.12, .62), (.06, .74), (0, .76)], fissuree("obsidienne", "feu", 14, 2.6, .16), 7, None, .02)]
    pose(t, (.20, -.05, .10), (0, 22, 0))
    for s in (-1, 1):
        tube([(-.72 - s * .10, 0, -.92 + s * .10), (-.30 - s * .12, 0, -.40 + s * .12), (-.12 + s * .0, 0, -.22), (.10 + s * .16, 0, .04 - s * .14), (.24 + s * .15, 0, .30 - s * .06)], .055, "fer", 10, [1, 1, 1.3, 1.0, .8])
    rivet((-.13, -.09, -.22), .10, "laiton")
    ancre("tison", (.42, -.1, .62))
    lueur((.3, -.6, .5), "feu", 5)


@carte("canalisation_super_rare", "canal", lambda T, A: [T.traine([(.02, .52), (.20, .50), (.36, .50)], 110, 16), T.traine([(.98, .52), (.80, .52), (.64, .50)], 110, 16, teinte="melee")], lambda T, A: [T.etincelles((.5, .22), 16, .30, vers=-90, ouvert=1.6)])
def _():
    # La vanne : le courant adverse la fait tourner à l'envers
    roue_ = [anneau(.52, ((-.06, -.07), (.06, -.07), (.08, 0), (.06, .07), (-.06, .07)), "fer", use=.01)]
    for k in range(5):
        x, z = cs(.52, 90 + 72 * k)
        roue_.append(tube([(0, -.06, 0), (x * .5, 0, z * .5), (x, 0, z)], .052, "fer", 8))
    roue_.append(tour([(0, 0), (.15, 0), (.15, .10), (.08, .16), (0, .17)], "laiton", 6, None, .015))
    pose(roue_[-1], tourne=(90, 0, 0))
    pose(roue_, (0, -.34, .20), (-12, 12, 0))
    pose(tour([(.24, -1.0), (.36, -.98), (.36, -.84), (.26, -.82), (.26, .82), (.36, .84), (.36, .98), (.24, 1.0)], "fer", 20, 30, .015), (0, .12, -.10), (0, 90, 0))
    boule(.36, "fer").location = (0, .10, -.10)
    for s in (-1, 1):
        for k in range(6):
            x, y = cs(.31, 60 * k)
            rivet((s * .82, x + .12, y - .10), .04, "fer", (-s, 0, 0))
    pose(tour([(.12, 0), (.14, .25), (.10, .27)], "sombre", 12, 30), (0, -.1, -.05), (58, 0, 0))
    pose(cristal(.55, .20, "canal"), (0, .10, .62), (0, 0, 0))
    lueur((0, -.4, .8), "canal", 4)


@carte("canalisation_epique", "canal", lambda T, A: [T.onde((.5, .30), .20 + .11 * k, 9 - k, de=200, a=340, casse=.3) for k in range(3)] + [T.onde((.5, .36), .20 + .11 * k, 8 - k, de=20, a=160, casse=.45) for k in range(3)],
       lambda T, A: [T.eclair((.40, .22), (.60, .22), 9, 3, .30), T.etincelles((.5, .24), 14, .30)])
def _():
    # Le diapason
    m = [tube([(-.27, 0, 1.0), (-.27, 0, .10), (-.16, 0, -.16), (0, 0, -.22)], .105, "fer", 6), tube([(.27, 0, 1.0), (.27, 0, .10), (.16, 0, -.16), (0, 0, -.22)], .105, "fer", 6), tube([(0, 0, -.20), (0, 0, -.96)], .08, "cuir", 10)]
    for x in (-.27, .27):
        m.append(tour([(.13, .76), (.145, .78), (.145, .92), (.13, .94)], "laiton", 16, 30, .01))
        m[-1].location = (x, 0, 0)
    m += [boule(.13, "fer")]
    m[-1].location = (0, 0, -1.02)
    m.append(pose(tour([(.10, 0), (.15, .02), (.15, .10), (.10, .12)], "laiton", 16, 30, .01), (0, 0, -.38)))
    m.append(pose(cristal(.46, .17, "canal"), (0, -.02, -.02)))
    S.bpy.context.view_layer.update()
    pose(m, tourne=(0, 0, 14))


@carte("canalisation_legendaire", "canal", lambda T, A: [T.fumee((.5, .5), .48), T.traine(arc((.5, .5), .45, 200, 330), 50, 14)], lambda T, A: [T.eclair(A["c"][k], cs2, 8, 3) for k, cs2 in enumerate(((.93, .20), (.06, .30), (.60, .97)))] + [T.etincelles((.5, .5), 18, .48, depart=.36)])
def _():
    # Un barillet, trois charges : les trois prochaines attaques
    trous = []
    for k in range(3):
        x, z = cs(.42, 90 + 120 * k)
        trous.append([(x + .235 * math.cos(-2 * math.pi * j / 20), z + .235 * math.sin(-2 * math.pi * j / 20)) for j in range(20)])
    bord = []
    for k in range(3):
        for d in range(-46, 47, 8):
            bord.append(cs(.86, 90 + 120 * k + d))
        bord.append(cs(.70, 150 + 120 * k))
    m = [plaque(bord, .55, "fer", .05, 3, trous), plaque(bord, .10, "sombre", .03, 0)]
    m[1].location = (0, .32, 0)
    for k in range(3):
        x, z = cs(.42, 90 + 120 * k)
        m.append(pose(anneau(.245, ((-.035, -.05), (.035, -.05), (.035, .04), (-.035, .04)), "laiton", bord=.012), (x, -.27, z)))
        c = cristal(.80, .36, charge("canal", 6))
        m.append(pose(c, (x, .22, z), (90, 0, 0)))
        ancre("c", (x, -.5, z))
    m.append(pose(tour([(0, 0), (.13, 0), (.13, .08), (.07, .14), (0, .15)], "laiton", 6, None, .015), (0, -.27, 0), (90, 0, 0)))
    S.bpy.context.view_layer.update()
    pose(m, tourne=(10, 14, -24))
    lueur((0, -.9, 0), "canal", 4)


# --- Armure : le fer nu, éclat d'acier froid ----------------------------------------------------------------------------------------------

@carte("armure_rare", "acier", None, lambda T, A: [T.etincelles(A["bosse"][0], 16, .26), T.onde(A["bosse"][0], .13, 9, casse=.5)])
def _():
    # Un plastron cabossé : le coup a porté, il a tenu
    c = boule(.80, "fer", (1.0, .62, 1.10))
    for v in c.data.vertices:
        z = v.co.z / .88
        v.co.x *= 1.0 - .22 * max(0, -z) - .10 * max(0, z)
        if z > .62 and abs(v.co.x) < .5:
            v.co.z -= (z - .62) * .9 * (1 - abs(v.co.x) / .5)
        d = math.dist((v.co.x, v.co.z), (.28, .18))
        if v.co.y < 0 and d < .24:
            v.co.y += .20 * (1 - (d / .24) ** 2)
        if v.co.y < 0:
            v.co.y -= .10 * max(0, 1 - abs(v.co.x) / .10)
    for k in range(3):
        z = -.52 - .17 * k
        pose(anneau(.62 + .02 * k, ((-.03, -.12), (.05, -.10), (.06, .08), (-.03, .10)), "fer", 180, 360, .02), (0, .12, z), (90 - 8, 0, 0), (1.02, .78, 1))
    for s in (-1, 1):
        tube([(s * .30, -.12, .78), (s * .40, .0, .96), (s * .42, .3, .92)], .075, "cuir", 6)
        rivet((s * .30, -.30, .66), .06, "laiton")
        for k in range(3):
            rivet((s * (.60 - .05 * k), -.38, -.04 - .20 * k), .04)
    anneau(.30, ((-.05, -.06), (.05, -.06), (.05, .06), (-.05, .06)), "sombre", 195, 345, .02).location = (0, -.20, .82)
    ancre("bosse", (.28, -.5, .18))


@carte("armure_super_rare", "acier", lambda T, A: [T.onde((.5, .5), .47, 14, casse=.25), T.fumee((.5, .5), .52)], lambda T, A: [T.onde((.5, .5), .43, 7, de=190, a=300, casse=.3), T.etincelles((.24, .22), 12, .20)])
def _():
    # Égide : un écu bombé, son éperon et son serment de fer
    c = [(0, .95), (.42, .84), (.78, .86), (.76, .25), (.60, -.30), (.32, -.72), (0, -1.02), (-.32, -.72), (-.60, -.30), (-.76, .25), (-.78, .86), (-.42, .84)]
    m = [plaque(c, .16, "fer", .05, 3), plaque([(x * .80, z * .80 + .02) for x, z in c], .24, "sombre", .03, 1), plaque([(-.10, .80), (.10, .80), (.10, -.62), (0, -.84), (-.10, -.62)], .32, "fer", .035, 1), plaque([(-.62, .34), (.62, .34), (.56, .14), (-.56, .14)], .31, "fer", .035, 1)]
    m.append(pose(tour([(0, 0), (.27, 0), (.28, .05), (.20, .13), (.12, .16), (.05, .36), (0, .38)], "acier", 12, None, .015), (0, -.13, .24), (90, 0, 0)))
    for x, z in c[1::2] + [(.62, -.02), (-.62, -.02)]:
        m.append(rivet((x * .90, -.09, z * .90), .042, "laiton"))
    pose(m, tourne=(6, -10, 20))


@carte("armure_epique", "acier", lambda T, A: [T.onde((.5, .5), .45, 12, casse=.4), T.fumee((.5, .5), .40)], lambda T, A: [T.etincelles((.5, .5), 30, .47, depart=.30)] + [T.traine([(.5 + .20 * c, .5 + .20 * s), (.5 + .33 * c, .5 + .33 * s), (.5 + .46 * c, .5 + .46 * s)], 40, 7) for c, s in (cs(1, 30), cs(1, 150), cs(1, 270))])
def _():
    # Trois plaques qui sautent de leur noyau : au troisième coup, elles repoussent
    boule(.26, charge("acier", 5), facettes=True, sub=2)
    for k in range(3):
        a = 90 + 120 * k
        x, z = cs(.60, a)
        h = [cs(.44, 60 * j + 30) for j in range(6)]
        p = [plaque(h, .16, "fer", .05, 2), plaque([(u * .62, v * .62) for u, v in h], .24, "sombre", .03, 0), rivet((0, -.13, 0), .09, "laiton")] + [rivet((u * .82, -.085, v * .82), .035) for u, v in h]
        pose(p, (x, -.05, z), (0, -a, 0))
        pose(p, tourne=(0, 0, 0))
        u, w = cs(.28, a)
        tube([(u * .6, .05, w * .6), (x * .8, .08, z * .8)], .06, "sombre", 8)
    lueur((0, -.6, 0), "acier", 8)


@carte("armure_legendaire", "acier", lambda T, A: [T.fumee((.5, .5), .46)], lambda T, A: [T.etincelles(A["pique"][0], 26, .30, vers=-40, ouvert=2.0, teinte="melee"), T.eclair(A["pique"][0], (.97, .10), 7, 2, teinte="melee"), T.traine([(.98, .30), (.88, .26), (A["pique"][0][0] + .02, A["pique"][0][1])], 40, 9, teinte="melee")])
def _():
    # La carapace : un dos d'écailles à épines, une pointe déjà rougie
    d = tour([(0, .66), (.30, .60), (.58, .40), (.76, .10), (.84, -.18), (.90, -.22), (.88, -.32), (.70, -.34), (0, -.34)], "sombre", 24, 30, .015)
    p = [d]
    for r, h, n, l, w in ((0, .64, 1, .56, .26), (.40, .52, 6, .52, .24), (.72, .14, 10, .46, .20)):
        for k in range(n):
            a = 360 * k / n + (18 if n == 10 else 0) - 90
            x, y = cs(r, a)
            v = S.Vector((x, y, .55 if n > 1 else 1)).normalized()
            q = v.to_track_quat("Z", "Y").to_matrix().to_4x4()
            for o in (tour([(w * .95, -.05), (w * 1.0, .0), (w * .62, .06), (0, .07)], "fer", 7, None, .015), pointe(l, w * .95, "acier" if n > 1 else "fer")):
                o.matrix_world = S.Matrix.Translation((x, y, h)) @ q @ o.matrix_world
                p.append(o)
    pose(p, (0, 0, -.12), (34, 0, 0))
    ancre("pique", (.98, -.4, .52))


# --- Recharge : la foudre froide des mécanismes -------------------------------------------------------------------------------------------------

@carte("recharge_rare", "froid", lambda T, A: [T.traine(arc((.5, .5), .44, 200, 420), 44, 14)], lambda T, A: [T.eclair((.5, .5), (.80, .22), 7, 2), T.etincelles((.5, .5), 14, .46, depart=.34)])
def _():
    # Le ressort de montre : une spirale d'acier bandée dans son barillet
    anneau(.86, ((-.10, -.16), (.06, -.16), (.10, -.10), (.10, .14), (-.10, .14)), "fer", use=.008)
    pts = []
    for k in range(120):
        t = k / 119
        x, z = cs(.70 - .56 * t ** .85, 360 * 3.4 * t)
        pts.append((x, 0, z))
    for y in (-.10, -.03, .04):
        tube([(x, y, z) for x, _, z in pts], .034, "acier", 6, lisse=False)
    pose(tour([(0, 0), (.16, 0), (.16, .16), (.10, .20), (.10, .30), (0, .30)], "laiton", 8, None, .02), (0, .06, 0), (90, 0, 0))
    rivets(.86, 8, -.16, .045)
    pose(plaque([(-.09, -.10), (.09, -.10), (.06, .16), (-.06, .16)], .30, "fer", .03, 0), (.0, 0, .98))
    lueur((0, -.6, 0), "froid", 3)


@carte("reflexes_vifs", "froid", lambda T, A: [T.traine([(.98, .74), (.72, .70), (.50, .52)], 70, 14), T.traine([(.95, .44), (.70, .46), (.45, .38)], 50, 10)], lambda T, A: [T.etincelles(A["molette"][0], 18, .24), T.onde(A["molette"][0], .19, 7, casse=.45)])
def _():
    # L'éperon : une touche et la bête part
    tube([(.95, .22, -.42), (.40, .28, -.30), (-.02, .12, -.10), (-.10, 0, .0), (-.02, -.18, -.12), (.40, -.32, -.34), (.95, -.28, -.50)], .075, "fer", 8, [.7, .9, 1.1, 1.3, 1.1, .9, .7])
    tube([(-.08, 0, 0), (-.30, 0, .22), (-.48, 0, .34)], .075, "fer", 8)
    m = [plaque([p for k in range(8) for p in (cs(.40, 45 * k), cs(.17, 45 * k + 22.5))], .07, "acier", .02, 0), rivet((0, -.05, 0), .08, "laiton")]
    pose(m, (-.52, -.05, .40), (0, 10, -14))
    for y in (-.12, .06):
        pose(bloc(.36, .03, .11, "fer", .012), (-.42, y, .32), (0, -40, 0))
    for z, y in ((-.42, -.32),):
        rivet((.74, -.36, -.42), .06, "laiton")
    pose(plaque([(-.10, -.20), (.10, -.20), (.12, .20), (-.12, .20)], .05, "cuir", .02, 0), (.96, -.30, -.40), (0, 6, 0))
    ancre("molette", (-.52, -.1, .40))


@carte("dague_phase", "froid", lambda T, A: [T.traine([(.02, .86), (.24, .68), (.46, .50)], 90, 14)], lambda T, A: [T.etincelles((.30, .62), 12, .26)], doubles=[(-.13, .12, .42), (-.25, .235, .22)])
def _():
    # La dague laisse son écho derrière elle
    d = [lame(1.12, .30, .09, "acier", 0, .62)] + poignee(.40, .46, "fer")
    d.append(pose(cristal(.20, .10, "froid"), (0, -.08, -.10)))
    pose(d, (-.10, 0, -.18), (10, 46, 14))


@carte("recharge_super_rare", "froid", lambda T, A: [T.traine(arc((.5, .5), .46, 120, 250), 50, 14), T.traine(arc((.5, .5), .46, -60, 70), 50, 14)], lambda T, A: [T.etincelles((.5, .5), 14, .48, depart=.36), T.eclair((.5, .5), (.56, .30), 6, 2)])
def _():
    # Sursaut : le sablier se retourne d'un coup
    pose(sablier("froid", .85), tourne=(8, 28, 10))


@carte("recharge_epique", "froid", lambda T, A: [T.onde((.46, .84), .46, 15, ecrase=.30, casse=.25), T.onde((.46, .84), .30, 9, ecrase=.30, casse=.3), T.traine([(.88, .02), (.76, .26), (.62, .52)], 120, 18)],
       lambda T, A: [T.etincelles((.40, .84), 30, .42, vers=-90, ouvert=2.6, gros=1.2), T.eclair((.40, .86), (.04, .72), 8, 3), T.eclair((.50, .87), (.95, .78), 8, 3)])
def _():
    # Arrivée fracassante : la botte de fer fend la dalle
    pose(botte(), (.25, -.05, -.42), (0, -6, -18))
    for x, z, a, c in ((-.62, -.70, -9, 1), (.0, -.78, 3, 1), (.60, -.70, 10, 1)):
        pose(plaque([(-.34, -.12), (.32, -.14), (.36, .06), (.10, .12), (-.30, .09)], .70, "pierre", .03, 2), (x, .05, z), (0, a, S.R.uniform(-8, 8)))


@carte("recharge_legendaire", "foudre", lambda T, A: [T.fumee((.42, .74), .44), T.traine([(.99, .50), (.76, .56), (.56, .60)], 90, 14), T.traine([(.99, .74), (.78, .76), (.60, .76)], 60, 10)],
       lambda T, A: [T.eclair((.98, .93), (.04, .86), 15, 6), T.eclair((.44, .84), (.66, .97), 9, 3), T.eclair((.20, .80), (.03, .62), 8, 3), T.etincelles((.34, .84), 26, .40, vers=-60, ouvert=2.6)])
def _():
    # Pas de foudre : la botte ailée court sur l'éclair ; la semelle et l'aile portent la charge, le fer garde sa silhouette
    b = botte("fer")
    b.append(plaque([(-.99, -.16), (.30, -.16), (.30, -.08), (-.92, -.08)], .34, charge("foudre", 9), .02, 0))
    for k in range(4):
        l = 1.02 - .17 * k
        f = plaque([(-.07, 0), (.08, 0), (.15, l * .50), (.03, l), (-.10, l * .58)], .05, "acier", .015, 1)
        b.append(pose(f, (.24, -.24 + .05 * k, .52 - .11 * k), (0, 34 + 17 * k, 0)))
    b.append(pose(boule(.10, charge("foudre", 9), sub=2, facettes=True), (.22, -.32, .46)))
    pose(b, (-.02, 0, -.30), (3, -13, -14), 1.06)
    lueur((-.3, -.9, -.9), "foudre", 8)


# --- Objets sans famille ------------------------------------------------------------------------------------------------------------------------

@carte("bottes_legeres", "ivoire", lambda T, A: [T.traine([(.98, y), (.80, y - .01), (.58, y - .03)], 26, 7) for y in (.42, .60, .78)], lambda T, A: [T.etincelles((.72, .80), 10, .24, vers=0, ouvert=1.2)])
def _():
    # Deux bottes de cuir souple, une plume au revers
    for dx, y, z, a in ((.26, .30, .14, -14), (-.10, -.12, -.10, 0)):
        b = [plaque([(-.18, .10), (.20, .08), (.28, .52), (.24, .92), (-.26, .96), (-.22, .50)], .30, "cuir", .07, 0), plaque([(-.86, -.04), (.20, -.06), (.22, .22), (-.16, .34), (-.50, .20), (-.82, .12)], .32, "cuir", .09, 0),
             plaque([(-.92, -.12), (.24, -.12), (.24, -.02), (-.80, -.03)], .32, "bois", .02, 0), plaque([(-.32, .82), (.30, .78), (.32, .98), (-.34, 1.02)], .38, "cuir", .05, 0)]
        for h in (.26, .48):
            b.append(plaque([(-.23, h), (.25, h - .03), (.26, h + .05), (-.24, h + .08)], .34, "bois", .015, 0))
            b.append(pose(bloc(.10, .04, .12, "laiton", .015), (-.02, -.18, h + .025)))
        pl = [lame(.62, .22, .02, "os", .22, .8, gorge=False), tube([(0, -.015, -.10), (.03, -.02, .3), (.12, -.015, .58)], .012, "bois", 5)]
        b += pose(pl, (.20, -.22, .84), (0, 40, 0))
        pose(b, (dx + .15, y, z - .45), (0, a, -12))


@carte("aimant_rouille", "or", lambda T, A: [T.traine([(x, .98), (x2, .82), (x3, .66)], 24, 6) for x, x2, x3 in ((.10, .20, .30), (.90, .80, .70), (.5, .5, .5))], lambda T, A: [T.etincelles((.5, .84), 18, .34, vers=90, ouvert=2.4)])
def _():
    # L'aimant et les éclats d'or qu'il arrache au sol
    m = [anneau(.56, ((-.19, -.17), (.19, -.17), (.19, .17), (-.19, .17)), "rouille", 0, 180, .04, .01)]
    for s in (-1, 1):
        m.append(pose(bloc(.38, .34, .46, "rouille", .04), (s * .56, 0, -.22)))
        m.append(pose(bloc(.40, .36, .26, "acier", .04), (s * .56, 0, -.56)))
        m.append(rivet((s * .56, -.19, -.16), .05))
    pose(m, (0, 0, .22), (6, -10, 16))
    for x, z, t in ((-.52, -.92, .20), (.42, -.86, .24), (-.02, -.74, .16), (.10, -1.06, .15), (-.80, -.62, .12), (.86, -.60, .12)):
        o = boule(t * .7, charge("or", 3.4), (1, .8, 1.2), True, 1)
        pose(o, (x, -.15, z), (S.R.uniform(-30, 30), S.R.uniform(-50, 50), 0))


@carte("cape_dernier_souffle", "seve", lambda T, A: [T.fumee((.5, .58), .46), T.onde((.5, .56), .45, 11, casse=.4)], lambda T, A: [T.etincelles((.5, .80), 26, .40, vers=-90, ouvert=2.4)])
def _():
    # Une cape vide, debout : son porteur refuse encore de tomber
    import bmesh
    bm = bmesh.new()
    n, h = 90, 40
    grille = []
    for j in range(h + 1):
        t = j / h
        rang = []
        for i in range(n + 1):
            u = i / n
            a = math.radians(-200 + 220 * u)
            r = .30 + .52 * t ** 1.25 + (.045 + .085 * t) * math.sin(u * 2 * math.pi * 6.5 + .8 * t) + .02 * math.sin(u * 41)
            bas = 1.0 + .10 * math.sin(u * 23) + .07 * math.sin(u * 57 + 1)
            rang.append(bm.verts.new((r * math.cos(a) + .10 * t * t, r * math.sin(a) * .62, .66 - 1.55 * t * bas)))
        grille.append(rang)
    for j in range(h):
        for i in range(n):
            if j > h - 7 and S.R.random() < .10 * (j - h + 7) / 3:
                continue
            bm.faces.new((grille[j][i], grille[j][i + 1], grille[j + 1][i + 1], grille[j + 1][i]))
    m = S.bpy.data.meshes.new("cape")
    bm.to_mesh(m)
    bm.free()
    o = S._objet(m, "drap", lisse=70)
    e = o.modifiers.new("e", "SOLIDIFY")
    e.thickness = .03
    # Capuche creuse, épaulières et fermoir
    c = boule(.36, "drap", (1.0, .92, 1.12))
    for v in c.data.vertices:
        d = math.dist((v.co.x / .24, v.co.z / .31), (0, 0))
        if v.co.y < 0 and d < 1:
            v.co.y = .06 - .10 * d
    c.location = (0, .02, .78)
    for s in (-1, 1):
        pose([boule(.24, "fer", (1.1, .9, .62)), rivet((0, -.22, .02), .05)], (s * .38, -.05, .58), (0, s * 24, 0))
    pose([tour([(0, 0), (.13, 0), (.13, .05), (0, .07)], "laiton", 8, None, .012), pose(cristal(.20, .13, charge("seve", 6)), (0, 0, -.02))], (0, -.36, .50), (90, 0, 0))
    chaine([(-.34, -.30, .52), (0, -.40, .42), (.34, -.30, .52)], .045, .014, "laiton")
    lueur((0, -.05, .74), "seve", 1.2, .1)
    lueur((0, -.1, -.3), "seve", 6)
