"""Ce que l'on frappe, ce qui explose, ce qui meurt : la matière de chaque ennemi, puis les souffles."""
from atelier import son
from banc import D, bp, dec, ecrase, envers, hp, mord, salle, sat
from recettes_heros import matiere

# Un ennemi = un objet. c : sa surface, m : son volume (prises qui ne servent qu'à lui), modes : la note de sa carcasse (Hz, dB),
# tient : durée de cette note, d : durée du choc sec, chair : part de poing et de grave communs (dB), plus : son détail à lui.
CORPS = {
    "faucheur": dict(c=[("epee_", 0.95, 0)], m=[("fer_", 1.0, 0)], modes=[(1870, 0), (2960, -2), (4710, -6)], tient=0.16, d=0.14, chair=-7, plus=None),
    "tireur": dict(c=[("cuve_3", 1.2, 0), ("viande_2", 1.2, -4)], m=[("cuve_4", 0.9, 0)], modes=[(415, 0), (668, -3)], tient=0.2, d=0.2, chair=-9, plus="glou"),
    "tank": dict(c=[("cuve_1", 0.7, 0), ("marteau_4", 0.6, -7)], m=[("cuve_6", 0.55, 0), ("cogne_1", 0.8, -4)], modes=[(152, 0), (243, -1), (391, -4), (655, -9)], tient=0.36, d=0.34, chair=-3, plus=None),
    "petard": dict(c=[("poele_5", 1.1, 0), ("canon_3", 1.8, -8)], m=[(["cuve_3", "cuve_5", "cuve_1", "cuve_2", "cuve_6"], 1.5, 0)], modes=[(705, 0), (1130, -3), (1490, -8)], tient=0.09, d=0.09, chair=-10, plus=None),
    "fissureur": dict(c=[("roc_", 0.9, 0), ("impact_pierre", 1.0, -2)], m=[("roc_lourd", 1.0, 0), ("cogne_", 0.8, -1)], modes=None, tient=0, d=0.24, chair=-6, plus="gravier"),
    "soigneur": dict(c=[("ding_", 1.0, 0), ("assiette", 0.9, -5)], m=[("poele_2", 0.6, 0)], modes=[(1245, 0), (1868, -2), (3320, -8)], tient=0.5, d=0.3, chair=-10, plus="fioles"),
    "volant": dict(c=[("etincelle_1", 0.9, 0), ("plaque_4", 1.6, -2)], m=[("claque_2", 1.3, 0)], modes=None, tient=0, d=0.06, chair=-9, plus="aile"),
    "arpenteur": dict(c=[("clang", 1.9, 0)], m=[("clang", 0.8, 0), ("fer_7", 1.5, -2)], modes=[(3480, 0), (5230, -3)], tient=0.3, d=0.045, chair=-12, plus=None),
    "bourdon": dict(c=[("gong_2", 1.2, 0), ("poele_6", 0.7, -4)], m=[("gong_2", 0.55, 0)], modes=[(196, 0), (471, -2), (784, -6)], tient=0.46, d=0.3, chair=-9, plus=None),
    "glaneur": dict(c=[(["fracas", "plaque_3", "brise_4", "plaque_6", "fracas"], 1.25, 0)], m=[("plaque_6", 0.8, 0), ("fer_5", 0.9, -3)], modes=None, tient=0, d=0.16, chair=-9, plus="ferraille"),
}


def detail(g, plus, t):
    """Ce qui bouge dans l'ennemi quand on le touche."""
    if plus == "glou":
        g.pose(dec(g.b("bulle_", 0.9), 0.2), t + 0.035, -3)
    elif plus == "gravier":
        g.pose(g.grains("roc_", 0.22, 9, (0.8, 1.5), 1.0, 0.06), t + 0.025, -11, frappe=False)
    elif plus == "fioles":
        g.pose(dec(hp(g.b("fiole_", 1.3), 1200), 0.25), t + 0.03, -3)
    elif plus == "aile":
        for k in (0.022, 0.05):
            g.pose(dec(bp(g.p("fouet_", 1.8), 250, 6000), 0.04), t + k, -9 - 120 * k)
    elif plus == "ferraille":
        for k in (0.05, 0.1, 0.16):
            g.pose(dec(hp(g.p("fer_8" if k == 0.1 else "etincelle_2", 1.2), 600), 0.07), t + k * g.r.uniform(0.85, 1.2), -11 - 20 * k)


def masse(g, t, mats, taille=1.0, gain=0.0, debris=None, long=0.6):
    """Un objet lourd arrive : clac, corps saturé, bélier, rebonds, débris. taille 0,5 (petit) à 3 (boss)."""
    g.pose(dec(hp(g.p("marteau_", 0.95 / taille ** 0.3), 1200), 0.12 * taille ** 0.5), t, gain - 4)
    for fam, r, k in mats:
        g.pose(dec(sat(g.p(fam, r), 7), long), t + 0.002, gain + k, jeu=0.002)
    g.pose(dec(sat(g.p("poing_", 1.0 / taille ** 0.25), 6), 0.3 * taille ** 0.5), t + 0.003, gain - 2)
    g.pose(g.belier(115 / taille ** 0.2, 50 / taille ** 0.25, 0.035 * taille ** 0.6, 0.25 * taille ** 0.8), t, gain + 1, frappe=False)
    if taille >= 1.5:
        g.pose(dec(g.p("crunch_", 0.95), 0.35 * taille), t + 0.012, gain - 3)
        for a in (0.06, 0.13, 0.24):
            g.pose(dec(bp(g.p(mats[0][0], mats[0][1] * 1.15), 160, 3000), 0.2), t + a * g.r.uniform(0.85, 1.2), gain - 12 - 30 * a)
    if debris:
        g.pose(g.grains(debris, 0.35 * taille + 0.15, int(12 * taille), (0.7, 1.5), 1.2, 0.1), t + 0.03, gain - 14, frappe=False)


def souffle(g, t, taille=1.0, gain=0.0, couleur="deton_"):
    """Explosion : claquement, boule de feu, onde grave, matière projetée, roulement au loin."""
    g.pose(dec(hp(g.p("claque_", 1.0), 1200), 0.15), t, gain + 1)
    g.pose(dec(g.p(couleur, 0.95 / taille ** 0.15), 0.5 * taille), t + 0.003, gain)
    g.pose(dec(g.p(["canon_1", "canon_2", "canon_4", "boum_3", "boum_meca"], 0.9), 0.5 * taille), t + 0.004, gain - 1)
    g.pose(g.belier(105, 36, 0.07 * taille, 0.5 * taille), t, gain + 2, frappe=False)
    g.pose(dec(g.p(["basse_1", "canon_mer", "boum_grave", "lointain"], 1.0), 0.7 * taille), t + 0.02, gain - 8)
    g.pose(dec(g.matiere(["flamme_1", "flamme_3", "flamme_8"], 0.6 * taille, 0.9), 0.6 * taille), t + 0.03, gain - 5, frappe=False)
    g.pose(dec(g.p("crunch_", 1.0), 0.4 * taille), t, gain - 3)
    g.pose(g.grains("roc_", 0.7 * taille, int(18 * taille), (0.6, 1.4), 1.3, 0.12), t + 0.06, gain - 15, frappe=False)


for _e, _c in CORPS.items():
    @son("imp_{}_claque".format(_e), 5)
    def _(g, c=_c):
        for fam, r, k in c["c"]:
            g.pose(dec(hp(g.p(fam, r), 250), c["d"] * 1.3), 0.004, k)
        if c["modes"]:
            g.pose(g.modes(c["modes"], c["tient"] + 0.05, c["tient"]), 0.004, -2)
        detail(g, c["plus"], 0.004)
        return salle(mord(ecrase(g.mix(4)), 0.004, 1.5), -26, 0.3)

    @son("imp_{}_masse".format(_e), 5)
    def _(g, c=_c):
        for fam, r, k in c["m"]:
            g.pose(dec(sat(bp(g.p(fam, r * (1 + 0.035 * (g.i - 2))), 70, 2400), 5), c["d"] * 1.7), 0.004, k)
        if c["modes"]:
            g.pose(g.modes([(f / 2, k) for f, k in c["modes"]], c["tient"] * 1.2 + 0.05, c["tient"] * 1.2), 0.004, -8 if c["tient"] and c["modes"][0][0] > 3000 else -1)
        g.pose(dec(sat(g.p("poing_", 1.0), 5), c["d"]), 0.004, c["chair"])
        g.pose(g.belier(120, 50, 0.025, c["d"]), 0.002, c["chair"], frappe=False)
        detail(g, c["plus"], 0.006)
        return salle(mord(ecrase(g.mix(5)), 0.004, 1.5), -24, 0.35)

for _h in ("fantassin", "severe", "demain_9", "breche"):
    @son("imp_heros_" + _h, 5)
    def _(g, h="demain" if _h == "demain_9" else _h):
        """La matière du héros reste une fraction de seconde dans la plaie : la lame qui bat, la braise, l'arc, le gravat."""
        f, r = {"fantassin": ("epee_", 0.95), "severe": ("flamme_11", 1.4), "demain": ("eclair_sol", 1.0), "breche": ("cogne_", 1.1)}[h]
        g.pose(dec(hp(g.p(f, r), 200), 0.13), 0.004, 0)
        g.pose(matiere(g, h, 0.22 if h != "demain" else 0.13), 0.004, 0, frappe=h != "severe")
        return salle(mord(ecrase(g.mix(4)), 0.004, 1.5), -26, 0.3)

# --- Morts : la voix de l'ennemi reste, son corps s'effondre vraiment
DEB = {"fissureur": "roc_", "tireur": "verre_", "soigneur": "verre_"}
for _e, _t in (("faucheur", 0.9), ("tireur", 0.9), ("tank", 2.0), ("petard", 0.7), ("fissureur", 1.9), ("soigneur", 1.2), ("volant", 0.7), ("arpenteur", 0.8), ("bourdon", 1.6), ("glaneur", 1.2)):
    @son("enemy_{}_death".format(_e), 4, 0.5)
    def _(g, e=_e, t=_t):
        x = g.ancien()
        g.pose(x, 0, -1, frappe=False)
        masse(g, 0.008, CORPS[e]["m"][:1] + CORPS[e]["c"][:1], t, -2, None, 0.35 + 0.15 * t)
        if CORPS[e]["modes"]:      # sa note tombe avec lui
            g.pose(D.sweep(g.modes(CORPS[e]["modes"], 0.7, 0.4 + CORPS[e]["tient"]), 1.05, 0.7), 0.01, -4)
        detail(g, CORPS[e]["plus"], 0.02)
        chute = 0.16 + 0.12 * t
        g.pose(dec(sat(g.p(CORPS[e]["m"][0][0], CORPS[e]["m"][0][1] * 0.85), 6), 0.3 + 0.1 * t), chute, -5)     # il touche le sol
        g.pose(g.grains(DEB.get(e, "fer_"), 0.3 + 0.2 * t, int(9 + 7 * t), (0.8, 1.7), 1.1, 0.1), chute, -10, frappe=False)
        return salle(ecrase(g.mix(6)), -17, 0.6 + 0.3 * t)


@son("enemy_die", 5)
def _(g):
    masse(g, 0.006, [("fer_", 0.9, 0), ("cuve_", 0.95, -2)], 1.3, 0, "fer_")
    g.pose(dec(g.p("viande_2", 0.85), 0.3), 0.01, -4)
    return salle(ecrase(g.mix(6)), -16, 0.9)

# --- Frappes et souffles


@son("faucheur_frappe", 5, 0.7)
def _(g):
    t = g.T
    g.pose(g.souffle(["jet_1", "jet_3", "souffle_air"], 0.38, t, (500, 3600, 900), 1.2, chute=0.05), 0, 0, frappe=False)
    g.pose(dec(hp(g.p("epee_", 1.0), 1600), 0.18), t, -5)
    g.pose(sat(g.p("fouet_", 0.95), 6), t, -5)
    g.pose(dec(bp(g.p("fer_", 1.0), 200, 1800), 0.1), t, -7)
    return salle(g.mix(5), -21, 0.5)


@son("ennemi_frappe", 5, 0.7)
def _(g):
    t = g.T
    g.pose(g.souffle(["souffle_air", "souffle_lourd"], 0.45, t, (220, 1500, 260), 1.5, chute=0.07), 0, 0, frappe=False)
    g.pose(dec(bp(g.p("cuve_", 0.9), 120, 1800), 0.2), t, -4)
    g.pose(sat(g.p("fouet_", 0.75), 6), t, -4)
    return salle(g.mix(5), -20, 0.6)


@son("tank_masse", 4, -0.6)
def _(g):
    masse(g, g.T, [("cuve_", 0.6, 0), ("plaque_", 0.65, -2)], 2.0, 0, "roc_", 0.2)
    return salle(mord(ecrase(g.mix(7), -18, 3), g.T, 6, 0.14), -20, 1.2, 0.5)


@son("fissureur_eruption", 4, 1.0)
def _(g):
    t = g.T
    masse(g, t, [("roc_casse", 0.7, 0), ("cogne_", 0.65, 0)], 1.9, 0, "roc_", 0.7)
    g.pose(dec(g.p("eboule", 0.9, 1.5, 0.9), 0.9), t + 0.03, -5, frappe=False)
    g.pose(dec(g.p("dechire_", 0.8, 0.2, 0.7), 0.5), t, -8, frappe=False)
    return salle(ecrase(g.mix(7)), -14, 1.2)


for _n, _k in (("explosion", 1.2), ("petard_explosion", 1.0)):
    @son(_n, 5, 0.5)
    def _(g, k=_k):
        souffle(g, 0.008, k)
        if g.nom.startswith("petard"):
            g.pose(dec(hp(g.p("fer_8", 1.1), 2000), 0.12), 0.008, 2)
            g.pose(g.grains("fer_", 0.6, 12, (0.9, 1.7), 1.2, 0.1), 0.05, -9, frappe=False)   # la coque vole en morceaux
        return salle(mord(ecrase(g.mix(8), -18, 3, rel=0.14), 0.008, 4), -13, 1.5)


@son("enemy_tireur_shot", 6, 0.7)
def _(g):
    t = g.T
    g.pose(dec(g.p("canon_", 1.35), 0.25), t, 0)
    g.pose(dec(g.b("glu_", 1.1), 0.3), t + 0.01, -4)
    g.pose(dec(bp(g.p("cuve_", 1.3), 250, 2600), 0.14), t, -3)
    g.pose(g.souffle(["jet_1", "jet_2"], 0.4, 0.05, (700, 3200, 900), 1.3, chute=0.12), t, -9, frappe=False)
    g.pose(g.belier(160, 62, 0.025, 0.14), t, -3, frappe=False)
    return salle(ecrase(g.mix(6)), -19, 0.6)


for _n, _m in (("impact_feu", "feu"), ("impact_faille", "faille"), ("impact_foudre", "foudre")):
    @son(_n, 5)
    def _(g, m=_m):
        if m == "feu":
            g.pose(dec(g.p(["flamme_8", "flamme_11", "flamme_1"], 1.2), 0.2), 0.004, -1)
            g.pose(dec(hp(g.p("claque_", 1.1), 900), 0.12), 0.003, -3)
            g.pose(hp(g.grains("etincelle_", 0.3, 9, (0.5, 1.2), 1.1, 0.06), 1500), 0.02, -17, frappe=False)
        elif m == "faille":
            g.pose(dec(hp(g.p("verre_", 0.6), 600), 0.3), 0.004, 0)
            g.pose(envers(g.p("dechire_", 1.3, 0.3, 0.3), 0.16), 0.03, -11, frappe=False)
            g.pose(D.sweep(g.modes([(311, 0), (466, -4), (932, -9)], 0.35, 0.3, 0.02), 1.3, 0.7), 0.004, -5)
        else:
            g.pose(dec(hp(g.p("eclair_sol", 1.0), 1200), 0.14), 0.003, 0)
            g.pose(dec(g.p("eclair_hit", 1.2), 0.25), 0.005, -3)
            g.pose(dec(hp(g.p("etincelle_", 0.9), 2000), 0.1), 0.05, -8)
        g.pose(dec(bp(g.p("fer_", 1.1), 200, 2200), 0.09), 0.004, -6)
        return salle(ecrase(g.mix(5)), -21, 0.5)


@son("posture_brisee", 4, 1.0)
def _(g):
    """La garde cède : un craquement, une seconde de métal qui s'ouvre. Rare, donc grand."""
    masse(g, 0.006, [("fracas", 0.85, 0), ("plaque_", 0.7, -1)], 1.6, 0, "verre_", 0.7)
    g.pose(dec(hp(g.p("epee_", 0.7), 1200), 0.6), 0.006, -2)
    g.pose(dec(g.p("gong_1", 0.8), 0.9), 0.006, -7)
    return salle(ecrase(g.mix(7)), -13, 1.3, 0.6)


@son("wall_slam", 5, 0.5)
def _(g):
    masse(g, 0.006, [("cogne_", 0.8, 0), ("impact_pierre", 0.8, -1)], 1.4, 0, "roc_", 0.4)
    return salle(ecrase(g.mix(7)), -17, 0.8)


@son("volant_impact", 4, -0.5)
def _(g):
    masse(g, 0.006, [("plaque_", 1.0, 0), ("fer_", 1.0, -1)], 1.2, 0, None, 0.12)
    g.pose(g.grains("fer_", 0.5, 10, (0.7, 1.5), 1.2, 0.1), 0.05, -20, frappe=False)
    return salle(mord(ecrase(g.mix(6)), 0.006, 8, 0.06), -19, 0.8)
