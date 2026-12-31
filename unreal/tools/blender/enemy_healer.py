"""Soigneur refait pour Unreal : le peseur de la fonderie, une balance qui marche. Pièces, squelette, clips et cartes neufs.

L'ancien était une robe grise : un cône, comme tout ce qu'on voit de dos dans une horde. Celui-ci se lit à son contour :
- un T : deux longues jambes de fer, un buste étroit et voûté, un mât, et un fléau de balance bien plus large que lui ;
- d'un côté pend un creuset où brûle une perle de nacre fondue (ce qu'il verse aux siens), de l'autre des poids de fonte
  et des morceaux de ceux qu'il n'a pas pu sauver ;
- il hale la chaîne du contrepoids : le creuset monte au-dessus de la horde, c'est l'annonce du soin, visible de loin et
  à interrompre ; puis il lâche tout, le creuset tombe et verse, la chaîne lui arrache les bras vers le haut.
Couleurs : cuivre vert-de-gris et laiton, toile d'amiante cendre, fer sombre, nacre vert pâle. Aucun rouge (réservé au
corps à corps), aucun vert acide (réservé aux tirs).

Usage :  python3 unreal/tools/blender/enemy_healer.py [--brut] [--forme A|B|C]
         --brut : sans cuisson (couleurs unies), écrit dans $BS_BRUT ou /tmp ; --forme : silhouettes comparées au concept.
Sortie : unreal/tools/props/enm_soigneur_jeu.glb (même nom que l'ancien modèle : l'asset Unreal est remplacé sur place).
Planches : unreal/tools/blender/healer_sheet.py.
"""
import math
import os
import random
import sys

import bpy
import bmesh  # noqa: E402  (fourni par bpy)
from mathutils import Matrix, Quaternion, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import enemy_trio as et  # noqa: E402  (matières cuites, tôles, poings)
from enemy_trio import around, be, chain, cloth, cyl, dome, drips, eb, fist, Foe, forge, loft, LOOK, mirror, pb, plaque, rbox, round_about, shell, sph_plate, sphere, strap, turned, weld, box, between  # noqa: E402
from boss_forge import band, gear  # noqa: E402

NAME = "enm_soigneur_jeu"
NACRE = (.860, 1.0, .960)     # blanc de perle : plus vert, il passait pour un Tireur dans la horde
LOOK_H = {
    "h_cuivre": dict(base=(.350, .520, .465), base2=(.400, .430, .345), rough=.50, metal=.62, dessous=((.80, .62, .40), .30, 1.0), eclat=.05, rouille=0, arete=1.25, coule=((.52, .76, .66), .80), grain="martele", relief=.0034),
    "h_laiton": dict(base=(.560, .455, .255), base2=(.400, .335, .195), rough=.40, metal=.85, dessous=((.84, .72, .44), .26, 1.0), eclat=.02, rouille=0, arete=1.15, coule=((.27, .40, .33), .60), grain="martele", relief=.0024),
    "h_fer": dict(base=(.245, .255, .275), base2=(.165, .172, .190), rough=.50, metal=.70, dessous=((.66, .69, .73), .32, 1.0), eclat=.03, rouille=.16, arete=1.25, coule=((.08, .075, .075), .3), grain="martele", relief=.0030),
    "h_fonte": dict(base=(.400, .400, .415), base2=(.285, .285, .300), rough=.62, metal=.50, dessous=((.62, .64, .67), .36, 1.0), eclat=.06, rouille=.30, arete=1.2, coule=((.13, .10, .09), .35), grain="coule_fonte", relief=.0046),
    "h_toile": dict(base=(.560, .545, .492), base2=(.430, .415, .370), rough=.94, metal=0, dessous=((.80, .78, .72), .96, 0), eclat=.08, rouille=0, arete=.45, coule=((.36, .33, .29), .45), grain="toile", relief=.0028),
    "h_cuir": dict(base=(.430, .365, .295), base2=(.290, .240, .195), rough=.66, metal=0, dessous=((.66, .56, .44), .84, 0), eclat=.07, rouille=0, arete=1.0, coule=((.13, .10, .08), .45), grain="cuir", relief=.0026),
    "h_creuset": dict(base=(.200, .205, .215), base2=(.120, .122, .130), rough=.72, metal=.25, dessous=((.44, .46, .46), .55, .4), eclat=.10, rouille=0, arete=.9, coule=((.60, .80, .72), .60), grain="coule_fonte", relief=.0050),
    "h_nacre": dict(base=(.480, .740, .640), base2=(.690, .820, .740), rough=.20, metal=0, dessous=((.42, .58, .52), .4, 0), eclat=.04, rouille=0, arete=.2, coule=((.92, .98, .92), .5), grain="emaille", relief=.0030),
}
LOOK.update(LOOK_H)
for _k, _v in LOOK_H.items():
    be.KINDS[_k] = (_v["base"], 0.0, 1.0)
    pb.SURF[_k] = (_v["rough"], _v["metal"], _k)
    pb.BUMP[_k] = _v["relief"]

# --- Repères du squelette (Z en haut, avant -Y, +X = sa gauche) --------------------------------------------------------
PIVOT = Vector((0, .15, 2.50))          # couteau de la balance
HOOK = Vector((-1.02, .15, 2.44))       # bout du fléau, côté creuset
POT = Vector((-1.02, .15, 1.93))        # cœur de la perle
WEIGHT = Vector((.80, .15, 2.45))       # bout du fléau, côté poids
ROPE = Vector((.44, .12, 2.47))         # départ de la chaîne de halage
GRIP = Vector((.235, -.37, 1.36))       # main haute (gauche) sur la chaîne
GRIP2 = GRIP + (GRIP - ROPE).normalized() * .20   # main basse (droite)
SHO_L, ELB_L = Vector((.255, -.06, 1.60)), Vector((.440, -.20, 1.33))
SHO_R, ELB_R = Vector((-.255, -.06, 1.60)), Vector((-.235, -.30, 1.225))
HIP, KNEE, ANKLE = Vector((.125, .05, 1.10)), Vector((.180, -.075, .60)), Vector((.208, .055, .085))


def side(v, s):
    return Vector((v.x * s, v.y, v.z))


BONES = [("root", (0, 0, 0), None), ("hips", (0, .05, 1.12), "root"), ("chest", (0, .06, 1.24), "hips"), ("head", (0, -.17, 1.70), "chest"), ("Slit", (0, -.43, 1.77), "head"),
         ("arm_l", SHO_L, "chest"), ("forearm_l", ELB_L, "arm_l"), ("arm_r", SHO_R, "chest"), ("forearm_r", ELB_R, "arm_r"),
         ("Staff", PIVOT, "chest"), ("Hook", HOOK, "Staff"), ("Lantern", POT, "Hook"), ("Pearl", (POT.x, POT.y, POT.z + .035), "Lantern"), ("Weight", WEIGHT, "Staff"), ("Rope", ROPE, "Staff"),
         ("robe_front", (0, -.10, 1.10), "hips"), ("robe_back", (0, .19, 1.12), "hips"),
         ("thigh_L", HIP, "hips"), ("shin_L", KNEE, "thigh_L"), ("foot_L", ANKLE, "shin_L"),
         ("thigh_R", side(HIP, -1), "hips"), ("shin_R", side(KNEE, -1), "thigh_R"), ("foot_R", side(ANKLE, -1), "shin_R")]


# --- Corps ------------------------------------------------------------------------------------------------------------

def legs(B):
    """Jambes de fer : cuisse bandée, genou à roulement, deux tringles et un patin de fonte qui bascule."""
    def leg(s):
        th, sn = ("thigh_L", "shin_L") if s > 0 else ("thigh_R", "shin_R")
        ft = "foot_L" if s > 0 else "foot_R"
        hip, knee, ank = side(HIP, s), side(KNEE, s), side(ANKLE, s)
        g, n = random.Random(5 + int(s)), 15   # cuissarde piquée, comme la veste : des boudins, jamais un tube
        rolls = [(.092 - .034 * (k / n) ** 1.4) * (1.06 if k % 2 else .97) * g.uniform(.93, 1.06) for k in range(n + 1)]
        loft(B, [hip.lerp(knee, k / n * .93) + Vector((0, 0, .05 * (1 - k / n))) for k in range(n + 1)], [(r, r * 1.07) for r in rolls], "h_toile", th, sides=22, res=2)
        strap(B, round_about(hip.lerp(knee, .40), .094, .100, 14, rot=(14, 0, 0)), .040, th, kind="h_cuir", buckle=9, res=1, up=(0, 0, 1))
        eb.wraps(B, hip.lerp(knee, .56), hip.lerp(knee, .80), .092, .080, 3, th, seed=31 + int(s), kind="h_cuir", flat=1.08)
        # attelle : deux lames de fer le long de la cuisse
        for e in (-1, 1):
            o = Vector((.084 * e, 0, 0))
            loft(B, [hip + o * 1.05 + Vector((0, 0, -.06)), hip.lerp(knee, .5) + o * .95, knee + o * .78], [(.012, .026), (.011, .023), (.013, .028)], "h_fer", th, sides=8, power=5, res=2)
        cyl(B, .062, .175, tuple(knee), "h_fer", sn, rot=(0, 90, 0), sides=18, bevel=.008)
        for e in (-1, 1):
            cyl(B, .040, .026, tuple(knee + Vector((.096 * e, 0, 0))), "h_laiton", sn, rot=(0, 90, 0), sides=14, bevel=.006)
        # genouillère étroite, pointée vers l'avant
        sph_plate(B, tuple(knee + Vector((0, -.008, .012))), (.088, .112, .130), (-172, -8), (-58, 66), .016, "h_cuivre", sn, nu=14, nv=9)
        dome(B, knee + Vector((0, -.122, .012)), (0, -1, 0), .022, "h_laiton", sn)
        # tibia : une tringle porteuse devant, un vérin de laiton derrière
        loft(B, [knee + Vector((0, -.012, -.03)), knee.lerp(ank, .35) + Vector((0, -.018, 0)), ank + Vector((0, -.010, .03))], [(.036, .044), (.030, .038), (.034, .038)], "h_fer", sn, sides=10, power=4, res=3)
        a, b = knee + Vector((0, .055, -.02)), ank + Vector((0, .050, .06))
        between(B, a, b, .015, "h_fer", sn, sides=10)
        between(B, a.lerp(b, .10), a.lerp(b, .58), .029, "h_laiton", sn, sides=14, bevel=.005)
        for t in (.10, .58):
            q = a.lerp(b, t)
            loft(B, [q - (b - a).normalized() * .012, q + (b - a).normalized() * .012], [.036, .036], "h_fer", sn, sides=14, bevel=.004)
        for t in (.70, .82):   # brides
            q = knee.lerp(ank, t)
            rbox(B, (.082, .112, .024), (q.x, q.y + .014, q.z), "h_fer", sn, power=5, sides=12)
        # patin : une semelle de fonte courbe, talon court, trois griffes d'appui
        cyl(B, .040, .125, tuple(ank + Vector((0, 0, .012))), "h_fer", ft, rot=(0, 90, 0), sides=14, bevel=.006)
        loft(B, [(ank.x, .175, .050), (ank.x, .105, .030), (ank.x, -.02, .026), (ank.x, -.150, .030), (ank.x, -.235, .052)], [(.064, .018), (.092, .026), (.108, .028), (.100, .026), (.060, .015)], "h_fonte", ft, sides=16, power=3.2, res=3, up=(0, 0, 1))
        loft(B, [(ank.x, .12, .060), (ank.x, .04, .085), (ank.x, -.07, .072), (ank.x, -.17, .052)], [(.036, .018), (.056, .038), (.054, .028), (.034, .012)], "h_fer", ft, sides=12, power=2.8, res=3, up=(0, 0, 1))
        for e in (-1, 1):
            dome(B, (ank.x + .052 * e, -.105, .060), (0, 0, 1), .014, "h_laiton", ft)
            dome(B, (ank.x + .052 * e, .070, .058), (0, 0, 1), .014, "h_laiton", ft)
    mirror(leg)
    # bassin : un berceau de fer où s'articulent les cuisses
    loft(B, [(0, .06, 1.03), (0, .06, 1.10), (0, .06, 1.19)], [(.125, .100), (.168, .125), (.152, .122)], "h_cuir", "hips", sides=20, res=3, power=2.6)
    cyl(B, .040, .36, (0, .05, 1.10), "h_fer", "hips", rot=(0, 90, 0), sides=16, bevel=.006)
    for s in (-1, 1):
        cyl(B, .066, .034, (.196 * s, .05, 1.10), "h_cuivre", "hips", rot=(0, 90, 0), sides=18, bevel=.007)
        dome(B, (.212 * s, .05, 1.10), (s, 0, 0), .026, "h_laiton", "hips")
    strap(B, [(math.cos(math.radians(a)) * .168, .06 + math.sin(math.radians(a)) * .150, 1.205 + .012 * math.sin(math.radians(3 * a))) for a in range(-90, 271, 15)], .058, "hips", kind="h_cuir", buckle=2, res=1, up=(0, -1, 0))


def torso(B):
    """Veste matelassée d'amiante, voûtée sous la charge ; joug de cuir au cou, corset de fer qui porte le mât."""
    core = [((0, .060, 1.18), .134, .110), ((0, .060, 1.30), .156, .122), ((0, .030, 1.43), .205, .145), ((0, -.020, 1.56), .222, .150), ((0, -.075, 1.655), .175, .125), ((0, -.110, 1.700), .095, .080)]

    def coat(u, v):
        k = v * (len(core) - 1)
        i = min(int(k), len(core) - 2)
        f = k - i
        c = Vector(core[i][0]).lerp(Vector(core[i + 1][0]), f)
        rx, ry = (core[i][q] + (core[i + 1][q] - core[i][q]) * f for q in (1, 2))
        a = 2 * math.pi * u
        roll = .013 * (abs(math.sin(math.pi * 8.5 * v)) - .5) + .006 * math.sin(5 * a + 9 * v)   # boudins piqués
        x, y = math.cos(a) * (rx + roll), math.sin(a) * (ry + roll)
        return (c.x + x, c.y + y * math.cos(.45 * v), c.z + y * math.sin(.45 * v))
    shell(B, coat, 36, 34, 0.0, "h_toile", "chest")
    # corset : montants de fer dans le dos, deux cercles
    for x in (-.085, .085):
        loft(B, [(x, .195, 1.20), (x, .200, 1.36), (x * .8, .170, 1.52), (x * .6, .150, 1.64)], [(.016, .011)] * 4, "h_fer", "chest", sides=8, power=5, res=3, up=(0, 1, 0))
    for z, y, rx, ry in ((1.275, .058, .172, .142), (1.40, .035, .212, .165)):
        strap(B, [(math.cos(math.radians(a)) * rx, y + math.sin(math.radians(a)) * ry, z + .03 * math.sin(math.radians(a))) for a in range(-90, 271, 15)], .042, "chest", kind="h_cuir", buckle=1 if z < 1.3 else 23, res=1, up=(0, -1, 0))
    # joug : le collier de trait qui porte tout, usé par les années
    ring = [(math.sin(a) * .222, -.045 + .02 * math.cos(a) - .135 * math.cos(a), 1.640 - .105 * math.cos(a) + .012 * math.sin(2 * a)) for a in (2 * math.pi * k / 24 for k in range(25))]
    loft(B, ring, [(.058 + .008 * math.cos(2 * math.pi * k / 24), .050) for k in range(25)], "h_cuir", "chest", sides=12, res=1, up=(0, 0, 1))
    for k in range(0, 24, 3):   # laçage
        p = Vector(ring[k])
        loft(B, round_about(p, .066, .058, 10, rot=(90, 0, -15 * k)), [.0075] * 11, "h_toile", "chest", sides=5)
    # attelles du joug : deux cornes de laiton
    for s in (-1, 1):
        loft(B, [(.10 * s, -.200, 1.535), (.215 * s, -.105, 1.625), (.235 * s, .025, 1.735), (.150 * s, .105, 1.830)], [(.018, .012), (.024, .015), (.022, .014), (.012, .010)], "h_laiton", "chest", sides=8, power=4, res=5)
        chain(B, [(.150 * s, .105, 1.830), (.030 * s, .150, 2.10)], "h_fer", "chest", link=.050, wire=.010, sides=(8, 4))
        # épaules : petites coques, la gauche porte une plaque de plus (c'est elle qui hale)
        sph_plate(B, tuple(side(SHO_L, s) + Vector((.012 * s, 0, .012))), (.118, .118, .112), (-105, 105) if s > 0 else (75, 285), (-14, 86), .014, "h_cuivre", "arm_l" if s > 0 else "arm_r", nu=16, nv=8, lip=.16)
    # mât : poutre de fer rivetée, pied dans un étrier au bas du dos
    loft(B, [(0, .245, 1.19), (0, .245, 1.45), (0, .205, 1.85), (0, .165, 2.25), (0, .150, 2.46)], [(.040, .034), (.044, .036), (.040, .033), (.034, .029), (.032, .028)], "h_fer", "chest", sides=12, power=5, res=3)
    for z, y in ((1.24, .245), (1.40, .245), (1.58, .235), (1.80, .212), (2.06, .186), (2.30, .164)):
        rbox(B, (.108, .092, .038), (0, y, z), "h_laiton" if z in (1.40, 2.06) else "h_fer", "chest", power=5, sides=14)
        for e in (-1, 1):
            dome(B, (.030 * e, y - .046, z), (0, -1, 0), .011, "h_laiton", "chest")
    for s in (-1, 1):   # jambes de force
        between(B, (.150 * s, .125, 1.50), (.022 * s, .205, 1.86), .014, "h_fer", "chest", sides=10)
    # fourche du mât : deux joues qui tiennent le couteau
    for e in (-1, 1):
        loft(B, [(0, .150 + .044 * e, 2.34), (0, .150 + .056 * e, 2.44), (0, .150 + .056 * e, 2.57)], [(.042, .011), (.056, .011), (.040, .011)], "h_laiton", "chest", sides=14, power=3, res=3)
    # cadran : un quart de cercle gradué et sa couronne, au-dessus de la foule
    arc = [Vector((math.sin(math.radians(a)) * .225, .150 + .075, 2.50 + math.cos(math.radians(a)) * .225)) for a in range(-58, 59, 8)]
    loft(B, arc, [(.010, .024)] * len(arc), "h_laiton", "chest", sides=8, power=5, up=(0, -1, 0))
    for p in arc[::2]:
        d = (p - Vector((0, p.y, 2.50))).normalized()
        between(B, p - d * .012, p + d * .046, .0085, "h_laiton", "chest", sides=6)
    for a in (-58, 58):
        d = Vector((math.sin(math.radians(a)), 0, math.cos(math.radians(a))))
        between(B, Vector((0, .225, 2.50)) + d * .05, Vector((0, .225, 2.50)) + d * .22, .010, "h_fer", "chest", sides=8)


def head(B):
    """Cagoule de toile et visière de fondeur : une tôle courbe, une seule fente de nacre, debout."""
    H = Vector((0, -.275, 1.775))
    tilt = .30   # la tête pend sous le joug

    def hood(u, v):
        a, e = 2 * math.pi * u, math.radians(-62 + 150 * v)
        r = 1 + .030 * math.sin(4 * a + 6 * v) * (1 - v)
        p = Vector((math.cos(a) * math.cos(e) * .132 * r, math.sin(a) * math.cos(e) * .150 * r, math.sin(e) * .165))
        return H + Vector((p.x, p.y + p.z * -tilt * .4, p.z))
    shell(B, hood, 24, 16, 0.0, "h_toile", "head")

    def cape(u, v):   # bavolet sur la nuque et les épaules
        a = math.radians(-32 + 244 * u)
        r = .125 + .105 * math.sin(1.45 * v) + (.004 + .016 * v) * math.sin(7 * a + 2)
        return (math.cos(a) * r * 1.08, -.235 + math.sin(a) * r * .86 + .02 * v, 1.765 - .070 * v - .125 * v ** 2.4 - .02 * math.sin(a))
    cloth(B, cape, "head", "h_toile", nu=26, nv=8, tear=.22, seed=12, thick=.012)

    def visor(u, v, out=0.0):
        a = math.radians(-90 + (u - .5) * (150 - 46 * (1 - v) ** 2))
        z = -.205 + .375 * v
        r = .160 + out + .022 * math.sin(math.pi * v)
        keel = 1 + .13 * math.exp(-((u - .5) / .10) ** 2)   # arête au milieu : elle attrape la lumière de profil
        return Vector((math.cos(a) * r * .96, H.y + math.sin(a) * r * 1.02 * keel - .10 * (v - .5) * tilt - .018, H.z + z))
    for a, b in ((0.0, .455), (.545, 1.0)):   # deux tôles, la fente reste ouverte
        plaque(B, lambda u, v, a=a, b=b: visor(a + (b - a) * u, v), 12, 14, .014, "h_cuivre", "head", rolls="bh" + ("g" if a == 0 else "d"), roll=.0085, roll_kind="h_laiton", inner=tuple(H), studs=[(.16 if a == 0 else .84, q) for q in (.14, .5, .86)], stud=.012, stud_kind="h_laiton")
    for q in (.02, .98):   # haut et bas de la fente refermés par une bride
        plaque(B, lambda u, v, q=q: visor(.43 + .14 * u, min(1, max(0, q - .06 + .12 * v)), .010), 4, 2, .012, "h_laiton", "head", inner=tuple(H))
    loft(B, [visor(.5, v, -.030) for v in (.03, .3, .5, .7, .97)], [(.024, .010), (.026, .010), (.027, .010), (.026, .010), (.024, .010)], "glow", "Slit", sides=8, res=2)
    shell(B, lambda u, v: visor(.30 + .40 * u, .06 + .88 * v, -.052), 8, 6, .006, "suie", "head")
    for s in (-1, 1):
        cyl(B, .034, .030, (.146 * s, H.y + .012, H.z + .035), "h_laiton", "head", rot=(0, 90, 0), sides=14, bevel=.005)
    strap(B, [(math.cos(math.radians(a)) * .143, H.y + .012 + math.sin(math.radians(a)) * .150, H.z + .040) for a in range(0, 181, 15)], .034, "head", kind="h_cuir", buckle=6, res=1, up=(0, 0, 1))


def arms(B):
    """Manches piquées, avant-bras de fer, gants ; les deux poings sont fermés sur la chaîne."""
    along = (ROPE - GRIP).normalized()
    for arm, fore, sho, elb, hand in (("arm_l", "forearm_l", SHO_L, ELB_L, GRIP), ("arm_r", "forearm_r", SHO_R, ELB_R, GRIP2)):
        g = random.Random(len(arm) + int(sho.x * 100))
        n = 9
        loft(B, [sho.lerp(elb, k / n) for k in range(n + 1)], [(.080 - .020 * k / n) * (1.03 if k % 2 else .98) * g.uniform(.96, 1.04) for k in range(n + 1)], "h_toile", arm, sides=14, res=2)
        strap(B, round_about(sho.lerp(elb, .55), .078, .078, 12, rot=(18, -30 if sho.x > 0 else 0, 0)), .032, arm, kind="h_cuir", buckle=3, res=1, up=(0, 0, 1))
        sphere(B, .060, tuple(elb), "h_toile", fore, u=16, v=10)
        ax = (hand - elb).normalized()
        wrist = hand - ax * .075
        up = (0, 0, 1)
        loft(B, [elb, elb.lerp(wrist, .25), elb.lerp(wrist, .60), wrist], [.046, .066, .060, .046], "h_cuir", fore, sides=14, res=3, up=up)
        shell(B, lambda u, v: (lambda q, a, r: q + (ax.cross(Vector((0, 0, 1))).normalized() * math.cos(a) + Vector((0, 0, 1)) * math.sin(a)) * r)(elb.lerp(wrist, .14 + .72 * v), math.radians(-20 + 220 * u), .074 - .010 * v), 12, 4, .010, "h_cuivre", fore)
        for t in (.20, .80):
            strap(B, [elb.lerp(wrist, t) + (ax.cross(Vector((0, 0, 1))).normalized() * math.cos(a) + Vector((0, 0, 1)) * math.sin(a)) * (.080 - .010 * t) for a in (2 * math.pi * k / 14 for k in range(15))], .024, fore, kind="h_cuir", res=1, up=(0, 0, 1))
        fist(B, fore, hand - ax * .012, along, ax, .118, kind="h_cuir", plates="h_fer")


def skirts(B):
    """Tablier court devant, deux pans déchirés derrière : les jambes restent dégagées."""
    def pan(wide, long, y, z0, waves, phase, sgn, x0=0.0, flare=.10):
        def fn(u, v):
            x = (u - .5) * wide * (1 + flare * v)
            fold = math.sin(u * math.pi * waves + phase + 1.6 * v) * (.006 + .040 * v) + .030 * v * math.sin(5.2 * v + phase)
            return (x0 * (1 + .25 * v) + x, y + sgn * (.035 * v + .05 * v * v) + fold - sgn * .10 * ((u - .5) * wide / .2) ** 2 * .35, z0 - long * v)
        return fn
    cloth(B, pan(.215, .37, -.086, 1.215, 5, .3, -1), "robe_front", "h_cuir", nu=24, nv=14, tear=.10, seed=3, thick=.014)
    cloth(B, pan(.115, .52, -.068, 1.205, 4, 1.4, -1, x0=-.050), "robe_front", "h_toile", nu=16, nv=14, tear=.24, seed=8, thick=.007)
    cloth(B, pan(.185, .62, .188, 1.225, 4, .8, 1, x0=.098), "robe_back", "h_toile", nu=18, nv=16, tear=.20, seed=15, thick=.007)
    cloth(B, pan(.170, .47, .184, 1.225, 4, 2.1, 1, x0=-.098), "robe_back", "h_toile", nu=16, nv=14, tear=.22, seed=21, thick=.007)
    # ceinture : elle coiffe l'attache des pans
    strap(B, [(math.cos(math.radians(a)) * .176, .053 + math.sin(math.radians(a)) * .152, 1.222 + .012 * math.sin(math.radians(3 * a))) for a in range(-90, 271, 15)], .066, "hips", kind="h_cuir", buckle=2, res=1, up=(0, -1, 0))
    # ce qu'il porte pour soigner : rouleaux de toile, une louche de coulée
    for x, z in ((.205, 1.135), (.232, 1.060)):
        cyl(B, .043, .120, (x, -.040, z), "h_toile", "hips", rot=(90, 0, 12), sides=16, bevel=.006)
        cyl(B, .017, .126, (x, -.040, z), "h_cuir", "hips", rot=(90, 0, 12), sides=10, bevel=.003)
    strap(B, [(.170, -.055, 1.205), (.238, -.052, 1.170), (.283, -.048, 1.060), (.235, -.045, 1.010)], .030, "hips", kind="h_cuir", res=3, up=(1, 0, .3))
    loft(B, [(-.205, -.020, 1.20), (-.225, -.035, 1.02), (-.232, -.040, .84)], [(.013, .008), (.012, .007), (.014, .009)], "h_fer", "hips", sides=8, power=4, res=3)
    turned([(.0, .010), (-.030, .050), (-.012, .066), (.018, .072), (.020, .064), (-.006, .056)], 18, "h_laiton", "hips", B, at=(-.232, -.105, .835))
    sphere(B, .050, (-.232, -.105, .835), "h_nacre", "hips", u=14, v=8, scale=(1, 1, .35))


# --- Balance ------------------------------------------------------------------------------------------------------------

def beam(B, left=1.02, right=.80):
    """Fléau : deux flasques ajourées de cuivre vert, arquées, plus hautes au milieu ; couteau et aiguille."""
    y = PIVOT.y
    line = lambda x: 2.50 + .030 - .090 * abs(x) ** 1.6 * (1.0 if x < 0 else 1.15)  # noqa: E731
    xs = [-left - .035] + [-left + (left + right) * k / 16 for k in range(17)] + [right + .035]
    high = lambda x: .074 - .042 * (abs(x) / left) ** .8  # noqa: E731
    for e in (-1, 1):
        loft(B, [(x, y + .024 * e, line(x)) for x in xs], [(high(x) if abs(x) < left else .020, .009) for x in xs], "h_cuivre", "Staff", sides=12, power=5, res=2, up=(0, -1, 0))
    for e in (1, -1):   # semelles : une nervure dessus, une dessous
        loft(B, [(x, y, line(x) + e * high(x)) for x in xs[1:-1]], [(.010, .040)] * (len(xs) - 2), "h_laiton" if e > 0 else "h_cuivre", "Staff", sides=8, power=5, res=2, up=(0, -1, 0))
    for x in (-.86, -.68, -.50, -.32, -.16, .16, .30, .58, .70):
        for e in (-1, 1):
            dome(B, (x, y + .034 * e, line(x)), (0, e, 0), .019, "h_laiton", "Staff")
    cyl(B, .052, .150, tuple(PIVOT), "h_laiton", "Staff", rot=(90, 0, 0), sides=20, bevel=.008)
    for e in (-1, 1):
        dome(B, PIVOT + Vector((0, .078 * e, 0)), (0, e, 0), .036, "h_fer", "Staff")
    # aiguille : elle dit de quel côté penche la vie
    loft(B, [PIVOT + Vector((0, .055, .03)), PIVOT + Vector((0, .055, .16)), PIVOT + Vector((0, .055, .36))], [(.026, .009), (.021, .008), (.003, .003)], "h_fer", "Staff", sides=6, res=2)
    for p in (HOOK, WEIGHT):   # chape de bout
        cyl(B, .030, .090, (p.x, y, p.z + .015), "h_laiton", "Staff", rot=(90, 0, 0), sides=14, bevel=.005)
    # point de halage
    cyl(B, .024, .080, (ROPE.x, y, ROPE.z + .015), "h_fer", "Staff", rot=(90, 0, 0), sides=12, bevel=.004)
    # le cuivre a coulé, puis verdi : chiffons noués pour qu'il ne grince pas
    for x in (-.60, .24):
        eb.wraps(B, (x - .05, y, line(x)), (x + .05, y, line(x)), high(x) * 1.12, high(x) * 1.12, 3, "Staff", seed=int(x * 90), kind="h_toile", flat=.75)


def crucible(B):
    """Creuset : étrier, trois arceaux, une perle de nacre qui déborde ; le fer est mangé d'un côté, la lumière passe."""
    x, y = HOOK.x, HOOK.y
    c = Vector((x, y, POT.z))
    chain(B, [(x, y, 2.435), (x, y, 2.335)], "h_fer", "Hook", link=.060, wire=.012, sides=(8, 4))
    top = Vector((x, y, 2.315))
    torus = round_about(top, .034, .034, 12, rot=(90, 0, 0))
    loft(B, torus, [.011] * 13, "h_laiton", "Hook", sides=6)
    # arceaux : la perle est en cage, sa lueur se découpe
    for k in range(3):
        a = math.radians(30 + 120 * k)
        d = Vector((math.cos(a), math.sin(a), 0))
        loft(B, [top + Vector((0, 0, -.03)), top + d * .10 + Vector((0, 0, -.065)), c + d * .248 + Vector((0, 0, .150)), c + d * .286 + Vector((0, 0, -.015)), c + d * .262 + Vector((0, 0, -.100))],
             [(.013, .010), (.018, .011), (.017, .011), (.019, .012), (.022, .013)], "h_cuivre", "Lantern", sides=8, power=4, res=5, up=tuple(d))
        dome(B, c + d * .285 + Vector((0, 0, -.070)), d, .022, "h_laiton", "Lantern")
    # cuve : épaisse, bord ébréché
    wall = [(-.335, .0), (-.330, .085), (-.290, .165), (-.215, .222), (-.120, .248), (-.050, .258)]

    def pot(u, v, k=1.0):
        q = v * (len(wall) - 1)
        i = min(int(q), len(wall) - 2)
        z, r = (wall[i][j] + (wall[i + 1][j] - wall[i][j]) * (q - i) for j in (0, 1))
        a = 2 * math.pi * u
        chip = (.022 * math.sin(3 * a + 1) + .016 * math.sin(7 * a) - .070 * math.exp(-((math.sin((a - 4.2) / 2)) / .16) ** 2)) * max(0, v - .55) / .45
        return c + Vector((math.cos(a) * r * k, math.sin(a) * r * k, z + chip))
    shell(B, pot, 36, 12, .030, "h_creuset", "Lantern")
    band(B, (x, y, c.z - .232), .222, .222, .040, "h_laiton", "Lantern", sides=28)
    for a in range(0, 360, 45):
        d = Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0))
        dome(B, c + d * .214 + Vector((0, 0, -.232)), d, .013, "h_fer", "Lantern")
    # la perle : une vraie sphère, plus grosse que le bord, qu'un bain de nacre retient par le bas
    rows = [(.035 + .208 * math.sin(math.radians(e)), max(.208 * math.cos(math.radians(e)), 0)) for e in range(-90, 91, 12)]
    turned(rows, 28, "glow", "Pearl", B, at=tuple(c))
    # coquille : la nacre a figé en écailles autour de la perle, qui les soulève ; la lumière sort par les fentes
    def skin(a, z, out=0.0):
        h = min(max((z - .035) / .208, -1), 1)
        r_ = .208 * math.sqrt(1 - h * h) + out
        return c + Vector((math.cos(a) * r_, math.sin(a) * r_, z + out * h * .6))
    g = random.Random(4)
    tall = (.196, .090, .150, .058, .172, .112, .070)
    for i, z1 in enumerate(tall):
        a0, w0, lean = 2 * math.pi * (i + .3 + g.uniform(-.12, .12)) / len(tall), g.uniform(.34, .43), g.uniform(-.28, .28)
        z0 = -.070
        shell(B, lambda u, v: skin(a0 + lean * v * v + w0 * (2 * u - 1) * max(1 - v ** 2.4, .02) ** .8, z0 + (z1 - z0) * v, .010 + .016 * v * v + .007 * math.cos(math.pi * (u - .5))), 8, 9, .011, "h_nacre", "Lantern")
        outward(B.parts[-1].data)
    # nacre figée : débords et larmes, du côté du bec
    drips(B, [pot(u, 1.0, 1.0) + Vector((0, 0, .004)) for u in (.61, .67, .735, .20, .93)], .014, "h_nacre", "Lantern", seed=7, out=(0, -1, 0))
    loft(B, [pot(u, .985, 1.02) + Vector((0, 0, .014)) for u in (k / 30 for k in range(31))], [.013 * (1.35 if k % 3 else .8) for k in range(31)], "h_nacre", "Lantern", sides=6)


def outward(me):
    """Faces d'une pièce fermée tournées vers le dehors : le calcul automatique se trompe sur une tôle fine et courbée."""
    bm = bmesh.new()
    bm.from_mesh(me)
    if bm.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
        bm.to_mesh(me)
        print("RETOURNÉE", me.name)
    bm.free()


def counterweight(B):
    """Contrepoids : disques de fonte frappés, et les restes de ceux qu'il a perdus."""
    x, y, z = WEIGHT
    chain(B, [(x, y, z), (x, y, z - .115)], "h_fer", "Weight", link=.060, wire=.012, sides=(8, 4))
    between(B, (x, y, z - .10), (x, y, z - .52), .017, "h_fer", "Weight", sides=10)
    loft(B, round_about((x, y, z - .115), .030, .030, 12, rot=(90, 0, 0)), [.010] * 13, "h_laiton", "Weight", sides=6)
    for k, (dz, r, h, kind) in enumerate(((-.215, .118, .060, "h_laiton"), (-.290, .160, .070, "h_fonte"), (-.372, .182, .074, "h_fonte"), (-.452, .150, .062, "h_cuivre"))):
        turned([(-h / 2, .0), (-h / 2, r * .80), (-h / 2 + .010, r * .97), (0, r), (h / 2 - .010, r * .97), (h / 2, r * .80), (h / 2 - .008, r * .70), (h / 2 - .008, .0)], 26, kind, "Weight", B, at=(x + .006 * (-1) ** k, y, z + dz))
    dome(B, (x, y, z - .50), (0, 0, -1), .040, "h_laiton", "Weight")
    # poids de peson en poire, roue dentée, coque de Pétard fendue : que du lest, rien qui coupe
    chain(B, [(x + .12, y - .06, z - .40), (x + .12, y - .06, z - .54)], "h_fer", "Weight", link=.036, wire=.008, sides=(6, 4))
    turned([(-.170, .0), (-.166, .034), (-.130, .066), (-.085, .074), (-.040, .052), (-.012, .024), (.006, .026), (.012, .0)], 20, "h_fonte", "Weight", B, at=(x + .12, y - .06, z - .54))
    gear(B, .100, 11, .036, (x - .105, y - .110, z - .600), "h_cuivre", "Weight", rot=(82, 0, 14), depth=.2, hole=.034)
    chain(B, [(x - .06, y - .09, z - .47), (x - .105, y - .110, z - .55)], "h_fer", "Weight", link=.034, wire=.007, sides=(6, 4))
    chain(B, [(x + .02, y + .02, z - .52), (x + .02, y + .02, z - .63)], "h_fer", "Weight", link=.036, wire=.008, sides=(6, 4))
    sph_plate(B, (x + .02, y + .02, z - .700), (.085, .085, .085), (0, 300), (-50, 80), .012, "h_laiton", "Weight", nu=14, nv=8)
    strap(B, round_about((x, y, z - .372), .190, .190, 20), .026, "Weight", kind="h_toile", res=1, up=(0, 0, 1))


def rope(B):
    """Chaîne de halage : droite, tendue du fléau aux poings, un anneau pend dessous."""
    d = (GRIP - ROPE).normalized()
    end = GRIP2 + d * .16
    chain(B, [tuple(ROPE), tuple(end)], "h_fer", "Rope", link=.062, wire=.0125, sides=(8, 4))
    loft(B, round_about(end + d * .050, .050, .050, 16, rot=(90, 0, 20)), [.013] * 17, "h_laiton", "Rope", sides=8)


def yoke(B):
    """Forme B, écartée : un joug d'épaules et deux seaux (trop proche du Bourdon)."""
    bar = [(x, .02, 1.86 - .10 * x * x) for x in (k / 6 for k in range(-6, 7))]
    loft(B, bar, [(.040, .045)] * 13, "h_cuivre", "chest", sides=10, res=2)
    for s in (-1, 1):
        chain(B, [(1.0 * s, .02, 1.76), (1.0 * s, .02, 1.40)], "h_fer", "chest", link=.07, wire=.014)
        turned([(-.36, .0), (-.35, .13), (-.20, .19), (.0, .21)], 24, "h_creuset", "chest", B, .02, at=(1.0 * s, .02, 1.40))
        sphere(B, .185, (1.0 * s, .02, 1.38), "glow", "chest", u=20, v=12)


def crane(B):
    """Forme C, écartée : une potence courbe au-dessus de la tête (lue comme une lanterne de plus, comme l'ancien)."""
    loft(B, [(0, .25, 1.2), (0, .30, 1.9), (0, .20, 2.45), (0, -.20, 2.72), (0, -.62, 2.52)], [.045, .045, .042, .036, .024], "h_cuivre", "chest", sides=12, res=5)
    chain(B, [(0, -.62, 2.50), (0, -.62, 2.28)], "h_fer", "chest", link=.07, wire=.014)
    turned([(-.32, .0), (-.31, .12), (-.18, .18), (.0, .20)], 24, "h_creuset", "chest", B, .02, at=(0, -.62, 2.12))
    sphere(B, .19, (0, -.62, 2.12), "glow", "chest", u=20, v=12)


def build(form="A"):
    B = Foe("soigneur", NACRE)
    B.max_tris = 20300
    B.glow_strength = 4.0
    B.whole = ("glow", "h_nacre")   # perle et écailles se touchent presque : le tri des faces cachées y trouait la lumière
    legs(B)
    torso(B)
    head(B)
    arms(B)
    skirts(B)
    if form == "A":
        for part in (beam, crucible, counterweight, rope):
            part(B)
    else:
        (yoke if form == "B" else crane)(B)
    return B


# --- Pose : cinématique directe et inverse, dans le repère des os (x = X, y = Z, z = -Y) ------------------------------

def P(v):
    return Vector((v[0], v[2], -v[1]))


REST = {n: P(h) for n, h, _ in BONES}
PARENT = {n: p for n, _, p in BONES}
ANKLES = {s: P(side(ANKLE, 1 if s == "L" else -1)) for s in "LR"}
HANDS = {"l": P(GRIP), "r": P(GRIP2)}
LINK = {"l": ("arm_l", "forearm_l"), "r": ("arm_r", "forearm_r"), "L": ("thigh_L", "shin_L"), "R": ("thigh_R", "shin_R")}


def frame(a, n):
    a = a.normalized()
    n = (n - a * n.dot(a)).normalized()
    return Matrix((a, n, a.cross(n))).transposed()


class Pose:
    """Pose en cours : rotations locales données, membres résolus vers une cible du monde."""

    def __init__(self, turn=None, shift=None):
        self.q = {n: Quaternion() for n in REST}
        self.loc = {n: Vector() for n in REST}
        self.light = {}
        for n, r in (turn or {}).items():
            self.q[n] = be.local_quat(*r)
        for n, v in (shift or {}).items():
            self.loc[n] = Vector((v[0], v[2], v[1]))   # (droite de l'image, avant, haut)

    def world(self, bone):
        par = PARENT[bone]
        if par is None:
            return REST[bone] + self.loc[bone], self.q[bone]
        p, q = self.world(par)
        o = REST["Hook"] - REST[bone] - Vector((0, .125, 0)) if bone == "Lantern" else Vector()
        return p + q @ (REST[bone] - REST[par] + self.loc[bone] + o - self.q[bone] @ o), q @ self.q[bone]

    def upright(self, bone, turn=(0, 0, 0)):
        """Ce qui pend reste d'aplomb, au balancement près."""
        self.q[bone] = self.world(PARENT[bone])[1].inverted() @ be.local_quat(*turn)

    def reach(self, limb, target, pole):
        """Deux os vers `target` ; `pole` : côté où sort le coude ou le genou."""
        up, low = LINK[limb]
        end = HANDS.get(limb) or ANKLES[limb]
        a0, b0 = REST[low] - REST[up], end - REST[low]
        start, _ = self.world(up)
        d = target - start
        la, lb = a0.length, b0.length
        L = min(max(d.length, abs(la - lb) + 1e-3), (la + lb) * .9985)
        x = (la * la - lb * lb + L * L) / (2 * L)
        h = math.sqrt(max(la * la - x * x, 0))
        d.normalize()
        out = (pole - d * pole.dot(d)).normalized()
        mid = start + d * x + out * h
        a1, b1 = mid - start, start + d * L - mid
        n0, n1 = a0.cross(b0), a1.cross(b1)
        qa = (frame(a1, n1) @ frame(a0, n0).transposed()).to_quaternion()
        qb = (frame(b1, n1) @ frame(b0, n0).transposed()).to_quaternion()
        self.q[up] = self.world(PARENT[up])[1].inverted() @ qa
        self.q[low] = qa.inverted() @ qb

    def rope_point(self, limb):
        p, q = self.world("Rope")
        along = HANDS[limb] - REST["Rope"]
        return p + q @ (along + along.normalized() * getattr(self, "slide", 0.0))

    def held(self, limb):
        """Où le poing est vraiment (un bras trop court n'atteint pas toujours sa cible)."""
        o, q = self.world(LINK[limb][1])
        return o + q @ (HANDS[limb] - REST[LINK[limb][1]])

    def grasp(self, poles, turns=10):
        """La chaîne vient aux poings quand ils ne peuvent aller à elle : elle s'incline, et file un peu entre les doigts."""
        for _ in range(turns):
            for limb in "lr":
                self.reach(limb, self.rope_point(limb), poles[limb])
            if max((self.held(limb) - self.rope_point(limb)).length for limb in "lr") < .004:
                break
            o, q = self.world("Rope")
            want = (self.held("l") + self.held("r")) / 2 - o
            have = (self.rope_point("l") + self.rope_point("r")) / 2 - o
            self.q["Rope"] = self.world(PARENT["Rope"])[1].inverted() @ have.rotation_difference(want) @ q
            self.slide = max(-.45, min(.12, getattr(self, "slide", 0.0) + want.length - have.length))

    def keys(self):
        out = {}
        for n, q in self.q.items():
            if n != "root":
                e = q.to_euler("XYZ")
                out[n] = tuple(math.degrees(v) for v in e)
        o = REST["Hook"] - REST["Lantern"] - Vector((0, .125, 0))   # le creuset bascule autour de son étrier, pas de son cœur
        d = o - self.q["Lantern"] @ o
        out.update(self.light)
        out["Lantern@loc"] = (d.x, d.z, d.y)
        out["hips@loc"] = (self.loc["hips"].x, self.loc["hips"].z, self.loc["hips"].y)
        return out


def ease(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def curve(keys, t):
    """Valeur (nombre ou tuple) entre deux clés, départ et arrivée doux ; 3e champ « sec » = départ franc."""
    for a, b in zip(keys, keys[1:]):
        if t <= b[0]:
            k = (t - a[0]) / (b[0] - a[0])
            k = {"sec": 1 - (1 - max(k, 0)) ** 3, "chute": max(k, 0) ** 2.2, "droit": k}.get(b[2] if len(b) > 2 else "", None) if len(b) > 2 else ease(k)
            if isinstance(a[1], tuple):
                return tuple(p + (q - p) * k for p, q in zip(a[1], b[1]))
            return a[1] + (b[1] - a[1]) * k
    return keys[-1][1]


REST_TILT = 11.0     # au repos le creuset pend bas : il économise ses bras
REST_PEARL = .58     # la perle couve : la lumière doit annoncer le soin, pas briller tout le temps
FEET = {"L": (.0, .02, 0, 0), "R": (.0, -.03, 0, 0)}


def solve(c):
    """Pose complète à partir de commandes lisibles : bassin, buste, tête, fléau, balancements, pieds, mains."""
    p = Pose({"hips": c.get("hips", (0, 0, 0)), "chest": c.get("chest", (0, 0, 0)), "head": c.get("head", (0, 0, 0)), "Staff": (0, c.get("yaw", 0), c["tilt"]),
              "robe_front": c.get("front", (0, 0, 0)), "robe_back": c.get("back", (0, 0, 0))}, {"hips": c.get("loc", (0, 0, 0))})
    pearl, slit = c.get("pearl", REST_PEARL), c.get("slit", 1.0)   # la perle dit seule où il en est : repos, préparation, soin, mort
    p.light = {"Pearl@scale": pearl, "Pearl@loc": (0, 0, -.16 * max(0, 1 - pearl / .7)), "Slit@scale": slit, "Slit@loc": (0, -.05 * (1 - slit), 0)}
    p.upright("Hook", c.get("pot", (0, 0, 0)))
    p.q["Lantern"] = be.local_quat(*c.get("spill", (0, 0, 0)))
    p.upright("Weight", c.get("mass", (0, 0, 0)))
    p.upright("Rope", c.get("rope", (0, 0, 0)))
    for limb in "LR":
        x, fwd, up, pitch = c.get("foot" + limb, FEET[limb])
        p.reach(limb, ANKLES[limb] + Vector((x, up, fwd)), Vector(c.get("knee" + limb, ((.22 if limb == "L" else -.22), 0, 1))))
        p.upright("foot_" + limb, (pitch, 0, -4 if limb == "L" else 4))
    poles = {limb: Vector(c.get("elbow" + limb, ((.75, -.55, -.10) if limb == "l" else (-.75, -.60, .05)))) for limb in "lr"}
    if c.get("holdl", 1.0) == c.get("holdr", 1.0) == 1.0:
        p.grasp(poles)
    for limb in "lr":
        hold = c.get("hold" + limb, 1.0)
        goal = p.rope_point(limb)
        if hold < 1:
            q, r = p.world("chest")
            free = q + r @ (Vector(c["free" + limb]) - Vector((0, 0, 0)))
            free.y = max(free.y, .085)   # une main tombée repose sur le sol
            goal = free.lerp(goal, hold)
        p.reach(limb, goal, poles[limb])
    return p


def lowest(p, points):
    """Point le plus bas du corps en cm (contrôle du sol), par os."""
    low = (9.0, "")
    for bone, pts in points.items():
        o, q = p.world(bone)
        for v in pts:
            y = (o + q @ (v - REST[bone])).y
            if y < low[0]:
                low = (y, bone)
    return low


HANGING = {"Hook": ("Hook", "Lantern"), "Weight": ("Weight",), "Rope": ("Rope",)}


def settle(p, points):
    """Ce qui pend et touche le sol s'y couche, au lieu de le traverser."""
    for bone, group in HANGING.items():
        if bone not in points:
            continue
        mine = {b: points[b] for b in group}
        start = p.q[bone].copy()
        for k in range(24):
            if lowest(p, mine)[0] > .002:
                break
            p.q[bone] = p.world(PARENT[bone])[1].inverted() @ Quaternion((0, 0, 1), math.radians({"Hook": -1, "Weight": 1, "Rope": 1}[bone] * 4.4 * (k + 1))) @ Quaternion((1, 0, 0), math.radians(-1.0 * k)) @ p.world(PARENT[bone])[1] @ start


def drape(p, points):
    """Un pan d'étoffe qui touche le sol glisse vers l'avant ou l'arrière."""
    for bone, way in (("robe_front", -1), ("robe_back", 1)):
        for _ in range(26):
            if lowest(p, {bone: points[bone]})[0] > -.01:
                break
            p.q[bone] = p.q[bone] @ be.local_quat(4 * way, 0, 0)


def wave(t, turns=1, phase=0.0):
    return math.sin(2 * math.pi * (turns * t + phase))


def clips():
    out = {}

    def idle(t):
        w = wave(t)
        return dict(pearl=REST_PEARL + .025 * wave(t, 2), tilt=REST_TILT + 3.0 * w, loc=(-.012 + .012 * wave(t, 1, .1), .0, -.045 + .012 * wave(t, 2)), hips=(2, 0, -1.5 * w), chest=(5 + 1.2 * wave(t, 2, .1), 2 * w, 2.5 * w),
                    head=(4 - 2 * wave(t, 2), 14 * wave(t, 1, .2), -2 * w), pot=(2.5 * wave(t, 1, .25), 0, 5 * wave(t, 1, -.12)), mass=(-2 * w, 8 * w, -4 * wave(t, 1, -.1)),
                    front=(1.5 * wave(t, 2), 0, 0), back=(-1.5 * wave(t, 2), 0, 1.5 * w))

    def step(t):
        """Un pied : appui (il recule tout droit) puis vol."""
        t %= 1.0
        duty, half = .56, .36
        if t < duty:
            return half - 2 * half * t / duty, 0.0, 0.0
        k = (t - duty) / (1 - duty)
        return -half + 2 * half * ease(k), .165 * math.sin(math.pi * k) ** .8, 34 * math.sin(math.pi * k) * (1 - 1.6 * k)

    def move(t):
        lf, lu, lp = step(t)
        rf, ru, rp = step(t + .5)
        w, b = wave(t, 1, .12), wave(t, 2, .02)
        return dict(tilt=6 + 9 * wave(t, 1, -.06), loc=(.044 * w, .02, -.095 + .040 * b), hips=(6, 10 * wave(t, 1, .25), -6.5 * w), chest=(15 + 4 * wave(t, 2, -.08), -13 * wave(t, 1, .25), 9 * w),
                    head=(-12 - 4 * wave(t, 2, -.08), 6 * wave(t, 1, .25), -4 * w), pot=(15 + 10 * wave(t, 2, .12), 0, 9 * wave(t, 1, -.15)), mass=(13 + 8 * wave(t, 2, .2), 10 * w, -7 * wave(t, 1, -.1)),
                    front=(-15 + 9 * wave(t, 2, .1), 0, 0), back=(-24 + 9 * wave(t, 2, .35), 0, 3 * w), footL=(-.02, lf, lu, lp), footR=(.02, rf, ru, rp))

    def windup(t):
        s = t * .9
        # il va chercher la chaîne, puis s'y pend de tout son poids ; petit cran de retenue à mi-course
        pull = curve([(0, 0), (.16, -.10), (.46, .62), (.56, .60), (.86, 1.0), (.9, 1.0)], s)
        shake = .9 * math.sin(s * 70) * max(0, s - .60) / .3
        return dict(pearl=REST_PEARL + .58 * ease(s / .85) + .02 * math.sin(s * 70) * max(0, s - .55), rope=(-13 * max(0, pull), 0, 13 * max(0, pull)), elbowl=(1.0, -.15, .10), elbowr=(-1.0, -.25, .10), tilt=REST_TILT - 50 * pull + shake, loc=(-.02 + .05 * pull, -.03 * pull, -.045 - .29 * max(0, pull)), hips=(2 + 5 * pull, 0, 3 * pull), chest=(5 + 15 * pull, 13 * pull, -9 * pull),
                    head=(4 - 44 * pull, 18 * pull, 0), pot=(0, 0, -10 * wave(s, 1.6) * (1 - .6 * s)), mass=(0, 12 * pull, 6 * wave(s, 1.5)),
                    front=(4 * pull, 0, 0), back=(-6 * pull, 0, 0), footL=(.10 * max(0, pull), .02 + .14 * max(0, pull), 0, 0), footR=(-.12 * max(0, pull), -.03 - .10 * max(0, pull), 0, 0))

    end = windup(1.0)

    def attack(t):
        s = t * 1.0
        rest = idle(0.0)
        # il lâche : le creuset tombe, rebondit au bout de sa course ; la chaîne lui arrache les bras vers le haut
        tilt = curve([(0, end["tilt"]), (.10, 35, "chute"), (.20, 19), (.32, 29), (.44, 23), (.66, 24), (1.0, rest["tilt"])], s)
        got = curve([(0, 0), (.10, 1, "chute"), (.62, .90), (1.0, 0)], s)
        mix = lambda k, a: tuple(e + (q - e) * got + (r - e) * (0 if s < .10 else ease((s - .10) / .9)) * (1 - got) for e, q, r in zip(end.get(k, (0, 0, 0)), a, rest.get(k, (0, 0, 0))))  # noqa: E731
        return dict(pearl=curve([(0, REST_PEARL + .58), (.10, 1.24), (.62, .34), (1.0, REST_PEARL)], s), tilt=tilt, loc=mix("loc", (.0, .05, .012)), hips=mix("hips", (-3, 0, 0)), chest=mix("chest", (-6, -12, 6)), head=mix("head", (6, -26, 0)),
                    pot=(0, 0, 26 * math.exp(-3.0 * s) * wave(s, 2.1)), spill=(curve([(0, 0), (.08, 0), (.17, 68, "sec"), (.62, 60), (1.0, 0)], s), 0, 0), mass=(0, 12 * (1 - s), 20 * math.exp(-3 * s) * wave(s, 2.3, .5)),
                    rope=(-13 * math.exp(-4 * s) * math.cos(2 * math.pi * 2.6 * s), 0, 13 * math.exp(-5 * s)), front=(-16 * got, 0, 0), back=(-20 * got, 0, 0),
                    footL=tuple(a + (b - a) * ease((s - .55) / .4) for a, b in zip(end["footL"], FEET["L"])), footR=tuple(a + (b - a) * ease((s - .40) / .4) for a, b in zip(end["footR"], FEET["R"])))

    def hit(t):
        r = idle(0.0)
        k = curve([(0, 0), (.28, 1, "sec"), (1, 0)], t)
        return dict(r, tilt=r["tilt"] - 12 * k, loc=(-.012, -.07 * k, -.045 - .03 * k), hips=(2 - 7 * k, 5 * k, 0), chest=(5 - 15 * k, 11 * k, -5 * k), head=(4 - 16 * k, 14 * k, 8 * k),
                    pot=(-16 * k, 0, 12 * wave(t, 1) * (1 - t)), mass=(-12 * k, 0, -10 * wave(t, 1) * (1 - t)), front=(-12 * k, 0, 0), back=(8 * k, 0, 0))

    def death(t):
        s = t * 1.3
        r = idle(0.0)
        # le contrepoids l'emporte : le creuset saute, les genoux cassent, puis le mât s'abat devant lui et le couche
        jerk = curve([(0, 0), (.14, 1, "sec"), (.45, .5), (1.3, 0)], s)
        fall = curve([(0, 0), (.16, 0), (.52, 1, "chute"), (1.3, 1)], s)
        fold = curve([(0, 0), (.32, 0), (.74, 1, "chute"), (.83, .94), (.93, 1), (1.3, 1)], s)
        let = curve([(0, 1), (.30, 1), (.44, 0), (1.3, 0)], s)
        lean = curve([(0, 0), (.14, -7, "sec"), (.46, 17, "chute"), (.60, 12), (.86, -4), (1.3, -4)], s)
        return dict(pearl=curve([(0, REST_PEARL), (.12, 1.0, "sec"), (.50, .70), (.86, .45), (1.12, .03)], s), slit=curve([(0, 1), (.70, 1), (.95, .02)], s), tilt=curve([(0, r["tilt"]), (.14, -15, "sec"), (.44, 30, "chute"), (.58, 14), (.72, 26), (.95, 47), (1.3, 47)], s), loc=(-.012 - .03 * fold, -.05 * jerk + .10 * fall + .07 * fold, -.045 - .545 * fall - .105 * fold), hips=(2 - 6 * jerk + 12 * fall + 42 * fold, 4 * fold, -5 * fold),
                    chest=(5 - 12 * jerk + 16 * fall + 15 * fold, 8 * jerk - 6 * fold, lean), head=(4 - 14 * jerk + 16 * fall - 12 * fold, 12 * jerk - 26 * fold, 10 * fold),
                    pot=(24 * wave(s, .8) * (1 - fold), 0, 14 * jerk), spill=(58 * fold, 0, -26 * fold), mass=(-20 * jerk * (1 - fold), 0, -12 * jerk), rope=(20 * jerk * (1 - fold), 0, 0),
                    front=(-8 * fall - 26 * fold, 0, 0), back=(6 * fall - 30 * fold, 0, 0), footL=(.05 * fall, .02 - .42 * fall, .150 * fall, 74 * fall), footR=(-.05 * fall, -.03 - .44 * fall, .150 * fall, 74 * fall),
                    holdl=let, holdr=let, freel=(.42, .10 - .05 * fold, .42 + .10 * fold), freer=(-.36, .02 - .02 * fold, .40 + .12 * fold))

    for name, length, fn in (("idle", 2.6, idle), ("move", .80, move), ("attack_windup", .9, windup), ("attack", 1.0, attack), ("hit", .32, hit), ("death", 1.3, death)):
        n = max(2, round(length * be.FPS))
        out[name] = (length, [(k / n, solve(fn(k / n))) for k in range(n + 1)])
    return out


def add_clips(rig, B):
    """Une clé par image (les membres sont résolus, pas interpolés) ; dit tout point du corps sous le sol."""
    points = {}
    for ob in B.parts:
        names = [g.name for g in ob.vertex_groups]
        for v in ob.data.vertices:
            if v.groups:
                points.setdefault(names[v.groups[0].group], []).append(P(ob.matrix_world @ v.co))
    points = {b: pts[::max(1, len(pts) // 260)] for b, pts in points.items()}
    done = {}
    for name, (length, keys) in clips().items():
        if name == "death":
            for t, p in keys:
                if t > .3:
                    settle(p, points)
                drape(p, points)
            print("FIN", {b: round(lowest(keys[-1][1], {b: pts})[0] * 100) for b, pts in points.items()})
        low = min((lowest(p, points) + (t,) for t, p in keys))
        print("SOL %-14s %+.1f cm (%s à %.2f)" % (name, low[0] * 100, low[1], low[2]))
        done[name] = (length, [(t, p.keys()) for t, p in keys])
    be.add_clips(rig, done, {n: {"*": "LINEAR"} for n in done})


def molten(path, wide=256, high=128):
    """Peau de la perle : cœur blanc, filets menthe plus sourds, dessous dans l'ombre du bain ; à droite, la fente du masque."""
    import numpy as np
    x, y = np.meshgrid(np.arange(wide) / wide, (np.arange(high) + .5) / high)
    a = 2 * np.pi * x / .875
    swirl = np.sin(3 * a + 9 * y + 1.3 * np.sin(2 * a - 7 * y)) + .6 * np.sin(5 * a - 13 * y + 1.7 * np.sin(a + 5 * y))
    k = np.clip(.62 + .26 * swirl, 0, 1) * np.clip((y - .18) / .45, 0, 1) ** .8
    slit = np.clip(np.minimum(y, 1 - y) / .28, .12, 1)
    k = np.where(x >= .90, slit, k)
    low, high_ = np.array((.085, .155, .140)), np.array((1.0, 1.0, 1.0))
    rgb = low + (high_ - low) * k[..., None] ** 1.5
    img = bpy.data.images.new("lueur", wide, high, alpha=False)
    out = np.ones((high, wide, 4), np.float32)
    out[..., :3] = np.where(rgb <= .0031308, rgb * 12.92, 1.055 * rgb ** (1 / 2.4) - .055)
    img.pixels.foreach_set(out.ravel())
    img.filepath_raw, img.file_format = path, "PNG"
    img.save()


def wrap_light(body):
    """Dépliage de la lueur : longitude et hauteur sur la perle, bande de droite pour la fente."""
    me = body.data
    uv = me.uv_layers.active.data
    slit = body.vertex_groups["Slit"].index
    zs = [v.co.z for v in me.vertices if v.groups and v.groups[0].group == slit]
    c = POT + Vector((0, 0, .035))
    for f in me.polygons:
        if not me.materials[f.material_index].name.endswith("_lueur"):
            continue
        far = [math.atan2(me.vertices[i].co.y - c.y, me.vertices[i].co.x - c.x) / (2 * math.pi) % 1 for i in f.vertices]
        seam = max(far) - min(far) > .5
        for i, vi, a in zip(f.loop_indices, f.vertices, far):
            v = me.vertices[vi]
            if v.groups[0].group == slit:
                uv[i].uv = (.95, (v.co.z - min(zs)) / (max(zs) - min(zs)))
            else:
                uv[i].uv = (.875 * (a + 1 if seam and a < .5 else a) if not seam else .875 * min(1, a if a > .5 else 1), min(max((v.co.z - c.z) / .416 + .5, .01), .99))


def export(rig, path):
    """Réécrit le GLB avec les clips : la cuisson exporte sans animation."""
    for track in rig.animation_data.nla_tracks:
        track.mute = False
    body = next(o for o in bpy.data.objects if o.type == "MESH" and o.parent == rig)
    bpy.ops.object.select_all(action="DESELECT")
    body.select_set(True)
    rig.select_set(True)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_image_format="WEBP", export_image_quality=Foe.quality,
                              export_animations=True, export_animation_mode="NLA_TRACKS", export_force_sampling=True, export_optimize_animation_size=True, export_yup=True, export_tangents=False)


def main():
    args = sys.argv[1:]
    form = args[args.index("--forme") + 1] if "--forme" in args else "A"
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = be.FPS
    c = POT
    et.STORY.update(zones=[("poli", GRIP, .10, .8), ("suie", c + Vector((0, 0, -.30)), .16, .7), ("poli", (.235, 0, 1.70), .10, .6)], coupes=[((-.10, -.40, 1.93), (.03, -.47, 1.80), .008), ((-.42, .10, 2.57), (-.30, .10, 2.47), .008)], plan=None, echelle=1.25)
    B = build(form)
    rig = be.make_rig(BONES)
    lost = {g.name for ob in B.parts for g in ob.vertex_groups} - {b.name for b in rig.data.bones}
    if lost:
        raise SystemExit("os inconnus %s" % sorted(lost))
    add_clips(rig, B)
    for track in rig.animation_data.nla_tracks:
        track.mute = True
    for b in rig.pose.bones:
        b.location, b.rotation_quaternion = (0, 0, 0), (1, 0, 0, 0)
    if "--brut" in args:
        path = os.path.join(os.environ.get("BS_BRUT", "/tmp"), "soigneur_%s_brut.glb" % form)
        et.rough_cut(B, rig, path)
        export(rig, path)
    else:
        path = os.path.join(os.environ.get("BS_SORTIE", eb.OUT), NAME + ".glb")
        et.finish(B, rig, path)
        wrap_light(next(o for o in bpy.data.objects if o.type == "MESH" and o.parent == rig))
        export(rig, path)
        eb.light_up(path, molten)
    print("ÉCRIT", path, os.path.getsize(path) // 1024, "Ko")


if __name__ == "__main__":
    main()
