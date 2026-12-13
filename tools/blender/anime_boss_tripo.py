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
  python3 tools/blender/anime_boss_tripo.py -- --recuire <boss> <*_tripo.glb animé> <sortie.glb>
      (refait seulement les clips d'un GLB déjà livré : anciens clips jetés, maillage, os et lueur gardés)
"""
import math
import sys

import json
import os

import bpy
import mathutils

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mort_physique  # noqa: E402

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


def AIM(x, y, z):
    """Oriente l'os (tête -> queue) vers la direction (x, y, z) du monde Blender, quelle que soit la pose de ses
    parents : pour les gestes amples des bras (lancer) que les rotations sur les axes du monde décrivent mal."""
    return ("aim", (x, y, z))


def P(*poses, **bones):
    """Fusionne des poses (os -> liste d'opérations) ; les mots-clés ajoutent une opération ou une liste à un os."""
    out = {}
    for pose in poses + (bones,):
        for bone, ops in pose.items():
            ops = ops if isinstance(ops, list) else [ops]
            out.setdefault(bone, []).extend(ops)
    return out


# --- Mère-Crachat (le Crapaud) ---------------------------------------------------------------------------------------

# Gueule : modelée grande ouverte, canon sorti. Fermer = canon rentré d'abord, puis mâchoire (sinon le canon traverse la
# lèvre). `o` : 0 fermée, 0,5 ouverte canon rentré, 1 telle que modelée, > 1 plus grande. Entre deux images clés qui
# changent de moitié (0 ↔ 1), passer par 0,5 : l'ordre canon puis mâchoire tient alors.
JAW_CLOSE = 30.0      # degrés pour joindre les lèvres
CANON_IN = 0.75       # m (échelle du modèle) : le tube rentre dans la gorge
LEGS = ("F_L", "F_R", "B_L", "B_R")


def crapaud():
    def mouth(o, canon=True):
        if o <= 0.5:
            jaw, out = -JAW_CLOSE * (1 - o / 0.5), 0.0
        elif o <= 1.0:
            jaw, out = 0.0, (o - 0.5) / 0.5
        else:
            jaw, out = (o - 1.0) * 60.0, 1.0
        if not canon:
            out = 0.0
        ops = {"jaw": R(X, jaw)}
        if out < 1.0:
            k = 1.0 - out
            ops["canon"] = [T(0, CANON_IN * k, 0), S(1.0 - 0.35 * k)]
        return ops

    def feet(**kw):
        # Pieds : plantés à leur place de repos par défaut (IK, plus de pattes sous le sol) ; un décalage (x, y, z) en m
        # depuis le repos les lève ou les déplace (gauche du boss = +X, avant = -Y)
        return {"_feet": [kw]}

    def lift(x=0.0, y=0.0, z=0.0):
        return (x, y, z)

    closed = P(mouth(0))
    sit = P(closed, pelvis=T(0, 0.02, -0.06))
    breathe = P(mouth(0), throat=S(1.32), pelvis=T(0, 0.02, -0.04), spine=R(X, -1.5), shell=T(0, 0, 0.015))
    crouch = P(mouth(0), pelvis=[T(0, 0.06, -0.2), R(X, 3)], spine=R(X, 5), head=R(X, 4))
    roar = P(mouth(1.25), spine=R(X, -14), head=R(X, -14), throat=S(1.55), shell=R(X, -5), pelvis=T(0, 0.04, 0.02))
    slump = P(mouth(0.5), pelvis=[T(0, 0.02, -0.26), R(Y, 7)], spine=[R(X, 8), R(Y, 5)], head=R(X, 16), throat=S(0.92))
    aim_up = P(mouth(0), pelvis=T(0, 0.08, -0.12), spine=R(X, -14), head=R(X, -6), shell=R(X, -10),
               stack_1=S(0.82), stack_2=S(0.82), stack_3=S(0.82))
    jet = P(mouth(1.1), pelvis=T(0, 0.1, -0.1), spine=R(X, 3), head=R(X, 5), throat=S(1.25))
    brood_ready = P(mouth(0), pelvis=T(0, 0.04, -0.18), spine=R(X, 4), shell=[R(X, -16), T(0, 0, 0.1)], throat=S(0.95))
    heave = P(mouth(0), pelvis=T(0, 0.02, -0.08), shell=[R(X, -26), T(0, 0, 0.2)], spine=R(X, -4))
    gape = P(mouth(1.3, canon=False), pelvis=T(0, 0.06, -0.08), spine=R(X, -8), head=R(X, -10), throat=S(1.3))
    # Sautillé de crapaud : les pattes arrière poussent, l'avant se lève, retombe sur les mains
    hop_crouch = P(closed, pelvis=[T(0, 0.06, -0.16), R(X, 4)], spine=R(X, 4))
    hop_push = P(closed, feet(F_L=lift(0, -0.16, 0.24), F_R=lift(0, -0.16, 0.24)),
                 pelvis=[T(0, -0.12, 0.16), R(X, -7)], spine=R(X, -6), head=R(X, -4), throat=S(0.95))
    hop_air = P(closed, feet(F_L=lift(0, -0.3, 0.14), F_R=lift(0, -0.3, 0.14), B_L=lift(0, 0.08, 0.2),
                             B_R=lift(0, 0.08, 0.2)), pelvis=[T(0, -0.18, 0.2), R(X, -3)], spine=R(X, -2))
    hop_land = P(closed, feet(B_L=lift(0, -0.06, 0.1), B_R=lift(0, -0.06, 0.1)),
                 pelvis=[T(0, -0.06, -0.12), R(X, 6)], spine=R(X, 7), head=R(X, 5), throat=S(1.1))
    splat = feet(F_L=lift(0.3, -0.12, 0), F_R=lift(-0.3, -0.12, 0), B_L=lift(0.32, 0.12, 0), B_R=lift(-0.32, 0.12, 0))
    # Mort : pattes écartées en étoile (à moitié pendant la chute)
    star = feet(F_L=lift(0.5, -0.3, 0), F_R=lift(-0.5, -0.3, 0), B_L=lift(0.55, 0.3, 0), B_R=lift(-0.55, 0.3, 0))
    star_half = feet(F_L=lift(0.25, -0.15, 0.05), F_R=lift(-0.25, -0.15, 0.05), B_L=lift(0.28, 0.15, 0.05),
                     B_R=lift(-0.28, 0.15, 0.05))

    # Mort : les pattes commencent à glisser vers l'extérieur, à plat sur le sol (la physique continue l'écart)
    slide_out = feet(F_L=lift(0.55, -0.3, 0), F_R=lift(-0.55, -0.3, 0), B_L=lift(0.5, 0.25, 0),
                     B_R=lift(-0.5, 0.25, 0))
    slide_half = feet(F_L=lift(0.2, -0.1, 0), F_R=lift(-0.2, -0.1, 0), B_L=lift(0.18, 0.08, 0),
                      B_R=lift(-0.18, 0.08, 0))

    def dead_jaw(k):
        # Mâchoire qui retombe sur le canon resté sorti : fermée à 55 % (au-delà, la lèvre traverserait le tube)
        return {"jaw": R(X, -JAW_CLOSE * 0.55 * k)}

    CRAPAUD_FLAT.clear()
    CRAPAUD_FLAT.update(P(star, dead_jaw(1.0), pelvis=[T(0.06, 0.02, -0.85), R(Y, 8)], spine=R(X, 12),
                          head=R(X, 18), shell=R(X, 6), throat=S(0.7)))
    return {
        "idle": (2.6, [(0.0, sit), (0.35, breathe), (0.55, P(breathe, throat=S(1.12))), (0.7, breathe), (1.0, sit)]),
        "move": (0.9, [(0.0, hop_crouch), (0.3, hop_push), (0.5, hop_air), (0.72, hop_land), (1.0, hop_crouch)]),
        "hop": (0.8, [(0.0, hop_crouch), (0.12, P(closed, pelvis=[T(0, 0.08, -0.26), R(X, 6)], spine=R(X, 6))),
                      (0.3, P(closed, feet(F_L=lift(0, -0.2, 0.1), F_R=lift(0, -0.2, 0.1), B_L=lift(0, 0.3, -0.25),
                                           B_R=lift(0, 0.3, -0.25)), pelvis=[T(0, -0.1, 0.18), R(X, -10)],
                                  spine=R(X, -8), head=R(X, -8))),
                      (0.6, P(closed, feet(F_L=lift(0, -0.32, 0.05), F_R=lift(0, -0.32, 0.05), B_L=lift(0, 0.12, 0.3),
                                           B_R=lift(0, 0.12, 0.3)), pelvis=T(0, -0.08, 0.12), spine=R(X, -2),
                                  throat=S(1.2))),
                      (0.82, P(closed, pelvis=[T(0, 0.0, -0.3), R(X, 6)], spine=R(X, 9), head=R(X, 8), throat=S(1.3))),
                      (1.0, sit)]),
        "intro": (2.0, [(0.0, crouch), (0.3, crouch), (0.5, P(mouth(0.5), pelvis=T(0, 0.02, 0.04))),
                        (0.62, P(mouth(1.0), pelvis=T(0, 0.02, 0.03), throat=S(1.3))), (0.72, roar),
                        (0.8, P(roar, head=R(Z, 8))), (0.88, P(roar, head=R(Z, -8))), (0.94, P(mouth(0.5))),
                        (1.0, sit)]),
        "phase": (1.4, [(0.0, sit), (0.2, crouch), (0.32, P(mouth(0.5), pelvis=T(0, 0.04, -0.06))),
                        (0.42, P(mouth(1.0))), (0.5, roar), (0.62, P(roar, head=R(Z, 9))),
                        (0.75, P(roar, head=R(Z, -9))), (0.88, P(mouth(0.5))), (1.0, sit)]),
        "hit": (0.36, [(0.0, sit), (0.3, P(mouth(0.3), pelvis=T(0, 0.1, -0.08), spine=[R(X, 6), R(Y, 5)],
                                           head=R(X, 7), throat=S(0.88))), (1.0, sit)]),
        "stunned": (1.8, [(0.0, slump), (0.5, P(slump, head=R(Z, 10), throat=S(1.05))), (1.0, slump)]),
        # Mort (2026-12-12, 3e retour de Juan David : « ses doigts complètement buggés, il touche pas le sol [...] qu'il
        # s'écrase comme un torchon ») : un dernier croassement (gorge gonflée, gueule ouverte), la gorge se vide, la
        # gueule retombe sur le canon resté sorti, les pattes commencent à céder ; à `release` (PHYSICS) la vraie
        # physique prend la main : le corps s'écrase de tout son poids, ventre au sol, pattes qui s'écartent et
        # glissent, rebond court. Plus de pieds déplacés par IK pendant la mort (orteils tordus) : ils restent plantés
        "death": (2.6, [(0.0, sit), (0.06, P(mouth(0.5), pelvis=T(0, 0.04, 0.02), throat=S(1.1))),
                        (0.14, P(mouth(1.2), spine=R(X, -12), head=R(X, -16), throat=S(1.85), pelvis=T(0, 0.04, 0.03))),
                        (0.26, P(mouth(1.25), spine=R(X, -13), head=[R(X, -17), R(Z, 4)], throat=S(1.95),
                                 pelvis=T(0, 0.04, 0.03))),
                        (0.33, P(slide_half, dead_jaw(0.4), spine=R(X, -4), head=R(X, -2), throat=S(1.2),
                                 pelvis=T(0, 0.02, -0.1))),
                        (0.38, P(slide_out, dead_jaw(0.8), pelvis=[T(0.03, 0.02, -0.22), R(Y, 5)], spine=R(X, 9),
                                 head=R(X, 14), throat=S(0.85)))]),
        "windup_mortar": (1.0, [(0.0, sit), (0.6, aim_up), (1.0, P(aim_up, throat=S(1.25), pelvis=T(0, 0, -0.05)))]),
        "attack_mortar": (0.7, [(0.0, aim_up),
                                (0.12, P(aim_up, stack_1=[S(1.3), R(X, 12)], spine=R(X, 3))), (0.3, aim_up),
                                (0.42, P(aim_up, stack_2=[S(1.3), R(X, 12)], spine=R(X, 3))), (0.6, aim_up),
                                (0.72, P(aim_up, stack_3=[S(1.3), R(X, 12)], spine=R(X, 3))),
                                (1.0, sit)]),
        "windup_jet": (1.0, [(0.0, sit), (0.35, P(mouth(0.5), pelvis=T(0, 0.06, -0.08), throat=S(1.2))),
                             (0.7, P(mouth(1.0), pelvis=T(0, 0.1, -0.1), throat=S(1.35))), (1.0, jet)]),
        "attack_jet": (0.8, [(0.0, jet), (0.25, P(jet, pelvis=T(0, 0.04, 0), throat=S(1.1))), (0.5, jet),
                             (0.75, P(jet, pelvis=T(0, 0.04, 0), throat=S(1.15))), (1.0, jet)]),
        "windup_brood": (1.0, [(0.0, sit), (0.55, brood_ready), (0.8, P(brood_ready, spine=R(Y, 4))),
                               (1.0, brood_ready)]),
        "attack_brood": (0.9, [(0.0, brood_ready), (0.15, heave), (0.35, brood_ready), (0.5, heave),
                               (0.7, brood_ready), (0.82, heave), (1.0, sit)]),
        "windup_gulp": (1.0, [(0.0, sit), (0.4, P(mouth(0.5), pelvis=T(0, 0.04, -0.06), throat=S(1.1))), (1.0, gape)]),
        "attack_gulp": (0.7, [(0.0, gape), (0.25, P(gape, throat=S(1.5), spine=R(Y, 3))),
                              (0.5, P(gape, head=R(X, -14), spine=R(Y, -3))), (0.75, P(gape, throat=S(1.55))),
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
        # Mort (2026-12-10, 2e retour de Juan David) : le coup fatal le secoue, ses scies d'épaule et ses bras sont
        # arrachés (boss_shatter.gd, mode `keep_body`, vers 0,45 s), il recule d'un pas, les genoux cèdent un peu,
        # puis il bascule en arrière et s'écrase sur le dos : à partir de 0,5 du clip, c'est la vraie physique
        # (PHYSICS, mort_physique.py, 2026-12-12) : chute accélérée, contact réel du dos au sol, rebond court,
        # jambes qui retombent ; onde de choc et cratère calés sur le choc mesuré (bosses.json)
        "death": (3.2, [(0.0, rest),
                        (0.04, P(arm("L", 25, 30, 25), arm("R", 20, 25, 20), claws(20), chest=[R(X, -16), R(Z, 6)],
                                 crane=R(X, -12), hips=T(0, 0.06, 0.02))),
                        (0.1, P(roar, chest=R(Z, -6))),
                        (0.16, P(roar, chest=R(Z, 7), crane=R(X, -6))),
                        (0.26, P(leg("L", -14, 8), leg("R", 10, 22), claws(10), chest=[R(X, -10), R(Z, -6)],
                                 hips=T(0, 0.12, -0.04), crane=R(X, -8), press=R(X, -14), _ground=True)),
                        (0.38, P(crouch(0.18), chest=[R(X, -6), R(Z, 5)], press=R(X, -20), crane=R(X, -14),
                                 root=T(0, 0.12, 0), _ground=True)),
                        (0.5, P(crouch(0.22), chest=R(X, -10), press=R(X, -24), crane=R(X, -18),
                                root=[R(X, -14), T(0, 0.2, 0)], _ground=True)),
                        ]),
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

    def lie_arm(side, along=82.0, low=8.0, elbow=6.0):
        # Couché à plat ventre (tête vers -Y) : le bras part du T (axe X du monde, que la bascule du corps autour de X
        # ne change pas) et se rabat le long du corps vers les pieds (+Y), un peu plaqué au sol. `arm()` (rotation
        # autour de Y) le laissait écarté en croix (retour de Juan David, 2026-12-11 : « les bras tendus en T-pose »)
        s = 1 if side == "Left" else -1
        return {b(side + "Arm"): [R(Z, along * s), R(X, -low)], b(side + "ForeArm"): R(X, -elbow)}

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
    # Marche de boss (retour de Juan David, 2026-12-10 : « ses mouvements ne sont pas dignes d'un boss ») : pas long,
    # bassin qui s'écrase à chaque appui (poids), buste penché, épaules qui tournent (os Y = lacet, Z = roulis),
    # bras du marteau lourd qui balance peu, bras de la chaîne plus libre
    def walk(ph):
        return P(leg("Left", 30 * ph, 26 if ph < 0 else 6), leg("Right", -30 * ph, 26 if ph > 0 else 6),
                 arm("Left", 68, -20 * ph, 6, 24), arm("Right", 72, 10 * ph, 4, 30),
                 bones(Hips=[T(0, 0, -0.07), R(Z, 4 * ph), R(Y, 7 * ph)], Spine=R(X, 7),
                       Spine1=[R(Y, -10 * ph), R(Z, -3 * ph)], Head=[R(X, -5), R(Y, 4 * ph)]))

    def walk_mid(ph):
        lifted, planted = ("Left", "Right") if ph > 0 else ("Right", "Left")
        return P(leg(lifted, 12, 58), leg(planted, -4, 5), arm("Left", 70, 0, 4, 22), arm("Right", 74, 0, 2, 28),
                 bones(Hips=[T(0, 0, 0.03), R(Z, -3 * ph)], Spine=R(X, 5), Head=R(X, -4)))

    # Moulinet : la main gauche tourne au-dessus de la tête, la vraie chaîne balaie l'anneau (grappin_chaine.gd la
    # pose sur l'angle du coup) ; buste campé qui suit un peu la rotation, jambes écartées et fléchies
    def whirl(k):
        a = math.tau * k
        return P(arm("Left", -55 + 10 * math.sin(a), 18 * math.cos(a), 12 * math.sin(a), 35),
                 arm("Right", 62, 20, 12, 45), leg("Left", -8, 22), leg("Right", 14, 22),
                 bones(Hips=T(0, 0, -0.1), Spine1=[R(Y, 9 * math.sin(a)), R(Z, 8 + 3 * math.cos(a))],
                       Head=[R(X, -10), R(Z, -6)]))

    # Coulée : les deux poings levés au-dessus de la tête, buste cambré (le fourneau s'ouvre), puis double coup de
    # poings au sol à ses pieds : la fonte jaillit en étoile depuis l'impact. Il reste penché, poings dans la fonte,
    # puis s'effondre essoufflé (clip `spent`, imposé par contremaitre.gd pendant l'essoufflement)
    furnace_raise = P(arm("Left", -105, 10, -10, 35), arm("Right", -105, 10, -10, 35), leg("Left", -6, 10),
                      leg("Right", 6, 10), bones(Hips=T(0, 0, 0.04), Spine=R(X, -10), Spine1=R(X, -16),
                                                 Spine2=R(X, -8), Head=R(X, -22)))
    furnace_slam = P(arm("Left", 62, 70, -10, 8), arm("Right", 62, 70, -10, 8), crouch(0.34),
                     bones(Spine=R(X, 30), Spine1=R(X, 18), Spine2=R(X, 6), Head=R(X, -18)))
    furnace_hold = P(furnace_slam, bones(Spine1=R(X, 21), Head=R(X, -14)))
    spent = P(arm("Left", 78, 30, 8, 30), arm("Right", 80, 28, 6, 30), crouch(0.3),
              bones(Spine=R(X, 26), Spine1=R(X, 14), Head=R(X, 26)))
    spent_in = P(spent, bones(Spine1=R(X, 8), Spine2=R(X, -6), Head=R(X, 18)))

    # Bélier (retour de Juan David, 2026-12-12 : « il court comme un Golmon ») : vraie course de sprinteur lourd. Buste
    # penché en avant, genou d'attaque levé haut, jambe d'appui qui pousse loin derrière, bassin qui plonge à l'appui et
    # remonte dans la phase de vol, bras opposés aux jambes (le marteau balance moins que la chaîne), épaules qui
    # tournent contre le bassin. Un cycle = deux foulées (0,72 s à 19 m/s : ~7 m par foulée à l'échelle du jeu).
    def run(ph):   # appui : jambe avant plantée, jambe arrière en poussée (ph = +1 gauche devant, -1 droite devant)
        front, back = ("Left", "Right") if ph > 0 else ("Right", "Left")
        return P(leg(front, 30, 12), leg(back, -30, 8),
                 arm("Left", 72, -42 * ph, 8, 70), arm("Right", 74, 28 * ph, 6, 80),
                 bones(Hips=[T(0, 0, -0.16), R(X, 10), R(Y, 8 * ph)], Spine=R(X, 14),
                       Spine1=[R(X, 6), R(Y, -12 * ph)], Head=R(X, -18)))

    def run_air(ph):   # vol : genou d'attaque monté haut, l'autre jambe repliée derrière
        lead, trail = ("Right", "Left") if ph > 0 else ("Left", "Right")
        return P(leg(lead, 62, 70), leg(trail, -16, 64),
                 arm("Left", 70, 30 * ph, 8, 80), arm("Right", 72, -22 * ph, 6, 85),
                 bones(Hips=[T(0, 0, 0.04), R(X, 10), R(Y, -4 * ph)], Spine=R(X, 14),
                       Spine1=[R(X, 6), R(Y, 6 * ph)], Head=R(X, -18)))

    # Préparation du Bélier : il se ramasse, épaule gauche en avant, gratte le sol du pied droit comme un taureau
    ram_set = P(leg("Left", 24, 40), leg("Right", -26, 42), arm("Left", 74, -10, 18, 80), arm("Right", 70, 20, 10, 90),
                bones(Hips=[T(0, 0, -0.3), R(X, 18), R(Z, -12)], Spine=R(X, 16), Spine1=[R(X, 10), R(Z, -10)],
                      Head=R(X, -26)))
    ram_paw = P(ram_set, leg("Right", 8, 30))

    # Grappin (retour de Juan David, 2026-12-12 : « je veux un vrai lancer ») : lancer par-dessus l'épaule, main
    # gauche (chaîne et crochet). Armé : poids sur la jambe arrière, buste tourné, coude haut, main au-dessus et
    # derrière l'épaule ; bras droit tendu vers la cible pour viser. Le lancer déroule la chaîne du corps : bassin, puis
    # buste, puis coude qui passe devant, puis l'avant-bras qui fouette ; lâcher bras tendu vers l'avant et le haut ;
    # accompagnement : la main finit croisée devant le genou droit, la jambe arrière revient vers l'avant.
    hook_set = P(leg("Left", -6, 22), leg("Right", 8, 20), arm("Left", 60, 0, 10, 40), arm("Right", 55, 30, 0, 40),
                 bones(Hips=T(0, 0, -0.08), Spine1=[R(Z, 12), R(X, 6)], Head=R(Z, -10)))
    hook_cock = P(leg("Left", -16, 4), leg("Right", 24, 18),
                  bones(Hips=[T(0, 0, -0.1), R(Z, 22)], Spine=R(X, -4), Spine1=[R(Z, 30), R(X, -8)],
                        Spine2=R(Z, 10), Head=R(Z, -48),
                        LeftArm=AIM(0.55, 0.55, 0.5), LeftForeArm=AIM(0.05, 0.35, 1.0), LeftHand=AIM(0.0, 0.4, 1.0),
                        RightArm=AIM(-0.45, -0.85, 0.15), RightForeArm=AIM(-0.2, -1.0, 0.1)))
    hook_whip = P(leg("Left", -20, 8), leg("Right", 22, 20),
                  bones(Hips=[T(0, 0, -0.12), R(Z, 4)], Spine1=[R(Z, 4), R(X, 2)], Head=R(Z, -10),
                        LeftArm=AIM(0.6, -0.15, 0.62), LeftForeArm=AIM(0.1, 0.55, 0.85), LeftHand=AIM(0.0, 0.6, 0.8),
                        RightArm=AIM(-0.75, -0.2, -0.4), RightForeArm=AIM(-0.3, 0.2, -0.9)))
    hook_release = P(leg("Left", -24, 18), leg("Right", 20, 26),
                     bones(Hips=[T(0, 0, -0.14), R(Z, -14)], Spine=R(X, 8), Spine1=[R(Z, -22), R(X, 12)],
                           Head=R(Z, 10),
                           LeftArm=AIM(0.25, -0.85, 0.48), LeftForeArm=AIM(0.08, -0.92, 0.38),
                           LeftHand=AIM(0.0, -0.95, 0.3),
                           RightArm=AIM(-0.6, 0.45, -0.65), RightForeArm=AIM(-0.2, 0.5, -0.85)))
    hook_follow = P(leg("Left", 6, 58), leg("Right", 18, 30),
                    bones(Hips=[T(0, 0, -0.16), R(Z, -24)], Spine=R(X, 16), Spine1=[R(Z, -32), R(X, 18)],
                          Head=[R(Z, 16), R(X, -12)],
                          LeftArm=AIM(-0.15, -0.75, -0.62), LeftForeArm=AIM(-0.55, -0.45, -0.7),
                          LeftHand=AIM(-0.6, -0.3, -0.75),
                          RightArm=AIM(-0.5, 0.5, -0.7), RightForeArm=AIM(-0.1, 0.4, -0.9)))
    hook_settle = P(leg("Left", 4, 20), leg("Right", 10, 18), arm("Left", 66, 30, 0, 40), arm("Right", 66, 10, 0, 30),
                    bones(Hips=T(0, 0, -0.06), Spine1=[R(Z, -10), R(X, 8)], Head=R(X, -4)))

    return {
        "idle": (2.4, [(0.0, stand), (0.5, breathe), (1.0, stand)]),
        "windup_ram": (1.0, [(0.0, stand), (0.3, ram_set), (0.5, ram_paw), (0.7, ram_set), (0.85, ram_paw),
                             (1.0, ram_set)]),
        "attack_ram": (0.72, [(0.0, run(1)), (0.25, run_air(1)), (0.5, run(-1)), (0.75, run_air(-1)),
                              (1.0, run(1))]),
        "move": (1.1, [(0.0, walk(1)), (0.25, walk_mid(-1)), (0.5, walk(-1)), (0.75, walk_mid(1)), (1.0, walk(1))]),
        "intro": (2.0, [(0.0, slump), (0.35, slump), (0.6, roar), (0.75, P(roar, bones(Head=R(Z, 10)))),
                        (0.88, P(roar, bones(Head=R(Z, -10)))), (1.0, stand)]),
        "phase": (1.4, [(0.0, stand), (0.25, P(crouch(0.15), stand, bones(Spine=R(X, 15)))), (0.5, roar),
                        (0.75, P(roar, bones(Spine1=R(Z, 8)))), (1.0, stand)]),
        "hit": (0.36, [(0.0, stand), (0.3, P(arm("Left", 60, 10, 10, 30), arm("Right", 60, 10, 10, 30),
                                             bones(Spine1=[R(X, -10), R(Z, 6)], Head=R(X, -12)))), (1.0, stand)]),
        "stunned": (1.8, [(0.0, slump), (0.5, P(slump, bones(Head=R(Z, 12), Spine1=R(Z, 5)))), (1.0, slump)]),
        # Mort (2026-12-10, 2e retour de Juan David : « le robot s'éteint ») : le coup fatal le secoue, puis il se
        # coupe (lumières éteintes par boss_model.gd) : la tête tombe, les bras pendent, les genoux cèdent et se posent
        # au sol, il oscille un instant à genoux, puis bascule et s'écrase à plat ventre : à partir de 0,51 du clip,
        # c'est la vraie physique (PHYSICS, mort_physique.py, 2026-12-12 : « il flotte, c'est une statue qui s'est
        # écrasée ») : chute accélérée, contact réel au sol, rebond court, bras qui restent le long du corps
        "death": (3.6, [(0.0, stand),
                        (0.04, P(arm("Left", 50, 15, 25, 35), arm("Right", 55, 10, 20, 30),
                                 bones(Spine1=R(X, -12), Spine2=R(X, -5), Head=R(X, -14), Hips=T(0, 0.04, 0)))),
                        (0.1, P(arm("Left", 62, 8, 12, 30), arm("Right", 66, 6, 10, 28),
                                bones(Spine1=R(X, -6), Head=[R(X, -6), R(Z, 6)]))),
                        (0.2, P(arm("Left", 78, -2, 4, 8), arm("Right", 80, -2, 4, 6),
                                bones(Spine=R(X, 6), Spine1=R(X, 8), Head=[R(X, 34), R(Z, 8)]))),
                        (0.3, P(crouch(0.16), arm("Left", 82, -4, 6, 4), arm("Right", 84, -4, 4, 4),
                                bones(Spine=R(X, 10), Spine1=R(X, 10), Head=[R(X, 40), R(Z, 10)]), _ground=True)),
                        (0.42, P(crouch(0.52), arm("Left", 84, -6, 8, 2), arm("Right", 85, -6, 6, 2),
                                 bones(Spine=R(X, 16), Spine1=R(X, 12), Head=[R(X, 44), R(Z, 10)]), _ground=True)),
                        (0.47, P(crouch(0.6), arm("Left", 84, -10, 10, 0), arm("Right", 85, -10, 10, 0),
                                 bones(Spine=R(X, 24), Spine1=R(X, 14), Head=[R(X, 46), R(Z, 8)]), _ground=True)),
                        (0.51, P(crouch(0.57), arm("Left", 83, -8, 10, 4), arm("Right", 85, -8, 8, 2),
                                 bones(Spine=R(X, 18), Spine1=R(X, 12), Head=[R(X, 42), R(Z, 8)]), _ground=True)),
                        (0.62, P(crouch(0.58), arm("Left", 85, -12, 12, 0), arm("Right", 85, -12, 12, 0),
                                 bones(Spine=R(X, 26), Spine1=R(X, 16), Head=[R(X, 46), R(Y, 6)]), _ground=True)),
                        (0.72, P(crouch(0.6), arm("Left", 84, 10, 6, 10), arm("Right", 85, 8, 6, 8),
                                 bones(Hips=[R(X, 40), T(0, -0.3, -0.18)], Spine=R(X, 26), Spine1=R(X, 14),
                                       Head=R(X, 20)), _ground=True)),
                        (0.8, P(crouch(0.55), lie_arm("Left", 70, 4, 14), lie_arm("Right", 72, 4, 14),
                                bones(Hips=[R(X, 84), T(0, -0.8, -0.62)], Spine=R(X, 8), Spine1=R(X, 4),
                                      Head=[R(X, -10), R(Y, 22)]), _ground=True)),
                        (0.85, P(crouch(0.5), lie_arm("Left", 76, 8, 10), lie_arm("Right", 78, 8, 10),
                                 bones(Hips=[R(X, 80), T(0, -0.76, -0.57)], Spine=R(X, 9), Spine1=R(X, 5),
                                       Head=[R(X, -8), R(Y, 24)]), _ground=True)),
                        (0.92, P(crouch(0.45), lie_arm("Left", 80, 8, 6), lie_arm("Right", 82, 8, 6),
                                 bones(Hips=[R(X, 86), T(0, -0.8, -0.62)], Spine=R(X, 6), Spine1=R(X, 3),
                                       Head=[R(X, -12), R(Y, 28)]), _ground=True)),
                        (1.0, P(crouch(0.45), lie_arm("Left", 82, 8, 6), lie_arm("Right", 84, 8, 6),
                                bones(Hips=[R(X, 86), T(0, -0.8, -0.62)], Spine=R(X, 6), Spine1=R(X, 3),
                                      Head=[R(X, -12), R(Y, 28)]), _ground=True))]),
        "windup_hook": (1.0, [(0.0, stand), (0.35, hook_set), (0.8, hook_cock),
                              (1.0, P(hook_cock, bones(Spine1=R(Z, 6), Hips=T(0, 0, -0.02))))]),
        "attack_hook": (0.9, [(0.0, hook_cock), (0.1, hook_whip), (0.2, hook_release), (0.42, hook_follow),
                              (0.62, hook_follow), (0.82, hook_settle), (1.0, stand)]),
        "windup_pilon": (1.0, [(0.0, stand), (0.6, pilon_up), (1.0, P(pilon_up, bones(Spine1=R(X, -4))))]),
        "attack_pilon": (0.8, [(0.0, pilon_up), (0.2, pilon_down), (0.5, pilon_down), (0.75, pilon_up),
                               (1.0, pilon_up)]),
        "windup_chain": (1.0, [(0.0, stand), (0.5, chain_ready), (1.0, whirl(0.0))]),
        "attack_chain": (0.9, [(k / 8, whirl(k / 8)) for k in range(9)]),
        "windup_furnace": (1.0, [(0.0, stand), (0.35, furnace_ready), (1.0, furnace_raise)]),
        "attack_furnace": (2.0, [(0.0, furnace_raise), (0.09, furnace_slam), (0.14, P(furnace_slam, crouch(0.38))),
                                 (0.25, furnace_slam), (0.6, furnace_hold), (1.0, furnace_slam)]),
        "spent": (1.6, [(0.0, spent), (0.5, spent_in), (1.0, spent)]),
    }


# Pose « torchon » du Crapaud mort (remplie par crapaud()) : visée de la physique dirigée et du fondu final
CRAPAUD_FLAT = {}


# Chute physique du clip `death` (mort_physique.py) : groupes d'os = corps rigides (le premier est le corps principal),
# `release` = part du clip où la physique prend la main (une clé doit y tomber). Unités du modèle Blender.
PHYSICS = {
    "crapaud": {
        "release": 0.38, "gravity": 11.0, "mass": 1200.0, "friction": 0.9, "bounce": 0.12, "stiffness": 60.0,
        "push": (0.0, -0.3, -2.2),
        "damping": 0.5, "limit_deg": 40.0, "twist_deg": 15.0, "target": CRAPAUD_FLAT,
        "settle": {"blend_s": 0.5},
        # Cuisses et jambes hors des enveloppes : sinon elles calent le ventre au-dessus du sol (« porté par ses pattes »)
        "no_hull": [f"{part}_{leg}" for leg in LEGS for part in ("leg", "shin")],
        "groups": [
            {"name": "bassin", "bones": ["pelvis"]},
            {"name": "buste", "bones": ["spine", "shell", "stack_1", "stack_2", "stack_3", "throat"], "limit_deg": 18.0},
            {"name": "tete", "bones": ["head", "jaw", "canon"], "limit_deg": 12.0},
        ] + [{"name": f"{part}_{leg}", "bones": [f"{part}_{leg}"],
              "limit_deg": {"leg": 85.0, "shin": 25.0, "foot": 20.0}[part],
              "friction": 0.12 if part == "foot" else 0.35}
             for leg in LEGS for part in ("leg", "shin", "foot")],
    },
    # Bascule en arrière (spin < 0 autour de X : le haut part vers +Y, l'arrière du boss) ; bras et scies arrachés par
    # boss_shatter.gd : hors des enveloppes (`no_hull`), sinon ils caleraient le corps
    "rouages": {
        "release": 0.5, "gravity": 11.0, "mass": 2000.0, "friction": 0.7, "bounce": 0.14, "stiffness": 0.0,
        "limit_deg": 30.0, "twist_deg": 15.0, "push": (0.0, 0.9, -0.4), "spin": (-1.6, 0.0, 0.0),
        "no_hull": ["saw_L", "saw_R", "shoulder_L", "shoulder_R", "arm_L", "arm_R", "fore_L", "fore_R",
                    "claw_low_L", "claw_up_L", "claw_low_R", "claw_up_R"],
        "groups": [
            {"name": "torse", "bones": ["chest", "crane", "press", "saw_L", "saw_R", "shoulder_L", "arm_L", "fore_L",
                                        "claw_low_L", "claw_up_L", "shoulder_R", "arm_R", "fore_R", "claw_low_R",
                                        "claw_up_R"]},
            {"name": "bassin", "bones": ["hips", "magnet"], "limit_deg": 25.0},
        ] + [{"name": f"{part}_{side}", "bones": [f"{part}_{side}"],
              "limit_deg": {"thigh": 60.0, "shin": 50.0, "foot": 30.0}[part]}
             for side in ("L", "R") for part in ("thigh", "shin", "foot")],
    },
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
            elif op[0] == "aim":
                cur = ((arm.matrix_world @ pb.tail) - h).normalized()
                r = cur.rotation_difference(V(op[1]).normalized()).to_matrix().to_4x4()
                pb.matrix = M.Translation(h) @ r @ M.Translation(-h) @ pb.matrix
            elif op[0] == "move":
                pb.matrix = M.Translation(V(op[1])) @ pb.matrix
            elif op[0] == "scale":
                pb.scale = pb.scale * op[1]
            bpy.context.view_layer.update()


# Pondérations automatiques de Tripo : des doigts et des orteils suivent le buste ou le bassin (Crapaud : 142 sommets).
# Le corps qui s'affaisse les entraînait sous le sol, ground() remontait alors toute la pose (ventre jamais au sol) et
# les doigts s'étiraient (« doigts buggés », Juan David, 2026-12-12). Préfixes des os vers lesquels un sommet est rendu
# quand il en est géométriquement le plus proche alors qu'un autre os le porte.
LEAK_FIX = {"crapaud": {"to": ("shin_", "foot_"), "limbs": ("leg_", "shin_", "foot_")}}


def fix_leaked_weights(arm, fix):
    """Pose de repos : tout sommet porté surtout par un os du tronc (hors `fix.limbs`) mais dont le segment d'os le plus
    proche commence par un de `fix.to` passe entièrement à cet os (poids 1, autres groupes retirés)."""
    prefixes = fix["to"]
    segs = [(b.name, arm.matrix_world @ b.head_local, arm.matrix_world @ b.tail_local)
            for b in arm.data.bones if b.parent is not None]
    for me in [o for o in bpy.data.objects if o.type == "MESH" and o.parent == arm or
               (o.type == "MESH" and any(m.type == "ARMATURE" and m.object == arm for m in o.modifiers))]:
        names = {g.index: g.name for g in me.vertex_groups}
        moved = 0
        for v in me.data.vertices:
            if not v.groups:
                continue
            dom = names[max(v.groups, key=lambda g: g.weight).group]
            if dom.startswith(fix["limbs"]):
                continue
            q = me.matrix_world @ v.co
            best = min(segs, key=lambda sg: mort_physique._seg_dist(q, sg[1], sg[2]))[0]
            if not best.startswith(prefixes) or best not in me.vertex_groups:
                continue
            for g in list(v.groups):
                me.vertex_groups[g.group].remove([v.index])
            me.vertex_groups[best].add([v.index], 1.0, "REPLACE")
            moved += 1
        print(f"[poids] {me.name} : {moved} sommets rendus aux pattes")


def setup_feet(arm):
    """Crapaud : IK sur chaque patte (cuisse + tibia) vers une cible par pied ; renvoie la pose de repos des pieds."""
    if "foot_F_L" not in arm.pose.bones:
        return None
    for pb in arm.pose.bones:
        pb.matrix_basis = M()
    bpy.context.view_layer.update()
    rest = {}
    for leg in LEGS:
        foot = arm.pose.bones["foot_" + leg]
        target = bpy.data.objects.new("ik_" + leg, None)
        bpy.context.scene.collection.objects.link(target)
        con = arm.pose.bones["shin_" + leg].constraints.new("IK")
        con.target = target
        con.chain_count = 2
        con.influence = 0.0
        rest[leg] = {"at": (arm.matrix_world @ foot.head).copy(), "rot": foot.matrix.to_3x3().copy(),
                     "target": target, "con": con}
    return rest


def plant_feet(arm, pose, rest):
    """Après la pose FK : chaque pied va à sa cible (repos + décalage de `_feet`, planté par défaut), les pattes plient
    par IK, puis la pose résolue est écrite à la main (contraintes coupées) pour être clée et exportée telle quelle."""
    wanted = {}
    for d in pose.get("_feet", []):
        wanted.update(d)
    planted = {}
    for leg in LEGS:
        r = rest[leg]
        off = V(wanted.get(leg, (0.0, 0.0, 0.0)))
        r["target"].location = r["at"] + off
        # Pied posé (décalage au ras du sol) : il glisse et reste à plat ; seul un pied levé suit l'angle de l'IK
        # (sinon les orteils se tordent, « doigts buggés », Juan David 2026-12-12)
        planted[leg] = abs(off.z) < 1e-6
        r["con"].influence = 1.0
    bpy.context.view_layer.update()
    solved = {leg: [arm.pose.bones[f"{part}_{leg}"].matrix.copy() for part in ("leg", "shin", "foot")] for leg in LEGS}
    for leg in LEGS:
        rest[leg]["con"].influence = 0.0
    bpy.context.view_layer.update()
    for leg in LEGS:
        for part, mat in zip(("leg", "shin"), solved[leg]):
            arm.pose.bones[f"{part}_{leg}"].matrix = mat
            bpy.context.view_layer.update()
        foot = arm.pose.bones["foot_" + leg]
        mat = solved[leg][2]
        if planted[leg]:
            mat = M.Translation(mat.translation) @ rest[leg]["rot"].to_4x4()   # pied à plat, comme au repos
        foot.matrix = mat
        bpy.context.view_layer.update()


def bake(arm, name, length, keys, rest=None, physics=None):
    """Cuit un clip. `physics` (clip `death`, PHYSICS) : les clés jusqu'à `release` seulement, puis chute simulée
    (mort_physique.py) image par image jusqu'à la fin du clip ; renvoie les chocs mesurés (sinon [])."""
    if physics:
        release = physics["release"]
        assert any(abs(t - release) < 1e-6 for t, _ in keys), f"{name} : pas de clé à release={release}"
        keys = [(t, p) for t, p in keys if t <= release + 1e-6]
    action = bpy.data.actions.new(name)
    arm.animation_data_create()
    # Pistes NLA des clips déjà cuits coupées pendant la cuisson : sinon le `view_layer.update()` de la première image
    # rejoue la pose du clip précédent sous l'action encore vide, et la première clé en hérite (corps jusqu'à 2 m sous
    # le sol au début de chaque clip, qui remonte ensuite : « il s'enfonce quand il charge », Juan David, 2026-12-12)
    for track in arm.animation_data.nla_tracks:
        track.mute = True
    arm.animation_data.action = action
    frames = max(2, round(length * FPS))
    for t, pose in keys:
        for pb in arm.pose.bones:
            pb.matrix_basis = M()
        bpy.context.view_layer.update()
        apply(arm, pose)
        if rest:
            plant_feet(arm, pose, rest)
        if pose.get("_ground"):
            ground(arm)
        else:
            ground(arm, lift_only=True)
        f = 1 + round(t * frames)
        for pb in arm.pose.bones:
            pb.rotation_mode = "QUATERNION"
            pb.keyframe_insert("location", frame=f)
            pb.keyframe_insert("rotation_quaternion", frame=f)
            pb.keyframe_insert("scale", frame=f)
    impacts = []
    if physics:
        phys = dict(physics)
        if "target" in phys:
            # Pose visée de la physique dirigée (mort_physique.py) : posée comme une clé, au sol, lue puis effacée
            for pb in arm.pose.bones:
                pb.matrix_basis = M()
            bpy.context.view_layer.update()
            apply(arm, phys["target"])
            if rest:
                plant_feet(arm, phys["target"], rest)
            ground(arm)
            phys["_target"] = {pb.name: arm.matrix_world @ pb.matrix for pb in arm.pose.bones}
        impacts = mort_physique.simulate(arm, phys, 1 + round(physics["release"] * frames), frames + 1, FPS)
        if "settle" in phys and "_target" in phys:
            settle(arm, phys, impacts, frames, rest)
    unsink(arm, frames)
    track = arm.animation_data.nla_tracks.new()
    track.name = name
    track.strips.new(name, 1, action)
    track.mute = True
    arm.animation_data.action = None
    return impacts


def settle(arm, phys, impacts, frames, rest=None):
    """Après le premier choc du tronc, fond la pose simulée vers la pose visée (`target`) en `settle.blend_s` : le corps
    garde la chute et le rebond de la physique, puis s'étale à plat au lieu de rouler sur le flanc (Crapaud, « comme un
    torchon », Juan David, 2026-12-12). La pose visée suit la position et le cap du bassin simulé : pas de glissade."""
    cfg = phys["settle"]
    trunk = set(cfg.get("groups", ["bassin", "buste"]))
    hits = [i["t"] for i in impacts if i["group"] in trunk]
    if not hits:
        return
    f0 = 1 + round(min(hits) * FPS)
    n = max(1, round(float(cfg.get("blend_s", 0.45)) * FPS))
    scene = bpy.context.scene
    bones = list(arm.pose.bones)
    sim = {}
    for f in range(f0, frames + 2):
        scene.frame_set(f)
        sim[f] = {pb.name: (pb.location.copy(), pb.rotation_quaternion.copy(), pb.scale.copy()) for pb in bones}
    # Pose visée recalée sur le bassin simulé final (position au sol et cap)
    pelvis = cfg.get("pelvis", "pelvis")
    end_world = arm.matrix_world @ arm.pose.bones[pelvis].matrix
    for pb in bones:
        pb.matrix_basis = M()
    bpy.context.view_layer.update()
    apply(arm, phys["target"])
    if rest:
        plant_feet(arm, phys["target"], rest)
    ground(arm)
    tw = arm.matrix_world @ arm.pose.bones[pelvis].matrix
    def yaw(m):
        v = m.to_3x3() @ V((0.0, 1.0, 0.0))
        return math.atan2(v.y, v.x)
    shift = (M.Translation(V((end_world.translation.x, end_world.translation.y, tw.translation.z)))
             @ M.Rotation(yaw(end_world) - yaw(tw), 4, "Z") @ M.Translation(-tw.translation))
    root = [pb for pb in bones if pb.parent is None][0]
    root.matrix = arm.matrix_world.inverted() @ shift @ arm.matrix_world @ root.matrix
    bpy.context.view_layer.update()
    goal = {pb.name: (pb.location.copy(), pb.rotation_quaternion.copy(), pb.scale.copy()) for pb in bones}
    for f in range(f0, frames + 2):
        x = min(1.0, (f - f0) / n)
        w = x * x * (3.0 - 2.0 * x)
        for pb in bones:
            l0, q0, s0 = sim[f][pb.name]
            l1, q1, s1 = goal[pb.name]
            pb.location = l0.lerp(l1, w)
            pb.rotation_quaternion = q0.slerp(q1, w)
            pb.scale = s0.lerp(s1, w)
            pb.keyframe_insert("location", frame=f)
            pb.keyframe_insert("rotation_quaternion", frame=f)
            pb.keyframe_insert("scale", frame=f)


# Enfoncement toléré sous le sol avant de remonter une pose debout (m, échelle du modèle) : un ventre ou un pied qui
# effleure le sol reste tel quel, au-delà toute la pose remonte (Juan David, 2026-12-12 : « ils s'enfoncent dans le sol »)
SINK_TOLERANCE = 0.04


def lowest_z():
    """Point le plus bas de tous les maillages déformés (m, repère Blender)."""
    dg = bpy.context.evaluated_depsgraph_get()
    low = None
    for o in bpy.data.objects:
        if o.type != "MESH":
            continue
        ev = o.evaluated_get(dg)
        me = ev.to_mesh()
        mw = ev.matrix_world
        z = min((mw @ v.co).z for v in me.vertices) if len(me.vertices) else None
        ev.to_mesh_clear()
        if z is not None:
            low = z if low is None else min(low, z)
    return low


def unsink(arm, frames):
    """Entre deux images clés, l'interpolation des rotations peut faire passer une pièce sous le sol (chaînes,
    anneau, genoux) alors que chaque clé est au-dessus : chaque image du clip est relue et, si elle s'enfonce de plus
    de SINK_TOLERANCE, l'os racine y reçoit une clé qui la remonte au ras du sol."""
    root = [pb for pb in arm.pose.bones if pb.parent is None][0]
    scene = bpy.context.scene
    for f in range(1, frames + 2):
        scene.frame_set(f)
        low = lowest_z()
        if low is None or low >= -SINK_TOLERANCE:
            continue
        root.matrix = M.Translation(V((0.0, 0.0, -low))) @ root.matrix
        bpy.context.view_layer.update()
        root.keyframe_insert("location", frame=f)
    scene.frame_set(1)


def ground(arm, lift_only=False):
    """Pose couchée (`_ground` dans la pose) : descend ou monte l'os racine pour que le point le plus bas du maillage
    touche juste le sol (z = 0), ni lévitation ni corps sous le sol (retour de Juan David, 2026-12-10).
    `lift_only` (toutes les autres poses) : remonte seulement une pose qui passerait sous le sol de plus de
    SINK_TOLERANCE (accroupi, genoux pliés, corps qui retombe) ; une pose en l'air n'est jamais descendue."""
    low = lowest_z()
    if low is None or (lift_only and low >= -SINK_TOLERANCE):
        return
    root = [pb for pb in arm.pose.bones if pb.parent is None][0]
    root.matrix = M.Translation(V((0.0, 0.0, -low))) @ root.matrix
    bpy.context.view_layer.update()


# Lueur du four du Recycleur : seul le foyer orange de la façade éclaire (retour de Juan David, 2026-12-10 : le voile de
# lueur additive sur tout le corps le rendait « super lumineux »). Boîte en m dans le repère Blender (avant = -Y).
GLOW_ZONES = {"rouages": {"box": ((-0.6, 0.6), (-0.95, -0.2), (1.55, 2.85)), "size": 1024}}


def emission_mask(me, zone):
    """Peint une carte de lueur : les triangles de la boîte dont la couleur peinte est orange vif (braise) gardent leur
    couleur, le reste est noir. Branchée sur « Emission Color » du matériau : le GLB a sa propre carte de lueur et
    boss_model.gd n'ajoute plus de voile (glow_tint)."""
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter
    mat = me.data.materials[0]
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    base = bsdf.inputs["Base Color"].links[0].from_node
    while base.type != "TEX_IMAGE":
        base = next(i.links[0].from_node for i in base.inputs if i.is_linked)
    img = base.image
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    px = px.reshape(h, w, 4)[::-1, :, :3]            # ligne 0 = haut de l'image
    m = me.data
    m.calc_loop_triangles()
    uv = m.uv_layers.active.data
    mw = me.matrix_world
    (x0, x1), (y0, y1), (z0, z1) = zone["box"]
    size = zone["size"]
    mask = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(mask)
    for t in m.loop_triangles:
        c = mw @ sum((m.vertices[v].co for v in t.vertices), V()) / 3
        if x0 < c.x < x1 and y0 < c.y < y1 and z0 < c.z < z1:
            draw.polygon([(uv[li].uv.x * size, (1 - uv[li].uv.y) * size) for li in t.loops], fill=255)
    region = np.asarray(mask.filter(ImageFilter.MaxFilter(3))) > 0
    col = np.asarray(Image.fromarray((np.clip(px, 0, 1) * 255).astype("uint8")).resize((size, size))).astype(float) / 255
    r, g, b = col[..., 0], col[..., 1], col[..., 2]
    hot = region & (r > zone.get("r_min", 0.45)) & (g < 0.7 * r) & (b < 0.4 * r)
    soft = np.asarray(Image.fromarray((hot * 255).astype("uint8")).filter(ImageFilter.GaussianBlur(1.2))) / 255.0
    glow = Image.fromarray((col * soft[..., None] * 255).astype("uint8"))
    if zone.get("debug"):
        Image.fromarray((col * (0.25 + 0.75 * region[..., None]) * 255).astype("uint8")).save(zone["debug"])
    print(f"[lueur] {int(hot.sum())} pixels de braise sur {int(region.sum())} dans la boîte")
    path = bpy.app.tempdir + "lueur.png"
    glow.save(path)
    em = bpy.data.images.load(path)
    em.name = "lueur"
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = em
    links.new(tex.outputs["Color"], bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = 1.0


def main():
    rebake = "--recuire" in sys.argv
    boss, src, out = sys.argv[-3], sys.argv[-2], sys.argv[-1]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=src)
    if rebake:
        # GLB déjà animé (assets/models/bosses/*_tripo.glb) : ses clips sont jetés et recuits, le reste est gardé
        for o in bpy.data.objects:
            if o.animation_data:
                for track in list(o.animation_data.nla_tracks):
                    o.animation_data.nla_tracks.remove(track)
                o.animation_data.action = None
        for action in list(bpy.data.actions):
            bpy.data.actions.remove(action)
    for o in list(bpy.data.objects):
        if o.type == "MESH" and o.name.startswith("Icosphere"):
            bpy.data.objects.remove(o)
    arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
    bpy.context.scene.render.fps = FPS
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="POSE")
    if boss in LEAK_FIX:
        fix_leaked_weights(arm, LEAK_FIX[boss])
    clips = CLIPS[boss]()
    rest = setup_feet(arm)
    report = {}
    only = os.environ.get("BS_CLIPS", "")   # mise au point : ne cuire que ces clips (séparés par des virgules)
    for name, (length, keys) in clips.items():
        if only and name not in only.split(","):
            continue
        phys = PHYSICS.get(boss) if name == "death" else None
        impacts = bake(arm, name, length, keys, rest, phys)
        if phys:
            report[name] = {"length": length, "release_s": round(phys["release"] * length, 3), "impacts": impacts}
    if rest:
        for leg in LEGS:
            arm.pose.bones["shin_" + leg].constraints.remove(rest[leg]["con"])
            bpy.data.objects.remove(rest[leg]["target"])
    for track in arm.animation_data.nla_tracks:
        track.mute = False
    for pb in arm.pose.bones:
        pb.matrix_basis = M()
    bpy.ops.object.mode_set(mode="OBJECT")
    if boss in GLOW_ZONES and not rebake:   # recuisson : la carte de lueur est déjà dans le GLB
        emission_mask([o for o in bpy.data.objects if o.type == "MESH"][0], GLOW_ZONES[boss])
    bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", export_animation_mode="NLA_TRACKS",
                              export_image_format="WEBP", export_force_sampling=True, export_frame_range=False,
                              export_anim_single_armature=True, export_def_bones=False, export_yup=True)
    if report:
        with open(out + ".chocs.json", "w") as fh:
            json.dump(report, fh, indent=1)
    print(f"[{boss}] {len(clips)} clips -> {out}")


if __name__ == "__main__":
    main()
