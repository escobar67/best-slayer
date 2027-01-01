"""Gestes du Grand Recycleur, animés à la main : une presse sur pattes, tout en élan, chute et rebond.

  BS_HEROS_GLB=<bos_grand_recycleur_tripo.glb> python gestes_grand_recycleur.py <BS_Packs/Saved/reciblage/grand_recycleur> <clips.json> <chiffres.json>
Sevarog (essayé) frappe de profil et tourne le dos : sur cette machine, la gueule et le cœur disparaissent. On garde son rythme (longue levée, chute
brève, arme qui reste plantée) et la machine reste face au joueur. Presse, grue, aimant et scies reprennent leurs courses d'origine.
Les temps viennent du jeu (bosses.json > grand_recycleur) : le coup part à l'image 0 de `attack_*` ; pinces à 0, 0,45 et 1,05 s ; ondes à 0, 0,6 et 1,5 s.
Repère : composant d'Unreal, cm, face à +Y, gauche +X.
"""
import sys

import numpy as np

from controler_packs import FPS, aim, between, inv, mul, ramp, sample, smooth_signs, turn, unit
from monstres import Forge

SIDE, SPIN, ROLL = (-1, 0, 0), (0, 0, 1), (0, 1, 0)
GEAR = ("crane", "press", "saw_L", "saw_R", "magnet")
SPEED_MS, SCALE = 1.6, 2.1


def bake(folder, out_json, notes):
    k = Forge(folder)
    m = k.m
    model = lambda name: m.model_clip(name)
    rest = {b: v[:1] for b, v in model("idle")[1].items()}
    wide_open = {b: v[-1:] for b, v in model("windup_claws")[1].items()}
    frame = m.world(rest, rest)[m.parent["hips"]][:1, 3:] if m.parent["hips"] in rest else np.array([[0, 0, 0, 1.0]])      # l'os racine est tourné
    floor = {s: m.world(rest, rest)["foot_" + s][0].copy() for s in "LR"}

    def chan(n, stops, size=None):
        """Suite de (temps, valeur) adoucie ; un nombre seul reste constant."""
        if size is None:
            return np.full(n, float(stops)) if np.isscalar(stops) else np.asarray(stops, float) if isinstance(stops, np.ndarray) else ramp(n, *stops)
        if isinstance(stops, np.ndarray):
            return stops
        return np.stack([ramp(n, *[(t, p[i]) for t, p in stops]) for i in range(size)], 1)

    def limb(tracks, bones, goal, pole, w=1.0):
        """Deux os pliés jusqu'au but ; `pole` : côté du coude ou du genou."""
        up, low, end = bones
        dst = m.world(tracks, tracks)
        a, b, c = (dst[x][:, :3] for x in bones)
        l1, l2 = np.linalg.norm(b - a, axis=1)[0], np.linalg.norm(c - b, axis=1)[0]
        line = goal - a
        far = np.clip(np.linalg.norm(line, axis=1), abs(l1 - l2) + 1, (l1 + l2) * 0.998)
        way = unit(line)
        pole = np.broadcast_to(np.asarray(pole, float), way.shape)
        pole = unit(pole - (pole * way).sum(1)[:, None] * way)
        cos = np.clip((l1 ** 2 + far ** 2 - l2 ** 2) / (2 * l1 * far), -1, 1)
        knee = way * (l1 * cos)[:, None] + pole * (l1 * np.sqrt(1 - cos ** 2))[:, None]
        tracks = aim(m, tracks, up, low, knee, w)
        return aim(m, tracks, low, end, way * far[:, None] - knee, w)

    def lag(x, loop):
        """Retard d'une masse accrochée : la grue et les pinces suivent le buste un peu après."""
        y = np.tile(x[:-1], 3) if loop else x
        out, v = y.copy(), 0.0
        for i in range(1, len(y)):
            v += ((y[i] - out[i - 1]) * 190 - v * 15) / FPS
            out[i] = out[i - 1] + v / FPS
        if loop:
            out = np.concatenate([out[len(x) - 1:2 * (len(x) - 1)], out[len(x) - 1:len(x)]])
        return out - x

    def pose(n, drop=8, x=0, y=0, lean=0, twist=0, roll=0, left=None, right=None, jaw_l=0, jaw_r=0, crane=0, look=0, gear=None, feet=None, loop=False, shake=None):
        tracks = {b: np.repeat(v, n, 0) for b, v in rest.items()}
        t = np.arange(n) / FPS
        for name, stops in (gear or []):
            length, src = model(name)
            moving = sample((length, src), np.interp(t, [s[0] for s in stops], [s[1] for s in stops]))
            inside = (t >= stops[0][0]) & (t <= stops[-1][0])
            for b in GEAR:
                tracks[b] = np.where(inside[:, None], moving[b], tracks[b])
        drop, x, y, lean, twist, roll, crane, look = (chan(n, v) for v in (drop, x, y, lean, twist, roll, crane, look))
        if shake is not None:
            size, hz = chan(n, shake[0]), shake[1]
            roll = roll + size * np.sin(2 * np.pi * hz * t)
            x = x + 1.2 * size * np.sin(2 * np.pi * hz * t + 1)
        tracks["hips"][:, :3] += turn(np.repeat(inv(frame), n, 0), np.stack([x, y, -drop], 1))
        tracks = k.bend(k.bend(k.bend(tracks, "hips", SIDE, 0.25 * lean), "hips", ROLL, 0.4 * roll), "hips", SPIN, 0.25 * twist)
        tracks = k.bend(k.bend(k.bend(tracks, "chest", SIDE, 0.75 * lean), "chest", ROLL, 0.6 * roll), "chest", SPIN, 0.75 * twist)
        tracks = k.bend(k.bend(tracks, "crane", SIDE, crane + 0.9 * lag(lean, loop)), "crane", SPIN, look + 0.8 * lag(twist, loop))
        for s, sign, goals, jaw in (("L", 1, left, jaw_l), ("R", -1, right, jaw_r)):
            base = np.array([129.0 * sign, 33, 126])
            goal = np.repeat(base[None], n, 0) if goals is None else chan(n, goals, 3)
            dst = m.world(tracks, tracks)
            joint = dst["arm_" + s][:, :3]
            stretch = np.clip(np.linalg.norm(goal - joint, axis=1) / 103.0, 0, 1.6)
            swing = np.clip(stretch - 0.75, 0, 0.7)                                       # l'épaule s'ouvre quand le but est loin
            tracks = aim(m, tracks, "shoulder_" + s, "arm_" + s, goal - dst["shoulder_" + s][:, :3], swing)
            high = np.clip((goal[:, 2] - 190) / 80, 0, 1)
            pole = np.stack([sign * (1.0 + 0 * high), -0.55 + 0 * high, 0.55 - 0.9 * high], 1)
            tracks = limb(tracks, ("arm_" + s, "fore_" + s, "claw_low_" + s), goal, pole)
            jaw = chan(n, jaw)
            for c in ("claw_low_" + s, "claw_up_" + s):
                tracks[c] = between(np.repeat(rest[c], n, 0), np.repeat(wide_open[c], n, 0), jaw)
            ankle = np.repeat(floor[s][None, :3], n, 0) + (0 if feet is None else feet[s])
            tracks = limb(tracks, ("thigh_" + s, "shin_" + s, "foot_" + s), ankle, (0.25 * sign, 1, 0))
            up = m.world(tracks, tracks)["shin_" + s][:, 3:]
            tracks["foot_" + s][:, 3:] = smooth_signs(mul(inv(up), np.repeat(floor[s][None, 3:], n, 0)))
        return tracks

    frames = lambda s: int(round(s * FPS / 2)) * 2 + 1
    both = lambda *stops: (list(stops), [(t, (-p[0], p[1], p[2])) for t, p in stops])
    HOME = (126, 42, 128)

    # Attente : la machine tourne au ralenti ; les pinces claquent l'une après l'autre, la grue cherche
    n = frames(4.0)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    bob = lambda sign, lagged: np.stack([sign * (126 + 4 * np.sin(a - lagged)), 42 + 5 * np.sin(2 * a - lagged), 128 + 6 * np.sin(2 * a - 0.7 - lagged)], 1)
    snap = lambda at: sum(np.exp(-((a / (2 * np.pi) * 4.0 - s) / 0.07) ** 2) for s in at)
    k.keep("idle", "à la main : ralenti de machine, pinces qui claquent", pose(n, drop=10 + 2.5 * np.sin(2 * a), x=5 * np.sin(a), lean=3 + 2 * np.sin(2 * a - 0.5), twist=3 * np.sin(a + 0.5), roll=2 * np.sin(a),
           left=bob(1, 0), right=bob(-1, 0.9), jaw_l=0.15 + 0.6 * snap([0.9, 1.15]), jaw_r=0.15 + 0.6 * snap([2.7, 2.95]), look=13 * np.sin(a + 1.2), loop=True), loop=True)
    begin = k.ready["idle"][1]

    def meet(tracks, head=0.0, tail=0.0):
        """Part de l'attente et y revient, en fondu court ; les gestes posés gardent leur dessin."""
        n = len(tracks["hips"])
        for w, on in ((ramp(n, (0, 1), (head, 0)) if head else None, head), (ramp(n, ((n - 1) / FPS - tail, 0), ((n - 1) / FPS, 1)) if tail else None, tail)):
            if on:
                tracks = {b: between(v, np.repeat(begin[b][:1], n, 0), w) for b, v in tracks.items()}
        return tracks

    # Marche : chaque patte s'écrase, la masse passe d'un côté à l'autre et s'enfonce à chaque pose
    span = 1.4
    n = frames(span)
    p = np.arange(n) / (n - 1)
    stance = 0.62
    far = SPEED_MS / SCALE * 100 * span * stance

    def stride(q):
        q = q % 1.0
        back = np.clip((q - stance) / (1 - stance), 0, 1)
        ease = back * back * (3 - 2 * back)
        fore = np.where(q < stance, far / 2 - far * q / stance, -far / 2 + far * ease)
        return np.stack([0 * q, fore, 24 * np.sin(np.pi * np.clip(back * 1.05, 0, 1)) ** 0.8], 1)

    q = 2 * np.pi * p
    thud = sum(np.exp(-np.mod(p - s, 1.0) * span / 0.13) * (1 - np.exp(-np.mod(p - s, 1.0) * span / 0.03)) for s in (0.0, 0.5))
    over = np.sin(q + 0.35)
    k.keep("move", "à la main : pas de 1,4 s, à la vitesse du jeu", pose(n, drop=12 - 4 * np.cos(2 * q - 1.0) * 0.5 + 9 * thud, x=15 * over, lean=9 + 5 * thud, roll=-5 * over, twist=-8 * np.cos(q),
           left=np.stack([128 + 5 * over, 42 + 24 * np.cos(q + 2.9), 122 - 10 * thud], 1), right=np.stack([-128 + 5 * over, 42 - 24 * np.cos(q + 2.9), 122 - 10 * thud], 1),
           jaw_l=0.2 + 0.3 * thud, jaw_r=0.2 + 0.3 * thud, feet={"L": stride(p), "R": stride(p + 0.5)}, loop=True), loop=True)

    # Pinces : gauche, droite, puis les deux ensemble. Levée longue et haute, chute en cinq images, pince plantée
    n = frames(0.8)
    HI, LO = (112, -30, 292), (100, 146, 44)
    k.keep("windup_claws", "à la main : pince gauche au ciel", meet(pose(n, drop=[(0, 10), (0.2, 22), (0.45, 0), (0.71, -3), (0.8, 24)], y=[(0.1, 0), (0.45, -16), (0.7, -18), (0.8, 26)], lean=[(0, 3), (0.18, 12), (0.45, -19), (0.71, -23), (0.8, 30)],
           twist=[(0.1, 0), (0.45, 26), (0.71, 30), (0.8, -24)], roll=[(0.1, 0), (0.45, -7), (0.71, -8), (0.8, 6)], left=[(0, HOME), (0.16, (120, 70, 90)), (0.42, HI), (0.68, (110, -34, 296)), (0.745, (122, 84, 236)), (0.8, LO)],
           right=[(0, (-126, 42, 128)), (0.42, (-132, 84, 176)), (0.68, (-136, 86, 178)), (0.8, (-176, 20, 132))], jaw_l=[(0.15, 0.1), (0.42, 1), (0.74, 1), (0.8, 0.2)], jaw_r=[(0.2, 0.1), (0.5, 0.8)], shake=([(0.45, 0), (0.52, 0.9), (0.68, 0.9), (0.72, 0)], 12)), head=0.12))
    n = frames(2.25)
    TOP, DOWN = (78, -10, 306), (52, 150, 40)
    low_r = (-LO[0], LO[1], LO[2])
    k.keep("attack_claws", "à la main : gauche à 0, droite à 0,45, les deux à 1,05 s", meet(pose(n, drop=[(0, 24), (0.05, 31), (0.14, 27), (0.33, 4), (0.39, 3), (0.45, 25), (0.50, 32), (0.6, 27), (0.84, -5), (0.97, -7), (1.05, 36), (1.11, 46), (1.25, 40), (1.5, 41), (2.0, 10)],
           y=[(0, 26), (0.3, 4), (0.39, 2), (0.45, 28), (0.6, 26), (0.84, -18), (0.97, -20), (1.05, 32), (1.5, 30), (2.0, 0)], lean=[(0, 30), (0.06, 34), (0.14, 30), (0.33, -8), (0.39, -10), (0.45, 31), (0.51, 35), (0.6, 30), (0.84, -25), (0.97, -29), (1.05, 42), (1.11, 48), (1.25, 43), (1.5, 44), (2.0, 3)],
           twist=[(0, -24), (0.12, -26), (0.34, -30), (0.39, -31), (0.45, 24), (0.58, 26), (0.84, 0)], roll=[(0, 6), (0.3, 8), (0.39, 8), (0.45, -6), (0.6, -5), (0.84, 0)],
           left=[(0, LO), (0.15, LO), (0.33, (172, 50, 110)), (0.45, (178, 14, 130)), (0.58, (176, 16, 146)), (0.70, (150, 4, 246)), (0.84, TOP), (0.94, (76, -18, 308)), (1.0, (112, 66, 236)), (1.05, DOWN), (1.48, DOWN), (1.75, (96, 96, 96)), (2.0, HOME)],
           right=[(0, (-176, 20, 132)), (0.13, (-154, -4, 236)), (0.30, (-112, -30, 292)), (0.35, (-112, -32, 294)), (0.405, (-150, 66, 226)), (0.45, low_r), (0.60, low_r), (0.82, (-78, -10, 306)), (0.94, (-76, -18, 308)), (1.0, (-112, 66, 236)), (1.05, (-52, 150, 40)), (1.48, (-52, 150, 40)), (1.75, (-96, 96, 96)), (2.0, (-126, 42, 128))],
           jaw_l=[(0, 0.2), (0.3, 0.3), (0.8, 1), (1.0, 1), (1.05, 0.1), (2.0, 0.15)], jaw_r=[(0, 0.8), (0.3, 1), (0.42, 1), (0.45, 0.2), (0.6, 0.3), (0.8, 1), (1.0, 1), (1.05, 0.1), (2.0, 0.15)],
           shake=([(0, 1.6), (0.18, 0), (0.44, 0), (0.46, 1.6), (0.62, 0), (1.04, 0), (1.06, 3), (1.4, 0)], 17)), tail=0.25), impact=0.0)

    # Presse : il se cabre, la mâchoire remonte, puis la machine entière s'abat et reste coincée
    n = frames(0.9)
    BRACE = (150, -18, 214)
    PLANT = (112, 122, 46)
    lift_l, lift_r = both((0, HOME), (0.16, (118, 74, 96)), (0.5, BRACE), (0.81, (152, -26, 220)), (0.86, (146, 70, 150)), (0.9, PLANT))
    k.keep("windup_press", "à la main : cabré, mâchoire levée", meet(pose(n, drop=[(0, 10), (0.18, 26), (0.5, -4), (0.81, -7), (0.9, 30)], y=[(0.1, 0), (0.5, -24), (0.81, -28), (0.9, 30)], lean=[(0, 3), (0.18, 14), (0.5, -26), (0.81, -31), (0.9, 38)], left=lift_l, right=lift_r,
           jaw_l=[(0.2, 0.1), (0.5, 1)], jaw_r=[(0.2, 0.1), (0.5, 1)], crane=[(0.2, 0), (0.55, -14), (0.82, -16), (0.9, 10)], gear=[("windup_press", [(0, 0), (0.6, 0.85), (0.9, 1.03)])], shake=([(0.5, 0), (0.58, 1.3), (0.78, 1.3), (0.82, 0)], 13)), head=0.12))
    n = frames(1.9)
    heave = lambda c: [(c - 0.16, 0), (c, 1), (c + 0.16, 0)]
    t = np.arange(n) / FPS
    tug = ramp(n, *heave(0.82)) + 1.3 * ramp(n, *heave(1.14))
    down_l, down_r = both((0, PLANT), (1.30, PLANT), (1.50, (136, 60, 110)), (1.75, HOME))
    k.keep("attack_press", "à la main : écrasement, deux efforts pour se dégager", meet(pose(n, drop=ramp(n, (0, 30), (0.06, 46), (0.16, 39), (1.28, 40), (1.46, 2), (1.75, 10)) - 9 * tug, y=ramp(n, (0, 30), (1.28, 30), (1.5, -8), (1.75, 0)) - 8 * tug, lean=ramp(n, (0, 38), (0.06, 50), (0.16, 44), (1.28, 45), (1.48, -10), (1.78, 3)) - 11 * tug,
           roll=3 * tug * np.sign(t - 0.98), left=down_l, right=down_r, jaw_l=0.2, jaw_r=0.2, gear=[("attack_press", [(0, 0.17), (0.06, 0.27), (1.28, 0.55), (1.5, 0.75), (1.9, 0.83)])], shake=([(0, 3.5), (0.4, 0), (0.7, 0), (0.8, 1.2), (1.24, 1.5), (1.34, 0)], 18)), tail=0.2), impact=0.0)

    # Cubes : il avale, gonfle, puis crache en cloche ; le jeu incline encore le buste pendant l'annonce
    n = frames(0.9)
    sip_l, sip_r = both((0, HOME), (0.3, (134, 20, 120)), (0.6, (120, 56, 112)), (0.9, (128, 30, 104)))
    k.keep("windup_cubes", "à la main : il avale et gonfle", meet(pose(n, drop=[(0, 10), (0.35, 2), (0.66, 24), (0.9, 28)], lean=[(0, 3), (0.35, -5), (0.66, 10), (0.9, 4)], y=[(0, 0), (0.66, -6), (0.9, -12)], left=sip_l, right=sip_r, jaw_l=[(0, 0.1), (0.6, 0.6)], jaw_r=[(0, 0.1), (0.6, 0.6)],
           gear=[("windup_cubes", [(0, 0), (0.9, 1.03)])], shake=([(0.3, 0), (0.5, 1.2), (0.85, 2.0), (0.9, 1.6)], 15)), head=0.12))
    n = frames(0.9)
    spit_l, spit_r = both((0, (128, 30, 104)), (0.09, (148, -36, 132)), (0.26, (146, -28, 128)), (0.72, HOME))
    k.keep("attack_cubes", "à la main : il crache, tout le corps part avec", meet(pose(n, drop=[(0, 28), (0.07, -4), (0.2, 24), (0.34, 16), (0.7, 10)], y=[(0, -12), (0.07, 16), (0.3, 6), (0.7, 0)], lean=[(0, -14), (0.08, 25), (0.24, 14), (0.7, 3)], left=spit_l, right=spit_r, jaw_l=[(0, 0.6), (0.08, 1), (0.5, 0.15)], jaw_r=[(0, 0.6), (0.08, 1), (0.5, 0.15)],
           gear=[("attack_cubes", [(0, 0), (0.9, 0.83)])], shake=([(0, 2), (0.35, 0)], 16)), tail=0.2), impact=0.0)

    # Scies : bras rejetés en arrière, lames qui montent en régime, puis les deux bras claquent vers l'avant
    n = frames(0.7)
    arm_l, arm_r = both((0, HOME), (0.14, (110, 84, 130)), (0.42, (154, -40, 226)), (0.63, (156, -48, 232)), (0.7, (120, 92, 190)))
    k.keep("windup_saws", "à la main : bras armés en arrière, scies lancées", meet(pose(n, drop=[(0, 10), (0.14, 20), (0.42, 14), (0.62, 16), (0.7, 20)], lean=[(0, 3), (0.14, 10), (0.42, -15), (0.63, -18), (0.7, 6)], y=[(0, 0), (0.42, -12), (0.63, -14), (0.7, 8)], left=arm_l, right=arm_r, jaw_l=[(0.1, 0.1), (0.4, 1)], jaw_r=[(0.1, 0.1), (0.4, 1)],
           gear=[("windup_saws", [(0, 0), (0.7, 1.03)])], shake=([(0.3, 0), (0.42, 1.0), (0.62, 1.8), (0.68, 0)], 19)), head=0.1))
    n = frames(0.9)
    cut_l, cut_r = both((0, (120, 92, 190)), (0.07, (66, 142, 132)), (0.28, (62, 138, 120)), (0.5, (110, 84, 110)), (0.75, HOME))
    k.keep("attack_saws", "à la main : les bras claquent, les scies partent", meet(pose(n, drop=[(0, 20), (0.08, 32), (0.28, 27), (0.75, 10)], lean=[(0, 6), (0.08, 27), (0.28, 23), (0.75, 3)], y=[(0, 8), (0.08, 22), (0.28, 18), (0.75, 0)], left=cut_l, right=cut_r, jaw_l=[(0, 1), (0.07, 0.1)], jaw_r=[(0, 1), (0.07, 0.1)],
           gear=[("attack_saws", [(0, 0), (0.9, 0.83)])], shake=([(0, 1.8), (0.3, 0)], 17)), tail=0.2), impact=0.0)

    # Aimant : bras ouverts, la grue bascule l'aimant devant ; puis il tire à lui, à reculons
    n = frames(0.8)
    call_l, call_r = both((0, HOME), (0.14, (112, 76, 110)), (0.46, (146, 52, 196)), (0.8, (150, 60, 204)))
    k.keep("windup_magnet", "à la main : bras ouverts, aimant devant", meet(pose(n, drop=[(0, 10), (0.16, 22), (0.46, 4), (0.8, 6)], lean=[(0, 3), (0.16, 9), (0.46, -6), (0.8, 2)], y=[(0, 0), (0.46, 4), (0.8, 12)], left=call_l, right=call_r, jaw_l=[(0.1, 0.1), (0.45, 1)], jaw_r=[(0.1, 0.1), (0.45, 1)],
           gear=[("windup_magnet", [(0, 0), (0.8, 1.03)])], shake=([(0.4, 0), (0.55, 0.9), (0.8, 1.4)], 21)), head=0.1))
    n = frames(1.0)
    draw_l, draw_r = both((0, (150, 60, 204)), (0.16, (84, 70, 140)), (0.5, (78, 62, 132)), (0.85, HOME))
    k.keep("attack_magnet", "à la main : il tire tout à lui", meet(pose(n, drop=[(0, 6), (0.16, 30), (0.5, 26), (0.85, 10)], lean=[(0, 8), (0.16, -20), (0.5, -16), (0.85, 3)], y=[(0, 12), (0.16, -20), (0.5, -16), (0.85, 0)], left=draw_l, right=draw_r, jaw_l=[(0, 1), (0.16, 0), (0.8, 0.15)], jaw_r=[(0, 1), (0.16, 0), (0.8, 0.15)],
           gear=[("attack_magnet", [(0, 0), (1.0, 0.83)])], shake=([(0, 1.6), (0.5, 0.8), (0.7, 0)], 20)), tail=0.2), impact=0.0)

    # Fonte : recroquevillé sur son cœur, il chauffe ; il se dresse, puis frappe le sol à chaque onde
    n = frames(1.0)
    melt_l, melt_r = both((0, HOME), (0.28, (58, 74, 120)), (0.50, (54, 78, 112)), (0.74, (104, 0, 300)), (0.89, (100, -10, 304)), (0.95, (122, 66, 222)), (1.0, (96, 128, 42)))
    k.keep("windup_meltdown", "à la main : recroquevillé, puis dressé", meet(pose(n, drop=[(0, 10), (0.28, 36), (0.50, 40), (0.74, -5), (0.91, -7), (1.0, 32)], lean=[(0, 3), (0.28, 22), (0.50, 26), (0.74, -20), (0.91, -24), (1.0, 30)], y=[(0.5, 0), (0.74, -16), (0.91, -18), (1.0, 18)], left=melt_l, right=melt_r,
           jaw_l=[(0.2, 0.1), (0.3, 0), (0.7, 1)], jaw_r=[(0.2, 0.1), (0.3, 0), (0.7, 1)], gear=[("windup_meltdown", [(0, 0), (1.0, 1.23)])], shake=([(0.15, 0), (0.5, 3.2), (0.6, 1.2), (0.9, 1.5), (0.95, 0)], 17)), head=0.12))
    n = frames(2.0)
    hit_l, hit_r = both((0, (96, 128, 42)), (0.14, (96, 128, 42)), (0.40, (128, 10, 262)), (0.49, (126, 2, 266)), (0.55, (122, 74, 196)), (0.60, (104, 124, 42)), (0.80, (104, 124, 42)), (1.14, (100, -8, 304)), (1.39, (98, -16, 308)), (1.45, (122, 66, 222)), (1.5, (80, 136, 40)), (2.0, (84, 130, 42)))
    k.keep("attack_meltdown", "à la main : le sol frappé à 0, 0,6 et 1,5 s", pose(n, drop=[(0, 32), (0.06, 42), (0.16, 36), (0.42, 0), (0.52, -2), (0.60, 32), (0.66, 42), (0.8, 37), (1.14, -6), (1.41, -8), (1.5, 38), (1.56, 50), (1.7, 44), (2.0, 46)], lean=[(0, 30), (0.06, 36), (0.16, 31), (0.42, -12), (0.52, -15), (0.60, 30), (0.66, 36), (0.8, 31), (1.14, -24), (1.41, -30), (1.5, 38), (1.56, 46), (1.7, 40), (2.0, 34)],
           y=[(0, 18), (0.16, 18), (0.42, -8), (0.52, -10), (0.6, 18), (0.8, 18), (1.14, -18), (1.41, -22), (1.5, 24), (2.0, 20)], left=hit_l, right=hit_r, jaw_l=0.6, jaw_r=0.6, crane=[(1.5, 0), (1.7, 16), (2.0, 20)],
           shake=([(0, 3), (0.2, 0), (0.59, 0), (0.61, 3), (0.82, 0), (1.14, 1.2), (1.4, 2), (1.45, 0), (1.5, 4.5), (1.9, 0.6), (2.0, 0.5)], 18)), impact=0.0)
    n = frames(2.5)
    t = np.arange(n) / FPS
    weary = ramp(n, (0, 1), (2.0, 1), (2.45, 0))
    gasp = np.sin(2 * np.pi * t / 0.72)
    slack_l, slack_r = both((0, (84, 130, 42)), (0.35, (124, 84, 44)), (1.95, (124, 84, 44)), (2.3, (132, 60, 110)), (2.5, HOME))
    k.keep("vent", "à la main : vidé, cœur à nu, il halète", meet(pose(n, drop=10 + weary * (34 + 4 * gasp), lean=3 + weary * (ramp(n, (0, 31), (0.35, 6)) + 5 * gasp), y=weary * ramp(n, (0, 20), (0.35, 2)), roll=weary * 3 * np.sin(2 * np.pi * t / 1.9), left=slack_l, right=slack_r, jaw_l=0.5 * weary, jaw_r=0.5 * weary, crane=weary * (20 + 5 * np.sin(2 * np.pi * t / 0.72 - 0.9)),
           gear=[("attack_meltdown", [(0, 0), (1.9, 0.2), (2.5, 1.03)])]), tail=0.2))

    # Changement de phase : tassé, puis ouvert en grand, il piétine
    n = frames(1.63)
    roar_l, roar_r = both((0, HOME), (0.26, (84, 76, 96)), (0.46, (152, -24, 262)), (1.16, (154, -30, 268)), (1.5, HOME))
    t = np.arange(n) / FPS
    stomp = lambda at: np.stack([0 * t, 0 * t, 20 * np.sin(np.pi * np.clip((t - at) / 0.2, 0, 1))], 1)
    k.keep("phase", "à la main : tassé, puis ouvert en grand, deux coups de patte", meet(pose(n, drop=[(0, 10), (0.26, 40), (0.46, -6), (1.14, -4), (1.3, 18), (1.5, 10)], lean=[(0, 3), (0.26, 24), (0.46, -24), (1.14, -20), (1.5, 3)], x=[(0.5, 0), (0.6, -13), (0.74, -6), (0.84, 13), (1.0, 0)], left=roar_l, right=roar_r, jaw_l=[(0.2, 0.1), (0.44, 1), (1.1, 1), (1.5, 0.15)], jaw_r=[(0.2, 0.1), (0.44, 1), (1.1, 1), (1.5, 0.15)],
           crane=[(0.26, 0), (0.48, -18), (1.1, -16), (1.4, 0)], gear=[("phase", [(0, 0), (1.63, 1.63)])], feet={"L": stomp(0.54), "R": stomp(0.78)}, shake=([(0.4, 0), (0.48, 2.6), (1.1, 2.0), (1.25, 0)], 15)), head=0.1, tail=0.2))

    n = frames(0.43)
    k.keep("hit", "à la main : la carcasse encaisse", meet(pose(n, drop=[(0, 10), (0.06, 20), (0.2, 12), (0.4, 10)], lean=[(0, 3), (0.05, -13), (0.18, 7), (0.4, 3)], twist=[(0, 0), (0.05, 11), (0.2, -4), (0.4, 0)], y=[(0, 0), (0.06, -10), (0.3, 0)], left=[(0, HOME), (0.08, (140, 66, 150)), (0.4, HOME)], right=[(0, (-126, 42, 128)), (0.08, (-134, 70, 146)), (0.4, (-126, 42, 128))],
           jaw_l=[(0, 0.15), (0.06, 0.9), (0.3, 0.15)], jaw_r=[(0, 0.15), (0.06, 0.9), (0.3, 0.15)], shake=([(0, 2.4), (0.3, 0)], 18)), head=0.02, tail=0.1))

    # Mort : touché au cœur il se cabre, un genou lâche, et la tour bascule de tout son poids sur le flanc ; pinces ouvertes, elle rebondit et s'affaisse.
    # Le jeu prend le relais à 0,6 s (pantin) : la bascule est déjà lancée à cet instant.
    n = frames(2.6)
    t = np.arange(n) / FPS
    HIT = 1.02
    end_l, end_r = both((0, HOME), (0.16, (150, 24, 244)), (0.40, (158, 40, 230)), (1.1, (170, 50, 150)))
    alive = pose(n, drop=[(0, 10), (0.16, -5), (0.42, 20), (0.8, 52)], x=[(0.2, 0), (0.45, -12), (0.9, -34)], y=[(0, 0), (0.18, -16), (0.6, -4)], lean=[(0, 3), (0.17, -25), (0.45, -12), (0.8, 6)], roll=[(0.16, 0), (0.45, -15), (0.8, -34)], twist=[(0, 0), (0.2, 12), (0.8, 20)],
                 left=end_l, right=end_r, jaw_l=[(0, 0.15), (0.15, 1)], jaw_r=[(0, 0.15), (0.15, 1)], crane=[(0.4, 0), (1.0, 14)], shake=([(0, 2), (0.4, 3), (0.9, 0)], 16))
    slump = lambda a, b: ramp(n, (HIT - 0.1, a), (HIT + 0.12, b))                                     # tout ce qui pend suit le choc avec un temps de retard
    down = {b: np.repeat(v, n, 0) for b, v in rest.items()}
    tip_over = -86 + 9 * np.exp(-(t - HIT - 0.10) ** 2 / 0.004) + 3 * np.exp(-(t - HIT - 0.33) ** 2 / 0.003)                 # deux rebonds de la carcasse
    down = k.bend(k.bend(down, "hips", SIDE, 14), "hips", ROLL, tip_over)
    down = k.bend(down, "hips", SPIN, 24)
    for bone, axis, deg in (("chest", SIDE, slump(-8, 12)), ("crane", ROLL, slump(16, -20)), ("thigh_L", ROLL, slump(24, 2)), ("shin_L", SIDE, 34), ("thigh_R", SIDE, -26), ("shin_R", SIDE, 40)):
        down = k.bend(down, bone, axis, deg)
    sway = ramp(n, (HIT - 0.12, 0), (HIT + 0.16, 1.14), (HIT + 0.38, 0.95), (HIT + 0.6, 1))[:, None]          # le bras du dessus retombe devant, se balance et s'arrête
    for bone, child, high, limp in (("arm_L", "fore_L", (0.55, 0.45, 0.7), (-0.1, 0.8, -0.6)), ("fore_L", "claw_low_L", (0.3, 0.7, 0.6), (-0.15, 0.42, -0.9)),
                                    ("arm_R", "fore_R", (-0.5, 0.85, 0.1), (-0.5, 0.85, 0.1)), ("fore_R", "claw_low_R", (-0.1, 1, 0.05), (-0.1, 1, 0.05))):
        down = aim(m, down, bone, child, np.array(high) * (1 - sway) + np.array(limp) * sway, 1.0)
    for s_ in "LR":
        for c in ("claw_low_" + s_, "claw_up_" + s_):
            down[c] = between(np.repeat(rest[c], n, 0), np.repeat(wide_open[c], n, 0), ramp(n, (0, 1), (HIT, 1), (HIT + 0.9, 0.45)))
    loose = np.clip((t - 0.36) / (HIT - 0.36), 0, 1) ** 2.2                                            # la chute accélère jusqu'au choc
    fall = {b: between(v, down[b], loose) for b, v in meet(alive, head=0.05).items()}
    low = k.above(fall)
    sit = ramp(n, (0.5, 0), (HIT, 1))                                                                  # au sol après le choc, sauf pendant le rebond
    hop = 15 * np.clip(1 - ((t - HIT - 0.12) / 0.12) ** 2, 0, None) + 4 * np.clip(1 - ((t - HIT - 0.32) / 0.08) ** 2, 0, None)
    up = np.where(low < 0, -low, -low * sit) + hop
    fall["hips"][:, :3] += turn(np.repeat(inv(frame), n, 0), up[:, None] * [0, 0, 1.0])
    k.keep("death", "à la main : cabré, il bascule sur le flanc et rebondit", fall)
    k.finish("du Grand Recycleur, animés à la main", "tools/heros/gestes_grand_recycleur.py", out_json, notes)


if __name__ == "__main__":
    bake(*sys.argv[1:4])
