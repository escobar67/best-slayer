#!/usr/bin/env python3
"""Sons de l'Arpenteur, du Bourdon et du Glaneur : montages des prises CC0 déjà créditées (Audio/sources/cc0/README.md).

- Arpenteur : pointes d'acier, cliquet, corde tendue ; sa frappe déchire. Sec et aigu, jamais grave.
- Bourdon : une vraie cloche de fonderie. Ses cinq notes montent (ring_1 à ring_5) : on sait où il en est sans le regarder.
- Glaneur : ferraille remuée, chaînes ; sa hotte qui se vide est un éboulement de tôle.

  python3 unreal/tools/derive_bestiary_sounds.py [mot ...]   tout refaire, ou les sons dont le nom contient un des mots
Outils et niveaux de derive_world_sounds.py ; contrôle : check_sounds.py.
"""
import derive_world_sounds as D
from derive_world_sounds import M, S, add, alt, bp, dec, hp, lp, n, pick, rev, room, snapped, swell, sweep, tone

D.SOUNDS.clear()   # seulement les nôtres

# --- Arpenteur ----------------------------------------------------------------------------------------------------------
# Annonce : le compas s'ouvre d'un coup sec, sa corde vibre haut (4 à 9 kHz, au-dessus de la mêlée), puis le cliquet compte
add("arpenteur_telegraph", -11, alt(lambda i: M((snapped(("verrou_2", 1.5, 0, 1), ("cle_01", 1.7, 0, 0), ("couteau_1", 1.3, 0, -2), t60=.16), 0, 1),
    (dec(tone([(1480 * (1 + .09 * i), -8), (3960 * (1 - .05 * i), 0), (6350 * (1 + .04 * i), 0), (8600 * (1 - .04 * i), 0)], .6, .6, vib=.004), .6, .18), 0, 0),
    *[(dec(S("cle_01", 1.9 + .12 * k), .05), .07 + .085 * k * (1 - .055 * k), -7 + 1.1 * k) for k in range(6)], (swell(rev(dec(S("lame_01", .9), .5)), 1.6), .1, -9), d=.72)), takes=2)
add("arpenteur_voc", -15, lambda i: M((dec(S(pick(["ressort_1", "ressort_7", "grince_1"], i), pick([1.5, 1.35, 1.7], i)), .35), 0, 0), (dec(S("cle_02", 1.6), .08), .02, -6), d=.5), takes=3)
add("arpenteur_trace", -9, alt(lambda i: room(M((S("lame_03", .82), 0, 0), (dec(S("couteau_2", .7), .25), 0, -2), (hp(dec(S("laser_01", .5), .4), 250), .015, -6),
    (dec(S("verrecasse_01", .62), .5), .03, -5), (lp(dec(S("metalsourd_01", .7), .2), 900), 0, -2)), .5, -17, 5200)), takes=2)
add("arpenteur_point", -10, alt(lambda i: room(M((dec(S("couteau_1", .9), .18), 0, 0), (dec(S("lame_01", 1.05), .3), .01, -2), (dec(S("fonte_27", 1.5), .35), .05, -3)), .35, -19)), takes=2)
add("arpenteur_death", -12, alt(lambda i: M((dec(S("ressort_7", .8), .4), 0, -2), (dec(S("fonte_16", .9), .6), .20, 0), (dec(S("lame_03", .7), .4), .24, -5), (dec(S("tinte_2", .8), .5), .52, -4), (dec(S("tinte_3", .9), .4), .74, -8), d=1.3)), takes=2)
add("arpenteur_hit", -14, lambda i: M((dec(S(pick(["cle_01", "cle_02", "cle_04"], i), 1.05), .14), 0, 0), (dec(S(pick(["fonte_2", "fonte_21", "fonte_33"], i), 1.6), .22), 0, -4), d=.32), takes=3)
add("arpenteur_body", -14, lambda i: M((dec(S(pick(["metalsourd_04", "metalsourd_05", "metalsourd_06"], i), 1.15), .16), 0, 0), (dec(S(pick(["tinte_2", "tinte_3", "cle_04"], i), 1.2), .3), .01, -7), d=.36), takes=3)
# Pas : une pointe d'acier sur la dalle
add("arpenteur_pas", -20, lambda i: M((dec(S(pick(["pasmetal_03", "pasmetal_09", "pasmetal_10", "pasmetal_23"], i), 1.7 - .08 * i), .05), 0, 0), (dec(S(pick(["couteau_1", "cle_02", "couteau_3", "bois_craque"], i), 2.0 + .1 * i), .04), 0, -3), d=.12), takes=4)

# --- Bourdon ------------------------------------------------------------------------------------------------------------
BELL = [(1, 0), (2, -2), (2.4, -5), (3, -7), (4, -6), (5.33, -12), (6.67, -15)]   # partiels d'une cloche fondue : bourdon, prime, tierce mineure, quinte, nominale


def bell(f, d, t60, strike="fonte_10", r=.8):
    return M((tone([(f * k, g) for k, g in BELL], d, t60, up=.001, vib=.0015), 0, 0), (dec(S(strike, r), .12), 0, -4), (hp(dec(S("enclume_1", r * 1.1), .1), 600), 0, -9))


STEPS = [0, 3, 5, 7, 10]   # elle grimpe vers la septième : la suite manque, on l'attend
for k, semi in enumerate(STEPS):
    add("bourdon_ring_{}".format(k + 1), -14 + .9 * k, lambda i, k=k, semi=semi: M((bell(196 * 2 ** (semi / 12), .7, .5 + .1 * k, "fonte_10", .8 + .06 * k), 0, 0),
        (dec(bp(S("feu_03", 1.4), 900, 6000), .2), .02, -16 + 2 * k), d=.6))
add("bourdon_telegraph", -10.5, alt(lambda i: M((dec(S("treuil_2", 1.2), .3), 0, 0), (dec(S("enclume_4", .8), .14), 0, -1), (bell(165, .7, .5), .02, -5), (swell(bp(S("vent_1", 1.2, .2, .6), 250, 3000), 2), .1, -6), d=.75)), takes=2)
add("bourdon_rise", -9.5, lambda i: M((dec(S("grince_2", .8), .3), 0, -1), (swell(sweep(tone([(220 * k, g) for k, g in BELL], 1.3, 3.0, up=.02), .8, 1.7), .8), .02, -2),
    (swell(rev(dec(S("cloche_1", .6), 1.2))[:n(.95)], 1.6), .0, -1), (dec(S("chaine_02", .9), .4), .1, -7), d=.95), takes=1)
add("bourdon_overload", -7, alt(lambda i: room(M((bell(98 * (1 + .05 * i), 2.4, 2.2, "enclume_1", .5), 0, 0), (dec(S("gong_1", .7 - .07 * i), 1.6), 0, -2), (lp(dec(S("explosion_a", .7), .5), 1400), 0, -3), (dec(S("fonte_10", .5), .8), 0, -4)), 1.2, -13, 4200)), takes=2)
# Coup porté « dans le silence » : le métal cède, une seule note claire et haute, sans la montée
add("bourdon_silence", -8, alt(lambda i: room(M((dec(S("enclume_4", 1.25 + .06 * i), .16), 0, 0), (bell(392 * (1 + .06 * i), .9, .7, "fonte_33", 1.3), 0, -2), (dec(S("verrecasse_01", 1.2), .25), .01, -7), (lp(dec(S("metalsourd_01", .6), .2), 700), 0, -3)), .5, -16)), takes=2)
add("bourdon_swing", -10, alt(lambda i: room(M((dec(S("metalsourd_01", .6), .2), 0, 0), (bell(147, .8, .6, "fonte_2", .6), .01, -3), (dec(bp(S("vent_2", 1.3, .1, .4), 200, 2500), .25), 0, -6)), .5, -17)), takes=2)
add("bourdon_voc", -16, lambda i: M((dec(S(pick(["grince_1", "treuil_6", "treuil_2"], i), pick([.6, .8, .7], i)), .5), 0, 0), (dec(S(pick(["cloche_3", "cloche_1", "cloche_2"], i), .45), .6), .05, -11), d=.65), takes=3)
add("bourdon_death", -9, alt(lambda i: room(M((bell(110, 1.6, 1.0, "enclume_1", .5), 0, -2), (dec(S("tole_01", .6), .4), .02, -3), (dec(S("fonte_16", .5), .7), .42, 0), (bell(92, 1.2, .8, "fonte_2", .45), .42, -4),
    (dec(S("rocher_roule", .9, .1, .9), .7), .6, -7), d=1.9), .8, -17)), takes=2)
add("bourdon_hit", -14, lambda i: M((dec(S(pick(["enclume_1", "enclume_4", "fonte_33"], i), .95), .12), 0, 0), (dec(S(pick(["fonte_2", "fonte_21", "fonte_10"], i), .9), .25), 0, -4), d=.34), takes=3)
add("bourdon_body", -14, lambda i: M((dec(S(pick(["metalsourd_01", "metalsourd_04", "metalsourd_05"], i), .7), .2), 0, 0), (dec(S(pick(["fonte_27", "fonte_10", "fonte_16"], i), .7), .3), 0, -5), d=.4), takes=3)

# --- Glaneur ------------------------------------------------------------------------------------------------------------
# Annonce : la hotte cogne d'un bloc, la tôle résonne à 0,8 à 1,3 kHz (sa bande à lui), puis la chaîne se tend
add("glaneur_telegraph", -10.5, alt(lambda i: M((snapped(("tole_02", 1.15, 0, 1), ("gamelle_1", 1.0, 0, 0), ("claque_04", 1.3, 0, -3), t60=.16), 0, -2),
    (dec(tone([(800 * (1 + .05 * i), 0), (1015 * (1 + .05 * i), 0), (1290 * (1 + .05 * i), 0), (1880, -4), (4300, -9)], .6, .5, vib=.006), .45, .16), 0, 0),
    (swell(S("chaine_01", 1.1, 0, .55), 1.4), .08, -9), (dec(S("couteau_3", .8), .2), .3, -10), d=.68)), takes=2)
add("glaneur_voc", -15, lambda i: M((dec(S(pick(["gamelle_1", "tole_04", "tole_05"], i), pick([1.0, .9, 1.1], i)), .25), 0, 0), (dec(S("chaine_03", pick([.9, 1.1, 1.0], i)), .4), .03, -4), d=.55), takes=3)
add("glaneur_hook", -10, alt(lambda i: room(M((dec(S("griffe_1", .7), .3), 0, 0), (dec(S("couteau_1", .75), .2), 0, -2), (dec(S("metalclaque", .9), .16), .03, -2), (dec(S("tole_03", 1.1), .25), .06, -7)), .35, -19)), takes=2)
add("glaneur_catch", -14, alt(lambda i: M((dec(S("tole_04", 1.0), .16), 0, 0), (dec(S("metaltombe_1", 1.25), .3), .01, -3), (dec(S("tinte_3", 1.0), .2), .05, -9), d=.45)), takes=3)
add("glaneur_dump", -8, alt(lambda i: room(M((dec(S("tole_01", .7), .3), 0, 0), (dec(S("metaltombe_1", .8), .6), .04, 0), (dec(S("metaltombe_2", .75), .7), .13, -1), (dec(S("fonte_33", .6), .5), .19, -2), (dec(S("tole_05", .8), .4), .27, -3),
    (S("eboulement", 1.2, .2, .9), .02, -6), (dec(S("fonte_21", .8), .4), .42, -7), d=1.5), .5, -17)), takes=2)
add("glaneur_spill", -10, alt(lambda i: room(M((dec(S("metaltombe_2", .9), .5), 0, 0), (dec(S("tole_02", .8), .3), .05, -1), (dec(S("fonte_27", .8), .4), .16, -2), (dec(S("tole_03", 1.0), .3), .28, -4), (dec(S("tinte_2", .9), .4), .45, -8), d=1.1), .4, -18)), takes=2)
add("glaneur_death", -11, alt(lambda i: M((dec(S("cuirtombe", .8), .3), 0, 0), (dec(S("tole_05", .7), .4), .18, -1), (dec(S("chaine_02", .8), .6), .2, -4), (dec(S("gamelle_1", .8), .5), .4, -5), d=1.1)), takes=2)
add("glaneur_hit", -14, lambda i: M((dec(S(pick(["claque_01", "claque_02", "claque_04"], i), 1.0), .12), 0, 0), (dec(S(pick(["tole_01", "tole_03", "tole_04"], i), 1.3), .16), 0, -4), d=.28), takes=3)
add("glaneur_body", -14, lambda i: M((dec(S(pick(["choc_01", "choc_03", "choc_05"], i), .95), .16), 0, 0), (dec(S(pick(["chaine_01", "chaine_02", "chaine_03"], i), 1.2), .2), .01, -8), d=.34), takes=3)

if __name__ == "__main__":
    D.main()
