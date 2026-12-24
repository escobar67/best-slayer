# Tête assemblée 45dfd5d3 : musique en couches, matières préparées, Maîtrise

Lecture du commit aff00507 et mesures sur les trente fichiers (ffmpeg, numpy). Rien écouté, rien vu dans Unreal.

## Tenus

- **U98** : le chiffre des Records compte dans le rang en cours, même calcul et même mise en forme que l'écran de fin.
- **S08, fichiers** : les 30 couches ont la longueur exacte de leur piste ; boucles aussi propres que l'original ; somme à -20 à -25 dB de l'original ; aucune saturation (crête de la somme : -0,8 dB au plus). Import, boucle, lecture en silence et départ simultané sont en place.
- **R05, principe** : les matières posées en jeu sur décalques, effets en maillage, voiles et peaux sont toutes dans la liste. Modes couverts : partie, entraînement, tutoriel, invité, Débordement.

## Écarts

- [P2][certain] **S48 — La batterie n'entre qu'au milieu de la partie** — intensité = 0,5 × ennemis / 30 + 0,3 × PV perdus + 0,2 × vague / 20, seuil 0,35. Le plafond d'ennemis part de 6 et n'atteint 30 qu'à 20 minutes. Calcul à pleine vie, plafond d'ennemis atteint, une vague par minute : batterie à la 8e minute en normal, 6e en difficile, 4e en cauchemar ; brillance vers la 19e ou 20e. Avant les couches, ces vagues jouaient la piste entière. À corriger : seuils propres aux couches, ou ennemis rapportés au plafond du moment.
- [P2][certain] **S49 — La pause a plus de batterie que la vague qui suit** — `audio.json > break_layers` = [1 ; 0,25 ; 0], vague calme = [1 ; 0 ; 0]. La tension musicale baisse quand la vague commence. À corriger avec le précédent : une vague garde toujours au moins une part de batterie, supérieure à celle de la pause.
- [P2][probable] **S50 — Le fond seul sonne comme la piste étouffée** — au-dessus de 2 500 Hz, le fond perd 13 à 20 dB ; sous 800 Hz, il perd 3,5 dB au plus et garde le rythme de la piste. Le calme risque de s'entendre comme un filtre, pas comme un arrangement plus léger. Piste : laisser une part de la brillance dans le fond (0,3 à 0,5) et compter sur la batterie pour la différence. À écouter.
- [P3][certain] **S51 — Aucune marge autour des seuils** — `FBSMusicModel::LayersFor` compare à un seul seuil. Une intensité qui oscille autour fait entrer et sortir la batterie. Avec une piste unique cela ne s'entendait pas. Piste : sortie 0,08 sous l'entrée.
- [P3][certain] **R81 — L'effet d'écran de l'ultime de Sévère n'est pas préparé** — `M_AaaPunch` est un post-traitement coupé jusqu'au premier ultime, absent de `warmup`. Même cas pour `M_AaaTeamOutline`, coupé jusqu'au premier autre héros. Piste : les activer pendant la préparation avec des valeurs neutres.
- [P3][probable] **R82 — La préparation peut être cachée par un mur** — les poses sont à 3 m devant la caméra. Derrière un mur ou un corps proche, le moteur ne les dessine pas, et le journal annonce quand même « prêtes ». Piste : les approcher et réduire leur taille d'autant.

## Notes

Musique 6 (les fichiers sont bons, le réglage la rend plus terne qu'avant pendant les premières vagues). Matières préparées 7. Records 7.
