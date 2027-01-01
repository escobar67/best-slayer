"""Gestes du Fissureur, animés à la main : une bête de roche à quatre pattes, lourde devant, qui se cabre puis plonge dans le sol.

  BS_HEROS_GLB=<enm_fissureur_tripo_rig.glb> python gestes_fissureur.py <BS_Packs/Saved/reciblage/fissureur> <clips.json> <chiffres.json>
Les temps viennent du jeu (enemies.json > fissureur) : 0,8 s pour s'enfoncer (le jeu descend le corps de 1,6 m pendant ce temps), puis il ressort en 0,45 s.
Repère : composant d'Unreal, cm, face à +Y, gauche +X.
"""
import sys

import numpy as np

from controler_packs import FPS, aim, between, inv, mul, ramp, smooth_signs, turn, unit
from monstres import Forge

SIDE, SPIN, ROLL = (-1, 0, 0), (0, 0, 1), (0, 1, 0)
SPEED_MS = 2.4
HAND = {"L": np.array([50.0, 70, 2]), "R": np.array([-50.0, 70, 2])}              # bout des griffes au repos


def bake(folder, out_json, notes):
    k = Forge(folder)
    m = k.m
    rest = {b: v[:1] for b, v in m.model_clip("idle")[1].items()}
    here = m.world(rest, rest)
    frame = here["root"][:1, 3:]
    foot = {s: here["shin_" + s][0].copy() for s in "LR"}
    tip = {s: turn(inv(here["forearm_" + s][:, 3:]), (HAND[s] - here["forearm_" + s][0, :3])[None])[0] for s in "LR"}

    def chan(n, stops, size=None):
        """Suite de (temps, valeur) adoucie ; un nombre seul reste constant."""
        if isinstance(stops, np.ndarray) and stops.ndim:
            return stops
        if size is None:
            return np.full(n, float(stops)) if np.isscalar(stops) else ramp(n, *stops)
        return np.stack([ramp(n, *[(t, p[i]) for t, p in stops]) for i in range(size)], 1)

    def lag(x, loop, stiff=150, damp=13):
        """La queue suit le bassin un peu après."""
        y = np.tile(x[:-1], 3) if loop else x
        out, v = y.copy(), 0.0
        for i in range(1, len(y)):
            v += ((y[i] - out[i - 1]) * stiff - v * damp) / FPS
            out[i] = out[i - 1] + v / FPS
        if loop:
            out = np.concatenate([out[len(x) - 1:2 * (len(x) - 1)], out[len(x) - 1:len(x)]])
        return out - x

    def limb(tracks, up, low, end, goal, pole):
        """Deux os pliés jusqu'au but ; `end` : point fixe dans le repère du second os ; `pole` : côté du coude."""
        dst = m.world(tracks, tracks)
        n = len(goal)
        a, b = dst[up][:, :3], dst[low][:, :3]
        l1, l2 = np.linalg.norm(b - a, axis=1)[0], np.linalg.norm(end)
        line = goal - a
        far = np.clip(np.linalg.norm(line, axis=1), abs(l1 - l2) + 1, (l1 + l2) * 0.995)
        way = unit(line)
        pole = np.broadcast_to(np.asarray(pole, float), way.shape)
        pole = unit(pole - (pole * way).sum(1)[:, None] * way)
        cos = np.clip((l1 ** 2 + far ** 2 - l2 ** 2) / (2 * l1 * far), -1, 1)
        elbow = way * (l1 * cos)[:, None] + pole * (l1 * np.sqrt(1 - cos ** 2))[:, None]
        tracks = aim(m, tracks, up, low, elbow, 1.0)
        dst = m.world(tracks, tracks)
        now = unit(turn(dst[low][:, 3:], np.repeat(end[None], n, 0)))
        want = unit(way * far[:, None] - elbow)
        axis = np.cross(now, want)
        size = np.linalg.norm(axis, axis=1, keepdims=True)
        half = np.arctan2(size[:, 0], (now * want).sum(1))[:, None] / 2
        spin = np.concatenate([axis / np.maximum(size, 1e-6) * np.sin(half), np.cos(half)], 1)
        keys = tracks[low].copy()
        keys[:, 3:] = smooth_signs(mul(inv(dst[up][:, 3:]), mul(spin, dst[low][:, 3:])))
        return {**tracks, low: keys}

    def pose(n, drop=0, x=0, y=0, pitch=0, twist=0, roll=0, chest=0, head=0, look=0, tail=0, sway=0, left=None, right=None, feet=None, loop=False, shake=None):
        """pitch : tout le corps, positif vers l'avant ; chest : le buste seul, même sens ; tail : queue levée ; sway : queue de côté."""
        tracks = {b: np.repeat(v, n, 0) for b, v in rest.items()}
        t = np.arange(n) / FPS
        drop, x, y, pitch, twist, roll, chest, head, look, tail, sway = (chan(n, v) for v in (drop, x, y, pitch, twist, roll, chest, head, look, tail, sway))
        if shake is not None:
            size = chan(n, shake[0])
            roll = roll + size * np.sin(2 * np.pi * shake[1] * t)
            x = x + 0.7 * size * np.sin(2 * np.pi * shake[1] * t + 1)
        tracks["body"][:, :3] += turn(np.repeat(inv(frame), n, 0), np.stack([x, y, -drop], 1))
        for bone, share in (("body", 1.0),):
            tracks = k.bend(k.bend(k.bend(tracks, bone, SIDE, share * pitch), bone, ROLL, 0.5 * roll), bone, SPIN, 0.4 * twist)
        tracks = k.bend(k.bend(k.bend(tracks, "chest", SIDE, chest), "chest", ROLL, 0.5 * roll), "chest", SPIN, 0.6 * twist)
        tracks = k.bend(k.bend(tracks, "head", SIDE, head), "head", SPIN, look)
        whip, nod = sway + 1.3 * lag(twist, loop), tail + 0.5 * lag(pitch + chest, loop)
        for bone, share in (("tail_1", 0.5), ("tail_2", 0.9)):
            tracks = k.bend(k.bend(tracks, bone, SIDE, share * nod), bone, SPIN, share * whip)
        for s, sign, goals in (("L", 1, left), ("R", -1, right)):
            goal = np.repeat(HAND[s][None], n, 0) if goals is None else chan(n, goals, 3)
            high = np.clip((goal[:, 2] - 70) / 60, 0, 1)
            tracks = limb(tracks, "arm_" + s, "forearm_" + s, tip[s], goal, np.stack([sign * (0.9 + 0 * high), -0.8 + 0.5 * high, 0.35 - 0.6 * high], 1))
            ankle = np.repeat(foot[s][None, :3], n, 0) + (0 if feet is None else feet[s])
            dst = m.world(tracks, tracks)                                                            # jambe courte : la cuisse vise la cheville, la patte reste à plat
            tracks = aim(m, tracks, "thigh_" + s, "shin_" + s, ankle - dst["thigh_" + s][:, :3], 1.0)
            dst = m.world(tracks, tracks)
            up = dst["thigh_" + s]
            tracks["shin_" + s] = np.concatenate([turn(inv(up[:, 3:]), ankle - up[:, :3]), smooth_signs(mul(inv(up[:, 3:]), np.repeat(foot[s][None, 3:], n, 0)))], 1)
        return tracks

    frames = lambda s: int(round(s * FPS / 2)) * 2 + 1
    swap = lambda stops: [(t, (-p[0], p[1], p[2])) for t, p in stops]
    HOME = tuple(HAND["L"])

    # Attente : un fauve de pierre ; le souffle soulève le dos, le poids passe d'une patte à l'autre, une griffe gratte
    n = frames(3.6)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    t = np.arange(n) / FPS
    scratch = np.clip((t - 2.2) / 0.5, 0, 1)
    claw = np.stack([-50 + 0 * t, 70 + 12 * np.sin(2 * np.pi * scratch), 2 + 12 * np.sin(np.pi * np.clip(2 * scratch, 0, 1))], 1)
    k.keep("idle", "à la main : souffle lourd, une griffe gratte", pose(n, drop=2 + 2.2 * np.sin(2 * a), x=4 * np.sin(a), pitch=1.5 * np.sin(2 * a), chest=-4 + 3 * np.sin(2 * a - 0.5), roll=2.5 * np.sin(a),
           head=-4 * np.sin(2 * a - 1.0), look=11 * np.sin(a + 1.0), sway=15 * np.sin(a - 0.6), tail=4 * np.sin(2 * a), right=claw, loop=True), loop=True)
    begin = k.ready["idle"][1]

    def meet(tracks, head=0.0, tail=0.0):
        """Part de l'attente et y revient, en fondu court."""
        n = len(tracks["body"])
        for w, on in ((ramp(n, (0, 1), (head, 0)) if head else None, head), (ramp(n, ((n - 1) / FPS - tail, 0), ((n - 1) / FPS, 1)) if tail else None, tail)):
            if on:
                tracks = {b: between(v, np.repeat(begin[b][:1], n, 0), w) for b, v in tracks.items()}
        return tracks

    # Marche : trot croisé (main gauche avec pied droit), les épaules roulent, la queue fouette à contretemps
    span, stance = 0.7, 0.56
    n = frames(span)
    p = np.arange(n) / (n - 1)
    far = SPEED_MS * 100 * span * stance

    def stride(q, lift, reach):
        q = q % 1.0
        back = np.clip((q - stance) / (1 - stance), 0, 1)
        ease = back * back * (3 - 2 * back)
        return np.stack([0 * q, reach * np.where(q < stance, far / 2 - far * q / stance, -far / 2 + far * ease), lift * np.sin(np.pi * back) ** 0.9], 1)

    q = 2 * np.pi * p
    thud = sum(np.exp(-np.mod(p - s, 1.0) * span / 0.09) * (1 - np.exp(-np.mod(p - s, 1.0) * span / 0.02)) for s in (0.04, 0.54))
    k.keep("move", "à la main : trot croisé de 0,7 s, à la vitesse du jeu", pose(n, drop=5 + 5 * thud - 2 * np.cos(2 * q - 1.2), x=4 * np.sin(q + 0.4), pitch=3 + 3 * np.cos(2 * q - 0.6), chest=-3 + 4 * thud, twist=10 * np.cos(q + 0.2), roll=-6 * np.sin(q + 0.4),
           head=-5 - 5 * thud, sway=-12 * np.cos(q - 0.5), tail=6 + 5 * np.sin(2 * q), left=HAND["L"] + stride(p, 24, 0.62), right=HAND["R"] + stride(p + 0.5, 24, 0.62), feet={"L": stride(p + 0.5, 12, 0.3), "R": stride(p, 12, 0.3)}, loop=True), loop=True)

    # Plongée : cabré d'un coup, griffes au ciel (on la voit malgré la descente), puis tête la première, les deux pattes creusent tour à tour
    n = frames(0.8)
    HI, DIG = (62, 46, 158), (40, 124, -8)
    dig_l = [(0, HOME), (0.07, (54, 74, 14)), (0.22, HI), (0.36, (64, 42, 162)), (0.48, DIG), (0.59, (74, 112, 44)), (0.69, DIG), (0.8, (70, 116, 30))]
    dig_r = [(0, (-50, 70, 2)), (0.07, (-54, 74, 14)), (0.22, (-62, 46, 158)), (0.36, (-64, 42, 162)), (0.48, (-40, 124, -8)), (0.54, (-42, 120, -6)), (0.65, (-74, 112, 46)), (0.75, (-40, 124, -8)), (0.8, (-44, 118, -6))]
    k.keep("attack_windup", "à la main : cabré griffes au ciel, puis il creuse tête la première", meet(pose(n, drop=[(0, 2), (0.07, 9), (0.22, -12), (0.38, -14), (0.47, 12), (0.8, 16)], y=[(0.05, 0), (0.22, -12), (0.38, -14), (0.48, 14), (0.8, 24)], pitch=[(0, 0), (0.07, 6), (0.22, -30), (0.38, -34), (0.48, 18), (0.8, 34)],
           chest=[(0, -4), (0.07, 7), (0.22, -20), (0.38, -23), (0.48, 20), (0.8, 24)], head=[(0, 0), (0.22, -10), (0.38, -16), (0.48, 18), (0.8, 24)], twist=[(0.45, 0), (0.55, 13), (0.65, -13), (0.76, 10)], tail=[(0, 0), (0.22, 18), (0.42, 22), (0.55, -30), (0.8, -40)], left=dig_l, right=dig_r,
           shake=([(0.2, 0), (0.26, 2.2), (0.36, 2.2), (0.42, 0), (0.48, 2), (0.8, 2)], 17)), head=0.05))

    # Sous terre, puis l'éruption si le geste est encore à l'écran : il jaillit, retombe sur ses griffes, s'ébroue
    n = frames(0.9)
    out_l = [(0, (52, 60, 120)), (0.12, HI), (0.2, (62, 62, 140)), (0.32, (58, 84, 2)), (0.9, HOME)]
    k.keep("attack", "à la main : jaillit, retombe sur ses griffes, s'ébroue", meet(pose(n, drop=[(0, -6), (0.12, -14), (0.3, 16), (0.42, 9), (0.6, 2)], pitch=[(0, -26), (0.12, -32), (0.31, 9), (0.45, 2), (0.7, 0)], chest=[(0, -18), (0.12, -22), (0.31, 13), (0.48, -6), (0.7, -4)], head=[(0, -14), (0.3, 14), (0.45, -10), (0.7, 0)],
           tail=[(0, 20), (0.3, -24), (0.45, 12), (0.7, 0)], left=out_l, right=swap(out_l), shake=([(0.3, 0), (0.4, 5), (0.62, 3.5), (0.8, 0)], 9)), tail=0.18), impact=0.3)

    n = frames(0.37)
    k.keep("hit", "à la main : l'avant-train se soulève sous le coup", meet(pose(n, drop=[(0, 2), (0.06, 8), (0.2, 3)], y=[(0, 0), (0.06, -11), (0.34, 0)], pitch=[(0, 0), (0.05, -9), (0.19, 4), (0.36, 0)], chest=[(0, -4), (0.05, -16), (0.19, 6), (0.36, -4)], head=[(0, 0), (0.05, 16), (0.2, -8), (0.36, 0)], twist=[(0, 0), (0.05, 14), (0.2, -5), (0.36, 0)],
           left=[(0, HOME), (0.07, (58, 66, 28)), (0.2, HOME)], shake=([(0, 2.5), (0.3, 0)], 18)), head=0.02, tail=0.1))

    # Mort : il se cabre, une patte cède, il s'effondre sur le flanc avant, un dernier souffle
    n = frames(1.9)
    end_l = [(0, HOME), (0.16, (60, 60, 112)), (0.42, (66, 78, 40)), (0.62, (84, 78, 3)), (1.9, (88, 76, 3))]
    end_r = [(0, (-50, 70, 2)), (0.16, (-58, 62, 92)), (0.36, (-48, 74, 4)), (0.5, (-56, 62, 3)), (0.75, (-86, 52, 3)), (1.9, (-88, 50, 3))]
    fall = meet(pose(n, drop=[(0, 2), (0.15, -8), (0.45, 12), (0.68, 30), (0.78, 27), (0.95, 30)], x=[(0.3, 0), (0.7, -7)], y=[(0, 0), (0.16, -12), (0.66, 6)], pitch=[(0, 0), (0.16, -24), (0.44, -4), (0.68, 7), (0.95, 5)], chest=[(0, -4), (0.16, -20), (0.46, 4), (0.68, 15), (0.8, 10), (0.95, 14), (1.2, 10), (1.6, 15)],
           roll=[(0.2, 0), (0.5, -9), (0.7, -15)], twist=[(0, 0), (0.16, 9), (0.6, -11)], head=[(0, 0), (0.16, -20), (0.68, 14), (0.95, 20)], look=[(0.4, 0), (0.8, 16)], tail=[(0, 0), (0.2, 22), (0.7, -14), (0.95, -6)], sway=[(0.5, 0), (0.9, 20)], left=end_l, right=end_r,
           feet={"L": np.stack([ramp(n, (0.35, 0), (0.7, 12)), ramp(n, (0.35, 0), (0.7, -6)), 0 * np.arange(n)], 1), "R": np.stack([ramp(n, (0.35, 0), (0.7, -14)), ramp(n, (0.35, 0), (0.7, -10)), 0 * np.arange(n)], 1)}, shake=([(0, 2), (0.4, 1), (0.64, 0.5), (0.7, 3), (0.95, 0)], 15)), head=0.04)
    sunk = np.maximum(-k.above(fall), 0)
    fall["body"][:, :3] += turn(np.repeat(inv(frame), n, 0), np.convolve(np.pad(sunk, 5, mode="edge"), np.ones(11) / 11, "valid")[:, None] * [0, 0, 1.0])
    k.keep("death", "à la main : cabré, une patte cède, il s'effondre", fall)
    k.finish("du Fissureur, animés à la main", "tools/heros/gestes_fissureur.py", out_json, notes)


if __name__ == "__main__":
    bake(*sys.argv[1:4])
