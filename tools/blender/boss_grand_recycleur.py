"""Le Grand Recycleur (refonte 2026-11-18) : broyeur colossal sur chenilles.

Gueule-presse verticale (mâchoire du haut qui tombe, tambours déchiqueteurs incandescents derrière = point faible),
deux bras de grue à griffes, électro-aimant en couronne au bout d'une potence, cabine à fentes lumineuses, cheminées,
trémie à ferraille dans le dos. Même famille que le Tank du jeu (blocs rivetés, presse à bandes de danger).
"""
import math

import build_enemies as be
from boss_forge import (Boss, band, bolt, box, cable, chain, cyl, gear, loft, pipe, rag, rbox, rivet_line,
                        rock, sph_plate, spike, stripes, teeth_row)

P, D, LI = "plate", "plate_dark", "plate_light"


def build():
    B = Boss("grand_recycleur", (1.0, 0.50, 0.10))
    # ------------------------------------------------------------ chenilles
    for sx in (-1, 1):
        x = 1.02 * sx
        loft(B, [(x, -1.02, 0.30), (x, -0.80, 0.30), (x, 1.00, 0.30), (x, 1.22, 0.30)],
             [(0.22, 0.14), (0.24, 0.30), (0.24, 0.30), (0.22, 0.14)], "rubber", "chassis", sides=14, power=4,
             up=(0, 0, 1))
        for i in range(11):
            y = -0.86 + i * 0.19
            box(B, (0.52, 0.07, 0.05), (x, y, 0.615), D, "chassis", bevel=0.01)
            box(B, (0.52, 0.07, 0.05), (x, y, -0.005 + 0.02), D, "chassis", bevel=0.01)
        rbox(B, (0.30, 1.86, 0.34), (x - 0.05 * sx, 0.10, 0.32), D, "chassis", power=5)
        for y in (-0.32, 0.10, 0.52):
            cyl(B, 0.17, 0.08, (x + 0.22 * sx, y, 0.26), P, "chassis", rot=(0, 90, 0), sides=12)
            bolt(B, (x + 0.27 * sx, y, 0.26), 0.06, "brass", "chassis", depth=0.04)
        for name, y in (("F", -0.76), ("R", 0.96)):
            bone = "spr_%s%s" % (name, "L" if sx > 0 else "R")
            gear(B, 0.27, 9, 0.09, (x + 0.24 * sx, y, 0.32), "steel", bone, rot=(0, 90, 0), hole=0.07)
        rbox(B, (0.50, 2.10, 0.07), (x, 0.10, 0.70), P, "chassis", power=6)
        stripes(B, (x + 0.251 * sx, 0.10, 0.70), 2.0, 0.07, "hazard_y", "chassis", count=8, normal=(sx, 0, 0))
    rbox(B, (1.70, 1.90, 0.36), (0, 0.10, 0.48), D, "chassis", power=5)
    # ------------------------------------------------------------ coque
    loft(B, [(0, 0.28, 0.62), (0, 0.24, 1.25), (0, 0.16, 1.88), (0, 0.20, 2.14)],
         [(0.80, 0.86), (0.98, 0.96), (0.92, 0.82), (0.62, 0.58)], P, "body", power=4.5, res=3, sides=24)
    band(B, (0, 0.25, 1.05), 0.975, 0.955, 0.07, "brass", "body", power=4.5, sides=24)
    band(B, (0, 0.18, 1.80), 0.955, 0.86, 0.07, "brass", "body", power=4.5, sides=24)
    for sx in (-1, 1):
        rivet_line(B, (0.985 * sx, -0.50, 1.20), (0.985 * sx, 0.95, 1.20), 9, (sx, 0, 0), D, "body", r=0.028)
        box(B, (0.03, 0.62, 0.34), (0.995 * sx, 0.30, 1.48), "soot", "body", bevel=0.0)
        for i in range(5):
            box(B, (0.05, 0.62, 0.035), (1.0 * sx, 0.30, 1.36 + i * 0.06), "steel", "body", rot=(0, 20 * sx, 0),
                bevel=0.006)
    # cabine : fentes lumineuses (les yeux), gyrophare
    rbox(B, (0.92, 0.62, 0.40), (0, -0.30, 2.22), D, "body", power=5, taper=0.86)
    for sx in (-1, 1):
        box(B, (0.30, 0.04, 0.075), (0.21 * sx, -0.615, 2.25), "glow", "body", rot=(0, 13 * sx, 0), bevel=0.0)
        box(B, (0.36, 0.06, 0.05), (0.21 * sx, -0.62, 2.32), P, "body", rot=(0, 13 * sx, 0), bevel=0.012)
    box(B, (0.80, 0.05, 0.10), (0, -0.60, 2.12), "soot", "body", bevel=0.0)
    cyl(B, 0.07, 0.10, (0.30, -0.20, 2.47), "glow", "body", sides=8)
    cyl(B, 0.085, 0.03, (0.30, -0.20, 2.42), "brass", "body", sides=8)
    # ------------------------------------------------------------ gueule-presse
    for sx in (-1, 1):
        rbox(B, (0.22, 0.40, 1.66), (0.70 * sx, -0.86, 1.25), "hazard", "body", power=6)
        loft(B, [(0.70 * sx, -0.72, 2.06), (0.70 * sx, -0.72, 2.30)], [0.07, 0.07], "steel", "body", sides=8)
        bolt(B, (0.70 * sx, -1.07, 1.90), 0.07, "brass", "body", axis="y", depth=0.05)
        bolt(B, (0.70 * sx, -1.07, 0.62), 0.07, "brass", "body", axis="y", depth=0.05)
    box(B, (1.20, 0.10, 1.40), (0, -0.52, 1.22), "soot", "body", bevel=0.0)
    box(B, (0.96, 0.03, 0.90), (0, -0.585, 1.18), "glow", "body", bevel=0.0)
    for i in range(7):
        box(B, (0.04, 0.05, 0.92), (-0.42 + i * 0.14, -0.61, 1.18), D, "body", bevel=0.008)
    for bone, z, seed in (("drum_a", 1.40, 2), ("drum_b", 0.98, 5)):
        cyl(B, 0.19, 1.12, (0, -0.76, z), D, bone, rot=(0, 90, 0), sides=14)
        for gx in (-0.30, 0.30):   # anneaux incandescents : ils tournent avec le tambour
            cyl(B, 0.205, 0.10, (gx, -0.76, z), "glow", bone, rot=(0, 90, 0), sides=14, bevel=0.0)
        for k in range(10):
            a = math.radians(k * 36 + seed * 7)
            x = -0.45 + (k * 0.37 % 1.0) * 0.9
            d = (0, math.cos(a), math.sin(a))
            teeth_row(B, [(x, -0.76 + d[1] * 0.17, z + d[2] * 0.17)], d, 0.15, "steel", bone, jitter=0.2, seed=k + seed)
            teeth_row(B, [(-x * 0.8, -0.76 - d[1] * 0.17, z - d[2] * 0.17)], (0, -d[1], -d[2]), 0.15, "steel", bone,
                      jitter=0.2, seed=k + seed + 20)
    # mâchoire du haut : bloc de presse qui coulisse, dents vers le bas
    rbox(B, (1.18, 0.66, 0.46), (0, -0.88, 1.92), P, "jaw_up", power=6)
    stripes(B, (0, -1.212, 1.92), 1.10, 0.36, "hazard_y", "jaw_up", count=5)
    box(B, (1.22, 0.70, 0.07), (0, -0.88, 1.70), "steel", "jaw_up", bevel=0.015)
    teeth_row(B, [(-0.50 + i * 0.167, -1.14, 1.67) for i in range(7)], (0, -0.05, -1), 0.30, "steel", "jaw_up",
              jitter=0.3, seed=4)
    teeth_row(B, [(-0.42 + i * 0.167, -0.84, 1.67) for i in range(6)], (0, 0, -1), 0.22, "steel", "jaw_up",
              jitter=0.3, seed=9)
    rivet_line(B, (-0.52, -1.215, 2.11), (0.52, -1.215, 2.11), 8, (0, -1, 0), D, "jaw_up", r=0.03)
    for sx in (-1, 1):
        chain(B, [(0.50 * sx, -1.20, 1.70), (0.50 * sx, -1.22, 1.36)], "steel", "jaw_up", link=0.085, wire=0.02)
    # mâchoire du bas : godet denté
    rbox(B, (1.18, 0.74, 0.30), (0, -0.92, 0.60), P, "jaw_low", power=6)
    box(B, (1.22, 0.78, 0.06), (0, -0.92, 0.76), "steel", "jaw_low", bevel=0.015)
    teeth_row(B, [(-0.50 + i * 0.167, -1.22, 0.78) for i in range(7)], (0, -0.10, 1), 0.28, "steel", "jaw_low",
              jitter=0.3, seed=6)
    stripes(B, (0, -1.292, 0.60), 1.10, 0.22, "hazard_y", "jaw_low", count=5)
    # ------------------------------------------------------------ bras de grue à griffes
    for sx in (-1, 1):
        sfx = "_L" if sx > 0 else "_R"
        sh, el, wr = (1.04 * sx, -0.10, 1.74), (1.62 * sx, -0.34, 2.30), (1.84 * sx, -1.10, 1.62)
        cyl(B, 0.26, 0.30, sh, D, "arm" + sfx, rot=(0, 90, 0), sides=12)
        gear(B, 0.31, 12, 0.06, (sh[0] + 0.17 * sx, sh[1], sh[2]), "brass", "arm" + sfx, rot=(0, 90, 0))
        loft(B, [sh, el], [(0.15, 0.20), (0.12, 0.16)], P, "arm" + sfx, sides=10, power=4)
        loft(B, [(sh[0] + 0.05 * sx, sh[1] + 0.20, sh[2] + 0.02), (el[0] - 0.14 * sx, el[1] + 0.12, el[2] - 0.20)],
             [0.045, 0.03], "steel", "arm" + sfx, sides=8)
        stripes(B, ((sh[0] + el[0]) / 2 + 0.01 * sx, (sh[1] + el[1]) / 2 - 0.205, (sh[2] + el[2]) / 2), 0.50, 0.16,
                "hazard_y", "arm" + sfx, count=3)
        bolt(B, el, 0.17, "brass", "fore" + sfx, axis="x", depth=0.32, sides=10)
        loft(B, [el, wr], [(0.11, 0.15), (0.09, 0.11)], LI, "fore" + sfx, sides=10, power=4)
        cable(B, (el[0], el[1] + 0.1, el[2] + 0.1), (wr[0], wr[1] + 0.12, wr[2] + 0.12), 0.03, "rubber", "fore" + sfx,
              sag=0.08)
        cyl(B, 0.17, 0.20, (wr[0], wr[1], wr[2] - 0.06), D, "claw" + sfx, sides=10)
        band(B, (wr[0], wr[1], wr[2] - 0.02), 0.185, 0.185, 0.05, "brass", "claw" + sfx, sides=10)
        for a in (90, 210, 330):
            ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
            base = (wr[0] + ca * 0.13, wr[1] + sa * 0.13, wr[2] - 0.14)
            tip = (wr[0] + ca * 0.10, wr[1] + sa * 0.10, wr[2] - 0.78)
            spike(B, base, tip, 0.085, "steel", "claw" + sfx, bend=(ca * 0.30, sa * 0.30, 0.02), sides=6)
        rag(B, 0.22, 0.46, (el[0] - 0.05 * sx, el[1] - 0.20, el[2] - 0.12), "cloth_red", "arm" + sfx,
            rot=(0, 0, 20 * sx), teeth=3, seed=3 + sx)
    # ------------------------------------------------------------ potence et électro-aimant
    loft(B, [(0, 0.62, 2.10), (0, 0.66, 2.70), (0, 0.50, 3.08), (0, -0.42, 3.22)],
         [(0.11, 0.13), (0.09, 0.11), (0.08, 0.10), (0.06, 0.07)], P, "crane", sides=8, power=4, res=3, up=(1, 0, 0))
    cable(B, (0, 0.74, 2.30), (0, -0.30, 3.26), 0.014, "rope", "crane", sag=-0.03)
    gear(B, 0.10, 8, 0.05, (0, -0.42, 3.22), "brass", "crane", rot=(0, 90, 0), hole=0.03)
    chain(B, [(0, -0.42, 3.14), (0, -0.42, 2.84)], "steel", "magnet", link=0.09, wire=0.022)
    cyl(B, 0.40, 0.16, (0, -0.42, 2.72), LI, "magnet", sides=16)
    band(B, (0, -0.42, 2.74), 0.42, 0.42, 0.05, "brass", "magnet", sides=16)
    cyl(B, 0.30, 0.03, (0, -0.42, 2.635), "glow", "magnet", sides=16, bevel=0.0)
    cyl(B, 0.16, 0.05, (0, -0.42, 2.625), D, "magnet", sides=10)
    cyl(B, 0.12, 0.10, (0, -0.42, 2.84), D, "magnet", sides=8)
    # ------------------------------------------------------------ dos : cheminées, trémie, tuyaux
    for sx, top in ((-0.62, 3.02), (0.62, 2.82)):
        loft(B, [(sx, 0.84, 1.96), (sx, 0.90, 2.40), (sx * 1.06, 0.98, top)], [0.13, 0.11, 0.14], D, "body", sides=10,
             res=3)
        band(B, (sx * 1.06, 0.98, top), 0.165, 0.165, 0.06, P, "body", sides=10)
        cyl(B, 0.11, 0.014, (sx * 1.06, 0.985, top + 0.032), "glow", "body", sides=10, bevel=0.0)
        band(B, (sx, 0.855, 2.02), 0.15, 0.15, 0.05, "brass", "body", sides=10)
    sph_plate(B, (0, 0.55, 2.10), (0.52, 0.42, 0.40), (0, 360), (5, 55), 0.03, D, "body", nu=14, nv=3)
    for i, (rx_, ry_, rz_, r) in enumerate(((0.10, 0.55, 2.26, 0.20), (-0.20, 0.62, 2.22, 0.17), (0.26, 0.40, 2.22, 0.15),
                                            (-0.05, 0.36, 2.30, 0.14))):
        rock(B, r, (rx_, ry_, rz_), "body", seed=i + 3, kind="iron" if i % 2 else "bronze", detail=1, rough=0.3)
    pipe(B, [(-0.80, 0.70, 1.30), (-0.96, 0.92, 1.50), (-0.80, 1.08, 1.86), (-0.66, 0.96, 2.00)], 0.06, "copper",
         "body", flange="brass")
    pipe(B, [(0.82, 0.60, 1.10), (1.02, 0.80, 1.20), (1.00, 1.00, 1.60)], 0.05, "copper", "body", flange="brass")
    rag(B, 0.50, 0.70, (0.0, 1.125, 1.50), "cloth_red", "body", rot=(-6, 0, 180), teeth=5, seed=8)

    bones = [("root", (0, 0, 0), None), ("chassis", (0, 0.10, 0.40), "root"), ("body", (0, 0.20, 0.80), "chassis"),
             ("jaw_up", (0, -0.60, 2.10), "body"), ("jaw_low", (0, -0.60, 0.50), "body"),
             ("drum_a", (0, -0.76, 1.40), "body"), ("drum_b", (0, -0.76, 0.98), "body"),
             ("crane", (0, 0.62, 2.10), "body"), ("magnet", (0, -0.42, 3.14), "crane")]
    for sx in (-1, 1):
        sfx = "_L" if sx > 0 else "_R"
        bones += [("arm" + sfx, (1.04 * sx, -0.10, 1.74), "body"), ("fore" + sfx, (1.62 * sx, -0.34, 2.30), "arm" + sfx),
                  ("claw" + sfx, (1.84 * sx, -1.10, 1.62), "fore" + sfx),
                  ("spr_F" + sfx[1], (1.02 * sx, -0.76, 0.32), "chassis"),
                  ("spr_R" + sfx[1], (1.02 * sx, 0.96, 0.32), "chassis")]
    return B, be.make_rig(bones), clips()


def clips():
    """Poses : bras (os montant) : rx > 0 abat le bras vers l'avant, rz écarte (gauche -, droite +).
    Mâchoire du haut : jaw_up@loc haut > 0 l'ouvre ; du bas : rx > 0 l'ouvre."""
    def P_(open_=0.0, low=0.0, arms=(0, 0), fore=(0, 0), spread=0, drum=0, wheels=0, **k):
        pose = {"jaw_up@loc": (0, 0, open_), "jaw_low": (low, 0, 0), "drum_a": (drum, 0, 0), "drum_b": (-drum, 0, 0),
                "arm_L": (arms[0], 0, -spread), "arm_R": (arms[1], 0, spread), "fore_L": (fore[0], 0, 0),
                "fore_R": (fore[1], 0, 0)}
        for name in ("spr_FL", "spr_RL", "spr_FR", "spr_RR"):
            pose[name] = (wheels, 0, 0)
        for key, value in k.items():
            pose[key.replace("__", "@")] = value
        return pose

    def turn(clip, n=4, drum_turns=1.0, wheel_turns=0.0, **base):
        return [(i / n, P_(drum=360 * drum_turns * i / n, wheels=360 * wheel_turns * i / n, **clip(i / n), **base))
                for i in range(n + 1)]

    rear = dict(open_=0.36, low=30, arms=(-36, -36), fore=(-20, -20), spread=26, chassis=(-12, 0, 0), body=(-8, 0, 0),
                crane=(-10, 0, 0), chassis__loc=(0, -0.10, 0.06))
    slump = dict(open_=0.20, low=40, arms=(58, 58), fore=(34, 34), spread=6, body=(12, 0, 4), crane=(40, 0, 0),
                 magnet=(-40, 0, 0), claw_L=(0, 0, 10), claw_R=(0, 0, -10))
    slam = dict(open_=0.30, low=26, arms=(62, 62), fore=(-10, -10), spread=4, body=(14, 0, 0), chassis=(6, 0, 0),
                chassis__loc=(0, 0.10, -0.03))
    return {
        "idle": (2.8, turn(lambda t: dict(open_=0.03 + 0.05 * math.sin(t * 2 * math.pi), low=4,
                                         body=(2 * math.sin(t * 2 * math.pi), 0, 0),
                                         magnet=(0, 0, 5 * math.sin(t * 2 * math.pi)),
                                         arms=(4 * math.sin(t * 2 * math.pi), -4 * math.sin(t * 2 * math.pi))), n=4)),
        "move": (1.2, turn(lambda t: dict(open_=0.05, low=6, body=(3, 0, 2.5 * math.sin(t * 4 * math.pi)),
                                         chassis__loc=(0, 0, 0.02 * math.sin(t * 8 * math.pi)),
                                         magnet=(8, 0, 6 * math.sin(t * 2 * math.pi)),
                                         arms=(8 * math.sin(t * 2 * math.pi), -8 * math.sin(t * 2 * math.pi))),
                           n=8, drum_turns=2.0, wheel_turns=2.0)),
        "intro": (2.5, [(0.0, P_(open_=-0.02, arms=(40, 40), fore=(30, 30), body=(10, 0, 0), crane=(30, 0, 0))),
                        (0.35, P_(open_=-0.02, arms=(40, 40), fore=(30, 30), body=(10, 0, 0), crane=(30, 0, 0),
                                  drum=200)),
                        (0.6, P_(drum=500, **rear)), (0.72, P_(drum=640, **dict(rear, body=(-10, 0, 3)))),
                        (0.84, P_(drum=780, **dict(rear, body=(-8, 0, -3)))), (1.0, P_(drum=1080))]),
        "phase": (1.5, [(0.0, P_()), (0.2, P_(open_=-0.02, body=(10, 0, 0), arms=(30, 30), drum=120)),
                        (0.5, P_(drum=420, **rear)), (0.65, P_(drum=600, **dict(rear, body=(-10, 0, 4)))),
                        (0.8, P_(drum=780, **dict(rear, body=(-8, 0, -4)))), (1.0, P_(drum=1080))]),
        "hit": (0.36, [(0.0, P_()), (0.3, P_(open_=0.12, low=10, body=(-6, 0, 3), chassis__loc=(0, 0.06, 0),
                                             arms=(-10, -10), magnet=(-14, 0, 0))), (1.0, P_())]),
        "stunned": (2.0, [(0.0, P_(**slump)), (0.5, P_(**dict(slump, body=(14, 0, -3), magnet=(-34, 0, 8)))),
                          (1.0, P_(**slump))]),
        "death": (2.6, [(0.0, P_()), (0.15, P_(drum=300, **rear)), (0.4, P_(drum=500, **slump)),
                        (0.7, P_(drum=540, **dict(slump, open_=-0.04, low=58, body=(20, 0, 10), chassis=(0, 0, 6),
                                                  crane=(74, 0, 0), arms=(74, 70), chassis__loc=(0, 0, -0.10)))),
                        (1.0, P_(drum=540, **dict(slump, open_=-0.05, low=62, body=(22, 0, 12), chassis=(0, 0, 8),
                                                  crane=(80, 0, 0), arms=(78, 74), chassis__loc=(0, 0, -0.12))))]),
        # Griffes : gauche, droite, puis les deux
        "windup_claws": (1.0, [(0.0, P_()), (0.6, P_(arms=(-40, -22), fore=(-24, -10), spread=22, body=(-6, 0, -6))),
                               (1.0, P_(arms=(-46, -24), fore=(-26, -10), spread=24, body=(-8, 0, -8)))]),
        "attack_claws": (1.5, [(0.0, P_(arms=(-46, -24), fore=(-26, -10), spread=24, body=(-8, 0, -8))),
                               (0.10, P_(arms=(64, -30), fore=(-8, -20), spread=6, body=(12, 0, 8))),
                               (0.30, P_(arms=(40, -46), fore=(0, -26), spread=22, body=(-4, 0, 8))),
                               (0.40, P_(arms=(20, 64), fore=(0, -8), spread=6, body=(12, 0, -8))),
                               (0.60, P_(arms=(-44, -44), fore=(-26, -26), spread=20, body=(-12, 0, 0))),
                               (0.72, P_(**slam)), (0.86, P_(**dict(slam, body=(12, 0, 0)))), (1.0, P_())]),
        # Presse : la mâchoire monte, puis tombe et reste coincée
        "windup_press": (1.0, [(0.0, P_()), (0.6, P_(open_=0.34, low=24, body=(-10, 0, 0), arms=(-20, -20), spread=18,
                                                    chassis__loc=(0, -0.12, 0), drum=300)),
                               (1.0, P_(open_=0.40, low=28, body=(-12, 0, 0), arms=(-24, -24), spread=20,
                                        chassis__loc=(0, -0.16, 0), drum=700))]),
        "attack_press": (2.0, [(0.0, P_(open_=0.40, low=28, body=(-12, 0, 0), chassis__loc=(0, -0.16, 0))),
                               (0.07, P_(open_=-0.12, low=-4, body=(16, 0, 0), chassis__loc=(0, 0.34, -0.03),
                                         arms=(30, 30))),
                               (0.25, P_(open_=-0.10, low=-4, body=(15, 0, 2), chassis__loc=(0, 0.32, -0.03),
                                         arms=(26, 30))),
                               (0.45, P_(open_=-0.12, low=-4, body=(16, 0, -2), chassis__loc=(0, 0.34, -0.03),
                                         arms=(30, 26))),
                               (0.68, P_(open_=-0.09, low=-2, body=(14, 0, 2), chassis__loc=(0, 0.30, -0.03),
                                         arms=(24, 30))),
                               (0.82, P_(open_=0.16, low=10, body=(-6, 0, 0), chassis__loc=(0, 0.10, 0))),
                               (1.0, P_())]),
        # Compactage : il mâche, puis recrache trois cubes
        "windup_cubes": (1.0, [(0.0, P_()), (0.2, P_(open_=0.16, low=12, drum=200)), (0.4, P_(open_=-0.04, drum=400)),
                               (0.6, P_(open_=0.16, low=12, drum=600, body=(-4, 0, 0))),
                               (0.8, P_(open_=-0.04, drum=800, body=(-8, 0, 0))),
                               (1.0, P_(open_=0.30, low=26, drum=1000, body=(-14, 0, 0), chassis=(-6, 0, 0)))]),
        "attack_cubes": (0.9, [(0.0, P_(open_=0.30, low=26, body=(-14, 0, 0), chassis=(-6, 0, 0))),
                               (0.12, P_(open_=0.38, low=34, body=(6, 0, 0), chassis__loc=(0, 0.10, 0), drum=200)),
                               (0.3, P_(open_=0.30, low=26, body=(-12, 0, 0), drum=300)),
                               (0.42, P_(open_=0.38, low=34, body=(6, 0, 0), chassis__loc=(0, 0.10, 0), drum=500)),
                               (0.6, P_(open_=0.30, low=26, body=(-12, 0, 0), drum=600)),
                               (0.72, P_(open_=0.38, low=34, body=(6, 0, 0), chassis__loc=(0, 0.10, 0), drum=800)),
                               (1.0, P_(drum=1080))]),
        # Scies : les bras se croisent bas, puis lancent vers l'extérieur
        "windup_saws": (1.0, [(0.0, P_()), (0.6, P_(arms=(46, 46), fore=(20, 20), spread=-22, body=(8, 0, 0))),
                              (1.0, P_(arms=(50, 50), fore=(24, 24), spread=-26, body=(10, 0, 0)))]),
        "attack_saws": (0.8, [(0.0, P_(arms=(50, 50), fore=(24, 24), spread=-26, body=(10, 0, 0))),
                              (0.2, P_(arms=(30, 30), fore=(-30, -30), spread=44, body=(-8, 0, 0), open_=0.2, low=14)),
                              (0.55, P_(arms=(24, 24), fore=(-26, -26), spread=40, body=(-6, 0, 0), open_=0.14)),
                              (1.0, P_())]),
        # Aimant : la potence se dresse, l'aimant tire
        "windup_magnet": (1.0, [(0.0, P_()), (0.6, P_(crane=(-14, 0, 0), magnet=(0, 180, 0), magnet__scale=1.15,
                                                     arms=(-16, -16), spread=24, body=(-6, 0, 0))),
                                (1.0, P_(crane=(-18, 0, 0), magnet=(0, 360, 0), magnet__scale=1.3, arms=(-20, -20),
                                         spread=28, body=(-8, 0, 0)))]),
        "attack_magnet": (1.2, [(0.0, P_(crane=(-18, 0, 0), magnet__scale=1.3, arms=(-20, -20), spread=28,
                                         body=(-8, 0, 0))),
                                (0.15, P_(crane=(22, 0, 0), magnet=(-22, 120, 0), magnet__scale=1.45, arms=(-26, -26),
                                          spread=34, body=(-12, 0, 0), chassis__loc=(0, -0.10, 0))),
                                (0.5, P_(crane=(20, 0, 0), magnet=(-20, 480, 0), magnet__scale=1.3, arms=(-24, -24),
                                         spread=32, body=(-11, 0, 2))),
                                (0.8, P_(crane=(22, 0, 0), magnet=(-22, 840, 0), magnet__scale=1.45, arms=(-26, -26),
                                         spread=34, body=(-12, 0, -2))),
                                (1.0, P_(magnet=(0, 1080, 0)))]),
        # Fonte : il se cabre, trois coups, puis il évacue la chaleur, gueule pendante
        "windup_meltdown": (1.0, [(0.0, P_()), (0.6, P_(drum=600, **rear)),
                                  (1.0, P_(drum=1400, **dict(rear, open_=0.42, low=36)))]),
        "attack_meltdown": (4.6, [(0.0, P_(**dict(rear, open_=0.42, low=36))), (0.035, P_(drum=200, **slam)),
                                  (0.12, P_(drum=500, **rear)), (0.165, P_(drum=700, **slam)),
                                  (0.31, P_(drum=1100, **rear)), (0.36, P_(drum=1300, **slam)),
                                  (0.46, P_(drum=1400, **slump)),
                                  (0.72, P_(drum=1440, **dict(slump, body=(14, 0, -3), magnet=(-34, 0, 8)))),
                                  (0.92, P_(drum=1440, **slump)), (1.0, P_(drum=1440))]),
    }
