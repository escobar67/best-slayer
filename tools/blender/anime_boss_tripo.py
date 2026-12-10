"""Clips des 3 boss Tripo riggés (rig_boss_tripo.py) : idle, move, intro, phase, hit, stunned, death (+ recover pour
l'Astrarique) et windup_<attaque> / attack_<attaque> pour chaque attaque de bosses.json, mêmes noms que les anciens
`*_rig.glb` (sons `bos_<boss>_<clip>` d'audio.json inchangés). Relit le GLB rigué, pose les clips par images clés
et réécrit le GLB avec ses animations (textures en WEBP : le JPEG sRGB de Blender est illisible par Godot 4.7.2).

Les opérations sont données dans le repère du monde Blender (avant du boss = -Y, haut = +Z, gauche du boss = +X),
autour de la tête de l'os, comme pose_test_boss_tripo.py :
  ("rot", axe, degrés)   rotation ; sur l'axe X, + baisse l'avant (et ramène un pied vers l'arrière)
  ("move", (x, y, z))    translation en m (avant le `scale` de bosses.json)
  ("scale", f)           échelle uniforme
  ("petals", degrés)     (Astrarique) ouvre les 10 pétales vers l'extérieur
Usage :
  python3 tools/blender/anime_boss_tripo.py -- <crapaud|rouages|arcanique|robot> <rig.glb> <sortie.glb>
"""
import math
import sys

import bpy
import mathutils

V = mathutils.Vector
M = mathutils.Matrix
FPS = 30
X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


def R(axis, deg):
    return ("rot", axis, deg)


def T(x, y, z):
    return ("move", (x, y, z))


def S(f):
    return ("scale", f)


def P(*poses, **bones):
    """Fusionne des poses (os -> liste d'opérations) ; les mots-clés ajoutent une opération ou une liste à un os."""
    out = {}
    for pose in poses + (bones,):
        for bone, ops in pose.items():
            ops = ops if isinstance(ops, list) else [ops]
            out.setdefault(bone, []).extend(ops)
    return out


# --- Mère-Crachat (le Crapaud) ---------------------------------------------------------------------------------------

def crapaud():
    def leg(which, side, swing=0.0, lift=0.0):
        s = 1 if side == "L" else -1
        return {f"leg_{which}_{side}": [R(X, -swing), R(Y, -lift * s)]}

    def legs(swing_a=0.0, lift_a=0.0, swing_b=0.0, lift_b=0.0, splay=0.0):
        # Paires diagonales : A = avant gauche + arrière droite, B = avant droite + arrière gauche
        return P(leg("F", "L", swing_a, lift_a + splay), leg("B", "R", swing_a, lift_a + splay),
                 leg("F", "R", swing_b, lift_b + splay), leg("B", "L", swing_b, lift_b + splay))

    def mouth(jaw):
        # Gueule modelée ouverte : jaw < 0 ferme. Le canon rentre avant que les lèvres se joignent.
        ops = {"jaw": R(X, jaw)}
        if jaw < -8:
            ops["canon"] = T(0, min(0.55, (-jaw - 8) / 22 * 0.55), 0)
        return ops

    rest = {}
    breathe = P(mouth(-14), throat=S(1.12), spine=R(X, -2), shell=T(0, 0, 0.02))
    low = P(legs(splay=-6), pelvis=T(0, 0, -0.22), spine=R(X, 6), **mouth(-20))
    roar = P(legs(splay=10), mouth(16), spine=R(X, -16), head=R(X, -12), throat=S(1.35), shell=R(X, -6),
             pelvis=T(0, 0, 0.06))
    slump = P(legs(splay=-10), mouth(10), pelvis=T(0, 0, -0.16), spine=[R(X, 10), R(Y, 8)], head=R(X, 14))
    aim_up = P(mouth(-12), spine=R(X, -14), head=R(X, -6), shell=R(X, -10),
               stack_1=S(0.82), stack_2=S(0.82), stack_3=S(0.82))
    jet_ready = P(mouth(14), legs(splay=6), pelvis=T(0, 0, -0.08), spine=R(X, 4), head=R(X, -4), throat=S(1.5),
                  canon=T(0, -0.15, 0))
    jet = P(mouth(18), legs(splay=6), pelvis=T(0, 0, -0.08), spine=R(X, 3), throat=S(1.3), canon=T(0, -0.18, 0))
    brood_ready = P(mouth(-30), legs(splay=-8), pelvis=T(0, 0, -0.12), spine=R(X, 4),
                    shell=[R(X, -16), T(0, 0, 0.1)], throat=S(0.95))
    heave = P(mouth(-28), legs(splay=-4), pelvis=T(0, 0, -0.06), shell=[R(X, -26), T(0, 0, 0.2)], spine=R(X, -4))
    gape = P(mouth(22), legs(splay=4), spine=R(X, -8), head=R(X, -10), throat=S(1.25))
    return {
        "idle": (2.6, [(0.0, rest), (0.5, breathe), (1.0, rest)]),
        "move": (0.9, [(0.0, P(legs(-14, 10, 12, 0), pelvis=T(0, 0, 0.03), spine=R(Y, 3))),
                       (0.25, P(legs(0, 0, 0, 0), pelvis=T(0, 0, -0.02), **mouth(-6))),
                       (0.5, P(legs(12, 0, -14, 10), pelvis=T(0, 0, 0.03), spine=R(Y, -3))),
                       (0.75, P(legs(0, 0, 0, 0), pelvis=T(0, 0, -0.02), **mouth(-6))),
                       (1.0, P(legs(-14, 10, 12, 0), pelvis=T(0, 0, 0.03), spine=R(Y, 3)))]),
        "intro": (2.0, [(0.0, low), (0.3, low), (0.55, P(legs(splay=4), mouth(4), pelvis=T(0, 0, 0.08))),
                        (0.7, roar), (0.8, P(roar, head=R(Z, 8))), (0.9, P(roar, head=R(Z, -8))), (1.0, rest)]),
        "phase": (1.4, [(0.0, rest), (0.2, low), (0.45, roar), (0.6, P(roar, head=R(Z, 9))),
                        (0.75, P(roar, head=R(Z, -9))), (1.0, rest)]),
        "hit": (0.36, [(0.0, rest), (0.3, P(mouth(10), spine=[R(X, 7), R(Y, 5)], head=R(X, 6), throat=S(0.9))),
                       (1.0, rest)]),
        "stunned": (1.8, [(0.0, slump), (0.5, P(slump, head=R(Z, 10), spine=R(Y, 3))), (1.0, slump)]),
        "death": (2.2, [(0.0, rest), (0.15, roar), (0.4, slump),
                        (0.7, P(legs(splay=24), mouth(20), pelvis=[T(0.1, 0, -0.45), R(Y, 18)], spine=R(X, 14),
                                head=R(X, 20), shell=R(X, 8))),
                        (1.0, P(legs(splay=28), mouth(22), pelvis=[T(0.12, 0, -0.5), R(Y, 22)], spine=R(X, 16),
                                head=R(X, 24), shell=R(X, 10), throat=S(0.8)))]),
        "windup_mortar": (1.0, [(0.0, rest), (0.6, aim_up), (1.0, P(aim_up, throat=S(1.2), pelvis=T(0, 0, -0.05)))]),
        "attack_mortar": (0.7, [(0.0, aim_up),
                                (0.12, P(aim_up, stack_1=[S(1.3), R(X, 12)], spine=R(X, 3))), (0.3, aim_up),
                                (0.42, P(aim_up, stack_2=[S(1.3), R(X, 12)], spine=R(X, 3))), (0.6, aim_up),
                                (0.72, P(aim_up, stack_3=[S(1.3), R(X, 12)], spine=R(X, 3))),
                                (1.0, P(mouth(-8)))]),
        "windup_jet": (1.0, [(0.0, rest), (0.6, jet_ready), (1.0, P(jet_ready, throat=S(1.25)))]),
        "attack_jet": (0.8, [(0.0, jet), (0.25, P(jet, head=R(Z, 10), throat=S(0.85))), (0.5, P(jet, head=R(Z, -10))),
                             (0.75, P(jet, head=R(Z, 6), throat=S(0.9))), (1.0, jet)]),
        "windup_brood": (1.0, [(0.0, rest), (0.55, brood_ready), (0.8, P(brood_ready, spine=R(Y, 4))),
                               (1.0, brood_ready)]),
        "attack_brood": (0.9, [(0.0, brood_ready), (0.15, heave), (0.35, brood_ready), (0.5, heave),
                               (0.7, brood_ready), (0.82, heave), (1.0, rest)]),
        "windup_gulp": (1.0, [(0.0, rest), (0.5, P(mouth(8), pelvis=T(0, 0, -0.06), throat=S(1.1))), (1.0, gape)]),
        "attack_gulp": (0.7, [(0.0, gape), (0.25, P(gape, throat=S(1.45), spine=R(Y, 3))),
                              (0.5, P(gape, head=R(X, -14), spine=R(Y, -3))), (0.75, P(gape, throat=S(1.5))),
                              (1.0, gape)]),
    }


# --- Grand Recycleur (les Rouages) -----------------------------------------------------------------------------------

def rouages():
    def arm(side, lift=0.0, out=0.0, bend=0.0):
        s = 1 if side == "L" else -1
        return {f"shoulder_{side}": [R(X, -lift), R(Y, -out * s)], f"fore_{side}": R(X, -bend)}

    def claws(opened):
        return {"claw_up_L": R(Y, -opened), "claw_low_L": R(Y, opened),
                "claw_up_R": R(Y, opened), "claw_low_R": R(Y, -opened)}

    def leg(side, swing=0.0, knee=0.0):
        return {f"thigh_{side}": R(X, -swing), f"shin_{side}": R(X, knee), f"foot_{side}": R(X, -knee * 0.4)}

    def crouch(d):   # hanches descendues de d m : les genoux plient
        k = d * 160
        return P(leg("L", k * 0.55, k), leg("R", k * 0.55, k), hips=T(0, 0, -d))

    def spin(deg):
        return {"saw_L": R(Y, deg), "saw_R": R(Y, -deg)}

    rest = {}
    breathe = P(arm("L", 4, 0, 4), arm("R", 4, 0, 4), chest=R(X, -2), crane=R(X, -4), magnet=R(X, -4))
    roar = P(arm("L", 55, 30, 30), arm("R", 55, 30, 30), claws(30), chest=R(X, -18), press=R(X, -30),
             crane=R(X, -14), hips=T(0, 0, 0.04))
    slump = P(crouch(0.14), arm("L", -6, -4, -10), arm("R", -6, -4, -10), chest=[R(X, 18), R(Y, 6)], press=R(X, -12))
    claws_up = P(arm("L", 70, 10, 35), arm("R", 70, 10, 35), claws(32), chest=R(X, -10), hips=T(0, 0, 0.03))
    claws_down = P(crouch(0.08), arm("L", 18, 0, -10), arm("R", 18, 0, -10), claws(-4), chest=R(X, 16))
    press_up = P(arm("L", 30, 30, 20), arm("R", 30, 30, 20), chest=R(X, -16), press=T(0, 0.05, 0.22),
                 hips=T(0, 0, 0.05))
    press_down = P(crouch(0.16), arm("L", -4, 20, 0), arm("R", -4, 20, 0), chest=R(X, 20), press=T(0, -0.25, -0.2))
    cubes_ready = P(crouch(0.06), arm("L", 10, 25, 10), arm("R", 10, 25, 10), chest=R(X, -6), press=R(X, -14))
    cubes_out = P( arm("L", 6, 30, 6), arm("R", 6, 30, 6),chest=R(X, 6), press=R(X, -55), hips=T(0, 0.04, 0))
    saws_ready = P(arm("L", 20, 40, 40), arm("R", 20, 40, 40), crouch(0.05), chest=R(X, -6))
    magnet_up = P( arm("L", 15, 35, 10), arm("R", 15, 35, 10),crane=R(X, 40), magnet=R(X, -40), chest=R(X, -8))
    melt_up = P(arm("L", 85, 45, 20), arm("R", 85, 45, 20), claws(25), chest=R(X, -22), press=R(X, -20),
                crane=R(X, -20), hips=T(0, 0, 0.05))

    def walk(ph):
        return P(leg("L", 22 * ph, 18 if ph < 0 else 4), leg("R", -22 * ph, 18 if ph > 0 else 4),
                 arm("L", -10 * ph, 0, 6), arm("R", 10 * ph, 0, 6), chest=R(Z, 4 * ph), hips=T(0, 0, -0.03))

    def walk_mid(ph):
        lifted = "L" if ph > 0 else "R"
        planted = "R" if ph > 0 else "L"
        return P(leg(lifted, 6, 40), leg(planted, -6, 2), chest=R(Z, 2 * ph), hips=T(0, 0, 0.03))

    return {
        "idle": (2.4, [(0.0, rest), (0.5, breathe), (1.0, rest)]),
        "move": (1.0, [(0.0, walk(1)), (0.25, walk_mid(-1)), (0.5, walk(-1)), (0.75, walk_mid(1)), (1.0, walk(1))]),
        "intro": (2.2, [(0.0, P(crouch(0.2), arm("L", -6, 0, 0), arm("R", -6, 0, 0), chest=R(X, 24))),
                        (0.35, P(crouch(0.2), chest=R(X, 24))), (0.6, roar), (0.75, P(roar, chest=R(Z, 6))),
                        (0.88, P(roar, chest=R(Z, -6))), (1.0, rest)]),
        "phase": (1.6, [(0.0, rest), (0.25, P(crouch(0.12), chest=R(X, 18))), (0.5, roar), (0.7, P(roar, chest=R(Z, 7))),
                        (0.85, P(roar, chest=R(Z, -7))), (1.0, rest)]),
        "hit": (0.4, [(0.0, rest), (0.3, P( arm("L", 10, 10, 10), arm("R", 4, 6, 4),chest=[R(X, -8), R(Z, 5)],
                                           press=R(X, -8))), (1.0, rest)]),
        "stunned": (1.8, [(0.0, slump), (0.5, P(slump, chest=R(Z, 6), crane=R(X, 10))), (1.0, slump)]),
        # Mort (2026-12-10, retour de Juan David) : le coup fatal le rejette en arrière, bras écartés ; un dernier
        # rugissement, il recule d'un pas en titubant, les genoux cèdent, il tombe à genoux puis s'effondre en avant,
        # les pinces au sol, la grue et le four affaissés
        "death": (3.6, [(0.0, rest),
                        (0.05, P(arm("L", 25, 30, 25), arm("R", 20, 25, 20), claws(20), chest=[R(X, -16), R(Z, 6)],
                                 crane=R(X, -12), hips=T(0, 0.06, 0.02))),
                        (0.14, P(roar, chest=R(Z, -5))),
                        (0.22, P(roar, chest=R(Z, 7), crane=R(X, -6))),
                        (0.3, P(leg("L", -14, 8), leg("R", 10, 22), arm("L", 20, 35, 10), arm("R", 5, 20, 5),
                                claws(10), chest=[R(X, -8), R(Z, -6)], hips=T(0, 0.12, -0.04), crane=R(X, 6))),
                        (0.38, P(crouch(0.16), arm("L", 0, 15, -5), arm("R", 8, 25, 0), chest=[R(X, 12), R(Z, 8)],
                                 press=R(X, -14), crane=R(X, 14))),
                        (0.46, P(crouch(0.34), arm("L", -8, 10, -12), arm("R", -8, 10, -12), chest=[R(X, 22), R(Z, 4)],
                                 press=R(X, -20), crane=R(X, 22))),
                        (0.52, P(crouch(0.46), arm("L", -4, 14, -10), arm("R", -4, 14, -10), chest=[R(X, 28), R(Y, 6)],
                                 press=R(X, -26), crane=R(X, 26))),
                        (0.57, P(crouch(0.43), arm("L", -8, 12, -14), arm("R", -8, 12, -14), chest=[R(X, 22), R(Y, 5)],
                                 press=R(X, -22), crane=R(X, 20))),
                        (0.68, P(crouch(0.45), arm("L", -10, 12, -16), arm("R", -10, 12, -16),
                                 chest=[R(X, 26), R(Y, 8)], press=R(X, -26), crane=R(X, 28))),
                        (0.82, P(crouch(0.46), arm("L", 25, 18, -6), arm("R", 25, 18, -6), claws(-6),
                                 hips=[R(X, 18), T(0, -0.12, -0.04)], chest=[R(X, 44), R(Y, 10)], press=R(X, -38),
                                 crane=R(X, 40))),
                        (0.89, P(crouch(0.47), arm("L", 32, 22, -2), arm("R", 32, 22, -2), claws(-8),
                                 hips=[R(X, 24), T(0, -0.18, -0.08)], chest=[R(X, 52), R(Y, 12)], press=R(X, -44),
                                 crane=R(X, 48))),
                        (0.94, P(crouch(0.47), arm("L", 30, 22, -4), arm("R", 30, 22, -4), claws(-8),
                                 hips=[R(X, 22), T(0, -0.17, -0.06)], chest=[R(X, 49), R(Y, 12)], press=R(X, -42),
                                 crane=R(X, 44))),
                        (1.0, P(crouch(0.47), arm("L", 31, 22, -3), arm("R", 31, 22, -3), claws(-8),
                                hips=[R(X, 23), T(0, -0.18, -0.07)], chest=[R(X, 51), R(Y, 12)], press=R(X, -44),
                                crane=R(X, 50)))]),
        "windup_claws": (1.0, [(0.0, rest), (0.6, claws_up), (1.0, P(claws_up, chest=R(X, -14)))]),
        "attack_claws": (0.8, [(0.0, claws_up), (0.2, claws_down), (0.55, P(claws_down, claws(-6))), (1.0, rest)]),
        "windup_press": (1.0, [(0.0, rest), (0.6, press_up), (1.0, P(press_up, chest=R(X, -20)))]),
        "attack_press": (0.8, [(0.0, press_up), (0.18, press_down), (0.6, press_down), (1.0, rest)]),
        "windup_cubes": (1.0, [(0.0, rest), (0.4, cubes_ready), (0.6, P(cubes_ready, chest=R(Z, 4))),
                               (0.8, P(cubes_ready, chest=R(Z, -4))), (1.0, cubes_ready)]),
        "attack_cubes": (0.8, [(0.0, cubes_ready), (0.2, cubes_out), (0.5, P(cubes_out, chest=R(X, 10))),
                               (0.7, cubes_out), (1.0, rest)]),
        "windup_saws": (1.0, [(0.0, rest), (0.25, P(saws_ready, spin(60))), (0.5, P(saws_ready, spin(150))),
                              (0.75, P(saws_ready, spin(270))), (1.0, P(saws_ready, spin(360)))]),
        "attack_saws": (0.8, [(0.0, P(saws_ready, spin(0), chest=R(Z, -20))),
                              (0.2, P(saws_ready, spin(90), chest=R(Z, -8))),
                              (0.4, P(saws_ready, spin(180), chest=R(Z, 12))),
                              (0.6, P(saws_ready, spin(270), chest=R(Z, 22))),
                              (0.8, P(saws_ready, spin(330), chest=R(Z, 10))),
                              (1.0, P(spin(360)))]),
        "windup_magnet": (1.0, [(0.0, rest), (0.6, magnet_up), (1.0, P(magnet_up, crane=R(X, 8)))]),
        "attack_magnet": (0.8, [(0.0, magnet_up), (0.25, P(magnet_up, magnet=R(X, -6), chest=R(X, 4))),
                                (0.5, P(magnet_up, magnet=R(X, 4))), (0.75, P(magnet_up, magnet=R(X, -6))),
                                (1.0, rest)]),
        "windup_meltdown": (1.2, [(0.0, rest), (0.5, P(crouch(0.12), chest=R(X, 14))), (1.0, melt_up)]),
        "attack_meltdown": (1.0, [(0.0, melt_up), (0.2, P(melt_up, chest=R(Z, 5))), (0.4, P(melt_up, chest=R(Z, -5))),
                                  (0.6, P(melt_up, chest=R(Z, 5))), (0.8, P(crouch(0.1), chest=R(X, 12))),
                                  (1.0, rest)]),
    }


# --- Astrarique (l'Arcanique) -----------------------------------------------------------------------------------------

def arcanique():
    def plates(up=0.0, low=0.0):
        # Plaques : + les couche vers le sol (Cadran), - les relève
        return {"plate_up_L": R(Y, -up), "plate_up_R": R(Y, up), "plate_low_L": R(Y, -low), "plate_low_R": R(Y, low)}

    def ring(deg, tilt=0.0):
        return {"ring": [R(Z, deg), R(X, tilt)]}

    rest = {}
    hover_up = P(hover=T(0, 0, 0.06), ring=R(Z, 8), chain_1=R(X, 4))
    closed = P(plates(-8, -8), core=T(0, 0, -0.04))
    opened = P(plates(20, 25), {"_petals": ("petals", 38)}, core=T(0, 0, -0.08), hover=T(0, 0, -0.1),
               chain_1=R(X, 6))
    flare = P(plates(-30, -20), {"_petals": ("petals", 22)}, hover=T(0, 0, 0.18), core=T(0, 0, 0.06),
              ring=R(X, -10))
    fallen = P( plates(45, 50), {"_petals": ("petals", 30)},hover=T(0, 0, -1.02), ring=[R(X, 18), R(Y, 10)],
               chain_1=R(Y, 60), crown=R(X, 20))
    dial = P(plates(55, 40), hover=T(0, 0, -0.12), ring=R(X, 4))
    align_ready = P( plates(-35, -25),core=T(0, 0, 0.18), hover=T(0, 0, 0.08), crown=R(X, -4))

    def orbit(deg):
        return P(ring(deg, -6), hover=T(0, 0, 0.04))

    def swing(deg):
        return {"chain_1": R(X, deg), "chain_2": R(X, deg * 0.35)}

    return {
        "idle": (3.0, [(0.0, rest), (0.5, hover_up), (1.0, rest)]),
        "move": (1.2, [(0.0, P(hover=R(X, 8), chain_1=R(X, -10))), (0.5, P(hover=[R(X, 8), T(0, 0, 0.05)],
                                                                          chain_1=R(X, -14))),
                       (1.0, P(hover=R(X, 8), chain_1=R(X, -10)))]),
        "intro": (2.0, [(0.0, P(fallen, {"_petals": ("petals", 0)})), (0.4, P( plates(20, 20),hover=T(0, 0, -0.5))),
                        (0.7, flare), (0.85, P(flare, ring=R(Z, 40))), (1.0, rest)]),
        "phase": (1.4, [(0.0, rest), (0.3, P(closed, hover=T(0, 0, -0.1))), (0.6, flare), (0.8, P(flare, ring=R(Z, 45))),
                        (1.0, rest)]),
        "hit": (0.36, [(0.0, rest), (0.3, P(hover=[R(X, -8), R(Y, 5)], chain_1=R(X, 12), ring=R(X, 6))), (1.0, rest)]),
        "recover": (1.6, [(0.0, opened), (0.5, P(opened, hover=T(0, 0, -0.04), ring=R(Z, 6))), (1.0, opened)]),
        "stunned": (1.8, [(0.0, P(opened, hover=[T(0, 0, -0.45), R(Y, 10)], chain_1=R(Y, 20))),
                          (0.5, P(opened, hover=[T(0, 0, -0.5), R(Y, -6)], chain_1=R(Y, -15))),
                          (1.0, P(opened, hover=[T(0, 0, -0.45), R(Y, 10)], chain_1=R(Y, 20)))]),
        # Mort (2026-12-10, retour de Juan David) : sursaut au coup fatal, spasme lumineux qui la soulève, deux
        # convulsions de l'anneau, puis la gravité reprend : chute lourde, impact, rebond, l'anneau bascule et se pose
        "death": (3.4, [(0.0, rest),
                        (0.05, P(hover=[R(X, -12), R(Y, 6)], ring=R(Z, -18), chain_1=R(X, 22), crown=R(X, -8))),
                        (0.15, P(flare, ring=R(Z, 25))),
                        (0.24, P(flare, hover=[T(0, 0, 0.12), R(Y, -9)], ring=[R(Z, 45), R(X, -16)],
                                 core=T(0, 0, 0.06), chain_1=R(X, -16))),
                        (0.31, P(flare, hover=[T(0, 0, 0.08), R(Y, 8), R(X, 5)], ring=[R(Z, 58), R(X, 10)],
                                 chain_1=R(X, 14))),
                        (0.38, P(closed, hover=[T(0, 0, 0.06), R(Y, -6)], ring=[R(Z, 66), R(X, -8)],
                                 chain_1=R(X, -10))),
                        (0.47, P(plates(15, 15), {"_petals": ("petals", 12)}, hover=[T(0, 0, -0.45), R(X, 8), R(Y, 6)],
                                 ring=[R(Z, 70), R(X, 14)], chain_1=R(X, -40), crown=R(X, -10))),
                        (0.54, P(plates(55, 60), {"_petals": ("petals", 36)}, hover=[T(0, 0, -1.1), R(Y, 13), R(X, 5)],
                                 ring=[R(X, 26), R(Y, 12)], chain_1=R(Y, 70), crown=R(X, 28), core=T(0, 0, -0.1))),
                        (0.61, P(plates(40, 45), {"_petals": ("petals", 26)}, hover=[T(0, 0, -0.88), R(Y, 12)],
                                 ring=[R(X, 14), R(Y, 8)], chain_1=R(Y, 45), crown=R(X, 12))),
                        (0.7, P(fallen, hover=[R(Y, 14), T(0, 0, -0.03)], ring=R(X, 6))),
                        (0.8, P(fallen, hover=[R(Y, 14), T(0, 0, -0.04)], ring=[R(X, 14), R(Y, 6)])),
                        (1.0, P(fallen, hover=[R(Y, 14), T(0, 0, -0.04)], ring=[R(X, 16), R(Y, 8)],
                                crown=R(X, 6)))]),
        "windup_orbits": (1.0, [(0.0, rest), (0.5, P(closed, ring(30, -6))), (1.0, P(closed, ring(90, -8)))]),
        "attack_orbits": (0.9, [(0.0, orbit(0)), (0.17, orbit(60)), (0.33, orbit(120)), (0.5, orbit(180)),
                                (0.67, orbit(240)), (0.83, orbit(300)), (1.0, orbit(360))]),
        "windup_pendulum": (1.0, [(0.0, rest), (0.6, P(closed, swing(-30))), (1.0, P(closed, swing(-42)))]),
        "attack_pendulum": (1.2, [(0.0, P(closed, swing(-40))), (0.25, P(closed, swing(0))),
                                  (0.5, P(closed, swing(40))), (0.75, P(closed, swing(0))),
                                  (1.0, P(closed, swing(-40)))]),
        "windup_alignment": (1.0, [(0.0, rest), (0.6, align_ready), (1.0, P(align_ready, core=T(0, 0, 0.06)))]),
        "attack_alignment": (0.8, [(0.0, align_ready), (0.15, P(align_ready, core=T(0, -0.1, 0.04), hover=R(X, 6))),
                                   (0.7, P(align_ready, hover=R(X, 4))), (1.0, rest)]),
        "windup_dial": (1.0, [(0.0, rest), (0.6, P(plates(-25, -15), hover=T(0, 0, 0.2))),
                              (1.0, P(plates(-30, -20), hover=T(0, 0, 0.26)))]),
        "attack_dial": (0.8, [(0.0, P(plates(-30, -20), hover=T(0, 0, 0.26))), (0.2, dial),
                              (0.4, P(dial, ring=R(Z, 30))), (0.7, P(dial, ring=R(Z, 60))), (1.0, rest)]),
    }


# --- Contremaître (robot steampunk, squelette Mixamo de Tripo) -------------------------------------------------------

def robot():
    """Squelette humanoïde Mixamo (bos_contremaitre_robot.glb, PR 286), modèle en T. Toutes les poses partent de
    `stand` (bras baissés). Main droite : le marteau (Pilon) ; main gauche : la chaîne et le crochet (Grappin,
    Chaîne), dont les 5 os ne sont jamais animés ici : chaine_vivante.gd les simule."""
    def b(name):
        return "mixamorig:" + name

    def bones(**k):
        return {b(n): v for n, v in k.items()}

    def arm(side, down=70.0, fwd=0.0, out=0.0, elbow=15.0, twist=0.0):
        s = 1 if side == "Left" else -1
        # down : du T vers le bas ; fwd : lève vers l'avant (bras baissé) ; out : écarte ; elbow : plie vers l'avant
        return {b(side + "Arm"): [R(Y, down * s), R(X, -fwd), R(Y, -out * s), R(Z, twist * s)],
                b(side + "ForeArm"): R(X, -elbow)}

    def leg(side, swing=0.0, knee=0.0):
        return {b(side + "UpLeg"): R(X, -swing), b(side + "Leg"): R(X, knee), b(side + "Foot"): R(X, -knee * 0.3)}

    def crouch(d):
        k = d * 140
        return P(leg("Left", k * 0.5, k), leg("Right", k * 0.5, k), {b("Hips"): T(0, 0, -d)})

    stand = P(arm("Left", elbow=20), arm("Right", elbow=20))
    breathe = P(arm("Left", 66, 4, 0, 24), arm("Right", 66, 4, 0, 24),
                bones(Spine1=R(X, -2), Head=R(X, -3), Hips=T(0, 0, 0.015)))
    roar = P(arm("Left", 20, 30, 30, 50), arm("Right", 20, 30, 30, 50), crouch(0.06),
             bones(Spine1=R(X, -14), Spine2=R(X, -6), Head=R(X, -16)))
    slump = P(arm("Left", 80, -6, 0, 6), arm("Right", 80, -6, 0, 6), crouch(0.2),
              bones(Spine=R(X, 18), Spine1=R(X, 10), Head=[R(X, 20), R(Y, 8)]))
    pilon_up = P(arm("Left", 60, 10, 15, 20), arm("Right", 70, 165, 0, 30), crouch(0.04),
                 bones(Spine1=[R(X, -12), R(Z, 10)], Head=R(X, -6)))
    pilon_down = P(arm("Left", 50, 0, 25, 20), arm("Right", 70, 45, 0, 5), crouch(0.28),
                   bones(Spine=R(X, 22), Spine1=[R(X, 12), R(Z, -6)], Head=R(X, -10)))
    hook_back = P(arm("Left", 50, -45, 20, 40), arm("Right", 66, 20, 0, 40), crouch(0.08),
                  bones(Spine1=R(Z, 25), Spine2=R(X, -6), Head=R(Z, -15)))
    hook_throw = P(arm("Left", 15, 80, 0, 0), arm("Right", 72, -10, 0, 20), leg("Left", 20, 10),
                   bones(Spine1=[R(Z, -20), R(X, 10)], Head=R(Z, 10)))
    chain_ready = P(arm("Left", 15, 0, 15, 5), arm("Right", 66, 25, 0, 50), crouch(0.12),
                    bones(Spine1=R(Z, 30), Head=R(Z, -20)))
    furnace_ready = P(arm("Left", 30, -10, 40, 40), arm("Right", 30, -10, 40, 40), crouch(0.05),
                      bones(Spine1=R(X, -18), Spine2=R(X, -8), Head=R(X, -18)))
    furnace_blast = P(arm("Left", 40, 20, 50, 20), arm("Right", 40, 20, 50, 20), crouch(0.12),
                      bones(Spine1=R(X, 14), Spine2=R(X, 8), Head=R(X, -6)))

    def walk(ph):
        return P(leg("Left", 24 * ph, 20 if ph < 0 else 4), leg("Right", -24 * ph, 20 if ph > 0 else 4),
                 arm("Left", 70, -16 * ph, 0, 20), arm("Right", 70, 16 * ph, 0, 20),
                 bones(Hips=[T(0, 0, -0.03), R(Z, 5 * ph)], Spine1=R(Z, -6 * ph)))

    def walk_mid(ph):
        lifted, planted = ("Left", "Right") if ph > 0 else ("Right", "Left")
        return P(leg(lifted, 8, 45), leg(planted, -6, 3), stand, bones(Hips=T(0, 0, 0.03)))

    def spin(deg):
        return P(chain_ready, bones(Hips=R(Z, deg)))

    return {
        "idle": (2.4, [(0.0, stand), (0.5, breathe), (1.0, stand)]),
        "move": (1.1, [(0.0, walk(1)), (0.25, walk_mid(-1)), (0.5, walk(-1)), (0.75, walk_mid(1)), (1.0, walk(1))]),
        "intro": (2.0, [(0.0, slump), (0.35, slump), (0.6, roar), (0.75, P(roar, bones(Head=R(Z, 10)))),
                        (0.88, P(roar, bones(Head=R(Z, -10)))), (1.0, stand)]),
        "phase": (1.4, [(0.0, stand), (0.25, P(crouch(0.15), stand, bones(Spine=R(X, 15)))), (0.5, roar),
                        (0.75, P(roar, bones(Spine1=R(Z, 8)))), (1.0, stand)]),
        "hit": (0.36, [(0.0, stand), (0.3, P(arm("Left", 60, 10, 10, 30), arm("Right", 60, 10, 10, 30),
                                             bones(Spine1=[R(X, -10), R(Z, 6)], Head=R(X, -12)))), (1.0, stand)]),
        "stunned": (1.8, [(0.0, slump), (0.5, P(slump, bones(Head=R(Z, 12), Spine1=R(Z, 5)))), (1.0, slump)]),
        # Mort (2026-12-10, retour de Juan David) : rejeté en arrière par le coup fatal, un dernier rugissement, il
        # titube d'un pas, le marteau l'entraîne, les genoux cèdent, il tombe à genoux puis bascule face contre terre
        "death": (3.6, [(0.0, stand),
                        (0.05, P(arm("Left", 35, 20, 35, 40), arm("Right", 45, 10, 30, 30),
                                 bones(Spine1=R(X, -14), Spine2=R(X, -6), Head=R(X, -18), Hips=T(0, 0.06, 0)))),
                        (0.14, roar),
                        (0.22, P(roar, bones(Head=R(Z, 12), Spine1=R(Z, -5)))),
                        (0.3, P(leg("Left", -16, 10), leg("Right", 10, 24), arm("Left", 55, 0, 25, 25),
                                arm("Right", 75, 20, 0, 30),
                                bones(Spine1=[R(X, -6), R(Z, -9)], Head=R(Z, 8), Hips=T(0, 0.12, -0.04)))),
                        (0.38, P(crouch(0.2), arm("Left", 70, -4, 10, 12), arm("Right", 82, 6, 0, 10),
                                 bones(Spine=R(X, 14), Spine1=R(Z, 8), Head=R(X, 12)))),
                        (0.47, P(crouch(0.5), arm("Left", 82, -8, 8, 4), arm("Right", 85, -6, 6, 2),
                                 bones(Spine=R(X, 24), Spine1=R(X, 10), Head=R(X, 18)))),
                        (0.53, P(crouch(0.6), arm("Left", 84, -10, 10, 0), arm("Right", 85, -10, 10, 0),
                                 bones(Spine=R(X, 32), Spine1=R(X, 16), Head=R(X, 24)))),
                        (0.58, P(crouch(0.57), arm("Left", 82, -8, 10, 4), arm("Right", 85, -8, 8, 2),
                                 bones(Spine=R(X, 26), Spine1=R(X, 12), Head=R(X, 16)))),
                        (0.68, P(crouch(0.58), arm("Left", 85, -12, 12, 0), arm("Right", 85, -12, 12, 0),
                                 bones(Spine=R(X, 30), Spine1=R(X, 16), Head=[R(X, 28), R(Y, 6)]))),
                        (0.82, P(crouch(0.6), arm("Left", 60, 30, 15, 10), arm("Right", 65, 25, 10, 5),
                                 bones(Hips=[R(X, 35), T(0, -0.3, -0.18)], Spine=R(X, 28), Spine1=R(X, 14),
                                       Head=R(X, 20)))),
                        (0.89, P(crouch(0.62), arm("Left", 30, 70, 20, 10), arm("Right", 35, 65, 15, 6),
                                 bones(Hips=[R(X, 74), T(0, -0.8, -0.62)], Spine=R(X, 18), Spine1=R(X, 8),
                                       Head=[R(X, -6), R(Y, 22)]))),
                        (0.94, P(crouch(0.62), arm("Left", 32, 66, 20, 12), arm("Right", 37, 62, 15, 8),
                                 bones(Hips=[R(X, 70), T(0, -0.76, -0.57)], Spine=R(X, 17), Spine1=R(X, 8),
                                       Head=[R(X, -4), R(Y, 24)]))),
                        (1.0, P(crouch(0.62), arm("Left", 30, 70, 22, 10), arm("Right", 35, 65, 16, 6),
                                bones(Hips=[R(X, 74), T(0, -0.8, -0.62)], Spine=R(X, 18), Spine1=R(X, 8),
                                      Head=[R(X, -6), R(Y, 28)])))]),
        "windup_hook": (1.0, [(0.0, stand), (0.6, hook_back), (1.0, P(hook_back, bones(Spine1=R(Z, 6))))]),
        "attack_hook": (0.7, [(0.0, hook_back), (0.2, hook_throw), (0.6, hook_throw), (1.0, stand)]),
        "windup_pilon": (1.0, [(0.0, stand), (0.6, pilon_up), (1.0, P(pilon_up, bones(Spine1=R(X, -4))))]),
        "attack_pilon": (0.8, [(0.0, pilon_up), (0.2, pilon_down), (0.5, pilon_down), (0.75, pilon_up),
                               (1.0, pilon_up)]),
        "windup_chain": (1.0, [(0.0, stand), (0.6, chain_ready), (1.0, P(chain_ready, bones(Spine1=R(Z, 8))))]),
        "attack_chain": (0.9, [(0.0, spin(0)), (0.17, spin(-60)), (0.33, spin(-120)), (0.5, spin(-180)),
                               (0.67, spin(-240)), (0.83, spin(-300)), (1.0, spin(-360))]),
        "windup_furnace": (1.0, [(0.0, stand), (0.6, furnace_ready), (1.0, P(furnace_ready, bones(Head=R(X, -6))))]),
        "attack_furnace": (0.8, [(0.0, furnace_ready), (0.2, furnace_blast),
                                 (0.5, P(furnace_blast, bones(Spine1=R(Z, 4)))),
                                 (0.75, P(furnace_blast, bones(Spine1=R(Z, -4)))), (1.0, stand)]),
    }


CLIPS = {"crapaud": crapaud, "rouages": rouages, "arcanique": arcanique, "robot": robot}


def apply(arm, pose):
    for name in [b.name for b in arm.data.bones]:   # parents avant enfants
        ops = list(pose.get(name, []))
        if name.startswith("petal_") and "_petals" in pose:
            pb = arm.pose.bones[name]
            t = arm.matrix_world @ pb.tail
            radial = V((t.x, t.y, 0)).normalized()
            for op in pose["_petals"]:
                ops.append(R(tuple(V((0, 0, 1)).cross(radial)), op[1]))
        if not ops:
            continue
        pb = arm.pose.bones[name]
        for op in ops:
            h = arm.matrix_world @ pb.head
            if op[0] == "rot":
                r = M.Rotation(math.radians(op[2]), 4, V(op[1]))
                pb.matrix = M.Translation(h) @ r @ M.Translation(-h) @ pb.matrix
            elif op[0] == "move":
                pb.matrix = M.Translation(V(op[1])) @ pb.matrix
            elif op[0] == "scale":
                pb.scale = pb.scale * op[1]
            bpy.context.view_layer.update()


def bake(arm, name, length, keys):
    action = bpy.data.actions.new(name)
    arm.animation_data_create()
    arm.animation_data.action = action
    frames = max(2, round(length * FPS))
    for t, pose in keys:
        for pb in arm.pose.bones:
            pb.matrix_basis = M()
        bpy.context.view_layer.update()
        apply(arm, pose)
        f = 1 + round(t * frames)
        for pb in arm.pose.bones:
            pb.rotation_mode = "QUATERNION"
            pb.keyframe_insert("location", frame=f)
            pb.keyframe_insert("rotation_quaternion", frame=f)
            pb.keyframe_insert("scale", frame=f)
    track = arm.animation_data.nla_tracks.new()
    track.name = name
    track.strips.new(name, 1, action)
    arm.animation_data.action = None


def main():
    boss, src, out = sys.argv[-3], sys.argv[-2], sys.argv[-1]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=src)
    for o in list(bpy.data.objects):
        if o.type == "MESH" and o.name.startswith("Icosphere"):
            bpy.data.objects.remove(o)
    arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
    bpy.context.scene.render.fps = FPS
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="POSE")
    clips = CLIPS[boss]()
    for name, (length, keys) in clips.items():
        bake(arm, name, length, keys)
    for pb in arm.pose.bones:
        pb.matrix_basis = M()
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", export_animation_mode="NLA_TRACKS",
                              export_image_format="WEBP", export_force_sampling=True, export_frame_range=False,
                              export_anim_single_armature=True, export_def_bones=False, export_yup=True)
    print(f"[{boss}] {len(clips)} clips -> {out}")


if __name__ == "__main__":
    main()
