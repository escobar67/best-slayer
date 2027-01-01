"""Gestes de Demain-9, pris à Greystone, Gideon, Kwang et Steel (Paragon) : composition et cuisson, en Python ordinaire.

  BS_HEROS_GLB=<chr_demain_9_tripo_jeu.glb> python gestes_demain9.py <BS_Packs/Saved/reciblage/demain_9> <clips_demain_9.json> <chiffres.json>
Écrit cuit/<geste>.json (repris par recibler_packs.py > cuire). Mêmes noms et durées que les gestes du modèle.
Seuls les gestes faibles du relevé sont refaits : attente, coups 2 et 3, coups reçus, piqué et sa réception, élan d'ultime, saut et chute.
Restent ceux du modèle : course, coup 1 et autres coups de pied, esquive, compétence, rebond, pas d'ultime, mort.
Repère : composant d'Unreal, cm, face à +Y, gauche +X. Aucun geste de pack n'entre dans le dépôt (licence Unreal).
"""
import json
import sys

import numpy as np

from controler_packs import FPS, M, Kitchen, aim, between, carry, gaps, join, lean, part, ramp, sample

HIPS, SIDE, SPIN, ROLL = M + "Hips", (-1, 0, 0), (0, 0, 1), (0, 1, 0)      # degrés positifs : vers l'avant, vers sa droite, vers sa gauche
LEGS = [M + s + b for s in ("Left", "Right") for b in ("UpLeg", "Leg", "Foot", "ToeBase")]


def bake(folder, out_json, notes):
    k = Kitchen(folder)
    pack, joins = k.pack, {}
    count = lambda tracks: len(tracks[HIPS])
    clock = lambda tracks: np.arange(count(tracks)) / FPS

    def bend(tracks, bone, axis, deg):
        return lean(pack, tracks, M + bone, axis, deg)

    def shift(tracks, x=0.0, y=0.0, z=0.0):
        tracks = {b: v.copy() for b, v in tracks.items()}
        tracks[HIPS][:, :3] += np.stack([np.broadcast_to(v, count(tracks)) for v in (x, y, z)], 1)
        return tracks

    def feet(tracks):
        dst = pack.world(tracks, tracks)
        return {s: dst[M + s + "Foot"][:, :3].copy() for s in ("Left", "Right")}

    def hand(tracks, side, goal, w=1.0):
        """Main amenée à `goal`, compté depuis le haut du buste (x vers l'extérieur, y avant, z haut)."""
        sign, dst = (1 if side == "Left" else -1), pack.world(tracks, tracks)
        return carry(pack, tracks, side, dst[M + "Spine2"][:, :3] + np.asarray(goal, float) * [sign, 1, 1], (sign * 0.7, -0.5, -0.5), np.broadcast_to(w, count(tracks)))

    def point(tracks, bone, child, goal, w=1.0):
        return aim(pack, tracks, M + bone, M + child, goal, np.broadcast_to(w, count(tracks)))

    def closed(tracks):
        return {b: np.concatenate([v[:-1], v[:1]]) for b, v in tracks.items()}

    # --- attente : poids sur la hanche droite, avant-bras levés, rebond sur l'avant du pied ---
    plain = pack.model_clip("Idle_Loop", FPS)[1]
    n = count(plain)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    planted = {s: np.repeat(v[:1], n, 0) for s, v in feet(plain).items()}
    planted = {"Left": planted["Left"] + [5, 10, 0], "Right": planted["Right"] + [-5, -8, 0]}
    bounce = np.abs(np.sin(2 * a)) ** 1.5
    pose = shift(plain, x=-4 + 2.0 * np.sin(a), y=1.5 * np.sin(a + 0.6), z=-8 + 2.4 * bounce)
    pose = bend(pose, "Hips", ROLL, -4 - 1.5 * np.sin(a))
    pose = bend(pose, "Hips", SPIN, 14.0)
    pose = bend(pose, "Spine1", ROLL, 6 + 2.0 * np.sin(a - 0.5))
    pose = bend(pose, "Spine1", SIDE, 6 - 2.0 * bounce)
    pose = bend(pose, "Head", SPIN, -14 + 2.0 * np.sin(a + 1.0))
    pose = hand(pose, "Left", np.stack([36 + 1.5 * np.sin(a), 24 + 2 * np.sin(2 * a - 0.6), -16 + 3 * np.sin(2 * a - 0.9)], 1))
    pose = hand(pose, "Right", np.stack([38 + 1.5 * np.sin(a + 1), 4 + 2 * np.sin(2 * a - 0.3), -30 + 3 * np.sin(2 * a - 0.6)], 1))
    k.keep("Idle_Loop", "attente du modèle, poids sur une hanche, garde basse, rebond souple", closed(pack.reach(pose, planted)), loop=True)
    rest = ((n - 1) / FPS, closed(pack.reach(pose, planted)))
    still = lambda n: {b: np.repeat(v, n, 0) for b, v in sample(rest, [0.0]).items()}

    # --- charge tenue : ramassée comme un ressort, le poids passe d'un pied à l'autre, les mains tremblent sous l'énergie ---
    low = pack.model_clip("Crouch_Idle_Loop", FPS)[1]
    m = count(low)
    c = 2 * np.pi * np.arange(m) / (m - 1)
    beat = max(1, int(round((m - 1) / FPS / 0.9)))
    down = {s: np.repeat(v[:1], m, 0) for s, v in feet(low).items()}
    low = shift(low, x=3.5 * np.sin(beat * c), y=2.0 * np.sin(beat * c + 1.2), z=-3 + 3.0 * np.sin(2 * beat * c))
    low = bend(low, "Hips", ROLL, 3.0 * np.sin(beat * c))
    low = bend(low, "Spine1", SPIN, 7.0 * np.sin(beat * c - 0.5))
    low = bend(low, "Spine1", SIDE, 4.0 * np.sin(2 * beat * c - 0.8))
    buzz = 1.2 * np.sin(9 * beat * c)
    low = hand(low, "Left", np.stack([46 + 2 * np.sin(beat * c) + buzz, -8 + 3 * np.sin(beat * c - 0.6), -22 + 4 * np.sin(2 * beat * c - 0.9) + buzz], 1))
    low = hand(low, "Right", np.stack([46 - 2 * np.sin(beat * c) - buzz, -8 - 3 * np.sin(beat * c - 0.6), -22 + 4 * np.sin(2 * beat * c - 1.3) - buzz], 1))
    k.keep("Crouch_Idle_Loop", "accroupi du modèle, poids qui passe d'un pied à l'autre, bras ouverts qui tremblent", closed(pack.reach(low, down)), loop=True)

    def settle(tracks, begin):
        end = clock(tracks)[-1]
        calm, w = sample(rest, clock(tracks) - end, True), ramp(count(tracks), (begin, 0), (end, 1))
        return {b: between(v, calm[b], w) for b, v in tracks.items()}

    def upper(base, clip, w):
        """Haut du corps de `clip` posé sur les jambes de `base`."""
        return {b: v if b == HIPS or b in LEGS else between(v, clip[b], w) for b, v in base.items()}

    # --- en l'air : un genou monté, bras décalés pour l'équilibre (plus de croix) ---
    model_air = pack.model_clip("Jump_Loop", FPS)[1]
    air_z = float(model_air[HIPS][:, 2].mean())

    def afloat(tracks, share=0.25):
        tracks = {b: v.copy() for b, v in tracks.items()}
        tracks[HIPS][:, :2] *= 0.3
        tracks[HIPS][:, 2] = air_z + share * (tracks[HIPS][:, 2] - tracks[HIPS][:, 2].mean())
        return tracks

    n = int(2.5 * FPS) + 1
    a = 2 * np.pi * np.arange(n) / (n - 1)
    raw = k.take("Jump_Fall", "greystone")
    air = closed(afloat(sample(raw, np.linspace(0, raw[0], n))))
    air = bend(air, "LeftUpLeg", SIDE, -30 + 4 * np.sin(a))
    air = bend(air, "LeftLeg", SIDE, 42 + 5 * np.sin(a - 0.8))
    air = bend(air, "RightUpLeg", SIDE, 8 + 4 * np.sin(a + 2.0))
    air = bend(air, "Hips", SIDE, 9.0)
    air = hand(air, "Left", np.stack([44 + 2 * np.sin(a), -16 + 3 * np.sin(a), -16 + 4 * np.sin(2 * a)], 1))
    air = hand(air, "Right", np.stack([46 + 2 * np.sin(a), 12 + 3 * np.sin(a + 1), 20 + 4 * np.sin(2 * a + 1)], 1))
    top = {b: v[:1] for b, v in air.items()}                     # sommet : ramassé, bras écartés
    top = bend(bend(top, "LeftUpLeg", SIDE, -46.0), "LeftLeg", SIDE, 46.0)
    top = bend(bend(top, "RightUpLeg", SIDE, -56.0), "RightLeg", SIDE, 66.0)
    top = hand(hand(top, "Left", (56, -4, 10)), "Right", (56, 4, 2))
    # chute : les jambes cherchent le sol, les bras montent, le regard descend
    air = bend(bend(air, "LeftUpLeg", SIDE, 20.0), "LeftLeg", SIDE, -24.0)
    air = bend(air, "RightUpLeg", SIDE, 4.0)
    air = bend(bend(air, "Spine1", SIDE, 10.0), "Head", SIDE, 8.0)
    air = hand(air, "Left", np.stack([50 + 2 * np.sin(a), -10 + 3 * np.sin(a), 30 + 5 * np.sin(2 * a)], 1))
    air = hand(air, "Right", np.stack([54 + 2 * np.sin(a), 6 + 3 * np.sin(a + 1), 42 + 5 * np.sin(2 * a + 1)], 1))
    k.keep("Jump_Loop", "Greystone Jump_Fall : jambes vers le sol, bras hauts", closed(air), loop=True, feet=False)
    down = {b: v[:1] for b, v in closed(air).items()}

    leap = join([(part(k.take("Jump_Start", "greystone"), [(0, 0.10), (0.05, 0.15), (0.17, 0.28)]), 0), (part(k.take("Jump_Apex", "greystone"), [(0, 0.0), (0.33, 0.23)]), 0.08)])
    n = count(leap)
    leap = afloat(leap, 0.2)
    leap = bend(leap, "LeftUpLeg", SIDE, -ramp(n, (0, 0), (0.10, 44), (0.5, 20)))
    leap = bend(leap, "LeftLeg", SIDE, ramp(n, (0, 0), (0.10, 60), (0.5, 30)))
    leap = hand(leap, "Right", (34, 10, 56), ramp(n, (0.01, 0), (0.08, 1), (0.20, 1), (0.30, 0)))      # montée : étiré, un bras au ciel
    leap = hand(leap, "Left", (46, -22, -34), ramp(n, (0.01, 0), (0.08, 1), (0.20, 1), (0.30, 0)))
    leap = {b: between(between(v, np.repeat(top[b], n, 0), ramp(n, (0.15, 0), (0.29, 1))), np.repeat(down[b], n, 0), ramp(n, (0.34, 0), (0.5, 1))) for b, v in leap.items()}
    k.keep("kit__jump_start", "Greystone Jump_Start puis Jump_Apex : étiré, ramassé au sommet, jambes qui descendent", leap, feet=False)
    joins["saut (fin) vers en l'air"] = gaps(k.at("kit__jump_start", 0.5)[1], 0, k.at("Jump_Loop", 0)[1], 0)

    # --- compétence : salto avant groupé, un tour complet, reçu sur ses pieds (le clip du modèle s'arrêtait la tête en bas) ---
    n = int(round(0.55 * FPS)) + 1
    flip = still(n)
    stood = feet(flip)
    flip = shift(flip, z=ramp(n, (0, 0), (0.07, -20), (0.12, 2), (0.27, 46), (0.43, -6), (0.47, -24), (0.55, -8)))
    flip = pack.reach(flip, {s: v + np.stack([0 * clock(flip), 0 * clock(flip), 60 * ramp(n, (0.10, 0), (0.18, 1), (0.36, 1), (0.43, 0))], 1) for s, v in stood.items()})
    ball = ramp(n, (0.10, 0), (0.20, 1), (0.34, 1), (0.43, 0))
    flip = {b: between(v, np.repeat(top[b], n, 0), ball) if b in LEGS else v for b, v in flip.items()}
    for side, thigh, shin in (("Left", -42, 52), ("Right", -30, 48)):
        flip = bend(bend(flip, side + "UpLeg", SIDE, thigh * ball), side + "Leg", SIDE, shin * ball)
    flip = bend(flip, "Spine1", SIDE, ramp(n, (0, 0), (0.07, 16), (0.13, -8), (0.20, 34), (0.34, 34), (0.43, 10), (0.47, 18), (0.55, 4)))
    flip = bend(flip, "Head", SIDE, 24 * ball)
    flip = hand(flip, "Left", np.stack([ramp(n, (0.07, 46), (0.20, 24), (0.34, 24), (0.44, 62)), ramp(n, (0.07, -24), (0.13, 20), (0.20, 34), (0.34, 34), (0.44, -4)), ramp(n, (0.07, -30), (0.13, 50), (0.20, -22), (0.34, -22), (0.44, 6))], 1), ramp(n, (0, 0), (0.05, 1), (0.46, 1), (0.55, 0.2)))
    flip = hand(flip, "Right", np.stack([ramp(n, (0.07, 46), (0.20, 24), (0.34, 24), (0.45, 62)), ramp(n, (0.07, -24), (0.13, 20), (0.20, 34), (0.34, 34), (0.45, -10)), ramp(n, (0.07, -30), (0.13, 50), (0.20, -22), (0.34, -22), (0.45, -4))], 1), ramp(n, (0, 0), (0.05, 1), (0.46, 1), (0.55, 0.2)))
    flip = bend(flip, "Hips", SIDE, ramp(n, (0.10, 0), (0.43, 360)))
    k.keep("kit__skill_out", "salto avant groupé sur les pieds de l'attente, un tour complet, réception fléchie", flip)

    # --- piqué : coup de pied sauté en diagonale ; la ligne va de la main gauche (haut) au pied droit (bas, devant) ---
    n = int(0.5 * FPS) + 1
    a = 2 * np.pi * np.arange(n) / (n - 1)
    raw = k.take("Knockback_Bwd", "kwang")
    dive = closed(sample(raw, np.linspace(0, 0.5, n)))
    dive[HIPS][:, :3] = [0, 0, air_z - 2]
    dive = bend(dive, "Hips", SPIN, 48.0)
    dive = bend(dive, "Hips", SIDE, -26.0)
    dive = bend(dive, "Hips", ROLL, 20.0)
    way = np.stack([-0.76 + 0.02 * np.sin(a), 0.48 + 0 * a, -0.44 + 0.02 * np.cos(a)], 1)
    dive = point(dive, "RightUpLeg", "RightLeg", way)
    dive = point(dive, "RightLeg", "RightFoot", way + [0, 0, -0.03])
    dive = point(dive, "RightFoot", "RightToeBase", (-0.25, 0.75, 0.45))
    dive = point(dive, "LeftUpLeg", "LeftLeg", np.stack([0.12 + 0 * a, 0.90 + 0 * a, 0.22 + 0.05 * np.sin(a)], 1))
    dive = point(dive, "LeftLeg", "LeftFoot", np.stack([-0.10 + 0 * a, -0.62 + 0.05 * np.sin(a + 1), -0.75 + 0 * a], 1))
    dive = hand(dive, "Left", np.stack([46 + 1.5 * np.sin(a), -22 + 3 * np.sin(a), 34 + 3 * np.sin(2 * a)], 1))
    dive = hand(dive, "Right", np.stack([26 + 0 * a, 34 + 1.5 * np.sin(a), -14 + 2 * np.sin(2 * a + 1)], 1))
    dive = bend(dive, "Head", SIDE, 18.0)
    k.keep("kit__dive", "Kwang Knockback_Bwd retourné en coup de pied sauté, jambe droite tendue en diagonale", dive, loop=True, feet=False)

    land = part(k.take("Ability_Ultimate", "greystone"), [(0, 3.36), (0.06, 3.40), (0.20, 3.52), (0.40, 3.78), (0.62, 3.90)])
    n = count(land)
    land[HIPS][:, :2] -= land[HIPS][:1, :2]
    ground = feet(land)
    land = shift(land, z=-ramp(n, (0, -6), (0.06, 3), (0.20, 0)))
    land = bend(land, "Spine1", SIDE, -ramp(n, (0, 16), (0.20, 20), (0.45, 0)))
    land = bend(land, "Head", SIDE, -ramp(n, (0, 20), (0.20, 26), (0.45, 0)))
    land = hand(land, "Left", (50, -26, 12), ramp(n, (0, 0.9), (0.22, 0.8), (0.42, 0)))
    k.keep("kit__dive_land", "Greystone Ability_Ultimate (réception), jambe tendue de côté, une main au sol, l'autre derrière", settle(pack.reach(land, ground), 0.22))

    # --- élan d'ultime : ramassé, puis vrille complète en montant (c'est le jeu qui monte le corps, 48 cm) ---
    cast = part(k.take("Blackhole_Start", "gideon"), [(0, 0.0), (0.05, 0.28), (0.13, 0.60), (0.20, 0.80), (0.34, 1.10), (0.48, 1.55), (0.60, 1.72)])
    n = count(cast)
    dst = pack.world(cast, cast)
    left = dst[M + "LeftUpLeg"][:, :2] - dst[M + "RightUpLeg"][:, :2]
    yaw = np.degrees(np.unwrap(np.arctan2(left[:, 1], left[:, 0])))
    sense = np.sign(yaw[-1] - yaw[0])
    want = sense * ramp(n, (0, 0), (0.12, -38), (0.50, 360))
    cast = bend(cast, "Hips", SPIN, want - yaw)
    z = cast[HIPS][:, 2]
    cast[HIPS][:, :2] = 0
    cast[HIPS][:, 2] = np.where(clock(cast) < 0.13, z, 0) + np.where(clock(cast) < 0.13, 0, 1) * ramp(n, (0.13, float(z[int(0.13 * FPS)])), (0.34, air_z + 2))
    cast = bend(cast, "LeftUpLeg", SIDE, 0.0)
    w = ramp(n, (0.34, 0), (0.50, 1))
    cast = {b: between(v, np.repeat(top[b], n, 0), 0.75 * w) if b in LEGS else v for b, v in cast.items()}
    cast = hand(cast, "Left", (48, -6, 32), w)
    cast = hand(cast, "Right", (48, 6, 8), w)
    cast = bend(cast, "Spine1", SIDE, -ramp(n, (0.30, 0), (0.50, 14), (0.60, 10)))
    first = still(n)
    cast = {b: between(first[b], v, ramp(n, (0, 0), (0.06, 1))) for b, v in cast.items()}
    k.keep("temps__incantation", "Gideon Blackhole_Start : ramassé, vrille d'un tour, bras qui s'ouvrent", cast)
    info = k.report["temps__incantation"]
    info["tour_source_deg"] = round(float(yaw[-1] - yaw[0]))

    # --- coup 2 du modèle, buste redressé de moitié : la jambe reste où elle était et se détache du torse ---
    two = pack.model_clip("kit__combo_2", FPS)[1]
    n = count(two)
    dst, ground = pack.world(two, two), feet(two)
    bones = [(s + up, s + low) for s in ("Left", "Right") for up, low in (("UpLeg", "Leg"), ("Leg", "Foot"), ("Foot", "ToeBase"))]
    way = {up: dst[M + low][:, :3] - dst[M + up][:, :3] for up, low in bones}
    stay = min(("Left", "Right"), key=lambda s: dst[M + s + "Foot"][int(0.16 * FPS), 2])
    two = point(two, "Hips", "Spine2", (0, 0.15, 1), 0.5 * ramp(n, (0, 0.6), (0.08, 1), (0.34, 1), (0.46, 0.4)))
    for up, low in bones:
        two = point(two, up, low, way[up])
    two = bend(two, "Head", SIDE, ramp(n, (0, 0), (0.1, -8), (0.46, 0)))
    arm = "Right" if stay == "Left" else "Left"
    sign, w = (1 if arm == "Left" else -1), 0.95 * ramp(n, (0.02, 0), (0.09, 1), (0.24, 1), (0.36, 0))
    way = np.stack([sign * ramp(n, (0.07, 0.95), (0.17, 0.66), (0.28, 0.30)), ramp(n, (0.07, 0.0), (0.17, 0.72), (0.28, 0.90)), ramp(n, (0.07, 0.15), (0.17, 0.36), (0.28, 0.0))], 1)
    two = point(point(two, arm + "UpLeg", arm + "Leg", way, w), arm + "Leg", arm + "Foot", way, w)      # le pied passe par le côté libre, hors de la silhouette
    two = hand(two, arm, (34, -24, 46), ramp(n, (0.02, 0), (0.10, 1), (0.30, 1), (0.44, 0)))      # bras levé : il ne cache plus le pied
    k.keep("kit__combo_2", "coup 2 du modèle, buste redressé de moitié, pied qui fauche par le côté", pack.reach(two, {stay: ground[stay]}), impact=0.1794, how="fixe")

    # --- coup 3 du modèle, bassin ouvert : de dos, la jambe qui frappe passait derrière le torse ---
    three = pack.model_clip("kit__combo_3", FPS)[1]
    n = count(three)
    ground = feet(three)
    dst = pack.world(three, three)
    kick = max(("Left", "Right"), key=lambda s: dst[M + s + "Foot"][int(0.18 * FPS), 1])
    out = (-1 if kick == "Left" else 1) * ramp(n, (0.02, 0), (0.14, 1), (0.34, 1), (0.46, 0))
    three = bend(three, "Hips", SPIN, 38 * out)
    three = bend(three, "Spine", SPIN, -26 * out)
    three = bend(three, kick + "UpLeg", SPIN, 30 * out)      # la cuisse part encore de côté : le pied sort de la silhouette
    stay = "Right" if kick == "Left" else "Left"
    sign, w = (1 if kick == "Left" else -1), ramp(n, (0.05, 0), (0.15, 1), (0.30, 1), (0.44, 0))
    three = bend(three, "Hips", ROLL, -sign * 10 * w)
    way = np.stack([sign * ramp(n, (0.12, 0.62), (0.34, 0.40)), ramp(n, (0.12, 0.76), (0.34, 0.86)), ramp(n, (0.12, 0.10), (0.20, 0.30), (0.34, 0.14))], 1)
    three = point(point(three, kick + "UpLeg", kick + "Leg", way, 0.9 * w), kick + "Leg", kick + "Foot", way, 0.9 * w)      # la jambe vise l'ennemi, décalée du torse
    three = hand(three, stay, np.stack([ramp(n, (0.1, 60), (0.2, 72), (0.4, 62)), ramp(n, (0.1, 8), (0.2, -12), (0.4, 0)), ramp(n, (0.1, 4), (0.2, 14), (0.4, 0))], 1), w)
    three = hand(three, kick, (40, -34, -28), w)
    three = pack.reach(three, {stay: ground[stay]})
    k.keep("kit__combo_3", "coup 3 du modèle, jambe vers la cible, bras opposé écarté", three, impact=0.1794, how="fixe")

    # --- frappe après l'esquive : coup de pied sauté, jambe droite tendue vers la cible en diagonale ; le jeu avance le corps, les pieds ne touchent qu'à la fin ---
    hit_at, n = 0.1794, int(round(0.60 * FPS)) + 1      # impact du geste du modèle ; le jeu entre 0,05 s avant
    fly = still(n)
    stood = feet(fly)
    up = ramp(n, (0.090, 0.5), (0.140, 1), (0.330, 1), (0.450, 0))
    fly = shift(fly, y=14 * up, z=ramp(n, (0.090, -4), (0.140, 16), (0.220, 24), (0.330, 12), (0.420, -14), (0.550, 0)))
    fly = bend(fly, "Hips", SPIN, 34 * up)
    fly = bend(fly, "Hips", SIDE, -16 * up)
    fly = bend(fly, "Hips", ROLL, 20 * up)
    fly = bend(fly, "Head", SPIN, -22 * up)
    fly = bend(fly, "Head", ROLL, -12 * up)
    way = lambda *stops: np.stack([ramp(n, *[(t, p[i]) for t, p in stops]) for i in range(3)], 1)
    out = hit_at - 0.012
    fly = point(fly, "RightUpLeg", "RightLeg", way((0.100, (-0.45, 0.70, 0.0)), (out, (-0.66, 0.74, 0.20)), (0.290, (-0.66, 0.74, 0.16)), (0.370, (-0.35, 0.70, -0.50))), up)
    fly = point(fly, "RightLeg", "RightFoot", way((0.100, (0.05, 0.05, -1.0)), (out, (-0.66, 0.74, 0.22)), (0.290, (-0.66, 0.74, 0.14)), (0.370, (-0.10, -0.30, -0.95))), up)
    fly = point(fly, "RightFoot", "RightToeBase", (-0.35, 0.45, 0.82), 0.8 * up)
    fly = point(fly, "LeftUpLeg", "LeftLeg", (0.20, 0.62, -0.72), up)
    fly = point(fly, "LeftLeg", "LeftFoot", (0.05, -0.90, -0.35), up)
    fly = hand(fly, "Right", way((0.090, (40, 20, -20)), (out, (30, -42, -30)), (0.330, (32, -36, -26))), up)
    fly = hand(fly, "Left", way((0.090, (40, -10, 0)), (out, (48, 22, 30)), (0.330, (52, 10, 24))), up)
    own, w = feet(fly), ramp(n, (0.330, 0), (0.440, 1))[:, None]
    fly = pack.reach(fly, {s: own[s] * (1 - w) + stood[s] * w for s in stood})
    k.keep("kit__dash_attack", "attente de Demain-9 lancée en coup de pied sauté, jambe droite tendue trois images", fly, impact=hit_at, how="fixe", feet=False)

    # --- pas d'ultime : celui du modèle, puis elle reste ramassée, prête à repartir ; le jeu relance le pas avant la fin ---
    step = pack.model_clip("kit__ult_step", FPS)[1]
    m, n = count(step), int(round(0.95 * FPS)) + 1
    step = {b: np.concatenate([v, np.repeat(v[-1:], n - m, 0)]) for b, v in step.items()}
    grounded = feet(step)
    coil = ramp(n, (0.16, 0), (0.42, 1), (0.60, 1), (0.84, 0))
    step = shift(step, y=-5 * coil, z=-9 * coil)
    step = bend(step, "Hips", SPIN, 12 * coil)
    step = bend(step, "Spine1", SPIN, 20 * coil)
    step = bend(step, "Head", SPIN, -28 * coil)
    step = hand(step, "Right", (50, -32, -18), coil)
    step = hand(step, "Left", (38, 30, -12), coil)
    k.keep("kit__ult_step", "pas d'ultime du modèle, puis ramassée comme un ressort jusqu'au pas suivant", settle(pack.reach(step, grounded), 0.62), impact=0.0667, how="fixe", feet=False)

    # --- coups reçus : pieds de l'attente plantés ; le jeu entre à 0,05 s (léger) et 0,08 s (lourd) ---
    n = int(round(0.3333 * FPS)) + 1
    base = still(n)
    ground = feet(base)
    jolt = part(k.take("HitReact_Front", "greystone"), [(0, 0.08), (0.05, 0.19), (0.12, 0.25), (0.33, 0.60)])
    hit = upper(base, {b: v[:n] for b, v in jolt.items()}, ramp(n, (0, 0.5), (0.05, 1), (0.14, 1), (0.33, 0)))
    hit = shift(hit, y=-ramp(n, (0, 3), (0.05, 12), (0.11, 11), (0.23, -4), (0.33, 0)), z=-ramp(n, (0, 2), (0.06, 12), (0.14, 10), (0.33, 0)))
    hit = bend(hit, "Hips", SIDE, -ramp(n, (0, 3), (0.05, 10), (0.11, 9), (0.23, -7), (0.33, 0)))
    hit = bend(hit, "Spine1", SIDE, -ramp(n, (0, 1), (0.05, 2), (0.11, 2), (0.23, -8), (0.33, 0)))
    hit = bend(hit, "Spine1", SPIN, ramp(n, (0, 4), (0.05, 14), (0.11, 12), (0.33, 0)))
    hit = bend(hit, "Neck", SIDE, ramp(n, (0, 0), (0.05, 12), (0.11, 12), (0.33, 0)))
    k.keep("kit__hit_front", "Greystone HitReact_Front sur les pieds de l'attente, épaule arrachée en arrière", pack.reach(hit, ground))

    n = int(round(0.70 * FPS)) + 1
    base = still(n)
    ground = feet(base)
    t = np.arange(n) / FPS
    hop = lambda start, span: np.sin(np.pi * np.clip((t - start) / span, 0, 1))
    back = ramp(n, (0.03, 0), (0.15, 36), (0.44, 36), (0.62, 0))
    ground["Right"] = ground["Right"] + np.stack([0 * back, -back, 9 * hop(0.03, 0.12) + 7 * hop(0.44, 0.18)], 1)
    thrown = {b: np.repeat(v, n, 0) for b, v in sample(k.take("Steel_KnockBack_Bwd", "steel"), [0.3]).items()}
    big = upper(base, thrown, ramp(n, (0, 0.35), (0.06, 1), (0.22, 1), (0.44, 0)))
    big = shift(big, y=-ramp(n, (0, 6), (0.07, 20), (0.20, 26), (0.44, 6), (0.70, 0)), z=-ramp(n, (0, 2), (0.10, 12), (0.24, 18), (0.46, 12), (0.70, 0)))
    big = bend(big, "Hips", SIDE, -ramp(n, (0, 6), (0.07, 20), (0.20, 17), (0.42, -16), (0.70, 0)))
    big = bend(big, "Hips", SPIN, ramp(n, (0, 4), (0.07, 16), (0.22, 16), (0.44, 0)))
    big = bend(big, "Spine1", SIDE, ramp(n, (0, 0), (0.07, 8), (0.22, 10), (0.44, 10), (0.70, 0)))
    big = bend(big, "Spine1", SPIN, ramp(n, (0, 4), (0.07, 16), (0.22, 14), (0.44, 0)))
    big = bend(big, "Neck", SIDE, ramp(n, (0, 0), (0.07, 24), (0.24, 24), (0.50, 0)))
    k.keep("kit__hit_heavy", "Steel KnockBack_Bwd sur des pieds qui reculent d'un pas, puis le corps retombe vers l'avant", settle(pack.reach(big, ground), 0.50))

    # --- mort : arrachée du sol, retournée en l'air, elle roule et s'immobilise sur le flanc ; la poitrine retombe, puis plus rien ---
    blow = part(k.take("Death", "greystone"), [(0, 0.03), (0.50, 0.50), (0.75, 0.72), (1.35, 1.20), (2.40, 1.20)])
    n = count(blow)
    blow = {b: between(np.repeat(still(1)[b], n, 0), v, ramp(n, (0, 0), (0.10, 1))) for b, v in blow.items()}
    blow = bend(blow, "Spine1", SIDE, ramp(n, (1.25, 0), (1.45, 5), (1.75, -3), (2.10, 0)))
    blow = bend(blow, "Head", SIDE, ramp(n, (1.25, 0), (1.55, 9), (1.95, 6)))
    dst = pack.world(blow, blow)
    under = np.min([dst[b][:, 2] - (9 if "Hips" in b or "Spine" in b or "Head" in b else 4) for b in dst if b.startswith(M)], 0)
    print("mort : os le plus bas sous sa marge", round(float(under.min()), 1), "cm")
    blow = shift(blow, z=np.convolve(np.pad(np.maximum(-under, 0), 4, "edge"), np.ones(9) / 9, "valid"))
    k.keep("Death01", "Greystone Death sur Demain-9 : projetée, retournée en l'air, couchée sur le flanc", blow, feet=False)

    calm = pack.world(*(sample(rest, [0.0]),) * 2)
    for name in ("kit__hit_front", "kit__hit_heavy", "kit__dive_land", "kit__dash_attack", "kit__ult_step"):
        joins[name + " (fin) vers attente"] = gaps(k.at(name, k.report[name]["duree_s"])[1], 0, calm, 0)
    for info in k.report.values():
        for gone in ("lame_sous_le_sol_cm", "pointe_max_m_s", "coup", "impact_vitesse_max_s"):
            info.pop(gone, None)
    with open(notes, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"gestes": k.report, "raccords_cm": joins}, handle, ensure_ascii=False, indent=1)
    with open(out_json, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"_doc": "Gestes de Demain-9 repris de Greystone, Gideon, Kwang et Steel (tools/heros/gestes_demain9.py) : boucles. Les clips restent sur le PC (licence).",
                   "clips": k.table}, handle, ensure_ascii=False, indent=1)
        handle.write("\n")
    for name, v in k.report.items():
        print("{:20}{:6.3f} s  pied {}  secousse {}  boucle {} {}".format(name, v["duree_s"], v["pied_le_plus_bas_cm"], v["secousse_main_cm"], v.get("raccord_boucle_cm", "-"), v.get("tour_source_deg", "")))
    for name, v in joins.items():
        print(name, v)


if __name__ == "__main__":
    bake(*sys.argv[1:4])
