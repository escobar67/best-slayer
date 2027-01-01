"""Gestes du Tireur et du Pétard, animés à la main : deux machines rondes, sans genou ni coude, tout en masse, ressort et élan.

  BS_HEROS_GLB=<enm_*_tripo_rig.glb> python gestes_petits.py <BS_Packs/Saved/reciblage/<id>> <clips.json> <chiffres.json>
Les temps viennent du jeu (enemies.json) : Tireur 0,6 s d'annonce, tir à l'image 0 de `attack` ; Pétard 1,0 s de mèche, explosion à l'image 0 de `attack`.
En jeu, les pattes sont en plus tenues au sol par animation.json > body_motion > paws. Repère : composant d'Unreal, cm, face à +Y, gauche +X.
"""
import os
import sys

import numpy as np

from controler_packs import FPS, between, inv, mul, ramp, smooth_signs, turn
from monstres import Forge

SIDE, SPIN, ROLL = (-1, 0, 0), (0, 0, 1), (0, 1, 0)


def chan(n, v):
    return v if isinstance(v, np.ndarray) else np.full(n, float(v)) if np.isscalar(v) else ramp(n, *v)


def frames(seconds):
    return int(round(seconds * FPS / 2)) * 2 + 1


def spring(x, stiff, damp, loop=False):
    """Retard d'une pièce accrochée (mèche, canon, soupape) : l'écart avec ce qui la porte."""
    y = np.tile(x[:-1], 4) if loop else x
    out, v = y.copy(), 0.0
    for i in range(1, len(y)):
        v += ((y[i] - out[i - 1]) * stiff - v * damp) / FPS
        out[i] = out[i - 1] + v / FPS
    if loop:
        m = len(x) - 1
        out = np.concatenate([out[2 * m:3 * m], out[2 * m:2 * m + 1]])
    return out - x


class Toy(Forge):
    """Un corps rond et des membres d'un seul os. Les pattes gardent leur bout au sol quand le corps bouge."""
    def __init__(self, folder):
        super().__init__(folder)
        m = self.m
        self.rest = {b: v[:1] for b, v in m.model_clip("idle")[1].items()}
        self.here = m.world(self.rest, self.rest)
        self.frame = self.here["root"][:1, 3:]
        self.legs = sorted(m.under)
        self.tip = {}
        for b in self.legs:
            p = m.under[b]
            self.tip[b] = (self.here[b][0, :3] + turn(np.repeat(self.here[b][:1, 3:], len(p), 0), p)).mean(0)

    def pose(self, n, drop=0, x=0, y=0, pitch=0, twist=0, roll=0, turns=(), shift=(), feet=None, planted=1.0, shake=None):
        """turns : (os, axe, degrés) ; shift : (os, (x, y, z)) dans le repère du corps ; feet : {patte: images x 3} ; planted : part de tenue au sol."""
        m, tracks = self.m, {b: np.repeat(v, n, 0) for b, v in self.rest.items()}
        t = np.arange(n) / FPS
        drop, x, y, pitch, twist, roll, planted = (chan(n, v) for v in (drop, x, y, pitch, twist, roll, planted))
        if shake is not None:
            size = chan(n, shake[0])
            roll = roll + size * np.sin(2 * np.pi * shake[1] * t)
            pitch = pitch + 0.6 * size * np.sin(2 * np.pi * shake[1] * 1.3 * t + 1)
        tracks["body"][:, :3] += turn(np.repeat(inv(self.frame), n, 0), np.stack([x, y, -drop], 1))
        for axis, deg in ((SIDE, pitch), (ROLL, roll), (SPIN, twist)):
            tracks = self.bend(tracks, "body", axis, deg)
        base = self.here["body"][:1, 3:]
        for bone, move in shift:
            way = turn(np.repeat(inv(base), n, 0), np.stack([chan(n, v) for v in move], 1))
            tracks[bone][:, :3] += way
        for bone, axis, deg in turns:
            tracks = self.bend(tracks, bone, axis, chan(n, deg))
        dst = m.world(tracks, tracks)
        body, body0 = dst["body"], self.here["body"][:1]
        for bone in self.legs:
            if m.parent[bone] != "body":                                                              # pattes accrochées à la racine (Pétard) : le corps les emporte quand elles ne sont pas au sol
                spin = mul(body[:, 3:], np.repeat(inv(body0[:, 3:]), n, 0))
                world = np.concatenate([body[:, :3] + turn(spin, dst[bone][:, :3] - body0[:, :3]), mul(spin, dst[bone][:, 3:])], 1)
                over = dst[m.parent[bone]]
                tracks[bone] = np.concatenate([turn(inv(over[:, 3:]), world[:, :3] - over[:, :3]), smooth_signs(mul(inv(over[:, 3:]), world[:, 3:]))], 1)
                dst[bone] = world
            joint = dst[bone][:, :3]
            sole = self.tip[bone] + (0 if feet is None else feet.get(bone, 0))
            old = self.here[bone][0, :3] - self.tip[bone]
            new = joint - sole
            a, b = old / np.linalg.norm(old), new / np.linalg.norm(new, axis=1, keepdims=True)
            axis = np.cross(np.repeat(a[None], n, 0), b)
            size = np.linalg.norm(axis, axis=1, keepdims=True)
            half = np.arctan2(size[:, 0], (a * b).sum(1))[:, None] / 2
            spin = mul(np.concatenate([axis / np.maximum(size, 1e-6) * np.sin(half), np.cos(half)], 1), np.repeat(self.here[bone][:1, 3:], n, 0))
            place = sole + b * np.linalg.norm(old)                                                    # la hanche coulisse sous la coque, le bout ne bouge pas
            over = dst[m.parent[bone]]
            held = np.concatenate([turn(inv(over[:, 3:]), place - over[:, :3]), smooth_signs(mul(inv(over[:, 3:]), spin))], 1)
            tracks[bone] = between(tracks[bone], held, planted)
        return tracks

    def settle(self, tracks, since):
        """Pose la carcasse sur le sol à partir de `since` ; jamais dessous."""
        n = len(tracks["body"])
        low = self.above(tracks)
        up = np.where(low < 0, -low, -low * ramp(n, (since - 0.12, 0), (since, 1)))
        tracks["body"][:, :3] += turn(np.repeat(inv(self.frame), n, 0), up[:, None] * [0, 0, 1.0])
        return tracks

    def meet(self, tracks, head=0.0, tail=0.0):
        """Part de l'attente et y revient, en fondu court."""
        n, begin = len(tracks["body"]), self.ready["idle"][1]
        for w, on in ((ramp(n, (0, 1), (head, 0)) if head else None, head), (ramp(n, ((n - 1) / FPS - tail, 0), ((n - 1) / FPS, 1)) if tail else None, tail)):
            if on:
                tracks = {b: between(v, np.repeat(begin[b][:1], n, 0), w) for b, v in tracks.items()}
        return tracks


def stride(q, stance, reach, lift):
    q = q % 1.0
    back = np.clip((q - stance) / (1 - stance), 0, 1)
    ease = back * back * (3 - 2 * back)
    return np.stack([0 * q, np.where(q < stance, reach / 2 - reach * q / stance, -reach / 2 + reach * ease), lift * np.sin(np.pi * back) ** 0.9], 1)


def tireur(k):
    """Une cuve sur six pattes : elle avale son canon, se cabre, vise, puis recule de tout son poids au départ du coup."""
    n = frames(2.6)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    puff = sum(np.exp(-((np.arange(n) / FPS - s) / 0.10) ** 2) for s in (0.9, 1.15))
    k.keep("idle", "à la main : la cuve respire, le canon cherche", k.pose(n, drop=2 * np.sin(2 * a) + 3 * puff, x=2.5 * np.sin(a), pitch=1.5 * np.sin(2 * a + 0.8) - 2 * puff, roll=2.2 * np.sin(a), twist=5 * np.sin(a + 0.9),
           turns=(("lip", SPIN, 10 * np.sin(a + 0.4)), ("lip", SIDE, 4 * np.sin(2 * a)), ("valve", SPIN, 40 * np.sin(a)), ("valve", SIDE, 6 * np.sin(2 * a - 1))), shift=(("lip", (0, 1.5 * np.sin(2 * a) - 4 * puff, 0)),)), loop=True)

    span, stance = 0.46, 0.55
    n = frames(span)
    p = np.arange(n) / (n - 1)
    q = 2 * np.pi * p
    trio = {"leg_FL": 0, "leg_MR": 0, "leg_BL": 0, "leg_FR": 0.5, "leg_ML": 0.5, "leg_BR": 0.5}
    thud = sum(np.exp(-np.mod(p - s, 1.0) * span / 0.06) * (1 - np.exp(-np.mod(p - s, 1.0) * span / 0.018)) for s in (0.0, 0.5))
    k.keep("move", "à la main : trois pattes puis trois, la cuve ballotte", k.pose(n, drop=1 + 8 * thud, x=3 * np.sin(q + 0.5), pitch=5 + 3 * thud, roll=-4.5 * np.sin(q + 0.5), twist=4 * np.cos(q),
           turns=(("lip", SIDE, -4 - 9 * thud), ("lip", SPIN, -5 * np.cos(q - 0.6)), ("valve", SIDE, -12 * thud), ("valve", ROLL, 8 * np.sin(q - 0.5))), feet={b: stride(p + s, stance, 48, 17) for b, s in trio.items()}), loop=True)

    # Annonce : le canon rentre, la cuve se cabre sur ses pattes arrière et tremble, puis elle retombe en joue, bouche rentrée
    n = frames(0.6)
    lift = lambda top: np.stack([0 * np.arange(n), ramp(n, (0.05, 0), (0.2, -4), (0.44, -4), (0.56, 0)), ramp(n, (0.05, 0), (0.20, top), (0.44, top), (0.55, 0))], 1)
    k.keep("attack_windup", "à la main : canon avalé, cuve cabrée, puis en joue", k.meet(k.pose(n, drop=[(0, 0), (0.07, 9), (0.22, -14), (0.43, -16), (0.55, 9), (0.6, 7)], y=[(0, 0), (0.22, -20), (0.44, -24), (0.6, -14)], pitch=[(0, 0), (0.07, 7), (0.22, -27), (0.44, -31), (0.56, 5), (0.6, 2)],
           turns=(("lip", SIDE, [(0, 0), (0.22, -8), (0.44, -10), (0.57, 3)]), ("valve", SPIN, [(0.05, 0), (0.6, 420)]), ("valve", SIDE, [(0, 0), (0.1, -10), (0.3, 8)])), shift=(("lip", (0, [(0.03, 0), (0.2, -21), (0.6, -25)], 0)),),
           feet={"leg_FL": lift(30), "leg_FR": lift(26)}, shake=([(0.16, 0), (0.26, 1.6), (0.42, 2.2), (0.48, 0), (0.6, 0.6)], 21)), head=0.04))

    n = frames(0.56)
    skid = np.stack([0 * np.arange(n), ramp(n, (0, 0), (0.07, -13), (0.22, -13), (0.42, 0)), 0 * np.arange(n)], 1)
    hop = np.stack([0 * np.arange(n), ramp(n, (0, 0), (0.07, -14), (0.2, -10), (0.34, 0)), ramp(n, (0, 0), (0.06, 24), (0.19, 0))], 1)
    kick = [(0, 2), (0.05, -30), (0.12, -24), (0.24, 6), (0.36, -2), (0.5, 0)]
    k.keep("attack", "à la main : la bouche jaillit, la cuve recule sur ses pattes", k.meet(k.pose(n, drop=[(0, 7), (0.06, -7), (0.22, 11), (0.38, -1), (0.5, 0)], y=[(0, -14), (0.06, -36), (0.16, -32), (0.45, 0)], pitch=kick,
           turns=(("lip", SIDE, [(0, 3), (0.06, -12), (0.24, 9), (0.4, 0)]), ("valve", SIDE, [(0, 0), (0.06, 26), (0.2, -16), (0.4, 0)]), ("valve", SPIN, [(0, 60), (0.3, 0)])), shift=(("lip", (0, [(0, -25), (0.034, 13), (0.12, -12), (0.3, 3), (0.45, 0)], 0)),),
           feet={"leg_FL": hop, "leg_FR": hop, "leg_ML": skid, "leg_MR": skid, "leg_BL": skid, "leg_BR": skid}, shake=([(0, 2.5), (0.3, 0)], 19)), tail=0.14), impact=0.0)

    n = frames(0.33)
    k.keep("hit", "à la main : la cuve sonne et tangue", k.meet(k.pose(n, drop=[(0, 0), (0.05, 8), (0.2, 0)], y=[(0, 0), (0.05, -13), (0.3, 0)], pitch=[(0, 0), (0.05, -13), (0.17, 5), (0.3, 0)], roll=[(0, 0), (0.05, 9), (0.18, -4), (0.3, 0)],
           turns=(("lip", SPIN, [(0, 0), (0.06, 22), (0.2, -8), (0.32, 0)]), ("valve", SIDE, [(0, 0), (0.06, 24), (0.2, -10), (0.32, 0)])), shake=([(0, 2.5), (0.3, 0)], 20)), head=0.02, tail=0.08))

    # Mort : le coup la soulève, les pattes cèdent une à une et se couchent à plat, le ventre tape le sol, rebondit, roule ; le canon tombe le nez par terre
    n = frames(1.7)
    HIT = 0.56
    give = {}
    for b, at, out in (("leg_FL", 0.10, 62), ("leg_MR", 0.18, 66), ("leg_FR", 0.27, 62), ("leg_BL", 0.34, 58), ("leg_ML", 0.40, 66), ("leg_BR", 0.46, 58)):
        side = 1 if b.endswith("L") else -1
        w = ramp(n, (at, 0), (at + 0.16, 0.8), (HIT + 0.03, 0.9), (HIT + 0.12, 1.1), (HIT + 0.24, 1))
        give[b] = np.stack([side * out * w, 22 * w * (1 if "F" in b[4:5] else -1 if "B" in b[4:5] else 0.2), ramp(n, (at, 0), (at + 0.1, 12), (at + 0.24, 2), (HIT, 24), (HIT + 0.2, 34))], 1)
    fall = k.pose(n, drop=[(0, 0), (0.09, -9), (0.22, 4), (0.36, 8), (HIT, 60), (HIT + 0.1, 50), (HIT + 0.2, 60)], x=[(0.2, 0), (0.9, 9)], y=[(0, 0), (0.1, -12), (0.5, 0), (0.8, 5)], pitch=[(0, 0), (0.1, -19), (0.28, 8), (0.42, 4), (HIT, 12), (HIT + 0.12, 6), (HIT + 0.26, 12)],
                  roll=[(0.05, 0), (0.2, 11), (0.36, -13), (HIT, 6), (HIT + 0.2, 27), (HIT + 0.38, 19), (HIT + 0.55, 23)], twist=[(0, 0), (0.6, 10), (0.9, 16)],
                  turns=(("lip", SIDE, [(0, 0), (0.1, -16), (0.35, 6), (HIT, -4), (HIT + 0.09, 44), (HIT + 0.2, 30), (HIT + 0.34, 42), (HIT + 0.5, 39)]), ("lip", SPIN, [(0.2, 0), (0.7, -14)]), ("valve", SIDE, [(0, 0), (0.12, 20), (HIT - 0.06, -24), (HIT + 0.1, 30), (HIT + 0.3, 12)]), ("valve", SPIN, [(0, 0), (1.1, 200)])),
                  shift=(("lip", (0, [(HIT, 0), (HIT + 0.1, -7), (HIT + 0.3, -5)], [(HIT, 0), (HIT + 0.1, -8), (HIT + 0.3, -7)])),), feet=give, shake=([(0, 2.5), (0.4, 1.5), (HIT, 4), (HIT + 0.3, 0)], 17))
    k.keep("death", "à la main : les pattes cèdent, le ventre tape le sol, le canon tombe", k.settle(k.meet(fall, head=0.04), HIT))


def petard(k):
    """Une bombe à pattes : culbuto affolé ; quand la mèche brûle, elle se fige, puis bat de plus en plus vite."""
    wick = lambda pitch, roll, loop=False: (("fuse", SIDE, 1.5 * spring(pitch, 240, 9, loop)), ("fuse", ROLL, 1.5 * spring(roll, 240, 9, loop)))
    arms = lambda n, up, sweep=0.0, odd=0.0: (("arm_L", ROLL, chan(n, up) + chan(n, odd)), ("arm_R", ROLL, -chan(n, up) + chan(n, odd)), ("arm_L", SPIN, chan(n, sweep)), ("arm_R", SPIN, -chan(n, sweep)))
    lift = -1.0                                                                                        # sens du bras levé autour de ROLL
    n = frames(1.5)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    pitch, roll = 3 * np.sin(2 * a), 7 * np.sin(a)
    k.keep("idle", "à la main : culbuto, il se dandine", k.pose(n, drop=1.5 + 1.5 * np.cos(2 * a), x=2.5 * np.sin(a), pitch=pitch, roll=roll, twist=9 * np.sin(a + 0.7), turns=arms(n, lift * (-14 + 10 * np.sin(2 * a)), 10 * np.sin(a), 6 * np.sin(a)) + wick(pitch, roll, True)), loop=True)

    span, stance = 0.36, 0.5
    n = frames(span)
    p = np.arange(n) / (n - 1)
    q = 2 * np.pi * p
    bounce = np.abs(np.sin(q + 0.3))
    pitch, roll = 13 + 4 * np.cos(2 * q), -13 * np.sin(q + 0.3)
    k.keep("move", "à la main : course affolée, bras en l'air", k.pose(n, drop=4 - 9 * bounce, x=-3 * np.sin(q + 0.3), pitch=pitch, roll=roll, twist=14 * np.cos(q), turns=arms(n, lift * (48 + 8 * np.cos(2 * q)), 14 * np.cos(q), 15 * np.sin(q)) + wick(pitch, roll, True),
           feet={"leg_L": stride(p, stance, 44, 15), "leg_R": stride(p + 0.5, stance, 44, 15)}), loop=True)

    # Mèche (1 s) : il pile net, puis se tasse et se redresse, de plus en plus vite et fort ; il finit étiré, bras au ciel, l'explosion part là
    n = frames(1.0)
    beats, drop, up, wide = (0.14, 0.40, 0.60, 0.74, 0.85), [(0, 1), (0.08, 9)], [(0, -14), (0.08, 30)], [(0, 0)]
    for i, s in enumerate(beats):
        size = 0.55 + 0.45 * i / (len(beats) - 1)
        gap = (beats[i + 1] if i + 1 < len(beats) else 1.0) - s
        drop += [(s + 0.42 * gap, -7 * size), (s + 0.96 * gap, 15 * size)] if i + 1 < len(beats) else [(1.0, -6)]
        up += [(s + 0.42 * gap, 62 * size * min(1, gap / 0.2)), (s + 0.96 * gap, -28 * size * min(1, gap / 0.2))] if i + 1 < len(beats) else [(1.0, 78)]
    pitch = ramp(n, (0, 6), (0.08, -17), (0.24, 4), (0.5, 0), (0.9, 0), (1.0, -6))
    heat = ramp(n, (0.1, 0), (0.5, 2.0), (0.95, 5.5), (1.0, 3))
    roll = heat * np.sin(2 * np.pi * 15 * np.arange(n) / FPS)
    k.keep("attack_windup", "à la main : il pile, puis bat de plus en plus vite", k.meet(k.pose(n, drop=drop, pitch=pitch, roll=roll, y=[(0, 0), (0.08, -5), (0.3, 0)], turns=arms(n, lift * ramp(n, *up), 0) + wick(pitch, roll)), head=0.04))

    n = frames(0.3)
    k.keep("attack", "à la main : il saute en l'air", k.pose(n, drop=[(0, -6), (0.10, -34), (0.3, -42)], pitch=[(0, -6), (0.3, -16)], twist=[(0, 0), (0.3, 50)], planted=[(0, 1), (0.08, 0)], turns=arms(n, lift * ramp(n, (0, 78), (0.1, 92))), shake=(5, 17)), impact=0.0)

    n = frames(0.3)
    pitch, roll = ramp(n, (0, 0), (0.05, -26), (0.16, 11), (0.24, -4), (0.3, 0)), ramp(n, (0, 0), (0.05, 15), (0.17, -9), (0.29, 0))
    k.keep("hit", "à la main : culbuto renvoyé", k.meet(k.pose(n, drop=[(0, 1), (0.05, 6), (0.2, 1)], y=[(0, 0), (0.05, -9), (0.26, 0)], pitch=pitch, roll=roll, turns=arms(n, lift * ramp(n, (0, -14), (0.07, 42), (0.2, -20), (0.3, -14))) + wick(pitch, roll)), head=0.02, tail=0.07))

    # Mort : il décolle sous le coup, retombe sur le dos, roule, les pattes battent l'air puis retombent
    n = frames(1.3)
    t = np.arange(n) / FPS
    pitch = ramp(n, (0, 0), (0.30, -74), (0.42, -96), (0.62, -80), (0.84, -90), (1.0, -87))
    roll = ramp(n, (0.25, 0), (0.6, 22), (0.9, 10), (1.1, 14))
    thrash = 26 * np.sin(2 * np.pi * 5.5 * t) * ramp(n, (0.3, 0), (0.42, 1), (0.9, 0))
    fall = k.pose(n, drop=[(0, 0), (0.12, -22), (0.30, 4), (0.42, 10)], y=[(0, 0), (0.3, -24), (0.8, -32)], pitch=pitch, roll=roll, twist=[(0.3, 0), (0.9, 24)], planted=[(0, 1), (0.05, 0)],
                  turns=arms(n, lift * ramp(n, (0, -14), (0.1, 60), (0.34, 40), (0.5, -10), (0.8, -32))) + (("leg_L", SIDE, chan(n, [(0, 0), (0.3, -62), (0.9, -88)]) + thrash), ("leg_R", SIDE, chan(n, [(0, 0), (0.3, -62), (0.9, -82)]) - thrash)) + wick(pitch, roll))
    k.keep("death", "à la main : projeté sur le dos, les pattes battent puis lâchent", k.settle(k.meet(fall, head=0.03), 0.34))


if __name__ == "__main__":
    folder, out_json, notes = sys.argv[1:4]
    who = os.path.basename(os.path.normpath(folder))
    forge = Toy(folder)
    {"tireur": tireur, "petard": petard}[who](forge)
    forge.finish({"tireur": "du Tireur", "petard": "du Pétard"}[who] + ", animés à la main", "tools/heros/gestes_petits.py", out_json, notes)
