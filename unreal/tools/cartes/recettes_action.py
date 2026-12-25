"""Recettes en action : légendaires, Uniques, pièces de kit et cartes reprises après le premier jugement. Voir recettes.py.

Une forte diagonale, un seul point clair, une matière par famille d'objet. `focale` courte : l'objet arrive sur nous.
"""
from recettes import (S, ancre, anneau, arc, basket, bloc, boule, botte, botte_cuir, cadran, carte, chaine, charge, copie, couronne, cristal, croix, cs, epee, fissuree,
                      goutte, lame, lueur, math, plaque, pointe, poignee, pose, rempart, rivet, rivets, sablier, sceau, tour, tube)
from recettes_autres import _dalles, coeur, cuirasse, flacon, heaume, livre, poids, poing

VIF = 9


def croissant(t=1.0, vif=5, mat="obsidienne"):
    """Croissant de Sévère : une lune d'obsidienne au fil brûlant, pointes vers la droite."""
    dehors = [cs(.95, a) for a in range(75, 286, 15)]
    dedans = [(x * .80 + .33, z * .80) for x, z in dehors]
    fil = [(x * .93 + .03, z * .955) for x, z in dehors]
    return pose([plaque(dehors + dedans[::-1], .20, fissuree(mat, "feu", 6, 2.0, .035), .05, 2), plaque(dehors + fil[::-1], .10, charge("feu", vif), .008, 0)], taille=t)


def feuille(l=.5, vif=3.0):
    return plaque([(0, 0), (l * .30, l * .30), (l * .26, l * .66), (0, l), (-l * .26, l * .66), (-l * .30, l * .30)], .035, charge("seve", vif), .008, 0)


def calice(mat="acier", teinte="seve", r=.50):
    return [tour([(0, -.62), (.34, -.62), (.36, -.55), (.12, -.44), (.09, -.24), (.30, -.10), (r * .96, .16), (r, .46), (r * .92, .46), (r * .86, .20), (0, .02)], mat, 22, 40, .012),
            tour([(r * .97, .04), (r * 1.06, .05), (r * 1.08, .14), (r * .99, .15)], "laiton", 26, 30, .01), tour([(0, .34), (r * .90, .34), (0, .37)], charge(teinte, 5), 22, 40)]


def pavois(n):
    """Pavois de pierre de Brèche et ses blindages rivetés : un de plus à chaque coup encaissé."""
    c = [(-.62, .92), (.62, .92), (.70, .50), (.66, -.70), (.36, -1.0), (-.36, -1.0), (-.66, -.70), (-.70, .50)]
    p = [plaque(c, .24, "pierre", .06, 2), plaque([(-.16, .84), (.16, .84), (.13, -.86), (-.13, -.86)], .36, "pierre", .04, 0)]
    for k in range(n):
        q = [plaque([(-.50, .20), (.46, .24), (.54, -.12), (.10, -.26), (-.46, -.18)], .12, "acier", .035, 1)]
        q += [rivet((x, -.09, z), .05, "laiton") for x, z in ((-.40, .11), (.38, .14), (.42, -.08), (-.36, -.09))]
        p += pose(q, (.05 - .12 * (k % 2), -.28 - .10 * k, .50 - .52 * k), (0, -14 + 9 * k, 0), 1.18)
    p.append(pose(cristal(.34, .24, charge("faille", VIF)), (.02, -.44 - .1 * n, .46 - .52 * (n - 1))))
    return p


def soufflet_de_face(ouvert=3):
    """Soufflet vu de face : la planche en goutte, les plis de cuir qui dépassent, la tuyère en bas."""
    c = [(0, -.66), (.20, -.52), (.46, -.10), (.58, .30), (.46, .66), (.16, .84), (-.16, .84), (-.46, .66), (-.58, .30), (-.46, -.10), (-.20, -.52)]
    p = []
    for k in range(ouvert):
        p.append(pose(plaque([(x * (1.10 - .05 * (k % 2)), z * 1.03) for x, z in c], .13, "cuir", .05, 0), (.05 * k, .16 + .15 * k, .02 * k)))
    p.append(pose(plaque(c, .10, "bois", .03, 1), (.05 * ouvert, .16 + .15 * ouvert, .03)))
    p.append(plaque(c, .10, "bois", .03, 2))
    p.append(pose(tour([(.20, 0), (.24, .03), (.17, .08), (0, .09)], "laiton", 18, 30, .012), (0, -.05, .28), (90, 0, 0)))
    p += [rivet((x * .90, -.07, z * .92), .038, "laiton") for x, z in c]
    p.append(pose(tour([(.17, 0), (.15, .26), (.085, .62), (.11, .66), (.06, .66)], "fer", 14, 30, .012), (0, .10, -.56), (180, 0, 0)))
    p.append(tube([(0, 0, .80), (0, 0, 1.22)], .075, "bois", 10))
    p.append(tube([(.12, .55, .80), (.14, .62, 1.18)], .075, "bois", 10))
    return p


def drape(n=60, h=44, f=None, mat="drap"):
    """Tissu libre : f(u, t) donne le point."""
    import bmesh
    bm = bmesh.new()
    g = [[bm.verts.new(f(i / n, j / h)) for i in range(n + 1)] for j in range(h + 1)]
    for j in range(h):
        for i in range(n):
            bm.faces.new((g[j][i], g[j][i + 1], g[j + 1][i + 1], g[j + 1][i]))
    m = S.bpy.data.meshes.new("drape")
    bm.to_mesh(m)
    bm.free()
    o = S._objet(m, mat, lisse=70)
    e = o.modifiers.new("e", "SOLIDIFY")
    e.thickness = .035
    return o


def givre(at, n=6, r=.30, vif=0):
    """Touffe de glace : cristaux de givre serrés, tous tournés vers le dehors."""
    p = []
    for k in range(n):
        a = -80 + 160 * k / max(n - 1, 1) + S.R.uniform(-10, 10)
        l = r * S.R.uniform(.7, 1.35)
        p.append(pose(cristal(l * 1.5, l * .42, charge("froid", vif) if vif and k == n // 2 else "givre", 6, .2), (at[0], at[1] - .04 * (k % 3), at[2]), (S.R.uniform(-22, 34), a, 0)))
    return p


# --- Légendaires -------------------------------------------------------------------------------------------------------------

def fendre(objets, ecart, tourne):
    """Coupe les objets par le plan x = 0 : deux moitiés pleines, écartées et penchées."""
    import bmesh
    S.bpy.context.view_layer.update()
    dep = S.bpy.context.evaluated_depsgraph_get()
    out = []
    for o in objets:
        base = S.bpy.data.meshes.new_from_object(o.evaluated_get(dep))
        base.transform(o.matrix_world)
        for s in (-1, 1):
            bm = bmesh.new()
            bm.from_mesh(base)
            r = bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, 0), plane_no=(-s, 0, 0), clear_outer=True)
            if not bm.verts:
                bm.free()
                continue
            bords = [g for g in r["geom_cut"] if isinstance(g, bmesh.types.BMEdge)]
            if bords:
                bmesh.ops.holes_fill(bm, edges=bords)
            m = S.bpy.data.meshes.new("moitie")
            bm.to_mesh(m)
            bm.free()
            n = S.bpy.data.objects.new("moitie", m)
            for mat in base.materials:
                m.materials.append(mat)
            S.bpy.context.scene.collection.objects.link(n)
            out.append(pose(n, (s * ecart, 0, 0), (0, s * tourne, 0)))
    for o in objets:
        S.bpy.data.objects.remove(o)
    return out


@carte("puissance_legendaire", "melee", lambda T, A: [T.fumee((.44, .66), .44), T.traine([(.98, .04), (.92, .30), (.74, .52), (.50, .62)], 190, 34)],
       lambda T, A: [T.etincelles((.42, .56), 34, .42, vers=-90, ouvert=2.8, gros=1.4), T.eclair((.40, .70), (.04, .48), 8, 3), T.eclair((.42, .70), (.92, .84), 8, 3)], remplit=.94)
def _():
    # Lame du Carnage : elle entre par la crête et le heaume s'ouvre en deux
    h = fendre(heaume("melee", .62, vif=6), .19, 15)
    pose(h, (-.14, .05, -.36), (0, 0, 8), 1.06)
    l = [plaque([(-.20, .0), (.26, .04), (.44, .46), (.50, 1.05), (.34, 1.56), (-.06, 1.86), (-.26, 1.42), (-.30, .86), (-.26, .34)], .20, "obsidienne", .06, 2),
         plaque([(.22, .06), (.40, .46), (.46, 1.05), (.30, 1.52), (-.04, 1.84), (.40, 1.62), (.62, 1.06), (.54, .42), (.32, .02)], .08, "acier", .02, 2),
         pose(plaque([(-.05, .20), (.06, .20), (.10, .90), (.0, 1.40), (-.08, .90)], .23, charge("melee", 4), .01, 0), (.02, 0, 0))]
    l += [tube([(0, 0, .04), (0, 0, -.62)], .085, "os", 9, [1, 1.1, .95]), bloc(.60, .22, .14, "laiton", .05), pose(boule(.13, "laiton"), (0, 0, -.68))]
    l += [pose(anneau(.09, ((-.02, -.03), (.02, -.03), (.02, .03), (-.02, .03)), "cuir", bord=.006), (0, 0, -.16 - .12 * k), (80, 0, 0)) for k in range(4)]
    pose(l, (.16, -.10, 1.34), (0, 192, 0), (.66, .9, .84))
    pose(cristal(.90, .36, charge("melee", VIF)), (-.14, -.05, .06), (0, 180, 0))
    lueur((-.2, -1.0, .0), "melee", 9)


@carte("vitalite_legendaire", "seve", lambda T, A: [T.fumee((.46, .56), .46)], lambda T, A: [T.etincelles((.44, .50), 16, .34, vers=-50, ouvert=1.4)], remplit=.90)
def _():
    # Cœur de titan : il était de pierre ; la vie fend la coque et repousse
    c = boule(.70, "pierre", (1.0, .72, 1.12), sub=5)
    for v in c.data.vertices:
        z = v.co.z / .78
        v.co.x = v.co.x * (1.04 if z > 0 else 1 - .55 * z * z) + (-.14 * z * z if z < 0 else 0)
        v.co.z -= .20 * math.exp(-(v.co.x / .16) ** 2) * (z > .3)
    pose(c, (-.12, 0, -.22), (0, 20, 0))
    for x, z, r, l, a in ((-.42, .34, .17, .36, -22), (-.02, .46, .20, .34, 4)):
        pose(tour([(r, 0), (r * .92, l * .7), (r * 1.22, l * .74), (r * 1.22, l * .98), (r * .8, l), (r * .74, l * .6), (0, l * .55)], "pierre", 16, 30, .02), (x, 0, z), (0, a, 0))
    pose(plaque([(-.04, -.62), (.05, -.30), (-.02, -.10), (.16, .12), (.08, .44), (-.10, .16), (-.18, -.06), (-.10, -.30)], .30, charge("seve", VIF), .02, 0), (-.10, -.44, -.20), (0, 24, 0))
    tube([(-.12, -.45, -.30), (.10, -.55, .10), (.40, -.50, .42), (.62, -.38, .82), (.96, -.30, 1.10)], .085, "bois", 9, [1.3, 1.2, 1, .75, .35])
    tube([(.36, -.50, .38), (.70, -.52, .40), (.98, -.50, .52)], .05, "bois", 8, [1, .8, .4])
    for x, z, a, t in ((.96, 1.06, 40, 1.15), (.72, .92, -30, .95), (.66, .72, 88, .95), (.98, .50, 72, 1.0), (.74, .40, 142, .8), (.40, .50, -44, .85)):
        pose(feuille(.46, 2.6), (x, -.45, z), (S.R.uniform(-20, 20), a, 0), t)
    lueur((.0, -1.0, -.1), "seve", 7)


@carte("canalisation_legendaire", "canal", lambda T, A: [T.fumee(A["balle"][0], .30), T.traine([A["c"][0], ((A["c"][0][0] + A["balle"][0][0]) / 2, (A["c"][0][1] + A["balle"][0][1]) / 2), A["balle"][0]], 120, 24)],
       lambda T, A: [T.etincelles(A["balle"][0], 20, .28, vers=140, ouvert=1.8)], focale=32, remplit=.92)
def _():
    # Un barillet d'obsidienne, trois charges : la première part vers nous
    trous = []
    for k in range(3):
        x, z = cs(.42, 90 + 120 * k)
        trous.append([(x + .235 * math.cos(-2 * math.pi * j / 20), z + .235 * math.sin(-2 * math.pi * j / 20)) for j in range(20)])
    bord = []
    for k in range(3):
        bord += [cs(.86, 90 + 120 * k + d) for d in range(-46, 47, 8)] + [cs(.70, 150 + 120 * k)]
    m = [plaque(bord, .80, "obsidienne", .06, 3, trous), pose(plaque(bord, .10, "sombre", .03, 0), (0, .44, 0))]
    for k in range(3):
        x, z = cs(.42, 90 + 120 * k)
        m.append(pose(anneau(.245, ((-.04, -.05), (.04, -.05), (.04, .04), (-.04, .04)), "laiton", bord=.012), (x, -.40, z)))
        if k != 1:
            m.append(pose(cristal(.80, .36, charge("canal", 2.2)), (x, .10, z), (90, 0, 0)))
        else:
            ancre("c", (x, -.4, z), m[0])
    m.append(pose(tour([(0, 0), (.13, 0), (.13, .08), (.07, .14), (0, .15)], "laiton", 6, None, .015), (0, -.40, 0), (90, 0, 0)))
    S.bpy.context.view_layer.update()
    pose(m, (.38, .45, .32), (8, 10, -34), 1.05)
    pose(cristal(.90, .38, charge("canal", VIF)), (-.62, -.72, -.46), (-44, 232, 0))
    ancre("balle", (-.62, -.72, -.46))
    lueur((-.5, -1.1, -.2), "canal", 8)


@carte("armure_legendaire", "acier", lambda T, A: [T.fumee(A["choc"][0], .34)], lambda T, A: [T.etincelles(A["choc"][0], 34, .36, vers=-20, ouvert=2.2, gros=1.3)], remplit=.94)
def _():
    # Carapace d'épines : la lame ennemie se brise sur l'écaille
    p = [tour([(0, .66), (.30, .60), (.58, .40), (.76, .10), (.84, -.18), (.92, -.22), (.90, -.34), (.70, -.36), (0, -.36)], "obsidienne", 26, 30, .015)]
    for r, h, n, l, w in ((0, .62, 1, .62, .30), (.42, .50, 6, .58, .27), (.74, .12, 9, .50, .23)):
        for k in range(n):
            a = 360 * k / n + (20 if n == 9 else 0) - 90
            x, y = cs(r, a)
            q = S.Vector((x, y, .55 if n > 1 else 1)).normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
            for o in (tour([(w * .95, -.05), (w, .0), (w * .62, .07), (0, .08)], "fer", 7, None, .015), pointe(l, w, "os")):
                o.matrix_world = S.Matrix.Translation((x, y, h)) @ q @ o.matrix_world
                p.append(o)
    pose(p, (-.30, 0, -.36), (38, -22, 0), 1.0)
    e = [lame(.92, .26, .09, "acier", 0, .06)] + poignee(.40, .50, "fer", .055)
    pose(e, (1.05, -.45, 1.05), (0, 222, 0))
    for x, z, a in ((.10, .66, 20), (.62, .06, 75), (.30, .86, 130)):
        pose(plaque([(-.09, -.12), (.10, -.10), (.05, .20)], .06, "acier", .015, 0), (x, -.75, z), (20, a, 0))
    boule(.085, charge("ivoire", VIF), facettes=True, sub=2).location = (.36, -.72, .34)
    ancre("choc", (.36, -.75, .34))
    lueur((.4, -1.0, .5), "ivoire", 7)


def _foudre(t=1.0, vif=VIF):
    """L'éclair franc : un seul zigzag, lisible à 32 px."""
    return pose(plaque([(-1.10, -.30), (-.24, -.12), (-.34, .10), (.40, .06), (.30, .30), (1.12, .36), (.52, -.10), (.60, -.32), (-.10, -.26), (.0, -.48)], .16, charge("foudre", vif), .02, 0), taille=t)


@carte("recharge_legendaire", "foudre", lambda T, A: [T.traine([(1.0, .30), (.82, .38), (.62, .42)], 170, 28), T.fumee((.46, .80), .40)],
       lambda T, A: [T.etincelles((.20, .84), 24, .34, vers=195, ouvert=1.8, gros=1.3), T.eclair((.76, .74), (.98, .60), 7, 3)], remplit=.94)
def _():
    # Pas de foudre : la botte de profil prend appui sur l'éclair même
    b = botte_cuir(False)
    for k in range(4):  # l'aile du talon, quatre plumes d'acier
        b.append(pose(plaque([(-.09, 0), (.09, 0), (.15, .42 - .05 * k), (.03, .92 - .15 * k), (-.12, .44 - .05 * k)], .05, "acier", .018, 1), (.22, -.20 - .03 * k, .44 - .07 * k), (0, 34 + 19 * k, 0)))
    b += [pose(tour([(0, 0), (.13, 0), (.14, .04), (.08, .10), (0, .11)], "laiton", 24, 35, .01), (.22, -.30, .40), (90, 0, 0)), plaque([(-.94, -.17), (.27, -.17), (.27, -.09), (-.84, -.09)], .36, "laiton", .02, 0)]
    pose(b, (.14, 0, -.24), (0, -10, -14), 1.12)
    pose(_foudre(1.02), (.0, -.14, -.68), (0, -6, 0))
    lueur((-.1, -.8, -.6), "foudre", 8)


@carte("couronne_echo_mult_legendaire", "feu", lambda T, A: [T.fumee((.42, .62), .46), T.flammes((.42, .66), .52, .56, 14, .25)],
       lambda T, A: [T.etincelles((.40, .60), 24, .40, vers=-70, ouvert=2.0, gros=1.2)], focale=70, remplit=.76, doubles=[(.17, -.19, .62)])
def _():
    # Double couronne : elle frappe, et son écho frappe encore derrière elle
    c = couronne(.84, .70, 9, "obsidienne")
    c += [tour([(.83, .02), (.89, .03), (.89, .08), (.83, .09)], "laiton", 48, 30, .01), tour([(.83, .17), (.89, .18), (.89, .23), (.83, .24)], "laiton", 48, 30, .01)]
    c += [pose(boule(.17, charge("feu", VIF), facettes=True, sub=2), (0, -.86, .14)), pose(anneau(.21, ((-.05, -.06), (.05, -.06), (.05, .06), (-.05, .06)), "laiton", bord=.015), (0, -.86, .14))]
    pose(c, tourne=(0, 0, -26))
    pose(c, (0, 0, -.30), (16, -10, 0))
    lueur((0, -.1, .1), "feu", 12)


@carte("storm_rust_legendaire", "lame", lambda T, A: [T.fumee((.36, .62), .42), T.traine([(.99, .10), (.78, .20), (.56, .40), (.40, .60)], 200, 40), T.traine([(.96, .42), (.76, .52), (.56, .66)], 90, 16)],
       lambda T, A: [T.etincelles((.36, .62), 22, .36, vers=130, ouvert=2.2)], focale=30, remplit=.94)
def _():
    # Tempête d'Emprise : la croix de lames fonce, les épées arrachées la suivent
    e = epee(1.0)
    for k, (x, y, z, a, t) in enumerate(((.95, 1.3, 1.10, 226, .95), (.40, 1.1, 1.20, 206, .95), (1.25, 1.2, .45, 248, .95))):
        pose(copie(e), (x, y, z), (0, a, 0), (1.8 * t, 1.8 * t, 1.25 * t))
    for o in e:
        S.bpy.data.objects.remove(o)
    pose(croix(1.9), (-.28, -.30, -.26), (-20, 22, -26))
    boule(.15, charge("lame", VIF), facettes=True, sub=2).location = (-.32, -.56, -.24)
    lueur((-.3, -1.0, -.2), "lame", 8)


@carte("return_skill_refund_legendaire", "faille", lambda T, A: [T.fumee((.46, .54), .44), T.traine(arc((.52, .48), .36, -60, 215), 110, 26)],
       lambda T, A: [T.etincelles((.17, .80), 22, .30, vers=140, ouvert=1.6, gros=1.2)], focale=48, remplit=.92)
def _():
    # Boucle temporelle : l'aiguille forgée a fait le tour, elle repart sur nous
    a = [plaque([(0, 1.34), (.13, .98), (.36, .74), (.40, .52), (.24, .40), (.08, .46), (.07, -.40), (-.07, -.40), (-.08, .46), (-.24, .40), (-.40, .52), (-.36, .74), (-.13, .98)], .20, "acier", .05, 1),
         plaque([(0, 1.16), (.07, .92), (.23, .70), (.24, .56), (.0, .62), (-.24, .56), (-.23, .70), (-.07, .92)], .23, charge("faille", VIF), .01, 0), plaque([(-.022, -.30), (.022, -.30), (.022, .50), (-.022, .50)], .23, charge("faille", 4), .004, 0)]
    a += [pose(anneau(.26, ((-.08, -.13), (.08, -.13), (.08, .13), (-.08, .13)), "laiton", bord=.03), (0, 0, -.62)), pose(tour([(0, 0), (.13, 0), (.14, .05), (.07, .12), (0, .13)], "acier", 24, 35, .01), (0, -.10, -.62), (90, 0, 0))]
    a.append(pose(plaque([(-.10, 0), (.10, 0), (.16, .22), (0, .40), (-.16, .22)], .16, "acier", .04, 1), (0, 0, -.84), (0, 180, 0)))
    pose(a, (.10, .10, .06), (-26, 222, 0), 1.02)
    lueur((-.4, -1.1, -.3), "faille", 7)


@carte("echo_marks_legendaire", "faille", lambda T, A: [T.fumee((.36, .64), .40), T.traine([(.98, .06), (.76, .24), (.50, .50)], 150, 26)], lambda T, A: [T.etincelles((.34, .66), 18, .34, vers=140, ouvert=2)], focale=30, remplit=.94)
def _():
    # Trois temps : trois cadrans en file, le dernier frappe
    for k, (x, y, z, a) in enumerate(((-.36, -.55, -.34, (0, 120)), (.42, .45, .40, (50, 200)), (1.15, 1.6, 1.12, (330, 200)))):
        pose(cadran(.80, "obsidienne" if k else "fer", "faille", 12, a, 4.0 if k == 0 else 1.4), (x, y, z), (0, 0, -28), .98)
    pose(boule(.13, charge("faille", VIF), facettes=True, sub=2), (-.40, -.74, -.33))
    lueur((-.4, -1.2, -.2), "faille", 7)


# --- Uniques : l'or, un seul point clair ----------------------------------------------------------------------------------------------

@carte("unique_lame", "or", lambda T, A: [T.traine([(.99, .98), (.80, .78), (.58, .56)], 120, 20), T.fumee((.60, .62), .38)], lambda T, A: [T.etincelles(A["coeur"][0], 18, .30), T.eclair((.62, .64), (.12, .10), 7, 2, .08)], focale=60, remplit=.94)
def _():
    # L'estoc : la lame de verre noir, sertie d'or sur toute sa longueur ; son cœur bat dans la garde
    c = [(-.26, 0), (.26, 0), (.33, .24), (.23, .46), (.30, .96), (.20, 1.36), (0, 1.82), (-.20, 1.36), (-.30, .96), (-.23, .46), (-.33, .24)]
    d = [(x * 1.20 + (.03 if x > 0 else -.03 if x < 0 else 0), z * 1.05 - .02) for x, z in c]
    l = [plaque(c, .30, "verre", .10, 0), plaque(d, .20, "laiton", .035, 0, [[(x * .86, .03 + z * .955) for x, z in c][::-1]]), plaque([(-.055, .20), (.055, .20), (.03, 1.40), (0, 1.52), (-.03, 1.40)], .33, charge("or", 5), .008, 0)]
    l += [tube([(0, 0, 0), (0, 0, -.55)], .085, "cuir", 10), pose(boule(.15, "laiton"), (0, 0, -.64))]
    l += [pose(anneau(.09, ((-.02, -.03), (.02, -.03), (.02, .03), (-.02, .03)), "laiton", bord=.006), (0, 0, -.20 - .11 * k), (80, 0, 0)) for k in range(3)]
    for s in (-1, 1):
        l.append(plaque([(0, -.12), (s * .26, -.04), (s * .62, .32), (s * .56, -.04), (s * .26, -.24), (0, -.26)], .26, "laiton", .05, 1))
    l.append(pose(cristal(.38, .32, charge("or", VIF)), (0, -.14, -.28)))
    ancre("coeur", (0, -.1, -.05), l[0])
    pose(l, (.46, .30, -.50), (18, -42, 0))
    lueur((.3, -.5, -.3), "or", 6)


@carte("unique_sceau", "or", lambda T, A: [T.fumee((.36, .70), .36)], lambda T, A: [T.etincelles((.34, .72), 20, .30, vers=-120, ouvert=2)], remplit=.92)
def _():
    # Le cachet se lève : la marque d'or brûle encore dans la cire noire
    cire = [(.92 * math.cos(t) * (1 + .10 * math.sin(3 * t + 1) + .05 * math.sin(7 * t)), .92 * math.sin(t) * (1 + .10 * math.sin(3 * t + 1) + .05 * math.sin(7 * t))) for t in (-2 * math.pi * k / 40 for k in range(40))]
    w = [plaque(cire, .20, "obsidienne", .08, 0), pose(anneau(.62, ((-.05, -.05), (.05, -.05), (.05, .05), (-.05, .05)), "obsidienne", bord=.02), (0, -.12, 0))]
    for k in range(6):
        w.append(pose(plaque([(-.045, .12), (.045, .12), (.07, .34), (0, .50), (-.07, .34)], .06, charge("or", VIF), .008, 0), (0, -.11, 0), (0, 60 * k, 0)))
    pose(w, (-.28, 0, -.52), (-62, 0, 0), .86)
    t = [tour([(0, 0), (.44, 0), (.46, .06), (.40, .14), (.16, .22), (.12, .34), (.18, .42), (.12, .50), (.13, .70), (.25, 1.0), (.20, 1.22), (0, 1.30)], "laiton", 26, 40, .015),
         tour([(.125, .52), (.14, .70), (.26, 1.0), (.21, 1.20), (.10, 1.26), (.10, .52)], "os", 12, None, .02)]
    pose(t, (.10, -.10, .02), (-12, 34, 0), .98)
    lueur((-.3, -.5, -.1), "or", 8)


@carte("unique_marque", "or", lambda T, A: [T.fumee((.34, .66), .40), T.flammes((.34, .74), .46, .46, 12, .3)], lambda T, A: [T.etincelles((.34, .66), 22, .34, vers=200, ouvert=2)], focale=44, remplit=.94)
def _():
    # Le fer à marquer arrive sur nous : le signe à blanc, la tige qui s'enfuit derrière
    m = [anneau(.56, ((-.075, -.12), (.075, -.12), (.075, .12), (-.075, .12)), "fer", bord=.03),
         pose(plaque([(0, .46), (.13, .12), (.42, 0), (.13, -.12), (0, -.46), (-.13, -.12), (-.42, 0), (-.13, .12)], .16, charge("or", 5), .02, 0), (0, -.05, 0))]
    for a in (45, 135):
        m.append(pose(bloc(1.06, .10, .09, "fer", .02), (0, .10, 0), (0, a, 0)))
    m += [tube([(0, .12, 0), (0, 1.5, 0)], .085, "fer", 10), tube([(0, 1.5, 0), (0, 2.5, 0)], .14, "os", 10, [.8, 1.1, 1.0])]
    pose(m, (-.34, -.50, -.34), (22, 0, -20))
    lueur((-.4, -1.0, -.2), "or", 7)


@carte("unique_relique", "or", lambda T, A: [T.traine([(.98, .74), (.80, .86), (.56, .82), (.38, .68)], 130, 26), T.fumee((.36, .60), .36)], lambda T, A: [T.etincelles((.36, .60), 14, .28)], remplit=.94)
def _():
    # L'encensoir au bout de sa chaîne, en plein balancement
    e = [tour([(0, -.62), (.12, -.60), (.10, -.50), (.36, -.42), (.52, -.20), (.54, -.12), (.46, -.12), (0, -.20)], "laiton", 12, None, .02), tour([(.46, .18), (.54, .18), (.50, .30), (.30, .52), (.14, .62), (.12, .74), (0, .80)], "laiton", 12, None, .02)]
    for k in range(6):
        x, y = cs(.49, 60 * k + 30)
        e.append(tube([(x, y, -.16), (x * 1.10, y * 1.10, .02), (x, y, .22)], .045, "os", 8))
    e.append(pose(cristal(.46, .30, charge("or", VIF)), (0, 0, -.20)))
    pose(e, (-.34, 0, -.36), (0, 34, 0), 1.12)
    for s in (-1, 1):
        x, z = -.34 + s * .42, -.10 - s * .30
        chaine([(x, -.1, z), (.36 + s * .06, -.08, .52 - s * .05), (.98, 0, 1.06)], .085, .026, "acier")
    pose(anneau(.17, ((-.04, -.05), (.04, -.05), (.04, .05), (-.04, .05)), "laiton", bord=.012), (1.04, 0, 1.14))
    lueur((-.3, -.7, -.3), "or", 6)


@carte("unique_garde", "or", lambda T, A: [T.traine([(.02, .10), (.14, .22), A["choc"][0]], 70, 14)], lambda T, A: [T.etincelles(A["choc"][0], 34, .34, vers=220, ouvert=2.2, gros=1.3)], focale=34, remplit=.92)
def _():
    # Le bouclier rond pivote : le coup glisse sur sa bordure
    r = .92
    b = []
    for k in range(7):
        x = -.78 + .26 * k
        h = math.sqrt(max(.86 ** 2 - x * x, .02))
        b.append(plaque([(x - .125, -h), (x + .125, -h), (x + .125, h), (x - .125, h)], .12, "bois", .03, 1))
    b.append(anneau(r, ((-.10, -.13), (.09, -.13), (.09, .10), (-.10, .10)), "laiton", bord=.03, use=.012))
    b += rivets(r, 12, -.15, .05, "acier")
    b.append(pose(tour([(.36, 0), (.38, .05), (.28, .16), (.14, .26), (0, .40)], "acier", 10, None, .02), (0, -.06, 0), (90, 0, 0)))
    for a in (45, 135, 225, 315):
        x, z = cs(.58, a)
        b.append(pose(plaque([(-.07, -.26), (.07, -.26), (.03, .26), (-.03, .26)], .08, "laiton", .02, 0), (x, -.09, z), (0, 90 - a, 0)))
    ancre("choc", (-r * .72, -.16, r * .70), b[7])
    b.append(pose(boule(.13, charge("or", VIF), facettes=True, sub=2), (-r * .70, -.16, r * .68)))
    pose(b, (.10, .10, -.08), (10, -14, -40), 1.05)
    lueur((-.8, -1.0, .8), "or", 7)


@carte("unique_coeur", "or", lambda T, A: [T.fumee((.5, .52), .46)], lambda T, A: [T.etincelles((.5, .46), 22, .40, vers=-60, ouvert=1.8)], remplit=.88)
def _():
    # Un cœur d'obsidienne brisé, ressoudé et serti d'or : la soudure est plus forte que la pierre
    fente = [(.30, .66), (.10, .40), (.20, .16), (-.10, -.06), (.02, -.34), (-.16, -.58), (-.10, -.98)]
    g = fente[::-1] + [(.12, .56), (-.10, .46), (-.32, .66), (-.62, .62), (-.86, .34), (-.84, -.06), (-.58, -.46)]
    d = fente + [(.22, -.72), (.60, -.34), (.86, .06), (.86, .42), (.64, .70)]
    p = [pose(plaque(g, .62, "obsidienne", .16, 0, grave=False), (-.055, 0, 0)), pose(plaque(d[::-1], .62, "obsidienne", .16, 0, grave=False), (.055, -.03, .03))]
    tout = [(-.10, -.98)] + [(-.58, -.46), (-.84, -.06), (-.86, .34), (-.62, .62), (-.32, .66), (-.10, .46), (.12, .56), (.30, .66), (.64, .70), (.86, .42), (.86, .06), (.60, -.34), (.22, -.72)]
    f = S.arrondi([(x * 1.13 + .0, (z + .1) * 1.11 - .1) for x, z in tout])
    p.append(plaque(f, .34, "laiton", .06, 0))  # le liseré : une vraie monture, derrière et autour
    for k in range(0, len(f), 5):
        x, z = f[k]
        p.append(pose(boule(.050, "laiton"), (x * .965, -.19, (z + .1) * .965 - .1)))
    larg = [.035, .06, .085, .12, .075, .06, .03]
    joint = [(x - w, z) for (x, z), w in zip(fente, larg)] + [(x + w, z) for (x, z), w in list(zip(fente, larg))[::-1]]
    p.append(plaque(joint, .68, charge("or", VIF), .02, 0))
    for pts in ([(-.06, -.33, -.06), (-.34, -.34, .02), (-.52, -.31, .24)], [(.18, -.36, .16), (.40, -.36, .02), (.62, -.33, .10)], [(-.02, -.33, -.36), (-.22, -.33, -.44)]):
        p.append(tube(pts, .036, charge("or", 5), 6, [1.2, .9, .3]))
    pose(p, (0, 0, .06), (4, 8, -30))
    lueur((0, -1.0, 0), "or", 4)


@carte("unique_eclat", "or", lambda T, A: [T.fumee((.46, .58), .42), T.traine([(.06, .98), (.22, .80), (.42, .58)], 130, 22)], lambda T, A: [T.etincelles((.72, .24), 18, .30, vers=-45, ouvert=1.6)], focale=40, remplit=.94)
def _():
    # L'éclat crève la roche
    pose(cristal(2.05, .62, charge("or", 6.5), 6, .16), (-.52, -.10, -.60), (18, 42, 0))
    for x, z, a, l, w in ((-.62, -.34, -14, .95, .30), (.02, -.72, 74, .90, .28), (-.90, -.50, -48, .60, .22)):
        pose(cristal(l, w, "verre", 6, .2), (x, .05, z), (8, a, 0))
    for x, y, z, a, t in ((-.95, -.15, -.80, -16, 1.0), (-.48, -.45, -.98, 6, 1.15), (.06, -.25, -1.0, 18, 1.0), (-.70, .25, -.66, -30, .9)):
        pose(plaque([(-.34, -.18), (.30, -.22), (.36, .06), (.10, .20), (-.26, .16)], .60, "pierre", .05, 2), (x, y, z), (0, a, S.R.uniform(-20, 20)), t)
    lueur((-.2, -.8, -.4), "or", 6)


@carte("unique_serment", "or", lambda T, A: [T.fumee((.5, .54), .36)], lambda T, A: [T.etincelles((.5, .54), 26, .32)], focale=34, remplit=.92)
def _():
    # Deux anneaux, l'os et l'acier, pris l'un dans l'autre : l'or les soude pour toujours
    c = ((-.13, -.16), (.10, -.18), (.15, .0), (.10, .18), (-.13, .16))
    a = [anneau(.62, c, "os", bord=.03, use=.012)] + [pose(bloc(.05, .05, .24, "sombre", .01), (cs(.62, k)[0], -.19, cs(.62, k)[1]), (0, 90 - k, 0)) for k in range(20, 380, 30)]
    b = [anneau(.62, c, "acier", bord=.03, use=.012)] + [rivet((cs(.62, k)[0], -.19, cs(.62, k)[1]), .05, "laiton") for k in range(0, 360, 30)]
    pose(a, (-.36, -.15, -.32), (22, 0, 30), 1.05)
    pose(b, (.34, .20, .32), (-34, 0, -26), 1.05)
    boule(.17, charge("or", VIF), facettes=True, sub=2).location = (.06, -.40, .02)
    lueur((.0, -.9, .1), "or", 8)


# --- Cartes reprises ---------------------------------------------------------------------------------------------------------------------

@carte("crescent_count_epique", "feu", lambda T, A: [T.traine([(1.0, .30 + .30 * k), (.80, .26 + .27 * k), (.60 - .08 * k, .24 + .24 * k)], 90, 16) for k in range(3)], lambda T, A: [T.etincelles((.20, .62), 16, .28, vers=170, ouvert=1.6)], focale=40, remplit=.94)
def _():
    # Trois lunes d'obsidienne en volée, la nouvelle en tête
    pose(croissant(.62, 2.5), (.62, .80, .92), (0, -28, -16))
    pose(croissant(.74, 3), (.30, .20, .28), (0, -28, -16))
    pose(croissant(.90, 8), (-.22, -.60, -.52), (0, -28, -16))


@carte("crescent_count_epique~", "feu")
def _():
    # En petit, deux lunes suffisent : la seconde dit « encore une »
    for t, at in ((.72, (.46, .4, .44)), (1.0, (-.20, -.3, -.24))):
        dehors = [cs(.95, a) for a in range(75, 286, 15)]
        dedans, fil = [(x * .74 + .36, z * .80) for x, z in dehors], [(x * .84 + .10, z * .90) for x, z in dehors]
        pose([plaque(dehors + dedans[::-1], .20, "obsidienne", .04, 0, grave=False), plaque(dehors + fil[::-1], .26, charge("feu", 8), .01, 0)], at, (0, -28, 0), t)


@carte("lame_affutee", "canal", lambda T, A: [T.traine([(.92, .0), (.80, .14), (.68, .30)], 90, 16), T.fumee((.44, .44), .34)], lambda T, A: [T.etincelles((.44, .50), 22, .32, vers=-110, ouvert=1.8)], remplit=.90)
def _():
    # Catalyseur : un seul cristal tombe dans le creuset, tout réagit
    b = [tour([(0, -.62), (.34, -.60), (.60, -.34), (.72, .02), (.70, .26), (.80, .30), (.80, .40), (.66, .40), (.60, .28), (.60, .04), (0, -.10)], "obsidienne", 22, 40, .02), tour([(.70, -.10), (.78, -.09), (.79, .02), (.72, .03)], "laiton", 30, 30, .012),
         tour([(0, .16), (.62, .18), (0, .22)], charge("canal", 3.6), 26, 50)]
    for k in range(3):
        x, y = cs(1, 120 * k - 90)
        b.append(tube([(x * .74, y * .74, -.02), (x * .86, y * .86, -.40), (x * .66, y * .66, -.80), (x * .78, y * .78, -.98)], .085, "os", 8, [.6, 1.2, 1, .4]))
    pose(b, (-.22, 0, -.28), (16, -14, 0))
    pose(cristal(.72, .34, charge("canal", VIF)), (.42, -.10, .30), (0, 32, 0))
    for x, z, t in ((-.62, .42, .10), (-.26, .56, .13), (.10, .34, .08)):
        pose(goutte(t, "canal"), (x, -.3, z), (0, S.R.uniform(-30, 30), 0))
    lueur((-.1, -.6, .5), "canal", 7)


def _soufflet(n):
    pose(soufflet_de_face(3 if n == 1 else 5), (.22, .1, .22), (0, 38, -16), 1.0)
    boule(.17 if n == 1 else .24, charge("feu", VIF), facettes=True, sub=2).location = (-.72, -.12, -.86)
    ancre("b", (-.72, -.1, -.86))
    lueur((-.6, -.7, -.6), "feu", 8)


@carte("braise_pulses_add_rare", "feu", lambda T, A: [T.flammes((A["b"][0][0], A["b"][0][1] + .08), .28, .34, 9, -.2)], lambda T, A: [T.etincelles(A["b"][0], 16, .24, vers=200, ouvert=1.6)], remplit=.90)
def _():
    _soufflet(1)


@carte("braise_pulses_add_epique", "feu", lambda T, A: [T.fumee((.34, .60), .40)] + [f for k in (0, 1) for f in (T.traine([A["buse"][k], ((A["buse"][k][0] + A["b"][k][0]) / 2, (A["buse"][k][1] + A["b"][k][1]) / 2), A["b"][k]], 110, 20), T.flammes((A["b"][k][0], A["b"][k][1] + .10), .26, .36, 10, -.3))],
       lambda T, A: [T.etincelles(A["b"][k], 18, .22, vers=200, ouvert=2.0, gros=1.2) for k in (0, 1)], remplit=.92)
def _():
    # Deux souffles : deux tuyères, deux braises
    o = soufflet_de_face(5)
    S.bpy.context.view_layer.update()
    q = copie([o[-3]])
    for buse, s in ((o[-3], -1), (q[0], 1)):
        pose(buse, (0, 0, .56))
        pose(buse, (s * .15, 0, -.44), (0, -s * 22, 0), (1, 1, 1.1))
    pose(o + q, (.34, .1, .30), (0, 48, -14), .94)
    for x, z in ((-.80, -.16), (-.36, -.92)):
        boule(.17, charge("feu", VIF), facettes=True, sub=2).location = (x, -.12, z)
        ancre("b", (x, -.1, z))
    ancre("buse", (-.42, -.1, -.02))
    ancre("buse", (-.12, -.1, -.46))
    lueur((-.6, -.7, -.5), "feu", 8)


@carte("sabots_foudre", "foudre", lambda T, A: [T.fumee((.5, .84), .40)], lambda T, A: [T.etincelles((.5, .84), 30, .44, vers=-90, ouvert=3.0, gros=1.2), T.eclair((.5, .85), (.02, .72), 11, 3), T.eclair((.5, .85), (.98, .72), 11, 3)], remplit=.92)
def _():
    # Le fer frappe la dalle de face : l'étincelle part au sol
    dehors = [(x * .90, z * 1.02) for x, z in (cs(.80, a) for a in range(-14, 195, 8))]
    dedans = [(x * .90, z * 1.02) for x, z in (cs(.46, a) for a in range(194, -15, -8))]
    c = [(.62, -.74), (.76, -.60)] + dehors + [(-.76, -.60), (-.62, -.74), (-.36, -.74), (-.38, -.56)] + dedans + [(.38, -.56), (.36, -.74)]
    g = [(x * .90, z * 1.02) for x, z in (cs(.665, a) for a in range(-12, 193, 8))]
    k = [(x * .90, z * 1.02) for x, z in (cs(.595, a) for a in range(192, -13, -8))]
    h = [plaque(c[::-1], .26, "acier", .05, 0), plaque(([(.60, -.56)] + g + [(-.60, -.56), (-.54, -.56)] + k + [(.54, -.56)])[::-1], .28, "sombre", .006, 0)]
    for s in (-1, 1):
        for x, z, a in ((.60, -.30, 0), (.575, .06, 0), (.44, .44, -40)):
            h.append(pose(bloc(.11, .10, .14, "laiton", .02), (s * x, -.13, z), (0, s * a, 0)))
    pose(h, (0, 0, .22), (6, 0, 14), 1.02)
    for x, z, a in ((-.66, -.80, -7), (.02, -.86, 2), (.68, -.80, 8)):
        pose(plaque([(-.36, -.14), (.33, -.13), (.35, .07), (.05, .11), (-.34, .08)], .7, "pierre", .03, 2), (x, .05, z), (0, a, 0))
    pose(boule(.16, charge("foudre", VIF), (1.5, 1, .8), True, 2), (0, -.36, -.62))
    lueur((0, -.9, -.4), "foudre", 9)


@carte("relais_foule", "seve", lambda T, A: [T.fumee((.42, .56), .40)], lambda T, A: [T.etincelles((.36, .56), 18, .28, vers=-90, ouvert=2.2)], remplit=.92)
def _():
    # Une coupe se verse dans l'autre : la vie passe
    pose(calice("acier"), (.52, 0, .52), (0, -112, 0), .92)
    pose(calice("os"), (-.42, -.1, -.52), (12, 8, 0), 1.0)
    tube([(.10, -.18, .62), (-.12, -.22, .54), (-.30, -.22, .24), (-.38, -.20, -.18)], .085, charge("seve", VIF), 10, [.8, 1.2, 1.0, .7])
    for x, z, t in ((-.66, .10, .07), (-.08, .04, .06), (-.74, .30, .05)):
        pose(goutte(t, "seve"), (x, -.3, z))
    lueur((-.2, -.7, .2), "seve", 6)


@carte("cape_fumee", "froid", lambda T, A: [T.fumee((.60, .72), .50), T.traine([(.40, .56), (.60, .74), (.80, .84), (1.0, .82)], 260, 30)], lambda T, A: [T.traine([(.30, .96), (.56, .88), (.92, .94)], 120, 16)], remplit=.94)
def _():
    # Une cape debout, vide, qui part en fumée par le bas
    r = ((0, .02), (.07, .24), (.18, .40), (.30, .38), (.38, .30), (.48, .56), (.66, .70), (1, 1.02))
    dents = [(0, .0)]  # l'ourlet : des lambeaux en pointe, longs et courts
    while dents[-1][0] < 1:
        u, l = dents[-1]
        dents.append((min(u + S.R.uniform(.022, .050), 1), S.R.uniform(.12, .30) if l < .08 else S.R.uniform(0, .06)))
    def ourlet(u):
        i = next(i for i in range(1, len(dents)) if u <= dents[i][0] + 1e-9)
        (u0, l0), (u1, l1) = dents[i - 1], dents[i]
        return 1 - (l0 + (l1 - l0) * (u - u0) / max(u1 - u0, 1e-6))
    def f(u, t):
        t = t if t < .55 else .55 + (t - .55) / .45 * (ourlet(u) - .55)
        k = next(i for i in range(1, len(r)) if t <= r[i][0] + 1e-6)
        (t0, r0), (t1, r1) = r[k - 1], r[k]
        w = (t - t0) / (t1 - t0)
        w = w * w * (3 - 2 * w)
        ouvre = 62 if t < .30 else 62 - 50 * min((t - .30) / .08, 1) + 60 * max(0, t - .46) ** 1.2
        a = math.radians(-90 + ouvre + (360 - 2 * ouvre) * u)
        q = (r0 + (r1 - r0) * w) * (1 + .13 * math.sin(11 * a + 2 * t) * max(0, t - .40) * 1.6)
        return q * math.cos(a) + .55 * max(0, t - .45) ** 1.6, q * .72 * math.sin(a) + .10 * (t < .3), 1.05 - 2.05 * t + .10 * math.sin(5 * a) * max(0, t - .7)
    drape(260, 80, f, "drap")
    boule(.30, "sombre", (1, .7, 1.1)).location = (0, .12, .58)
    for s in (-1, 1):
        pose(plaque([(-.09, .02), (0, .05), (.08, -.02), (0, -.04)], .03, charge("froid", VIF), .003, 0), (s * .11, -.24, .60), (0, s * 16, 0), 1.15)
    pose(boule(.10, "laiton", (1, .6, 1)), (0, -.30, .26))
    lueur((0, -.7, .55), "froid", 1.5)


@carte("guard_armor_add_rare", "faille", lambda T, A: [T.traine([(.02, .16), (.18, .26), (.36, .36)], 80, 14)], lambda T, A: [T.etincelles((.47, .30), 14, .26, vers=200, ouvert=2)], focale=44, remplit=.90)
def _():
    pose(pavois(1), (0, 0, 0), (0, 10, 24))


@carte("guard_armor_add_epique", "faille", lambda T, A: [T.fumee((.5, .5), .44), T.traine([(.02, .10), (.18, .22), (.36, .36)], 120, 20)], lambda T, A: [T.etincelles((.47, .70), 26, .38, gros=1.2), T.eclair((.47, .68), (.95, .92), 9, 3)], focale=44, remplit=.92)
def _():
    pose(pavois(3), (0, 0, 0), (0, 10, 24))


def _longue(l):
    """L'épée du Fantassin et la lame d'énergie qui la prolonge, plus larges que nature : elles se lisent à 32 px."""
    x, z = math.sin(math.radians(42)), math.cos(math.radians(42))
    pose(epee(1.35), (-.40, 0, -.46), (0, 42, 18), (2.3, 2.0, 1.0))
    pose(lame(l, .36, .12, charge("lame", 6), 0, .55, gorge=False), (-.40 + x * .50, .02, -.46 + z * .50), (0, 42, 18))
    ancre("bout", (-.40 + x * (.50 + l), 0, -.46 + z * (.50 + l)))
    ancre("joint", (-.40 + x * .54, -.1, -.46 + z * .54))


@carte("sword_reach_mult_rare", "lame", lambda T, A: [T.traine(arc((.20, .84), .62, -100, -48), 70, 14)], lambda T, A: [T.etincelles(A["joint"][0], 12, .22)], remplit=.90)
def _():
    _longue(.70)


@carte("sword_reach_mult_epique", "lame", lambda T, A: [T.fumee(A["bout"][0], .30), T.traine(arc((.18, .84), .78, -100, -48), 130, 24)], lambda T, A: [T.eclair(A["joint"][0], A["bout"][0], 9, 4, .16), T.etincelles(A["bout"][0], 22, .28)], remplit=.92)
def _():
    _longue(1.30)


@carte("tranchant_de_retour", "lame", lambda T, A: [T.traine([(.60, .10), (.94, .04), (.98, .36), (.76, .52), (.50, .60)], 170, 34)], lambda T, A: [T.etincelles((.36, .62), 18, .30, vers=150, ouvert=1.8)], focale=32, remplit=.88)
def _():
    pose(croix(1.8), (0, 0, 0), (-22, 20, -30))


# --- Recharge : le givre, sans éclair ---------------------------------------------------------------------------------------------------------

@carte("recharge", "froid", lambda T, A: [T.fumee((.64, .34), .34)], lambda T, A: [T.etincelles((.70, .28), 12, .26, vers=-45, ouvert=1.6)], remplit=.90)
def _():
    # Le cadran de fer : le quart déjà rechargé est pris dans la glace
    p = [anneau(.86, ((-.13, -.12), (.08, -.16), (.13, -.08), (.13, .12), (-.13, .12)), "fer", bord=.03, use=.01), pose(tour([(0, 0), (.76, 0), (.76, .05), (0, .05)], "sombre", 40), (0, .10, 0), (90, 0, 0))]
    for k in range(12):
        x, z = cs(1.02, 30 * k)
        p.append(pose(plaque([(-.11, -.08), (.11, -.08), (.07, .12), (-.07, .12)], .22, "fer", .025, 0), (x, 0, z), (0, 90 - 30 * k, 0)))
        if k % 3 or k > 3:
            x, z = cs(.60, 30 * k)
            p.append(pose(bloc(.05, .05, .20 if k % 3 == 0 else .12, "laiton", .01), (x, -.02, z), (0, 90 - 30 * k, 0)))
    pose(plaque([(0, 0)] + [cs(.72, a) for a in range(90, -1, -9)], .10, "givre", .03, 2), (0, -.02, 0))
    for a, r, l in ((12, .52, .40), (30, .74, .62), (46, .60, .80), (62, .76, .56), (80, .50, .44), (45, .34, .40)):
        x, z = cs(r, a)
        pose(cristal(l, l * .36, charge("froid", 7) if a == 46 else "givre", 6, .2), (x * .8, -.10, z * .8), (26, 90 - a, 0))
    pose(plaque([(-.07, -.20), (.07, -.20), (.10, .34), (0, .72), (-.10, .34)], .08, "acier", .02, 0), (0, -.24, 0), (0, 0, 0))
    rivet((0, -.28, 0), .13, "laiton")


@carte("recharge_rare", "froid", lambda T, A: [T.fumee((.66, .34), .34)], lambda T, A: [T.etincelles((.74, .26), 12, .26, vers=-45, ouvert=1.6)], remplit=.90)
def _():
    # Le ressort de montre se retend ; le givre qui l'arrêtait éclate au bord
    anneau(.86, ((-.12, -.18), (.08, -.18), (.12, -.10), (.12, .14), (-.12, .14)), "laiton", use=.008)
    pts = []
    for k in range(110):
        t = k / 109
        x, z = cs(.68 - .50 * t ** .85, 360 * 2.4 * t)
        pts.append((x, 0, z))
    for y in (-.10, .0):
        tube([(x, y, z) for x, _, z in pts], .055, "acier", 6, lisse=False)
    pose(tour([(0, 0), (.18, 0), (.18, .16), (.11, .20), (.11, .30), (0, .30)], "obsidienne", 8, None, .02), (0, .06, 0), (90, 0, 0))
    givre((.52, -.16, .50), 7, .42, 8)
    givre((-.62, -.10, -.56), 4, .24)
    lueur((.6, -.7, .6), "froid", 4)


@carte("recharge_super_rare", "froid", lambda T, A: [T.traine(arc((.5, .5), .44, 150, 235), 60, 14), T.traine(arc((.5, .5), .44, -30, 55), 60, 14)], lambda T, A: [T.etincelles((.5, .5), 12, .44, depart=.34)], remplit=.92)
def _():
    # Sursaut : le sablier se retourne, la glace casse à ses pieds
    pose(sablier("froid", .85, "obsidienne"), tourne=(8, 36, 10))
    givre((-.62, -.30, -.62), 5, .34)
    givre((.40, -.30, .82), 5, .30)


@carte("recharge_epique", "froid", lambda T, A: [T.traine([(.94, .02), (.80, .24), (.64, .48)], 150, 24), T.fumee((.40, .82), .36)], lambda T, A: [T.etincelles((.34, .84), 26, .36, vers=-110, ouvert=2.6, gros=1.2)], remplit=.92)
def _():
    # Arrivée fracassante : la botte retombe, la glace jaillit de part et d'autre
    pose(botte("cuir"), (.22, -.05, -.30), (0, -16, -18), 1.10)
    for x, z, a, l in ((-.98, -.62, -52, .62), (-.70, -.70, -28, .86), (-.36, -.86, -10, .50), (.52, -.80, 24, .62), (.84, -.70, 46, .86), (1.02, -.62, 66, .52)):
        pose(cristal(l, l * .34, charge("froid", 7) if a == -28 else "givre", 6, .15), (x, -.12, z), (10, a, 0))
    pose(plaque([(-1.0, -.10), (.98, -.12), (.86, .06), (.3, .10), (-.4, .08), (-.9, .06)], .6, "givre", .04, 3), (0, .05, -.86))


# --- Couleurs neutres : ni le rouge du corps à corps, ni l'orange du feu ------------------------------------------------------------------------------

@carte("pari_combat", "ivoire", lambda T, A: [T.traine([(1.0, .06), (.82, .18), (.62, .38)], 130, 20)], lambda T, A: [T.etincelles((.30, .82), 14, .30, vers=-120, ouvert=2)], focale=36, remplit=.92)
def _():
    # Deux dés d'os lancés sur nous ; un seul point brille
    for n, (x, y, z, t, r) in enumerate(((-.36, -.45, -.34, .96, (24, 20, 36)), (.62, .70, .62, .80, (-26, 32, -30)))):
        d = [bloc(1, 1, 1, "os", .13)]
        for u, v in ((-.25, -.25), (.25, .25), (-.25, .25), (.25, -.25), (0, 0)):
            d.append(pose(boule(.105, charge("ivoire", VIF) if n == 0 and u == 0 else "sombre", sub=2), (u, -.49, v), (0, 0, 0), (1, .35, 1)))
        for u, v in ((-.24, -.24), (0, 0), (.24, .24)):
            d.append(pose(boule(.105, "sombre", sub=2), (u, v, .49), (0, 0, 0), (1, 1, .35)))
            d.append(pose(boule(.105, "sombre", sub=2), (.49, u, v), (0, 0, 0), (.35, 1, 1)))
            d.append(pose(boule(.105, "sombre", sub=2), (-.49, u, v), (0, 0, 0), (.35, 1, 1)))
        pose(d, (x, y, z), r, t)


@carte("mut_t_lecons", "ivoire", lambda T, A: [T.fumee((.44, .58), .30)], lambda T, A: [T.etincelles((.44, .60), 14, .26, vers=-90, ouvert=2)], remplit=.92)
def _():
    # La lame plantée dans le livre : ils ont tout appris
    l = [plaque([(-.78, -.14), (.78, -.14), (.78, .14), (-.78, .14)], 1.0, "os", .02, 1)]
    l += [pose(plaque([(-.88, -.05), (.88, -.05), (.88, .05), (-.88, .05)], 1.14, "cuir", .02, 1), (0, 0, z)) for z in (-.19, .19)]
    l.append(pose(bloc(.12, 1.14, .46, "cuir", .05), (-.88, 0, 0)))
    l += [pose(bloc(.26, .22, .14, "laiton", .02), (x, y, .20)) for x in (-.72, .72) for y in (-.5, .5)]
    pose(l, (0, 0, -.52), (24, 0, 22))
    pose([lame(1.05, .30, .10, "acier")] + poignee(.38, .52, "laiton", .06), (.40, -.18, .72), (0, 196, 14))
    pose(plaque([(-.24, -.02), (.04, .03), (.26, .0), (.06, -.05)], .06, charge("ivoire", VIF), .006, 0), (.08, -.30, -.27), (-30, 0, 10))
    lueur((.1, -.6, -.1), "ivoire", 4)


@carte("mut_poids_lourds", "acier", lambda T, A: [T.traine([(.5, .0), (.5, .16), (.5, .32)], 200, 20), T.fumee((.5, .88), .36, .5)], lambda T, A: [T.etincelles((.5, .88), 22, .42, vers=-90, ouvert=2.8)], remplit=.90)
def _():
    # Le poids tombe, la dalle cède
    pose(poids(), (0, 0, .10), (0, 10, 12), 1.15)
    pose(plaque([(-.16, .16), (.16, .16), (.10, -.18), (-.10, -.18)], .06, "laiton", .015, 0), (.02, -.80, .0), (-8, 10, 8))
    for x, y, z, a, t in ((-.84, -.1, -.74, 32, 1.0), (-.36, -.35, -.86, 10, 1.05), (.32, -.35, -.86, -10, 1.05), (.84, -.1, -.74, -34, 1.0)):
        pose(plaque([(-.34, -.11), (.30, -.13), (.36, .06), (.06, .13), (-.30, .09)], .55, "pierre", .03, 2), (x, y, z), (0, a, 0), t)


@carte("mut_t_derniere_chance", "ivoire", lambda T, A: [T.fumee((.5, .5), .30)], lambda T, A: [T.etincelles((.40, .92), 10, .20, vers=90, ouvert=1.6)], remplit=.92)
def _():
    # Trois fioles : deux ont claqué, il reste une goutte de lumière dans la dernière
    pose(flacon(.33, 1.20, "ivoire"), (-.10, -.25, -.06), (0, 16, 0), 1.12)
    for s, z in ((-1, -.34), (1, .26)):
        f = [tour([(0, .47), (.14, .47), (.15, .57), (0, .62)], "laiton", 12, 30, .01), tour([(.26, .0), (.27, .18), (.15, .38), (.12, .50)], "verre", 18, 40)]
        for k in range(6):
            x, y = cs(.25, 60 * k)
            f.append(pose(plaque([(-.12, 0), (.12, 0), (.02, -.24 - .10 * (k % 2))], .03, "verre", .004, 0), (x, y, .02), (0, 0, 60 * k + 90)))
        pose(f, (s * .72, .1, z), (0, s * 24, 0), 1.15)


@carte("mut_double_boss", "ivoire", lambda T, A: [T.fumee((.5, .5), .48)], lambda T, A: [T.etincelles((.36, .60), 14, .34, vers=-90, ouvert=2.4)], focale=40, remplit=.94)
def _():
    # Deux maîtres : le second sort de derrière le premier
    pose(heaume("ivoire", .80, "obsidienne", 3), (.56, .70, .42), (0, 10, 22), .98)
    pose(heaume("ivoire", .80, "fer", 8), (-.34, -.35, -.22), (0, -8, -20), 1.02)


@carte("mut_t_sans_repit", "acier", lambda T, A: [T.traine([(.0, .30), (.24, .18), (.52, .22)], 120, 18)], lambda T, A: [T.traine([(.60, .56), (.78, .68), (.94, .92)], 80, 14), T.etincelles((.62, .58), 22, .32, vers=40, ouvert=1.6)], remplit=.92)
def _():
    # Le sablier couché, brisé : plus de pause entre les vagues
    pose(sablier("acier", .30, "bois"), (-.05, 0, .05), (0, 62, 10), 1.02)
    for x, z, a, t in ((.40, -.22, 30, 1.6), (.62, -.02, 80, 1.3), (.18, -.52, 10, 1.4), (.70, -.46, 140, 1.1)):
        pose(plaque([(-.08, -.07), (.10, -.05), (.02, .14)], .03, "verre", .004, 0), (x, -.5, z), (10, a, 0), t)


# --- Pièces de kit : l'arme du héros au moment où elle sert -------------------------------------------------------------------------------------------

@carte("fantassin_attack", "lame", lambda T, A: [T.traine(arc((.40, .66), r, a, b), l, n) for r, a, b, l, n in ((.36, 190, 300, 60, 12), (.46, 205, 325, 80, 16), (.58, 215, 350, 130, 26))], lambda T, A: [T.etincelles((.84, .40), 18, .26, vers=30, ouvert=1.6)], focale=38, remplit=.80)
def _():
    # Trois coups en arc, le dernier plus large
    pose(epee(2.0), (0, 0, 0), (24, 62, 14), (1.9, 1.8, 1.0))


@carte("fantassin_skill", "lame", lambda T, A: [T.traine([(.98, .16), (.76, .20), (.52, .40), (.38, .58)], 150, 28), T.traine([(.96, .30), (.80, .40), (.60, .60)], 60, 12)], lambda T, A: [T.etincelles((.32, .62), 16, .26, vers=150, ouvert=1.8)], focale=30, remplit=.84)
def _():
    pose(croix(1.8), (0, 0, 0), (26, 40, 34))


@carte("fantassin_passive", "lame", lambda T, A: [T.fumee((.36, .5), .42)], lambda T, A: [T.etincelles((.24, .5), 24, .34, vers=180, ouvert=2.6)], focale=44, remplit=.90)
def _():
    # L'Emprise broyée dans le poing
    pose(poing("lame", "fer", 9), (.16, 0, 0), (0, -26, -18), 1.02)
    for x, z, a, t in ((-.92, .02, 80, 1.0), (-.80, .52, 140, .8), (-.86, -.42, 30, .85)):
        pose(plaque([(-.10, -.10), (.12, -.07), (.03, .24)], .06, charge("lame", 5), .01, 0), (x, -.3, z), (10, a, 0), t)
    lueur((-.8, -.6, 0), "lame", 5)


@carte("fantassin_ultimate", "lame", lambda T, A: [T.fumee((.5, .5), .36)], lambda T, A: [T.etincelles((.5, .5), 18, .48, depart=.40)], remplit=.96)
def _():
    # Huit lames d'énergie en étoile autour de l'épée plantée
    for k in range(8):
        x, z = cs(.46, 45 * k + 22)
        pose(lame(.66, .26, .09, charge("lame", 4.5), 0, .6, gorge=False), (x, .15, z), (0, 90 - 45 * k - 22, 0))
    pose(epee(1.25), (0, -.3, .04), (0, 180, 10), (2.3, 2, 1.0))
    lueur((0, -.4, 0), "lame", 5)


@carte("breche_attack", "faille", lambda T, A: [T.fumee((.5, .5), .36), T.traine([(.0, .50), (.12, .50), (.26, .50)], 200, 20), T.traine([(1.0, .50), (.88, .50), (.74, .50)], 200, 20)], lambda T, A: [T.etincelles((.5, .5), 32, .40, gros=1.25)], remplit=.92)
def _():
    # Les deux remparts se referment, l'impact au milieu
    r = rempart(1.75)
    pose(copie(r), (.46, 0, 0), (0, 0, -12))
    for o in copie(r):
        o.matrix_world = S.Matrix.Translation((-.46, 0, 0)) @ S.Matrix.Rotation(math.radians(12), 4, "Z") @ S.Matrix.Diagonal((-1, 1, 1, 1)) @ o.matrix_world
    for o in r:
        S.bpy.data.objects.remove(o)
    cristal(.70, .22, charge("faille", VIF)).location = (0, -.30, -.12)
    lueur((0, -.8, .1), "faille", 9)


@carte("breche_skill", "faille", lambda T, A: [T.fumee((.5, .5), .44)], lambda T, A: [T.etincelles((.5, .46), 14, .34)], remplit=.92)
def _():
    # L'arche fermée en garde : ce qu'elle encaisse s'accumule dedans
    for s in (-1, 1):
        p = [plaque([(s * .03, -.92), (s * .60, -.92), (s * .72, -.20), (s * .66, .46), (s * .36, .92), (s * .03, 1.02)][::s], .34, "pierre", .07, 2)]
        for z in (-.62, -.05, .52):
            p.append(pose(bloc(.62, .46, .12, "sombre", .03), (s * .34, 0, z)))
            p.append(rivet((s * .52, -.26, z), .055, "laiton"))
        pose(p, (s * .02, 0, 0), (0, 0, s * 20))
    plaque([(-.09, -.80), (.09, -.80), (.13, -.1), (.07, .84), (-.07, .84), (-.13, -.1)], .20, charge("faille", VIF), .02, 0).location = (0, -.10, 0)
    lueur((0, -.7, 0), "faille", 7)


@carte("breche_passive", "faille", lambda T, A: [T.fumee((.5, .5), .42)], lambda T, A: [T.etincelles((.5, .42), 14, .36, vers=-90, ouvert=2)], remplit=.90)
def _():
    # La cuirasse nourrit le poing : plus elle est lourde, plus le cœur brûle
    pose(cuirasse("faille", "pierre", 7, .035, False), tourne=(4, -8, 22))
    pose(cristal(.46, .34, charge("faille", VIF)), (-.04, -.42, .06), (0, -8, 0))
    lueur((0, -.9, .2), "faille", 6)


@carte("breche_ultimate", "faille", lambda T, A: [T.fumee((.5, .60), .48), T.flammes((.5, .72), .30, .62, 9)], lambda T, A: [T.etincelles((.5, .56), 30, .46, vers=-90, ouvert=2.2, gros=1.2)], remplit=.94)
def _():
    # Le séisme : la cour s'ouvre, les dalles se dressent
    for k in range(9):
        a = 360 * k / 9 + 14
        x, y = cs(.80, a)
        d = plaque([(-.30, -.10), (.28, -.14), (.34, .50 + S.R.uniform(-.1, .22)), (.02, .74 + S.R.uniform(-.1, .2)), (-.30, .46)], .20, "pierre", .05, 2)
        pose(d, (0, 0, 0), (-26, 0, 0))
        o = d
        o.matrix_world = S.Matrix.Translation((x, y * .62, -.50 + .16 * (y > 0))) @ S.Matrix.Rotation(math.radians(a + 90), 4, "Z") @ o.matrix_world
    pose(cristal(1.35, .46, charge("faille", VIF), 6, .1), (0, .05, -.55), (0, 8, 0))
    pose(cristal(.80, .30, charge("faille", 4), 6, .1), (-.30, -.05, -.55), (0, -20, 0))
    pose(cristal(.72, .28, charge("faille", 4), 6, .1), (.36, -.05, -.55), (0, 28, 0))
    lueur((0, -.3, -.2), "faille", 10)


@carte("severe_attack", "feu", lambda T, A: [T.traine([(1.0, .22), (.82, .30), (.60, .46)], 190, 34)], lambda T, A: [T.etincelles((.16, .62), 18, .26, vers=170, ouvert=1.6)], focale=32, remplit=.82)
def _():
    pose(croissant(1.0, 7), (0, 0, 0), (14, -34, -30))


@carte("severe_skill", "feu", lambda T, A: [T.flammes((.5, .62), .36, .56, 12), T.fumee((.5, .5), .36)], lambda T, A: [T.onde((.5, .66), r, 8, ecrase=.42, casse=.35) for r in (.30, .38, .46)] + [T.etincelles((.5, .56), 16, .36, vers=-90, ouvert=1.8)], remplit=.72)
def _():
    # Le sceau posé, ses trois pulsations
    pose(sceau(.66, crans=8), (0, 0, 0), (-58, 0, 0), 1.1)
    boule(.22, charge("feu", VIF), facettes=True, sub=2)
    lueur((0, -.2, .3), "feu", 9)


@carte("severe_passive", "feu", lambda T, A: [T.fumee((.5, .5), .34)], lambda T, A: [T.etincelles((.5, .48), 6, .20, vers=-90, ouvert=1)], remplit=.86)
def _():
    # Une braise qui dort dans sa coque : elle attend
    for k in range(5):
        a = 72 * k + 54
        x, y = cs(.30, a)
        pose(plaque([(-.40, -.62), (.0, -.86), (.40, -.62), (.52, -.05), (.24, .62), (0, .94), (-.24, .62), (-.52, -.05)], .16, "obsidienne", .06, 2), (x, y, 0), (0, 0, a + 90), 1.0)
    pose(cristal(.95, .62, charge("feu", 8)), (0, -.42, -.10))
    lueur((0, -.9, 0), "feu", 9)


@carte("severe_ultimate", "feu", lambda T, A: [T.flammes((.62, .60), .44, .56, 12, -.2), T.fumee((.55, .5), .42)] + [T.traine([(.60, .52), ((.60 + x) / 2, (.52 + y) / 2), (x, y)], 60, 12) for x, y in ((.10, .24), (.06, .56), (.20, .88))], lambda T, A: [T.etincelles((.40, .55), 22, .40, vers=180, ouvert=1.8)], focale=34, remplit=.92)
def _():
    # La couronne éclate en cône : ses pointes partent devant
    pose(couronne(.58, .56, 7, fissuree("obsidienne", "feu", 9, 1.7, .035)), (.50, .55, .02), (24, -30, 0), 1.15)
    for x, y, z, a, t in ((-.62, -.45, .62, 300, .95), (-.80, -.60, -.02, 270, 1.15), (-.52, -.40, -.62, 238, .95)):
        pose(plaque([(-.13, 0), (.12, .04), (.16, .34), (0, .82), (-.13, .38)], .15, fissuree("obsidienne", "feu", 10, 1.8, .04), .04, 1), (x + .35, y, z * .8), (0, a, 0), t)
    lueur((.3, -.2, .1), "feu", 9)


@carte("severe_ultimate~", "feu")
def _():
    # En petit : la couronne et ses trois pointes, sans rien d'autre
    pose(couronne(.52, .60, 5, "obsidienne"), (.40, .3, -.16), (20, -24, 0), 1.15)
    for x, z, a in ((-.42, .46, 302), (-.52, -.08, 270), (-.40, -.62, 238)):
        pose(plaque([(-.16, 0), (.16, 0), (.19, .30), (0, .74), (-.19, .30)], .18, charge("feu", 7), .03, 0), (x, -.2, z), (0, a, 0))


@carte("demain_9_attack", "faille", lambda T, A: [T.traine(arc((.80, .84), r, 170, 262), l, 14) for r, l in ((.40, 50), (.54, 70), (.70, 110))], lambda T, A: [T.etincelles((.18, .40), 24, .30, vers=200, ouvert=2)], focale=32, remplit=.82)
def _():
    # Le troisième coup de pied, talon haut
    pose(basket(1.75), (0, 0, 0), (0, 34, 30))


@carte("demain_9_skill", "faille", lambda T, A: [T.traine([(.92, .02), (.86, .30), (.62, .54), (.44, .70)], 130, 24), T.fumee((.36, .78), .32)], lambda T, A: [T.etincelles((.34, .78), 16, .26, vers=-90, ouvert=2)], remplit=.92)
def _():
    # L'appui posé : le cadran qui la ramènera
    pose(cadran(.80, "obsidienne", "faille", 12, (300, 60), 5), (-.30, 0, -.62), (-62, 0, 0), .84)
    pose(basket(1.25), (.34, -.05, .34), (0, -34, 20))
    lueur((-.3, -.3, -.2), "faille", 5)


@carte("demain_9_passive", "faille", lambda T, A: [T.fumee((.46, .56), .36)], lambda T, A: [T.etincelles((.62, .26), 14, .26, vers=-50, ouvert=1.4)], remplit=.92)
def _():
    # Temps volé : une réserve de verre au poignet, un cadran dessus
    f = [tour([(0, -.80), (.30, -.78), (.36, -.60), (.36, .42), (.24, .58), (.24, .70)], charge("faille", 4.5), 22, 40), tour([(0, .64), (.30, .64), (.32, .82), (.18, .92), (0, .92)], "laiton", 14, 30, .015), tour([(0, -.98), (.24, -.98), (.42, -.86), (.42, -.70), (.36, -.68)], "laiton", 14, 30, .015)]
    for k in range(4):
        x, y = cs(.40, 90 * k + 45)
        f.append(tube([(x, y, -.78), (x * 1.05, y * 1.05, 0), (x * .8, y * .8, .70)], .04, "acier", 8))
    f += pose(cadran(.80, "fer", "faille", 8, (20, 130), 4), (0, -.46, -.10), (0, 0, 0), .46)
    pose(f, tourne=(8, 32, 0), taille=1.05)


@carte("demain_9_ultimate", "faille", lambda T, A: [T.fumee((.5, .5), .46), T.traine([(.98, .30), (.74, .36), (.46, .56)], 120, 20)], lambda T, A: [T.eclair((.16, .80), (.50, .60), 8, 2), T.eclair((.50, .60), (.84, .36), 8, 2), T.etincelles((.18, .78), 20, .28)], remplit=.72, doubles=[(.17, -.13, .60), (.33, -.25, .34)])
def _():
    # Trois appuis, trois échos
    pose(basket(1.7), (0, 0, 0), (0, -16, 22))
    pose(cadran(.80, "fer", "faille", 8, (0, 120), 6), (-.40, -.05, -.72), (-66, 0, 0), .60)
