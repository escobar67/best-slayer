"""Matières du décor de la Fonderie (données seules) : lues par build_fonderie.py (matières d'Unreal) et preview.py (aperçu).

Une entrée = un emplacement de matière du kit = une instance MI_FonderieKit_<nom>.
  tex      jeu de textures de assets/textures/pbr        tile     répétitions par mètre
  albedo   albédo linéaire moyen visé (la photo est ramenée à cette moyenne : aucune surprise de valeur)
  sat      part de la couleur de la photo gardée           rough    rugosité à photo noire, à photo blanche
  metal    part de métal                                  normal   force du relief
  wear     couleur mise à nu sur les arêtes, et force     dirt     couleur des salissures et mousses, et force
  streak   coulures verticales (0..1)
"""
# Albédo linéaire moyen et rugosité moyenne des photos (mesurés ; preview.py --mesure les recalcule)
TEXTURES = {
    "pierre_grain": ((0.1594, 0.1185, 0.0834), 0.84), "mur_grand_appareil": ((0.1016, 0.0944, 0.0759), 0.82),
    "metal_plaques_rouille": ((0.1059, 0.0897, 0.0853), 0.56), "porte_fer_forge": ((0.1169, 0.1211, 0.1221), 0.37),
    "cuivre_patine": ((0.1517, 0.0837, 0.0555), 0.45), "porte_fer_rouille": ((0.4131, 0.2882, 0.1353), 0.42),
    "ardoise_toit": ((0.2896, 0.2469, 0.1880), 0.84), "debris_briques": ((0.2813, 0.1193, 0.0670), 0.80),
    "sol_dalles_cour": ((0.1983, 0.1963, 0.1711), 0.67),
}


def _m(tex, tile, albedo, sat, rough, metal=0.0, normal=1.0, wear=((0.3, 0.3, 0.29), 0.5), dirt=((0.05, 0.06, 0.03), 0.8), streak=0.0):
    return dict(tex=tex, tile=tile, albedo=albedo, sat=sat, rough=rough, metal=metal, normal=normal, wear=wear, dirt=dirt, streak=streak)


MOSS = (0.045, 0.062, 0.022)
STEEL = (0.30, 0.30, 0.31)
SURFACES = {
    "Pierre":       _m("pierre_grain", 0.55, (0.150, 0.158, 0.163), 0.25, (0.72, 0.98), wear=((0.27, 0.275, 0.27), 0.55), dirt=(MOSS, 0.9), streak=0.75),
    "PierreTaille": _m("pierre_grain", 0.80, (0.185, 0.190, 0.190), 0.25, (0.68, 0.95), wear=((0.32, 0.32, 0.31), 0.7), dirt=(MOSS, 0.9), streak=0.45),
    "PierreSombre": _m("pierre_grain", 0.45, (0.062, 0.066, 0.072), 0.2, (0.75, 0.98), wear=((0.11, 0.115, 0.12), 0.4), dirt=(MOSS, 0.6), streak=0.6),
    "Rouille":      _m("metal_plaques_rouille", 0.70, (0.098, 0.056, 0.040), 0.5, (0.55, 0.95), 0.25, 1.0, ((0.24, 0.19, 0.165), 0.55), ((0.030, 0.018, 0.013), 0.7), 0.55),
    "Acier":        _m("porte_fer_forge", 0.60, (0.105, 0.112, 0.122), 0.5, (0.38, 0.72), 0.75, 1.0, (STEEL, 0.75), ((0.055, 0.030, 0.020), 0.7), 0.35),
    "Fonte":        _m("porte_fer_forge", 0.80, (0.052, 0.055, 0.060), 0.3, (0.50, 0.85), 0.45, 0.8, ((0.17, 0.17, 0.175), 0.6), ((0.060, 0.032, 0.020), 0.7), 0.3),
    "Cuivre":       _m("cuivre_patine", 0.70, (0.190, 0.098, 0.062), 0.8, (0.35, 0.70), 0.8, 1.0, ((0.46, 0.27, 0.19), 0.7), ((0.060, 0.100, 0.085), 0.8), 0.4),
    "Verdi":        _m("cuivre_patine", 0.70, (0.085, 0.120, 0.105), 0.2, (0.60, 0.90), 0.3, 1.0, ((0.34, 0.20, 0.14), 0.6), ((0.045, 0.050, 0.035), 0.6), 0.5),
    "Charbon":      _m("debris_briques", 1.20, (0.014, 0.014, 0.015), 0.0, (0.60, 0.95), 0.0, 1.0, ((0.03, 0.03, 0.03), 0.3), ((0.01, 0.01, 0.01), 0.3)),
    "Brique":       _m("debris_briques", 0.40, (0.085, 0.048, 0.038), 0.6, (0.80, 0.98), 0.0, 0.8, ((0.13, 0.09, 0.075), 0.4), ((0.02, 0.02, 0.02), 0.7), 0.6),
    "Ardoise":      _m("ardoise_toit", 0.35, (0.058, 0.064, 0.074), 0.2, (0.55, 0.90), 0.0, 1.0, ((0.11, 0.115, 0.125), 0.4), (MOSS, 0.4), 0.3),
    "Cadran":       _m("pierre_grain", 2.0, (0.42, 0.39, 0.31), 0.3, (0.30, 0.50), 0.0, 0.1, ((0.42, 0.39, 0.31), 0.0), ((0.1, 0.07, 0.04), 0.6)),
    "Vide":         _m("pierre_grain", 1.0, (0.004, 0.004, 0.005), 0.0, (0.95, 1.0), 0.0, 0.0, ((0, 0, 0), 0.0), ((0, 0, 0), 0.0)),
}

# Sol (choix de Juan David du 2026-12-21, image de référence) : grandes dalles sombres, usées, fissurées, un peu humides, brillant
# satiné ; flaques rares, vers les bords. Les reflets restent plus faibles que les télégraphes : rugosité ≥ rough_wet au centre.
FLOOR = {
    "tex": "pierre_grain", "tile": 0.33, "albedo": (0.029, 0.032, 0.037), "sat": 0.15, "tone": 0.30, "normal": 0.75,
    "rough": (0.44, 0.74), "rough_wet": 0.24, "wet_dark": 0.66, "wet_amount": 0.85,
    "puddle_rough": 0.07, "puddle_from": 14.0, "puddle_to": 20.0,
    "crack_scale": 0.42, "crack_share": 0.38, "crack_dark": 0.25,
    "wear": (0.055, 0.059, 0.064), "joint": (0.008, 0.009, 0.010), "moss": (0.020, 0.029, 0.011), "soot": (0.007, 0.007, 0.008),
}

# Émissifs (nits à l'exposition du jeu ; image = nits × 2^exposure_ev100, 1 = blanc avant la courbe du film)
EMISSIVES = {"Tube": ("#E8A25A", 9.0), "Fenetre": ("#D98A45", 1.1)}

# Effets animés (nits et opacités) et ciel couvert (compléments à arena_fonderie.json > sky)
EFFECTS = {"flame_nits": 11.0, "spark_nits": 26.0, "steam_albedo": (0.55, 0.57, 0.60), "steam_alpha": 0.85}
SKY = {"flatten": 0.10, "scale": 1.0, "warp": 0.55, "relief": 5.0, "lit": 0.85}
