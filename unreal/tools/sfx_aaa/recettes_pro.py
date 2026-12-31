"""Les 254 bruitages : quelles prises, posées comment. Une à trois couches : une prise mène, les autres lui donnent du corps ou du détail.

Un numéro = une prise Sonniss GDC, un morceau de nom = la banque du PC (BOOM Library, Flame Sound, 99Sounds…). « #2 » : son deuxième coup.
Première couche = celle qu'on reconnaît. Les autres se tiennent dessous (dB négatifs).
"""
import json
import os
import re

from pro import RECETTES, D, L, son

HEROS = {"fantassin": "fantassin", "severe": "severe", "demain": "demain_9", "breche": "breche"}


def elan(h):
    """Durée réelle de la préparation de l'ultime (données du jeu) : la montée finit quand le coup part."""
    with open(os.path.join(D.ROOT, "assets", "data", "heroes", HEROS[h] + ".json"), encoding="utf-8") as f:
        return float(json.load(f)["ultimate"]["windup"])


def chute(boss):
    """Instant où le corps du boss touche le sol dans l'animation (bosses.json > death_impacts)."""
    trouve = []

    def fouille(v, dedans=False):
        for k, w in (v.items() if isinstance(v, dict) else enumerate(v) if isinstance(v, list) else ()):
            if dedans and k == "death_impacts":
                trouve.extend(w)
            fouille(w, dedans or k == boss)

    with open(os.path.join(D.ROOT, "assets", "data", "bosses.json"), encoding="utf-8") as f:
        fouille(json.load(f))
    fort = max(trouve, key=lambda i: i["power"])
    return float(fort["at_s"] if "at_s" in fort else 2.4 * fort["t"])


# --- Matières : des prises voisines, le jeu passe de l'une à l'autre --------------------------------------------------
TRANCHE = "592 1232 4029 6105 5156 206 2362"                       # la lame entre dans le corps
CHAIR = "4029 206 4030 5154 4496 6467"                             # viande, sang
POING = "81 5232 4792 PUNCH-Stubby 2375 5692 5690"                 # le coup sourd
GRAVE = "4824 3738 1951 HIT-Massive_01 IMPACT_LOW-Punch_Stomp"     # poids sous un gros coup
FER = "5578 591 2784 2772 5577 1163"                               # fer contre fer
AIR = "0848 1391#5 2103 6035#2 2102 6711"                              # une arme fend l'air, vite
AIR_LOURD = "2102 1390 0483 3454 2100"                             # une arme lourde fend l'air
ACIER = "174 4911 594 1895"                                        # l'acier chante en passant
FEU = "FIRE-Impact_2_Medium FIREBrst_SWEETENER Impact_Mid_Flame fire_fireball"
FLAMME = "FIREWhsh_WHOOSH-Fire_Torch 1978 195 5203"
ARC = "4789 194 769 5340 5343"
ZAP = "WHSH_ZAP-High_Whining TRANSITION-Zap_Tent_Movement_02 ZAP-Warp Zap_Tonal_Noise_Arrow_Fast_01"
GRESILLE = "5342#2 5343 194 5342#1 769"                             # l'arc qui crépite, seulement l'aigu
FOUDRE = "Lightning_Strike_01 Lightning_Strike_02 Lightning_Strike_03"
PIERRE = "6484 2402 2394 3130 439 IMPACT-Rock_B00M"
GRAVATS = "2400 2401 5178 1184 1157 6485"
TOLE = "Impact_Container_Door Impact_Car_Hood 4016 Impact_Hammer_Rattle"
CLOCHE_FER = "Metal_Massive_Gas_Bottle Metal_Hit_Large_Damper 3313 1950"
CHAINE = "CHAINImpt_HIT-Metal_Crash 6107 2186"
VERRE = "3689 6803 GLASCrsh_IMPACT-Glass 4823"
GLU = "2099 5183 1149 4030 IMPACT-Bubbles"
EAU = "0403 0197 0649 1229 2099"
MECA = "0431 1192 1245 1191 4268"

# === HÉROS ============================================================================================================
# Fantassin : l'acier. Sévère : le feu. Demain-9 : l'arc électrique. Brèche : la pierre et le fer.

# --- Coups portés, communs
son("dash", 5, L("0848 1391#5 6711 2103 6035#2"), long=0.5)
son("blade_throw", 4, L("4794 3028 2101 4911"), long=0.55)
son("blade_catch", 4, L("5578 2784 591#3 1230"), long=0.4)
son("esquive_lue", 4, L("3430 3429 2101 6710"), L("2029#2 4021", -10, d=0.4), long=0.45)
son("ultimate", 3, L("1997 0492 1168"), L("HIT-Massive_01 CINEMATIC_HIT-AGGRESSIVE_Martyr WHOOSH_HIT-Aggressive_Liftoff", -3), L("3325 4575 1943", -6), long=3.2)
son("shield_block", 4, L("591#1 591#3 4341 5577"), L("5692 81#1", -5), long=0.8)
son("bulwark_pulse", 4, L("ZAP-Warp HIT_SOFT-Iridium"), L("4341 591#2", -7), long=0.9)
son("wall_slam", 5, L("6805 6484#2 2393 2392 6178#1"), L("5231 81#2 4102", -2), long=0.6)
son("hurt", 5, L("81 5690 5232 4102"), L("5576 2782", -10), long=0.4)
son("hurt_light", 5, L("2375 81 5689 4091 4792"), long=0.3)
son("hurt_heavy", 4, L("5692 HIT-Aggressive_Gut_Punch PUNCH-Stubby 2373"), L("4957 5575 5577", -7), long=0.7)
for _h, _t in (("fantassin", "5577 5575 591#4"), ("severe", "FIREBrst_SWEETENER"), ("demain_9", "5343 2055"), ("breche", "6484#1 6484#3 2402")):
    son("reception_dure_" + _h, 4, L("4102 4104 5231 4101 6155#1"), L(_t, -5, d=0.4), long=0.55)

# --- L'arme passe
son("fantassin_swing", 6, L("174 2103 4911 594#3 24#1 24#4"), L(AIR, -3), long=0.42)
son("severe_swing", 6, L("FIREWhsh_WHOOSH-Fire_Torch 5203"), L(AIR, -4), long=0.45)
son("demain_swing", 6, L("WHSH_ZAP-High_Whining TRANSITION-Tonal_Noise_Arrow_Fast_02", d=0.3), L(AIR, -2), long=0.38)
son("breche_swing", 6, L("2102 4278 6712 1390", cale="pic"), L("4276 5131", -9, cale="pic"), long=0.55)

# --- L'arme touche. Le jeu joue l'arme, la matière et le volume ensemble : ici, seulement l'arme et le corps qui encaisse, queue entière.
CORPS = "4090#1 2053 4089#1 4090#4 2373 4089#4 2362"                 # os, viande, choc sourd : un corps qui encaisse
GRAVE = "HIT-Sub_Effect_02 4090#1 HIT-Boom_14 4089#1"                   # la pression dans le ventre, brève
SALLE = "TAIL-Washed_Out_Slam TAIL-Reverb_Metal_01"                    # le lieu qui répond, vraies queues de banque
son("hit", 8, L("6390 1232 592 6105 5156 206"), L(CORPS, -2), L(GRAVE, 1, lp=100, d=0.16), long=0.6, T=0.012, coup=-16.6, chute=(45, 80), part=0.55, stereo=True, eclats=("5156 206 592 1232 6105 6390", -9))
son("crit", 6, L("4031 5668 6013 592#4"), L("5154 6467 4090 2940", -2), L("5692 PUNCH-Stubby 2053", -1), L(GRAVE, 2, lp=100, d=0.22), L(SALLE, -15, t=0.03, d=0.7, hp=150), long=0.6, T=0.012, coup=-17.0, chute=(45, 80), part=0.55, stereo=True, eclats=("5668 6013 592#4 4031 5154", -7))
son("finisher", 4, L("HIT_AGGRESSIVE-Slap_My_Crunch_Up PUNCH-Stubby HIT-Slam_10 1979"), L("592 5156 5154 206", -2), L(GRAVE, 2, lp=90, d=0.31), L(SALLE, -11, t=0.03, d=1.3, hp=150), long=1.5, T=0.012, coup=-13.2, part=0.55, stereo=True, eclats=("592 5156 5154 206 1232", -8))
son("fantassin_impact", 8, L("6390 1232 592#1 6105 592#4 5156 3510 206"), L(CORPS, -2), L("5668 4496#2 1895#3 0632", -7), L(GRAVE, 1, lp=100, d=0.16), long=0.6, T=0.012, coup=-17.0, chute=(45, 80), part=0.55, stereo=True, eclats=("5668 592#1 1895#3 6105 592#4 1232", -9))
son("severe_impact", 6, L("fire_fireball Impact_Mid_Flame FIREBrst_SWEETENER FIRE-Impact_2_Medium 1978", d=0.7), L(CORPS, 0), L("FIRESizz_Grease 0401", -10, hp=1800, d=0.6), L(GRAVE, 1, lp=100, d=0.16), long=0.65, T=0.012, coup=-16.6, chute=(45, 80), part=0.55, stereo=True, eclats=("FIRESizz_Grease 0401 FIREBrst_SWEETENER", -9))
son("demain_impact", 6, L("0189 5210 Lightning_Strike_02 1071 5340#2 Lightning_Strike_03", d=0.7), L("PUNCH-Stubby 2053 4089#1 4090", 0), L(GRESILLE, -6, hp=2200, d=0.45), L(GRAVE, 1, lp=100, d=0.16), long=0.62, T=0.012, coup=-16.6, chute=(45, 80), part=0.55, stereo=True, eclats=("5210 5340#2 1071 5209", -8))
son("breche_impact", 6, L("5836 2402 5837 2403#1 6178#1 2392"), L("2053 5692 4089#4 4090#4", 0), L("591#1 2772 4341 591#4", -5), L(GRAVE, 2, lp=100, d=0.20), long=0.7, T=0.012, coup=-16.2, chute=(45, 80), part=0.55, stereo=True, eclats=("5836 2402 5837 2403#1 1381#3", -8))
son("posture_brisee", 4, L("6012#1 2772 3509 6015"), L("2940 6803 5154 3689", -3), L("PUNCH-Stubby HIT-Slam_10 5692", -1), L(GRAVE, -4, lp=110, d=0.19), L(SALLE, -13, t=0.03, d=0.9, hp=150), long=1.4, T=0.012, coup=-14.0, part=0.5, stereo=True, eclats=("5668 6013 5578 4341", -8))
son("breche_parade", 4, L("4341 591#1 591#4 5578"), L("5692 2053 2373", -3), L("Metal_Massive_Gas_Bottle 6021", -6), L(GRAVE, -4, lp=110, d=0.19), L(SALLE, -13, t=0.03, d=0.9, hp=150), long=1.0, T=0.012, coup=-14.0, part=0.5, stereo=True, eclats=("5668 6013 5578 4341", -8))
son("reflect", 4, L("4341 5668 5578 175"), L("5692 2053", -5), L("ZAP-Warp 1938", -8, d=0.4), L(GRAVE, -4, lp=110, d=0.19), L(SALLE, -13, t=0.03, d=0.9, hp=150), long=0.9, T=0.012, coup=-14.5, part=0.5, stereo=True, eclats=("5668 6013 5578 4341", -8))
for _h, _a, _b in (("fantassin", "2784 24#2 24#3 5849 1895#1", "4496"), ("severe", "FIREBrst_SWEETENER", "4091"),
                   ("demain_9", "5340#2 5340#3 5210", "2375"), ("breche", "439 2320 1184 5836", "2757 5690")):
    son("imp_heros_" + _h, 5, L(_a, d=0.18), L(_b, -4, d=0.15), long=0.24)
son("impact_feu", 5, L("fire_ignite FIREBrst_SWEETENER 1978", hp=160), long=0.4)
son("impact_faille", 5, L("ZAP-Warp TRANSITION-Zap_Tent_Movement_01 1632"), L("6803", -8, d=0.2), long=0.35)
son("impact_foudre", 5, L("5210 Lightning_Strike_02 1071 5340#2 5209", d=0.28), L(GRESILLE, -5, hp=2200, d=0.2), long=0.32)

# --- Finals
son("fantassin_finisher", 4, L("1979 4031 6105 5156", cale="pic"), L("HIT-Slam_10 HIT_AGGRESSIVE-Slap_My_Crunch_Up", -3), L("175 3625", -10, d=0.8), L(GRAVE, 2, lp=90, d=0.31), L(SALLE, -12, t=0.03, d=1.1, hp=150), long=1.3, part=0.55, stereo=True, eclats=("592 5156 6105 1232", -9))
son("severe_finisher", 4, L("FIRE-Impact_2_Medium Impact_Mid_Flame"), L("HIT-Slam_10 5671 HIT_AGGRESSIVE-Slap_My_Crunch_Up", -3), L("FIRESizz_Grease 0401", -8, hp=1800, d=0.8), L(GRAVE, 2, lp=90, d=0.31), L(SALLE, -12, t=0.03, d=1.1, hp=150), long=1.6, part=0.55, stereo=True, eclats=("FIRESizz_Grease 0401", -9))
son("demain_finisher", 4, L("5210 1071 Lightning_Strike_03 Lightning_Strike_01"), L("HIT-Slam_10 1950 HIT-Aggressive_Gut_Punch", -2), L(GRESILLE, -6, hp=2200, d=0.6), L(GRAVE, 2, lp=90, d=0.31), L(SALLE, -12, t=0.03, d=1.1, hp=150), long=1.1, part=0.55, stereo=True, eclats=("5210 1071 5209", -9))
son("breche_finisher", 4, L("6805 2392 6484#1 2401"), L("Impact_Massive_Anvil 1951 HIT-Metal_Crash_17", -2), L(GRAVE, 2, lp=90, d=0.31), L(SALLE, -12, t=0.03, d=1.1, hp=150), long=1.3, part=0.55, stereo=True, eclats=("2392 2401 6484#1", -9))
# --- Attaques plongeantes : le corps entier tombe
son("fantassin_plunge", 4, L("HIT-Metal_Crash_17 1163 5577 6012#1"), L("HIT_AGGRESSIVE-Slap_My_Crunch_Up 1951", -2), L("1157 6485", -9), L(GRAVE, 2, lp=90, d=0.31), L(SALLE, -12, t=0.03, d=1.1, hp=150), long=1.3, part=0.55, stereo=True, eclats=("592 5156 6105 1232", -9))
son("severe_plunge", 4, L("FIRE-Impact_2_Medium 1997", cale="pic"), L("5671 HIT-Slam_10", -3), L(GRAVE, 2, lp=90, d=0.31), L(SALLE, -12, t=0.03, d=1.1, hp=150), long=1.7, part=0.55, stereo=True, eclats=("FIRESizz_Grease 0401", -9))
son("demain_plunge", 4, L("Lightning_Strike_02 5212 Lightning_Strike_03 1071"), L("1951 PUNCH-Stubby 1957", -1), L(GRESILLE, -6, hp=2200, d=0.5), L(GRAVE, 2, lp=90, d=0.31), L(SALLE, -12, t=0.03, d=1.1, hp=150), long=1.0, part=0.55, stereo=True, eclats=("5210 1071 5209", -9))
son("breche_plunge", 4, L("2392 6805 2400 6178#1"), L("1950 1951 5346", -2), L("5179 2360", -10), L(GRAVE, 2, lp=90, d=0.31), L(SALLE, -12, t=0.03, d=1.1, hp=150), long=1.4, part=0.55, stereo=True, eclats=("2392 2401 6484#1", -9))
# --- Estocs : l'arme file puis touche
son("fantassin_thrust", 4, L("24#6 1895#3 4911 6105"), L("4794 1391", -3, t=-0.06, cale="pic"), L("5690 81#2", -5), long=0.85)
son("severe_thrust", 4, L("FIRE-Impact_2_Medium Impact_Mid_Flame", d=0.8), L("FIREWhsh_WHOOSH-Fire_Torch", -4, t=-0.1, cale="pic"), long=1.1)
son("demain_thrust", 4, L("5210 5340#2 1071 4789"), L("PUNCH-Stubby 1957", -4), L(GRESILLE, -5, hp=2200, d=0.35), long=0.7)
son("breche_thrust", 4, L("5150 5156 1944 1979"), L("1390 2102", -4, t=-0.08, cale="pic"), L("2403 2395", -6), long=0.9)
# --- Dashs
son("fantassin_dash", 4, L("6711 0848 2103 6035#2"), L("5576 4779", -9, d=0.2), long=0.36)
son("demain_dash", 4, L("WHSH_ZAP-High_Whining TRANSITION-Zap_Tent_Movement_02", -2, d=0.3, hp=170), L("0848 1391#5 6035#2 2103", d=0.3), L(GRESILLE, -4, hp=2200, d=0.2), long=0.34)
son("breche_dash", 4, L("3454 0483 2102 2194", cale="pic", d=0.35), L("4779 5576", -8, d=0.25), long=0.55)
son("severe_glisse", 3, L("5203 WHSH_WHOOSH-Synth_Big_Flame", cale="pic", d=0.25), long=0.4)

# --- Fantassin
son("fantassin_blade_catch", 4, L("1230 591#3 2784 24#1"), long=0.3)
son("fantassin_blade_throw", 4, L("4911 2103 174 1391#5"), long=0.5)
son("fantassin_spin", 3, L("174 2103 24#4"), L("6712 1391 6473", -3, cale="pic"), long=0.8)
son("fantassin_emprise_rip", 4, L("4028 5155 4030 6467#1"), L("2100 4910", -4, t=-0.05, cale="pic"), long=0.55)
son("fantassin_emprise_burst", 4, L("HIT_AGGRESSIVE-Slap_My_Crunch_Up 5154 206"), L("1167 1161 0492", -4), long=1.3)
# --- Brèche
son("breche_charge", 3, L("6097 4096#2 4096#4", cale="pic", d=0.25), L("4779 5576", -8), long=0.6)
son("breche_coup", 5, L("2395 439 2403 1184 2402"), L("5692 591#1 5577", -2), long=0.4)
son("breche_garde", 3, L("591#2 591#4 4341"), L("4779 2782", -8, t=-0.1), long=0.75)
son("breche_lance", 4, L("1390 3624 6712 2102", cale="pic"), L("174", -8, cale="pic"), long=0.75)
son("breche_shockwave", 4, L("2392 6805 2393 5210"), L("1951 5692", -2), long=0.4)
son("breche_skill_layer", 3, L("4096#1 6097 3225", cale="pic", hp=90), long=0.65)
son("breche_ult_release", 3, L("6805 2392 1997"), L("Impact_Low_Cavern CINEMATIC_HIT-AGGRESSIVE_Martyr 1949", -1), L("6181 5180 1155", -8), long=2.6)
# --- Sévère
son("severe_braise", 3, L("0848 6035#2 fire_ignite", cale="pic"), L("FIRESizz_Grease 0401", -8, hp=1800, d=0.7), long=1.0)
son("severe_charge", 3, L("WHSH_WHOOSH-Synth_Big_Flame 5162", cale="pic"), long=0.5)
son("severe_coup", 5, L("FIREBrst_SWEETENER fire_ignite"), L("4091 2375", -4), long=0.3)
son("severe_couronne", 3, L("FIRE-Impact_2_Medium 4023"), L("4857 4858", -8, d=2.0), L("FIRESizz_Grease 0401", -8, hp=1800, d=1.4), long=2.4)
son("severe_envol", 3, L("0848 6035#2 5203", cale="pic"), long=0.75)
son("severe_fireball", 4, L("fire_fireball 4023 1978 WHOOSH-Firesworn", cale="pic"), L("FIRESizz_Grease 0401", -8, hp=1800, d=0.8), long=1.3)
son("severe_onde", 3, L("Impact_Mid_Flame FIRE-Impact_2_Medium"), L("5671 1957", -5), L("FIRESizz_Grease 0401", -8, hp=1800, d=0.9), long=1.6)
son("severe_outils", 3, L("1192 6091 5631"), L("fire_ignite", -9, d=0.3), long=0.42)
son("severe_pose", 3, L("4096#5 4618 5577", d=0.3), L("fire_ignite", -7, d=0.3), long=0.5)
son("severe_ult_release", 3, L("WHOOSH-Firesworn FIRE-Impact_2_Medium 1997"), L("1168 0492 1167", -1), L("FIRESizz_Grease 0401", -8, hp=1800, d=1.5), long=2.6)
# --- Demain-9
son("demain_charge", 3, L("2972 4787 WHSH_ZAP-High_Whining", cale="pic", d=0.15), long=0.62)
son("demain_coup", 5, L("5340#2 5210 5340#3 Lightning_Strike_02 4789", d=0.28), L("4792 5690", -2), L(GRESILLE, -5, hp=2200, d=0.2), long=0.36)
son("demain_echo", 4, L("Lightning_Strike_01 5209 5210 1071"), L("Riser_Short_02 1061 4909", -6, t=-0.03, cale="pic", d=0.05), L(GRESILLE, -6, hp=2200, d=0.5), long=0.95)
son("demain_retour", 3, L("1071 5209 5210", d=0.7), L("ZAP-Warp TRANSITION-Zap_Tent_Movement_02", -3), L("2150 1061 3362", -5, t=-0.04, cale="pic", d=0.05), L(GRESILLE, -6, hp=2200, d=0.6), long=1.15)
son("demain_saut", 4, L("TRANSITION-Zap_Tent_Movement_01 5340#2", d=0.4), L(AIR, -4, cale="pic", d=0.3), L(GRESILLE, -4, hp=2200, d=0.35), long=0.55)
son("demain_ult_release", 3, L("5210 5212 1071"), L("Lightning_Strike_03 Lightning_Strike_01", -2), L("0492 1997 1168", -2), L("3450 2970", -12, d=1.6), L(GRESILLE, -7, hp=2200, d=1.2), long=2.3)
son("fantassin_ult_release", 3, L("HIT-Metal_Crash_17 Impact_Massive_Anvil 1163"), L("1167 HIT-Aggressive_Gut_Punch 1161", -1), L("175 3625", -10), long=2.3)
# --- Montées d'ultime : elles finissent quand le coup part
for _h, _s, _u in (("fantassin", "4911 4095#1 594#1", "4909 2455 3621"), ("severe", "WHSH_WHOOSH-Synth_Big_Flame 1978 4856", "REVERSED-Rumble 2455 4909"),
                   ("demain", "1061 2972 Riser_Short_02", "2150 2151 4910"), ("breche", "6097 4099 4096#1", "REVERSED-Rumble 2455 4909")):
    _e = elan(_h)
    son(_h + "_ult_windup", 3, L(_s, 0, cale="pic", d=0.04), L(_u, -2, cale="pic", d=0.04), T=_e - 0.035, long=_e + 0.02)

# === ENNEMIS ==========================================================================================================
son("enemy_die", 5, L("4104 4101 2782 5231 4102"), L("5155 4030 5154 206 5153#1", -2), long=1.1, T=0.012, coup=-22.5)
son("enemy_faucheur_death", 4, L("6012#1 5575 2771 6013"), L("5797 2325 6725 2078", -4, d=0.6), long=0.8, coup="ancien")
son("enemy_tireur_death", 4, L("0403 5183 4030 2099"), L("2353 0330 5798 2076", -4, d=0.45), long=0.7, coup="ancien")
son("enemy_tank_death", 4, L("6320 Impact_Container_Door 5093#1 6321", cale="pic"), L("5693 0481 2079 1977", -4, d=1.2), long=1.6, coup="ancien")
son("enemy_petard_death", 4, L("0188 0433 1957 0500"), L("3720 2325 3671", -6, d=0.3), long=0.6, coup="ancien")
son("enemy_fissureur_death", 4, L("1155 1139 6484#2 6181"), L("2847 5798 1236 5695", -5, d=1.0), long=2.1, coup="ancien")
son("enemy_soigneur_death", 4, L("3689 6803 5178 1157"), L("2257 1236 2255 1235", -5, d=0.9), long=1.2, coup="ancien")
son("enemy_volant_death", 4, L("0588#5 2940 1954 1953"), L("4717 3670 5795 0331", -3, d=0.5), long=0.6, coup="ancien")
son("enemy_arpenteur_death", 4, L("0588#1 0588#4 1953 5667", cale="pic"), L("2351 5795 0331 2260", -3, d=0.7), long=1.0, coup="ancien")
son("enemy_bourdon_death", 4, L("1163 6107 3331 0815#2"), L("6227 1817 175", -3, d=1.1), long=1.4, coup="ancien")
son("enemy_glaneur_death", 4, L("4571 6014 4268 4572", cale="pic"), L("2325 5158 3720", -6, d=0.5), long=1.0, coup="ancien")
son("enemy_tireur_shot", 6, L("4790 2098 1631 0649 2099", d=0.45), long=0.55)
son("ennemi_frappe", 5, L("4794 6710 2103 4277 1391", cale="pic"), L("4792 2375 5690", -4, t=0.02), long=0.45)
son("faucheur_frappe", 5, L("4911 174 24#1 4794 1895#1"), L(AIR, -4), long=0.4)
son("tank_masse", 4, L("Impact_Container_Door 6321 6320 1163"), L("1951 5692 HIT-Slam_10", 0), long=0.9)
son("fissureur_eruption", 4, L("6805 2392 1155 6178#1"), L("1168 1161 5671", -2), long=1.3)
son("volant_impact", 4, L("5231 4104 4101 2375"), L("0588#3 2940", -6), long=0.5)
son("petard_explosion", 5, L("5671 1167 1161 0432#1 1957"), L("1157 4823", 3, hp=1800, d=0.18), long=1.1)
son("explosion", 5, L("1168 0492 1161 1997 1167"), L("5671 5670 5672", -4), L("1157 4823", 3, hp=1800, d=0.18), L("5178 1184 1157", -6, hp=1800, d=0.7), long=1.7)

# Ce que l'on frappe s'entend. claque : la matière, nue, sans coup de poing dessous (le héros l'apporte déjà). masse : le volume qui résonne après.
# Ce qui dit « fer » : la note du métal frappé, sous la claque, amortie. Des prises où l'on n'entend que du fer, sans verre ni détonation.
TINTE = "Impact_Distorted_Poles#1 4341 METLImpt_LOW-Clang#2 Impact_Distorted_Poles#6 6013"
FER = {"faucheur": 0, "arpenteur": 3, "bourdon": -4, "glaneur": 2, "tank": -7, "petard": -2, "contremaitre": -2, "grand_recycleur": -1}      # demi-tons : la taille de ce que l'on frappe

MOUILLE = "IMPACT-Bubbles#5 2099 IMPACT-Slap_Vegetable 5183"      # la claque humide, sans éclat de verre


def tinte(cible, g):
    return [L(TINTE, g, st=FER[cible], t=0.012, hp=260, d=0.6, jeu=2.5)] if cible in FER else []


for _e, _c, _m in (
        ("faucheur", "6013 1948 0632 Impact_Distorted_Poles#1 4341 591#1", "1948 2772 1163"),                                  # une lame dans du fer
        ("tireur", "4030 1149 IMPACT-Bubbles#5 2099 1858 590#3", "IMPACT-Bubbling_Filter_Modulation_01 0197 5183 IMPACT-Bubbling_Filter_Modulation_03"),   # une outre
        ("tank", "Impact_Container_Door#1 3314 Impact_Car_Hood 6185 4016 0815", "Impact_Container_Door#2 Impact_Container_Door#3 Metal_Hit_Large_Damper"),   # une cuve
        ("petard", "0815#4 3314 1953 0814 6021 0815#1", "4620 6021 Impact_Hammer_Rattle"),                  # un baril
        ("fissureur", "2402 1381#3 5837 2403#1 1381#4 5836", "2393 6484 2392 2395"),                       # un rocher
        ("soigneur", "3689 6803 4823 IMPACT-Glass", "Metal_Pan_Flam 1818 6021 4620#3"),                     # du laiton, des fioles
        ("volant", "4487 2940 206 6467 1945 0588#4", "4030 4028 2375"),                                    # os et peau
        ("arpenteur", "Impact_Small_Iron_Hammer Impact_Distorted_Poles 0439", "Impact_Bicycle Impact_Distorted_Poles"),   # une patte de fer
        ("bourdon", "0632 Metal_Massive_Gas_Bottle 6013 METLImpt_LOW-Clang#2 4341", "Metal_Massive_Gas_Bottle 3331 6021"),   # une cloche
        ("glaneur", "4268 2771 6014 1191 2182 6015", "Impact_Hammer_Rattle Impact_Slidedoor 6014")):       # de la ferraille
    # Le héros claque et s'efface ; la matière prend la suite et dit ce que l'on a touché.
    son("imp_{}_claque".format(_e), 6, L(_c), *tinte(_e, 1), long=0.6, T=0.012, coup=-19.0, chute=(24, 38), stereo=True, eclats=(_c, -7))
    son("imp_{}_masse".format(_e), 6, L(_m), long=0.55, T=0.016, coup=-24.5, part=0.4, stereo=True, chute=(28, 60))

# === BOSS =============================================================================================================
# Contremaître : l'enclume et les chaînes. Grand Recycleur : la presse et la tôle. Mère-Crachat : la chair et la gorge. Astrarique : le gong et le vide.
son("boss_slam", 4, L("HIT_AGGRESSIVE-Slap_My_Crunch_Up 6805 2392 1950"), L("HIT-Slam_10 1951", -1), long=1.1)
son("boss_charge_depart", 3, L("0496#1 6480 6227#4", cale="pic"), L("AGGRESSIVE-Titans_Grip 3624 WHOOSH_HIT-Clean", -3, d=0.9), long=1.2)
son("boss_corpse_fall", 2, L("6320 1155"), L("CINEMATIC_HIT-BOOM_Train_Wreck Impact_Low_Cavern", 0), L("6179 6181", -7), long=2.8)
son("boss_fonte_vague", 3, L("WATRImpt_MAGMA 1229", d=1.0), L("CREASrce_Lava_Spluttery", -6, d=1.0), long=1.4)
son("boss_grappin_plante", 3, L("CHAINImpt_HIT-Metal_Crash 6107"), L("5150 1951 1944", -2), long=0.7)
son("boss_projectile_impact", 5, L("1161 1957 1167 5667 0432#1"), L("5692 PUNCH-Stubby", -2), long=0.45)

BOSS = {
    "contremaitre": dict(
        frappe="1948 6013 Impact_Container_Door#1 0632 METLImpt_LOW-Clang#2 4341",
        masse="Impact_Container_Door#2 Metal_Hit_Large_Damper Impact_Container_Door#3 6107",
        choc="Impact_Massive_Anvil Impact_Container_Hollow 1950 CHAINImpt_HIT-Metal_Crash 1163", corps="HIT-Slam_10 1951 HIT_AGGRESSIVE-Slap_My_Crunch_Up", debris="6107 2186 6320",
        touche="Impact_Small_Iron_Hammer 0632 0815 CHAINImpt_HIT-Metal_Crash 5849 591", pas="0496 6480 6227", voix="AGGRESSIVE-Titans_Grip 0494 5159",
        vapeur="0599 6090 4447"),
    "grand_recycleur": dict(
        frappe="2772 Impact_Container_Door#1 4268 2771 4016 6015",
        masse="Impact_Car_Hood Impact_Container_Door#3 Impact_Slidedoor Impact_Hammer_Rattle",
        choc="Metal_Crash_Large_Boxes Impact_Container_Door 6321 HIT-Metal_Crash_17 Impact_Slidedoor", corps="1949 3313 HIT-Slam_10", debris="4571 4572 6014",
        touche="Impact_Car_Hood Impact_Hammer_Rattle 4268 2771 Impact_Distorted_Poles 4016", pas="1165 5819 1186 6227", voix="SCREECH-AGGRESSIVE_Piercing 2259 1239",
        vapeur="1373#3 4447 6090"),
    "mere_crachat": dict(
        frappe="5154 4030 5156 2353 206 1149",
        masse="IMPACT-Bubbling_Filter_Modulation_03 0197 5183 IMPACT-Bubbling_Filter_Modulation_01#3",
        choc="0197 5183 4030 0403 1229", corps="5692 1945 HIT-Aggressive_Gut_Punch", debris="1946 1149 4902",
        touche="4030 5183 2099 IMPACT-Slap_Vegetable 1149 4487", pas="1945 1976 5183", voix="5696 0481 4912", vapeur="LIQBubl_Lava 0402 4612"),
    "astrarique": dict(
        frappe="3689 6803 0632 4823 IMPACT-Glass",
        masse="Metal_Massive_Gas_Bottle 6021 4341 3331",
        choc="0643 HIT-SciFi_08 Metal_Massive_Gas_Bottle 4971 5441", corps="1950 BASS_DIVE-Precipice 3739", debris="6803 3689 4823",
        touche="Metal_Massive_Gas_Bottle 3331 4823 2184 2029 3458", pas="", voix="2119", vapeur="4788 0130"),
}
for _b, _p in BOSS.items():
    son("boss_impact_" + _b, 5, L(_p["choc"], d=1.1), L(_p["corps"], -1), L(GRAVE, 0, lp=90, d=0.37), L(SALLE, -10, t=0.04, d=1.8, hp=150), long=2.2, coup="ancien", part=0.6, stereo=True, eclats=(_p["debris"], -7))
    son("imp_" + _b, 8, L(_p["frappe"]), L(_p["masse"], -2, jeu=2.0), *tinte(_b, 6), *([L(MOUILLE, 5, hp=350, t=0.01, d=0.35)] if _b == "mere_crachat" else []), L("5692 2053 4089#1 4090", -4), L(GRAVE, -4, lp=100, d=0.22, jeu=2.0), L(SALLE, -13, t=0.03, d=1.1, hp=150), long=1.2, T=0.012, coup=-16.5, part=0.5, chute=(30, 40), stereo=True, eclats=(_p["debris"], -7))
    son("bos_{}_hit".format(_b), 6, L(_p["touche"], d=0.45), long=0.7, T=0.012, coup=-21.5, chute=(24, 40), stereo=True)
    if _p["pas"]:
        son("bos_{}_step".format(_b), 5, L(_p["pas"], d=0.9), L("3738 5692 1951", -3), long=0.6 if _b == "mere_crachat" else 1.3)

# --- Annonces d'attaque : la bête s'arme. Un départ net (le joueur réagit), puis le geste propre à cette attaque ; jamais deux gestes semblables
# chez un même boss (check_sounds.py > BOSS_APART_MIN). monte : enfle jusqu'au coup ; lache : part fort et file ; deux : départ, puis second temps.
ANNONCES = {
    "contremaitre": dict(
        pilon=(0.55, "monte", "5575", "2181", None),
        ram=(1.0, "deux", "6227#4", "0431", "5159"),
        chain=(0.8, "monte", "6107#2", "3367", None, "2187#2 2186#3"),
        hook=(0.7, "lache", "5578", "5132", None),
        leap=(0.9, "lache", "6480", "0149", "2260"),
        exhaust=(0.7, "lache", "0599#2", "1373#3", None),
        furnace=(0.9, "monte", "1817", "4856", None, "CREASrce_Lava_Spluttery", -11),
        purge=(0.7, "monte", "1192", "0401", None)),
    "grand_recycleur": dict(
        press=(0.9, "deux", "Impact_Slidedoor", "5093#2", None, "3312"),
        saws=(0.7, "monte", "6092#2", "SCREECH-Brick_Trowel", None, "3419", -11),
        claws=(0.8, "lache", "2181", "6226#2", None),
        cubes=(0.9, "monte", "4571", "4268", None, "1244"),
        magnet=(0.8, "monte", "5442", "4018", None, "Sheet_Metal_Rattles", -11),
        meltdown=(1.0, "monte", "WATRImpt_MAGMA", "4856", None, "LIQBubl_Lava"),
        rebuild=(0.8, "deux", "1192", "4267", None, "6483"),
        scrap=(0.7, "lache", "2259", "1244", None)),
    "mere_crachat": dict(
        mortar=(0.9, "monte", "5183", "4612", "2077"),
        jet=(3.0, "monte", "1149", "0401", "4912", "0402"),
        brood=(0.7, "deux", "1149", "0007#1", None, "4524"),
        gulp=(1.4, "lache", "4955", "0481", None),
        glands=(0.75, "deux", "IMPACT-Bubbles#1", "0328", None, "5439"),
        pounce=(0.8, "lache", "1236", "0149", None),
        pustules=(0.6, "monte", "2353", "1953", None, "TRANSITION-Hydrophone_Cracks_Fast_02")),
    "astrarique": dict(
        orbits=(0.8, "monte", "4823", "3455", None),
        pendulum=(0.7, "lache", "0643", "3469", None),
        alignment=(1.2, "monte", "Metal_Massive_Gas_Bottle#3", "4977", None, "2184#1"),
        dial=(1.0, "deux", "0428", "1190", None, "Tension_Clock_02"),
        dark_side=(0.84, "monte", "1632", "1061", None, "REVERSED-Rumble#4"),
        perigee=(0.8, "lache", "ZAP-Warp", "2091", None)),
}


def approche(src, temps, g=-5):
    """Ce qui précède le choc quand il ne tombe pas tout de suite (temps s) : la matière arrive et enfle, jamais de vide."""
    return L(src, g, t=0.004 - temps, tend=(temps + 0.03, -13), jeu=0.8)


def annonce(w, rythme, depart, geste, voix, fond=None, fort=-8):
    """Couches d'une préparation de w secondes. fond : la matière qui se tend du départ jusqu'au coup, pour qu'aucun silence ne la coupe en deux."""
    ou = {"monte": dict(g=0, t=0.82 * w, avant=0.8 * w, d=0.18 * w + 0.06), "lache": dict(g=-1, t=0.3 * w, avant=0.28 * w, d=0.7 * w),
          "deux": dict(g=0, t=0.6 * w, avant=0.2 * w, d=0.4 * w)}[rythme]
    c = [L(depart, {"monte": -3, "deux": 0}.get(rythme, 1), d=0.22 if rythme != "lache" else 0.5 * w, jeu=0.8, avant=0.01), L(geste, cale="pic", jeu=0.8, **ou)]
    if fond:
        c.append(L(fond, fort if rythme != "lache" else -10, t=0.03, tend=(0.94 * w, -7), jeu=0.8))
    return c + ([L(voix, -3, cale="pic", t=0.4 * w, avant=0.38 * w, d=0.6 * w, jeu=0.8)] if voix else [])


for _b, _g in ANNONCES.items():
    for _a, _p in _g.items():
        son("bos_{}_windup_{}".format(_b, _a), 2, *annonce(*_p), T=0.012, long=_p[0] + 0.25, coup="ancien", part=0.4, stereo=True)
son("boss_spawn", 1, L("CINEMATIC_HIT-BOOM_Train_Wreck#4"), L("AGGRESSIVE-Titans_Grip#1", -4, t=0.5, cale="pic", avant=0.45), approche("REVERSED-Rumble#4 0118", 1.42), long=3.0, coup="ancien", part=0.5)
son("bos_mere_crachat_attack_jet", 2, L("0401", hp=200, avant=0.05, d=2.6), L("5833 0402#2", -2, avant=0.05, d=2.6), T=0.03, long=2.7, coup="ancien")

# --- Contremaître : le chef de la forge
son("bos_contremaitre_attack_pilon", 3, L("Impact_Massive_Anvil 1948 Metal_Hit_Large_Damper"), L("HIT-Slam_10 1950", -1), L("6107", -9, t=0.12), long=1.4)
son("bos_contremaitre_attack_ram", 3, L("0496#1 6480 6227#2"), L("1165 0118 4843", -5, d=1.1), long=1.4)
son("bos_contremaitre_attack_chain", 3, L("CHAINImpt_HIT-Metal_Crash"), L("2186#2 2186#3 6106", -4, d=1.0), long=1.4)
son("bos_contremaitre_attack_hook", 3, L("6107 5575"), L("0012 5132 6712", -3, cale="pic"), L("2186#1", -7, d=0.8), long=1.1)
son("bos_contremaitre_attack_leap", 3, L("3624 2102 0149", cale="pic"), L("AGGRESSIVE-Titans_Grip 2260 5797", -4, d=0.9), long=1.3)
son("bos_contremaitre_attack_exhaust", 3, L("6090 0599#1 0599#2", d=1.4, avant=0.02), L("5577 5575 4016", 4, d=0.15), L("1140 1141", -16, d=1.3, avant=0.02), long=1.7)
son("bos_contremaitre_attack_furnace", 3, L("4856 WHSH_WHOOSH-Synth_Big_Flame 5162", cale="pic", d=1.6), L("Metal_Hit_Large_Damper 1817", -3), long=2.2)
son("bos_contremaitre_attack_purge", 3, L("0599#2 6090 1373#3", d=1.3), L("FIREMisc_SWEETENER-Fire_Burst 1978", -3, d=1.3), long=1.7)
son("bos_contremaitre_intro", 1, L("Impact_Massive_Anvil"), L("CINEMATIC_HIT-BOOM_Train_Wreck", -1), L("AGGRESSIVE-Titans_Grip#1", -5), L("2186#3", -12, t=0.3, d=2.0), long=3.2)
son("bos_contremaitre_phase", 1, L("CINEMATIC_HIT-AGGRESSIVE_Martyr"), L("Impact_Container_Hollow", -4), L("AGGRESSIVE-Titans_Grip#2", -4, d=2.4, cale="pic", t=0.9), long=3.6)
son("bos_contremaitre_stunned", 2, L("6107 6320"), L("1373#2 0599#4", -7, d=0.8), long=1.3)
# --- Grand Recycleur : la casse
son("bos_grand_recycleur_attack_press", 3, L("Metal_Crash_Large_Boxes Impact_Slidedoor 5093#1"), L("1949 6090 3312", -2), long=1.6)
son("bos_grand_recycleur_attack_saws", 3, L("3419", d=2.2, avant=0.05, jeu=1.5), L("SCREECH-Brick_Trowel", -7, d=1.6), long=2.8)
son("bos_grand_recycleur_attack_claws", 3, L("2181 0174 6226#2", cale="pic"), L("6480 1244", -5, cale="pic", d=0.8), approche("6226#1", 0.84), long=1.9)
son("bos_grand_recycleur_attack_cubes", 3, L("4571 6014 Metal_Crash_Large_Boxes#2"), L("0118 1188 4843", -5, d=1.4), approche("4572 1188", 0.42), long=1.9)
son("bos_grand_recycleur_attack_magnet", 3, L("Sheet_Metal_Rattles 4018 0873", d=2.0), L("5442 3657 4266#2", -2, d=1.4), long=2.3)
son("bos_grand_recycleur_attack_meltdown", 3, L("WATRImpt_MAGMA 5162 WHSH_WHOOSH-Synth_Big_Flame", cale="pic"), L("6321 6320", -4), long=2.2)
son("bos_grand_recycleur_attack_rebuild", 3, L("1188 6226#1 4266#2", d=0.9), L("0431 4268 1192", -3), long=1.0)
son("bos_grand_recycleur_attack_scrap", 3, L("6320 6321 4571"), L("4572 6014 1243", -5), long=2.3)
son("bos_grand_recycleur_intro", 1, L("SCREECH-AGGRESSIVE_Piercing#3", cale="pic", d=1.4), L("Metal_Crash_Large_Boxes#1", -1), L("CINEMATIC_HIT-BOOM_Train_Wreck#2", -1), approche("3312", 1.55), long=3.4)
son("bos_grand_recycleur_phase", 1, L("HIT-Metal_Crash_17"), L("6321", -3), L("SCREECH-AGGRESSIVE_Piercing#1", -5, d=2.0), long=3.2)
son("bos_grand_recycleur_stunned", 2, L("6014 3657", cale="pic"), L("5343 6127#2", -5), approche("1244", 0.32, -8), long=1.3)
# --- Mère-Crachat : la gorge
son("bos_mere_crachat_attack_brood", 3, L("6723 4524 0007#1", cale="pic", d=1.2), L("4902#1 4612 1149", -4, d=1.2), long=1.7)
son("bos_mere_crachat_attack_glands", 3, L("LIQBubl_Lava 5439 0328", d=0.8), L("4497 1150", -6, d=0.7), long=1.1)
son("bos_mere_crachat_attack_gulp", 3, L("4955 2847 0481"), L("5183 1946", -3), long=1.2)
son("bos_mere_crachat_attack_mortar", 3, L("4790 2097 0405", cale="pic"), L("PUNCH-Stubby 1945", -2), L("2077 0330", -8), long=1.2)
son("bos_mere_crachat_attack_pounce", 3, L("5695 1236 2079", d=1.1), L("3624 0149", -3, cale="pic"), long=1.4)
son("bos_mere_crachat_attack_pustules", 3, L("IMPACT-Bubbles 4030 IMPACT-Bubbling_Filter_Modulation_01"), L("4902#3 5439", -6), long=0.9)
son("bos_mere_crachat_intro", 1, L("6723", d=2.0), L("5183", -3), L("HIT-Aggressive_Gut_Punch", -3), approche("0402", 0.36), long=2.6)
son("bos_mere_crachat_phase", 1, L("5696"), L("0403", -3), L("CINEMATIC_HIT-BOOM_Train_Wreck#3", -3), long=3.0)
son("bos_mere_crachat_stunned", 2, L("5695 4525"), L("1149 0402#2", -5, d=0.9), long=1.3)
# --- Astrarique : le ciel mécanique
son("bos_astrarique_attack_alignment", 3, L("4971 0168 HIT-SciFi_08", d=2.0), L("Metal_Massive_Gas_Bottle", -3), long=2.3)
son("bos_astrarique_attack_dark_side", 3, L("5442 ZAP-Warp BASS_DIVE-Precipice"), L("4021 1632", -4), long=1.1)
son("bos_astrarique_attack_dial", 3, L("Metal_Massive_Gas_Bottle#1 Metal_Massive_Gas_Bottle#2 0643"), L("1190 0428 1244", -6, d=1.6), long=2.0)
son("bos_astrarique_attack_orbits", 3, L("WHOOSH_LIGHT-Spherical 3455 2256", cale="pic", d=1.2), L("3458 4823", -5), long=1.8)
son("bos_astrarique_attack_pendulum", 3, L("2102 3469 0483", cale="pic"), L("0643 Metal_Massive_Gas_Bottle#4", -2), long=1.4)
son("bos_astrarique_attack_perigee", 3, L("2090 2091 5442"), L("4021 2211", -6), long=1.0)
son("bos_astrarique_strike_dark_side", 4, L("HIT-SciFi_08 5442 5441"), L("1951 HIT-Slam_10", -1), L("6803", -10), long=1.1)
son("bos_astrarique_strike_perigee", 4, L("0643 Metal_Massive_Gas_Bottle"), L("1951 PUNCH-Stubby", -2), long=1.0)
son("bos_astrarique_intro", 1, L("0643"), L("BASS_DIVE-Precipice#1", -2), L("5426", -8, d=1.6), L("Riser_Short_02", -8, t=-0.05, cale="pic", d=0.05), long=3.4)
son("bos_astrarique_phase", 1, L("HIT-SciFi_08#1", d=2.6), L("CINEMATIC_HIT-AGGRESSIVE_Martyr#2", -2), L("1061", -6, t=-0.05, cale="pic", d=0.05), L("6803", -8), long=4.2)
son("bos_astrarique_stunned", 2, L("2119 2184#2", d=1.4, avant=0.02), L("5343 1226", -9, d=0.8), long=1.7)

# --- Morts de boss : l'agonie, puis le corps touche le sol quand l'animation le pose
for _b, _p, _q in (("contremaitre", "Impact_Container_Hollow#2", "5159"), ("grand_recycleur", "Metal_Crash_Large_Boxes#1", "SCREECH-AGGRESSIVE_Piercing#2"),
                   ("mere_crachat", "0403", "5693"), ("astrarique", "0643", "0130")):
    _t = chute(_b)
    son("bos_{}_death".format(_b), 1, L("CINEMATIC_HIT-BOOM_Train_Wreck#4"), L({"mere_crachat": "1229", "astrarique": "HIT-SciFi_08#1"}.get(_b, "6321"), -3),
        L({"mere_crachat": "5179", "astrarique": "3689"}.get(_b, "6179"), -9, t=0.1), L(_p, -5, t=0.03 - _t), L(_q, -4, t=0.12 - _t, d=_t), T=_t, long=_t + 2.6)

# --- Pas des géants, par sol
for _s, _m in (("pierre", "6155#3 6484#4 2395"), ("metal", "6227 0815#3 4016"), ("dalle", "6806 0437 6178#1"), ("astre", "4823 Metal_Massive_Gas_Bottle#2 6803")):
    son("pas_{}_geant".format(_s), 6, L("3738 5231 1945 IMPACT_LOW-Punch_Stomp 5692"), L(_m, -3, d=0.35), long=0.5)

# === MONDE ET INTERFACE ===============================================================================================
son("gate_open", 3, L("4096#1 4096#3 6097", cale="pic", d=1.4), L("1817 5093#2 3312", -4), long=2.1)
son("wave_start", 3, L("BRAAM_AGGRESSIVE-Call_For_War#1 BRAAM_AGGRESSIVE-Call_For_War#3 3726"), L("Impact_Low_Cavern HIT-Drum_Soft 3345", -2), long=2.8, stereo=True)
son("transformation", 2, L("2075 6226#1", cale="pic"), L("HIT_SOFT-Iridium 5442", -2), long=1.7)
son("coop_revive", 2, L("heal_revive 0202", avant=0.05), L("4824", -6), long=1.2)
son("trempe", 3, L("4086 FIRESizz_Grease", avant=0.01, d=0.9), L("Impact_Small_Iron_Hammer 0197", -4), long=1.1)
son("forge_frappe", 6, L("5849 Impact_Small_Iron_Hammer Impact_Massive_Anvil"), L("0815 5690", -5), long=0.5)
son("foyer_palier", 2, L("Impact_Mid_Flame FIRE-Impact_2_Medium"), L("Impact_Brass_Bell 0627", -5), long=2.0, stereo=True)
son("lock_take", 3, L("1993 6091 0083"), long=0.2)
son("lock_switch", 3, L("1995 0464 0193"), long=0.12)
for _n, _k in ((1, 0), (2, -2), (3, -4)):
    son("rebond_%d" % _n, 3, L("5578 591#3 2784" if _n < 3 else "5578 4341 591#1"), L("PUNCH-Stubby 5692", -8 + 3 * _n), L("0632 3331", -7, st=_k), long=(0.3, 0.38, 0.7)[_n - 1])

son("card_hover", 5, L("0504 1995 4758 5749 0193", d=0.1), long=0.13, stereo=True)
son("card_pick", 4, L("4758 1993 0136 1994"), L("0627 2029#2 0171", -6), L("4824", -6, d=0.3), long=0.55, stereo=True)
son("menu_back", 3, L("0775 1992 0163", d=0.2), long=0.22, stereo=True)
son("menu_mode_pick", 3, L("1993 1994 0154"), long=0.25, stereo=True)
son("offer_open", 2, L("3361 5721", cale="pic", d=0.6), L("4021 0202", -5, d=0.8), long=1.1, stereo=True)
son("hero_hover", 5, L("5202 3488 1660 3467 1391", cale="pic"), L("1192 1995 6091", -7, d=0.15), long=0.45, niveau=-3.0, stereo=True)
son("pvp_lobby_swap", 5, L("3467 1391 5202 3488 1660", cale="pic"), L("1993 0464 1994", -7, d=0.15), long=0.45, niveau=-3.0, stereo=True)
son("hero_lock", 2, L("HIT-Metal_Crash_17 HIT-Massive_01"), L("BRAAM_AGGRESSIVE-Call_For_War#2 3726", -3), L("Riser_Short_02 REVERSED-Rumble#1", -5, t=-0.04, cale="pic", d=0.05), long=3.0, stereo=True)
son("level_up", 3, L("Impact_Brass_Bell 0171 0601#4"), L("0627 2029#2", -4), L("HIT_SOFT-Iridium HIT-Drum_Soft", -5), long=2.2, stereo=True)
son("gem", 6, L("0167 4671#6 0136 0627 2029#2 0632", d=0.24, hp=400), long=0.28)
son("item_gain", 5, L("0627 0167 2029#2 4080 4671#6", hp=200), L("0154 5577", -7, d=0.2), long=0.5, stereo=True)
son("item_gain_high", 2, L("Impact_Brass_Bell 0171"), L("0627 2184", -4), L("Impact_Massive_Anvil 0643", -6), long=2.2, stereo=True)
son("rarete_1", 2, L("0627 2029#2", d=0.5), long=0.6, stereo=True)
son("rarete_2", 2, L("0171 0627"), L("4824", -9), long=1.1, stereo=True)
son("rarete_3", 2, L("Impact_Brass_Bell 0601#4", d=1.6), L("HIT_SOFT-Iridium 5442", -7), long=1.8, stereo=True)
son("rarete_4", 2, L("Impact_Brass_Bell 0601#4", d=2.2), L("HIT-Massive_01 Impact_Low_Cavern", -2), L("0956 0132", -8, d=2.0), long=2.8, stereo=True)

# === LES GROS CHOCS ===================================================================================================
# Coups finaux, plongeons, attaques, morts et phases des boss, explosions : entiers eux aussi (queue naturelle, rien d'écrasé), ouverts à gauche
# et à droite, au niveau d'avant. Un vrai choc se détache de son corps ; un geste ou un souffle garde sa courbe.
_CHOC = r"_(finisher|plunge)$|^boss_(slam|corpse_fall|impact_)|_attack_(pilon|chain|press|cubes|pounce|dial|pendulum|alignment)$|^(boss_projectile_impact|tank_masse|fissureur_eruption|wall_slam)$"
_GROS = _CHOC + r"|_attack_|_death$|_phase$|_intro$|_stunned$|explosion|_ult_release$|^boss_"
for _n, _r in RECETTES.items():
    if re.search(_GROS, _n):
        _r["stereo"] = not _n.endswith("_purge")                              # en stéréo, ses prises changent de temps fort
        if _r["coup"] is None and (re.search(_CHOC, _n) or not re.search(r"_attack_|_stunned$", _n)):      # une attaque en plusieurs temps garde son calage
            _r.update(coup="ancien", part=_r["part"] or 0.5)
        _r["choc"] = bool(re.search(_CHOC, _n))
