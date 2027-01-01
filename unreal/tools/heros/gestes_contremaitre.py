"""Gestes du Contremaître, pris à Riktor (marche : Steel) : composition, en Python ordinaire.

  BS_HEROS_GLB=<bos_contremaitre_robot.glb> python gestes_contremaitre.py <BS_Packs/Saved/reciblage/contremaitre> <clips_contremaitre.json> <chiffres.json>
Les temps viennent du jeu (bosses.json > contremaitre) et ne changent pas. Le coup part à l'image 0 de `attack_*` : la pose d'élan est tenue
presque toute l'annonce, puis ses derniers centièmes amènent l'arme au contact. Le pilon retombe toutes les 0,55 s, le moulinet tourne en 0,9 s.
Marteau à droite, chaîne à gauche (simulée par le jeu : elle suit la main). « stunned » et « intro » restent ceux du modèle.
Repère : composant d'Unreal, cm, face à +Y, gauche +X. Aucun geste de pack n'entre dans le dépôt (licence Unreal).
"""
import json
import sys

import numpy as np

from controler_packs import FPS, M, Kitchen, between, carry, inv, lean, mul, part, ramp, sample, smooth_signs, turn, unit

HIPS, SIDE, SPIN, ROLL = M + "Hips", (-1, 0, 0), (0, 0, 1), (0, 1, 0)
SCALE = 3.15                # bosses.json > contremaitre > model > scale


def arc_(a, b):
    """Plus court chemin de a vers b (quaternions par image)."""
    a, b = unit(a), unit(b)
    return unit(np.concatenate([np.cross(a, b), 1 + (a * b).sum(1, keepdims=True)], 1))


def bake(folder, out_json, notes):
    k = Kitchen(folder, "riktor")
    pack, take = k.pack, k.take
    count = lambda tracks: len(tracks[HIPS])
    bend = lambda tracks, bone, axis, deg: lean(pack, tracks, M + bone, axis, deg)
    feet_of = lambda tracks: {s: pack.world(tracks, tracks)[M + s + "Foot"][:, :3].copy() for s in ("Left", "Right")}

    knees = type(pack).bend

    def steady(self, dst, plans, drop):
        """Genou tenu dans l'axe du pied, lissé : sans cela, une jambe presque tendue retourne son genou en une image."""
        for side, (up, knee, foot, h, k0, a0, goal, l1, l2) in plans.items():
            toes = turn(dst[foot][:, 3:], np.repeat(turn(inv(pack.ref[foot][None, 3:]), np.array([[0, 1.0, 0]])), len(h), 0))
            way = unit(a0 - h)
            pole = unit(k0 - h - ((k0 - h) * way).sum(1)[:, None] * way) + 1.5 * toes
            pad = np.pad(pole, ((9, 9), (0, 0)), mode="edge")
            w = np.exp(-0.5 * (np.arange(-9, 10) / 4.0) ** 2)
            pole = sum(c * pad[i:i + len(h)] for i, c in enumerate(w / w.sum()))
            pole = unit(pole - (pole * way).sum(1)[:, None] * way)
            near = ((k0 - h) * way).sum(1)[:, None]
            bent = h + near * way + pole * np.linalg.norm(k0 - h - near * way, axis=1)[:, None]
            # le genou d'abord ramené sur ce plan, la cheville immobile
            tracks_up = mul(arc_(k0 - h, bent - h), dst[up][:, 3:])
            dst = {**dst, up: np.concatenate([h, tracks_up], 1), knee: np.concatenate([bent, mul(arc_(a0 - k0, a0 - bent), dst[knee][:, 3:])], 1)}
            plans = {**plans, side: (up, knee, foot, h, bent, a0, goal, l1, l2)}
        return knees(self, dst, plans, drop)

    pack.bend = steady.__get__(pack)
    boxes = [p["p"][np.array(p["joints"])[np.arange(len(p["p"])), p["weights"].argmax(1)] == p["names"].index(M + "RightHand")][:, :3] for p in pack.meshes() if M + "RightHand" in p["names"]]
    box = np.concatenate(boxes)[:, [0, 2, 1]] * 100
    box = turn(np.repeat(inv(pack.ref[M + "RightHand"][3:])[None], len(box), 0), box - pack.ref[M + "RightHand"][:3])[::15]

    def planted(tracks, w, right, left=None):
        """Marteau (et poing gauche) amené au sol devant lui, sans s'y enfoncer."""
        high = np.array(right, float)
        for _ in range(4):
            got = carry(pack, tracks, "Right", high, np.array([-1, -0.3, 0.3]), np.ones(count(tracks)))
            hand = pack.world(got, got)[M + "RightHand"]
            low = np.array([(q[2] + turn(np.repeat(q[None, 3:], len(box), 0), box)[:, 2]).min() for q in hand])
            high = np.broadcast_to(high, (len(low), 3)) - np.stack([0 * low, 0 * low, low], 1)
        tracks = carry(pack, tracks, "Right", high, np.array([-1, -0.3, 0.3]), w)
        return tracks if left is None else carry(pack, tracks, "Left", np.array(left, float), np.array([1, -0.3, 0.3]), w)

    def still(tracks, n, frame=0):
        return {b: np.repeat(v[frame:][:1], n, 0) for b, v in tracks.items()}

    def mirror(tracks):
        """Le même geste de l'autre main : Riktor lance de la droite, le Contremaître porte sa chaîne à gauche."""
        dst, out = pack.world(tracks, tracks), {b: v.copy() for b, v in tracks.items()}
        other = lambda b: b.replace("Left", "Right") if "Left" in b else b.replace("Right", "Left")
        turned = {}
        for bone in tracks:
            if bone.startswith(M):
                o = other(bone)
                turn_ = mul(dst[o][:, 3:], np.repeat(inv(pack.ref[o][3:])[None], len(dst[o]), 0)) * np.array([1, -1, -1, 1.0])
                turned[bone] = mul(turn_, np.repeat(pack.ref[bone][None, 3:], len(turn_), 0))
        for bone, q in turned.items():
            up = pack.parent.get(bone)
            out[bone][:, 3:] = smooth_signs(mul(inv(turned[up]), q) if up in turned else q)
        out[HIPS][:, 0] = 2 * pack.ref[HIPS][0] - tracks[HIPS][:, 0]
        return out

    def hold(tracks, goals, drop=0.0, shift=None):
        """Bassin abaissé ou déplacé, pieds tenus."""
        tracks = {b: v.copy() for b, v in tracks.items()}
        tracks[HIPS][:, 2] -= drop
        if shift is not None:
            tracks[HIPS][:, :2] += shift
        return pack.reach(tracks, goals)

    def step(tracks, begin, end, lift, span=0.18):
        """D'un appui à l'autre : chaque pied reste posé puis fait un seul pas (gauche puis droit)."""
        n, t = count(tracks), np.arange(count(tracks)) / FPS
        goals = {}
        for side, at in lift.items():
            s = np.clip((t - at) / span, 0, 1)
            s = s * s * (3 - 2 * s)
            goals[side] = begin[side][:1] * (1 - s[:, None]) + end[side][:1] * s[:, None]
            far = np.linalg.norm(end[side][0, :2] - begin[side][0, :2])
            goals[side][:, 2] += min(5 + far * 0.25, 16) * np.sin(np.pi * s) * (far > 3)
        return pack.reach(tracks, goals)

    def proud(tracks, lift=0.0, back=0.0, face=0.0):
        """Un boss domine : bassin remonté, buste redressé, poitrine tournée vers le joueur (le four du ventre se voit)."""
        n, feet = count(tracks), feet_of(tracks)
        tracks = hold(tracks, feet, np.full(n, -float(lift)))
        dst = pack.world(tracks, tracks)
        wide = dst[M + "LeftArm"][:, :2] - dst[M + "RightArm"][:, :2]
        yaw = np.degrees(np.arctan2(wide[:, 1], wide[:, 0]))
        for bone, share in (("Spine", 0.4), ("Spine1", 0.35), ("Spine2", 0.25)):
            tracks = bend(bend(tracks, bone, SPIN, -share * face * yaw.mean()), bone, SIDE, -share * back)
        return bend(tracks, "Head", SIDE, 0.55 * back)

    def shiver(tracks, bone, axis, size, t0, t1, hz=11):
        n = count(tracks)
        t = np.arange(n) / FPS
        w = np.clip((t - t0) / 0.08, 0, 1) * np.clip((t1 - t) / 0.05, 0, 1)
        return bend(tracks, bone, axis, size * w * np.sin(2 * np.pi * hz * t))

    # Attente : garde de lutteur, le marteau balance, la machine respire
    span, idle = take("Idle_Combat")
    idle = sample((span, idle), np.linspace(0, span, int(round(span * FPS)) + 1), True)
    idle = {b: np.concatenate([v[:-1], v[:1]]) for b, v in idle.items()}
    a = 2 * np.pi * np.arange(count(idle)) / (count(idle) - 1)
    idle = proud(idle, 9, 20, 0.6)
    idle = bend(bend(idle, "Spine1", SIDE, 2.5 * np.sin(2 * a)), "Head", SPIN, 8 * np.sin(a + 0.6))
    k.keep("idle", "Riktor Idle_Combat, respiration appuyée", idle, loop=True)
    span = k.report["idle"]["duree_s"]
    idle = k.ready["idle"]
    guard = lambda n: sample((span, idle), (np.arange(n) - (n - 1)) / FPS, True)          # finit sur l'image 0 de l'attente
    onward = lambda n: sample((span, idle), np.arange(n) / FPS, True)                      # part de l'image 0
    rest = {s: v[:1] for s, v in feet_of(idle).items()}

    def cycle(name, n, hero=None):
        keys = sample(take(name, hero), np.linspace(0, take(name, hero)[0], n + 1), True)
        return {b: np.concatenate([v[:-1], v[:1]]) for b, v in keys.items()}

    def stride(tracks, share, rise=1.0):
        """Foulée raccourcie autour du bassin, sans toucher à la cadence."""
        goals = feet_of(tracks)
        for g in goals.values():
            g[:, 1] = g[:, 1].mean() + share * (g[:, 1] - g[:, 1].mean())
            g[:, 2] = g[:, 2].min() + rise * (g[:, 2] - g[:, 2].min())
        return pack.reach(tracks, goals)

    # Marche : pas lourds de Steel, buste de Riktor ; cadence à la vitesse du jeu (2,8 m/s, soit 0,89 m/s à l'échelle du modèle)
    n = 90
    walk, torso = cycle("Steel_Walk_Fwd_Combat", n, "steel"), cycle("Jog_Fwd", n)
    b = 2 * np.pi * np.arange(n + 1) / n
    for bone in walk:
        if not any(x in bone for x in ("Hips", "UpLeg", "Leg", "Foot", "Toe")):
            walk[bone] = between(idle[bone][:1].repeat(n + 1, 0), torso[bone], 0.18 if "Left" in bone else 0.5)          # main gauche basse : le crochet ne cache pas le four
    walk = stride(walk, 2.8 / SCALE * n / FPS / 2.69, 0.9)
    walk = bend(bend(walk, "Spine", ROLL, 6 * np.sin(b)), "Spine1", SPIN, 7 * np.sin(b + 0.4))
    walk = proud(walk, 17, 24, 0.9)
    walk = bend(walk, "Spine", SIDE, 3 * np.sin(2 * b))
    k.keep("move", "Steel_Walk_Fwd_Combat pour les jambes (foulée raccourcie), Riktor Jog_Fwd pour le buste", walk, loop=True)

    def wound(pose_stops, name, n, arrive, goals_at, steps, mirrored=False):
        """Annonce : de l'attente à la pose d'élan (fondu `arrive`), puis le geste du pack."""
        keys = part(take(name), pose_stops)
        keys = mirror(keys) if mirrored else keys
        w = ramp(n + 1, (0, 0), (arrive, 1))
        keys = {b: between(onward(n + 1)[b], v[: n + 1], w) for b, v in keys.items()}
        return step(keys, rest, goals_at, steps) if goals_at else keys

    def back(tracks, t0, t1, steps, begin):
        """Retour à l'attente entre t0 et t1, un pied après l'autre."""
        n = count(tracks)
        tracks = {b: between(v, guard(n)[b], ramp(n, (t0, 0), (t1, 1))) for b, v in tracks.items()}
        return step(tracks, begin, rest, steps)

    # --- Pilon : marteau au ciel, puis tout le poids ; il retombe toutes les 0,55 s -----------------------------------
    AIR = take("PrimaryAttack_Air")
    air_feet = {s: v[:1] for s, v in feet_of(sample(AIR, [0.36])).items()}
    n = 33
    wind = wound([(0, 0.0), (0.30, 0.03), (0.46, 0.10), (0.55, 0.33)], "PrimaryAttack_Air", n, 0.26, air_feet, {"Left": 0.04, "Right": 0.14})
    wind = bend(wind, "Spine1", SIDE, ramp(n + 1, (0.15, 0), (0.42, -12), (0.53, 0)))
    wind = shiver(wind, "Spine1", ROLL, 1.2, 0.26, 0.46)
    SMASH = (-52, 104, 60)
    wind = planted(wind, ramp(n + 1, (0.46, 0), (0.55, 1)), SMASH)
    k.keep("windup_pilon", "Riktor PrimaryAttack_Air, 0 à 0,33 s", wind)
    beat = part(AIR, [(0, 0.33), (0.05, 0.35), (0.16, 0.345), (0.38, 0.06), (0.46, 0.10), (0.55, 0.33)])
    n = count(beat)
    beat = bend(beat, "Spine1", SIDE, ramp(n, (0.18, 0), (0.42, -12), (0.53, 0)))
    gone = 3.5 * 0.30 / SCALE * 100                    # le jeu avance de 3,5 m/s pendant 0,3 s
    t = np.arange(n) / FPS
    goals = {}
    for side, at in (("Left", 0.05), ("Right", 0.20)):
        s = np.clip((t - at) / 0.15, 0, 1)
        s = s * s * (3 - 2 * s)
        g = np.repeat(air_feet[side], n, 0)
        g[:, 1] += gone * (s - np.clip(t / 0.30, 0, 1))
        g[:, 2] += 16 * np.sin(np.pi * s)
        goals[side] = g
    beat = planted(pack.reach(beat, goals), ramp(n, (0, 1), (0.15, 1), (0.34, 0), (0.46, 0), (0.55, 1)), SMASH)
    beat = {b_: np.concatenate([v[:-1], v[:1]]) for b_, v in beat.items()}
    beat = sample((0.55, beat), np.linspace(0, 0.55, 67))                    # 120 images/s : 0,55 s juste, avec un nombre pair d'intervalles
    k.keep("attack_pilon", "Riktor PrimaryAttack_Air, un coup par 0,55 s, un pas entre deux", beat, fps=120, loop=True)

    # --- Fournaise : les deux poings au-dessus de la tête, puis plantés dans le sol --------------------------------
    LOCK = take("Ability_Lockdown")
    low_feet = {s: v[:1] for s, v in feet_of(sample(LOCK, [0.60])).items()}
    n = 54
    wind = wound([(0, 0.0), (0.34, 0.22), (0.80, 0.38), (0.90, 0.54)], "Ability_Lockdown", n, 0.16, low_feet, {"Left": 0.10, "Right": 0.26})
    wind = bend(wind, "Spine1", SIDE, ramp(n + 1, (0.2, 0), (0.70, -16), (0.88, 0)))
    wind = shiver(wind, "Spine", ROLL, 1.5, 0.42, 0.82)
    FISTS = ((-62, 88, 60), (92, 88, 22))
    wind = planted(wind, ramp(n + 1, (0.81, 0), (0.90, 1)), *FISTS)
    k.keep("windup_furnace", "Riktor Ability_Lockdown, 0 à 0,54 s", wind)
    pour = part(LOCK, [(0, 0.54), (0.07, 0.57), (0.30, 0.56), (1.5, 0.57), (2.03, 0.565)])
    n = count(pour)
    pour = step(pour, low_feet, low_feet, {"Left": 9, "Right": 9})
    pour = bend(pour, "Spine1", SIDE, 5 * ramp(n, (0.05, 0), (0.12, 1)) * np.exp(-3 * np.arange(n) / FPS))
    pour = shiver(shiver(pour, "Spine", ROLL, 0.9, 0.12, 1.9, 13), "Head", SIDE, 1.6, 0.12, 1.9, 9)      # la fonte qui sort le secoue
    k.keep("attack_furnace", "Riktor Ability_Lockdown, poings au sol", planted(pour, np.ones(n), *FISTS))

    # Essoufflé : il reste plié sur ses poings, le dos qui se soulève, puis se relève
    n = 99
    sag = still(k.ready["attack_furnace"], n, -1)
    c = 2 * np.pi * np.arange(n) / FPS / 0.62
    puff = ramp(n, (0, 0), (0.15, 1), (1.15, 1), (1.3, 0))
    sag = bend(bend(sag, "Spine1", SIDE, puff * (5 * np.sin(c) + 4)), "Head", SIDE, puff * (10 + 4 * np.sin(c - 0.8)))
    k.keep("spent", "pose basse de Riktor Ability_Lockdown, souffle", back(sag, 1.2, 1.6, {"Left": 1.26, "Right": 1.42}, low_feet))

    # --- Grappin : Riktor lance de la droite, ici de la gauche. Le crochet part à l'image 0 du coup ---------------
    CAST = take("Ability_Hook_Cast")
    reach_feet = {s: v[:1] for s, v in feet_of(mirror(sample(CAST, [0.26]))).items()}
    arm_feet = {s: v[:1] for s, v in feet_of(mirror(sample(take("Ability_Hook_Start"), [0.5]))).items()}
    n = 42
    first = mirror(part(take("Ability_Hook_Start"), [(0, 0.02), (0.30, 0.40), (0.60, 0.60), (0.70, 0.60)]))
    throw = mirror(part(CAST, [(0, 0.06), (0.58, 0.11), (0.70, 0.225)]))
    w = ramp(n + 1, (0, 0), (0.24, 1))
    wind = {b: between(between(onward(n + 1)[b], first[b], w), throw[b], ramp(n + 1, (0.54, 0), (0.67, 1))) for b in first}
    wind = bend(wind, "Spine1", SPIN, ramp(n + 1, (0.15, 0), (0.52, 16), (0.66, 0)))              # le bras se charge loin derrière
    wind = bend(wind, "Spine1", SIDE, ramp(n + 1, (0.15, 0), (0.52, -9), (0.66, 0)))
    wind = shiver(wind, "LeftArm", SIDE, 2, 0.28, 0.56)
    s = ramp(n + 1, (0.52, 0), (0.68, 1))[:, None]
    wind = step(wind, rest, arm_feet, {"Left": 0.03, "Right": 0.15})
    lunge = {side: g * (1 - s) + reach_feet[side] * s + np.array([0, 0, 9]) * np.sin(np.pi * s) * (np.linalg.norm(reach_feet[side] - arm_feet[side]) > 4) for side, g in feet_of(wind).items()}
    k.keep("windup_hook", "Riktor Ability_Hook_Start puis Cast 0,06 à 0,22 s, en miroir", pack.reach(wind, lunge))
    n = 156
    haul = mirror(part(CAST, [(0, 0.225), (0.09, 0.29), (0.45, 0.40), (1.0, 0.44), (2.1, 0.46), (2.6, 0.5)]))
    n = count(haul)
    t = np.arange(n) / FPS
    tug = np.clip((t - 0.45) / 0.15, 0, 1) * np.clip((2.1 - t) / 0.15, 0, 1) * np.maximum(np.sin(2 * np.pi * (t - 0.45) / 0.55), 0) ** 0.7      # il tire par à-coups sur la chaîne tendue
    dragged = np.clip((t - 0.40) / 0.15, 0, 1) * np.clip((2.1 - t) / 0.15, 0, 1) - tug                   # entre deux efforts, le poids de la chaîne l'emporte vers l'avant
    haul = bend(bend(haul, "Spine", SIDE, -24 * tug + 9 * dragged), "Spine1", SPIN, 26 * tug - 6 * dragged)
    haul = bend(bend(haul, "LeftForeArm", SPIN, 34 * tug), "Head", SIDE, 12 * tug)
    haul = shiver(haul, "LeftArm", SIDE, 1.6, 0.35, 2.05, 9)
    haul = hold(haul, {s: np.repeat(v, n, 0) for s, v in reach_feet.items()}, 11 * tug, np.stack([0 * tug, -30 * tug + 9 * dragged], 1))
    k.keep("attack_hook", "Riktor Ability_Hook_Cast, 0,22 à 0,5 s, en miroir, puis il hale la chaîne", back(haul, 2.1, 2.58, {"Left": 2.16, "Right": 2.36}, reach_feet))

    # --- Moulinet : la main tourne au-dessus de la tête, le buste contrebalance. Un tour en 0,9 s, comme le crochet -----
    wide = {s: v + np.array([[(14 if s == "Left" else -14), (-10 if s == "Left" else 8), 0]]) for s, v in rest.items()}

    def whirl(tracks, angle, w):
        """angle 0 : devant ; il tourne vers la droite, comme ABSContremaitre::ChainAngle."""
        x, y = -np.sin(angle), np.cos(angle)
        tracks = hold(tracks, feet_of(tracks), 12 * w, np.stack([-7 * x * w, -7 * y * w], 1))
        tracks = bend(bend(tracks, "Spine", SIDE, w * (3 - 7 * y)), "Spine", ROLL, -w * 7 * x)
        tracks = bend(bend(tracks, "Spine1", SPIN, -w * 9 * x), "Head", SIDE, w * -4)
        tracks = bend(bend(tracks, "RightArm", ROLL, -w * 28), "RightArm", SIDE, w * 8 * y)            # le marteau ouvert fait contrepoids
        top = pack.world(tracks, tracks)[M + "LeftArm"][:, :3]
        goal = top + np.stack([-10 + 34 * x, 6 + 34 * y, 62 + 0 * x], 1)
        return carry(pack, tracks, "Left", goal, np.array([1, 0.2, 0.2]), w)

    n = 48
    t = np.arange(n + 1) / FPS
    rate = 2 * np.pi / 0.9
    left = 0.8 - t
    angle = -(rate * left - 0.42 * rate * left ** 2 / 0.8)      # la chaîne prend son élan et finit à la vitesse du moulinet, devant lui
    wind = step(onward(n + 1), rest, wide, {"Left": 0.05, "Right": 0.24})
    k.keep("windup_chain", "Riktor Idle_Combat, bras de chaîne lancé à la main", whirl(wind, angle, ramp(n + 1, (0, 0), (0.34, 1))))
    n = 54
    spin = still(k.ready["windup_chain"], n + 1, -1)
    base = step(still(onward(50), n + 1, 48), wide, wide, {"Left": 9, "Right": 9})
    spin = whirl(base, 2 * np.pi * np.arange(n + 1) / n, np.ones(n + 1))
    k.keep("attack_chain", "Riktor Idle_Combat, moulinet à la main, un tour", spin, loop=True)

    # --- Charge : ramassé, épaule en avant, le pied racle deux fois, puis il part ------------------------------------
    ULT = take("Ability_Ultimate")
    coil_feet = {s: v[:1] for s, v in feet_of(sample(ULT, [0.10])).items()}
    coil_feet = {"Left": coil_feet["Left"] + np.array([[0, 22, 0]]), "Right": coil_feet["Right"] + np.array([[0, -24, 0]])}
    n = 76
    run = cycle("Jog_Fwd", n)
    run = stride(run, 19 / SCALE * n / FPS / 9.17, 1.0)
    b = 2 * np.pi * np.arange(n + 1) / n

    def ram(tracks, w):
        for bone, deg in (("Spine", 20), ("Spine1", 14), ("Spine2", 6), ("Neck", -8), ("Head", -14)):
            tracks = bend(tracks, bone, SIDE, np.asarray(w) * deg)
        return bend(tracks, "Spine1", SPIN, np.asarray(w) * -24)                                    # épaule gauche devant

    run = ram(run, np.ones(n + 1))
    run = bend(run, "RightArm", SIDE, 26 + 8 * np.sin(b))                                              # le marteau traîne derrière
    run = bend(run, "Spine", ROLL, 5 * np.sin(b))
    k.keep("attack_ram", "Riktor Jog_Fwd à la vitesse de la charge, épaule en avant", run, loop=True)
    n = 60
    up = ramp(n + 1, (0.04, 0), (0.34, 1))
    wind = onward(n + 1)
    for bone, axis, deg in (("Spine", SIDE, 10), ("Spine1", SIDE, 4), ("Spine1", SPIN, -16), ("Head", SIDE, -12), ("RightArm", SIDE, 62), ("RightArm", ROLL, 22)):
        wind = bend(wind, bone, axis, deg * up)                                                         # il se tasse sur ses appuis, marteau armé derrière : buste et four restent face au joueur
    wind = step(wind, rest, coil_feet, {"Left": 0.04, "Right": 0.20})
    t = np.arange(n + 1) / FPS
    goals = feet_of(wind)
    for at in (0.42, 0.66):                                                                            # il racle le sol, comme un taureau
        s = np.clip((t - at) / 0.22, 0, 1)
        goals["Right"][:, 1] += 30 * np.sin(np.pi * s) ** 1.0
        goals["Right"][:, 2] += 11 * np.sin(np.pi * np.clip(s * 2, 0, 1))
    wind = hold(wind, goals, 0.0, np.stack([0 * t, ramp(n + 1, (0.3, 0), (0.85, -12), (1.0, 14))], 1))
    wind = hold(wind, feet_of(wind), 15 * up)
    wind = shiver(wind, "Spine1", ROLL, 1.3, 0.4, 0.9)
    go = still(run, n + 1)
    wind = {b_: between(v, go[b_], 0.8 * ramp(n + 1, (0.90, 0), (1.0, 1))) for b_, v in wind.items()}
    k.keep("windup_ram", "Riktor Idle_Combat tassé à la main, pied qui racle", wind)

    # --- Bond : accroupi, détente, bras armés au sommet, puis écrasement à 1,0 s ------------------------------------
    deep_feet = {s: v[:1] for s, v in feet_of(sample(ULT, [0.14])).items()}
    n = 54
    wind = wound([(0, 0.0), (0.40, 0.14), (0.82, 0.13), (0.90, 0.29)], "Ability_Ultimate", n, 0.26, deep_feet, {"Left": 0.04, "Right": 0.18})
    wind = hold(wind, feet_of(wind), ramp(n + 1, (0.2, 0), (0.75, 12), (0.88, 0)))
    wind = bend(wind, "Head", SIDE, ramp(n + 1, (0.15, 0), (0.4, -22), (0.9, -10)))
    wind = shiver(wind, "Spine", ROLL, 1.6, 0.36, 0.84)
    k.keep("windup_leap", "Riktor Ability_Ultimate, 0 à 0,29 s", wind)
    tall = pack.world(sample(AIR, [0.05]), sample(AIR, [0.05]))[HIPS][0, 2]
    rise = part(ULT, [(0, 0.29), (0.13, 0.43), (0.40, 0.46), (2.0, 0.46)])
    fall = part(AIR, [(0, 0.0), (0.45, 0.03), (0.90, 0.14), (1.0, 0.33), (1.07, 0.37), (1.40, 0.36), (2.0, 0.36)])
    n = count(rise)
    rise[HIPS][:, 2] = np.minimum(rise[HIPS][:, 2], tall)                                             # la hauteur du bond vient du jeu
    leap = {b_: between(v, fall[b_], ramp(n, (0.22, 0), (0.62, 1))) for b_, v in rise.items()}
    hang = ramp(n, (0.15, 0), (0.40, 1), (0.80, 1), (0.98, 0))
    leap = bend(bend(leap, "LeftUpLeg", SIDE, -38 * hang), "LeftLeg", SIDE, 62 * hang)
    leap = bend(bend(leap, "RightUpLeg", SIDE, -12 * hang), "RightLeg", SIDE, 58 * hang)
    leap = bend(leap, "Spine1", SIDE, ramp(n, (0.3, 0), (0.82, -16), (0.98, 0)))
    settled = {s: g for s, g in feet_of(leap).items()}
    for s_, g in settled.items():
        w = ramp(n, (0.93, 0), (1.0, 1))[:, None]
        settled[s_] = g * (1 - w) + air_feet[s_] * w
    leap = pack.reach(leap, settled)
    leap = hold(leap, feet_of(leap), 16 * ramp(n, (0.97, 0), (1.06, 1), (1.4, 1), (1.5, 0)))
    leap = planted(leap, ramp(n, (0.90, 0), (1.0, 1), (1.40, 1), (1.60, 0)), SMASH)
    home = {b_: between(v, guard(n)[b_], ramp(n, (1.42, 0), (1.96, 1))) for b_, v in leap.items()}
    later = step(home, air_feet, rest, {"Left": 1.50, "Right": 1.70})
    leap = {b_: np.where((np.arange(n) < 60)[:, None], leap[b_], later[b_]) for b_ in leap}
    k.keep("attack_leap", "Riktor Ability_Ultimate puis PrimaryAttack_Air, écrasement à 1,0 s", leap, impact=1.0, how="fixe")

    # --- Changement de phase : ramassé, puis bras jetés au ciel, la fournaise ouverte ---------------------------------
    n = 86
    rage = part(take("Jump_Start"), [(0, 0.0), (0.32, 0.01), (0.44, 0.17), (1.0, 0.20), (1.43, 0.20)])
    rage = {b_: between(onward(n + 1)[b_], v, ramp(n + 1, (0, 0), (0.24, 1))) for b_, v in rage.items()}
    for b_ in rage:                                                                                    # jambes de l'attente : il gronde debout, le coffre ouvert
        if any(x in b_ for x in ("Hips", "UpLeg", "Leg", "Foot", "Toe")):
            rage[b_] = onward(n + 1)[b_]
    rage = hold(rage, {s: np.repeat(v, n + 1, 0) for s, v in rest.items()}, ramp(n + 1, (0.04, 0), (0.28, 30), (0.44, -3), (1.05, 0)))
    rage = bend(bend(rage, "Spine1", SIDE, ramp(n + 1, (0.05, 0), (0.30, 16), (0.46, -24), (1.0, -20), (1.35, 0))), "Head", SIDE, ramp(n + 1, (0.30, 0), (0.46, -16), (1.0, -14), (1.35, 0)))
    rage = shiver(shiver(rage, "Spine", ROLL, 2.2, 0.44, 1.05, 12), "Head", SPIN, 4, 0.46, 1.05, 7)
    rage = {b_: between(v, guard(n + 1)[b_], ramp(n + 1, (1.0, 0), (1.42, 1))) for b_, v in rage.items()}
    k.keep("phase", "Riktor Jump_Start, pieds au sol, rugissement", hold(rage, {s: np.repeat(v, n + 1, 0) for s, v in rest.items()}))

    hit = part(take("HitReact_Front"), [(0, 0.03), (0.10, 0.30), (0.20, 0.42), (0.40, 0.80)])
    n = count(hit)
    jolt = ramp(n, (0, 0), (0.07, 1), (0.34, 0))
    hit = bend(bend(hit, "Spine1", SIDE, -11 * jolt), "Head", SIDE, 14 * jolt)
    hit = {b_: between(v, guard(n)[b_], ramp(n, (0.16, 0), (0.40, 1))) for b_, v in hit.items()}
    k.keep("hit", "Riktor HitReact_Front, appuyé", hold(hit, {s: np.repeat(v, n, 0) for s, v in rest.items()}))

    # Mort : il titube, tourne sur lui-même et s'abat ; le jeu prend le relais à 0,9 s (pantin)
    death = part(take("Death_Fwd"), [(0, 0.02), (1.1, 0.95), (2.0, 1.72), (2.6, 2.28), (3.63, 2.30)])
    n = count(death)
    death = {b_: between(onward(n)[b_], v, ramp(n, (0, 0), (0.14, 1))) for b_, v in death.items()}
    dst = pack.world(death, death)
    sunk = np.maximum(46 - np.minimum(dst[HIPS][:, 2], dst[M + "Spine2"][:, 2] + 8), 0)                 # sa carcasse est plus épaisse que celle de Riktor
    death[HIPS][:, 2] += np.convolve(np.pad(sunk, 8, mode="edge"), np.ones(17) / 17, "valid")
    k.keep("death", "Riktor Death_Fwd", death, feet=False)

    with open(notes, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"gestes": k.report}, handle, ensure_ascii=False, indent=1)
    with open(out_json, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"_doc": "Gestes du Contremaître repris de Riktor et Steel (tools/heros/gestes_contremaitre.py) : boucles et instant d'impact (s). Les clips restent sur le PC (licence).",
                   "clips": k.table}, handle, ensure_ascii=False, indent=1)
        handle.write("\n")
    for name, tracks in k.ready.items():
        dst = k.poses[name]
        spins = {b_: np.degrees(2 * np.arccos(np.clip(np.abs((v[1:, 3:] * v[:-1, 3:]).sum(1)), 0, 1))) for b_, v in dst.items() if b_.startswith(M) and "Hand" not in b_[len(M) + 5:]}
        worst = max(spins, key=lambda b_: spins[b_].max())
        v = k.report[name]
        print("{:16}{:6.3f} s  pied {}  boucle {}  saut {} {:.0f}° à {:.2f}  {}".format(name, v["duree_s"], v["pied_le_plus_bas_cm"], v.get("raccord_boucle_cm", "-"), worst[len(M):], spins[worst].max(), spins[worst].argmax() / FPS, v["source"]))


if __name__ == "__main__":
    bake(*sys.argv[1:4])
