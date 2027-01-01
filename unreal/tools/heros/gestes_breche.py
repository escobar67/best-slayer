"""Gestes de Brèche, pris à Steel (Paragon) : composition et cuisson, en Python ordinaire.

  BS_HEROS_GLB=<chr_breche_tripo_jeu.glb> python gestes_breche.py <BS_Packs/Saved/reciblage/breche> <clips_breche.json> <chiffres.json>
Écrit cuit/<geste>.json (repris par recibler_packs.py > cuire). Mêmes noms et durées que les gestes du modèle.
Restent ceux du modèle : esquive, lancer, ultime, garde levée, charge, réceptions, marche en garde, mort.
Repère : composant d'Unreal, cm, face à +Y, gauche +X. Aucun geste de pack n'entre dans le dépôt (licence Unreal).
"""
import json
import sys

import numpy as np

from controler_packs import FPS, M, Kitchen, between, carry, gaps, join, lean, part, ramp, sample

HIPS, SIDE, SPIN, ROLL = M + "Hips", (-1, 0, 0), (0, 0, 1), (0, 1, 0)      # degrés positifs : vers l'avant, vers sa droite, vers sa gauche
LEGS = [M + s + b for s in ("Left", "Right") for b in ("UpLeg", "Leg", "Foot", "ToeBase")]
AIR_Z = 114.0                                                              # hauteur du bassin en l'air : c'est le jeu qui déplace le corps


def bake(folder, out_json, notes):
    k = Kitchen(folder, "steel")
    pack, joins = k.pack, {}
    take = lambda name: k.take(name if name.startswith(("Bound", "Cast", "Level", "Emote")) else "Steel_" + name)
    count = lambda tracks: len(tracks[HIPS])
    clock = lambda tracks: np.arange(count(tracks)) / FPS
    copy = lambda tracks: {b: v.copy() for b, v in tracks.items()}

    def bend(tracks, bone, axis, deg):
        return lean(pack, tracks, M + bone, axis, deg)

    def shift(tracks, x=0.0, y=0.0, z=0.0):
        tracks = copy(tracks)
        tracks[HIPS][:, :3] += np.stack([np.broadcast_to(v, count(tracks)) for v in (x, y, z)], 1)
        return tracks

    def feet(tracks):
        dst = pack.world(tracks, tracks)
        return {s: dst[M + s + "Foot"][:, :3].copy() for s in ("Left", "Right")}

    def hands(tracks, left=None, right=None, w=1.0):
        """Mains amenées à `goal`, compté depuis le haut du buste (x vers l'extérieur, y avant, z haut)."""
        for side, goal in (("Left", left), ("Right", right)):
            if goal is not None:
                sign = 1 if side == "Left" else -1
                dst = pack.world(tracks, tracks)
                tracks = carry(pack, tracks, side, dst[M + "Spine2"][:, :3] + np.asarray(goal, float) * [sign, 1, 1], (sign * 0.8, -0.4, -0.6), np.broadcast_to(w, count(tracks)))
        return tracks

    stand = take("Idle_Combat")
    k.keep("Idle_Shield_Loop", "Steel Idle_Combat, garde poings levés", stand[1], 30, True)
    rest = stand
    still = lambda n: {b: np.repeat(v, n, 0) for b, v in sample(rest, [0.0]).items()}

    def settle(tracks, begin):
        """Retour à l'attente entre `begin` et la fin."""
        end = clock(tracks)[-1]
        calm, w = sample(rest, clock(tracks) - end, True), ramp(count(tracks), (begin, 0), (end, 1))
        return {b: between(v, calm[b], w) for b, v in tracks.items()}

    def enter(tracks, first, span):
        n = count(tracks)
        return {b: between(np.repeat(first[b][-1:], n, 0), v, ramp(n, (0, 0), (span, 1))) for b, v in tracks.items()}

    # --- course : le poids tombe à chaque appui, le buste roule du côté de la jambe portante, les bras dégagent du torse ---
    raw = take("Run_Fwd")
    n = int(round(raw[0] * FPS)) + 1
    run = sample(raw, np.linspace(0, raw[0], n))
    run[HIPS][:, :2] -= run[HIPS][:, :2].mean(0)
    run = {b: np.concatenate([v[:-1], v[:1]]) for b, v in run.items()}
    dst, soles = pack.world(run, run), k.soles(pack.world(run, run))
    held = np.tanh((soles["Right"] - soles["Left"]) / 12)                                 # 1 : appui gauche, -1 : appui droit
    held = np.stack([np.roll(held[:-1], s) for s in range(-3, 4)]).mean(0)
    held = np.concatenate([held, held[:1]])
    way = dst[M + "LeftFoot"][:, 1] - dst[M + "RightFoot"][:, 1]
    way = way / np.abs(way).max()                                                         # 1 : jambe gauche devant
    ground, z = feet(run), run[HIPS][:, 2]
    run = shift(run, z=-5 + 0.7 * (z - z.mean()), x=3.0 * held)
    run = bend(run, "Hips", SIDE, 5.0)
    run = bend(run, "Hips", ROLL, 3.0 * held)
    run = bend(run, "Spine1", ROLL, 5.0 * held)
    run = bend(run, "Spine1", SPIN, 9.0 * way)
    run = bend(run, "Head", SPIN, -7.0 * way)
    run = bend(run, "Head", SIDE, -8.0)
    run = hands(run, left=np.stack([50 + 2 * way, 14 - 30 * way, -30 + 0 * way - 12 * way], 1), right=np.stack([50 - 2 * way, 14 + 30 * way, -30 + 12 * way], 1), w=0.8)
    run = pack.reach(run, ground)
    k.keep("Walk_Loop", "Steel Run_Fwd, bassin qui s'enfonce, buste qui roule sur l'appui", run, loop=True)
    pace = (k.report["Walk_Loop"]["duree_s"], k.ready["Walk_Loop"])

    n = int(round(0.30 * FPS)) + 1
    t = np.arange(n) / FPS
    go = {b: between(v, sample(pace, t - 0.27, True)[b], ramp(n, (0, 0), (0.24, 1))) for b, v in still(n).items()}
    go = bend(shift(go, z=-ramp(n, (0, 0), (0.10, 9), (0.27, 0))), "Hips", SIDE, ramp(n, (0, 0), (0.12, 16), (0.27, 0)))
    k.keep("kit__run_start", "de l'attente à la course, le corps bascule avant de partir", go)
    joins["départ (0,27) vers course"] = gaps(k.at("kit__run_start", 0.27)[1], 0, k.at("Walk_Loop", 0)[1], 0)

    n = int(round(0.36 * FPS)) + 1
    stop = {b: between(sample(pace, np.arange(n) / FPS, True)[b], v, ramp(n, (0, 0), (0.22, 1))) for b, v in still(n).items()}
    stop = bend(shift(stop, y=ramp(n, (0, 0), (0.12, 9), (0.36, 0)), z=-ramp(n, (0, 0), (0.14, 13), (0.36, 0))), "Hips", SIDE, ramp(n, (0, 0), (0.09, -13), (0.22, 7), (0.36, 0)))
    stop = hands(stop, left=(56, 26, -16), right=(56, 26, -16), w=ramp(n, (0, 0), (0.12, 0.9), (0.36, 0)))
    k.keep("kit__run_stop", "de la course à l'attente, talons plantés, bassin qui encaisse", stop)

    # --- combos : crochet droit vers la gauche, revers vers la droite, puis les deux poings abattus ---
    one = part(take("Attack_Melee_A"), [(0, 0.03), (0.083, 0.115), (0.20, 0.195), (0.28, 0.25), (0.45, 0.46), (0.80, 0.87)])
    n = count(one)
    one = bend(one, "Hips", SPIN, -ramp(n, (0.10, 0), (0.28, 12), (0.60, 0)))
    one = bend(one, "Spine1", SPIN, ramp(n, (0, 0), (0.09, 16), (0.19, -16), (0.32, -22), (0.60, 0)))
    one = bend(one, "Hips", SIDE, -ramp(n, (0.10, 0), (0.19, 12), (0.40, 12), (0.60, 0)))
    one = hands(one, right=np.stack([ramp(n, (0.09, 60), (0.145, 30), (0.195, -52), (0.28, -66)), ramp(n, (0.09, -6), (0.145, 58), (0.20, 44), (0.32, 20)), ramp(n, (0.09, 12), (0.20, 4), (0.34, -20))], 1),
                w=ramp(n, (0.02, 0), (0.09, 1), (0.34, 1), (0.60, 0)))
    k.keep("kit__combo_1", "Steel Attack_Melee_A, crochet du droit qui traverse", settle(one, 0.34), impact=0.20, how="fixe")

    two = part(take("Attack_Melee_D_V1"), [(0, 0.09), (0.05, 0.14), (0.1667, 0.225), (0.25, 0.27), (0.42, 0.42), (0.70, 0.80)])
    n = count(two)
    two = bend(two, "Hips", SPIN, ramp(n, (0.05, 0), (0.24, 14), (0.52, 0)))
    two = bend(two, "Spine1", SPIN, ramp(n, (0.05, -8), (0.1667, 6), (0.28, 16), (0.55, 0)))
    two = hands(two, right=np.stack([ramp(n, (0.05, -20), (0.1667, 62), (0.30, 66)), ramp(n, (0.05, 40), (0.1667, 34), (0.30, -22)), ramp(n, (0.05, -16), (0.1667, 14), (0.30, 26))], 1),
                w=ramp(n, (0.05, 0), (0.15, 1), (0.32, 1), (0.55, 0)))
    k.keep("kit__combo_2", "Steel Attack_Melee_D, revers du droit qui remonte", settle(two, 0.38), impact=0.1667, how="fixe")

    rise = part(take("Attack_GuardBreak_A"), [(0, 0.05), (0.09, 0.17), (0.17, 0.26)])
    slam = part(take("Ability_GroundSmash_End"), [(0, 0.06), (0.08, 0.225), (0.24, 0.36), (0.66, 0.80)])
    three = join([(rise, 0), (slam, 0.07)])
    n = count(three)
    three = bend(three, "Hips", SIDE, ramp(n, (0, 0), (0.15, -12), (0.25, -14), (0.36, -14), (0.62, 0)))
    three = bend(three, "Spine", SIDE, -ramp(n, (0.18, 0), (0.25, 34), (0.31, 30), (0.38, 36), (0.62, 0)))
    three = bend(three, "Head", SIDE, -ramp(n, (0.18, 0), (0.25, 30), (0.42, 34), (0.70, 0)))
    three = shift(three, z=-ramp(n, (0.25, 0), (0.30, 8), (0.38, -4), (0.62, 0)))
    three = hands(three, left=(56, 6, 58), right=(56, 6, 58), w=ramp(n, (0.03, 0), (0.12, 1), (0.17, 1), (0.23, 0)))
    three = hands(three, left=(64, 30, -34), right=(64, 30, -34), w=ramp(n, (0.18, 0), (0.25, 1), (0.34, 1), (0.54, 0)))
    k.keep("kit__combo_3", "Steel GuardBreak_A puis GroundSmash_End, deux poings levés puis abattus de chaque côté", settle(three, 0.31), impact=0.25, how="fixe")

    # --- charge relâchée : part de la charge du modèle, tout le corps pousse les deux remparts ---
    hold = pack.model_clip("kit__charge_hold", FPS)
    first = sample(hold, [0.0])
    push = part(take("Ability_Bash"), [(0, 0.33), (0.05, 0.37), (0.10, 0.455), (0.22, 0.53), (0.42, 0.68), (0.70, 1.06)])
    n = count(push)
    push[HIPS][:, :2] *= 0.35
    push = enter(push, first, 0.085)
    push = shift(push, y=ramp(n, (0.02, -6), (0.10, 16), (0.34, 18), (0.62, 0)), z=-ramp(n, (0.02, 4), (0.10, 22), (0.24, 30), (0.38, 24), (0.62, 0)))
    push = bend(push, "Hips", SIDE, ramp(n, (0, 0), (0.10, 20), (0.24, 26), (0.38, 20), (0.62, 0)))
    push = bend(push, "Head", SIDE, -ramp(n, (0, 0), (0.10, 12), (0.38, 12), (0.62, 0)))
    push = bend(push, "Hips", SPIN, ramp(n, (0.03, 0), (0.10, 10), (0.34, 10), (0.62, 0)))
    def drive(late, out, front, up):
        return np.stack([ramp(n, (0.04 + late, 30), (0.10 + late, out), (0.26 + late, out + 5)), ramp(n, (0.04 + late, 16), (0.10 + late, front), (0.26 + late, front - 6)), ramp(n, (0.04 + late, -10), (0.10 + late, up), (0.26 + late, up + 5))], 1)
    push = hands(push, left=drive(0, 44, 54, 30), w=ramp(n, (0.03, 0), (0.09, 1), (0.32, 1), (0.60, 0)))
    push = hands(push, right=drive(0.035, 46, 50, 16), w=ramp(n, (0.03, 0), (0.11, 1), (0.36, 1), (0.62, 0)))
    k.keep("kit__charge_release", "charge du modèle puis Steel Ability_Bash, les deux bras poussent et s'écartent", settle(push, 0.28), impact=0.10, how="fixe")
    joins["charge vers relâché"] = gaps(k.at("kit__charge_release", 0)[1], 0, pack.world(first, first), 0)

    ram = part(take("Ability_CowCatcher_Charge"), [(0, 0.12), (0.2167, 0.30), (0.2667, 0.36), (0.70, 0.86)])
    n = count(ram)
    ram = bend(ram, "Hips", SPIN, -ramp(n, (0.1, 0), (0.25, 16), (0.70, 0)))
    ram[HIPS][:, :2] = np.stack([0 * clock(ram), ramp(n, (0, 0), (0.2167, 6), (0.29, 18), (0.45, 12), (0.70, 0))], 1)     # sur place : le jeu avance le héros
    k.keep("kit__dash_attack", "Steel CowCatcher_Charge, épaule en bélier, jambes qui poussent", settle(ram, 0.58), impact=0.2667, how="fixe")

    # --- en l'air ---
    def afloat(tracks, share=0.25):
        tracks = copy(tracks)
        tracks[HIPS][:, :2] *= 0.4
        tracks[HIPS][:, 2] = AIR_Z + share * (tracks[HIPS][:, 2] - tracks[HIPS][:, 2].mean())
        return tracks

    raw = take("Jump_Fall")
    n = int(2.5 * FPS) + 1
    a = 2 * np.pi * np.arange(n) / (n - 1)
    air = afloat(sample(raw, np.linspace(0, raw[0], n)))
    air = {b: np.concatenate([v[:-1], v[:1]]) for b, v in air.items()}
    for side, deg, turn_by in (("Left", 34, 0.0), ("Right", 12, 2.0)):
        air = bend(air, side + "UpLeg", SIDE, -deg + 4 * np.sin(a + turn_by))
        air = bend(air, side + "Leg", SIDE, 1.5 * deg + 6 * np.sin(a + turn_by - 0.8))
    air = bend(air, "Hips", SIDE, 8.0)
    air = hands(air, left=np.stack([60 + 2 * np.sin(a), 8 + 3 * np.sin(a), 6 + 5 * np.sin(2 * a)], 1), right=np.stack([60 + 2 * np.sin(a), 8 + 3 * np.sin(a + 1), 0 + 5 * np.sin(2 * a + 1)], 1))
    k.keep("Jump_Loop", "Steel Jump_Fall, genou monté, bras écartés pour l'équilibre", air, loop=True, feet=False)
    top = {b: v[:1] for b, v in air.items()}

    leap = join([(part(take("Jump_Start"), [(0, 0.09), (0.16, 0.26)]), 0), (part(take("Jump_Mid"), [(0, 0.0), (0.27, 0.25)]), 0.08)])
    n = count(leap)
    leap = afloat(leap, 0.35)
    leap = {b: between(v, np.repeat(top[b], n, 0), ramp(n, (0.20, 0), (0.43, 1))) for b, v in leap.items()}
    k.keep("kit__jump_start", "Steel Jump_Start et Jump_Mid, poings lancés vers le haut", leap)
    joins["saut (fin) vers en l'air"] = gaps(k.at("kit__jump_start", 0.43)[1], 0, k.at("Jump_Loop", 0)[1], 0)

    bound = afloat(part(take("Attack_Melee_C"), [(0, 0.03), (0.10, 0.12), (0.24, 0.20), (0.60, 0.25)]), 0.35)
    n = count(bound)
    bound = {b: between(v, np.repeat(top[b], n, 0), ramp(n, (0.36, 0), (0.60, 1))) for b, v in bound.items()}
    k.keep("kit__leap", "Steel Attack_Melee_C, bond poing droit levé", bound)

    raw = take("Ability_GroundSmash_Loop")
    n = int(0.5 * FPS) + 1
    fall = afloat(sample(raw, np.linspace(0, raw[0], n)), 0.5)
    fall = {b: np.concatenate([v[:-1], v[:1]]) for b, v in fall.items()}
    fall = bend(fall, "Hips", SIDE, 14.0)
    fall = hands(fall, left=(40, -2, 58), right=(40, -2, 58), w=0.8)
    k.keep("kit__plunge", "Steel GroundSmash_Loop, corps arqué, poings au-dessus de la tête", fall, loop=True, feet=False)

    # --- élan de l'ultime : finit sur l'image où le jeu lance l'ultime du modèle (impact 0,30 - avance 0,05) ---
    ult = pack.model_clip("kit__ultimate", FPS)
    n = int(round(0.5333 * FPS)) + 1
    t = np.arange(n) / FPS
    wind = {b: between(v, sample(ult, np.interp(t, [0, 0.16, 0.48, 0.54], [0, 0, 0.25, 0.25]))[b], ramp(n, (0.04, 0), (0.24, 1))) for b, v in still(n).items()}
    wind = bend(shift(wind, z=-ramp(n, (0, 0), (0.10, 16), (0.26, 0))), "Hips", SIDE, ramp(n, (0, 0), (0.10, 14), (0.26, 0)))
    k.keep("kit__ult_windup", "de l'attente au début de l'ultime du modèle, ramassé puis genou levé", wind)
    joins["élan de l'ultime (0,48) vers ultime (0,25)"] = gaps(k.at("kit__ult_windup", 0.48)[1], 0, pack.world(*(sample(ult, [0.25]),) * 2), 0)

    # --- coups reçus : pieds plantés, le buste part en arrière dès 0,05 s, puis dépasse vers l'avant ---
    n = int(round(0.3333 * FPS)) + 1
    base = still(n)
    ground = feet(base)
    hit = shift(base, y=-ramp(n, (0, 3), (0.05, 14), (0.10, 13), (0.22, -5), (0.33, 0)), z=-ramp(n, (0, 2), (0.06, 13), (0.14, 11), (0.33, 0)))
    hit = bend(hit, "Hips", SIDE, -ramp(n, (0, 3), (0.05, 10), (0.10, 9), (0.22, -8), (0.33, 0)))
    hit = bend(hit, "Spine1", SIDE, -ramp(n, (0, 4), (0.05, 16), (0.10, 13), (0.23, -12), (0.33, 0)))
    hit = bend(hit, "Spine1", SPIN, ramp(n, (0, 10), (0.05, 40), (0.11, 34), (0.23, -12), (0.33, 0)))
    hit = bend(hit, "Hips", ROLL, ramp(n, (0, 3), (0.05, 11), (0.11, 9), (0.23, -3), (0.33, 0)))
    hit = bend(hit, "Spine1", ROLL, ramp(n, (0, 4), (0.05, 14), (0.11, 11), (0.23, -4), (0.33, 0)))
    hit = bend(hit, "Neck", SIDE, -ramp(n, (0, 4), (0.05, 18), (0.10, 12), (0.22, -10), (0.33, 0)))
    hit = hands(hit, left=(60, 18, 6), right=(60, 4, 18), w=ramp(n, (0, 0.3), (0.05, 1), (0.10, 0.9), (0.26, 0)))
    k.keep("kit__hit_front", "attente de Steel, épaule jetée en arrière, pieds plantés", pack.reach(hit, ground))

    n = int(round(0.70 * FPS)) + 1
    base = still(n)
    ground = feet(base)
    back = ramp(n, (0.03, 0), (0.15, 34), (0.44, 34), (0.62, 0))
    ground["Right"] = ground["Right"] + np.stack([0 * back, -back, 9 * np.sin(np.pi * np.clip((np.arange(n) / FPS - 0.03) / 0.12, 0, 1)) + 7 * np.sin(np.pi * np.clip((np.arange(n) / FPS - 0.44) / 0.18, 0, 1))], 1)
    thrown = take("KnockBack_Bwd")
    big = copy(base)
    w = ramp(n, (0, 0.35), (0.05, 1), (0.20, 1), (0.42, 0))
    for bone in big:
        if bone != HIPS and bone not in LEGS:
            big[bone] = between(big[bone], np.repeat(sample(thrown, [0.3])[bone], n, 0), w)
    big = shift(big, y=-ramp(n, (0, 6), (0.06, 20), (0.18, 26), (0.42, 6), (0.70, 0)), z=-ramp(n, (0, 2), (0.10, 12), (0.24, 18), (0.45, 12), (0.70, 0)))
    big = bend(big, "Hips", SIDE, -ramp(n, (0, 6), (0.05, 20), (0.18, 18), (0.40, -16), (0.70, 0)))
    big = bend(big, "Hips", SPIN, ramp(n, (0, 4), (0.06, 16), (0.20, 16), (0.42, 0)))
    k.keep("kit__hit_heavy", "Steel KnockBack_Bwd sur des pieds qui reculent d'un pas, puis le corps retombe vers l'avant", settle(pack.reach(big, ground), 0.50))

    for name in ("kit__combo_1", "kit__combo_2", "kit__combo_3", "kit__charge_release", "kit__dash_attack", "kit__run_stop", "kit__hit_front", "kit__hit_heavy"):
        joins[name + " (fin) vers attente"] = gaps(k.at(name, k.report[name]["duree_s"])[1], 0, k.at("Idle_Shield_Loop", 0)[1], 0)
    # Mains vues de dos : écart de la main au plan médian, le plus grand entre l'impact et 0,2 s après
    for name, info in k.report.items():
        dst, at = k.poses[name], int(info.get("impact_s", 0) * info["images_par_s"])
        side = lambda s: dst[M + s + "Hand"][at:at + 13, 0] - dst[HIPS][at:at + 13, 0]
        info["mains_ecart_cm"] = [round(float(side("Left").max()), 1), round(float(-side("Right").min()), 1)]
        info["bassin_course_cm"] = [round(float(v), 1) for v in np.ptp(dst[HIPS][:, :3], axis=0)]
        for gone in ("lame_sous_le_sol_cm", "pointe_max_m_s", "coup", "impact_vitesse_max_s"):
            info.pop(gone, None)
    with open(notes, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"gestes": k.report, "raccords_cm": joins}, handle, ensure_ascii=False, indent=1)
    with open(out_json, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"_doc": "Gestes de Brèche repris de Steel (tools/heros/gestes_breche.py) : boucles et instants d'impact (s). Coup 3 : 0,25 s, là où les poings touchent (0,0996 dans le modèle, avant le coup vu). Les clips restent sur le PC (licence).",
                   "clips": k.table}, handle, ensure_ascii=False, indent=1)
        handle.write("\n")
    for name, v in k.report.items():
        print("{:22}{:6.3f} s  impact {}  pied {}  secousse {}  mains {}  bassin {}  boucle {}".format(name, v["duree_s"], v.get("impact_s", "-"), v["pied_le_plus_bas_cm"], v["secousse_main_cm"], v["mains_ecart_cm"], v["bassin_course_cm"], v.get("raccord_boucle_cm", "-")))
    for name, v in joins.items():
        print(name, v)


if __name__ == "__main__":
    bake(*sys.argv[1:4])
