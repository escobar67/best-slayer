"""Recettes des quatre héros et des coups communs. Un coup fort = CLAC + CORPS + BÉLIER + MATIÈRE du héros + QUEUE (nef)."""
import json
import os

import numpy as np

from atelier import son
from banc import D, bande, bp, dec, ecrase, envers, fade, hp, lp, n, norme, salle, sat, mord

HEROS = ("fantassin", "severe", "demain", "breche")


def elan(h):
    """Durée réelle de la préparation de l'ultime (données du jeu) : la montée finit quand le coup part."""
    with open(os.path.join(D.ROOT, "assets", "data", "heroes", "demain_9.json" if h == "demain" else h + ".json"), encoding="utf-8") as f:
        return float(json.load(f)["ultimate"]["windup"])


# --- La matière de chacun ------------------------------------------------------------------------------------------------


def acier_fele(g, d, t60, r=1.0):
    """Fantassin : une lame fendue. Chaque partiel a son jumeau désaccordé, il bat ; du verre grave dessous."""
    x = g.modes([(r * f, k) for f, k in ((431, -5), (787, 0), (1290, -3), (2105, -6), (3180, -9), (4870, -13))], d, t60, flou=0.013)
    return norme(x + 0.35 * D.M((dec(g.p("verre_", 0.42 * r), t60 * 0.7), 0, 0), (x * 0, 0, 0))[:len(x)])


def braise(g, d, r=1.0):
    """Sévère : le feu qui prend, la braise qui craque."""
    x = g.matiere(["flamme_1", "flamme_3", "flamme_8", "flamme_11", "flamme_20"], d, r)
    x = dec(x, d * 1.1)
    return D.M((hp(x, 140), 0, 0), (hp(g.grains("etincelle_", d, int(14 * d) + 6, (0.5, 1.2), 1.3, 0.06), 1500), 0, -9))


def arc(g, d, r=1.0):
    """Demain-9 : l'arc électrique, haché comme un signal qui saute."""
    x = dec(hp(g.matiere(["eclair_turbo", "eclair_mort", "eclair_boucle", "surcharge"], d, r), 500), d * 1.1)
    t = np.arange(len(x))
    pas = n(float(g.r.uniform(0.011, 0.017)))
    grille = np.repeat(g.r.random(len(x) // pas + 1) > 0.3, pas)[:len(x)].astype(float)
    return norme(x * lp(0.25 + 0.75 * grille[t], 900))


def roche(g, d, r=1.0):
    """Brèche : la pierre qui casse, le gravier qui retombe."""
    return D.M((dec(g.p("roc_", 0.62 * r), d), 0, 0), (dec(g.p(["impact_pierre", "roc_casse", "cogne_2", "cogne_6"], 0.75 * r), d), 0, 1),
               (g.grains("roc_", d, int(16 * d) + 4, (0.7, 1.5), 1.2, 0.09), 0.02, -9))


def matiere(g, h, d, r=1.0):
    return {"fantassin": lambda: acier_fele(g, d, d * 0.8, r), "severe": lambda: braise(g, d, r), "demain": lambda: arc(g, d, r), "breche": lambda: roche(g, d, r)}[h]()


# clac : (famille, hauteur, passe-haut, dB) ; corps : (famille, hauteur, bas, haut, dB) ; bélier : (f0, f1, dB)
PALETTE = {
    "fantassin": dict(clac=[("epee_", 0.86, 1600, 0), ("marteau_", 0.9, 1200, -5)], corps=[("fer_", 0.82, 160, 1900, 0), ("cuve_", 0.95, 140, 1200, -2)], belier=(128, 46, 1), mat=-6),
    "severe": dict(clac=[("claque_", 1.05, 900, -1), ("verre_", 0.62, 1500, -8)], corps=[("deton_", 1.25, 120, 1800, 0), ("viande_", 0.8, 150, 1800, -5)], belier=(110, 44, 1), mat=-3),
    "demain": dict(clac=[("eclair_sol", 1.0, 1500, 0), ("epee_", 1.22, 2600, -7)], corps=[("fer_", 1.25, 260, 2600, 0), ("impact_metal", 1.2, 200, 3000, -3)], belier=(150, 56, -2), mat=-4),
    "breche": dict(clac=[("roc_", 1.0, 1300, -1), ("marteau_", 0.62, 900, -4)], corps=[("cogne_", 0.78, 90, 1300, 1), ("cuve_", 0.7, 90, 1000, 0)], belier=(96, 38, 3), mat=-2),
}


def choc(g, h, t=0.0, force=1, gain=0.0):
    """Pose un impact complet à t. force 0 : effleure, 1 : coup, 2 : final, 3 : ultime."""
    P = PALETTE[h]
    s = (0.86, 1.0, 1.0, 1.0)[force]
    long = (0.16, 0.26, 0.55, 0.95)[force]
    for fam, r, f, k in P["clac"]:
        g.pose(dec(hp(g.p(fam, r / s), f), long * 0.7), t, gain + k, jeu=0.0015)
    for fam, r, a, b, k in P["corps"]:
        g.pose(dec(sat(bp(g.p(fam, r * (1.0 if force < 2 else 0.86)), a, b), 8), long * 1.3), t + 0.003, gain + k + 1, jeu=0.003)
    g.pose(dec(sat(g.p("poing_", 1.0 if force < 2 else 0.8), 6), long * 1.2), t + 0.004, gain - 9)
    f0, f1, k = P["belier"]
    g.pose(g.belier(f0, f1, (0.022, 0.032, 0.05, 0.075)[force], (0.13, 0.22, 0.5, 0.95)[force]), t + 0.002, gain + k + (-5, -3, 1, 3)[force], frappe=False)
    g.pose(matiere(g, h, long * (1.2 if force < 2 else 1.4)), t + 0.004, gain + P["mat"] + 5, frappe=h != "severe")
    if force >= 2:
        g.pose(dec(g.p("crunch_", 0.9), 0.5 * force), t + 0.012, gain - 4 + force)
        g.pose(dec(lp(g.p(["boum_1", "boum_3", "deton_1", "deton_4"], 0.8), 3800), 0.6 + 0.35 * force), t + 0.02, gain - 7 + 2 * force)
        for a in (0.055, 0.12):   # le métal rebondit : l'oreille lit un objet lourd
            g.pose(dec(bp(g.p("fer_" if h != "breche" else "cogne_", 0.75), 180, 2600), 0.25), t + a * g.r.uniform(0.85, 1.2), gain - 11)


AIR = {   # matière de l'air fendu, trajectoire de la bande (Hz), largeur
    "fantassin": (["jet_1", "jet_3", "souffle_air"], (420, 3400, 700), 1.2),
    "severe": (["flamme_4", "flamme_13", "flamme_15", "flamme_18"], (220, 1500, 300), 1.6),
    "demain": (["jet_2", "jet_4", "eclair_turbo"], (900, 6200, 1300), 1.0),
    "breche": (["souffle_air", "flamme_18", "souffle_lourd"], (130, 900, 180), 1.6),
}


def passe(g, h, d, pic, gain=0.0, r=1.0, chute=0.075):
    """L'arme passe : air de tête, air grave en retard, matière du héros emportée par la lame."""
    fam, f, w = AIR[h]
    g.pose(g.souffle(fam, d, pic, tuple(v * r for v in f), w, chute=chute), 0, gain, frappe=False)
    g.pose(g.souffle(["souffle_air", "souffle_lourd"], d, pic + 0.012, (110 * r, 430 * r, 120), 1.4, chute=chute * 1.3), 0, gain - 3, frappe=False)
    g.pose(sat(g.p("fouet_", 0.8 * r), 6), pic, gain - 6)
    if h == "fantassin":     # la lame fêlée chante et son chant tombe
        x = D.sweep(acier_fele(g, d, d * 0.9, 1.25 * r), 1.1, 0.86)
        g.pose(x * _bosse(len(x), pic, 0.05, chute * 1.6), 0, gain - 9, frappe=False)
        g.pose(dec(hp(g.p("epee_", 0.8 * r), 2200), 0.2), pic, gain - 13)
    elif h == "severe":
        g.pose(hp(g.grains("etincelle_", min(d, 0.2), 9, (0.5, 1.1), 0.9, 0.06), 1800), pic * 0.7, gain - 19, frappe=False)
        g.pose(dec(hp(g.p("verre_", 0.55), 1500), 0.25), pic, gain - 15)
    elif h == "demain":
        x = arc(g, d, 1.0)
        g.pose(x * _bosse(len(x), pic, 0.03, chute), 0, gain - 7, frappe=False)
        g.pose(dec(hp(g.p("epee_", 1.35 * r), 3500), 0.12), pic, gain - 10)
    else:
        g.pose(dec(bp(g.p("cuve_", 0.6 * r), 90, 900), 0.4), pic, gain - 10)
        g.pose(hp(g.grains("roc_", min(d, 0.2), 7, (0.8, 1.5), 0.8, 0.08), 700), pic * 0.8, gain - 19, frappe=False)


def _bosse(m, pic, montee, chute):
    u = np.arange(m) / D.SR
    return np.where(u < pic, np.exp(-(pic - u) / montee), np.exp(-(u - pic) / chute))


# --- Coups, impacts, finals ----------------------------------------------------------------------------------------------

for _h in HEROS:
    @son(_h + "_swing", 6)
    def _(g, h=_h):
        passe(g, h, max(g.d, g.T + 0.34), g.T, r=[1.0, 0.88, 1.1, 0.95, 1.05, 0.82][g.i])
        return salle(g.mix(5), -24, 0.5)

    @son(_h + "_impact", 6)
    def _(g, h=_h):
        choc(g, h, 0.004, 1)
        return salle(ecrase(g.mix(6)), -19, 0.55)

    @son(_h + "_finisher", 4, {"demain": 2.6, "severe": 2.2, "breche": 1.5}.get(_h, 1.0))
    def _(g, h=_h):
        t = g.T
        if t > 0.045:
            passe(g, h, t + 0.1, t - 0.015, -7, chute=0.03)
        choc(g, h, t, 2)
        return salle(ecrase(g.mix(7)), -13, 1.4)

    @son(_h + "_thrust", 4, 0.5)
    def _(g, h=_h):
        t = g.T
        passe(g, h, t + 0.18, max(t - 0.01, 0.03), -3, r=1.15, chute=0.05)
        g.pose(envers(matiere(g, h, 0.3), max(t, 0.05)), 0, -11, frappe=False)
        choc(g, h, t, 1, -1)
        g.pose(dec(hp(g.p("epee_" if h != "breche" else "roc_", 0.7), 1200), 0.5), t, -6)
        return salle(ecrase(g.mix(6)), -15, 1.0)

    @son(_h + "_plunge", 4, 1.0)
    def _(g, h=_h):
        t = g.T
        if t > 0.045:
            passe(g, h, t + 0.05, t - 0.01, -8, r=0.8, chute=0.02)
        choc(g, h, t, 2, 0)
        g.pose(dec(g.p(["roc_lourd", "eboule", "roc_casse", "porte_pierre"], 0.8, 0, 1.0), 0.9), t + 0.03, -6, frappe=False)
        g.pose(g.grains("roc_", 0.9, 26, (0.6, 1.3), 1.3, 0.12), t + 0.04, -11, frappe=False)
        return salle(ecrase(g.mix(7)), -12, 1.6)

    @son(_h + "_ult_windup", 3, 0.5)
    def _(g, h=_h):
        """Tout est aspiré : l'air, la matière du héros et le grave montent ensemble, puis coupure nette avant le coup."""
        d = elan(h) + 0.02
        x = g.matiere(AIR[h][0], d)
        f = np.geomspace(180 * g.r.uniform(0.8, 1.3), 2600 * g.r.uniform(0.8, 1.25), len(x))
        g.pose(D.swell(norme(bande(x, f, 1.6)), 2.2), 0, 0, frappe=False)
        g.pose(envers(salle(matiere(g, h, 0.5), -6, d), d), 0, -4, frappe=False)
        t = np.arange(n(d)) / D.SR
        v = 1 + 0.08 * (g.i % 3 - 1)
        ph = 2 * np.pi * np.cumsum(np.geomspace(42 * v, 118 * v, len(t))) / D.SR
        g.pose(D.swell(lp(sat(np.sin(ph) + 0.4 * np.sin(2.01 * ph), 10), 1100), 1.6), 0, -3, frappe=False)
        g.pose(dec(hp(g.p("epee_" if h != "breche" else "roc_", 0.7), 900), 0.2), 0.004, -26 if h == "severe" else -18)
        return fade(g.mix(6), 0.002, 0.018)

    @son(_h + "_ult_release", 3, 0.3)
    def _(g, h=_h):
        t = max(g.T, 0.02)
        if t > 0.045:
            g.pose(envers(matiere(g, h, 0.4), t), 0, -10, frappe=False)
        choc(g, h, t, 3)
        choc(g, h, t + 0.085, 1, -7)
        g.pose(dec(g.p(["boum_grave", "canon_mer", "boum_rond"], 0.9), 1.6), t + 0.01, 0)
        g.pose(dec(g.p("dechire_", 0.8, 0.2), 1.1), t + 0.02, -9, frappe=False)
        g.pose(matiere(g, h, 1.5, 0.8), t + 0.06, -8, frappe=False)
        g.pose(g.grains("roc_" if h in ("breche", "fantassin") else "verre_", 1.6, 34, (0.5, 1.3), 1.4, 0.2), t + 0.08, -14, frappe=False)
        return salle(ecrase(g.mix(6), -16, 3, rel=0.16), -10, 2.4, 0.5)

for _h in ("fantassin", "demain", "breche"):     # Sévère glisse : severe_envol, severe_glisse
    @son(_h + "_dash", 4)
    def _(g, h=_h):
        d = max(g.d, 0.36)
        g.pose(dec(bp(g.p("poing_", 1.3), 70, 900), 0.12), 0.003, -5)      # l'appui du pied
        passe(g, h, d, g.T, 0, r=1.25 if h != "breche" else 0.8, chute=0.11)
        if h in ("demain", "fantassin"):
            g.pose(envers(hp(matiere(g, h, 0.2), 900), max(g.T, 0.03)), 0, -10, frappe=False)
        return salle(g.mix(5), -20, 0.7)

# --- Fantassin : la lame lancée et l'emprise ------------------------------------------------------------------------------


@son("fantassin_spin", 3)
def _(g):
    for k, t in enumerate((g.T, g.T + 0.1)):
        fam, f, w = AIR["fantassin"]
        g.pose(g.souffle(fam, 0.34, 0.1, tuple(v * (1 + 0.12 * k) for v in f), w, chute=0.06), max(t - 0.1, 0), -2 * k, frappe=False)
        g.pose(dec(acier_fele(g, 0.3, 0.3, 1.2 + 0.1 * k), 0.3), t, -10 - k)
        g.pose(sat(g.p("fouet_", 0.75), 6), t, -5 - k)
    return salle(g.mix(5), -19, 0.8)


for _nom, _v in (("fantassin_blade_throw", 0), ("blade_throw", 0)):
    @son(_nom, 4)
    def _(g):
        passe(g, "fantassin", max(g.d, 0.45), g.T, 0, 1.15, chute=0.13)
        g.pose(dec(hp(g.p("epee_", 0.9), 1500), 0.3), 0.004, -6)
        g.pose(bp(g.p("ressort_9", 1.3), 300, 5000), 0.01, -15)
        return salle(g.mix(5), -18, 0.7)

for _nom in ("fantassin_blade_catch", "blade_catch"):
    @son(_nom, 4)
    def _(g):
        t = g.T
        if t > 0.02:
            g.pose(g.souffle(["jet_1", "jet_3"], t + 0.03, t, (900, 4200, 2000), 1.1, chute=0.01), 0, -8, frappe=False)
        g.pose(dec(hp(g.p("epee_", 0.82), 1500), 0.3), t, 0)
        g.pose(dec(bp(g.p("fer_", 1.1), 200, 2400), 0.12), t + 0.002, -1)
        g.pose(dec(sat(g.p("viande_1", 1.0), 5), 0.08), t + 0.004, -7)        # le gant se referme
        g.pose(g.belier(140, 62, 0.02, 0.12), t, -6, frappe=False)
        g.pose(acier_fele(g, 0.45, 0.4), t, -11)
        return salle(ecrase(g.mix(5)), -20, 0.6)


@son("esquive_lue", 4)
def _(g):
    """Il a lu le coup : l'air se fige, une seule note de verre, claire, sans aucun poids. Rien n'a touché."""
    t = max(g.T, 0.006)
    if t > 0.02:
        g.pose(envers(hp(g.p("verre_", 0.8), 1500), t), 0, -9, frappe=False)
    g.pose(dec(hp(g.p("claque_", 1.5), 2500), 0.05), t, -3)
    g.pose(g.modes([(1174.7, 0), (2349.3, -5), (3524, -9), (5870, -13)], 0.6, 0.5, 0.004), t, -2)
    g.pose(g.souffle(["jet_1", "jet_3"], 0.3, 0.03, (5200, 6000, 1500), 0.9, chute=0.1), t, -7, frappe=False)
    return salle(g.mix(3), -16, 0.9)


@son("fantassin_emprise_rip", 4)
def _(g):
    t = g.T
    g.pose(D.swell(g.p("chaine_", 1.0, 0, max(t, 0.1)), 1.5), 0, -7, frappe=False)
    g.pose(envers(acier_fele(g, 0.4, 0.4, 0.8), max(t, 0.05)), 0, -5, frappe=False)
    g.pose(dec(g.p("dechire_", 1.3, 0.25, 0.4), 0.3), t, -2, frappe=False)
    choc(g, "fantassin", t, 0, -3)
    return salle(ecrase(g.mix(6)), -17, 0.8)


@son("fantassin_emprise_burst", 4, 0.5)
def _(g):
    choc(g, "fantassin", 0.006, 2)
    g.pose(dec(g.p("dechire_", 0.75, 0.25), 0.8), 0.02, -6, frappe=False)
    g.pose(g.grains("verre_", 0.9, 22, (0.35, 0.8), 1.3, 0.25), 0.03, -10, frappe=False)
    return salle(ecrase(g.mix(7)), -12, 1.6, 0.5)

# --- Brèche ---------------------------------------------------------------------------------------------------------------


@son("breche_garde", 3)
def _(g):
    t = g.T
    g.pose(D.swell(g.p("porte_pierre", 1.1, 0.2, max(t, 0.1)), 2.0), 0, -11, frappe=False)
    g.pose(dec(sat(bp(g.p("cuve_", 0.6), 80, 1500), 8), 0.6), t, 1)
    g.pose(dec(g.p("cogne_", 0.75), 0.3), t + 0.004, 0)
    g.pose(dec(hp(g.p("marteau_", 0.6), 900), 0.2), t, -6)
    g.pose(g.belier(90, 40, 0.04, 0.4), t, 0, frappe=False)
    return salle(ecrase(g.mix(6)), -15, 1.1, 0.6)


@son("breche_lance", 4)
def _(g):
    t = g.T
    passe(g, "breche", t + 0.2, t, -2, 1.3, chute=0.06)
    choc(g, "breche", t, 0, -2)
    return salle(ecrase(g.mix(6)), -17, 0.9)


@son("breche_coup", 5)
def _(g):
    choc(g, "breche", max(g.T * 0.4, 0.005), 0)
    return salle(ecrase(g.mix(6)), -20, 0.5)


@son("breche_charge", 3)
def _(g):
    d = max(g.d, 0.5)
    g.pose(D.swell(sat(g.matiere("porte_pierre", d, (0.9, 0.78, 1.04)[g.i]), 5), 2.6), 0, 0, frappe=False)
    g.pose(D.swell(lp(g.matiere(["souffle_lourd", "boum_grave"], d, 0.9), 700), 1.8), 0, -3, frappe=False)
    g.pose(D.swell(g.grains("roc_", d, 18, (0.7, 1.4), 0.7, 0.08), 1.2), 0, -9, frappe=False)
    return salle(g.mix(6), -20, 0.5)


@son("breche_parade", 4, 1.0)
def _(g):
    """La récompense du bon moment : une cloche de fonte, sèche et claire, qu'on veut réentendre."""
    t = 0.006
    choc(g, "breche", t, 1, -1)
    g.pose(dec(hp(g.p("epee_", 0.72), 1800), 0.5), t, 0)
    g.pose(dec(g.p("gong_1", 1.25), 0.9), t, -4)
    g.pose(g.modes([(523, 0), (1318, -4), (2637, -9), (4400, -15)], 0.9, 1.0, 0.006), t, -6)
    return salle(ecrase(g.mix(6)), -14, 1.2, 0.6)


@son("breche_shockwave", 4, 1.0)
def _(g):
    choc(g, "breche", 0.005, 1)
    g.pose(g.souffle(["souffle_air", "flamme_18"], 0.7, 0.05, (300, 1200, 120), 1.7, chute=0.16), 0, -5, frappe=False)
    g.pose(g.grains("roc_", 0.5, 16, (0.7, 1.4), 1.2, 0.1), 0.03, -11, frappe=False)
    return salle(ecrase(g.mix(6)), -15, 1.0)


@son("breche_skill_layer", 3)
def _(g):
    g.pose(dec(sat(bp(g.p("cuve_", 0.55), 60, 900), 7), 0.8), g.T, 0)
    g.pose(g.belier(80, 36, 0.05, 0.55), g.T, 1, frappe=False)
    g.pose(D.swell(g.p("porte_pierre", 0.8, 0.2, max(g.T, 0.1)), 1.5), 0, -6, frappe=False)
    return salle(g.mix(6), -16, 1.0, 0.6)

# --- Sévère ---------------------------------------------------------------------------------------------------------------


@son("severe_fireball", 4)
def _(g):
    """La boule s'arrache à la main puis gronde en s'éloignant."""
    t = 0.03
    g.pose(dec(g.p("deton_", 1.1), 0.35), t, -2)
    g.pose(dec(g.p(["flamme_1", "flamme_8", "flamme_11", "flamme_3"], 0.9), 0.9), t, 0)
    g.pose(g.belier(120, 48, 0.05, 0.4), t, 0, frappe=False)
    g.pose(g.souffle(AIR["severe"][0], 1.1, 0.12, (300, 1900, 240), 1.8, chute=0.3), 0, -2, frappe=False)
    g.pose(hp(g.grains("etincelle_", 0.9, 18, (0.5, 1.2), 1.1, 0.06), 1500), 0.05, -11, frappe=False)
    return salle(ecrase(g.mix(6)), -17, 1.0)


@son("severe_coup", 5)
def _(g):
    choc(g, "severe", 0.005, 0)
    return salle(ecrase(g.mix(6)), -20, 0.5)


for _nom, _long in (("severe_charge", 0.45), ("severe_braise", 0.95)):
    @son(_nom, 3)
    def _(g, long=_long):
        d = max(g.d, long)
        g.pose(g.souffle(AIR["severe"][0], d, g.T, (160, 1500, 320), 1.8, montee=1.8, chute=0.2), 0, 0, frappe=False)
        g.pose(dec(g.p("flamme_prise", 1.2), 0.4), max(g.T - 0.05, 0.01), -4)
        g.pose(dec(hp(g.p("verre_", 0.5), 1200), 0.4), g.T, -10)
        g.pose(hp(g.grains("etincelle_", d, 14, (0.5, 1.2), 0.9, 0.06), 1500), 0, -10, frappe=False)
        g.pose(g.belier(95, 48, 0.06, 0.3), g.T, -4, frappe=False)
        return salle(g.mix(6), -18, 0.8)


@son("severe_couronne", 3, 0.5)
def _(g):
    t = 0.03
    choc(g, "severe", t, 2, -2)
    g.pose(dec(g.matiere(["flamme_4", "flamme_18", "flamme_24"], 2.0), 1.9), t, -2, frappe=False)
    g.pose(dec(hp(g.p("flamme_21", 0.9), 500), 1.5), t, -5, frappe=False)
    g.pose(g.modes([(196, 0), (293.7, -3), (587, -9), (1175, -16)], 1.8, 1.8, 0.004), t, -10)
    g.pose(hp(g.grains("etincelle_", 1.8, 40, (0.4, 1.2), 1.0, 0.07), 1300), t, -10, frappe=False)
    return salle(ecrase(g.mix(6)), -14, 1.7)


@son("severe_onde", 3, 0.5)
def _(g):
    t = g.T
    g.pose(envers(braise(g, 0.3), t), 0, -9, frappe=False)
    choc(g, "severe", t, 2, 0)
    g.pose(g.souffle(["flamme_4", "flamme_18"], 1.2, t + 0.05, (200, 1500, 140), 2.0, chute=0.32), 0, -2, frappe=False)
    return salle(ecrase(g.mix(7)), -14, 1.4)


for _nom, _r in (("severe_envol", 1.0), ("severe_glisse", 1.2), ("severe_outils", 1.35), ("severe_pose", 0.8)):
    @son(_nom, 3)
    def _(g, r=_r):
        passe(g, "severe", max(g.d, 0.35), g.T, 0, r, chute=0.12)
        g.pose(dec(bp(g.p("viande_" if g.nom != "severe_outils" else "fer_", 1.0), 120, 2400), 0.12), g.T if g.nom == "severe_pose" else 0.004, -4)
        return salle(g.mix(5), -19, 0.7)

# --- Demain-9 -------------------------------------------------------------------------------------------------------------


@son("demain_coup", 5)
def _(g):
    choc(g, "demain", 0.005, 0)
    return salle(ecrase(g.mix(6)), -21, 0.45)


@son("demain_saut", 4)
def _(g):
    """Il disparaît (claquement d'air) et il est déjà ailleurs (le même claquement, à l'envers)."""
    g.pose(dec(hp(g.p("eclair_sol", 0.9), 900), 0.15), g.T, 0)
    g.pose(g.belier(180, 60, 0.025, 0.18), g.T, -8, frappe=False)
    g.pose(dec(bp(g.p("impact_metal", 1.3), 250, 4000), 0.15), g.T, -4)
    x = ecrase(g.mix(5))
    g.pose(x, 0, 0, frappe=False)          # le retour passe après la compression, sinon elle le remonte au niveau du départ
    g.pose(lp(envers(arc(g, 0.25), 0.2), 5000), g.T + 0.05, -20, frappe=False)
    g.pose(lp(dec(hp(g.p("verre_", 0.9), 1200), 0.2), 6000), g.T + 0.24, -20)
    return salle(g.mix(0), -20, 0.8)


@son("demain_retour", 3)
def _(g):
    t = g.T
    g.pose(envers(salle(D.M((arc(g, 0.4), 0, 0), (dec(hp(g.p("verre_", 0.7), 900), 0.6), 0, -3)), -5, t), t), 0, -1, frappe=False)
    choc(g, "demain", t, 1, 1)
    g.pose(dec(arc(g, 0.5), 0.5), t + 0.03, -9, frappe=False)
    return salle(ecrase(g.mix(6)), -16, 1.1)


@son("demain_echo", 4)
def _(g):
    t = g.T
    for k, a in enumerate((t - 0.24, t - 0.12)):      # le coup arrive avant lui-même, deux fois, plus faible
        if a > 0.01:
            g.pose(dec(hp(g.p("epee_", 1.1 + 0.12 * k), 2200), 0.09), a, -22 + 5 * k)
            g.pose(g.belier(150, 70, 0.02, 0.09), a, -20 + 5 * k, frappe=False)
    choc(g, "demain", t, 1)
    return salle(ecrase(g.mix(6)), -15, 0.9)


@son("demain_charge", 3)
def _(g):
    d = max(g.d, 0.5)
    x = g.matiere(["eclair_charge", "eclair_turbo", "aimant_on"], d)
    g.pose(D.swell(norme(bande(x, np.geomspace(700, 5200, len(x)), 1.8)), 1.8), 0, 0, frappe=False)
    g.pose(D.swell(arc(g, d), 1.5), 0, -5, frappe=False)
    t = np.arange(n(d)) / D.SR
    g.pose(D.swell(lp(sat(np.sin(2 * np.pi * np.cumsum(np.geomspace(70, 210, len(t))) / D.SR), 12), 1500), 1.4), 0, -5, frappe=False)
    return g.mix(5)

# --- Coups communs --------------------------------------------------------------------------------------------------------


@son("hit", 8)
def _(g):
    """La viande et le fer : la base de tous les coups, sans note, jamais deux fois la même."""
    g.pose(dec(sat(g.p("poing_", 1.05 * (1, 0.9, 1.1, 0.95, 1.05, 0.85, 1.16, 1)[g.i]), 6), 0.22), 0.004, 0)
    g.pose(dec(g.p(["viande_1", "viande_2", "claque_1", "claque_4"], 1.0), 0.16), 0.003, -2)
    g.pose(dec(bp(g.p("fer_", 0.95), 180, 2600), 0.16), 0.004, -3)
    g.pose(dec(hp(g.p("marteau_", 0.95), 2000), 0.1), 0.002, -1)
    g.pose(dec(hp(g.p("epee_", 0.9), 3000), 0.09), 0.002, -5)
    g.pose(g.belier(135, 52, 0.022, 0.16), 0.002, -1, frappe=False)
    return salle(ecrase(g.mix(6)), -22, 0.4)


@son("crit", 6, 0.5)
def _(g):
    """Le critique : la lame trouve la faille. Claquement haut, brève aspiration, éclat."""
    g.pose(dec(hp(g.p("epee_", 0.95), 1700), 0.3), 0.004, 0)
    g.pose(dec(g.p("ding_", 1.25), 0.35), 0.004, -5)
    g.pose(dec(bp(g.p("fer_", 1.2), 250, 3000), 0.12), 0.004, -2)
    g.pose(dec(hp(g.p("verre_", 0.75), 1500), 0.22), 0.012, -8)
    g.pose(g.belier(165, 58, 0.02, 0.17), 0.002, 0, frappe=False)
    return salle(ecrase(g.mix(6)), -19, 0.6, 0.5)


@son("finisher", 4, 1.0)
def _(g):
    t = g.T
    choc(g, "breche", t, 2)
    g.pose(dec(hp(g.p("epee_", 0.75), 1500), 0.6), t, -4)
    if t > 0.04:
        g.pose(g.souffle(["jet_1", "souffle_air"], t + 0.02, t, (200, 2400, 900), 1.6, chute=0.01), 0, -9, frappe=False)
    return salle(ecrase(g.mix(7)), -12, 1.5)


@son("dash", 5)
def _(g):
    d = max(g.d, 0.36)
    g.pose(dec(bp(g.p("poing_", 1.3), 70, 900), 0.12), 0.003, -6)
    g.pose(g.souffle(["souffle_air", "jet_1", "jet_3"], d, g.T, (260, 2400, 300), 1.5, chute=0.1), 0, 0, frappe=False)
    g.pose(g.souffle(["souffle_lourd", "souffle_air"], d, g.T + 0.02, (100, 420, 110), 1.4, chute=0.12), 0, -3, frappe=False)
    g.pose(sat(g.p("fouet_", 0.7), 6), g.T, -6)
    return salle(g.mix(5), -20, 0.6)


@son("ultimate", 3, 1.5)
def _(g):
    t = g.T
    g.pose(envers(g.p("dechire_", 0.9, 0.2), t), 0, -8, frappe=False)
    choc(g, "breche", t, 3)
    g.pose(dec(g.p(["boum_grave", "boum_rond", "ancre"], 0.9), 2.2), t, 1)
    g.pose(dec(g.p("dechire_", 0.7, 0.2), 1.6), t + 0.03, -7, frappe=False)
    g.pose(g.modes([(98, 0), (146.8, -2), (293.7, -8), (440, -12), (880, -20)], 2.4, 2.6, 0.006), t, -8)
    return salle(ecrase(g.mix(8), -18, 5, rel=0.18), -10, 2.8, 0.5)


for _nom, _f in (("hurt", 1), ("hurt_light", 0), ("hurt_heavy", 2)):
    @son(_nom, 5 if _f < 2 else 4, -0.5 if _f == 2 else 0)
    def _(g, f=_f):
        """L'armure encaisse : grave et mat, sans aigu brillant (réservé aux coups que l'on donne)."""
        k = (0.12, 0.2, 0.4)[f]
        g.pose(dec(sat(g.p("poing_", (1.25, 1.0, 0.78)[f]), 7), k * 1.4), 0.004, 0)
        g.pose(dec(bp(g.p("cuve_", (1.2, 0.95, 0.75)[f]), 120, 2200), k * 1.5), 0.005, -1)
        g.pose(dec(g.p("viande_", 0.9), k), 0.006, -4)
        g.pose(dec(lp(g.p("plaque_", 0.8), 4200), k), 0.002, -3)
        g.pose(g.belier((150, 125, 105)[f], (62, 50, 40)[f], 0.03, (0.12, 0.25, 0.5)[f]), 0.002, (-6, 0, 2)[f], frappe=False)
        # à soi : l'armure sonne creux et le souffle est coupé, rien de tel quand c'est l'ennemi qui prend
        g.pose(g.modes([(172, 0), (263, -3), (418, -7)], 0.3 + k, 0.25 + k / 2, 0.03), 0.006, -3)
        g.pose(g.souffle("souffle_air", 0.2 + k, 0.05, (900, 520, 260), 0.8, chute=0.05 + 0.2 * k), 0.03, -4, frappe=False)
        if f == 2:
            g.pose(dec(g.p("crunch_", 0.9), 0.5), 0.015, -4)
            g.pose(g.grains("fer_", 0.4, 7, (0.9, 1.6), 1.0, 0.08), 0.05, -12, frappe=False)
        return salle(ecrase(g.mix(5), -16, 3), (-22, -19, -14)[f], (0.4, 0.6, 1.1)[f], 0.5)


@son("reflect", 4, 0.5)
def _(g):
    t = min(g.T, 0.03)
    g.pose(dec(hp(g.p("epee_", 1.0), 1500), 0.4), t, 0)
    g.pose(dec(bp(g.p("impact_metal", 1.0), 180, 5000), 0.2), t, -1)
    g.pose(D.sweep(g.modes([(740, 0), (1480, -5), (2960, -10)], 0.4, 0.45, 0.01), 0.8, 1.5), t + 0.01, -6)
    g.pose(g.belier(150, 60, 0.025, 0.2), t, -1, frappe=False)
    return salle(ecrase(g.mix(6)), -16, 0.8, 0.5)


for _nom in ("shield_block", "bulwark_pulse"):
    @son(_nom, 4)
    def _(g):
        t = g.T
        if t > 0.03:
            g.pose(envers(g.p("cuve_", 0.7), t), 0, -12, frappe=False)
        g.pose(dec(sat(bp(g.p("cuve_", 0.72), 90, 1500), 8), 0.55), t, 0)
        g.pose(dec(g.p("plaque_", 0.8), 0.3), t, -3)
        g.pose(dec(hp(g.p("marteau_", 0.7), 1200), 0.2), t, -4)
        g.pose(g.belier(112, 45, 0.04, 0.35), t, 1, frappe=False)
        g.pose(dec(g.p("bouclier", 0.9), 0.6), t, -10)
        return salle(ecrase(g.mix(6)), -15, 1.0, 0.7)
