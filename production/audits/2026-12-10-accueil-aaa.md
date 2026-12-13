# Écran d'accueil : critique extérieure et refonte AAA (2026-12-10)

Demande de Juan David (2026-12-10) : refaire l'accueil pour qu'il corresponde à un jeu AAA, avec des boutons
cohérents, après l'analyse d'un agent extérieur, et appliquer les corrections sans le consulter entre les étapes.

Méthode : captures depuis le jeu (`tools/qa/capture_accueil_aaa.gd`, 1600×900 et 1280×720, repos, focus manette,
survol souris, appuyé, lien secondaire) données à un agent sans contexte projet (lecture seule) ; captures avant/après
dans `production/qa/evidence/accueil-aaa/` (planche : `planche-avant-apres.jpg`).

## Constats de l'agent extérieur (résumé)

- Survol et focus actifs en même temps : deux bandeaux identiques, on ne sait pas laquelle partira sur A / Entrée.
- Aucun voile derrière le menu : texte posé sur l'architecture chargée ; logo qui se fond dans les arches.
- Liens secondaires sur trois grilles différentes (3, 1 et 2 colonnes), sans état visible, trop petits en 720p.
- Statistiques du profil dans la colonne du menu (« télémétrie de debug »).
- « Practice (boss test) » mis au rang d'une entrée de jeu.
- Bandeau actif turquoise saturé, proche du bleu électrique (foudre) et de l'énergie du Fantassin.
- État appuyé quasi identique au focus ; aucune aide des touches pour la manette ; apparition d'un bloc.

## Corrections classées et ce qui a été fait

| # | Correction (impact décroissant) | État |
|---|---|---|
| 1 | Un seul état actif : le survol déplace le focus ; style de survol vide | Fait |
| 2 | Voile sombre à gauche (82 % → 0 à 46 % de la largeur) et dégradé bas | Fait |
| 3 | Statistiques hors de la colonne : pied de page discret, seulement après une partie | Fait |
| 4 | Liens secondaires en une grille à deux colonnes alignée sur la marge, filet de séparation | Fait (coop gardée en deux liens, libellés raccourcis) |
| 5 | Vraie boîte de focus pour les liens secondaires (filet vertical à gauche) | Fait |
| 6 | Entraînement : libellé court et cartouche « TEST » ; plus de teinte or (réservée aux récompenses) | Fait, toujours visible |
| 7 | Bandeau actif désaturé (acier pâle, < 25 %), losange ivoire | Fait |
| 8 | État appuyé distinct : bandeau plus plein, bouton écrasé à 0,97 | Fait |
| 9 | Texte actif marqué (blanc au focus, 82 % au repos) | Fait (sans changement de taille : pas de saut de mise en page) |
| 10 | Menu aligné à gauche sur une marge fixe (132 px en base 1080p) | Fait |
| 11 | Logo plus grand (520 px), halo sombre derrière | Fait (pas de pulsation) |
| 12 | Tailles : entrées 23 → 27 px, liens 15 → 17-18 px, ombre portée sous le texte | Fait |
| 13 | Aide des touches en bas à droite, clavier « Entrée » ou manette « A » selon le dernier appareil | Fait |
| 14 | « Quitter » plus discret au repos | Fait ; focus par défaut et ordre des entrées inchangés (décisions validées) |
| 15 | Apparition en cascade (≈ 0,7 s, toute touche la termine, coupée en mode photosensible) | Fait (fondu seul) |
| 16 | Indicateur « Sauvegarde » visible au lancement | Non traité : autoload partagé `SaveIndicator`, à part |

Écart signalé : le guide `design/ux/style-interface.md` donnait le cyan `#5FE3F2` comme couleur active du menu ; la
consigne du projet (couleurs de combat réservées) et la critique ont conduit à un acier pâle désaturé pour l'accueil
seulement. Le cyan reste la couleur active des autres écrans.
