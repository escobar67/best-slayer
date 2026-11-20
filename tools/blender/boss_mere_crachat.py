"""La Mère-Crachat (refonte 2026-11-18) : chaudron vivant sur six pattes.

Gueule géante à deux mâchoires dentées (lueur vert acide = point faible quand elle s'ouvre), poche de gorge en
caoutchouc qui gonfle, deux lampes en guise d'yeux, grappe d'œufs-cuves sur le dos, haute cheminée à volant.
Même famille que le Tireur du jeu (cuve ronde à bouche, cerclages de laiton, chiffons), en version matriarche.
"""
import math

import build_enemies as be
from boss_forge import (Boss, band, bolt, cyl, loft, pipe, rag, rivet_ring, sph_plate, spike, teeth_row, torus)

P, D, LI = "plate", "plate_dark", "plate_light"
MOUTH = (0.0, -0.70, 1.15)   # centre de la gueule
JAW_R = (0.74, 0.62, 0.68)


def _jaw_point(az, el, k=1.0):
    a, e = math.radians(az), math.radians(el)
    return (MOUTH[0] + math.cos(a) * math.cos(e) * JAW_R[0] * k, MOUTH[1] + math.sin(a) * math.cos(e) * JAW_R[1] * k,
            MOUTH[2] + math.sin(e) * JAW_R[2] * k)


def build():
    B = Boss("mere_crachat", (0.55, 1.0, 0.16))
    # ------------------------------------------------------------ cuve
    loft(B, [(0, 0.25, 0.50), (0, 0.25, 0.72), (0, 0.25, 1.15), (0, 0.25, 1.58), (0, 0.25, 1.80)],
         [(0.50, 0.50), (0.98, 0.92), (1.14, 1.02), (0.96, 0.90), (0.52, 0.50)], "bomb", "body", power=2.3, res=3,
         sides=28)
    band(B, (0, 0.25, 0.80), 1.075, 0.985, 0.07, "brass", "body", sides=28, power=2.3)
    band(B, (0, 0.25, 1.50), 1.045, 0.96, 0.07, "brass", "body", sides=28, power=2.3)
    for a in range(0, 360, 30):
        if 230 < a < 310:
            continue
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        loft(B, [(ca * 1.09, 0.25 + sa * 1.00, 0.84), (ca * 1.17, 0.25 + sa * 1.05, 1.15),
                 (ca * 1.06, 0.25 + sa * 0.975, 1.46)], [(0.035, 0.02)] * 3, "brass", "body", sides=4, res=2,
             up=(-sa, ca, 0))
    loft(B, [(0, 0.25, 0.52), (0, 0.25, 0.40), (0, 0.25, 0.30)], [0.40, 0.30, 0.10], D, "body", sides=14, res=2)
    bolt(B, (0, 0.25, 0.27), 0.07, "brass", "body", axis="z", depth=0.10)
    # ------------------------------------------------------------ gueule : gorge, lueur, lèvre, mâchoires
    loft(B, [(0, -0.50, 1.15), (0, -0.80, 1.15)], [(0.62, 0.60), (0.67, 0.65)], "soot", "body", sides=22, up=(0, 0, 1))
    loft(B, [(0, -0.74, 1.13), (0, -0.90, 1.13), (0, -1.02, 1.13)], [(0.40, 0.34), (0.52, 0.46), (0.34, 0.28)],
         "slime", "body", sides=16, up=(0, 0, 1), res=2)
    loft(B, [(0, -0.92, 1.11), (0, -1.06, 1.11), (0, -1.13, 1.11)], [(0.28, 0.22), (0.35, 0.28), (0.12, 0.10)],
         "glow", "body", sides=14, up=(0, 0, 1), res=2)
    torus(B, 0.70, 0.075, (0, -0.82, 1.15), "brass", "body", rot=(90, 0, 0), U=26, V=6, scale=(1.0, 1.0, 1.0))
    rivet_ring(B, (0, -0.895, 1.15), 0.70, 16, D, "body", axis="y", r=0.028)
    for jaw, el, sign in (("jaw_up", (10, 78), -1.0), ("jaw_low", (-78, -10), 1.0)):
        sph_plate(B, MOUTH, JAW_R, (-168, -12), el, 0.06, P, jaw, nu=14, nv=6)
        edge = el[0] if sign < 0 else el[1]
        pts = [_jaw_point(az, edge, 0.99) for az in range(-160, -19, 14)]
        teeth_row(B, pts, lambda i, s=sign: (0, -0.12, s), 0.24, "bone", jaw, jitter=0.35, seed=3 if sign < 0 else 8)
        for az in (-150, -90, -30):
            p0 = _jaw_point(az, edge + (10 if sign < 0 else -10), 1.02)
            p1 = _jaw_point(az, el[1] - 12 if sign < 0 else el[0] + 12, 1.02)
            loft(B, [p0, _jaw_point(az, (el[0] + el[1]) / 2, 1.05), p1], [(0.05, 0.02)] * 3, "brass", jaw, sides=4,
                 res=2, up=(math.cos(math.radians(az + 90)), math.sin(math.radians(az + 90)), 0))
        for sx in (-1, 1):
            bolt(B, (0.76 * sx, -0.70, 1.15 - 0.10 * sign), 0.085, "brass", jaw, depth=0.08)
    for i, az in enumerate((-128, -72, -100)):   # filets de bave
        p = _jaw_point(az, 10, 0.97)
        spike(B, (p[0], p[1], p[2] - 0.20), (p[0], p[1], p[2] - 0.42 - 0.06 * i), 0.022, "glow", "jaw_up", sides=5)
    # poche de gorge
    loft(B, [(0, -0.84, 0.40), (0, -0.78, 0.54), (0, -0.70, 0.68)], [(0.20, 0.16), (0.40, 0.30), (0.28, 0.22)],
         "rubber", "sac", sides=14, res=3)
    for z, k in ((0.46, 0.30), (0.54, 0.41), (0.62, 0.34)):
        band(B, (0, -0.78 + (0.54 - z) * 0.5, z), k, k * 0.76, 0.022, "brass", "sac", sides=14)
    # yeux-lampes sur tiges, paupières de tôle
    for sx in (-1, 1):
        pipe(B, [(0.42 * sx, -0.50, 1.66), (0.52 * sx, -0.66, 1.80), (0.52 * sx, -0.78, 1.86)], 0.05, "copper",
             "body", flange="brass")
        cyl(B, 0.14, 0.16, (0.52 * sx, -0.84, 1.87), "brass", "body", rot=(96, 0, 0), sides=12)
        cyl(B, 0.105, 0.03, (0.52 * sx, -0.93, 1.86), "glow", "body", rot=(96, 0, 0), sides=12, bevel=0.0)
        sph_plate(B, (0.52 * sx, -0.86, 1.88), (0.18, 0.19, 0.16), (-170, -10), (10, 85), 0.02, D, "body", nu=6, nv=3,
                  rot=(0, 16 * sx, 0))
    # ------------------------------------------------------------ pattes
    for sx in (-1, 1):
        for name, y in (("F", -0.52), ("M", 0.16), ("R", 0.84)):
            bone = "leg_%s%s" % (name, "L" if sx > 0 else "R")
            hip = (0.96 * sx, y, 0.98)
            knee = (1.50 * sx, y * 1.22 - 0.02, 1.34)
            foot = (1.70 * sx, y * 1.36 - 0.04, 0.02)
            bolt(B, hip, 0.17, P, bone, axis="y", depth=0.22, sides=10)
            loft(B, [hip, knee], [(0.13, 0.15), (0.11, 0.12)], D, bone, sides=8, power=3)
            bolt(B, knee, 0.15, "brass", bone, axis="y", depth=0.20, sides=10)
            loft(B, [knee, ((knee[0] + foot[0]) / 2 + 0.06 * sx, (knee[1] + foot[1]) / 2, 0.70), foot],
                 [(0.13, 0.15), (0.11, 0.12), (0.035, 0.035)], P, bone, sides=8, power=3, res=2)
            sph_plate(B, (knee[0] + 0.02 * sx, knee[1], 1.02), (0.17, 0.17, 0.40), (-80, 80) if sx > 0 else (100, 260),
                      (-40, 70), 0.025, LI, bone, nu=5, nv=5)
            spike(B, (foot[0], foot[1], 0.20), (foot[0] + 0.10 * sx, foot[1], -0.01), 0.07, "steel", bone)
            spike(B, (knee[0], knee[1], 1.40), (knee[0] + 0.14 * sx, knee[1], 1.66), 0.06, "steel", bone)
    # ------------------------------------------------------------ dos : œufs-cuves, cheminée, volant, tuyaux
    for i, (ex, ey, ez, er) in enumerate(((0.44, 0.62, 1.78, 0.24), (-0.44, 0.62, 1.78, 0.24), (0.0, 0.92, 1.68, 0.27),
                                          (0.26, 0.30, 1.92, 0.20), (-0.30, 0.34, 1.90, 0.21))):
        loft(B, [(ex, ey, ez - er * 1.1), (ex, ey, ez - er * 0.4), (ex * 1.05, ey * 1.05, ez + er * 0.7),
                 (ex * 1.08, ey * 1.08, ez + er * 1.3)], [er * 0.55, er, er * 0.86, er * 0.2], "copper", "eggs",
             sides=12, res=3)
        band(B, (ex * 1.02, ey * 1.02, ez), er * 1.03, er * 1.03, 0.035, "brass", "eggs", sides=12)
        cyl(B, er * 0.42, 0.03, (ex * 1.04 + (0.0 if i == 2 else er * 0.5 * (1 if ex > 0 else -1)),
                                 ey * 1.04 + er * 0.82, ez + er * 0.25), "glow", "eggs", rot=(70, 0, 0), sides=10,
            bevel=0.0)
    loft(B, [(0, 0.02, 1.76), (0, 0.0, 2.10), (0, -0.02, 2.52), (0, -0.04, 2.70)], [0.19, 0.15, 0.135, 0.19], D,
         "body", sides=12, res=3)
    band(B, (0, -0.04, 2.70), 0.215, 0.215, 0.06, P, "body", sides=12)
    cyl(B, 0.15, 0.012, (0, -0.04, 2.732), "soot", "body", sides=12, bevel=0.0)
    band(B, (0, 0.015, 1.84), 0.215, 0.215, 0.06, "brass", "body", sides=12)
    cyl(B, 0.10, 0.04, (0, -0.17, 2.24), "gauge", "body", rot=(90, 0, 0), sides=12)
    cyl(B, 0.12, 0.03, (0, -0.155, 2.24), "brass", "body", rot=(90, 0, 0), sides=12)
    pipe(B, [(0.13, 0.0, 2.24), (0.30, 0.0, 2.26), (0.36, -0.04, 2.26)], 0.04, "copper", "body", flange="brass")
    torus(B, 0.17, 0.024, (0.40, -0.04, 2.26), "plate_light", "valve", rot=(0, 90, 0), U=14, V=5)
    for a in (0, 60, 120):
        loft(B, [(0.40, -0.04 + math.cos(math.radians(a)) * 0.17, 2.26 + math.sin(math.radians(a)) * 0.17),
                 (0.40, -0.04 - math.cos(math.radians(a)) * 0.17, 2.26 - math.sin(math.radians(a)) * 0.17)],
             [0.016, 0.016], "plate_light", "valve", sides=5)
    pipe(B, [(-0.16, 0.05, 1.95), (-0.52, 0.02, 1.86), (-0.86, -0.10, 1.66), (-0.98, -0.30, 1.40)], 0.05, "copper",
         "body", flange="brass")
    pipe(B, [(0.18, 0.10, 1.92), (0.60, 0.20, 1.80), (0.96, 0.36, 1.52)], 0.045, "copper", "body", flange="brass")
    # chiffons
    rag(B, 0.36, 0.62, (0.80, -0.44, 1.06), "cloth_red", "body", rot=(6, 0, 40), teeth=4, seed=1)
    rag(B, 0.30, 0.50, (-0.82, -0.42, 1.04), "cloth_tan", "body", rot=(6, 0, -42), teeth=4, seed=2)
    rag(B, 0.44, 0.70, (0.0, 1.29, 1.26), "cloth_red", "eggs", rot=(-8, 0, 180), teeth=5, seed=5)

    bones = [("root", (0, 0, 0), None), ("body", (0, 0.12, 1.10), "root"), ("jaw_up", MOUTH, "body"),
             ("jaw_low", MOUTH, "body"), ("sac", (0, -0.72, 0.70), "body"), ("eggs", (0, 0.55, 1.62), "body"),
             ("valve", (0.40, -0.04, 2.26), "body")]
    for sx in (-1, 1):
        for name, y in (("F", -0.52), ("M", 0.16), ("R", 0.84)):
            bones.append(("leg_%s%s" % (name, "L" if sx > 0 else "R"), (0.96 * sx, y, 0.98), "body"))
    return B, be.make_rig(bones), clips()


def clips():
    """Poses : os -> (rx, ry, rz) ; mâchoire du haut : rx < 0 ouvre ; du bas : rx > 0 ouvre.
    Pattes : rz lève (gauche +, droite -), ry avance (gauche -, droite +)."""
    LEGS = [("leg_FL", 1), ("leg_ML", 1), ("leg_RL", 1), ("leg_FR", -1), ("leg_MR", -1), ("leg_RR", -1)]

    def P_(jaw=6, sac=1.0, legs=None, **k):
        pose = {"jaw_up": (-jaw, 0, 0), "jaw_low": (jaw * 0.8, 0, 0), "sac@scale": sac}
        for name, s in LEGS:
            lift, swing = (legs or {}).get(name, (0, 0))
            pose[name] = (0, -swing * s, lift * s)
        for key, value in k.items():
            pose[key.replace("__", "@")] = value
        return pose

    def splay(a):   # corps descendu de `a` : les pattes se relèvent d'autant
        return {name: (a, 0) for name, _s in LEGS}

    def gait(ph):   # tripode : FL, MR, RL contre FR, ML, RR
        tri = ("leg_FL", "leg_MR", "leg_RL")
        return {name: ((16, 14) if (name in tri) == (ph > 0) else (0, -14)) for name, _s in LEGS}

    def gait_mid(ph):
        tri = ("leg_FL", "leg_MR", "leg_RL")
        return {name: ((0, 14) if (name in tri) == (ph > 0) else (0, -4)) for name, _s in LEGS}

    low = dict(legs=splay(20), body__loc=(0, 0, -0.34))
    roar = P_(jaw=52, sac=1.25, body=(-20, 0, 0), eggs=(8, 0, 0), valve=(0, 0, 120), legs=splay(-8),
              body__loc=(0, 0.06, 0.14))
    aim_up = P_(jaw=34, sac=1.5, body=(-30, 0, 0), eggs=(10, 0, 0), body__loc=(0, 0.08, -0.06), legs=splay(6))
    spit = P_(jaw=58, sac=0.8, body=(-22, 0, 0), eggs=(-8, 0, 0), body__loc=(0, 0.16, -0.02), legs=splay(4))
    jet_ready = P_(jaw=20, sac=1.9, body=(10, 0, 0), body__loc=(0, 0.10, -0.16), legs=splay(10), valve=(0, 0, 90))
    jet = P_(jaw=44, sac=1.3, body=(8, 0, 0), body__loc=(0, 0.14, -0.14), legs=splay(9), valve=(0, 0, 180))
    squat = P_(jaw=4, sac=1.1, body=(-8, 0, 0), eggs=(14, 0, 0), eggs__scale=1.12, legs=splay(18),
               body__loc=(0, 0, -0.30))
    heave = P_(jaw=24, sac=0.9, body=(12, 0, 0), eggs=(-16, 0, 0), eggs__scale=0.86, legs=splay(-4),
               body__loc=(0, -0.04, 0.10))
    gape = P_(jaw=70, sac=0.6, body=(-10, 0, 0), eggs=(6, 0, 0), legs=splay(-10), body__loc=(0, -0.06, 0.18),
              valve=(0, 0, 200))
    slump = P_(jaw=40, sac=0.7, body=(14, 0, 8), eggs=(10, 0, -10), legs=splay(24), body__loc=(0, 0, -0.42))
    return {
        "idle": (2.6, [(0.0, P_()), (0.5, P_(jaw=13, sac=1.18, body__loc=(0, 0, -0.04), eggs=(3, 0, 2),
                                             valve=(0, 0, 40), legs=splay(2))), (1.0, P_())]),
        "move": (0.9, [(0.0, P_(legs=gait(1), body=(0, 0, 3), body__loc=(0, 0, 0.02))),
                       (0.25, P_(legs=gait_mid(1), jaw=10, body__loc=(0, 0, -0.03), eggs=(4, 0, 0))),
                       (0.5, P_(legs=gait(-1), body=(0, 0, -3), body__loc=(0, 0, 0.02))),
                       (0.75, P_(legs=gait_mid(-1), jaw=10, body__loc=(0, 0, -0.03), eggs=(-4, 0, 0))),
                       (1.0, P_(legs=gait(1), body=(0, 0, 3), body__loc=(0, 0, 0.02)))]),
        "intro": (2.0, [(0.0, P_(jaw=2, **low)), (0.30, P_(jaw=2, **low)), (0.55, P_(jaw=20, legs=splay(-6),
                                                                                 body__loc=(0, 0, 0.10))),
                        (0.70, roar), (0.80, dict(roar, body=(-22, 0, 4))), (0.90, dict(roar, body=(-20, 0, -4))),
                        (1.0, P_())]),
        "phase": (1.4, [(0.0, P_()), (0.2, P_(jaw=2, **low)), (0.45, roar), (0.6, dict(roar, body=(-22, 0, 5))),
                        (0.75, dict(roar, body=(-20, 0, -5))), (1.0, P_())]),
        "hit": (0.36, [(0.0, P_()), (0.3, P_(jaw=24, body=(-10, 0, 4), body__loc=(0, 0.08, -0.03), eggs=(-10, 0, 0),
                                             sac=0.85)), (1.0, P_())]),
        "stunned": (1.8, [(0.0, slump), (0.5, dict(slump, body=(16, 0, 4), eggs=(12, 0, -4))), (1.0, slump)]),
        "death": (2.2, [(0.0, P_()), (0.15, roar), (0.4, slump),
                        (0.7, P_(jaw=64, sac=0.4, body=(20, 0, 24), eggs=(20, 0, -24), eggs__scale=0.8, legs=splay(38),
                                 body__loc=(0.1, 0, -0.62))),
                        (1.0, P_(jaw=66, sac=0.35, body=(22, 0, 28), eggs=(24, 0, -28), eggs__scale=0.75,
                                 legs=splay(42), body__loc=(0.12, 0, -0.66)))]),
        "windup_mortar": (1.0, [(0.0, P_()), (0.6, aim_up), (1.0, dict(aim_up, **{"sac@scale": 1.75}))]),
        "attack_mortar": (0.7, [(0.0, aim_up), (0.12, spit), (0.3, aim_up), (0.42, spit), (0.6, aim_up),
                                (0.72, spit), (1.0, P_(jaw=16))]),
        "windup_jet": (1.0, [(0.0, P_()), (0.6, jet_ready), (1.0, dict(jet_ready, **{"sac@scale": 2.1}))]),
        "attack_jet": (0.8, [(0.0, jet), (0.25, dict(jet, body=(9, 0, 1.5), **{"sac@scale": 1.5})),
                             (0.5, dict(jet, body=(7, 0, -1.5))), (0.75, dict(jet, body=(9, 0, 1), **{"sac@scale": 1.4})),
                             (1.0, jet)]),
        "windup_brood": (1.0, [(0.0, P_()), (0.55, squat), (0.8, dict(squat, eggs=(14, 0, 5))), (1.0, squat)]),
        "attack_brood": (0.9, [(0.0, squat), (0.15, heave), (0.35, squat), (0.5, heave), (0.7, squat), (0.82, heave),
                               (1.0, P_())]),
        "windup_gulp": (1.0, [(0.0, P_()), (0.5, P_(jaw=30, sac=1.3, legs=splay(8), body__loc=(0, 0, -0.14))),
                              (1.0, gape)]),
        "attack_gulp": (0.7, [(0.0, gape), (0.25, dict(gape, body=(-8, 0, 2), **{"sac@scale": 0.9})),
                              (0.5, dict(gape, body=(-11, 0, -2))), (0.75, dict(gape, body=(-9, 0, 1),
                                                                             **{"sac@scale": 0.8})), (1.0, gape)]),
    }
