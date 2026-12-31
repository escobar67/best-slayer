"""Interface, récompenses, réceptions, pas des géants : la forge à taille de main. Notes de la musique du jeu (D.NOTE), jamais un simple bip.

Règle : un geste d'interface = un objet réel qu'on touche (métal, pierre, braise) + une note de barre frappée s'il récompense.
"""
from atelier import son
from banc import D, bp, dec, ecrase, envers, fade, hp, lp, salle, sat
from recettes_ennemis import masse, souffle

N = D.NOTE
FONTE = (0, -8, -16, -25)


def touche(g, t, f, d=0.5, gain=0.0, metal=-7):
    """Une note de la forge : barre d'acier frappée, le marteau s'entend dans l'attaque, une braise saute."""
    g.pose(g.note([f, f * 1.002], d, d * 1.1, FONTE, 0.002), t + 0.006, gain, frappe=False, jeu=0.006)
    g.pose(dec(hp(g.p("marteau_", 1.1), 1800), 0.09), t, gain + metal)
    g.pose(dec(lp(g.p("fer_", 1.2), 1500), 0.08), t, gain + metal - 1)


def cran(g, t, r=1.0, gain=0.0):
    """Petit mécanisme : un cliquet et son ressort."""
    g.pose(dec(hp(g.b(["clac_", "verrou_"], 1.1 * r), 300), 0.09), t, gain)
    g.pose(dec(hp(g.p("fer_8", 1.5 * r), 700), 0.06), t + 0.004, gain - 5)


for _n, _r in (("card_hover", 1.0), ("hero_hover", 0.8), ("pvp_lobby_swap", 0.9), ("menu_mode_pick", 1.0)):
    @son(_n, 5 if _n != "menu_mode_pick" else 3, -3.0 if _n in ("hero_hover", "pvp_lobby_swap") else 0, stereo=True)
    def _(g, r=_r):
        """Le doigt passe sur l'acier : souffle très court, grain de métal, une étincelle."""
        g.pose(dec(hp(g.b("carte_", 1.2 * r), 500), 0.09), 0.003, 0)
        g.pose(dec(bp(g.p("plaque_", 1.7 * r), 900, 6000), 0.07), 0.003, -5)
        g.pose(dec(hp(g.p("etincelle_1", 1.1), 2500), 0.05), 0.022, -9)
        if g.nom == "menu_mode_pick":
            cran(g, 0.004, 1.0, 1)
        return salle(g.mix(4), -24, 0.35)


@son("menu_back", 3, stereo=True)
def _(g):
    cran(g, 0.004, 0.8, 0)
    g.pose(dec(lp(g.p("cuve_", 1.3), 900), 0.1), 0.012, -4)
    return salle(g.mix(4), -22, 0.4)


@son("card_pick", 4, 0.5, stereo=True)
def _(g):
    """Le choix est forgé : un coup de marteau, la carte se fige, deux notes montent."""
    g.pose(dec(hp(g.p("marteau_", 0.8), 900), 0.3), 0.004, 0)
    g.pose(dec(sat(bp(g.p("cuve_", 1.0), 120, 1600), 6), 0.2), 0.004, -1)
    g.pose(g.belier(130, 55, 0.03, 0.2), 0.003, -3, frappe=False)
    touche(g, 0.02, N[1], 0.5, -5, -20)
    touche(g, 0.1, N[3], 0.7, -4, -14)
    g.pose(hp(g.grains("etincelle_", 0.25, 6, (0.8, 1.4), 1.0, 0.05), 2500), 0.05, -15, frappe=False)
    return salle(ecrase(g.mix(5)), -16, 1.0, 0.2)


@son("offer_open", 2, 0.5, stereo=True)
def _(g):
    """Les cartes arrivent : l'air se retire, trois plaques se posent, la salle attend."""
    g.pose(g.souffle(["souffle_air", "jet_1"], 0.4, 0.15, (250, 2400, 500), 1.6, chute=0.1), 0, -5, frappe=False)
    for k in range(3):
        t = 0.15 + 0.09 * k
        g.pose(dec(hp(g.p("plaque_", 0.9 + 0.12 * k), 300), 0.2), t, -3 + k)
        g.pose(dec(lp(g.p("cuve_", 0.9 + 0.1 * k), 900), 0.2), t, -3)
        touche(g, t + 0.005, (N[0], N[2], N[3])[k], 0.9, -7, -24)
    g.pose(g.belier(100, 45, 0.05, 0.4), 0.33, -4, frappe=False)
    return salle(ecrase(g.mix(5)), -14, 1.4, 0.3)


@son("hero_lock", 2, 0.5, stereo=True)
def _(g):
    """Le héros est choisi : porte de fonte, chaîne, puis la quinte de la forge."""
    masse(g, 0.012, [("cuve_", 0.55, 0), ("plaque_", 0.6, -2)], 2.2, 0, None, 0.8)
    g.pose(dec(g.p("chaine_", 0.95, 0, 0.6), 0.5), 0.06, -9, frappe=False)
    for k, f in enumerate((N[0] / 2, N[0], N[2], N[4])):
        touche(g, 0.05 + 0.05 * k, f, 2.0 - 0.2 * k, -6 - k, -26)
    return salle(ecrase(g.mix(6)), -11, 2.2, 0.3)


@son("level_up", 3, 1.0, stereo=True)
def _(g):
    """Le niveau monte : la braise aspire, le marteau tombe, l'accord s'ouvre du grave à l'aigu et retombe en étincelles."""
    t = 0.2
    g.pose(envers(g.matiere(["flamme_1", "flamme_3", "flamme_8"], 0.4), t), 0, -8, frappe=False)
    g.pose(envers(g.note([N[2], N[4]], 0.5, 0.5), t), 0, -10, frappe=False)
    masse(g, t, [("cuve_", 0.8, 0), ("fer_", 0.8, 0)], 1.6, -1, None, 0.4)
    for k, f in enumerate((N[0], N[1], N[2], N[3], N[4], N[4] * 2)):
        touche(g, t + 0.055 * k, f, 1.6, -5 - 0.6 * k, -14)
    g.pose(dec(g.p(["flamme_8", "flamme_11", "flamme_1"], 0.9), 0.8), t + 0.01, -8)
    g.pose(hp(g.grains("etincelle_", 1.1, 26, (0.7, 1.5), 0.8, 0.06), 2500), t + 0.1, -14, frappe=False)
    return salle(ecrase(g.mix(5)), -11, 2.0, 0.2)


@son("gem", 6)
def _(g):
    """Ramassé cent fois par partie : bref, doux, un éclat de verre chaud. Hauteur légèrement différente à chaque prise."""
    f = N[3] * (1.0, 1.189, 0.891, 1.335, 1.059, 1.498)[g.i]
    g.pose(g.note([f], 0.2, 0.2, (0, -8, -16, -30), 0.003), 0.003, -4, frappe=False)
    g.pose(dec(hp(g.p("verre_", 1.0), 2000), 0.09), 0.003, -3)
    g.pose(dec(bp(g.b("fiole_", 1.1), 600, 5000), 0.09), 0.004, -5)
    return salle(g.mix(3), -24, 0.4, 0.1)


@son("item_gain", 5, 0.5, stereo=True)
def _(g):
    """Un objet tombe dans la main : le poids du métal, puis deux notes."""
    g.pose(dec(hp(g.p("chaine_", 1.2, 0, 0.25), 600), 0.2), 0.0, -8, frappe=False)
    g.pose(dec(bp(g.p("fer_", 1.05), 200, 3000), 0.16), 0.004, 0)
    g.pose(dec(hp(g.p("epee_", 1.1), 2500), 0.2), 0.004, -8)
    touche(g, 0.02, N[2], 0.45, -4 - 4 * (g.i % 2), -16)
    touche(g, 0.082 + 0.008 * g.i, N[3], 0.6, -3, -14)
    return salle(ecrase(g.mix(5)), -17, 0.9, 0.2)


@son("item_gain_high", 2, 0.5, stereo=True)
def _(g):
    """Une pièce rare : l'enclume, le verre de la Faille, l'accord entier."""
    masse(g, 0.012, [("gong_1", 0.9, 0), ("cuve_", 0.8, -1)], 1.7, 0, None, 0.7)
    g.pose(dec(hp(g.p("epee_", 0.8), 1500), 0.7), 0.012, -5)
    for k, f in enumerate((N[0], N[2], N[3], N[4], N[4] * 1.5)):
        touche(g, 0.04 + 0.07 * k, f, 1.8, -5 - 0.5 * k, -18)
    g.pose(g.grains("verre_", 1.2, 20, (0.5, 1.1), 0.9, 0.18), 0.1, -15, frappe=False)
    return salle(ecrase(g.mix(5)), -11, 2.2, 0.2)


for _k in range(4):
    @son("rarete_{}".format(_k + 1), 2, 0.5, stereo=True)
    def _(g, k=_k):
        """Même phrase, de plus en plus grande : une note, deux, trois avec le grave, puis la cloche et la Faille."""
        g.pose(g.ancien(), 0, -4, frappe=False)
        g.pose(dec(hp(g.p("marteau_", 0.9 - 0.08 * k), 1200), 0.15 + 0.08 * k), 0.006, -7)
        g.pose(dec(sat(bp(g.p("cuve_", 1.0 - 0.1 * k), 110, 1500), 6), 0.2 + 0.12 * k), 0.006, -6 + k)
        for j, f in enumerate(N[1:2 + k] if k < 3 else N[1:5]):
            touche(g, 0.006 + 0.09 * j, f, 0.6 + 0.35 * k, -4, -22)
        if k >= 2:
            g.pose(g.belier(105, 42, 0.06, 0.3 + 0.25 * k), 0.006, -3 + (k - 2) * 3, frappe=False)
            g.pose(g.grains("verre_", 0.5 + 0.35 * k, 8 + 8 * k, (0.5, 1.1), 0.9, 0.18), 0.1, -14, frappe=False)
        if k == 3:
            g.pose(dec(g.p(["boum_rond", "boum_grave"], 0.9), 1.6), 0.3, -4)
            g.pose(dec(g.p("gong_1", 0.7), 1.8), 0.3, -6)
            g.pose(envers(g.p("dechire_", 1.0, 0.2, 0.5), 0.28), 0, -13, frappe=False)
        return salle(ecrase(g.mix(5)), -17 + 2 * k, 0.8 + 0.5 * k, 0.2)

@son("wave_start", 3, 1.0, stereo=True)
def _(g):
    """La vague commence : la forteresse frappe l'enclume, la cloche de fonte répond, les chaînes se tendent."""
    g.pose(g.ancien(), 0, -6, frappe=False)
    t = 0.013
    masse(g, t, [("cuve_", 0.5, 0), ("plaque_", 0.55, -2)], 2.8, 0, None, 1.0)
    g.pose(dec(g.p("gong_1", 0.5), 2.2), t, -2)
    g.pose(dec(hp(g.p("marteau_", 0.5), 500), 0.9), t, -4)
    g.pose(dec(g.p("chaine_", 0.8, 0, 1.0), 1.0), 0.18, -10, frappe=False)
    g.pose(g.note([N[0] / 2, N[2] / 2], 2.4, 2.8, (0, -10, -20, -30), 0.01), t, -6, frappe=False)
    return salle(ecrase(g.mix(7), rel=0.18), -9, 2.8, 0.5)


@son("gate_open", 3, 0.5)
def _(g):
    """Une porte de la Faille s'ouvre : la tôle cède, la fonte grince, quelque chose souffle derrière."""
    g.pose(g.ancien(cale=True), 0, -4, frappe=False)
    masse(g, 0.02, [("plaque_", 0.55, 0), ("cuve_", 0.6, 0)], 2.0, -2, "fer_", 0.6)
    g.pose(g.b("grince_", 0.7)[:D.n(1.2)], 0.12, -8, frappe=False)
    g.pose(dec(g.p("dechire_", 0.7, 0.2), 1.4), 0.1, -5, frappe=False)
    t = g.T
    masse(g, max(t, 0.3), [("cogne_", 0.6, 0), ("cuve_", 0.5, 0)], 2.4, 0, "fer_", 0.7)
    return salle(ecrase(g.mix(7)), -10, 2.2, 0.6)


@son("foyer_palier", 2, 0.5, stereo=True)
def _(g):
    g.pose(g.ancien(), 0, -5, frappe=False)
    masse(g, 0.008, [("cuve_", 0.8, 0)], 1.6, -2, None, 0.5)
    g.pose(dec(g.p(["flamme_1", "flamme_3"], 0.9), 1.1), 0.02, -5)
    for k, f in enumerate((N[0], N[2], N[3])):
        touche(g, 0.02 + 0.08 * k, f, 1.3, -5, -20)
    return salle(ecrase(g.mix(5)), -13, 1.7, 0.3)


@son("transformation", 2, 1.0)
def _(g):
    t = g.T
    g.pose(envers(g.p("dechire_", 0.8, 0.2, 0.8), t), 0, -5, frappe=False)
    g.pose(envers(g.note([N[0], N[1]], 0.8, 0.7), t), 0, -7, frappe=False)
    souffle(g, t, 1.6, 0)
    masse(g, t, [("gong_1", 0.7, 0), ("cuve_", 0.65, 0)], 2.2, 0, "verre_", 0.9)
    g.pose(g.note([N[0] / 2, N[0], N[2]], 1.8, 2.0, FONTE, 0.006), t, -7, frappe=False)
    return salle(ecrase(g.mix(7), rel=0.16), -10, 2.4, 0.5)


@son("forge_frappe", 6, 0.5)
def _(g):
    """Le marteau de l'Enchanteresse : la prise d'enclume, son poids, les étincelles."""
    g.pose(dec(hp(g.p("marteau_", 0.8), 500), 0.5), 0.005, 0)
    g.pose(dec(sat(bp(g.p("cuve_", 0.8), 110, 1500), 6), 0.25), 0.005, -1)
    g.pose(dec(g.p("poing_", 1.0), 0.18), 0.005, -3)
    g.pose(dec(hp(g.p(["clang", "assiette", "poele_1"], 1.0), 1200), 0.4), 0.005, -9)
    g.pose(hp(g.grains("etincelle_", 0.35, 12, (0.7, 1.4), 1.1, 0.05), 2500), 0.02, -11, frappe=False)
    return salle(ecrase(g.mix(6)), -16, 0.9, 0.5)


@son("lock_take", 3)
def _(g):
    """Une pince de forge se referme sur la cible."""
    g.pose(g.ancien(), 0, -3, frappe=False)
    cran(g, 0.004, 0.95, 0)
    g.pose(dec(bp(g.p("fer_", 1.2), 220, 2600), 0.09), 0.018, -2)
    g.pose(dec(hp(g.p("epee_", 1.2), 2500), 0.12), 0.02, -12)
    return salle(g.mix(4), -23, 0.4)


@son("lock_switch", 3)
def _(g):
    cran(g, 0.004, 1.25, 0)
    g.pose(dec(bp(g.p("fer_8", 1.5), 500, 4000), 0.05), 0.012, -4)
    return salle(g.mix(4), -25, 0.3)


for _k in (1, 2, 3):
    @son("rebond_{}".format(_k), 3, 0.5)
    def _(g, k=_k):
        """Chaque rebond monte et grossit."""
        g.pose(dec(hp(g.p("eclair_sol", 0.9 + 0.12 * k), 1200), 0.12), 0.004, -2)
        g.pose(dec(bp(g.p("fer_", 1.0 + 0.1 * k), 220, 2600), 0.14), 0.004, -1)
        touche(g, 0.004, N[k] * (1, 0.994, 1.006)[g.i], 0.25 + 0.12 * k, -9, -20)
        g.pose(g.belier(150, 60, 0.02, 0.1 + 0.05 * k), 0.003, -6 + 2 * k, frappe=False)
        return salle(ecrase(g.mix(5)), -20 + k, 0.5 + 0.15 * k)


@son("trempe", 3, 0.5)
def _(g):
    """L'acier brûlant plonge : choc, sifflement, vapeur."""
    g.pose(dec(sat(bp(g.p("cuve_", 0.8), 100, 1500), 6), 0.4), 0.005, 0)
    g.pose(g.belier(110, 45, 0.04, 0.35), 0.004, 0, frappe=False)
    g.pose(dec(hp(g.p("jet_", 0.9), 900), 0.8), 0.01, 0, frappe=False)
    g.pose(dec(g.b("bulle_", 0.7), 0.4), 0.08, -8)
    g.pose(dec(hp(g.p("marteau_", 0.7), 900), 0.3), 0.005, -4)
    return salle(ecrase(g.mix(6)), -15, 1.0)


@son("coop_revive", 2, 0.5)
def _(g):
    g.pose(dec(bp(g.p("fer_", 0.9), 150, 2400), 0.25), 0.006, 0)
    g.pose(dec(g.p("poing_", 0.95), 0.2), 0.006, -3)
    for k, f in enumerate((N[0], N[2], N[4])):
        touche(g, 0.01 + 0.08 * k, f, 0.9, -2, -18)
    g.pose(dec(g.matiere(["flamme_1", "flamme_8"], 0.7), 0.7), 0.02, -9, frappe=False)
    return salle(ecrase(g.mix(5)), -14, 1.2, 0.3)

# --- Le corps : réceptions dures et pas des géants --------------------------------------------------------------------

for _h, _t in (("fantassin", 1.0), ("severe", 0.9), ("demain_9", 0.8), ("breche", 1.7)):
    @son("reception_dure_" + _h, 4)
    def _(g, t=_t):
        g.pose(dec(g.ancien(), max(g.T, 0.01) + 0.18), 0, -2, frappe=False)
        masse(g, max(g.T, 0.01), [("cogne_", 1.0 / t ** 0.4, 0), ("fer_", 0.9 / t ** 0.4, -4)], t, -2, "roc_", 0.3)
        # l'armure de chacun répond au sol
        f, r, k = {"fantassin": ("epee_", 0.7, -5), "severe": ("verre_", 0.5, -4), "demain_9": ("etincelle_", 0.8, -3), "breche": ("roc_casse", 0.7, 0)}[g.nom[15:]]
        g.pose(dec(hp(g.p(f, r), 500 if r > 0.6 else 300), 0.22), max(g.T, 0.01) + 0.004, k)
        return salle(ecrase(g.mix(5)), -19, 0.7)

for _s, _m in (("pierre", ("impact_pierre", 0.7, -2)), ("metal", ("plaque_", 0.55, -3)), ("dalle", ("cogne_2", 0.8, -2)), ("astre", ("roc_", 0.7, -5))):
    @son("pas_{}_geant".format(_s), 6, -0.7)
    def _(g, m=_m):
        g.pose(g.ancien(), 0, -9, frappe=False)
        masse(g, max(g.T, 0.01), [("cogne_", 0.7, -7), (m[0], m[1], 1)], 1.2, -5, "roc_" if g.nom != "pas_metal_geant" else None, 0.3)
        if g.nom == "pas_metal_geant":      # le caillebotis répond
            g.pose(g.modes([(212, 0), (347, -2), (590, -5), (1130, -10)], 0.5, 0.45, 0.01), max(g.T, 0.01), -3)
        elif g.nom == "pas_astre_geant":
            g.pose(dec(hp(g.p("verre_", 0.5), 900), 0.4), max(g.T, 0.01), -5)
        elif g.nom == "pas_dalle_geant":
            g.pose(dec(bp(g.p("claque_4", 1.1), 500, 3500), 0.12), max(g.T, 0.01), -2)
        return lp(salle(ecrase(g.mix(5)), -20, 0.7), 7000)
