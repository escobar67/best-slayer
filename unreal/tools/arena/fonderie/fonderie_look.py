"""Matières du décor de la Fonderie (données seules) : lues par build_fonderie.py (matières d'Unreal) et preview.py (aperçu).

Une entrée = un emplacement de matière du kit = une instance MI_FonderieKit_<nom>.
  tex      jeu de textures de assets/textures/pbr        tile     répétitions par mètre
  albedo   albédo linéaire moyen visé (la photo est ramenée à cette moyenne : aucune surprise de valeur)
  sat      part de la couleur de la photo gardée           rough    rugosité à photo noire, à photo blanche
  metal    part de métal                                  normal   force du relief
  wear     couleur mise à nu sur les arêtes, et force     dirt     couleur des salissures et mousses, et force
  streak   coulures verticales (0..1)                      course   hauteur (m) des assises de pierre dessinées, 0 = aucune
"""
# Albédo linéaire moyen et rugosité moyenne des photos (mesurés ; preview.py --mesure les recalcule)
TEXTURES = {
    "pierre_grain": ((0.1594, 0.1185, 0.0834), 0.84), "mur_grand_appareil": ((0.1016, 0.0944, 0.0759), 0.82),
    "metal_plaques_rouille": ((0.1059, 0.0897, 0.0853), 0.56), "porte_fer_forge": ((0.1169, 0.1211, 0.1221), 0.37),
    "cuivre_patine": ((0.1517, 0.0837, 0.0555), 0.45), "porte_fer_rouille": ((0.4131, 0.2882, 0.1353), 0.42),
    "ardoise_toit": ((0.2896, 0.2469, 0.1880), 0.84), "debris_briques": ((0.2813, 0.1193, 0.0670), 0.80),
    "sol_dalles_cour": ((0.1983, 0.1963, 0.1711), 0.67),
}


def _m(tex, tile, albedo, sat, rough, metal=0.0, normal=1.0, wear=((0.3, 0.3, 0.29), 0.5), dirt=((0.05, 0.06, 0.03), 0.8), streak=0.0, course=0.0):
    return dict(tex=tex, tile=tile, albedo=albedo, sat=sat, rough=rough, metal=metal, normal=normal, wear=wear, dirt=dirt, streak=streak, course=course)


MOSS = (0.045, 0.062, 0.022)
STEEL = (0.30, 0.30, 0.31)
SURFACES = {
    "Pierre":       _m("pierre_grain", 0.55, (0.114, 0.120, 0.125), 0.25, (0.72, 0.98), normal=1.25, wear=((0.21, 0.215, 0.215), 0.55), dirt=(MOSS, 1.0), streak=1.15),
    "PierreTaille": _m("pierre_grain", 0.80, (0.132, 0.137, 0.140), 0.25, (0.68, 0.95), normal=1.25, wear=((0.25, 0.25, 0.245), 0.7), dirt=(MOSS, 1.0), streak=0.95),
    "PierreSombre": _m("pierre_grain", 0.45, (0.062, 0.066, 0.072), 0.2, (0.75, 0.98), wear=((0.11, 0.115, 0.12), 0.4), dirt=(MOSS, 0.6), streak=0.6),
    # grands pans : assises dessinées par la matière (tours d'angle), puis forteresse au loin, plus sombre et plus sale
    "PierreBreche": _m("pierre_grain", 0.45, (0.036, 0.039, 0.044), 0.2, (0.80, 0.98), wear=((0.062, 0.066, 0.072), 0.4), dirt=((0.018, 0.020, 0.018), 0.6), streak=0.6),   # gravats de la brèche : plus sombres que les ennemis
    "PierreAppareil": _m("pierre_grain", 0.55, (0.116, 0.121, 0.126), 0.25, (0.72, 0.98), normal=1.3, wear=((0.21, 0.215, 0.215), 0.55), dirt=(MOSS, 0.9), streak=0.85, course=0.62),
    "PierreLointaine": _m("pierre_grain", 0.22, (0.066, 0.072, 0.081), 0.2, (0.80, 0.98), normal=1.3, wear=((0.105, 0.112, 0.12), 0.5), dirt=((0.022, 0.027, 0.020), 0.9), streak=1.15, course=1.15),
    "TailleLointaine": _m("pierre_grain", 0.30, (0.088, 0.094, 0.102), 0.2, (0.80, 0.98), normal=1.2, wear=((0.14, 0.147, 0.155), 0.6), dirt=((0.022, 0.027, 0.020), 0.9), streak=0.8),
    # socles et gravats de la cour : même pierre, salie par les pas et la suie (la pierre claire du mur attirait l'œil au sol)
    "PierreSale":   _m("pierre_grain", 1.30, (0.088, 0.092, 0.096), 0.25, (0.62, 0.95), normal=1.2, wear=((0.20, 0.205, 0.205), 0.6), dirt=((0.022, 0.024, 0.017), 0.95), streak=0.5),
    "Toile":        _m("pierre_grain", 1.60, (0.062, 0.074, 0.094), 0.1, (0.86, 0.98), normal=0.35, wear=((0.12, 0.135, 0.155), 0.7), dirt=((0.022, 0.019, 0.016), 0.8), streak=0.9),
    "Rouille":      _m("metal_plaques_rouille", 0.70, (0.098, 0.056, 0.040), 0.5, (0.55, 0.95), 0.25, 1.0, ((0.24, 0.19, 0.165), 0.55), ((0.030, 0.018, 0.013), 0.7), 0.55),
    "Acier":        _m("porte_fer_forge", 0.60, (0.105, 0.112, 0.122), 0.5, (0.38, 0.72), 0.75, 1.0, (STEEL, 0.75), ((0.055, 0.030, 0.020), 0.7), 0.35),
    "Fonte":        _m("porte_fer_forge", 0.80, (0.094, 0.098, 0.105), 0.3, (0.50, 0.85), 0.45, 0.8, ((0.19, 0.19, 0.195), 0.75), ((0.060, 0.032, 0.020), 0.9), 0.55),
    "Tole":         _m("metal_plaques_rouille", 0.90, (0.034, 0.033, 0.034), 0.4, (0.42, 0.80), 0.4, 1.0, ((0.075, 0.07, 0.068), 0.5), ((0.024, 0.015, 0.011), 0.8)),   # plaques du sol, à la valeur des dalles
    "Cuivre":       _m("cuivre_patine", 0.70, (0.190, 0.098, 0.062), 0.8, (0.35, 0.70), 0.8, 1.0, ((0.46, 0.27, 0.19), 0.7), ((0.060, 0.100, 0.085), 0.8), 0.4),
    "Verdi":        _m("cuivre_patine", 0.70, (0.085, 0.120, 0.105), 0.2, (0.60, 0.90), 0.3, 1.0, ((0.34, 0.20, 0.14), 0.6), ((0.045, 0.050, 0.035), 0.6), 0.5),
    "Charbon":      _m("debris_briques", 1.20, (0.014, 0.014, 0.015), 0.0, (0.60, 0.95), 0.0, 1.0, ((0.03, 0.03, 0.03), 0.3), ((0.01, 0.01, 0.01), 0.3)),
    "Brique":       _m("debris_briques", 0.40, (0.085, 0.048, 0.038), 0.6, (0.80, 0.98), 0.0, 0.8, ((0.13, 0.09, 0.075), 0.4), ((0.02, 0.02, 0.02), 0.7), 0.6),
    "Ardoise":      _m("ardoise_toit", 0.35, (0.058, 0.064, 0.074), 0.2, (0.55, 0.90), 0.0, 1.0, ((0.11, 0.115, 0.125), 0.4), (MOSS, 0.4), 0.3),
    "Cadran":       _m("pierre_grain", 2.0, (0.26, 0.235, 0.18), 0.3, (0.30, 0.50), 0.0, 0.1, ((0.26, 0.235, 0.18), 0.0), ((0.1, 0.07, 0.04), 0.6)),
    "TubeMort":     _m("pierre_grain", 2.0, (0.050, 0.050, 0.048), 0.2, (0.35, 0.60), 0.0, 0.1, ((0.09, 0.09, 0.088), 0.3), ((0.012, 0.011, 0.010), 0.8)),   # verre noirci : jamais pris pour un néon
    "Bronze":       _m("cuivre_patine", 0.90, (0.147, 0.102, 0.048), 0.5, (0.42, 0.72), 0.6, 0.8, ((0.30, 0.21, 0.11), 0.6), ((0.030, 0.028, 0.020), 0.8)),   # incrustations des dalles de porte (gate_slabs.inlay_color)
    "Vide":         _m("pierre_grain", 1.0, (0.004, 0.004, 0.005), 0.0, (0.95, 1.0), 0.0, 0.0, ((0, 0, 0), 0.0), ((0, 0, 0), 0.0)),
}

# Couche d'usure des murs et des machines (usure/usure.py) : seuils des zones abîmées, pierre fraîche (rapportée à `wear`), noirceur
# des fissures, force du relief, teinte des coulures (multipliée) et de la rouille (rapportée
# à la valeur de la matière : sombre, l'orange reste au feu qui blesse)
USURE = {"wall_calm": 0.30, "wall_torn": 0.56, "wall_fresh": 0.80, "wall_crack": 0.74, "wall_bump": 1.0, "casse_m": 13.0, "casse_from": 0.32, "casse_to": 0.50, "casse_fond": 0.52, "run": (0.34, 0.30, 0.27), "rust": (0.68, 0.41, 0.27)}
_STONE, _IRON, _NONE = (1.0, 0.0, 1.0, 0.24), (0.0, 1.0, 0.7, 0.40), (0.0, 0.0, 0.0, 0.40)
DAMAGE = {"PierreLointaine": (0.9, 0.0, 1.0, 0.16), "TailleLointaine": (0.7, 0.0, 0.8, 0.20), "PierreTaille": (1.0, 0.0, 1.0, 0.30), "PierreSale": (1.0, 0.0, 0.7, 0.32),
          "Rouille": (0.0, 0.8, 0.6, 0.4), "Cuivre": (0.0, 0.0, 0.7, 0.4), "Verdi": (0.0, 0.0, 0.7, 0.4), "Bronze": _NONE, "Cadran": (0.25, 0.0, 0.6, 0.5),
          "Toile": (0.0, 0.0, 0.6, 0.4), "Charbon": _NONE, "Vide": _NONE, "TubeMort": _NONE, "Ardoise": (0.5, 0.0, 0.5, 0.5)}


def damage(slot):
    """Part de l'usure pour une matière : (fissures et éclats, rouille, coulures, scans par mètre)."""
    return DAMAGE.get(slot, _IRON if SURFACES[slot]["metal"] >= 0.3 else _STONE)


# Sol (choix de Juan David du 2026-12-21, image de référence) : grandes dalles sombres, usées, fissurées, un peu humides, brillant
# satiné ; flaques rares, vers les bords. Les reflets restent plus faibles que les télégraphes : rugosité ≥ rough_wet au centre.
# Le sol raconte la Fonderie : le moule du Contremaître, couché sur toute la cour, tête vers la porte de forge. Fonte froide,
# jamais orange (réservé au feu qui blesse). x vers l'avant, y vers la droite, en mètres ; chaque pièce vaut des deux côtés (|y|).
MOULD = {
    # x, y, demi-longueur, demi-largeur, angle °, arrondi, évasement vers l'avant
    "parts": ((20.7, 0.0, 1.3, 0.32, 0, 0.15, -0.55), (18.2, 0.0, 1.05, 1.0, 0, 0.3, -0.3), (13.9, 5.5, 2.0, 2.9, 24, 0.3, 0.3), (11.6, 0.0, 3.3, 2.7, 0, 0.35, 0.32),
              (6.1, 0.0, 1.7, 1.0, 0, 0.25, 0.35), (2.9, 1.45, 1.1, 1.2, -14, 0.25, -0.2), (-3.0, 2.7, 4.3, 0.8, 7, 0.3, 0.15), (-3.6, 4.2, 3.4, 0.16, 7, 0.1, 0.0),
              (-12.9, 4.1, 4.9, 1.45, 5, 0.3, 0.3), (-20.6, 5.0, 2.0, 1.55, 5, 0.4, -0.3), (8.5, 9.2, 2.2, 0.62, -18, 0.25, 0.0), (3.0, 10.9, 3.0, 1.25, -8, 0.3, -0.35), (-2.6, 11.7, 1.7, 1.6, -4, 0.45, 0.1)),
    "runner": (-0.5, 0.0, 21.5, 0.13, 0, 0.05, 0.0),   # canal de coulée qui relie les pièces
    # fentes noires : grille du foyer dans le torse, doigts, lames des jambières
    "slots": ((11.7, 0.0, 2.0, 0.13, 0), (11.7, 0.85, 1.9, 0.13, 0), (11.7, 1.7, 1.6, 0.13, 0), (-3.4, 11.2, 0.8, 0.07, -4), (-3.4, 12.1, 0.8, 0.07, -4), (-12.6, 4.1, 3.6, 0.1, 5),
              (14.0, 5.5, 0.1, 2.1, 24), (3.2, 10.9, 0.1, 1.0, -8), (18.5, 0.45, 0.1, 0.35, 0)),
    # fonte plus sombre et plus lisse que la pierre, arête polie par les pas, rainure où la suie s'est tassée (demi-largeurs en m)
    "iron": (0.0245, 0.0193, 0.016), "lip": (0.074, 0.068, 0.060), "groove": 0.86, "rough": 0.25, "lip_rough": 0.2, "rust": (0.030, 0.0155, 0.0095),
    "lip_half": 0.0175, "groove_at": 0.046, "groove_half": 0.025, "bump": 0.55,
    # boulons le long du bord (pas, retrait, rayon) et ergots qui verrouillent chaque pièce dans la pierre (pas, demi-largeur, saillie)
    "bolt": (0.8, 0.2, 0.052), "lug": (2.4, 0.10, 0.12),
    "calm_from": 3.0, "calm_to": 9.0, "calm": 0.55,   # au centre, le motif se fait discret : les zones de danger y restent seules
}

FLOOR = {
    "tex": "pierre_grain", "tile": 0.33, "albedo": (0.0296, 0.0317, 0.0354), "sat": 0.15, "tone": 0.42, "drift": 0.0, "normal": 0.68, "edge_wear": 0.9,
    "rough": (0.36, 0.68), "rough_wet": 0.27, "wet_dark": 0.72, "wet_amount": 0.92, "wet_centre": 1.0, "wear_rough": 0.25,
    "puddle_rough": 0.09, "puddle_from": 17.5, "puddle_to": 22.5,
    # usure (usure/usure.py) : harm = part abîmée d'une dalle saine, d'une dalle brisée ; crack_share = part de dalles brisées ; crack_tile = scans par mètre
    # fresh : pierre fraîche des éclats, rapportée à wear ; grease / pale : taches grasses, sels blanchis
    "harm": (0.18, 1.35), "crack_share": 0.62, "crack_tile": 0.24, "crack_dark": 0.08, "chip": 0.85, "fresh": 0.95, "lip": 1.5, "grease": 0.45, "pale": 0.55, "harm_rough": 0.38,
    # plaques parties sur des gravats (usure.casser) : côté de la planche (m), part des dalles touchées, clarté du fond rapportée à wear, calme autour du centre (m)
    "casse_m": 10.0, "casse_share": 0.80, "casse_fond": 0.80, "casse_calm": (1.5, 5.5),
    # parallaxe : creux du grain et des fissures (m) ; relief_steep : plancher de l'angle du regard, contre l'étirement au loin ;
    # hollow : creux du grain (début, fin, part d'ombre)
    "relief": 0.08, "crack_deep": 0.035, "relief_steep": 0.30, "hollow": (0.42, 0.66, 0.4),
    "slab_tilt": 0.034, "slab_gloss": 0.26,   # chaque dalle a son dévers et son poli : les reflets se cassent d'une dalle à l'autre
    "wear": (0.056, 0.060, 0.066), "joint": (0.014, 0.015, 0.0165), "moss": (0.020, 0.029, 0.011), "soot": (0.007, 0.007, 0.008),
    "moss_from": 17.0, "moss_to": 23.5, "joint_moss_from": 8.0, "joint_moss_to": 23.0,
}


def court_floor(court):
    """Sol de la grande cour du PvP : même pierre, centre de chaque moitié mat ; eau et mousse repoussées vers les murs ;
    drift : clair et sombre par nappes de vingt mètres, pour qu'une cour si grande ne se répète pas (arena_debordement.json > floor)."""
    f, half = court["floor"], court["half"]
    return dict(FLOOR, drift=0.45, wet_centre=0.0, wet_amount=FLOOR["wet_amount"] * f["wet_amount"], puddle_rough=f["puddle_rough"], puddle_from=f["wet_inner"], puddle_to=f["wet_outer"],
                moss_from=half - 7.0, moss_to=half - 0.5, joint_moss_from=half - 16.0, joint_moss_to=half - 1.0)


# Émissifs (nits à l'exposition du jeu ; image = nits × 2^exposure_ev100, 1 = blanc avant la courbe du film)
# Tube : ambre jusqu'au cœur, jamais une barre blanche (art bible § 6). GLOW_NITS : forge vue
# par les fentes de la porte du boss (matière Lueur, braises lentes), dix fois plus douce que les braises des vasques.
EMISSIVES = {"Tube": ("#F0963C", 1.7), "Fenetre": ("#D9A066", 0.75), "Vitre": ("#93A0B2", 0.19), "VitreMi": ("#7E8A9B", 0.125), "VitreSale": ("#66707E", 0.07)}
GLOW_NITS = 9.0


def court_emissives(court):
    """Émissifs du kit, plus les néons calmés de la cour du PvP (arena_debordement.json > decor_tame) : leur ambre se
    confondait avec la couleur de l'adversaire. BSPvpArenaActor.cpp les pose à la place de Tube."""
    tame = court["decor_tame"]
    return dict(EMISSIVES, TubeCalme=(tame["neon_color"], EMISSIVES["Tube"][1] * tame["neon_mult"]))

# Effets animés (nits et opacités) et ciel couvert (compléments à arena_fonderie.json > sky)
EFFECTS = {"flame_nits": 6.5, "spark_nits": 26.0, "steam_albedo": (0.55, 0.57, 0.60), "steam_alpha": 0.42}
# lune : rayon (degrés), nits du disque, éclaircie dans les nuages autour d'elle ; edge = liseré clair au bord des nuages
# wind : nuages étirés dans le sens du vent (degrés, facteur) ; erode = part du détail fin qui déchire les bords
# puff = part des bourrelets (dômes pleins, creux fins) ; rough = poids d'une octave à la suivante ; cut = seuil du couvert ;
# belly = (début, fin, force) de l'assombrissement des nuages épais : ventres sombres, bords clairs
SKY = {"wind_deg": 28.0, "stretch": 1.35, "erode": 0.62, "flatten": 0.38, "scale": 1.8, "warp": 0.7, "puff": 0.45, "rough": 0.55, "cut": 0.64, "belly": (0.0, 0.24, 0.9),
       "relief": 4.5, "lit": 1.8, "edge": 0.16, "moon_deg": 2.4, "moon_nits": 1.15, "moon_clear": 0.45, "gain": 0.58, "soft": 0.8}
# Brume de profondeur (surfaces seulement) : de `near` à `far` mètres du centre de la cour, plus légère en hauteur ; sépare remparts, château et ciel
HAZE = {"near": 31.0, "far": 78.0, "top": 0.45, "low_m": 12.0, "high_m": 42.0, "gain": 1.5}
