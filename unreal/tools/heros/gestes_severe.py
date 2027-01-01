"""Gestes de Sévère, pris à Gideon et, pour l’ultime, à la Comtesse (Paragon) : composition et cuisson, en Python ordinaire.

  BS_HEROS_GLB=<chr_severe_tripo_jeu.glb> python gestes_severe.py <BS_Packs/Saved/reciblage/severe> <clips_severe.json> <chiffres.json>
Écrit cuit/<geste>.json (repris par recibler_packs.py > cuire). Mêmes noms, durées et instants d'impact que les gestes du modèle.
Le héros flotte : le jeu porte le corps à 22 cm du sol, les jambes pendent et vivent, jamais de pied posé.
Repère : composant d'Unreal, cm, face à +Y, gauche +X. Aucun geste de pack n'entre dans le dépôt (licence Unreal).
"""
import json
import sys

import numpy as np

from controler_packs import FPS, M, Kitchen, between, carry, gaps, inv, join, lean, mul, part, ramp, sample, smooth_signs, turn, unit

LEGS = [M + s + b for s in ("Left", "Right") for b in ("UpLeg", "Leg", "Foot", "ToeBase")]
ARMS = ["Shoulder", "Arm", "ForeArm", "Hand"] + ["Hand{}{}".format(f, k) for f in ("Thumb", "Index", "Middle", "Ring", "Pinky") for k in (1, 2, 3)]
HIPS, SIDE, SPIN, ROLL = M + "Hips", (-1, 0, 0), (0, 0, 1), (0, 1, 0)      # SIDE : degrés positifs = vers l'avant
FLOAT_Z = 117.0                                                            # hauteur du bassin quand il flotte


def bake(folder, out_json, notes):
    k = Kitchen(folder, "gideon")
    pack, take, joins = k.pack, k.take, {}
    count = lambda tracks: len(tracks[HIPS])
    clock = lambda tracks: np.arange(count(tracks)) / FPS

    def bend(tracks, bone, axis, deg):
        return lean(pack, tracks, M + bone, axis, deg)

    def life(tracks, period, amount=1.0, legs=1.0):
        """Corps suspendu : bassin qui dérive, buste qui contre-balance, genoux qui respirent l'un après l'autre (boucle de `period` s)."""
        a = 2 * np.pi * clock(tracks) / period
        tracks = {b: v.copy() for b, v in tracks.items()}
        tracks[HIPS][:, :3] += amount * np.stack([2.4 * np.sin(a), 1.6 * np.sin(2 * a + 0.6), 1.8 * np.sin(2 * a)], 1)
        tracks = bend(tracks, "Hips", ROLL, amount * 2.5 * np.sin(a))
        tracks = bend(tracks, "Hips", SPIN, amount * 4.0 * np.sin(a + 0.9))
        tracks = bend(tracks, "Spine", ROLL, -amount * 3.0 * np.sin(a - 0.3))
        tracks = bend(tracks, "Spine1", SIDE, amount * (1.5 + 2.6 * np.sin(2 * a - 0.8)))
        tracks = bend(tracks, "Spine2", SPIN, -amount * 4.5 * np.sin(a + 0.5))
        for side, shift in (("Left", 0.0), ("Right", 2.1)):
            tracks = bend(tracks, side + "UpLeg", SIDE, -legs * 5.0 * np.sin(a + shift))
            tracks = bend(tracks, side + "Leg", SIDE, legs * 9.0 * np.sin(a + shift - 0.7))
        return tracks

    def hands(tracks, left=None, right=None, w=1.0):
        """Mains amenées hors de la robe, à `goal` compté depuis le haut du buste (x vers l'extérieur, y avant, z haut)."""
        for side, goal in (("Left", left), ("Right", right)):
            if goal is not None:
                sign = 1 if side == "Left" else -1
                dst = pack.world(tracks, tracks)
                tracks = carry(pack, tracks, side, dst[M + "Spine2"][:, :3] + np.asarray(goal, float) * [sign, 1, 1], (sign * 0.6, -0.5, -0.8), np.broadcast_to(w, count(tracks)))
        return tracks

    def shift_y(tracks, y):
        tracks = {b: v.copy() for b, v in tracks.items()}
        tracks[HIPS][:, 1] += y
        return tracks

    hover = take("TravelMode_Hover_Idle")
    t = np.arange(4 * FPS + 1) / FPS
    a = 2 * np.pi * t / 4.0
    idle = sample(hover, t, True)
    idle[HIPS][:, :2] -= idle[HIPS][:, :2].mean(0)
    drift = sample(take("TravelMode_Hover_Fwd"), t, True)      # jambes suspendues, pointes vers le bas
    for bone in LEGS:
        idle[bone] = between(idle[bone], drift[bone], 0.65)
    idle = life(idle, 4.0)
    idle = hands(idle, np.stack([38 + 2 * np.sin(a), -6 + 3 * np.sin(a + 1), -50 + 3 * np.sin(a - 0.5)], 1),
                 np.stack([54 + 2 * np.sin(a + 2), 20 + 3 * np.sin(a), 4 + 4 * np.sin(a + 0.8)], 1))      # une main basse, l'autre tient la flamme : les deux bras levés sont gardés pour l'ultime
    k.keep("banque__Spell_Simple_Idle_Loop", "Gideon TravelMode_Hover_Idle, corps suspendu, une main basse, l'autre ouverte", idle, loop=True, feet=False)
    rest = (4.0, idle)

    run = sample(take("TravelMode_Hover_Fwd"), t, True)
    run[HIPS][:, :2] -= run[HIPS][:, :2].mean(0)
    run = life(run, 4.0, 1.1, 0.6)
    run = bend(bend(run, "Hips", ROLL, 5.0 * np.sin(2 * a)), "Spine1", ROLL, -3.0 * np.sin(2 * a - 0.7))      # elle tangue, les mains suivent en retard
    for side, deg in (("Left", 9), ("Right", 12)):      # jambes ramenées sous le corps : la robe ne s'ouvre plus sur elles
        run = bend(run, side + "UpLeg", SIDE, -deg)
    run = bend(run, "Hips", SIDE, 9.0)
    run = bend(run, "Head", SIDE, -8.0)
    run = hands(run, np.stack([62 + 5 * np.sin(2 * a - 1.2), -16 + 6 * np.sin(a + 1), -22 + 9 * np.sin(2 * a - 1.2)], 1), np.stack([62 - 5 * np.sin(2 * a - 1.2), -10 + 6 * np.sin(a), -14 - 9 * np.sin(2 * a - 1.2)], 1))
    k.keep("Float", "Gideon TravelMode_Hover_Fwd, penché de 9°, bras en sillage", run, loop=True, feet=False)

    def cut(name, stops, legs=0.55, rise=0.6, low=-24, high=26, hero=None):
        """Morceau de Gideon remis en vol : bassin ramené au-dessus du point du héros, jambes rendues au vide pour la part `legs`."""
        tracks = part(k.take(name, hero) if hero else take(name), stops)
        hang = sample(rest, clock(tracks), True)
        w = np.broadcast_to(legs, count(tracks))
        for bone in LEGS:
            tracks[bone] = between(tracks[bone], hang[bone], w)
        z = tracks[HIPS][:, 2]
        tracks[HIPS][:, 0:2] *= 0.6
        tracks[HIPS][:, 2] = FLOAT_Z + np.clip((z - 104) * rise, low, high)
        return tracks

    def settle(tracks, begin, fresh=0.0):
        """Retour à l'attente entre `begin` et la fin ; fresh : fondu d'entrée depuis l'attente (s)."""
        n, end = count(tracks), clock(tracks)[-1]
        calm = sample(rest, clock(tracks) - end, True)
        w = ramp(n, (begin, 0), (end, 1))
        return {b: between(v, calm[b], w) for b, v in tracks.items()}

    def upright(tracks, w):
        """Le buste ne s'abat plus à l'horizontale : tête et épaules restent lisibles de dos, la robe ne se retourne pas."""
        for bone, deg in (("Hips", 10), ("Spine", 22), ("Spine1", 16)):
            tracks = bend(tracks, bone, SIDE, -deg * w)
        return bend(tracks, "Neck", SIDE, -12 * w)

    def calm_hips(tracks, w, away=0.35):
        """Bassin moins tourné et moins déporté : le tissu du jeu suit le bassin, un tour brusque jette la robe de côté."""
        calm = sample(rest, clock(tracks), True)
        tracks = {b: v.copy() for b, v in tracks.items()}
        whole = between(tracks[HIPS], calm[HIPS], w)
        tracks[HIPS] = np.concatenate([tracks[HIPS][:, :3] * [away, 1, 1], whole[:, 3:]], 1)
        return tracks

    # --- combos : droite, gauche, puis les deux bras ---
    one = cut("Primary_Attack_C_Medium", [(0, 0.055), (0.05, 0.105), (0.102, 0.165), (0.20, 0.23), (0.42, 0.36), (0.68, 0.70)])
    n = count(one)
    # deux diagonales opposées : ici d'en haut à gauche vers le bas à droite, tout le corps tourne à droite ; bassin, épaule, puis poignet
    def sweep(tracks, way, x, y, z, tilt=1.0, rest_hand=(32, 16, -46), lead="right", at=(0.04, 0.10, 0.17, 0.32)):
        tracks = bend(tracks, "Hips", SPIN, way * ramp(n, (0, -14), (0.045, -16), (0.10, 8), (0.17, 22), (0.28, 20), (0.54, 0)))
        tracks = bend(tracks, "Hips", ROLL, -way * tilt * ramp(n, (0.04, 0), (0.18, 9), (0.28, 8), (0.52, 0)))
        tracks = bend(tracks, "Spine1", SPIN, way * ramp(n, (0, -24), (0.045, -28), (0.10, 12), (0.18, 38), (0.29, 32), (0.56, 0)))
        tracks = bend(tracks, "Spine1", ROLL, -way * tilt * ramp(n, (0.05, 0), (0.20, 12), (0.29, 10), (0.54, 0)))
        tracks = bend(tracks, "Head", SPIN, -way * ramp(n, (0, -24), (0.045, -26), (0.10, 12), (0.18, 34), (0.29, 30), (0.56, 0)))
        keys = lambda v: ramp(n, *zip(at, v))
        tracks = hands(tracks, **{lead: np.stack([keys(x), keys(y), keys(z)], 1)}, w=ramp(n, (0, 0.6), (0.04, 1), (0.28, 1), (0.54, 0)))
        # l'autre bras reste au corps : une seule manche part, le coup ne se lit plus comme une croix
        return hands(tracks, **{"left" if lead == "right" else "right": rest_hand}, w=ramp(n, (0, 0.5), (0.05, 1), (0.28, 1), (0.54, 0)))
    one = sweep(one, 1, (-34, 62, 88, 78), (40, 44, 0, -14), (50, 22, -10, -34), tilt=1.5)
    one = bend(one, "RightHand", SPIN, ramp(n, (0.03, 0), (0.08, -28), (0.20, 34), (0.45, 0)))
    k.keep("kit__combo_1", "Gideon Primary_Attack_C, revers de la main droite", settle(one, 0.26), impact=0.102, how="fixe", feet=False)

    two = cut("Cast", [(0, 0.04), (0.05, 0.10), (0.102, 0.165), (0.20, 0.22), (0.40, 0.40), (0.68, 0.70)])
    n = count(two)
    two = sweep(two, -1, (-30, 58, 78, 72), (42, 46, 4, -8), (-44, 6, 44, 52), lead="left", rest_hand=(34, 10, -48))
    two = bend(two, "LeftHand", ROLL, - ramp(n, (0.03, 0), (0.08, -28), (0.20, 34), (0.45, 0)))
    k.keep("kit__combo_2", "Gideon Cast, revers de la main gauche, du bas à droite vers le haut à gauche", settle(two, 0.26), impact=0.102, how="fixe", feet=False)

    three = cut("Cosmic_Rift", [(0, 0.34), (0.12, 0.44), (0.24, 0.575), (0.333, 0.69), (0.46, 0.78), (0.80, 1.15)], legs=0.45)
    n = count(three)
    three = calm_hips(three, 0.6)
    def chop(x, y, z):
        keys = lambda v: ramp(n, *zip((0.24, 0.29, 0.345, 0.42, 0.60), v))
        return np.stack([keys(x), keys(y), keys(z)], 1)
    three = bend(three, "Hips", SIDE, ramp(n, (0, 0), (0.18, -10), (0.333, 2), (0.55, 0), (0.8, 0)))
    three = upright(three, ramp(n, (0.22, 0), (0.333, 1), (0.52, 1), (0.74, 0)))
    w = ramp(n, (0.16, 0), (0.26, 1), (0.58, 1), (0.80, 0))
    three = hands(three, right=chop((34, 36, 78, 74, 70), (-14, -6, 44, 22, 10), (66, 68, 14, -40, -34)), w=w)      # un seul bras au ciel, abattu comme une hache
    three = hands(three, left=chop((60, 64, 82, 84, 76), (22, 20, -22, -30, -18), (-20, -18, -14, -2, -10)), w=w)      # l'autre, resté bas, part en contrepoids
    follow = ramp(n, (0.16, 0), (0.28, -34), (0.345, 16), (0.43, 40), (0.58, 34), (0.80, 0))       # le buste s'arme à gauche, traverse, dépasse
    three = bend(bend(bend(three, "Hips", SPIN, 0.35 * follow), "Spine1", SPIN, 0.65 * follow), "Head", SPIN, -0.5 * follow)
    three = bend(three, "Spine1", SIDE, ramp(n, (0.30, 0), (0.40, 12), (0.80, 0)))
    k.keep("kit__combo_3", "Gideon Cosmic_Rift, bras droit au ciel puis abattu, gauche en contrepoids", settle(three, 0.62), impact=0.333, how="fixe", feet=False)

    # --- charge : le jeu échange les deux bras de ce geste (presentation.json > charge_pose.mirror_arms), on les échange donc d'avance ---
    t2 = np.arange(2 * FPS + 1) / FPS
    b2 = 2 * np.pi * t2 / 2.0
    load_up = sample(take("RMB_Cast"), 0.27 + 0.06 * np.sin(b2))
    hang = sample(rest, t2 * 2, True)
    for bone in LEGS:
        load_up[bone] = between(load_up[bone], hang[bone], 0.5)
    load_up[HIPS][:, :2] *= 0.6
    load_up[HIPS][:, 2] = FLOAT_Z - 4
    load_up = life(load_up, 2.0, 0.7)
    load_up = hands(load_up, left=np.stack([44 + 2 * np.sin(b2), -8 + 3 * np.sin(b2 + 1), 50 + 3 * np.sin(2 * b2)], 1), right=np.stack([54 + 0 * b2, 30 + 3 * np.sin(b2), -10 + 3 * np.sin(b2 + 1)], 1))
    charge = {b: v.copy() for b, v in load_up.items()}
    k.keep("banque__Incantation", "Gideon RMB_Cast, 0,21 à 0,33 s, main gauche levée (bras échangés d'avance)", swap_arms(pack, load_up), loop=True, feet=False)
    k.save("film", "charge_vue", {"source": "la charge telle que le jeu la montre", "duree_s": 2.0}, charge)

    throw = cut("RMB_Cast", [(0, 0.33), (0.15, 0.40), (0.24, 0.50), (0.3015, 0.565), (0.40, 0.66), (0.67, 0.80)])
    first = {b: v[:1] for b, v in charge.items()}
    n = count(throw)
    w = ramp(n, (0, 0), (0.20, 1))
    throw = {b: between(np.repeat(first[b], n, 0), v, w) for b, v in throw.items()}
    throw = bend(throw, "Spine", SIDE, ramp(n, (0, 0), (0.14, -10), (0.3015, 20), (0.45, 14), (0.67, 0)))
    # le jeu ouvre le clip sur l'impact : bras projeté vers la cible, assez loin du corps pour se lire de dos
    throw = hands(throw, left=np.stack([ramp(n, (0.28, 82), (0.40, 74), (0.56, 80)), ramp(n, (0.28, 30), (0.40, 44), (0.56, 18)), ramp(n, (0.28, 34), (0.40, 8), (0.56, 2))], 1), right=np.stack([ramp(n, (0.28, 54), (0.44, 60)), ramp(n, (0.28, -14), (0.44, -24)), ramp(n, (0.28, -38), (0.44, -32))], 1), w=ramp(n, (0.20, 0), (0.28, 1), (0.50, 1), (0.66, 0)))
    under = pack.world(*({b: np.repeat(v, n, 0) for b, v in first.items()},) * 2)      # le jeu ouvre le clip sur l'impact, sans fondu : les pieds restent où la charge les tenait
    own, w = pack.world(throw, throw), ramp(n, (0, 1), (0.42, 1), (0.67, 0))[:, None]
    throw = pack.reach(throw, {s: own[M + s + "Foot"][:, :3] * (1 - w) + under[M + s + "Foot"][:, :3] * w for s in ("Left", "Right")})
    k.keep("kit__charge_release", "Gideon RMB_Cast, la main levée s'abat", settle(throw, 0.50), impact=0.3015, how="fixe", feet=False)

    # --- compétence, frappe de dash, saut annulé ---
    burst = cut("Burden", [(0, 0.855), (0.06, 0.92), (0.135, 0.985), (0.22, 1.03), (0.54, 1.033)], legs=0.0, rise=0.25)
    n = count(burst)
    flare = np.stack([ramp(n, (0.075, 78), (0.16, 92), (0.36, 84)), ramp(n, (0.075, 26), (0.16, -10), (0.36, 2)), ramp(n, (0.075, -6), (0.16, 12), (0.36, 4))], 1)
    burst = hands(burst, left=flare + [0, 0, -14], right=flare + [0, 0, 6], w=ramp(n, (0, 0.4), (0.075, 1), (0.34, 1), (0.5, 0)))      # le jeu entre à 0,085 s, l'effet est déjà parti : les bras aussi
    k.keep("kit__skill", "Gideon Burden, fin du tour, bras ouverts d'un coup", settle(burst, 0.30), impact=0.135, how="fixe", feet=False)

    lunge = cut("Primary_Attack_B_Medium", [(0, 0.03), (0.09, 0.09), (0.164, 0.155), (0.26, 0.22), (0.46, 0.40)])
    n = count(lunge)
    lunge = bend(lunge, "Hips", SIDE, ramp(n, (0, 24), (0.164, 20), (0.46, 0)))
    lunge = hands(lunge, right=(66, 42, 24), left=(76, -24, -2), w=ramp(n, (0.08, 0), (0.16, 1), (0.30, 1), (0.44, 0)))
    k.keep("kit__dash_attack", "Gideon Primary_Attack_B, lancé en avant", settle(lunge, 0.28), impact=0.164, how="fixe", feet=False)

    ember = cut("Torn_Space", [(0, 0.0), (0.10, 0.08), (0.20, 0.20), (0.40, 0.33), (0.70, 0.62)], legs=0.1, rise=0.35)
    n = count(ember)
    ember = hands(ember, left=(68, 2, 52), right=(80, -6, 2), w=ramp(n, (0.05, 0), (0.16, 1), (0.42, 1), (0.66, 0)))
    k.keep("kit__ember_rise", "Gideon Torn_Space, envol, main gauche levée", settle(ember, 0.45), impact=0.2, how="fixe", feet=False)

    # --- ultime : ramassé, montée en tournant, bras ouverts, puis tout s'abat ---
    gather = cut("Blackhole_Start", [(0, 0.22), (0.20, 0.50), (0.36, 0.76), (0.80, 1.72)], legs=0.2, rise=0.5, low=-34, high=22)
    n = count(gather)
    # un tour complet, lancé pendant la montée et fini à 0,58 s : elle est de dos quand le jeu passe au coup (vers 0,67 s)
    dst = pack.world(gather, gather)
    left = dst[M + "LeftUpLeg"][:, :2] - dst[M + "RightUpLeg"][:, :2]
    yaw = np.degrees(np.unwrap(np.arctan2(left[:, 1], left[:, 0])))
    sense = np.sign(yaw[-1] - yaw[0]) or 1.0
    gather = bend(gather, "Hips", SPIN, sense * ramp(n, (0, 0), (0.16, -30), (0.58, 360)) - yaw)
    gather = hands(gather, left=np.stack([ramp(n, (0.40, 50), (0.60, 84)), ramp(n, (0.40, 20), (0.60, -2)), ramp(n, (0.40, 0), (0.60, 50))], 1), right=np.stack([ramp(n, (0.40, 50), (0.62, 84)), ramp(n, (0.40, 20), (0.62, -2)), ramp(n, (0.40, 0), (0.62, 50))], 1), w=ramp(n, (0.36, 0), (0.52, 1)))
    k.keep("kit__ult_windup", "Gideon Blackhole_Start, ramassé puis montée en vrille", gather, feet=False)
    # Ability_RMB de la Comtesse : bras au ciel, puis tout le corps s'abat et se replie ; il remonte ensuite en s'ouvrant
    fall = cut("Ability_RMB", [(0, 0.42), (0.09, 0.56), (0.20, 0.66), (0.34, 0.78), (0.79, 1.20)], legs=0.3, rise=0.8, low=-46, hero="countess")
    n = count(fall)
    top = {b: v[int(0.67 * FPS)][None] for b, v in gather.items()}
    fall = {b: between(np.repeat(top[b], n, 0), v, ramp(n, (0, 0), (0.09, 1))) for b, v in fall.items()}
    fall = calm_hips(fall, ramp(n, (0, 0), (0.12, 0.5)))
    fall = bend(fall, "Neck", SIDE, -ramp(n, (0.05, 0), (0.12, 14), (0.40, 10), (0.70, 0)))      # le visage reste vers la cible
    fall = shift_y(fall, ramp(n, (0.04, 0), (0.12, 18), (0.28, 12), (0.45, -6), (0.75, 0)))
    def spread(late):
        """Bras du ciel jusqu'en bas, loin du corps (la robe les cacherait), puis ils remontent à moitié."""
        keys = lambda *v: ramp(n, *zip((0, 0.05 + late, 0.10 + late, 0.20 + late, 0.36 + late, 0.70), v))
        return np.stack([keys(84, 96, 88, 78, 82, 66), keys(-2, 24, 26, 2, -8, 12), keys(50, 34, -18, -34, -6, 4)], 1)
    fall = hands(fall, left=spread(0.0), right=spread(0.025), w=ramp(n, (0, 1), (0.42, 1), (0.72, 0)))
    k.keep("kit__ultimate", "Comtesse Ability_RMB, bras du ciel au sol, corps replié, puis remontée", settle(fall, 0.50), feet=False)
    joins["élan de l'ultime vers ultime"] = gaps(k.at("kit__ult_windup", 0.67)[1], 0, k.at("kit__ultimate", 0)[1], 0)

    # --- plongée : elle reste en l'air et jette le coup vers le sol ---
    cast = cut("portal_blast_fast", [(0, 0.12), (0.16, 0.20), (0.25, 0.27), (0.3015, 0.315), (0.40, 0.36), (0.67, 0.60)], legs=0.25)
    n = count(cast)
    cast = bend(cast, "Hips", SPIN, ramp(n, (0.20, 0), (0.30, 22), (0.45, 22), (0.67, 0)))
    cast = hands(cast, left=(76, 30, -12), right=(78, -14, 32), w=ramp(n, (0.22, 0), (0.30, 1), (0.42, 1), (0.64, 0)))
    k.keep("kit__plunge", "Gideon portal_blast_fast, main gauche jetée vers le sol", settle(cast, 0.44), impact=0.3015, how="fixe", feet=False)

    # --- déplacements ---
    def flight(span, start=0.0):
        n = int(round(span * FPS)) + 1
        return n, sample((4.0, run), start + np.arange(n) / FPS, True), sample(rest, np.arange(n) / FPS - (0 if start == 0 else span), True)

    n, moving, still = flight(0.38)
    dash = bend(moving, "Hips", SIDE, ramp(n, (0, 4), (0.07, 20), (0.22, 18), (0.38, 0)))
    dash = bend(dash, "Head", SIDE, ramp(n, (0, 0), (0.07, -14), (0.22, -12), (0.38, 0)))
    for side, deg in (("Left", 14), ("Right", 4)):
        dash = bend(dash, side + "UpLeg", SIDE, ramp(n, (0, 0), (0.08, deg), (0.22, deg), (0.38, 0)))
        dash = bend(dash, side + "Leg", SIDE, ramp(n, (0, 0), (0.08, 0.9 * deg), (0.22, 0.9 * deg), (0.38, 0)))
    dash = hands(dash, left=(56, -40, -4), right=(56, -40, 4), w=ramp(n, (0, 0.2), (0.07, 1), (0.24, 1), (0.38, 0)))
    dash[HIPS][:, 2] -= ramp(n, (0, 0), (0.07, 10), (0.22, 8), (0.38, 0))
    k.keep("kit__dash", "Gideon TravelMode_Hover_Fwd, lancé en avant, bras en arrière", dash, feet=False)

    n, moving, still = flight(0.30)
    go = {b: between(still[b], moving[b], ramp(n, (0, 0), (0.25, 1))) for b in moving}
    go = bend(go, "Hips", SIDE, ramp(n, (0, 0), (0.10, 12), (0.25, 0)))
    k.keep("kit__run_start", "de l'attente au vol, buste jeté en avant", go, feet=False)
    joins["départ (0,27) vers vol"] = gaps(k.at("kit__run_start", 0.27)[1], 0, k.at("Float", 0.27)[1], 0)
    n, moving, still = flight(0.36, 1e-6)
    stop = {b: between(moving[b], still[b], ramp(n, (0, 0), (0.30, 1))) for b in moving}
    stop = bend(stop, "Hips", SIDE, ramp(n, (0, 0), (0.12, -9), (0.36, 0)))
    for side, deg in (("Left", -5), ("Right", -6)):      # les jambes restent sous elle : le bassin recule seul, les pieds ne glissent pas
        stop = bend(stop, side + "UpLeg", SIDE, -ramp(n, (0, 0), (0.12, deg), (0.36, 0)))
    k.keep("kit__run_stop", "du vol à l'attente, buste retenu, jambes tenues sous le corps", stop, feet=False)

    # Trois poses : la montée en flèche (bras le long du sillage), le sommet ramassé bras ouverts, la chute, un bras en voilure
    def pose(name, second, n):
        tracks = {b: np.repeat(v, n, 0) for b, v in sample(take(name), [second]).items()}
        tracks[HIPS][:, :2] = 0
        tracks[HIPS][:, 2] = FLOAT_Z
        return tracks
    def legs(tracks, left, right):
        for side, (thigh, knee) in (("Left", left), ("Right", right)):
            tracks = bend(bend(tracks, side + "UpLeg", SIDE, thigh), side + "Leg", SIDE, knee)
        return tracks
    def with_legs(tracks, n):
        hang = sample(rest, np.zeros(n))
        return {b: hang[b] if b in LEGS else v for b, v in tracks.items()}
    def rising(n):
        up = legs(with_legs(pose("TravelMode_Hover_Fwd", 0.5, n), n), (-7, 10), (-3, 12))      # pointes sous la robe
        up = bend(bend(up, "Hips", SIDE, -6.0), "Spine1", SIDE, -8.0)
        return hands(up, left=(30, -30, -46), right=(30, -30, -46))
    def summit(n):
        up = legs(with_legs(pose("CosmicRift", 0.5, n), n), (-36, 42), (-32, 22))
        return hands(bend(up, "Hips", SPIN, -14.0), left=(66, 4, 8), right=(66, 10, -2))
    def falling(n):
        up = legs(with_legs(pose("CosmicRift", 0.5, n), n), (-16, 8), (-12, 8))
        up = bend(bend(up, "Hips", SIDE, 10.0), "Head", SIDE, 8.0)
        return hands(up, left=(66, -12, 24), right=(52, 14, -36))      # un bras en voilure, l'autre bas vers le sol

    n = int(round(0.5333 * FPS)) + 1
    begin = sample(rest, np.arange(n) / FPS, True)
    up, peak, down = rising(n), summit(n), falling(n)
    leap = {b: between(between(between(begin[b], up[b], ramp(n, (0, 0), (0.10, 1))), peak[b], ramp(n, (0.20, 0), (0.36, 1))), down[b], ramp(n, (0.44, 0), (0.70, 1))) for b in begin}
    leap[HIPS][:, 2] += ramp(n, (0, -8), (0.10, 5), (0.30, 0))
    k.keep("kit__jump_start", "Gideon : montée en flèche (TravelMode_Hover_Fwd), puis sommet ramassé bras ouverts (CosmicRift)", leap, feet=False)
    # 6 s jouées une fois, sans boucle : la chute ne repasse jamais par le sommet
    n = 6 * FPS + 1
    air = {b: between(np.repeat(v[-1:], n, 0), falling(n)[b], ramp(n, (0, 0), (0.18, 1))) for b, v in leap.items()}
    sway = life(air, 1.9, 1.0, 1.2)
    w = ramp(n, (0, 0), (0.3, 1))
    air = {b: between(v, sway[b], w) for b, v in air.items()}
    k.keep("Hover", "Gideon CosmicRift, chute un bras en voilure, l'autre vers le sol", air, feet=False)
    joins["envol (fin) vers en l'air"] = gaps(k.at("kit__jump_start", 0.5333)[1], 0, k.at("Hover", 0)[1], 0)

    drop = cut("Torn_Space_Outro", [(0, 0.36), (0.12, 0.52), (0.24, 0.60), (0.54, 1.0)], legs=0.25, rise=0.55)
    n = count(drop)
    drop = {b: between(np.repeat(air[b][60:61], n, 0), v, ramp(n, (0, 0), (0.09, 1))) for b, v in drop.items()}
    k.keep("kit__land", "Gideon Torn_Space_Outro, genoux et bassin qui amortissent", settle(drop, 0.22), feet=False)

    # --- coups reçus et mort ---
    hit = cut("HitReact_Front", [(0, 0.03), (0.05, 0.10), (0.14, 0.18), (0.33, 0.40)], legs=0.35)
    n = count(hit)
    hit = bend(hit, "Hips", SIDE, -ramp(n, (0, 4), (0.05, 11), (0.09, 11), (0.21, -13), (0.33, 0)))
    hit = bend(hit, "Spine1", SIDE, -ramp(n, (0, 4), (0.05, 10), (0.10, 9), (0.23, -15), (0.33, 0)))
    hit = bend(hit, "Spine1", SPIN, ramp(n, (0, 6), (0.05, 24), (0.10, 22), (0.23, -8), (0.33, 0)))
    hit = bend(hit, "Hips", ROLL, ramp(n, (0, 3), (0.05, 9), (0.10, 8), (0.23, -3), (0.33, 0)))
    hit = bend(hit, "Neck", SIDE, -ramp(n, (0, 4), (0.05, 16), (0.10, 12), (0.23, -8), (0.33, 0)))
    hit = hands(hit, left=(62, 14, 14), right=(62, 22, 22), w=ramp(n, (0, 0.3), (0.05, 1), (0.10, 1), (0.24, 0)))
    hit[HIPS][:, 1] -= ramp(n, (0, 3), (0.05, 13), (0.09, 13), (0.21, -5), (0.33, 0))
    k.keep("kit__hit_front", "Gideon HitReact_Front, recul dès 0,05 s, puis petit dépassement vers l'avant", settle(hit, 0.09), feet=False)
    big = cut("Stun_Start", [(0, 0.08), (0.05, 0.22), (0.18, 0.34), (0.42, 0.46)], legs=0.2)
    n = count(big)
    for bone, axis, deg in (("Hips", SIDE, -8), ("Spine", SIDE, 4), ("Spine1", SIDE, 8), ("Neck", SIDE, 24), ("Head", SIDE, 12), ("Hips", ROLL, 10), ("Spine1", ROLL, 8), ("Hips", SPIN, 20), ("Spine1", SPIN, 36)):
        big = bend(big, bone, axis, deg * ramp(n, (0, 0.35), (0.05, 1), (0.17, 1), (0.33, -0.25 if axis == SIDE else 0), (0.43, 0)))
    for side, deg in (("Left", 34), ("Right", 20)):      # les jambes restent en arrière du coup : le corps se casse
        big = bend(big, side + "UpLeg", SIDE, -deg * ramp(n, (0, 0.2), (0.06, 1), (0.18, 1), (0.40, 0)))
    big = hands(big, left=(66, 20, 30), right=(66, 34, -6), w=ramp(n, (0, 0.3), (0.05, 1), (0.18, 1), (0.36, 0)))
    big[HIPS][:, 1] -= ramp(n, (0, 8), (0.05, 30), (0.17, 36), (0.43, 0))
    k.keep("kit__hit_heavy", "Gideon Stun_Start, corps plié en arrière dès 0,05 s", settle(big, 0.24), feet=False)

    # Trois temps : elle tournoie, tombe à genoux, puis bascule sur le dos en 0,35 s
    over = part(take("Death_Back"), [(0, 0.06), (0.25, 0.50), (0.48, 0.95)])
    kneel = part(take("Death_Fwd"), [(0, 0.60), (0.16, 0.74), (0.34, 0.84)])
    back = part(take("Death_Back"), [(0, 1.36), (0.14, 1.45), (0.34, 1.60), (0.60, 2.20), (0.90, 2.60), (1.56, 3.06)])
    over = join([(over, 0), (kneel, 0.20), (back, 0.26)])
    n = count(over)
    flat = ramp(n, (1.02, 0), (1.30, 1))       # les jambes suivent le corps au sol au lieu de rester levées
    for bone in LEGS:
        over[bone] = between(over[bone], np.repeat(over[bone][-1:], n, 0), flat)
    begin = sample(rest, clock(over), True)
    over = {b: between(begin[b], v, ramp(n, (0, 0), (0.16, 1))) for b, v in over.items()}
    k.keep("banque__Death01", "Gideon Death_Back et Death_Fwd, tournoie, tombe à genoux, puis sur le dos", over)

    for name in ("kit__combo_1", "kit__combo_2", "kit__combo_3", "kit__charge_release", "kit__skill", "kit__dash_attack", "kit__ember_rise", "kit__ultimate", "kit__plunge", "kit__run_stop", "kit__land", "kit__hit_front", "kit__hit_heavy"):
        joins[name + " (fin) vers attente"] = gaps(k.at(name, k.report[name]["duree_s"])[1], 0, k.at("banque__Spell_Simple_Idle_Loop", 0)[1], 0)
    # Mains vues de dos : écart de la main au plan médian, le plus grand entre l'impact et 0,2 s après
    for name, info in k.report.items():
        dst, at = k.poses[name], int(info.get("impact_s", 0) * FPS)
        side = lambda s: dst[M + s + "Hand"][at:at + 13, 0] - dst[HIPS][at:at + 13, 0]
        info["mains_ecart_cm"] = [round(float(side("Left").max()), 1), round(float(-side("Right").min()), 1)]
        info["bassin_course_cm"] = [round(float(v), 1) for v in np.ptp(dst[HIPS][:, :3], axis=0)]
        for gone in ("lame_sous_le_sol_cm", "pointe_max_m_s", "coup", "impact_vitesse_max_s"):
            info.pop(gone, None)
    with open(notes, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"gestes": k.report, "raccords_cm": joins}, handle, ensure_ascii=False, indent=1)
    with open(out_json, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"_doc": "Gestes de Sévère repris de Gideon (tools/heros/gestes_severe.py) : boucles et instants d'impact (s), les mêmes que ceux du modèle. Les clips restent sur le PC (licence).",
                   "clips": k.table}, handle, ensure_ascii=False, indent=1)
        handle.write("\n")
    for name, v in k.report.items():
        print("{:32}{:6.3f} s  impact {}  pied {}  secousse {}  mains {}  bassin {}  boucle {}".format(name, v["duree_s"], v.get("impact_s", "-"), v["pied_le_plus_bas_cm"], v["secousse_main_cm"], v["mains_ecart_cm"], v["bassin_course_cm"], v.get("raccord_boucle_cm", "-")))
    for name, v in joins.items():
        print(name, v)


def swap_arms(pack, tracks):
    """Échange les poses des deux bras dans un miroir, comme BSClipAnimInstance.cpp > MirrorArms (appliqué deux fois : rien)."""
    dst, out, turned = pack.world(tracks, tracks), dict(tracks), {}
    for side, other in (("Left", "Right"), ("Right", "Left")):
        for part_name in ARMS:
            bone, twin = M + side + part_name, M + other + part_name
            if bone not in tracks or twin not in tracks:
                continue
            spin = mul(dst[twin][:, 3:], inv(pack.ref[twin][3:])[None])
            wanted = unit(mul(spin * [1, -1, -1, 1], pack.ref[bone][3:][None]))       # reflet en travers du plan x = 0
            up = pack.parent[bone]
            keys = tracks[bone].copy()
            keys[:, 3:] = smooth_signs(mul(inv(turned.get(up, dst[up][:, 3:])), wanted))
            out[bone], turned[bone] = keys, wanted
    return out


if __name__ == "__main__":
    bake(*sys.argv[1:4])
