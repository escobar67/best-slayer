"""Gestes du Bourdon, du Glaneur et de l'Arpenteur, animés à la main : une cloche qui marche, un porteur plié sous sa hotte, un compas vivant.

  BS_HEROS_GLB=<enm_*.glb> python gestes_rebuts.py <BS_Packs/Saved/reciblage/<id>> <clips.json> <chiffres.json>
Les temps viennent du jeu (reglages/enemies.json) : Bourdon 0,7 et 0,75 s d'annonce, Glaneur 0,6 et 0,95 s, Arpenteur 0,75 et 0,85 s ; le coup porte à l'image 0 de attack, overload, dump, point.
L'arme est donc déjà sur la cible à la dernière image de l'annonce. Repère : composant d'Unreal, cm, face à +Y, gauche +X.
SIDE positif penche vers l'avant (un bras qui pend part vers l'arrière) ; ROLL positif couche vers la gauche (un bras qui pend s'écarte à droite) ; SPIN positif tourne vers la droite.
"""
import os
import sys

import numpy as np

from controler_packs import FPS, between, inv, mul, ramp, smooth_signs, turn
from gestes_geants import between_ways, path
from gestes_petits import ROLL, SIDE, SPIN, chan, spring, stride
from monstres import Forge


def frames(seconds):
    """Nombre impair d'images, jamais plus court que demandé : la dernière pose d'une annonce est celle du coup."""
    return int(np.ceil(seconds * FPS / 2 - 1e-6)) * 2 + 1


def about(axis, deg):
    half = np.radians(deg)[:, None] / 2
    return np.concatenate([np.asarray(axis, float)[None] * np.sin(half), np.cos(half)], 1)


class Walker(Forge):
    """Bassin `hips`, membres d'un ou deux os, pieds tenus au sol : la hanche coulisse sous la cloche ou les haillons, le pied ne bouge pas."""
    def __init__(self, folder):
        super().__init__(folder)
        m = self.m
        self.rest = {b: v[:1] for b, v in m.model_clip("idle")[1].items()}
        self.here = m.world(self.rest, self.rest)
        self.sole = {b: (self.here[b][0, :3] + turn(np.repeat(self.here[b][:1, 3:], len(p), 0), p)).mean(0) for b, p in m.under.items()}

    def put(self, tracks, dst, bone, place, spin, w):
        up = dst[self.m.parent[bone]]
        new = np.concatenate([turn(inv(up[:, 3:]), place - up[:, :3]), smooth_signs(mul(inv(up[:, 3:]), spin))], 1)
        tracks[bone] = between(tracks[bone], new, w)
        up_q = up[:, 3:]
        return np.concatenate([up[:, :3] + turn(up_q, tracks[bone][:, :3]), mul(up_q, tracks[bone][:, 3:])], 1)

    def pose(self, n, drop=0, x=0, y=0, pitch=0, twist=0, roll=0, turns=(), feet=None, tilt=None, planted=1.0, shake=None):
        """feet : {L ou R: déplacement images x 3} ; tilt : {L ou R: degrés, pointe vers le bas} ; planted : part de tenue au sol."""
        m, tracks = self.m, {b: np.repeat(v, n, 0) for b, v in self.rest.items()}
        t = np.arange(n) / FPS
        drop, x, y, pitch, twist, roll, planted = (chan(n, v) for v in (drop, x, y, pitch, twist, roll, planted))
        if shake is not None:
            size = chan(n, shake[0])
            turns = tuple(turns) + (("torso", ROLL, size * np.sin(2 * np.pi * shake[1] * t)), ("torso", SIDE, 0.6 * size * np.sin(2 * np.pi * shake[1] * 1.3 * t + 1)))
        tracks["hips"][:, :3] += np.stack([x, y, -drop], 1)
        for axis, deg in ((SIDE, pitch), (ROLL, roll), (SPIN, twist)):
            tracks = self.bend(tracks, "hips", axis, deg)
        for bone, axis, deg in turns:
            tracks = self.bend(tracks, bone, axis, chan(n, deg))
        dst = m.world(tracks, tracks)
        for side in "LR":
            thigh, shin = "thigh_" + side, "shin_" + side
            sole = self.sole[shin] + (0 if feet is None or side not in feet else feet[side]) + np.zeros((n, 3))
            lean = about(SIDE, chan(n, 0 if tilt is None else tilt.get(side, 0)))
            knee = sole + turn(lean, np.repeat((self.here[shin][0, :3] - self.sole[shin])[None], n, 0))
            old = self.here[shin][0, :3] - self.here[thigh][0, :3]
            way = knee - dst[thigh][:, :3]
            far = np.linalg.norm(way, axis=1, keepdims=True)
            way = way / np.maximum(far, 1e-6) + [0, 0, -0.35] * np.clip(1 - far / np.linalg.norm(old), 0, 1)          # corps très bas : la cuisse se couche sans se retourner
            way /= np.linalg.norm(way, axis=1, keepdims=True)
            spin = between_ways(np.repeat(old[None], n, 0), way)
            dst[thigh] = self.put(tracks, dst, thigh, knee - way * np.linalg.norm(old), spin, planted)
            self.put(tracks, dst, shin, knee, lean, planted)
        return tracks

    def settle(self, tracks, since):
        """Pose la carcasse sur le sol à partir de `since` ; jamais dessous."""
        skin = self.m.skin
        self.m.skin = [dict(part, names=["" if b in ("Rope", "Chain", "Plumb") else b for b in part["names"]]) for part in skin]      # ce qui pend ne porte pas le corps
        n, low = len(tracks["hips"]), self.above(tracks)
        self.m.skin = skin
        tracks["hips"][:, 2] += np.where(low < 0, -low, -low * ramp(n, (since - 0.12, 0), (since, 1)))
        return tracks

    def meet(self, tracks, head=0.0, tail=0.0):
        """Part de l'attente et y revient, en fondu court."""
        n, begin = len(tracks["hips"]), self.ready["idle"][1]
        for w, on in ((ramp(n, (0, 1), (head, 0)) if head else None, head), (ramp(n, ((n - 1) / FPS - tail, 0), ((n - 1) / FPS, 1)) if tail else None, tail)):
            if on:
                tracks = {b: between(v, np.repeat(begin[b][:1], n, 0), w) for b, v in tracks.items()}
        return tracks


def gait(p, off, duty, reach, lift):
    """Un pied : trajet et inclinaison (talon levé au départ, pointe relevée à la pose)."""
    q = (p + off) % 1.0
    back = np.clip((q - duty) / (1 - duty), 0, 1)
    return stride(q, duty, reach, lift), 30 * np.sin(np.pi * np.clip(back * 1.6, 0, 1)) - 12 * np.sin(np.pi * np.clip(back * 2 - 1, 0, 1))


def bourdon(k):
    """La cloche a son propre élan : le corps la lance, elle part en retard, et c'est elle qui entraîne le corps au retour. Le battant suit avec un retard de plus."""
    def bell(n, pitch=0, roll=0, twist=0, arm=0, back=0, swing=0, elbow=0, loop=False, knock=0):
        """arm : bras écarté du corps ; back : bras vers l'arrière ; swing : bras tourné à plat ; elbow : coude plié vers l'avant."""
        pitch, roll, twist, arm, back, swing, elbow = (chan(n, v) for v in (pitch, roll, twist, arm, back, swing, elbow))
        return (("torso", SIDE, pitch), ("torso", ROLL, roll), ("torso", SPIN, twist), ("arm_R", SIDE, back - 0.8 * pitch), ("arm_R", ROLL, arm - 0.6 * roll), ("arm_R", SPIN, swing), ("forearm_R", SIDE, -elbow),
                ("Clapper", SIDE, np.clip(2.0 * spring(pitch, 130, 7, loop) + chan(n, knock), -38, 38)), ("Clapper", ROLL, np.clip(2.0 * spring(roll, 130, 7, loop), -30, 30)),
                ("Rope", SIDE, -0.8 * pitch + 1.2 * spring(pitch, 90, 6, loop)), ("Rope", ROLL, -0.8 * roll + 1.2 * spring(roll + 0.4 * twist, 90, 6, loop)), ("Wheel", SIDE, 3 * pitch))

    n = frames(2.8)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    k.keep("idle", "à la main : la cloche se balance, la masse traîne", k.pose(n, drop=2 - 2 * np.cos(2 * a), x=3.5 * np.sin(a), turns=bell(n, 2.5 * np.sin(2 * a + 0.7), 5 * np.sin(a - 0.6), 5 * np.sin(a + 0.4), 7 + 5 * np.sin(a - 1.3), 9 * np.sin(a - 1.0), 0, 12 + 7 * np.sin(a - 1.7), True)), loop=True)

    span, duty = 0.9, 0.62
    n = frames(span)
    p = np.arange(n) / (n - 1)
    q = 2 * np.pi * p
    left, heel_l = gait(p, 0.0, duty, 92, 20)
    right, heel_r = gait(p, 0.5, duty, 92, 20)
    thud = sum(np.exp(-np.mod(p - s, 1.0) * span / 0.10) * (1 - np.exp(-np.mod(p - s, 1.0) * span / 0.025)) for s in (0.0, 0.5))
    k.keep("move", "à la main : chaque pas fait sonner la masse, la cloche roule", k.pose(n, drop=1 + 13 * thud, x=8 * np.sin(q + 0.3), roll=-4 * np.sin(q + 0.3), twist=-6 * np.cos(q), feet={"L": left, "R": right}, tilt={"L": heel_l, "R": heel_r},
           turns=bell(n, 7 + 7 * thud, 11 * np.sin(q - 0.5), 9 * np.cos(q - 0.4), 15 + 9 * np.sin(q - 1.2), 30 * np.cos(q - 0.5), 0, 20 + 14 * np.cos(q - 1.2), True)), loop=True)

    # Balayage : la masse part derrière et monte, toute la cloche se vrille ; arrêt net ; puis le pied avance, la cloche se dévrille et la masse fauche devant
    n = frames(0.7)
    step = lambda *keys: path(n, *keys)
    O = (0, 0, 0)
    k.keep("attack_windup", "à la main : cloche vrillée, masse haute derrière, puis fauchage", k.meet(k.pose(n, drop=[(0, 0), (0.10, 9), (0.28, -3), (0.52, 1), (0.62, 12), (0.7, 13)], x=[(0, 0), (0.28, -13), (0.52, -16), (0.7, 7)], y=[(0, 0), (0.28, -14), (0.52, -18), (0.7, 20)],
           twist=[(0, 0), (0.09, -8), (0.3, 20), (0.53, 24), (0.7, -20)], feet={"R": step((0.08, O), (0.18, (-7, -14, 15)), (0.28, (-14, -26, 0)), (0.54, (-14, -26, 0)), (0.61, (-10, 8, 20)), (0.68, (-4, 34, 0)))}, tilt={"L": [(0.5, 0), (0.64, 12), (0.7, 8)]},
           turns=bell(n, [(0, 0), (0.09, 8), (0.3, -12), (0.53, -15), (0.7, 17)], [(0, 0), (0.09, 6), (0.3, -15), (0.53, -19), (0.64, 5), (0.7, 13)], [(0, 0), (0.09, -12), (0.31, 50), (0.53, 56), (0.7, -56)],
                      [(0, 7), (0.1, 2), (0.32, 112), (0.53, 121), (0.63, 92), (0.7, 74)], 0, [(0.1, 0), (0.32, 22), (0.54, 27), (0.7, -42)], [(0, 12), (0.1, 30), (0.33, 8), (0.58, 4), (0.7, 0)]), shake=([(0.24, 0), (0.34, 1.0), (0.52, 1.6), (0.57, 0)], 22)), head=0.05))

    n = frames(0.95)
    home = path(n, (0, (-4, 34, 0)), (0.44, (-4, 34, 0)), (0.56, (-2, 16, 12)), (0.68, O))
    k.keep("attack", "à la main : la masse emporte la cloche, elle rebondit et se recale", k.meet(k.pose(n, drop=[(0, 13), (0.12, 17), (0.34, 8), (0.5, 3), (0.68, 7), (0.85, 0)], x=[(0, 7), (0.13, 17), (0.4, 12), (0.75, 0)], y=[(0, 20), (0.12, 27), (0.4, 18), (0.75, 0)],
           twist=[(0, -20), (0.13, -37), (0.38, -28), (0.75, 0)], feet={"R": home}, tilt={"L": [(0, 8), (0.12, 16), (0.4, 0)]},
           turns=bell(n, [(0, 17), (0.14, 10), (0.34, -7), (0.55, 6), (0.8, 0)], [(0, 13), (0.15, 21), (0.38, -6), (0.6, 5), (0.85, 0)], [(0, -56), (0.14, -84), (0.26, -72), (0.66, 6), (0.88, 0)],
                      [(0, 74), (0.14, 66), (0.3, 42), (0.55, 16), (0.72, 1), (0.9, 7)], 0, [(0, -42), (0.14, -58), (0.34, -38), (0.62, 0)], [(0, 0), (0.15, 20), (0.34, 46), (0.6, 4), (0.8, 16), (0.94, 12)]), shake=([(0, 2.2), (0.3, 0)], 23)), tail=0.14), impact=0.0)

    # Surcharge : la cloche plonge, puis bascule gueule ouverte vers le héros et gronde ; le battant frappe à la dernière image
    n = frames(0.75)
    k.keep("overload_windup", "à la main : elle plonge, bascule gueule au héros, gronde ; le battant frappe", k.meet(k.pose(n, drop=[(0, 0), (0.15, 15), (0.34, -5), (0.6, -3), (0.75, 7)], y=[(0, 0), (0.15, 13), (0.36, -15), (0.62, -24), (0.75, -4)], pitch=[(0, 0), (0.15, 8), (0.36, -7), (0.75, -3)],
           feet={"L": path(n, (0.14, O), (0.24, (9, 7, 11)), (0.33, (15, 12, 0))), "R": path(n, (0.18, O), (0.28, (-9, -7, 11)), (0.37, (-15, -12, 0)))},
           turns=bell(n, [(0, 0), (0.16, 31), (0.38, -80), (0.62, -93), (0.75, -68)], 0, 0, [(0, 7), (0.16, 18), (0.38, 72), (0.62, 84), (0.75, 58)], [(0, 0), (0.16, -20), (0.4, 20), (0.62, 34), (0.75, 5)], 0, [(0, 12), (0.4, 34), (0.75, 10)],
                      knock=[(0.38, 0), (0.6, 30), (0.66, 32), (0.75, -38)]), shake=([(0.3, 0), (0.42, 1.2), (0.66, 4.2), (0.72, 1)], 26)), head=0.05))

    n = frames(1.5)
    sides = {"L": path(n, (0, (15, 12, 0)), (0.9, (15, 12, 0)), (1.0, (8, 6, 9)), (1.1, O)), "R": path(n, (0, (-15, -12, 0)), (1.05, (-15, -12, 0)), (1.15, (-8, -6, 9)), (1.25, O))}
    ring = ramp(n, (0, 6), (0.25, 4), (0.9, 0)) * np.sin(2 * np.pi * 15 * np.arange(n) / FPS)
    k.keep("overload", "à la main : la note part, la cloche recule et vibre, puis retombe lourdement", k.meet(k.pose(n, drop=[(0, 7), (0.07, -8), (0.24, 13), (0.5, 8), (0.9, 9), (1.1, 17), (1.35, 0)], y=[(0, -4), (0.07, -33), (0.24, -27), (0.9, -16), (1.25, 0)], pitch=[(0, -3), (0.07, -13), (0.3, -3), (1.2, 0)], feet=sides,
           turns=bell(n, ramp(n, (0, -68), (0.07, -106), (0.24, -82), (0.42, -90), (0.82, -82), (1.08, 17), (1.26, -8), (1.44, 0)) + 0.5 * ring, ring, 0, [(0, 58), (0.08, 98), (0.3, 50), (0.5, 62), (0.9, 52), (1.14, 2), (1.4, 7)], [(0, 5), (0.08, 26), (0.3, 0), (0.9, 8), (1.12, -24), (1.4, 0)], 0, [(0, 10), (0.1, 44), (0.35, 12), (1.1, 40), (1.45, 12)],
                      knock=ramp(n, (0, -38), (0.1, 30), (0.24, -24), (0.38, 15), (0.55, 0)))), tail=0.12), impact=0.0)

    n = frames(0.36)
    k.keep("hit", "à la main : la cloche sonne, le battant cogne", k.meet(k.pose(n, drop=[(0, 0), (0.06, 6), (0.24, 0)], y=[(0, 0), (0.05, -8), (0.32, 0)], turns=bell(n, [(0, 0), (0.05, -13), (0.18, 6), (0.33, 0)], [(0, 0), (0.05, 8), (0.18, -5), (0.33, 0)], [(0, 0), (0.05, 8), (0.3, 0)], [(0, 7), (0.07, 24), (0.3, 7)], [(0, 0), (0.07, -18), (0.3, 0)], 0, 12,
                  knock=[(0, 0), (0.06, 30), (0.16, -18), (0.3, 0)]), shake=([(0, 2.5), (0.3, 0)], 21)), head=0.02, tail=0.08))

    # Mort : le coup la soulève, les jambes cèdent, la cloche tombe droit sur sa gueule, rebondit, bascule et roule sur le flanc
    n = frames(1.7)
    HIT = 0.34          # couché avant que le jeu dissolve le corps (1 s)
    side = ramp(n, (HIT + 0.04, 0), (HIT + 0.33, 88), (HIT + 0.44, 79), (HIT + 0.58, 88), (HIT + 0.8, 84))
    fall = k.pose(n, drop=[(0, 0), (0.09, -12), (0.24, 4), (HIT, 50), (HIT + 0.08, 40), (HIT + 0.15, 50), (HIT + 0.33, 42)], x=[(HIT, 0), (HIT + 0.36, 34), (HIT + 0.95, 42)], y=[(0, 0), (0.1, -18), (HIT, -8)], planted=[(HIT, 1), (HIT + 0.2, 0)],
                  feet={"L": path(n, (0.1, O), (0.3, (16, 14, 0))), "R": path(n, (0.16, O), (0.34, (-16, -10, 0)))},
                  turns=bell(n, [(0, 0), (0.08, -24), (0.28, 12), (HIT, 3), (HIT + 0.1, -7), (HIT + 0.3, 5)], ramp(n, (0, 0), (0.08, 11), (0.28, -8), (HIT, -4)) + side, [(HIT + 0.1, 0), (HIT + 0.5, 20), (HIT + 0.9, 28)], ramp(n, (0, 7), (0.09, 62), (0.3, 34), (HIT, 66), (HIT + 0.14, 24)) + 0.25 * side, [(0, 0), (0.1, -40), (HIT, 20), (HIT + 0.4, -30)], 0, [(0, 12), (HIT, 50), (HIT + 0.3, 30)],
                             knock=[(0, 0), (0.08, 34), (0.26, -30), (HIT, 20), (HIT + 0.1, -30), (HIT + 0.3, 0)]), shake=([(0, 3), (0.3, 1), (HIT, 5), (HIT + 0.35, 0)], 19))
    k.keep("death", "à la main : les jambes cèdent, la cloche tombe, sonne et roule sur le flanc", k.settle(k.meet(fall, head=0.04), HIT))


def glaneur(k):
    """Une petite bête de somme : tout se fait sous le poids de la hotte, qui arrive toujours en retard et l'emporte plus loin qu'il ne veut."""
    def body(n, pitch=0, roll=0, twist=0, head=0, look=0, arm=0, out=0, elbow=0, staff=0, staff_roll=0, left=0, left_out=0, left_elbow=0, sack=0, loop=False):
        """arm et left : bras levés vers l'avant puis au-dessus ; out : écartés ; staff : crosse basculée vers l'avant ; sack : hotte basculée vers l'avant."""
        pitch, roll, twist, head, look, arm, out, elbow, staff, staff_roll, left, left_out, left_elbow, sack = (chan(n, v) for v in (pitch, roll, twist, head, look, arm, out, elbow, staff, staff_roll, left, left_out, left_elbow, sack))
        late, sway = spring(pitch, 150, 9, loop), spring(roll + 0.35 * twist, 120, 8, loop)
        return (("torso", SIDE, pitch), ("torso", ROLL, roll), ("torso", SPIN, twist), ("head", SIDE, head - 0.55 * pitch), ("head", SPIN, look - 0.7 * twist), ("arm_R", SIDE, -arm), ("arm_R", ROLL, out), ("forearm_R", SIDE, -elbow), ("Croc", SIDE, staff), ("Croc", ROLL, staff_roll),
                ("arm_L", SIDE, -left), ("arm_L", ROLL, -left_out), ("forearm_L", SIDE, -left_elbow), ("Hotte", SIDE, sack + np.clip(1.1 * late, -26, 26)), ("Hotte", ROLL, np.clip(1.3 * sway, -20, 20)), ("rag", SIDE, 0.8 * late - 0.6 * pitch))

    O = (0, 0, 0)
    n = frames(2.4)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    shrug = np.exp(-((np.arange(n) / FPS - 1.5) / 0.11) ** 2)                                          # il remonte sa hotte d'un coup d'épaules, une fois par boucle
    k.keep("idle", "à la main : il souffle sous la charge, remonte sa hotte, cherche des yeux", k.pose(n, drop=3 - 2.5 * np.cos(2 * a) + 5 * np.roll(shrug, -10) - 6 * shrug, x=3 * np.sin(a), turns=body(n, 5 + 3 * np.sin(2 * a + 0.5) - 9 * shrug, 3.5 * np.sin(a), 4 * np.sin(a + 0.5), 4 * np.sin(2 * a - 0.6) - 8 * shrug, 26 * np.sin(a + 0.9), 3 * np.sin(2 * a), 0, 0, 3 * np.sin(a), 0, 14 + 5 * np.sin(2 * a) + 16 * shrug, 6, 22 + 14 * shrug, 0, True)), loop=True)

    span, duty = 0.64, 0.56
    n = frames(span)
    p = np.arange(n) / (n - 1)
    q = 2 * np.pi * p
    left, heel_l = gait(p, 0.0, duty, 84, 19)
    right, heel_r = gait(p, 0.5, duty, 84, 19)
    thud = sum(np.exp(-np.mod(p - s, 1.0) * span / 0.08) * (1 - np.exp(-np.mod(p - s, 1.0) * span / 0.02)) for s in (0.0, 0.5))
    k.keep("move", "à la main : trot plié, la crosse plantée un pas sur deux, la hotte saute", k.pose(n, drop=4 + 11 * thud, x=5 * np.sin(q + 0.3), roll=-4 * np.sin(q + 0.3), twist=-9 * np.cos(q), feet={"L": left, "R": right}, tilt={"L": heel_l, "R": heel_r},
           turns=body(n, 17 + 7 * thud, 7 * np.sin(q - 0.3), 13 * np.cos(q), -6 - 5 * thud, 0, 16 + 26 * np.cos(q + 0.3), 6, 14, 12 - 16 * np.cos(q + 0.3), 0, 20 - 30 * np.cos(q), 8, 34, 0, True)), loop=True)

    # Crosse : il recule d'un pas, arme la crosse par-dessus l'épaule à deux mains, se fige ; puis saute dessus de tout son poids
    n = frames(0.6)
    k.keep("attack_windup", "à la main : crosse armée au-dessus de l'épaule, puis abattue d'un bond", k.meet(k.pose(n, drop=[(0, 0), (0.08, 9), (0.24, -3), (0.44, 2), (0.53, -12), (0.6, 13)], y=[(0, 0), (0.24, -17), (0.44, -23), (0.6, 27)], twist=[(0, 0), (0.25, 21), (0.45, 25), (0.6, -14)],
           feet={"R": path(n, (0.06, O), (0.14, (-5, -16, 12)), (0.22, (-9, -30, 0)), (0.47, (-9, -30, 0)), (0.54, (-7, -14, 16)), (0.6, (-6, -6, 0))), "L": path(n, (0.43, O), (0.52, (3, 24, 22)), (0.59, (4, 44, 0)))}, tilt={"R": [(0.44, 0), (0.53, 26), (0.6, 16)]},
           turns=body(n, [(0, 5), (0.08, 15), (0.25, -17), (0.45, -22), (0.6, 36)], [(0, 0), (0.25, -9), (0.45, -11), (0.6, 7)], [(0, 0), (0.25, 27), (0.45, 32), (0.6, -20)], [(0, 0), (0.25, 7), (0.45, 9), (0.6, -10)], 0,
                      [(0, 0), (0.08, -12), (0.25, 128), (0.46, 142), (0.6, 62)], [(0, 0), (0.25, 20), (0.45, 24), (0.6, -14)], [(0, 0), (0.25, 20), (0.46, 26), (0.6, -6)], [(0, 0), (0.25, 52), (0.46, 44), (0.55, 80), (0.6, 128)], 0,
                      [(0, 14), (0.25, 76), (0.45, 84), (0.6, -28)], [(0, 6), (0.25, 22), (0.45, 26), (0.6, 30)], [(0, 22), (0.25, 20), (0.6, 42)]), shake=([(0.22, 0), (0.3, 0.7), (0.43, 1.3), (0.48, 0)], 21)), head=0.04))

    n = frames(0.85)
    k.keep("attack", "à la main : la crosse mord, la hotte le pousse dans le dos, il l'arrache et se redresse", k.meet(k.pose(n, drop=[(0, 13), (0.09, 21), (0.3, 16), (0.44, 10), (0.56, 5), (0.8, 0)], y=[(0, 27), (0.1, 33), (0.32, 29), (0.5, 12), (0.75, 0)], twist=[(0, -14), (0.1, -19), (0.34, -12), (0.6, 0)],
           feet={"L": path(n, (0, (4, 44, 0)), (0.42, (4, 44, 0)), (0.53, (2, 20, 13)), (0.64, O)), "R": path(n, (0, (-6, -6, 0)), (0.6, (-6, -6, 0)), (0.68, (-3, -3, 8)), (0.76, O))}, tilt={"R": [(0, 16), (0.1, 22), (0.4, 0)]},
           turns=body(n, [(0, 36), (0.1, 47), (0.3, 38), (0.45, -9), (0.62, 10), (0.8, 5)], [(0, 7), (0.1, 10), (0.4, -4), (0.7, 0)], [(0, -20), (0.1, -27), (0.34, -16), (0.48, 12), (0.75, 0)], [(0, -10), (0.3, -4), (0.6, 0)], 0,
                      [(0, 62), (0.08, 42), (0.3, 46), (0.44, 82), (0.64, 10), (0.8, 0)], [(0, -14), (0.3, -8), (0.6, 0)], [(0, -6), (0.1, 0), (0.44, 34), (0.7, 0)], [(0, 128), (0.08, 92), (0.3, 91), (0.44, 24), (0.68, -6), (0.8, 0)], 0,
                      [(0, -28), (0.1, -44), (0.4, 20), (0.8, 14)], [(0, 30), (0.4, 16), (0.8, 6)], [(0, 42), (0.5, 24), (0.8, 22)], [(0, 0), (0.1, 11), (0.3, 3), (0.5, 0)]), shake=([(0, 2), (0.24, 0)], 20)), tail=0.14), impact=0.0)

    # Déversement : il s'assoit sous la charge, recule la hotte très bas ; puis il plonge et la hotte passe par-dessus sa tête
    n = frames(0.95)
    wide = {"L": path(n, (0.12, O), (0.22, (8, 10, 10)), (0.32, (13, 18, 0))), "R": path(n, (0.20, O), (0.31, (-8, -9, 10)), (0.42, (-13, -16, 0)))}
    k.keep("dump_windup", "à la main : il s'assoit sous la hotte, puis la jette par-dessus sa tête", k.meet(k.pose(n, drop=[(0, 0), (0.18, 8), (0.44, 23), (0.72, 27), (0.85, 2), (0.95, 16)], y=[(0, 0), (0.44, -15), (0.72, -21), (0.95, 20)], pitch=[(0, 0), (0.44, -8), (0.72, -10), (0.95, 12)], feet=wide, tilt={"R": [(0.72, 0), (0.95, 18)]},
           turns=body(n, [(0, 5), (0.16, 17), (0.44, -26), (0.72, -32), (0.95, 46)], 0, 0, [(0, 0), (0.44, 18), (0.72, 24), (0.95, 8)], 0, [(0, 0), (0.2, 12), (0.44, 62), (0.72, 72), (0.95, -30)], [(0, 0), (0.44, 24), (0.95, 30)], [(0, 0), (0.44, 24), (0.95, 0)], [(0, 0), (0.44, -52), (0.72, -58), (0.95, 42)], [(0, 0), (0.44, 18), (0.95, 30)],
                      [(0, 14), (0.44, 62), (0.72, 72), (0.95, -40)], [(0, 6), (0.44, 26), (0.95, 34)], [(0, 22), (0.44, 44), (0.95, 10)], [(0, 0), (0.18, 7), (0.44, -25), (0.74, -32), (0.86, 20), (0.95, 68)]), shake=([(0.36, 0), (0.48, 0.8), (0.72, 2.4), (0.78, 0)], 20)), head=0.05))

    n = frames(1.3)
    close = {"L": path(n, (0, (13, 18, 0)), (0.82, (13, 18, 0)), (0.92, (7, 9, 9)), (1.02, O)), "R": path(n, (0, (-13, -16, 0)), (0.94, (-13, -16, 0)), (1.03, (-7, -8, 9)), (1.12, O))}
    k.keep("dump", "à la main : la hotte se vide, deux secousses, puis le contrepoids la ramène", k.meet(k.pose(n, drop=[(0, 16), (0.1, 25), (0.24, 15), (0.34, 24), (0.48, 15), (0.58, 22), (0.82, 12), (1.0, 16), (1.2, 0)], y=[(0, 20), (0.1, 27), (0.6, 22), (0.86, -7), (1.1, 0)], pitch=[(0, 12), (0.1, 15), (0.6, 11), (0.86, -6), (1.1, 0)], feet=close, tilt={"R": [(0, 18), (0.2, 22), (0.7, 0)]},
           turns=body(n, [(0, 46), (0.1, 57), (0.24, 44), (0.34, 55), (0.48, 43), (0.58, 52), (0.86, -15), (1.04, 13), (1.22, 5)], [(0, 0), (0.24, 7), (0.48, -7), (0.7, 0)], 0, [(0, 8), (0.6, 12), (0.86, 6), (1.1, 0)], 0, [(0, -30), (0.1, -42), (0.6, -32), (0.88, 46), (1.16, 0)], [(0, 30), (0.6, 26), (1.1, 0)], [(0, 0), (0.88, 26), (1.16, 0)], [(0, 42), (0.12, 22), (0.6, 20), (0.88, -40), (1.16, 0)], [(0, 30), (0.6, 24), (1.1, 0)],
                      [(0, -40), (0.1, -50), (0.6, -40), (0.88, 44), (1.16, 14)], [(0, 34), (0.6, 28), (1.1, 6)], [(0, 10), (0.88, 40), (1.16, 22)], [(0, 68), (0.1, 76), (0.24, 62), (0.34, 75), (0.48, 62), (0.58, 73), (0.9, -18), (1.06, 8), (1.2, 0)])), tail=0.12), impact=0.0)

    n = frames(0.33)
    k.keep("hit", "à la main : il plie, la hotte lui retombe sur la nuque", k.meet(k.pose(n, drop=[(0, 0), (0.06, 9), (0.24, 2), (0.32, 0)], y=[(0, 0), (0.05, -13), (0.3, 0)], turns=body(n, [(0, 5), (0.05, -17), (0.17, 15), (0.3, 5)], [(0, 0), (0.05, 9), (0.3, 0)], [(0, 0), (0.05, 14), (0.3, 0)], [(0, 0), (0.05, 21), (0.18, -8), (0.3, 0)], 0, [(0, 0), (0.06, 24), (0.3, 0)], [(0, 0), (0.06, 16), (0.3, 0)], 0, [(0, 0), (0.06, -14), (0.3, 0)], 0, [(0, 14), (0.06, 46), (0.3, 14)], [(0, 6), (0.06, 28), (0.3, 6)], 22)), head=0.02, tail=0.08))

    # Mort : soulevé en arrière, la hotte le tire ; il retombe à genoux, elle bascule et l'écrase face contre terre
    n = frames(1.5)
    KNEE, HIT = 0.36, 0.66
    fall = k.pose(n, drop=[(0, 0), (0.08, -13), (0.2, -5), (KNEE, 42), (KNEE + 0.1, 38), (HIT, 62), (HIT + 0.1, 58), (HIT + 0.2, 62)], y=[(0, 0), (0.1, -24), (KNEE, -28), (HIT, -2), (HIT + 0.3, 3)], pitch=[(0, 0), (0.1, -14), (KNEE, 0), (HIT, 68), (HIT + 0.1, 62), (HIT + 0.22, 68)], roll=[(KNEE, 0), (HIT, 8), (HIT + 0.3, 12)],
                  planted=[(0, 1), (0.05, 0.3), (0.2, 0.3), (KNEE, 0.9), (HIT - 0.08, 0.4), (HIT, 0)], feet={"L": path(n, (0.1, O), (KNEE, (8, -34, 6))), "R": path(n, (0.1, O), (KNEE, (-9, -24, 6)))}, tilt={"L": [(0.16, 0), (KNEE, 62)], "R": [(0.16, 0), (KNEE, 56)]},
                  turns=body(n, [(0, 5), (0.08, -32), (0.22, -18), (KNEE, 22), (KNEE + 0.1, 12), (HIT, 20), (HIT + 0.1, 13), (HIT + 0.24, 18)], [(0, 0), (0.1, 11), (KNEE, -8), (HIT, 5)], [(0, 0), (0.1, 17), (HIT, 9)], [(0, 0), (0.08, 32), (KNEE, 8), (HIT, 12), (HIT + 0.1, -10), (HIT + 0.24, -2)], [(KNEE, 0), (HIT, 24)], [(0, 0), (0.1, 72), (KNEE, 24), (HIT, 96), (HIT + 0.2, 84)], [(0, 0), (0.1, 42), (HIT, 46)], [(0, 0), (0.1, 24), (HIT, 10)], [(0, 0), (0.12, -34), (HIT, 60), (HIT + 0.2, 72)], [(0, 0), (HIT, 24)],
                             [(0, 14), (0.1, 78), (KNEE, 20), (HIT, 108), (HIT + 0.2, 92)], [(0, 6), (0.1, 48), (HIT, 40)], [(0, 22), (HIT, 10)], [(0, 0), (0.1, -22), (KNEE, 6), (HIT, 24), (HIT + 0.12, 44), (HIT + 0.24, 31), (HIT + 0.38, 36)]), shake=([(0, 2), (0.3, 0)], 18))
    k.keep("death", "à la main : tiré en arrière, à genoux, puis écrasé par sa hotte", k.settle(k.meet(fall, head=0.04), HIT))


class Compass(Walker):
    """Un compas : deux jambes d'un seul os au même pivot. On pose les pointes, la hauteur du pivot en découle ; une jambe libre vise seulement."""
    def __init__(self, folder):
        super().__init__(folder)
        self.long = {s: np.linalg.norm(self.sole["leg_" + s] - self.here["leg_" + s][0, :3]) for s in "LR"}

    def stand(self, n, tips, free=None, x=0, y=0, drop=0, pitch=0, roll=0, twist=0, head=0, look=0, head_roll=0, loop=False, height=None, lay=0):
        """lay : fil à plomb couché vers l'avant ; tips : {L, R: position de la pointe, images x 3} ; free : {côté: 0 posée, 1 libre} ; height : hauteur du pivot imposée (mort)."""
        m, tracks = self.m, {b: np.repeat(v, n, 0) for b, v in self.rest.items()}
        x, y, drop, pitch, roll, twist, head, look, head_roll = (chan(n, v) for v in (x, y, drop, pitch, roll, twist, head, look, head_roll))
        goals = {s: tips[s] + np.zeros((n, 3)) for s in "LR"}
        bear = {s: np.maximum(1 - chan(n, 0 if free is None else free.get(s, 0)), 1e-4) for s in "LR"}
        tall = {s: goals[s][:, 2] + np.sqrt(np.maximum(self.long[s] ** 2 - (goals[s][:, 0] - x) ** 2 - (goals[s][:, 1] - y) ** 2, 400)) for s in "LR"}
        z = (tall["L"] * bear["L"] + tall["R"] * bear["R"]) / (bear["L"] + bear["R"]) - drop if height is None else chan(n, height)
        tracks["hips"][:, :3] += np.stack([x, y, z - self.here["hips"][0, 2]], 1)
        late, sway, whirl = spring(pitch + 0.5 * y, 70, 5, loop), spring(roll + 0.5 * x, 70, 5, loop), spring(twist, 110, 9, loop)
        fly = np.minimum(np.abs(np.gradient(np.unwrap(twist, period=1e9))) * FPS / 18, 46)                  # le tour fait voler la toile et le fil à plomb
        for bone, axis, deg in (("hips", SIDE, pitch), ("hips", ROLL, roll), ("hips", SPIN, twist), ("Head", SIDE, head - 0.6 * pitch), ("Head", ROLL, head_roll - 0.6 * roll), ("Head", SPIN, look - 0.4 * whirl),
                                ("Chain", SIDE, -pitch + np.clip(1.3 * late, -50, 50) - 0.8 * fly - chan(n, lay)), ("Chain", ROLL, -roll + np.clip(1.3 * sway, -50, 50)), ("Rag", SIDE, -0.7 * pitch * (1 - chan(n, lay) / 84) + np.clip(late, -40, 40) + 0.7 * fly), ("Rag", ROLL, np.clip(0.8 * sway, -30, 30)), ("Rag", SPIN, np.clip(0.5 * whirl, -40, 40))):
            tracks = self.bend(tracks, bone, axis, deg)
        dst = m.world(tracks, tracks)
        for s in "LR":
            bone = "leg_" + s
            joint = dst[bone][:, :3]
            old = self.sole[bone] - self.here[bone][0, :3]
            spin0 = about(SPIN, twist)
            way = goals[s] - joint
            spin = mul(between_ways(turn(spin0, np.repeat(old[None], n, 0)), way), spin0)
            way = way / np.linalg.norm(way, axis=1, keepdims=True)
            flat = np.radians((1 if s == "R" else -1) * chan(n, lay))[:, None] / 2                                  # mort : l'arc gradué se couche à plat avec la jambe
            spin = mul(np.concatenate([way * np.sin(flat), np.cos(flat)], 1), spin)
            slip = np.clip(np.linalg.norm(goals[s] - joint, axis=1) - self.long[s], -14, 14) * np.clip(bear[s], 0, 1)
            self.put(tracks, dst, bone, joint + way * slip[:, None], spin, 1.0)
        return tracks


def arpenteur(k):
    """Il se déplace comme on reporte une mesure : une pointe plantée, l'autre décrit l'arc. Tous ses gestes finissent par une pointe qui mord le sol."""
    L0, R0 = k.sole["leg_L"] * [1, 1, 0], k.sole["leg_R"] * [1, 1, 0]
    n = frames(3.0)
    t = np.arange(n) / FPS
    a = 2 * np.pi * t / t[-1]
    tick = 22 * (ramp(n, (0.5, 0), (0.58, 1), (1.2, 1), (1.28, -1), (2.1, -1), (2.18, 0)))               # la loupe saute d'un repère à l'autre, sans glisser
    k.keep("idle", "à la main : il mesure, la loupe saute d'un repère à l'autre", k.stand(n, {"L": L0, "R": R0}, x=5 * np.sin(a), y=3 * np.sin(2 * a), roll=2 * np.sin(a), pitch=2 * np.sin(2 * a), twist=4 * np.sin(a + 0.6), look=tick, head=5 + 4 * np.sin(2 * a), head_roll=0.35 * tick, loop=True), loop=True)

    span, duty, reach = 0.86, 0.54, 160
    n = frames(span)
    p = np.arange(n) / (n - 1)
    q = 2 * np.pi * p
    tips, free = {}, {}
    for s, side, off in (("L", 1, 0.0), ("R", -1, 0.5)):
        air = np.sin(np.pi * np.clip(((p + off) % 1.0 - duty) / (1 - duty), 0, 1))
        tips[s] = stride(p + off, duty, reach, 30) + np.stack([side * (26 + 62 * air), 0 * p, 0 * p], 1)
        free[s] = np.clip(air * 4, 0, 1)
    k.keep("move", "à la main : compas, une pointe plantée, l'autre fauche l'arc", k.stand(n, tips, free, x=11 * np.sin(q - 0.1), roll=9 * np.sin(q - 0.1), pitch=8 + 3 * np.cos(2 * q), twist=-24 * np.cos(q), look=16 * np.cos(q), head=-3 + 4 * np.cos(2 * q + 0.8), loop=True), loop=True)

    # Tracé : les pointes se joignent, il se dresse de toute sa hauteur et pivote d'un tour ; arrêt ; puis il s'ouvre d'un coup et les deux pointes mordent
    def about_pivot(angle, spread, lift=0):
        c, s = np.cos(np.radians(angle)), np.sin(np.radians(angle))
        return {"L": np.stack([spread * c, -spread * s, 0 * c + lift], 1), "R": np.stack([-spread * c, spread * s, 0 * c], 1)}
    n = frames(0.75)
    spin = ramp(n, (0.04, 0), (0.12, -24), (0.5, 360), (0.75, 360))
    spread = ramp(n, (0, 62.8), (0.1, 84), (0.3, 9), (0.62, 6), (0.75, 146))
    k.keep("attack_windup", "à la main : pointes jointes, un tour sur lui-même, puis il s'ouvre et plante", k.meet(k.stand(n, about_pivot(spin + 9.2 * ramp(n, (0, 1), (0.3, 0)), spread, ramp(n, (0.1, 0), (0.24, 10), (0.46, 10), (0.56, 0))), {"L": [(0.08, 0), (0.16, 1), (0.48, 1), (0.58, 0)]}, y=[(0, 0), (0.5, -4), (0.62, -9), (0.75, 9)], drop=0,
           pitch=[(0, 0), (0.1, 9), (0.3, -4), (0.62, -11), (0.75, 21)], twist=spin, head=[(0, 5), (0.1, 16), (0.35, -12), (0.62, -19), (0.75, 24)]), head=0.05))

    n = frames(0.72)
    k.keep("attack", "à la main : il reste planté, les jambes vibrent, puis les pointes se referment", k.meet(k.stand(n, about_pivot(9.2 * ramp(n, (0.34, 0), (0.6, 1)), ramp(n, (0, 146), (0.07, 158), (0.34, 152), (0.6, 62.8)), ramp(n, (0.34, 0), (0.44, 9), (0.56, 0))), y=[(0, 9), (0.08, 12), (0.3, 7), (0.55, 0)], drop=0, twist=0 * np.arange(n),
           pitch=ramp(n, (0, 21), (0.08, 29), (0.2, 17), (0.34, 20), (0.54, -4), (0.7, 0)), roll=ramp(n, (0, 3.5), (0.3, 0)) * np.sin(2 * np.pi * 17 * np.arange(n) / FPS), head=[(0, 24), (0.08, 33), (0.2, 12), (0.36, 17), (0.56, -3), (0.7, 5)]), tail=0.12), impact=0.0)

    # Pointage : une jambe se lève, droite, et désigne le héros ; elle recule d'un cran ; puis il se fend comme un escrimeur
    n = frames(0.85)
    k.keep("point_windup", "à la main : une jambe se lève et désigne le héros, recule, puis fente", k.meet(k.stand(n, {"L": L0 + path(n, (0.06, (0, 0, 0)), (0.3, (-44, -38, 0))), "R": path(n, (0, tuple(R0)), (0.1, (-66, -34, 4)), (0.36, (-16, 232, 236)), (0.58, (-14, 232, 246)), (0.7, (-20, 205, 208)), (0.85, (-8, 226, 74)))}, {"R": [(0, 0), (0.1, 0.9), (0.16, 1), (0.85, 1)], "L": 0},
           x=[(0, 0), (0.3, 10), (0.7, 12), (0.85, 4)], y=[(0, 0), (0.1, 10), (0.34, -40), (0.6, -46), (0.71, -74), (0.85, 42)], pitch=[(0, 0), (0.1, 9), (0.34, -16), (0.6, -18), (0.71, -25), (0.85, 19)], roll=[(0, 0), (0.34, 5), (0.85, 0)], twist=[(0, 0), (0.34, -17), (0.71, -24), (0.85, -10)],
           head=[(0, 5), (0.34, 14), (0.71, 18), (0.85, -4)], look=[(0, 0), (0.34, 12), (0.85, 8)]), head=0.05))

    n = frames(0.9)
    k.keep("point", "à la main : la pointe transperce, il reste fendu, puis se ramasse", k.meet(k.stand(n, {"L": L0 + path(n, (0, (-44, -38, 0)), (0.5, (-44, -38, 0)), (0.62, (-20, -18, 12)), (0.74, (0, 0, 0))), "R": path(n, (0, (-8, 226, 74)), (0.07, (-8, 214, 0)), (0.36, (-8, 208, 0)), (0.5, (-24, 110, 26)), (0.64, tuple(R0)))}, {"R": [(0, 1), (0.07, 0.4), (0.34, 0.4), (0.42, 1), (0.58, 1), (0.66, 0)], "L": [(0.5, 0), (0.58, 0.8), (0.66, 0.8), (0.74, 0)]},
           x=[(0, 4), (0.4, 4), (0.7, 0)], y=[(0, 42), (0.07, 74), (0.3, 66), (0.52, -6), (0.74, 0)], pitch=[(0, 19), (0.07, 29), (0.24, 21), (0.36, 23), (0.56, -7), (0.76, 0)], roll=ramp(n, (0, 3), (0.28, 0)) * np.sin(2 * np.pi * 16 * np.arange(n) / FPS), twist=[(0, -10), (0.07, -6), (0.4, -4), (0.7, 0)],
           head=[(0, -4), (0.08, 14), (0.3, 2), (0.6, 5)], look=[(0, 8), (0.5, 0)]), tail=0.14), impact=0.0)

    n = frames(0.33)
    k.keep("hit", "à la main : il plie du pivot, le fil à plomb s'affole", k.meet(k.stand(n, {"L": L0, "R": R0}, y=[(0, 0), (0.05, -21), (0.18, 7), (0.32, 0)], x=[(0, 0), (0.05, -8), (0.3, 0)], drop=0, pitch=[(0, 0), (0.05, -21), (0.18, 9), (0.32, 0)], roll=[(0, 0), (0.05, 9), (0.18, -5), (0.32, 0)], twist=[(0, 0), (0.05, 11), (0.3, 0)], head=[(0, 5), (0.05, 30), (0.18, -10), (0.32, 5)], head_roll=[(0, 0), (0.06, 16), (0.3, 0)]), head=0.02, tail=0.08))

    # Mort : cassé au pivot, les pointes dérapent, il descend en grand écart et la loupe tape le sol
    n = frames(1.4)
    HIT = 0.56
    slide = lambda side, far: path(n, (0.06, (0, 0, 0)), (0.16, (side * 8, 6, 0)), (HIT, (side * far, 20, 4)), (HIT + 0.3, (side * (far + 6), 24, 6)))
    fall = k.stand(n, {"L": L0 + slide(1, 168), "R": R0 + slide(-1, 160)}, y=[(0, 0), (0.08, -36), (0.24, -12), (HIT, 20), (HIT + 0.3, 26)], x=[(0, 0), (0.08, -12), (HIT, 8)], lay=[(0.3, 0), (HIT, 62), (HIT + 0.2, 84)], height=[(0, 230), (0.08, 226), (0.18, 224), (HIT, 26), (HIT + 0.1, 46), (HIT + 0.22, 26), (HIT + 0.32, 32), (HIT + 0.42, 26)],
                   pitch=[(0, 0), (0.08, -33), (0.24, -6), (HIT, 64), (HIT + 0.1, 54), (HIT + 0.24, 78), (HIT + 0.4, 74)], roll=[(0, 0), (0.08, 15), (0.28, -10), (HIT, 8), (HIT + 0.3, 14)], twist=[(0, 0), (0.1, 14), (HIT, -8), (HIT + 0.3, -14)], head=[(0, 5), (0.08, 44), (0.28, -18), (HIT, 20), (HIT + 0.12, 62), (HIT + 0.26, 48), (HIT + 0.4, 54)], head_roll=[(0, 0), (0.08, 24), (HIT, -12), (HIT + 0.2, 20)])
    k.keep("death", "à la main : les pointes dérapent, grand écart, la loupe tape le sol", k.settle(k.meet(fall, head=0.04), HIT))


if __name__ == "__main__":
    folder, out_json, notes = sys.argv[1:4]
    who = os.path.basename(os.path.normpath(folder))
    forge = (Compass if who == "arpenteur" else Walker)(folder)
    {"bourdon": bourdon, "glaneur": glaneur, "arpenteur": arpenteur}[who](forge)
    forge.finish({"bourdon": "du Bourdon", "glaneur": "du Glaneur", "arpenteur": "de l'Arpenteur"}[who] + ", animés à la main", "tools/heros/gestes_rebuts.py", out_json, notes)
