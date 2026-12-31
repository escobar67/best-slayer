"""Les quatre boss. Chacun est un instrument : forge (Contremaître), broyeur (Recycleur), gorge (Mère-Crachat), cloche noire (Astrarique).

Les attaques gardent l'ancienne prise comme noyau (le rythme connu du joueur et le calage sur l'animation), dans une masse nouvelle.
"""
import json
import os

import numpy as np

from atelier import son
from banc import D, bp, dec, ecrase, envers, fade, hp, lp, n, norme, salle, sat, mord
from recettes_ennemis import masse, souffle

INSTRUMENT = {
    "contremaitre": dict(mats=[("cuve_", 0.55, 0), ("plaque_", 0.6, -2)], deb="fer_", note=[(73.4, 0), (110, -3), (311, -9), (622, -15)]),
    "grand_recycleur": dict(mats=[("plaque_", 0.5, 0), ("fracas", 0.65, -1)], deb="plaque_", note=[(61.7, 0), (92.5, -2), (131, -6), (415, -14)]),
    "mere_crachat": dict(mats=[("viande_", 0.55, 0), ("cogne_", 0.6, -1)], deb="viande_", note=[(65.4, 0), (69.3, -2), (155, -10)]),
    "astrarique": dict(mats=[("gong_", 0.6, 0), ("impact_pierre", 0.6, -2)], deb="verre_", note=[(98, 0), (155.6, -3), (233, -6), (466, -10), (932, -16)]),
}

def _chute(b):
    """Instant où le corps touche le sol dans l'animation (bosses.json) : l'effondrement sonore tombe avec lui."""
    with open(os.path.join(D.ROOT, "assets", "data", "bosses.json"), encoding="utf-8") as f:
        trouve = []

        def fouille(v, sous=False):
            if isinstance(v, dict):
                if sous and "death_impacts" in v:
                    trouve.extend(v["death_impacts"])
                for k, w in v.items():
                    fouille(w, sous or k == b)
            elif isinstance(v, list):
                for w in v:
                    fouille(w, sous)

        fouille(json.load(f))
    fort = max(trouve, key=lambda i: i["power"])
    return float(fort["at_s"] if "at_s" in fort else 2.4 * fort["t"])


# Chaque agonie a son rythme (part du temps avant la chute, taille des ruptures), puis l'instant de la chute
AGONIE = {b: (*((max(p * _chute(b), 0.02), s) for p, s in r), _chute(b)) for b, r in {
    "contremaitre": ((0, 1.6), (0.27, 1.9), (0.54, 2.3)),                                               # le marteau-pilon, régulier
    "grand_recycleur": ((0, 1.4), (0.18, 1.5), (0.32, 1.6), (0.43, 1.7), (0.51, 1.8), (0.58, 2.0)),     # la machine s'emballe
    "mere_crachat": ((0, 2.2), (0.48, 1.5)),                                                            # un spasme, un râle, elle crève
    "astrarique": ((0, 1.2), (0.42, 2.4)),                                                              # deux coups de cloche, puis le vide
}.items()}


def signe(g, b, t, gain=0.0, long=1.0):
    """La signature du boss, posée sur t : ce qui dit « c'est lui » même les yeux fermés."""
    if b == "contremaitre":
        g.pose(dec(hp(g.p("marteau_", 0.55), 500), 0.9 * long), t, gain)
        g.pose(dec(g.p(["clang", "poele_4", "poele_6"], 0.6), 1.1 * long), t, gain - 4)
        g.pose(dec(g.p("chaine_", 0.85, 0, 1.0), 0.8 * long), t + 0.05, gain - 7, frappe=False)
        g.pose(dec(hp(g.p("jet_", 0.7), 900), 0.7 * long), t + 0.06, gain - 10, frappe=False)
    elif b == "grand_recycleur":
        g.pose(dec(g.p(["fracas", "crunch_3", "boum_meca"], 0.7), 0.9 * long), t, gain)
        g.pose(dec(sat(g.b(["scie", "machine_coupe", "machine_"], 0.7), 8)[:n(0.9)], 0.8 * long), t + 0.02, gain - 7, frappe=False)
        g.pose(g.grains("plaque_", 0.8 * long, 16, (0.5, 1.2), 1.1, 0.16), t + 0.03, gain - 6, frappe=False)
    elif b == "mere_crachat":
        g.pose(dec(g.b("glu_", 0.7), 0.7 * long), t, gain)
        g.pose(dec(g.b("rugit_", 0.7)[:n(1.2)], 1.1 * long), t + 0.03, gain - 4, frappe=False)
        g.pose(dec(g.p("bete_", 0.8), 0.7 * long), t + 0.02, gain - 5, frappe=False)
        g.pose(dec(hp(g.b(["slime_slime_", "bulle_"], 0.9), 300), 0.5 * long), t + 0.1, gain - 8)
    else:
        g.pose(dec(g.p(["gong_1", "bong", "gong_2"], 0.62), 1.6 * long), t, gain)
        g.pose(dec(hp(g.p("ding_", 0.55), 700), 1.3 * long), t, gain - 5)
        g.pose(dec(hp(g.p("verre_", 0.4), 700), 0.9 * long), t + 0.01, gain - 6)
        g.pose(dec(envers(g.p("dechire_", 0.9, 0.3, 0.6), 0.5), 0.6), t + 0.03, gain - 10, frappe=False)


for _b, _p in INSTRUMENT.items():
    @son("boss_impact_" + _b, 5, 0.5)
    def _(g, b=_b, p=_p):
        masse(g, 0.008, p["mats"], 2.2, -6, p["deb"], 0.6)
        signe(g, b, 0.01, 2, 0.9)
        g.pose(dec(g.modes(p["note"], 1.2, 1.3, 0.007), 1.2), 0.01, -6)
        return salle(ecrase(g.mix(8), -18, 5, rel=0.14), -11, 1.9, 0.5)

    @son("imp_" + _b, 6)
    def _(g, b=_b, p=_p):
        """Le héros touche le boss : sa carcasse répond, on frappe plus grand que soi."""
        for fam, r, k in p["mats"]:
            g.pose(dec(sat(bp(g.p(fam, r * 1.5), 110, 3500), 6), 0.4), 0.005, k)
        signe(g, b, 0.005, 0, 0.3)
        g.pose(g.modes([(f * 2, k) for f, k in p["note"]], 0.5, 0.5, 0.007), 0.005, -5)
        g.pose(dec(sat(g.p("poing_", 0.8), 6), 0.25), 0.005, -8)
        g.pose(g.belier(100, 44, 0.03, 0.25), 0.004, -8, frappe=False)
        return salle(ecrase(g.mix(6)), -16, 0.9, 0.5)

    @son("bos_{}_hit".format(_b), 6)
    def _(g, b=_b, p=_p):
        g.pose(dec(hp(g.p({"contremaitre": "marteau_", "grand_recycleur": "plaque_", "mere_crachat": "viande_", "astrarique": "ding_"}[b], 0.75), 350), 0.35), 0.005, 0)
        g.pose(dec(sat(bp(g.p(p["mats"][0][0], 0.8), 120, 2400), 6), 0.35), 0.005, 0)
        g.pose(dec(sat(g.p("poing_", 0.9), 5), 0.2), 0.005, -7)
        signe(g, b, 0.006, -3, 0.5)
        return salle(ecrase(g.mix(5)), -19, 0.7, 0.5)

    @son("bos_{}_phase".format(_b), 1, 0.5)
    def _(g, b=_b, p=_p):
        """Changement de phase : aspiration, rupture, la signature du boss tient la salle."""
        v = g.ancien()
        d = max(len(v) / D.SR, 2.8)
        t = 0.34
        g.pose(envers(salle(D.M((g.p("dechire_", 0.8, 0.2, 0.6), 0, 0), (hp(g.p("jet_1", 0.8), 600), 0, -6)), -6, 0.5), t), 0, -7, frappe=False)
        masse(g, t, p["mats"], 3.0, -3, p["deb"], 1.2)
        signe(g, b, t + 0.02, 2, 1.8)
        g.pose(dec(g.p(["boum_grave", "ancre", "boum_rond"], 0.85), 2.0), t, -5)
        g.pose(dec(g.modes(p["note"], d - t, 2.6, 0.007), 2.4), t + 0.03, -3)
        g.pose(v, 0.0, -1, frappe=False)
        g.pose(dec(g.b({"mere_crachat": "rugit_", "contremaitre": "vapeur_", "grand_recycleur": ["machine_"], "astrarique": ["souffle_fantome"]}[b], 0.65)[:n(2.2)], 2.2), t + 0.35, -3, frappe=False)
        return salle(ecrase(g.mix(8), -18, 5, rel=0.2), -9, 3.0, 0.55)

    @son("bos_{}_death".format(_b), 1, -1.0)
    def _(g, b=_b, p=_p):
        """Mort : trois ruptures de plus en plus graves, un silence d'une demi-respiration, puis l'effondrement."""
        v = g.ancien()
        d = max(len(v) / D.SR, 4.2)
        g.pose(v * D.dec(np.ones(len(v)), 2.6), 0, -1, frappe=False)
        for k, (t, s) in enumerate(AGONIE[b][:-1]):
            masse(g, t, [(f, r * (1 - 0.08 * k), q) for f, r, q in p["mats"]], s, -7 + k, p["deb"], 0.5)
            signe(g, b, t, 0, 0.9)
        chute = AGONIE[b][-1]
        souffle(g, chute, 2.4, 2 if b == "contremaitre" else -4)      # lui seul explose vraiment : son fourneau cède
        masse(g, chute + 0.02, p["mats"], 3.0, 1, p["deb"], 1.4)
        signe(g, b, chute + 0.02, 3, 2.2)
        g.pose(dec(g.p("eboule", 0.75, 1.2), 1.9), chute + 0.1, -4, frappe=False)
        g.pose(dec(g.modes(p["note"], 3.0, 3.4, 0.008), 3.0), chute, -7)
        g.pose(g.grains(p["deb"], 2.2, 40, (0.5, 1.2), 1.2, 0.2), chute + 0.15, -8, frappe=False)
        x = ecrase(g.mix(6), -16, 3, rel=0.22)
        u = np.arange(len(x)) / D.SR       # la demi-respiration : tout se tait, puis tout tombe
        x *= np.interp(u, [0, chute - 0.6, chute - 0.3, chute - 0.015, chute - 0.003], [0.8, 0.8, 0.05, 0.03, 1.0])
        return salle(x, -11, 3.0, 0.5)

    @son("bos_{}_stunned".format(_b), 2, 0.5)
    def _(g, b=_b, p=_p):
        """Il plie : fenêtre de dégâts. Le choc tombe au même instant qu'avant, puis tout se relâche."""
        g.pose(g.ancien(), 0, -4, frappe=False)
        t = 0.02
        masse(g, t, p["mats"], 1.7, 0, p["deb"], 0.6)
        g.pose(D.sweep(g.modes([(f * 2, k) for f, k in p["note"]], 1.1, 1.2, 0.011), 1.15, 0.6), t + 0.05, -7)
        g.pose(dec(hp(g.p("jet_", 0.6), 500), 0.9), t + 0.12, -9, frappe=False)
        return salle(mord(ecrase(g.mix(6)), 0.02, 5), -13, 1.4, 0.5)

for _b in ("contremaitre", "mere_crachat", "grand_recycleur", "astrarique"):
    @son("bos_{}_intro".format(_b), 1, 0.5)
    def _(g, b=_b):
        p = INSTRUMENT[b]
        x = g.ancien()
        if b == "mere_crachat":      # la prise d'origine a un saut d'onde à 1,5 s
            k = n(1.47)
            x = fade(x[:k], 0, 0.12)
        g.pose(x, 0, -1, frappe=False)
        t = g.T
        masse(g, t, p["mats"], 2.6, -2, p["deb"], 1.0)
        signe(g, b, t, -4, 1.4)
        g.pose(dec(g.modes(p["note"], 2.2, 2.4, 0.007), 2.2), t, -8)
        return salle(ecrase(g.mix(7), rel=0.18), -10, 2.6, 0.5)

for _b in ("contremaitre", "mere_crachat", "grand_recycleur"):
    @son("bos_{}_step".format(_b), 5)
    def _(g, b=_b):
        p = INSTRUMENT[b]
        k = {"contremaitre": 2.2, "mere_crachat": 1.6, "grand_recycleur": 2.6}[b]
        masse(g, 0.012, [(f, r * 0.95, q) for f, r, q in p["mats"]], k, 0, None, 0.4)
        g.pose(dec(bp(g.p("fer_" if b != "mere_crachat" else "viande_", 0.7), 150, 2400), 0.3), 0.1, -9)
        g.pose(g.grains("roc_", 0.35, 8, (0.6, 1.2), 1.2, 0.1), 0.04, -12, frappe=False)
        return salle(ecrase(g.mix(6)), -15, 1.0 if b != "mere_crachat" else 0.7, 0.5)

ATTAQUES = {
    "contremaitre": "pilon chain furnace ram leap hook purge exhaust", "mere_crachat": "mortar gulp brood pustules glands pounce",
    "astrarique": "alignment pendulum orbits dial perigee dark_side", "grand_recycleur": "claws press cubes saws magnet meltdown scrap rebuild",
}
SERREES = {"chain", "furnace", "meltdown", "gulp", "alignment", "leap", "ram", "magnet", "press", "brood", "pendulum"}      # le bruit de fond de ces prises couvrait leur propre choc
LOURDES = {"brood", "purge", "exhaust", "magnet", "pilon", "ram", "leap", "press", "meltdown", "pounce", "alignment", "dark_side", "furnace", "cubes", "dial"}
for _b, _l in ATTAQUES.items():
    for _a in _l.split():
        @son("bos_{}_attack_{}".format(_b, _a), 3, 0.5)
        def _(g, b=_b, a=_a):
            p = INSTRUMENT[b]
            vieux = g.ancien(cale=True)
            k = np.arange(len(vieux)) / D.SR - g.T      # hors du choc, l'ancienne prise s'efface devant la masse neuve
            g.pose(vieux * np.where(np.abs(k - 0.03) > 0.08, D.db(-18 if a in SERREES else -4), 1.0), 0, 0 if a in LOURDES else -2, frappe=False)
            t = max(g.T, 0.008)
            gros = a in LOURDES
            if t > 0.12:
                g.pose(g.souffle(["souffle_air", "souffle_lourd"], t + 0.03, t, (120, 1300, 400), 1.7, chute=0.02), 0, -9, frappe=False)
            masse(g, t, p["mats"], 2.4 if gros else 1.6, 0 if gros else -1, p["deb"] if gros else None, 0.7)
            signe(g, b, t, -3, 0.7)
            if a in ("furnace", "meltdown", "purge", "exhaust"):
                g.pose(dec(g.p(["flamme_1", "flamme_3", "deton_4"], 0.75), 0.7), t, -7)
            return salle(ecrase(g.mix(7)), -13, 1.6 if gros else 1.1, 0.5)

for _a in ("perigee", "dark_side"):
    @son("bos_astrarique_strike_" + _a, 4, 0.5)
    def _(g):
        g.pose(g.ancien(), 0, 0, frappe=False)
        masse(g, 0.012, INSTRUMENT["astrarique"]["mats"], 1.8, -2, "verre_", 0.5)
        signe(g, "astrarique", 0.012, -6, 0.7)
        return salle(ecrase(g.mix(6)), -14, 1.3, 0.5)


@son("boss_slam", 4, 0.5)
def _(g):
    masse(g, 0.012, [("cogne_", 0.6, 0), ("cuve_", 0.55, -1)], 2.8, 0, "roc_", 0.8)
    g.pose(dec(g.p("eboule", 0.85, 1.5, 1.0), 1.0), 0.05, -7, frappe=False)
    return salle(ecrase(g.mix(8), -18, 5, rel=0.14), -11, 1.8)


@son("boss_projectile_impact", 5)
def _(g):
    souffle(g, 0.008, 0.6)
    g.pose(dec(g.b("glu_", 1.0), 0.3), 0.01, -7)
    return salle(ecrase(g.mix(7)), -18, 0.7)


@son("boss_fonte_vague", 3)
def _(g):
    t = g.T
    g.pose(g.ancien(), 0, -3, frappe=False)
    souffle(g, t, 1.6, -2)
    g.pose(g.souffle(["flamme_4", "flamme_18"], 1.5, t + 0.08, (160, 1300, 130), 2.0, chute=0.4), 0, -1, frappe=False)
    g.pose(dec(g.b("glu_", 0.5), 0.9), t + 0.1, -8)
    return salle(ecrase(g.mix(7)), -13, 1.6)


@son("boss_grappin_plante", 3)
def _(g):
    t = g.T
    masse(g, t, [("impact_pierre", 0.9, 0), ("fer_", 0.8, 0)], 1.5, 0, "roc_", 0.5)
    g.pose(dec(g.p("chaine_", 0.95, 0, 0.8), 0.6), t + 0.03, -4, frappe=False)
    return salle(ecrase(g.mix(6)), -16, 1.0)


@son("boss_charge_depart", 3)
def _(g):
    g.pose(g.ancien(), 0, -2, frappe=False)
    t = min(g.T, 0.12)
    masse(g, t, [("cuve_", 0.6, 0), ("cogne_", 0.7, 0)], 2.0, 0, "roc_", 0.5)
    g.pose(dec(hp(g.p("jet_", 0.75), 700), 0.9), t, -5, frappe=False)
    return salle(ecrase(g.mix(7)), -14, 1.3)


@son("boss_corpse_fall", 2, 0.5)
def _(g):
    t = 0.05
    masse(g, t, [("cuve_", 0.5, 0), ("plaque_", 0.5, 0)], 3.0, 1, "fer_", 1.2)
    g.pose(dec(g.p("eboule", 0.7, 1.2), 2.0), t + 0.1, -5, frappe=False)
    return salle(ecrase(g.mix(8), -18, 5, rel=0.2), -9, 3.0, 0.6)
