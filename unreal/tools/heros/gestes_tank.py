"""Gestes du Tank, pris à Steel (Paragon) : composition, en Python ordinaire.

  BS_HEROS_GLB=<enm_tank_tripo_rig.glb> python gestes_tank.py <BS_Packs/Saved/reciblage/tank> <clips_tank.json> <chiffres.json>
Les temps viennent du jeu (enemies.json > tank) : annonce 0,8 s (le jeu étire `attack_windup`), coup au début d'`attack`, reprise 1,0 s.
Repère : composant d'Unreal, cm, face à +Y, gauche +X. Aucun geste de pack n'entre dans le dépôt (licence Unreal).
"""
import sys

import numpy as np

from controler_packs import FPS, between, part, ramp, sample
from monstres import Forge

DROP = 9         # images de la chute du coup, dans l'annonce
SIDE, SPIN, ROLL = (-1, 0, 0), (0, 0, 1), (0, 1, 0)


def bake(folder, out_json, notes):
    k = Forge(folder)
    take, bend = (lambda n: k.take("steel__" + n)), k.bend
    count = lambda tracks: len(tracks["hips"])

    def upright(tracks, w=1.0):
        """Le pack voûte Steel ; le Tank reste une masse large et droite, casque visible au-dessus du plastron."""
        return bend(bend(tracks, "torso", SIDE, -13 * np.asarray(w)), "head", SIDE, -6 * np.asarray(w))

    idle = k.ground(upright(take("Steel_Idle_Combat")[1]))
    k.keep("idle", "Steel_Idle_Combat, buste redressé", idle, loop=True)
    span = k.ready["idle"][0]
    guard = lambda n: sample((span, idle), (np.arange(n) - (n - 1)) / FPS, True)      # finit sur l'image 0 de l'attente

    walk = take("Steel_Walk_Fwd_Combat")
    n = 2 * int(round(0.97 * FPS / 2))
    move = sample(walk, np.linspace(0, walk[0], n + 1), True)
    move = {b: np.concatenate([v[:-1], v[:1]]) for b, v in move.items()}
    a = 2 * np.pi * np.arange(n + 1) / n
    move = upright(move, 0.8)
    move = bend(bend(move, "torso", ROLL, 4 * np.sin(a)), "torso", SPIN, 5 * np.sin(a + 0.5))      # la masse roule d'une jambe sur l'autre
    k.keep("move", "Steel_Walk_Fwd_Combat, 0,97 s, épaules qui roulent", k.ground(move), loop=True)

    # Annonce : il se tasse, lève bouclier et poing, puis tremble au sommet
    top = {b: v for b, v in sample(take("Steel_Ability_GroundSmash_End"), [0.0]).items()}
    n = n_wind = 48
    stand = {b: np.repeat(v[:1], n + 1, 0) for b, v in idle.items()}
    high = {b: np.repeat(v, n + 1, 0) for b, v in top.items()}
    w = ramp(n + 1, (0.10, 0), (0.50, 1))
    wind = k.over(stand, high, w=w)
    sink = ramp(n + 1, (0, 0), (0.14, 1), (0.42, 0))
    wind = bend(wind, "torso", SIDE, 14 * sink - ramp(n + 1, (0.3, 0), (0.55, 8), (0.8, 13)))
    shake = ramp(n + 1, (0.5, 0), (0.62, 1)) * np.sin(np.arange(n + 1) / FPS * 2 * np.pi * 11)
    wind = bend(wind, "torso", ROLL, 1.0 * shake)

    # Coup : tout le poids tombe ; écrasement à 0,15 s, tenu, puis il se relève lentement
    slam = part(take("Steel_Ability_GroundSmash_End"), [(0, 0), (0.05, 0.02), (0.15, 0.16), (0.24, 0.24), (0.58, 0.52), (1.17, 0.80)])
    n = count(slam)
    legs = {b: np.repeat(v[:1], n, 0) for b, v in idle.items()}
    slam = {b: between(k.over(legs, slam)[b], v, ramp(n, (0.02, 0), (0.15, 1))) for b, v in slam.items()}
    slam = bend(slam, "torso", SIDE, ramp(n, (0, -13), (0.10, 0)))
    for f in range(3, 11):                     # le reciblage retourne les bras en une image : un arc régulier à la place
        for bone in ("arm_L", "arm_R", "forearm_R"):
            slam[bone][f] = between(slam[bone][2:3], slam[bone][11:12], np.array([((f - 2) / 9) ** 1.3]))[0]
    stay = ramp(n, (0.02, 0), (0.15, 1), (0.66, 1), (1.15, 0))                                      # accroupi, pas plié en deux : le casque et le bouclier restent face au joueur
    slam = bend(bend(slam, "torso", SIDE, -50 * stay), "head", SIDE, -20 * stay)
    for bone in slam:
        if bone.endswith("_L") and ("arm" in bone or "hand" in bone) or "shield" in bone or "bouclier" in bone:
            slam[bone] = between(slam[bone], np.repeat(idle[bone][:1], n, 0), 0.75 * stay)
    end = guard(n)
    slam = {b: between(v, end[b], ramp(n, (0.66, 0), (1.15, 1))) for b, v in slam.items()}
    # Le jeu blesse à la fin de l'annonce (vu en jeu : le sol éclatait bras encore levés) : la chute du coup tient dans ses
    # dernières images, l'écrasement tombe avec les dégâts. L'annonce garde sa durée, sa tenue est plus courte d'autant
    wind = sample(((len(wind["hips"]) - 1) / FPS, wind), np.linspace(0, 1, n_wind - DROP + 1) * (n_wind / FPS), False)
    wind = {b: np.concatenate([v[:-1], slam[b][:DROP + 1]]) for b, v in wind.items()}
    slam = {b: v[DROP:] for b, v in slam.items()}
    k.keep("attack_windup", "Steel_Ability_GroundSmash_End, pose levée, jambes de l'attente, puis la chute", k.ground(wind))
    k.keep("attack", "Steel_Ability_GroundSmash_End, écrasement au début", k.ground(slam), impact=0.0)

    # Bouclier levé : il s'ancre derrière
    block = {b: np.repeat(v[:1], 27, 0) for b, v in take("Steel_Ability_Block_Idle")[1].items()}
    stand = {b: np.repeat(v[:1], 27, 0) for b, v in idle.items()}
    w = ramp(27, (0, 0), (0.26, 1))
    shield = {b: between(stand[b], v, w) for b, v in block.items()}
    k.keep("shield_up", "Steel_Ability_Block_Idle, entrée 0,26 s", k.ground(bend(shield, "torso", SIDE, -6 * w)))

    hit = part(take("Steel_HitReact_Front"), [(0, 0.03), (0.07, 0.13), (0.33, 0.55)])
    n = count(hit)
    end = guard(n)
    hit = {b: between(v, end[b], ramp(n, (0.10, 0), (0.33, 1))) for b, v in hit.items()}
    hit = bend(hit, "torso", SIDE, -9 * ramp(n, (0, 0), (0.05, 1), (0.12, 1), (0.33, 0)))
    k.keep("hit", "Steel_HitReact_Front, resserré", k.ground(hit))

    # Mort : les genoux cèdent, il tient une seconde de trop, puis s'abat face contre terre, le bouclier sous lui
    fall = part(take("Steel_Knockdown_Enter"), [(0, 0.03), (0.30, 0.30), (0.45, 0.40), (1.4, 0.47)])
    n = count(fall)
    fall = {b: between(np.repeat(idle[b][:1], n, 0), v, ramp(n, (0, 0), (0.12, 1))) for b, v in fall.items()}
    fall["hips"][:, :2] = idle["hips"][:1, :2] + 0.3 * (fall["hips"][:, :2] - idle["hips"][:1, :2])
    fall = bend(fall, "torso", SIDE, -16 * ramp(n, (0.38, 0), (0.56, 1)) * (1 - ramp(n, (0.60, 0), (0.80, 1))))      # dernier sursaut avant de tomber
    s = np.clip((np.arange(n) / FPS - 0.60) / 0.34, 0, 1)
    tip = 62 * s ** 2.2 - 5 * np.sin(np.pi * np.clip((np.arange(n) / FPS - 0.94) / 0.2, 0, 1))      # accélère comme une masse, puis rebondit un peu
    fall = bend(bend(fall, "hips", SIDE, tip), "hips", ROLL, 9 * s ** 2)
    low = k.above(fall)
    fall["hips"][:, 2] -= low
    k.keep("death", "Steel_Knockdown_Enter, puis bascule vers l'avant", fall)
    k.finish("du Tank repris de Steel", "tools/heros/gestes_tank.py", out_json, notes)


if __name__ == "__main__":
    bake(*sys.argv[1:4])
