"""Équilibre visé de chaque famille de sons : part d'énergie (%) dans le sub, le grave, le médium, la présence et l'air.

C'est la direction sonore en chiffres : le coup garde du poids sans cacher son métal, une petite enceinte entend encore l'impact,
chaque héros a sa couleur. Première règle qui correspond, dans l'ordre. None : la recette décide seule.
"""
import re

import numpy as np

#                    sub gra méd pré air    (20-90, 90-300, 300-1500, 1500-5000, 5000-20000 Hz)
REGLES = [
    (r"^reception_dure_breche", (14, 26, 34, 20, 6)),
    (r"^pas_|^reception_dure", (24, 32, 28, 13, 3)),
    (r"^wave_start|^hero_lock|^gate_open|^transformation|^rarete_4", (24, 26, 30, 14, 6)),
    (r"^level_up", (12, 20, 38, 19, 11)),
    (r"^rebond_", (8, 17, 36, 27, 12)),
    (r"^forge_frappe|^trempe", (12, 22, 26, 25, 15)),
    (r"^imp_heros_fantassin", (2, 8, 24, 38, 28)), (r"^imp_heros_severe", (6, 26, 40, 20, 8)),
    (r"^imp_heros_demain", (1, 5, 15, 31, 48)), (r"^imp_heros_breche", (10, 30, 42, 15, 3)),
    # Chaque ennemi a sa balance : on sait ce que l'on touche sans regarder
    (r"^imp_faucheur_claque", (0, 3, 14, 48, 35)), (r"^imp_faucheur_masse", (6, 26, 46, 18, 4)),
    (r"^imp_tireur_claque", (1, 22, 50, 20, 7)), (r"^imp_tireur_masse", (12, 48, 33, 6, 1)),
    (r"^imp_tank_claque", (6, 34, 40, 16, 4)), (r"^imp_tank_masse", (30, 42, 22, 5, 1)),
    (r"^imp_petard_claque", (0, 4, 66, 25, 5)), (r"^imp_petard_masse", (5, 28, 58, 8, 1)),
    (r"^imp_fissureur_claque", (4, 18, 30, 33, 15)), (r"^imp_fissureur_masse", (34, 34, 20, 10, 2)),
    (r"^imp_soigneur_claque", (0, 3, 32, 50, 15)), (r"^imp_soigneur_masse", (8, 22, 50, 18, 2)),
    (r"^imp_volant_claque", (0, 2, 9, 34, 55)), (r"^imp_volant_masse", (6, 40, 26, 20, 8)),
    (r"^imp_arpenteur_claque", (0, 1, 10, 56, 33)), (r"^imp_arpenteur_masse", (3, 12, 45, 32, 8)),
    (r"^imp_bourdon_claque", (3, 28, 54, 13, 2)), (r"^imp_bourdon_masse", (20, 52, 25, 3, 0.5)),
    (r"^imp_glaneur_claque", (1, 6, 28, 38, 27)), (r"^imp_glaneur_masse", (8, 20, 40, 24, 8)),
    (r"^(imp|boss_impact)_contremaitre", (24, 20, 23, 25, 8)), (r"^(imp|boss_impact)_grand_recycleur", (18, 14, 28, 23, 17)),
    (r"^(imp|boss_impact)_mere_crachat", (26, 44, 23, 6, 1)), (r"^(imp|boss_impact)_astrarique", (14, 16, 46, 18, 6)),
    (r"^bos_contremaitre_(phase|intro|stunned|step)", (24, 20, 22, 25, 9)), (r"^bos_grand_recycleur_(phase|intro|stunned|step)", (24, 15, 26, 20, 15)),
    (r"^bos_mere_crachat_(phase|intro|stunned|step)", (24, 42, 27, 6, 1)), (r"^bos_astrarique_(phase|intro|stunned)", (15, 17, 48, 16, 4)),
    (r"^impact_(feu|faille|foudre)$", (3, 13, 34, 31, 19)),
    (r"^enemy_\w+_death$|^enemy_die$|posture_brisee|wall_slam|volant_impact|tank_masse", (20, 25, 30, 18, 7)),
    (r"_frappe$|enemy_tireur_shot", (5, 20, 40, 25, 10)),
    (r"^petard_explosion$", (19, 19, 22, 23, 17)),
    (r"explosion$", (24, 21, 23, 19, 13)),
    (r"eruption$|projectile_impact|fonte_vague", (34, 26, 21, 12, 7)),
    (r"^bos_\w+_death$|corpse_fall|^boss_slam$|^boss_impact_", (38, 25, 19, 12, 6)),
    (r"^bos_\w+_(phase|intro|stunned|step)$|charge_depart|grappin", (27, 26, 26, 14, 7)),
    (r"^bos_contremaitre_hit$", (12, 22, 28, 28, 10)), (r"^bos_grand_recycleur_hit$", (4, 12, 32, 32, 20)),
    (r"^bos_mere_crachat_hit$", (14, 42, 34, 8, 2)), (r"^bos_astrarique_hit$", (3, 10, 54, 25, 8)),
    (r"^bos_contremaitre_(attack|strike)_", (19, 21, 24, 26, 10)), (r"^bos_grand_recycleur_(attack|strike)_", (15, 16, 28, 25, 16)),
    (r"^bos_mere_crachat_(attack|strike)_", (22, 40, 29, 8, 2)), (r"^bos_astrarique_(attack|strike)_", (12, 18, 44, 19, 7)),
    (r"^bos_\w+_(attack|strike)_", (18, 25, 28, 20, 9)),
    (r"^ultimate$|_ult_release$", (30, 24, 23, 15, 8)),
    (r"_ult_windup$", (9, 22, 38, 23, 8)),
    (r"(finisher|plunge)$|emprise_burst|severe_(onde|couronne)|breche_shockwave", (26, 24, 26, 16, 8)),
    (r"_thrust$|emprise_rip|breche_lance|demain_(echo|retour)", (13, 21, 33, 22, 11)),
    (r"^hit$", (13, 21, 28, 25, 13)),
    (r"^(hurt|hurt_heavy)$", (24, 38, 31, 6, 1)),
    (r"^hurt_light$", (8, 40, 42, 8, 2)),
    (r"^crit$|^reflect$|blade_catch|esquive_lue", (8, 10, 22, 38, 22)),
    (r"_(impact|coup)$", (18, 23, 28, 20, 11)),
    (r"_(swing|spin|blade_throw|envol|glisse|outils|pose|saut)$|^dash$|_dash$|^blade_throw$", (3, 15, 42, 28, 12)),
    (r"^breche_parade$", (2, 7, 32, 44, 15)),
    (r"shield_block|bulwark|garde|parade", (16, 25, 32, 19, 8)),
    (r"_charge$|braise$|fireball|skill_layer", (12, 28, 36, 16, 8)),
]

# Le choc doit rester devant ce qui le suit, de tant de dB (banc.devant), une fois la balance faite
DEVANT = [
    (r"^demain_saut$", 10), (r"^gate_open$", 2), (r"_attack_(chain|ram|furnace|alignment|brood|gulp|magnet|meltdown)$", 3), (r"^imp_|^impact_|_impact$|_coup$|^hit$|^crit$|^hurt", 7), (r"_swing$|^blade_throw|_blade_throw$|_lance$", 7),
    (r"explosion$|tank_masse|_frappe$|^reception_dure|^boss_impact_|_hit$|_finisher$|_ult_release$", 5), (r"^enemy_\w+_death$|^enemy_die$", 3),
]

# Couleur du héros, en dB par bande, ajoutée au profil
TEINTE = {"fantassin": (-1, -3, 0, 3, 2), "severe": (0, 2, 3, -3, -3), "demain": (-5, -3, -1, 3, 6), "breche": (2, 3, -1, -3, -6)}


def cible(nom):
    for motif, p in REGLES:
        if re.search(motif, nom):
            p = np.array(p, float)
            for h, t in TEINTE.items():
                if nom.startswith((h, "reception_dure_" + h)):
                    p = p * 10 ** (np.array(t) / (6 if nom.startswith("reception") else 10))
            return p / p.sum()
    return None
