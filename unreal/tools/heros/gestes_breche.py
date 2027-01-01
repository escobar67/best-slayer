"""Gestes de Brèche, pris à Steel (Paragon) et, pour la mort, à Dramatic Death (Darkania Works, CC-BY) : composition et cuisson, en Python ordinaire.

  BS_HEROS_GLB=<chr_breche_tripo_jeu.glb> python gestes_breche.py <BS_Packs/Saved/reciblage/breche> <clips_breche.json> <chiffres.json>
Écrit cuit/<geste>.json (repris par recibler_packs.py > cuire). Mêmes noms et durées que les gestes du modèle.
Restent ceux du modèle : esquive, lancer, réception du saut. Jambes de la marche en garde : du modèle aussi.
Repère : composant d'Unreal, cm, face à +Y, gauche +X. Aucun geste de pack n'entre dans le dépôt (licence Unreal).
"""
import json
import sys

import numpy as np

from controler_packs import FPS, M, Kitchen, aim, between, carry, gaps, join, lean, part, ramp, sample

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

    def place(tracks, left=None, right=None, w=1.0):
        """Mains amenées à un point du sol, compté depuis l'aplomb du bassin (x vers l'extérieur, y avant, z depuis le sol)."""
        for side, goal in (("Left", left), ("Right", right)):
            if goal is not None:
                sign = 1 if side == "Left" else -1
                tracks = carry(pack, tracks, side, tracks[HIPS][:, :3] * [1, 1, 0] + np.asarray(goal, float) * [sign, 1, 1], (sign * 0.9, -0.5, 0.2), np.broadcast_to(w, count(tracks)))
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

    def stand(tracks, plant, begin, lift=11):
        """Pieds plantés depuis `plant`, puis deux pas levés, l'un après l'autre, vers leur place de fin : aucun pied ne glisse."""
        now, goals, f = feet(tracks), {}, int(round(plant * FPS))
        for side, late in (("Left", 0.0), ("Right", 0.13)):
            s = ramp(count(tracks), (begin + late, 0), (begin + late + 0.17, 1))[:, None]
            held = now[side][f] + s * (now[side][-1] - now[side][f]) + np.array([0, 0, lift]) * np.sin(np.pi * s)
            goals[side] = np.where(np.arange(count(tracks))[:, None] < f, now[side], held)
        return pack.reach(tracks, goals)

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
    one = bend(one, "Spine1", SPIN, ramp(n, (0, 0), (0.09, 20), (0.19, -14), (0.30, -26), (0.42, -20), (0.70, 0)))
    one = bend(one, "Hips", SIDE, -ramp(n, (0.10, 0), (0.19, 12), (0.40, 12), (0.60, 0)))
    # de dos, le poing passe à droite du corps à l'impact (côté du rempart qui frappe), puis l'élan l'emporte devant
    one = hands(one, right=np.stack([ramp(n, (0.09, 66), (0.20, 68), (0.34, 44), (0.50, 50)), ramp(n, (0.09, -26), (0.20, 46), (0.34, 60), (0.50, 34)), ramp(n, (0.09, 2), (0.20, 22), (0.34, 6), (0.50, -4))], 1),
                w=ramp(n, (0.02, 0), (0.09, 1), (0.42, 1), (0.72, 0)))
    one = hands(one, left=np.stack([ramp(n, (0.05, 44), (0.20, 62), (0.34, 66)), ramp(n, (0.05, 30), (0.20, -22), (0.34, -30)), ramp(n, (0.05, 4), (0.20, -8), (0.34, 0))], 1), w=ramp(n, (0.03, 0), (0.14, 1), (0.36, 1), (0.66, 0)))
    k.keep("kit__combo_1", "Steel Attack_Melee_A, crochet du droit, bras gauche en contrepoids", settle(one, 0.44), impact=0.20, how="fixe")

    two = part(take("Attack_Melee_D_V1"), [(0, 0.09), (0.05, 0.14), (0.1667, 0.225), (0.25, 0.27), (0.42, 0.42), (0.70, 0.80)])
    n = count(two)
    two = bend(two, "Hips", SPIN, ramp(n, (0.05, 0), (0.24, 14), (0.52, 0)))
    two = bend(two, "Spine1", SPIN, ramp(n, (0.05, -14), (0.1667, 8), (0.28, 22), (0.38, 16), (0.62, 0)))
    # le gauche répond au droit, à gauche du corps, comme le rempart gauche
    two = hands(two, left=np.stack([ramp(n, (0.04, 66), (0.1667, 70), (0.30, 46), (0.46, 50)), ramp(n, (0.04, -28), (0.1667, 46), (0.30, 62), (0.46, 34)), ramp(n, (0.04, -14), (0.1667, 26), (0.30, 16), (0.46, 0))], 1),
                w=ramp(n, (0.02, 0.2), (0.10, 1), (0.38, 1), (0.64, 0)))
    two = hands(two, right=np.stack([ramp(n, (0.05, 44), (0.1667, 62), (0.30, 66)), ramp(n, (0.05, 30), (0.1667, -20), (0.30, -30)), ramp(n, (0.05, 0), (0.1667, -10), (0.30, -2))], 1), w=ramp(n, (0.03, 0), (0.14, 1), (0.34, 1), (0.60, 0)))
    k.keep("kit__combo_2", "jambes et bassin de Steel Attack_Melee_D, crochet du gauche", settle(two, 0.42), impact=0.1667, how="fixe")

    rise = part(take("Attack_GuardBreak_A"), [(0, 0.05), (0.09, 0.17), (0.17, 0.26)])
    slam = part(take("Ability_GroundSmash_End"), [(0, 0.06), (0.08, 0.225), (0.24, 0.36), (0.66, 0.80)])
    three = join([(rise, 0), (slam, 0.07)])
    n = count(three)
    three = bend(three, "Hips", SIDE, ramp(n, (0, 0), (0.15, -12), (0.25, -14), (0.36, -14), (0.62, 0)))
    three = bend(three, "Spine", SIDE, -ramp(n, (0.18, 0), (0.25, 34), (0.31, 30), (0.38, 36), (0.62, 0)))
    three = bend(three, "Head", SIDE, -ramp(n, (0.18, 0), (0.25, 30), (0.42, 34), (0.70, 0)))
    three = shift(three, z=-ramp(n, (0.25, 0), (0.30, 8), (0.38, -4), (0.62, 0)))
    three = hands(three, left=(56, 6, 58), right=(56, 6, 58), w=ramp(n, (0.03, 0), (0.12, 1), (0.17, 1), (0.23, 0)))
    three = hands(three, left=(76, 26, -30), right=(76, 26, -30), w=ramp(n, (0.18, 0), (0.25, 1), (0.36, 1), (0.58, 0)))
    k.keep("kit__combo_3", "Steel GuardBreak_A puis GroundSmash_End, deux poings levés puis abattus de chaque côté", settle(three, 0.31), impact=0.25, how="fixe")

    # --- charge relâchée : part de la charge, tout le corps pousse les deux remparts ---
    # La charge : poing droit armé derrière la hanche, le buste se vrille de plus en plus puis tremble ; 6 s jouées une fois, sans boucle
    n = 6 * FPS + 1
    t = np.arange(n) / FPS
    wound = {b: between(v, sample(rest, t, True)[b], 0.5) for b, v in still(n).items()}
    ground = {s: v * [1.25, 1.15, 1] for s, v in feet(still(n)).items()}
    twist, shake = ramp(n, (0, 0.2), (0.25, 0.5), (1.3, 1), (3.0, 1.12)), ramp(n, (0.3, 0), (1.1, 1.8)) * np.sin(2 * np.pi * 9 * t)
    wound = shift(wound, y=-9 * twist, z=-10 - 13 * twist + 0.5 * shake)
    wound = bend(wound, "Hips", SPIN, 22 * twist)
    wound = bend(wound, "Hips", SIDE, 6 + 8 * twist)
    wound = bend(wound, "Spine1", SPIN, 40 * twist + 0.8 * shake)
    wound = bend(wound, "Head", SPIN, -50 * twist)
    wound = bend(wound, "Head", SIDE, -10 * twist)
    wound = hands(wound, right=np.stack([34 + 6 * twist, -14 - 26 * twist, -40 + 4 * twist + 0.6 * shake], 1), left=np.stack([20 - 4 * twist, 40 + 6 * twist, -4 + 0 * t], 1))
    k.keep("kit__charge_hold", "attente de Steel, appuis bas, poing droit armé derrière la hanche, buste qui se vrille", pack.reach(wound, ground))
    hold = (6.0, k.ready["kit__charge_hold"])
    first = sample(hold, [1.0])
    push = part(take("Ability_Bash"), [(0, 0.33), (0.05, 0.37), (0.10, 0.455), (0.22, 0.53), (0.42, 0.68), (0.70, 1.06)])
    n = count(push)
    push[HIPS][:, :2] *= 0.35
    push = enter(push, first, 0.085)
    push = shift(push, y=ramp(n, (0.02, -6), (0.10, 28), (0.20, 36), (0.36, 24), (0.62, 0)), z=-ramp(n, (0.02, 12), (0.10, 32), (0.20, 40), (0.36, 28), (0.62, 0)))
    push = bend(push, "Hips", SIDE, ramp(n, (0, 0), (0.10, 20), (0.24, 26), (0.38, 20), (0.62, 0)))
    push = bend(push, "Head", SIDE, -ramp(n, (0, 0), (0.10, 12), (0.38, 12), (0.62, 0)))
    push = bend(push, "Hips", SPIN, ramp(n, (0.03, 0), (0.10, 10), (0.34, 10), (0.62, 0)))
    def drive(late, out, front, up):
        return np.stack([ramp(n, (0.04 + late, 30), (0.10 + late, out), (0.26 + late, out + 5)), ramp(n, (0.04 + late, 16), (0.10 + late, front), (0.26 + late, front - 6)), ramp(n, (0.04 + late, -10), (0.10 + late, up), (0.26 + late, up + 5))], 1)
    push = hands(push, left=drive(0.035, 56, 46, 26), w=ramp(n, (0.03, 0), (0.09, 1), (0.32, 1), (0.60, 0)))
    push = hands(push, right=drive(0, 68, 44, 20), w=ramp(n, (0.03, 0), (0.11, 1), (0.36, 1), (0.62, 0)))
    push = settle(push, 0.28)
    n = count(push)
    push = shift(push, z=-ramp(n, (0.03, 0), (0.09, 9), (0.32, 6), (0.55, 0)))
    flat = pack.world(*(sample(pack.model_clip("Idle_Shield_Loop", FPS), [0.0]),) * 2)
    lunge = ramp(n, (0.02, 0), (0.08, 1), (0.40, 1), (0.62, 0))
    push = aim(pack, push, M + "LeftFoot", M + "LeftToeBase", flat[M + "LeftToeBase"][0, :3] - flat[M + "LeftFoot"][0, :3], lunge)      # semelle à plat
    steps, high, w = feet(push), k.soles(pack.world(push, push)), ramp(n, (0.02, 0), (0.08, 1))
    there = steps["Left"][int(0.10 * FPS)] + [5, 30, 0]      # fente : ce pied porte la poussée, l'autre pousse sur la pointe
    steps["Left"][:, :2] += (there[:2] - steps["Left"][:, :2]) * lunge[:, None]      # pied gauche planté
    back = steps["Right"][int(0.10 * FPS)].copy()
    steps["Right"][:, :2] += (back[:2] - steps["Right"][:, :2]) * lunge[:, None]      # l'autre aussi : aucun des deux ne glisse pendant la poussée
    for side in steps:
        steps[side][:, 2] -= np.maximum(high[side], 0) * w
    for side, at in (("Right", 0.40), ("Left", 0.50)):                                # retour : un pied puis l'autre, levé
        u = np.clip((np.arange(n) / FPS - at) / 0.14, 0, 1)
        steps[side][:, 2] += 6 * np.sin(np.pi * u)
    push = pack.reach(push, steps)
    k.keep("kit__charge_release", "charge puis Steel Ability_Bash, les deux bras poussent et s'écartent", push, impact=0.10, how="fixe")
    joins["charge vers relâché"] = gaps(k.at("kit__charge_release", 0)[1], 0, pack.world(first, first), 0)

    ram = part(take("Ability_CowCatcher_Charge"), [(0, 0.12), (0.2167, 0.30), (0.2667, 0.36), (0.70, 0.86)])
    n = count(ram)
    ram = bend(ram, "Hips", SPIN, -ramp(n, (0.1, 0), (0.25, 16), (0.70, 0)))
    ram[HIPS][:, :2] = np.stack([0 * clock(ram), ramp(n, (0, 0), (0.2167, 6), (0.29, 18), (0.45, 12), (0.70, 0))], 1)     # sur place : le jeu avance le héros
    # le jeu entre à 0,217 s : poing droit armé à la hanche, puis tout le bras part avec l'épaule
    lunge = ramp(n, (0.20, 0), (0.262, 1), (0.42, 1), (0.66, 0))
    ram = bend(ram, "Spine1", SPIN, ramp(n, (0.12, 0), (0.21, 26), (0.265, -24), (0.42, -18), (0.66, 0)))
    ram = shift(ram, y=16 * lunge, z=-10 * lunge)
    ram = hands(ram, right=np.stack([ramp(n, (0.21, 48), (0.262, 54), (0.44, 56)), ramp(n, (0.21, -26), (0.262, 62), (0.44, 54)), ramp(n, (0.21, -24), (0.262, 20), (0.44, 14))], 1), w=ramp(n, (0.14, 0), (0.21, 1), (0.44, 1), (0.64, 0)))
    ram = hands(ram, left=(56, -28, -20), w=ramp(n, (0.16, 0), (0.262, 1), (0.42, 1), (0.64, 0)))
    ram = settle(ram, 0.50)
    guard = still(n)
    ram = {b: between(v, guard[b], ramp(n, (0.19, 0), (0.255, 1))) if b in LEGS else v for b, v in ram.items()}      # jambes de la garde pour la fente : les genoux ne se croisent plus
    own, base, soil = feet(ram), feet(guard), ramp(n, (0.217, 0), (0.262, 1))[:, None]
    for side, far, at in (("Left", 40, 0.44), ("Right", -38, 0.53)):      # fente : pied gauche devant, droit derrière, plantés ; puis un pas chacun
        s = ramp(n, (at, 0), (at + 0.16, 1))[:, None]
        spot = base[side] + np.array([0, far, 0]) * (1 - s) + np.array([0, 0, 10]) * np.sin(np.pi * s)
        own[side] = own[side] * (1 - soil) + spot * soil
    k.keep("kit__dash_attack", "Steel CowCatcher_Charge, poing droit tendu derrière l'épaule, fente plantée", pack.reach(ram, own), impact=0.2667, how="fixe")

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
    # la chute ne dure que deux à quatre images : le corps pique déjà, poings devant, jambes dans le sillage
    fall = bend(fall, "Hips", SIDE, 42.0)
    fall = bend(bend(fall, "Spine1", SIDE, 8.0), "Head", SIDE, -34.0)
    for side, sign, thigh, shin in (("Left", 1, (0.16, -0.62, -0.77), (0.06, -0.86, -0.50)), ("Right", -1, (0.20, -0.30, -0.93), (0.08, -0.92, -0.38))):
        fall = aim(pack, fall, M + side + "UpLeg", M + side + "Leg", np.multiply(thigh, (sign, 1, 1)), np.ones(n))
        fall = aim(pack, fall, M + side + "Leg", M + side + "Foot", np.multiply(shin, (sign, 1, 1)), np.ones(n))
    fall = hands(fall, left=(40, 54, 0), right=(40, 54, 0))
    k.keep("kit__plunge", "Steel GroundSmash_Loop, corps en piqué, deux poings tendus devant", fall, loop=True, feet=False)

    # --- garde : avant-bras croisés devant le visage, appuis bas et larges ---
    def block(tracks, w, a):
        """Haut du corps en garde pour la part w ; a : respiration."""
        for bone, axis, deg in (("Hips", SIDE, -4), ("Spine1", SIDE, -8), ("Head", SIDE, -6)):
            tracks = bend(tracks, bone, axis, deg * w)
        rise = 1.2 * np.sin(a)
        return hands(tracks, left=np.stack([-12 + 0 * a, 40 + 0 * a, 8 + rise], 1), right=np.stack([-12 + 0 * a, 33 + 0 * a, 0 + rise], 1), w=w)

    wide = lambda goals: {s: v * [1.35, 1.2, 1] for s, v in goals.items()}
    raw = take("Ability_Block_Idle")
    n = int(round(raw[0] * FPS / 2)) * 2 + 1
    a = 2 * np.pi * np.arange(n) / (n - 1)
    shell = sample(raw, np.linspace(0, raw[0], n))
    shell = {b: np.concatenate([v[:-1], v[:1]]) for b, v in shell.items()}
    steady = wide({s: np.repeat(v[:1], n, 0) for s, v in feet(shell).items()})
    shell = block(shift(shell, z=-14 + 0.8 * np.sin(a)), np.ones(n), a)
    k.keep("kit__guard_hold", "Steel Ability_Block_Idle, avant-bras croisés, appuis bas", pack.reach(shell, steady), loop=True)
    kept = {b: v[:1] for b, v in k.ready["kit__guard_hold"].items()}

    n = int(round(0.5 * FPS)) + 1
    lift = {b: between(v, np.repeat(kept[b], n, 0), ramp(n, (0, 0.15), (0.10, 1))) for b, v in still(n).items()}
    from_feet, to_feet = feet(still(n)), feet({b: np.repeat(v, n, 0) for b, v in kept.items()})
    w = ramp(n, (0, 0), (0.10, 1))[:, None]
    hop = np.stack([0 * w[:, 0], 0 * w[:, 0], 7 * np.sin(np.pi * w[:, 0])], 1)
    lift = shift(lift, z=-ramp(n, (0.02, 0), (0.12, 9), (0.28, 0)))
    lift = bend(lift, "Spine1", SIDE, ramp(n, (0.02, 0), (0.12, 10), (0.28, 0)))
    k.keep("kit__guard_up", "de l'attente à la garde, les avant-bras claquent devant le visage", pack.reach(lift, {s: from_feet[s] * (1 - w) + to_feet[s] * w + hop for s in from_feet}))
    joins["garde levée (fin) vers garde"] = gaps(k.at("kit__guard_up", 0.5)[1], 0, k.at("kit__guard_hold", 0)[1], 0)

    raw = pack.model_clip("Walk_Carry_Loop", FPS)
    n = count(raw[1])
    march, a = copy(raw[1]), 2 * np.pi * np.arange(n) / (n - 1)
    steps = feet(march)
    for bone in march:
        if bone != HIPS and bone not in LEGS and bone in kept:
            march[bone] = np.repeat(kept[bone], n, 0)
    march = block(shift(march, z=-12), np.ones(n), 2 * a)
    march = {b: np.concatenate([v[:-1], v[:1]]) for b, v in pack.reach(march, steps).items()}
    k.keep("Walk_Carry_Loop", "jambes de la marche du modèle, bassin bas, avant-bras croisés", march, loop=True)

    # --- ultime : ramassé, poings au ciel, puis les deux poings plantés au sol. Le jeu le lance à 0,25 s (impact 0,30 - avance 0,05) ---
    smash = take("Ability_GroundSmash_End")
    sky = {b: v.copy() for b, v in sample(smash, [0.05]).items()}
    sky[HIPS][:, :2] = 0
    def reared(n, w):
        up = {b: np.repeat(v, n, 0) for b, v in sky.items()}
        up = bend(bend(up, "Hips", SIDE, -8 * w), "Spine1", SIDE, -12 * w)
        return hands(up, left=(20, -8, 62), right=(20, -8, 62))
    n = int(round(0.5333 * FPS)) + 1
    wind = {b: between(v, reared(n, ramp(n, (0.2, 0.3), (0.48, 1)))[b], ramp(n, (0.10, 0), (0.30, 1))) for b, v in still(n).items()}
    wind = shift(wind, z=-ramp(n, (0, 0), (0.12, 30), (0.28, 0), (0.48, -4)))
    wind = bend(wind, "Hips", SIDE, ramp(n, (0, 0), (0.12, 20), (0.28, 0)))
    wind = hands(wind, left=(46, -6, -44), right=(46, -6, -44), w=ramp(n, (0, 0), (0.12, 1), (0.24, 0)))
    k.keep("kit__ult_windup", "ramassé, puis les deux poings montent au ciel, corps arqué", wind)
    last = {b: v[-1:] for b, v in k.ready["kit__ult_windup"].items()}

    ult = part(smash, [(0, 0.05), (0.25, 0.07), (0.275, 0.21), (0.40, 0.30), (0.56, 0.48), (0.74, 0.66), (0.96, 0.80)])
    n = count(ult)
    ult[HIPS][:, :2] = 0
    ult = {b: between(np.repeat(last[b], n, 0), v, ramp(n, (0.25, 0), (0.275, 1))) for b, v in ult.items()}
    down = ramp(n, (0.25, 0), (0.275, 1), (0.50, 1), (0.80, 0))
    ground = feet(ult)
    base = {s: v.copy() for s, v in ground.items()}
    ground["Left"] = base["Left"] + np.stack([12 * down, 22 * down, 0 * down], 1)
    ground["Right"] = base["Right"] + np.stack([-10 * down, -22 * down, 0 * down], 1)
    ult = shift(ult, y=ramp(n, (0.25, 0), (0.30, 10), (0.50, 6), (0.84, 0)), z=ramp(n, (0.25, 0), (0.275, -24), (0.35, -6), (0.43, -22), (0.52, -14), (0.80, 0)))
    # finale propre à l'ultime : un seul poing planté, l'épaule droite plonge, le bras gauche reste haut et ouvert
    ult = bend(ult, "Hips", SIDE, -14 * down)
    ult = bend(ult, "Hips", ROLL, -8 * down)
    ult = bend(ult, "Spine1", SPIN, -24 * down)
    ult = bend(ult, "Spine1", ROLL, -12 * down)
    ult = bend(ult, "Spine1", SIDE, -18 * down)
    ult = bend(ult, "Neck", SIDE, -26 * down)
    ult = bend(ult, "Head", SIDE, -22 * down)
    fists = ramp(n, (0.25, 0), (0.275, 1), (0.48, 1), (0.70, 0))
    thud = ramp(n, (0.30, 0), (0.37, 5), (0.45, 0))
    ult = place(ult, right=np.stack([42 + 0 * thud, 44 + 0 * thud, 11 + thud], 1), w=fists)
    sway = np.sin(2 * np.pi * (clock(ult) - 0.30) / 0.5)
    ult = hands(ult, left=np.stack([62 + 0 * sway, -26 + 3 * sway, ramp(n, (0.25, 50), (0.30, 34), (0.37, 46), (0.55, 40))], 1), w=ramp(n, (0.25, 0), (0.285, 1), (0.52, 1), (0.84, 0)))
    k.keep("kit__ultimate", "Steel GroundSmash_End, poing droit planté au sol, bras gauche haut et ouvert, bassin qui rebondit, redressé dès 0,50 s", stand(settle(pack.reach(ult, ground), 0.62), 0.30, 0.60), impact=0.30, how="fixe")
    joins["élan de l'ultime (0,48) vers ultime (0,25)"] = gaps(k.at("kit__ult_windup", 0.48)[1], 0, k.at("kit__ultimate", 0.25)[1], 0)

    # --- réception de la plongée : le jeu l'ouvre sur l'image 0, sans fondu ; poings à un souffle du sol, choc, rebond du poids, puis garde ---
    pound = part(smash, [(0, 0.19), (0.035, 0.23), (0.16, 0.32), (0.34, 0.50), (0.56, 0.72), (0.72, 0.80)])
    n = count(pound)
    pound[HIPS][:, :2] = 0
    down = ramp(n, (0, 0.85), (0.035, 1), (0.30, 1), (0.60, 0))
    ground = feet(pound)
    ground = {"Left": ground["Left"] + np.stack([14 * down, 24 * down, 0 * down], 1), "Right": ground["Right"] + np.stack([-12 * down, -24 * down, 0 * down], 1)}
    pound = shift(pound, y=8 * down, z=ramp(n, (0, -8), (0.04, -28), (0.13, -8), (0.22, -24), (0.33, -15), (0.60, 0)))
    for bone, deg in (("Hips", 14), ("Spine1", 24), ("Neck", 26), ("Head", 22)):
        pound = bend(pound, bone, SIDE, -deg * down)
    thud = ramp(n, (0, 12), (0.035, 0), (0.06, 0), (0.13, 7), (0.21, 0))
    pound = place(pound, left=np.stack([48 + 0 * thud, 40 + 0 * thud, 11 + thud], 1), right=np.stack([48 + 0 * thud, 40 + 0 * thud, 11 + thud], 1), w=ramp(n, (0, 1), (0.27, 1), (0.52, 0)))
    k.keep("kit__plunge_land", "Steel GroundSmash_End, deux poings au sol de part et d'autre, genoux pliés, tête levée, poids qui rebondit", stand(settle(pack.reach(pound, ground), 0.42), 0.035, 0.38), impact=0.0, how="fixe")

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

    # --- mort : touchée de dos, genou à 0,45 s, mains au sol à 0,75 s, puis le corps se couche sur le flanc et un dernier bras retombe (le jeu le joue environ 1,35 fois plus vite) ---
    n = int(2.4 * FPS) + 1
    up = still(n)
    dead = k.take("SK_DramaticDeath_10", "dramatic")      # Darkania Works (CC-BY) : seulement la chute, 21,3 à 23,1 s, puis le relâchement, 25,5 à 26,7 s
    fell = join([(part(dead, [(0, 21.35), (0.14, 21.62), (0.36, 22.05), (0.48, 22.35), (0.78, 23.15)]), 0), (part(dead, [(0, 25.45), (0.50, 26.25), (0.72, 26.6), (1.32, 26.77)]), 0.40)])
    late = n - count(fell)
    fell = {b: np.concatenate([np.repeat(v[:1], late, 0), v]) for b, v in fell.items()}
    fell[HIPS][:, :2] += up[HIPS][0, :2] + [0, -4] - fell[HIPS][0, :2]
    fall = {b: between(up[b], fell[b], ramp(n, (0.04, 0), (0.44, 1))) for b in up if b in fell}
    fall = bend(fall, "Spine1", SIDE, -ramp(n, (0, 0), (0.09, 20), (0.32, 0)))      # le choc d'abord

    def touch(tracks):
        dst = pack.world(tracks, tracks)
        low = [v for v in k.soles(dst).values()] + [dst[M + b][:, 2] - r for b, r in (("Hips", 13), ("LeftLeg", 7), ("RightLeg", 7), ("Spine2", 12), ("Head", 9), ("LeftHand", 4), ("RightHand", 4))]
        return np.min(low, axis=0)
    fall = shift(fall, z=-touch(fall))
    k.keep("Death01", "attente de Steel : genou à terre, puis DramaticDeath_10 : mains au sol, flanc, dernier bras qui retombe", fall)

    for name in ("kit__combo_1", "kit__combo_2", "kit__combo_3", "kit__charge_release", "kit__ultimate", "kit__plunge_land", "kit__dash_attack", "kit__run_stop", "kit__hit_front", "kit__hit_heavy"):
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
