#!/usr/bin/env python3
"""Sons de la mêlée lisible (audit 2026-12-25, I2, I4, I6 à I8, M3, M8, M9, M11, M13 à M16) : montages des prises CC0 déjà créditées
(Audio/sources/cc0/README.md) ; un son du jeu Godot sert parfois de corps, jamais modifié sur place (assets/audio/CREDITS.md).

  python3 unreal/tools/derive_mix_sounds.py [mot ...]   tout refaire, ou les sons dont le nom contient un des mots
Outils et niveaux de derive_world_sounds.py ; contrôles : check_sounds.py, check_melee_mix.py.
"""
import os
import sys

import numpy as np
import soundfile as sf
from scipy.ndimage import uniform_filter1d

import derive_world_sounds as D
from derive_world_sounds import G, M, S, VAR, add, alt, bp, dec, fade, fit, hp, lp, n, pick, punch, rev, room, sat, snapped, sweep, swell, tone

D.SOUNDS.clear()   # seulement les nôtres

# --- Pétard : la mèche siffle, 1,5 à 3,5 kHz, de plus en plus haut ; elle se tait s'il meurt, chaque tic porte sa part ----------------


def fuse(stage):
    span = (.31, .24, .16)[stage]

    def make(i):
        r = pick(VAR, i) ** .5 * 2 ** (stage * 3 / 12)
        tick = dec(S(pick(["clac_1", "clac_2", "clac_3"], i), .85 * r), .16)
        toc = dec(tone([(980 * r, 0), (1720 * r, 0), (2650 * r, -2)], .18, .22), .2)
        spit = bp(fit(S("feu_01", 1.2 + .15 * stage, .3 + .1 * i, .5), span), 1500 + 250 * stage, 3300 + 500 * stage)
        whistle = tone([(1560 * 1.15 ** stage * (1 + .012 * i), 0), (2120 * 1.15 ** stage, -5)], span, 4.0, .01, .006)
        return M((sat(tick, 8), 0, -4), (toc, 0, 0), (fade(sat(spit, 6), .004, .05), 0, -8), (fade(sweep(whistle, 1.0, 1.12), .01, .05), .01, -13), d=span)
    return make


for stage in range(3):
    add("meche_{}".format(stage + 1), -11, fuse(stage), 3)

# --- Faucheur et Tireur : cinq prises (I8). L'acier sort d'un coup, puis la lame monte ; le ressort claque, puis la tension --------

BLADE = ["lame_01", "couteau_2", "lame_03", "couteau_1", "couteau_3"]


# Chacun son registre, trois raies franches : à dix ennemis, deux annonces de types différents ne se couvrent plus.
# Tireur 600 à 1600 Hz, mèche 1 à 2,7 kHz, Glaneur 0,8 à 1,3 kHz, Faucheur 2 à 3,5 kHz, Arpenteur 4 à 9 kHz

TALL = [1.0, .8, 1.26, .92, 1.15]   # et deux prises de suite (jamais la même) sont à une tierce : deux Faucheurs restent deux


def warn(x, hold=.15, t60=.33):
    """Une annonce parle fort tout de suite, puis se retire : elle laisse la place à la suivante au lieu de la couvrir."""
    return dec(x, t60, hold)


def reaper(i):
    r = pick([1.02, .7, 1.12, .79, .9], i)   # le plus fréquent de tous : jamais dans le strident
    draw = snapped((pick(BLADE, i), 1.0 * r, 0, 1), (pick(["griffe_1", "metalclaque", "fonte_33"], i), 1.35 * r, 0, -1), (pick(["claque_04", "claque_06", "claque_01"], i), 1.4, 0, -3), t60=.2)
    ring = tone([(1320 * r, -4), (2140 * r, 0), (3470 * r, -1), (5450 * r, -7)], .45, .8, vib=.004) * 2.6
    rise = swell(bp(sweep(fit(S(pick(["griffe_1", "lame_03", "grince_1"], i), .9), .7), .8 * r, 1.5 * r)[:n(.46)], 700, 7000), 1.2)
    return M((warn(M((draw, 0, -5), (ring, .0, 0), (hp(G("telegraph_faucheur_{}".format(1 + i % 2), r), 250), 0, -9))), 0, 0), (rise, .04, -16), d=.5)


add("telegraph_faucheur", -11, reaper, 5)
add("faucheur_frappe", -12, lambda i: M((sat(hp(S(pick(["bambou_11", "bambou_12", "bambou_20", "bambou_17", "bambou_14"], i), 1.15 * pick(VAR, i)), 250), 5), 0, 0),
    (hp(dec(S(pick(["lame_01", "lame_03", "couteau_3", "couteau_1", "couteau_2"], i), 1.1), .2), 1200), .02, -4)), 5)


def crossbow(i):
    r = pick(TALL, i)
    crank = snapped((pick(["verrou_1", "verrou_2", "clac_3"], i), 1.2 * r, 0, 0), ("glu_03", 1.4 * r, 0, 0), (pick(["cle_01", "cle_04", "cle_02"], i), 1.0, .012, -2), t60=.16)
    note = tone([(620 * r, 0), (980 * r, 0), (1580 * r, 0), (3110 * r, -10)], .3, .6)
    pull = swell(bp(sweep(fit(S(pick(["glu_01", "ressort_1", "grince_2"], i), 1.2), .6), .8, 1.5 * r)[:n(.5)], 500, 5500), 1.1)
    return M((warn(M((crank, 0, -4), (note, 0, 0))), 0, 0), (pull, .05, -16), (sweep(tone([(700 * r, 0), (1400 * r, -5), (2100 * r, -9)], .6, 2.5, .03), .9, 1.5)[:n(.5)], .06, -14), d=.58)


add("telegraph_tireur", -11, crossbow, 5)
# Tir (I6) : le mécanisme claque à 1-4 kHz, le projectile siffle ; le corps sourd d'origine reste dessous
add("tireur_tir", -13, lambda i: M((S(pick(["glu_03", "bambou_20", "bambou_36"], i), .8 * pick(VAR, i)), 0, -4), (lp(dec(S("claque_02", .8 * pick(VAR, i)), .2), 900), 0, -1),
    (snapped((pick(["verrou_1", "clac_1", "clac_2"], i), 1.0, 0, 0), ("ressort_7", 1.7, 0, -2), (pick(["cle_01", "cle_02", "cle_04"], i), 1.3, .01, -4)), 0, 0),
    (fade(sweep(bp(S(pick(["bambou_15", "bambou_16", "bambou_19"], i), 1.8), 1500, 7000), 1.3, .7), .01, .08), .03, -4)), 5)


def fall(kind):
    def make(i):
        r = pick(VAR, i)
        if kind == "faucheur":   # la carcasse lâche, la lame tombe
            return M((dec(S(pick(["bois_craque", "rochecasse_01", "claque_02", "rochecasse_02", "bois_08"], i), .9 * r), .22), 0, 0), (dec(S(pick(["metaltombe_1", "metaltombe_2", "fonte_21", "fonte_2", "fonte_16"], i), 1.0 * r), .5), .09, -2),
                (hp(dec(S(pick(BLADE, i), .8 * r), .4), 900), .2, -6), (bp(S("souffle_fatigue", .8 * r, .1, .45), 250, 3000), 0, -9))
        return M((dec(S(pick(["ressort_7", "verrou_1", "metalclaque", "clac_2", "ressort_1"], i), 1.1 * r), .2), 0, 0), (dec(S(pick(["fonte_10", "tole_02", "gamelle_1", "tole_04", "fonte_33"], i), .9 * r), .5), .07, -1),
            (hp(dec(S(pick(["vapeur_1", "vapeur_2", "vapeur_3"], i), 1.2 * r), .4), 700), .05, -6), (dec(S(pick(["cle_04", "tinte_2", "tinte_3"], i), 1.0), .3), .28, -8))
    return make


add("faucheur_mort", -13, fall("faucheur"), 5)
add("tireur_mort", -14, fall("tireur"), 5)

# --- Petites enceintes (I6) : sous 300 Hz, un téléviseur ne rend rien. Le corps reste, un claquement de 1 à 4 kHz le signe ------------


def old(name, r=1.0):
    """Fichier du jeu Godot (assets/audio/sfx), lu tel quel."""
    x = D.head(D.read(os.path.join(D.GODOT, name)))
    return D.rate(x / (np.abs(x).max() + 1e-9), r)


def above(x, hz):
    """Énergie au-dessus de hz."""
    p = np.abs(np.fft.rfft(x)) ** 2
    return float(p[np.fft.rfftfreq(len(x), 1 / D.SR) >= hz].sum())


def burst(name, *click, share=.13):
    """Une explosion d'origine et son claquement de 1 à 4 kHz, dosé pour que share de l'énergie du son passe au-dessus de 2 kHz."""
    x, c = old(name), bp(snapped(*click, t60=.16), 1000, 4000)
    c = c / np.sqrt(above(c, 2000))
    rest, own = float((x ** 2).sum()) * len(x) / 2, above(x, 2000)
    whole = above(c, 0)
    k = max((share * rest - own) / max(1 - share * whole, .05), 0) ** .5
    return M((x, 0, 0), (c * k, 0, 0))


def signed(name, *click, under=-6):
    """Un son grave d'origine et son claquement, posé under dB sous lui (niveau entendu)."""
    x, c = old(name), bp(snapped(*click, t60=.18), 900, 5000)
    return M((x, 0, 0), (c, 0, punch(x) - punch(c) + under))


CRACK = ["rochecasse_01", "rochecasse_02", "rochecasse_03"]
add("explosion", -13, lambda i: burst("explosion_{}.wav".format(i + 1), (pick(CRACK, i), 1.3, 0, 0), (pick(["claque_01", "claque_04", "claque_06"], i), 1.3, 0, 0), ("etincelle", .8, .01, -3), share=.06), 3)
add("petard_explosion", -11, lambda i: burst("petard_explosion_{}.wav".format(i + 1), (pick(["metalclaque", "tole_05"], i), 1.2, 0, 0), (pick(CRACK, i + 1), 1.5, 0, 0), ("pieces_4", 1.2, .02, -2)), 2)
STUFF = {"contremaitre": (["enclume_1", "fonte_33", "enclume_4"], "tole_04"), "grand_recycleur": (["metalclaque", "tole_01", "metaltombe_2"], "pieces_4"),
         "mere_crachat": (["glu_01", "claque_02", "glu_03"], "cuirtombe"), "astrarique": (["verrecasse_01", "cristal_1", "verrecasse_03"], "objpierre_03")}
for who, (hits, under) in STUFF.items():
    add("impact_boss_" + who, -11, lambda i, w=who, h=hits, u=under: signed("boss_impact_{}_{}.ogg".format(w, i + 1), (pick(h, i), 1.3, 0, 0), (u, 1.4, 0, -2)), 3)

# --- Attaques tardives, posture, élites (I7) : un danger ne sonne plus jamais comme un allié --------------------------------------
# Tardive du Faucheur : la faux revient par derrière, deux dents. Du Volant : l'aile se replie, le dard sort.
add("tardif_faucheur", -11, alt(lambda i: M((hp(sweep(S("bambou_40", .8), 1.4, .7), 250), 0, 0), (dec(S("griffe_1", .75), .25), .02, 0), (hp(dec(S("couteau_1", .7), .3), 700), .09, 0), (sat(hp(dec(S("lame_03", .7), .35), 600), 5), .1, -2))), 2)
add("tardif_volant", -11, alt(lambda i: M((sweep(bp(S("drap_4", 1.5), 300, 5000), 1.5, .8)[:n(.3)], 0, 0), (dec(S("creature2_bug_08", 1.2), .2), .02, 0), (hp(dec(S("couteau_3", 1.5), .18), 900), .08, 0), (dec(tone([(1760, 0), (2640, -4), (3960, -8)], .2, .25), .2), .08, -7))), 2)
# Posture brisée : l'armure cède d'un bloc, puis ses morceaux tombent, de plus en plus légers ; elle s'ouvre, on frappe
add("posture_brisee", -10, alt(lambda i: room(M((sat(dec(S("tole_01", .8), .3), 6), 0, 0), (dec(S("fonte_33", .7), .5), 0, 0), (dec(S("verrou_1", .7), .12), 0, 0), (dec(S("metaltombe_1", 1.0), .5), .12, -3), (dec(S("tinte_2", 1.0), .4), .3, -7), (dec(S("pieces_4", 1.2), .3), .42, -10),
    (lp(dec(S("boule_chute", .8, .07), .3), 260), 0, 0)), .6, -17)), 2)
# Élite qui permute : deux corps échangent leur place, un souffle part, l'autre arrive. Son écho : la faille se fend, puis se referme sur toi
add("elite_permute", -12, alt(lambda i: M((fade(sweep(bp(S("teleporte_02", .8), 200, 6000), 1.4, .6)[:n(.3)], .003, .1), 0, 0), (dec(S("choc_05", 1.0), .15), .24, 1), (hp(rev(dec(S("verre_04", .8), .3)[:n(.22)]), 700), .02, -3), (dec(S("verrou_2", .7), .1), .24, 0))), 2)
add("elite_echo_annonce", -11, alt(lambda i: M((snapped(("bizarre_02", 1.3, 0, 0), ("verrecasse_04", 1.0, 0, 0), ("clac_3", 1.0, 0, -2)), 0, 0), (dec(tone([(880, 0), (1319, -2), (2637, -4)], .5, .7, vib=.01), .55), 0, -5), (swell(rev(dec(S("bizarre_05", .7), .6)[:n(.4)]), 1.5), .05, -8))), 2)
add("elite_echo", -11, alt(lambda i: room(M((dec(S("arcfoudre", .7, 0, .5), .4), 0, 0), (dec(S("verrecasse_03", .6), .5), 0, 0), (lp(dec(S("explosion_b", .7), .4), 700), 0, -1), (hp(S("bizarre_01", .9), 700), .03, -5)), .6, -16)), 2)

# --- La forge (M8) : une enclume à elle, un marteau qui rebondit, l'acier qui chante ------------------------------------------------
add("forge_frappe", -12, alt(lambda i: M((dec(S("enclume_4", pick([1.0, .97, 1.04], i)), 1.0), 0, 0), (sat(dec(S("metalsourd_05", .9), .15), 5), 0, -1), (dec(S("enclume_4", 1.02), .3), .13, -11), (hp(S("etincelle", .9), 2000), .01, -10), (hp(dec(S("feu_03", 1.2), .3), 900), .03, -13)), True), 3)
add("forge_prete", -15, alt(lambda i: M((bp(swell(fit(S("feu_04", .9), .5), 1.2), 300, 5000), 0, 0), (dec(S(pick(["tinte_3", "tinte_2"], i), pick([.8, .9], i)), .6), .42, 0), (hp(S("etincelle", 1.1), 1800), .4, -8))), 2)

# --- Crachats de la Mère (M9) : humides, jamais une explosion ----------------------------------------------------------------------
add("crachat_mortier", -13, alt(lambda i: M((sweep(S("glu_02", 1.0), 1.5, .8), 0, 0), (dec(S("bulle_2", .8), .15), 0, 0), (hp(dec(S("vapeur_3", 1.3), .3), 600), .01, -7), (lp(dec(S("claque_02", .7), .2), 700), 0, 0), (dec(S("cri_bete_02", .8), .3), .02, -7))), 3)
add("crachat_gobage", -11, alt(lambda i: M((dec(S("slime_slime_07", .8), .4), 0, 0), (S("glu_04", .7), .02, 0), (dec(S("rugit_2", 1.1), .5), 0, -4), (bp(S("cri_bete_04", .9), 300, 4000), .03, -3), (lp(dec(S("claque_06", .6), .3), 600), 0, 1))), 2)
# Jet verrouillé (M3) : c'était le son le plus agressif du jeu, tout entre 2 et 6 kHz ; un corps à 600 Hz, une gorge qui se ferme
add("jet_verrouille", -13, lambda i: M((dec(tone([(590, 0), (885, -3), (1770, -7)], .3, .4, vib=.01), .35), 0, 0), (dec(S("glu_01", 1.2), .25), 0, 0), (lp(old("bos_mere_crachat_lock_1.wav"), 5000), 0, -9), (dec(S("clac_2", .8), .1), 0, -4)), 1)

# --- Un fichier par événement (M16) -----------------------------------------------------------------------------------------------
add("choc_boss", -10, alt(lambda i: room(M((dec(S("explosion_a", .8), .6), 0, 0), (dec(S("roche_brise", .7), .4), 0, 0), (sat(dec(S("claque_01", .7), .2), 5), 0, 0), (S("pierres_03", .8), .12, -9)), .7, -16, 3500)), 2)
add("choc_mur", -13, alt(lambda i: M((dec(S("rochetombe_01", 1.0), .25), 0, 0), (dec(S("metalsourd_04", .8), .2), 0, 0), (hp(dec(S("pierres_02", 1.1), .4), 400), .05, -6), (lp(dec(S("boule_chute", .9, .07), .25), 300), 0, 0))), 3)
add("chute_boss", -10, lambda i: room(M((S("boule_chute", .6), 0, 2), (S("eboulement", .7, .4, 1.8), .08, -3), (dec(S("fonte_27", .5), 1.5), .02, -4), (S("pierres_01", .7), .5, -9)), 1.2, -14, 3000), 1)
add("entree_faille", -14, alt(lambda i: M((fade(rev(dec(S("bizarre_04", .7), 1.0))[-n(.4):], .1, .01), 0, -2), (dec(S("teleporte_02", .7), .7), .38, 0), (hp(dec(S("verre_01", .7), .5), 600), .4, -4), (lp(dec(S("claque_02", .6), .3), 500), .38, 0))), 2)
add("transformation", -12, lambda i: room(M((swell(rev(dec(S("gong_1", .8), 1.2)[:n(.6)]), 1.6), 0, 0), (dec(S("feu_04", .7), .6), .55, 0), (dec(S("gong_1", .7), 1.4), .58, 0), (tone([(293.66, 0), (440, -2), (880, -6)], 1.0, 1.3), .58, -3)), .9, -15), 1)

# --- Matière d'un héros touché en duel (M6) : on reconnaît qui on touche --------------------------------------------------------------
HERO = {"fantassin": [("cuirtombe", 1.0, 0), ("tole_04", 1.3, -4), ("ceinture_1", 1.0, -5)], "severe": [("verre_03", .9, -1), ("drap_3", 1.2, 0), ("verrecasse_04", 1.3, -6)],
        "demain_9": [("drap_4", 1.4, 0), ("bizarre_04", 1.4, -6), ("cuir_2", 1.4, 0)], "breche": [("rochecasse_02", .8, 0), ("fonte_21", .8, -2), ("metalsourd_01", .8, 0)]}
for who, stuff in HERO.items():
    add("imp_heros_" + who, -15, alt(lambda i, p=stuff: M(*[(dec(S(k, r * pick(VAR, i)), .2), .004 * j, g) for j, (k, r, g) in enumerate(p)], (dec(S(pick(["choc_01", "choc_03", "choc_05"], i), .9), .12), 0, -2))), 3)

# --- Ceux qu'on n'entendait pas venir (I4) : frottement de lame, baril qui ballotte, ailes, cuve du Tireur, fioles du Soigneur --------------
add("frottement_faucheur", -20, lambda i: M((bp(sweep(S(pick(["griffe_1", "lame_01", "couteau_2", "lame_03"], i), .7 * pick(VAR, i)), .8, 1.2)[:n(.22)], 900, 6500), 0, 0), (dec(S(pick(["cuir_1", "tissuclic_1", "cuir_2", "tissuclic_2"], i), 1.1), .1), 0, -6)), 4)
add("ballot_petard", -20, lambda i: M((dec(S(pick(["gamelle_1", "tole_04", "metalsourd_06", "gamelle_1"], i), pick([1.4, 1.6, 1.3, 1.15], i)), .1), 0, 0), (bp(dec(S("feu_01", 1.4, .2 * i, .16), .16), 1800, 6000), 0, -5)), 4)
add("ailes_volant", -19, lambda i: M(*[(fade(bp(S(pick(["drap_1", "drap_3", "drap_4", "drap_2"], i + k), 1.5 * pick(VAR, i)), 250, 4200)[:n(.09)], .012, .05), .085 * k, -1.5 * k) for k in range(3)], (dec(S(pick(["insecte_0", "insecte_2", "insecte_4", "insecte_0"], i), .8), .25), 0, -9)), 4)
add("cuve_tireur", -21, lambda i: M((dec(S(pick(["cle_02", "treuil_6", "cle_01", "treuil_2"], i), .9 * pick(VAR, i)), .12), 0, 0), (dec(S(pick(["metalsourd_04", "metalsourd_06", "metalsourd_05", "metalsourd_04"], i), pick([1.0, 1.0, 1.0, 1.2], i)), .12), .03, -3)), 4)
add("fioles_soigneur", -21, lambda i: M((dec(S(pick(["fiole_01", "fiole_02", "fiole_03", "fiole_05"], i), .9 * pick(VAR, i)), .2), 0, 0), (bp(S(pick(["drap_1", "drap_3", "drap_4", "drap_2"], i), 1.0), 200, 3000)[:n(.25)], 0, -4)), 4)

# --- Crêtes vraies, clairance (M14) : les fichiers d'origine dépassaient 0 dBTP ; mêmes sons, tenus --------------------------------------
add("telegraph_tank", -11, lambda i: M((dec(old("telegraph_tank_{}.wav".format(i + 1)), .9, .3), 0, 0), (snapped((pick(["fonte_2", "fonte_10"], i), 1.4, 0, 0), (pick(["claque_06", "claque_01"], i), 1.2, 0, 0), ("enclume_1", 1.2, 0, -3), t60=.2), 0, -5)), 2)
add("arrivee_boss", -11, lambda i: old("boss_spawn_bionic.wav"), 1)
add("retour_demain", -13, lambda i: old("demain_retour_{}.wav".format(i + 1)), 2)
add("fonte_vague", -12, lambda i: M((lp(old("boss_fonte_vague_{}.ogg".format(i + 1)), 9000), 0, 0), (dec(S("feu_02", .7), .5), 0, -7)), 2)


# --- Bourdonnement de la Faille (M15) : l'original s'éteignait plus d'une seconde à chaque tour ---------------------------------------
def level_of(x, k):
    return np.sqrt(np.maximum(uniform_filter1d(x * x, k, mode="wrap"), 0))


def hum(i):
    x = D.read(os.path.join(D.GODOT, "qvantor_portal_hum.wav"))
    m = level_of(x, n(.1))
    good = np.nonzero(m > np.median(m) * .6)[0]
    return x[good[0]:good[-1]]


_x = hum(0)
add("bourdon_faille", -20, D.loop(hum, len(_x) / D.SR - .9, .8), 1, seamless=True)


# --- Cour (M18) : une rafale isolée revenait à chaque minute ----------------------------------------------------------------------------
def court():
    """Stéréo comme l'original, même niveau, même boucle : seule la rafale est retenue. Écrit à part : les autres sons sont mono."""
    x, sr = sf.read(os.path.join(D.GODOT, "amb_cour.ogg"), always_2d=True)
    k = int(.4 * sr)
    m = level_of(x.mean(1), k)
    x = x * uniform_filter1d(np.minimum(1.0, np.median(m) * 1.6 / np.maximum(m, 1e-9)), k, mode="wrap")[:, None]
    with sf.SoundFile(os.path.join(D.OUT, "ue_amb_cour_1.ogg"), "w", sr, x.shape[1], format="OGG", subtype="VORBIS") as out:
        for j in range(0, len(x), sr):
            out.write(x[j:j + sr].astype(np.float32))


# --- Voix propres des boss (M11) : quinze sons encore en 24 kHz, sans aigu ni matière ; la synthèse reste, une vraie prise la porte ------------
FLESH = {"contremaitre": {"intro": [("chaine_02", .7, 0), ("fonte_27", .5, .1), ("rugit_1", .6, .15)], "stunned": [("vapeur_1", .7, 0), ("tole_03", .7, .05)], "hit": [("fonte_10", 1.2, 0), ("choc_05", 1.0, 0)]},
         "mere_crachat": {"intro": [("rugit_3", .8, 0), ("glu_02", .6, .1), ("cri_bete_04", .7, .2)], "stunned": [("cri_bete_02", .7, 0), ("glu_04", .7, .05)], "hit": [("claque_04", 1.0, 0), ("glu_03", 1.2, 0)], "step": [("glu_01", .8, 0), ("boule_chute", 1.0, 0)]},
         "astrarique": {"intro": [("cloche_1", .5, 0), ("verrebrise", .6, .1), ("gong_1", .5, 0)], "stunned": [("cloche_3", .6, 0), ("verretombe_01", .7, .08)], "hit": [("cristal_2", 1.0, 0), ("objpierre_01", 1.0, 0)], "recover": [("cloche_2", .6, 0), ("vent_2", .8, 0)]},
         "grand_recycleur": {"intro": [("machine_08", .8, 0), ("tole_01", .5, .05), ("sirene_1", .5, .2)], "stunned": [("vapeur_5", .7, 0), ("metaltombe_1", .7, .05)], "hit": [("tole_02", 1.2, 0), ("metalclaque", 1.2, 0)]}}
LEVELS = {"intro": -11, "stunned": -14, "hit": -15, "step": -15, "recover": -16}
for who, moments in FLESH.items():
    for moment, stuff in moments.items():
        def flesh(i, w=who, m=moment, p=stuff):
            x = old("bos_{}_{}_1.wav".format(w, m), pick(VAR, i))
            d = len(x) / D.SR
            return room(M((x, 0, -3), *[(fade(hp(S(k, r * pick(VAR, i))[:n(max(d - t, .15))], 90), 0, .08), t, -3 - 2 * j) for j, (k, r, t) in enumerate(p)]), .5, -18, 5000)
        add("bos_{}_{}".format(who, moment), LEVELS[moment], alt(flesh), 3 if moment in ("hit", "step") else 1)

if __name__ == "__main__":
    if not sys.argv[1:] or any(w in "amb_cour" for w in sys.argv[1:]):
        court()
    D.main()
