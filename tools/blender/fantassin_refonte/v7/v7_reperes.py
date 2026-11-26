"""Reperes de calage de la tete v7.
REF_* : pixels releves a la main (grilles v7_grille.py) sur les references.
BASE  : position du meme repere sur la tete de base (cm), 'F' = lance de rayon depuis la face en (x, z),
        'S' = depuis le cote droit en (y, z), 'B' = depuis le dessous en (x, y), 'X' = silhouette de face (|x| max dans une bande de z, devant l'oreille).
Cote sain = -X (a gauche de l'image de face), cote consume = +X. Le modele reste symetrique : reperes pairs releves
des deux cotes de la reference de face puis moyennes."""
# --- face : tete_face_et_details.png, panneau haut-gauche. Axe median x = 329 px.
FACE_MID = 329.0
FACE = {  # nom: (demi-largeur px (0 = median), y px)
    'oeil_ext': (124, 239), 'oeil_int': (47.5, 246), 'paup_haut': (84, 228), 'paup_bas': (84, 251),
    'sourcil_int': (29, 213), 'sourcil_pic': (96, 193), 'sourcil_ext': (140, 212),
    'nasion': (0, 232), 'nez_pointe': (0, 305), 'sous_nez': (0, 338), 'aile_nez': (41, 328),
    'levre_haut': (0, 379), 'stomion': (0, 399), 'levre_bas': (0, 423), 'commissure': (61, 408.5),
    'mentolabial': (0, 442), 'menton': (0, 512),
    'gonion': (149, 405), 'machoire_mi': (113, 470), 'machoire_bas': (55, 506), 'zygion': (160, 290),
}
# --- profils. Reperes sagittaux : deduits des contours (v7_reperes_contour.py, extrema de la silhouette), valeurs
# figees ici. Le premier releve a l'oeil etait faux de 20 a 45 px (pointe du nez, nasion) : ne plus s'y fier.
# Reperes hors plan (oeil, oreille, gonion, aile du nez) : releves sur grille (pixel = affiche / 2 + origine).
# profil droit (cote sain) : tete_profil_droit_sain.png, visage vers la droite de l'image.
PROFIL_D = {
    'nasion': (1016, 592), 'arete_nez': (1052, 641), 'dos_nez': (1091, 691), 'nez_pointe': (1124, 733),
    'sous_nez': (1054, 811), 'levre_haut': (1074, 853), 'stomion': (1059, 891), 'levre_bas': (1072, 925),
    'mentolabial': (1044, 985), 'pogonion': (1059, 1047), 'menton': (1035, 1111),
    'oeil_ext': (855, 577), 'commissure': (962, 897), 'aile_nez': (980, 770), 'gonion': (520, 880),
    'tragus': (492, 725), 'oreille_haut': (375, 577), 'oreille_bas': (465, 832),
}
# profil gauche (cote consume) : tete_profil_gauche_consume.png, visage vers la gauche de l'image.
PROFIL_G = {
    'nasion': (242, 583), 'arete_nez': (214, 633), 'dos_nez': (185, 669), 'nez_pointe': (167, 699),
    'sous_nez': (232, 779), 'levre_haut': (221, 809), 'stomion': (248, 861), 'levre_bas': (237, 887),
    'mentolabial': (259, 925), 'pogonion': (240, 999), 'menton': (280, 1059),
    'oeil_ext': (445, 532), 'aile_nez': (300, 725), 'gonion': (785, 880),
    'tragus': (805, 670), 'oreille_haut': (915, 490), 'oreille_bas': (830, 755),
}
# --- tete de base (cm). Demi-espace -X ; le miroir est ajoute par le calage.
BASE = {
    'oeil_ext': ('F', -4.55, 167.70), 'oeil_int': ('F', -2.00, 167.65), 'paup_haut': ('F', -3.30, 168.02),
    'paup_bas': ('F', -3.35, 167.32),
    'sourcil_int': ('F', -1.6, 169.0), 'sourcil_pic': ('F', -3.6, 169.5), 'sourcil_ext': ('F', -5.6, 168.9),
    'nasion': ('F', 0, 168.0), 'arete_nez': ('F', 0, 166.4), 'dos_nez': ('F', 0, 165.55), 'nez_pointe': ('F', 0, 164.85), 'sous_nez': ('F', 0, 163.15),
    'aile_nez': ('F', -1.85, 164.3),
    'levre_haut': ('F', 0, 161.75), 'stomion': ('F', 0, 160.95), 'levre_bas': ('F', 0, 160.15),
    'commissure': ('F', -2.6, 160.8), 'mentolabial': ('F', 0, 159.4), 'pogonion': ('F', 0, 158.1),
    'menton': ('B', 0, -11.4),
    'gonion': ('S', -5.6, 160.3), 'machoire_mi': ('B', -3.9, -8.6), 'machoire_bas': ('B', -2.1, -10.9), 'zygion': ('X', 165.5),
    'tragus': ('S', -5.6, 165.9), 'oreille_haut': ('S', -3.4, 168.7), 'oreille_bas': ('S', -4.6, 163.4),
}

# Reperes du plan sagittal (poids 1 dans la similitude des profils) ; les autres (poids 0,6) sont hors plan : les
# references sont des vues en perspective et ne se recoupent pas exactement (oreille plus petite de face que de profil).
SAGITTAL = ('nasion', 'arete_nez', 'dos_nez', 'nez_pointe', 'sous_nez', 'levre_haut', 'stomion', 'levre_bas', 'mentolabial',
            'pogonion', 'menton')
