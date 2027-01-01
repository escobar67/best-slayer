"""Gestes du Faucheur, pris à Greystone (Paragon) : composition et cuisson, en Python ordinaire.

  BS_HEROS_GLB=<enm_faucheur_tripo_rig.glb> python gestes_faucheur.py <BS_Packs/Saved/reciblage/faucheur> <clips_faucheur.json> <chiffres.json>
Écrit cuit/<geste>.json (repris par recibler_packs.py > cuire). Les temps viennent du jeu et ne changent pas :
annonce 0,55 s (le jeu étire `attack_windup` dessus), fente à 14 m/s pendant les 0,2 s du début d'`attack`, reprise 0,7 s.
Repère : composant d'Unreal, cm, face à +Y, gauche +X. Aucun geste de pack n'entre dans le dépôt (licence Unreal).
"""
import json
import sys

import numpy as np

from controler_packs import FPS, M, Kitchen, between, gaps, inv, lean, mul, part, ramp, sample, smooth_signs

HIPS, SIDE, SPIN, ROLL = M + "Hips", (-1, 0, 0), (0, 0, 1), (0, 1, 0)
SPEED_MS = 4.0                                     # enemies.json > faucheur > speed


def bake(folder, out_json, notes):
    k = Kitchen(folder, "greystone")
    pack, take = k.pack, k.take
    count = lambda tracks: len(tracks[HIPS])
    bend = lambda tracks, bone, axis, deg: lean(pack, tracks, M + bone, axis, deg)

    def crouch(tracks, w=1.0):
        """Posture de prédateur : buste cassé vers l'avant, tête qui reste levée vers la proie."""
        for bone, deg in (("Spine", 9), ("Spine1", 8), ("Spine2", 6), ("Neck", -8), ("Head", -11)):
            tracks = bend(tracks, bone, SIDE, np.asarray(w) * deg)
        return tracks

    def planted(tracks, still, drop):
        """Bassin abaissé, pieds laissés où ils sont."""
        goals = {side: pack.world(tracks, tracks)[M + side + "Foot"][:, :3].copy() for side in ("Left", "Right")}
        tracks = {b: v.copy() for b, v in tracks.items()}
        tracks[HIPS][:, 2] -= drop
        tracks[HIPS][:, :2] += still
        return pack.reach(tracks, goals)

    def scythe(tracks, yaw, rise, edge=0.0):
        """La faux est un membre à part, accroché à l'épaule droite. Repère du héros, degrés : yaw 0 à droite, 90 devant, 180 à gauche ;
        rise : levée au-dessus de l'horizontale ; edge : tranchant tourné autour du manche."""
        n, q = count(tracks), pack.ref["faux"][3:][None]
        for axis, deg in (((1, 0, 0), edge), (ROLL, rise), (SPIN, -np.asarray(yaw, float))):
            half = np.radians(np.broadcast_to(np.asarray(deg, float), (n,))) / 2
            q = mul(np.concatenate([np.asarray(axis, float)[None] * np.sin(half)[:, None], np.cos(half)[:, None]], 1), np.broadcast_to(q, (n, 4)))
        keys = tracks["faux"].copy()
        keys[:, 3:] = smooth_signs(mul(inv(pack.world(tracks, tracks)[pack.parent["faux"]][:, 3:]), q))
        return {**tracks, "faux": keys}

    # Attente : garde basse, la faux pend et balance, la tête cherche
    t = np.arange(4 * FPS + 1) / FPS
    a = 2 * np.pi * t / 4.0
    idle = {b: np.repeat(v, len(t), 0) for b, v in sample(take("Idle"), [0.0]).items()}
    idle = planted(idle, np.stack([3.5 * np.sin(a), 1.5 * np.sin(2 * a)], 1), 9 + 1.8 * np.sin(2 * a))
    idle = crouch(idle)
    idle = bend(bend(idle, "Spine1", SIDE, 2.5 * np.sin(2 * a - 0.5)), "Spine", ROLL, 3 * np.sin(a - 0.4))
    idle = bend(idle, "RightArm", SIDE, 7 * np.sin(a - 1.1))
    idle = bend(idle, "LeftForeArm", SIDE, 8 * np.sin(2 * a - 1.3))
    idle = bend(bend(idle, "Head", SPIN, 9 * np.sin(a + 0.8)), "Head", ROLL, 8 * np.sin(2 * a + 0.5) ** 3)
    idle = scythe(idle, 28 + 6 * np.sin(a - 0.9), 14 + 5 * np.sin(2 * a - 1.2), -12 + 6 * np.sin(a))
    k.keep("idle", "Greystone Idle, buste cassé, tête qui cherche", idle, loop=True)
    guard = lambda n, end=0.0: sample((4.0, idle), (np.arange(n) - (n - 1)) / FPS + end, True)

    # Course : jambes de la foulée courte (à la vitesse du jeu), buste et faux de la foulée lancée
    def cycle(name, n):
        keys = sample(take(name), np.linspace(0, take(name)[0], n + 1), True)
        return {b: np.concatenate([v[:-1], v[:1]]) for b, v in keys.items()}

    def pace(tracks, length):
        """Vitesse au sol du pack (m/s) : recul médian des pieds posés."""
        dst, slides = pack.world(tracks, tracks), []
        for side in ("Left", "Right"):
            v = -np.gradient(dst[M + side + "Foot"][:, 1], length / (len(dst[HIPS]) - 1)) / 100
            slides += list(v[(pack.sole_height(dst, side) < 3.0) & (v > 0.3)])
        return float(np.median(slides))

    length = take("Jog_Fwd")[0]
    ground = pace(cycle("Jog_Fwd", 64), length)
    n = 2 * int(round(length * ground / SPEED_MS * FPS / 2))
    run, torso = cycle("Jog_Fwd", n), cycle("TravelMode_Fwd", n)
    for bone in run:
        if not any(x in bone for x in ("Hips", "UpLeg", "Leg", "Foot", "Toe")):
            run[bone] = between(run[bone], torso[bone], 0.75)
    run = crouch(run, 0.8)
    run = bend(run, "Hips", SIDE, 5)
    b = 2 * np.pi * np.arange(count(run)) / (count(run) - 1)
    dst = pack.world(run, run)
    wide = dst[M + "LeftArm"][:, :2] - dst[M + "RightArm"][:, :2]
    yaw = np.degrees(np.arctan2(wide[:, 1], wide[:, 0]))
    square = yaw.mean() + 0.35 * (yaw - yaw.mean())                                                  # épaules face à la proie : les pointes se lisent de face
    for bone, share in (("Spine", 0.4), ("Spine1", 0.35), ("Spine2", 0.25)):
        run = bend(run, bone, SPIN, -share * square)
    run = scythe(run, 4 + 9 * np.sin(b + 0.6), 30 + 7 * np.sin(2 * b + 0.8), 8 * np.sin(b))             # portée haute sur le côté : sa lame dépasse toujours de face, elle fouette à chaque foulée
    k.keep("move", "Greystone Jog_Fwd ({:.1f} m/s au sol) pour les jambes, TravelMode_Fwd pour le buste".format(ground), run, loop=True)

    # Annonce : il se ramasse sous la faux levée, puis tremble au sommet. Le jeu l'étire à 0,55 s.
    blow = take("Attack_B_Med")
    n = 34
    lift = part(blow, [(0, 0.03), (0.20, 0.13), (0.34, 0.185), (n / FPS, 0.20)])
    w = ramp(n + 1, (0, 0), (0.22, 1))
    wind = {b: between(guard(n + 1, n / FPS)[b], v, w) for b, v in lift.items()}
    wind = bend(wind, "Spine1", SIDE, ramp(n + 1, (0.1, 0), (0.34, 8), (n / FPS, 3)))        # armé en arrière, mais le masque reste face à la proie
    wind = bend(wind, "Spine2", SPIN, ramp(n + 1, (0.1, 0), (0.36, -12), (n / FPS, -16)))
    wind = bend(wind, "Head", SIDE, ramp(n + 1, (0.1, 0), (0.34, 24)))                           # il ne quitte pas la proie des yeux
    end = n / FPS
    wind = scythe(wind, ramp(n + 1, (0, 23), (0.30, -2), (end, -10)), ramp(n + 1, (0, 9), (0.06, 2), (0.32, 58), (end, 66)), ramp(n + 1, (0, -12), (0.30, 0), (end, 4)))
    k.keep("attack_windup", "Greystone Attack_B_Med, 0,03 à 0,20 s, retenu", wind)

    # Coup : la faux tombe pendant la fente (0 à 0,2 s), traverse, puis il se dégage
    fall = part(blow, [(0, 0.20), (0.10, 0.33), (0.20, 0.46), (0.36, 0.60), (0.56, 0.80), (0.94, 1.28)])
    n = count(fall)
    for bone, axis, top in (("Spine1", SIDE, 3), ("Spine2", SPIN, -16), ("Head", SIDE, 24)):
        fall = bend(fall, bone, axis, ramp(n, (0, top), (0.09, 0)))
    w = ramp(n, (0.52, 0), (0.92, 1))
    fall = {b: between(v, guard(n)[b], w) for b, v in fall.items()}
    fall = scythe(fall, ramp(n, (0, -10), (0.17, 128), (0.34, 142), (0.56, 138), (0.90, 23)), ramp(n, (0, 66), (0.12, 2), (0.20, -14), (0.56, -8), (0.72, 20), (0.92, 9)), ramp(n, (0, 4), (0.10, -35), (0.56, -30), (0.9, -12)))
    k.keep("attack", "Greystone Attack_B_Med, 0,20 à 1,28 s", fall, impact=0.1, how="fixe")

    # Touché : 0,37 s dans le jeu, la frappe le tord puis il revient
    hit = part(take("HitReact_Front"), [(0, 0.04), (0.07, 0.17), (0.17, 0.30), (0.40, 0.66)])
    n = count(hit)
    hit = {b: between(v, guard(n)[b], ramp(n, (0.18, 0), (0.40, 1))) for b, v in hit.items()}
    hit = scythe(hit, ramp(n, (0, 23), (0.07, -35), (0.17, -30), (0.38, 23)), ramp(n, (0, 9), (0.08, 48), (0.17, 40), (0.38, 9)), -12)
    k.keep("hit", "Greystone HitReact_Front, 0,04 à 0,66 s, resserré", hit)

    # Mort : soulevé, retourné, écrasé au sol ; le corps reste à terre pendant qu'il se dissout
    death = part(take("Death"), [(0, 0.02), (1.1, 1.2)])
    n = count(death)
    begin = {b: np.repeat(v[:1], n, 0) for b, v in idle.items()}
    death = {b: between(begin[b], v, ramp(n, (0, 0), (0.08, 1))) for b, v in death.items()}
    death[HIPS][:, :2] = idle[HIPS][:1, :2] + 0.25 * (death[HIPS][:, :2] - idle[HIPS][:1, :2])            # soulevé sur place : il retombe là où il se tenait
    laid = scythe(death, 150, -3, 80)      # la faux retombe à plat avec le corps
    death["faux"] = between(death["faux"], laid["faux"], ramp(n, (0.55, 0), (0.85, 1)))
    k.keep("death", "Greystone Death, faux couchée", death, feet=False)

    at = lambda name, s: k.at(name, s)[1]
    joins = {"annonce vers coup": gaps(at("attack_windup", k.report["attack_windup"]["duree_s"]), 0, at("attack", 0), 0),
             "coup vers attente": gaps(at("attack", k.report["attack"]["duree_s"]), 0, at("idle", 0), 0),
             "touché vers attente": gaps(at("hit", k.report["hit"]["duree_s"]), 0, at("idle", 0), 0)}
    with open(notes, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"gestes": k.report, "raccords_cm": joins}, handle, ensure_ascii=False, indent=1)
    with open(out_json, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"_doc": "Gestes du Faucheur repris de Greystone (tools/heros/gestes_faucheur.py) : boucles et instant d'impact (s). Les clips restent sur le PC (licence).",
                   "clips": k.table}, handle, ensure_ascii=False, indent=1)
        handle.write("\n")
    for name, v in k.report.items():
        print("{:16}{:6.3f} s  pied {}  secousse {}  boucle {}  {}".format(name, v["duree_s"], v["pied_le_plus_bas_cm"], v["secousse_main_cm"], v.get("raccord_boucle_cm", "-"), v["source"]))
    for name, v in joins.items():
        print(name, v)


if __name__ == "__main__":
    bake(*sys.argv[1:4])
