# PR 545, suites de la Cour des Astres Morts (tête 6446d110)

Diff lu en entier par le fil de contrôle, modules relancés : `cour` 13/13, `menus` 25/25, `tutoriel` 9/9 ; images de `/mnt/project-files/unreal/cour/` regardées (aperçu hors moteur). Notes : Cour de nuit **7**, Cour de jour **6,5** (6 avant), observatoire **6,5** (6 avant). **Fusion conseillée**, avec la règle E95 pour résoudre le conflit.

- **E70 tenu** : « Cour des Astres Morts » ouvre l'observatoire et l'Astrarique par le mode Entraînement ; absente de la version publiée (A-01), choix assumé.
- **R60 à juger en jeu** : contre-lumière des personnages à 7 lux la nuit, bien branchée jusqu'à la scène. Aucun ennemi sur les aperçus : le contraste reste à voir sur le PC (P39).
- **R61 partiel** : le sol n'est plus un aplat, mais voir R73.
- **R62 tenu** : rosace à l'ouest, astronome colossal au sud, tentures propres à chaque côté. Les façades se reconnaissent d'un coup d'œil, de jour comme de nuit.
- **R63 tenu** : le croissant de jour se détache du ciel, sans briller.
- **R64 tenu** : îles et flèches au sud, fenêtres allumées ; voir R74 pour la finition.
- **R65 partiel** : braseros sans ombre portée, comme Godot. Le coût du décor reste à mesurer sur le PC.

## Écarts

- [P2][certain] **E95 — Fusion de la PR 545 : l'Entraînement doit garder les deux mesures d'arène** — La PR 548 et la PR 545 changent les mêmes lignes de `BSPracticeStage.cpp` : conflit réel. En ne gardant que la 548, l'observatoire (48 m de côté, absent de `arena_maps.json`) prend 27 m de sol et 30 m de bord : boss, renforts et épaves du Recycleur posés au-dessus du vide. En ne gardant que la 545, la Fonderie et le Radôme perdent leurs bords (T11). Correction attendue : garder `BSPractice::BossEdge` ; puis, pour l'observatoire seulement, `HalfSizeM` et `BossEdgeM` ne dépassent pas `Arena.PlayHalfM`, avant `PlaceScraps`. Ne pas l'appliquer à la Cour, dont le bord des boss est à 30 m comme dans Godot. Critère de réussite : bord des boss à 24 m en Fonderie, 20 m au Radôme, 30 m dans la Cour, et rien hors du sol dans l'observatoire.
- [P2][certain] **R73 — Cour de jour : les plages usées se lisent comme des ombres** — Les taches sombres ont des bords flous et la valeur d'une ombre portée ; vues d'en haut, elles couvrent tout le sol comme des ombres de nuages. L'ombre du héros, celle d'un ennemi en l'air et le bord sombre d'une zone de danger s'y perdent. Preuve : `jour_jeu.png`, `jour_haut.png`. Correction attendue : réduire l'écart de valeur de moitié, varier la teinte (poussière chaude, mousse grise) plus que la valeur, et faire suivre les bords aux dalles. Critère de réussite : sur `jour_jeu.png`, l'ombre du héros est la tache la plus sombre du sol à moins de 10 m.
- [P3][certain] **R74 — Observatoire : socles des tours en boîtes nues** — Au pied des flèches lointaines, de grands rectangles sans détail coupent la brume. Preuve : `obs_sud.png`. Correction attendue : toit ou créneaux sur ces corps bas, ou pieds noyés dans la brume. Critère de réussite : aucune silhouette rectangulaire nue à l'horizon sud.

## Suite (`1c2fd908`) : R73 et R74 revérifiés

Jugés sur les aperçus hors moteur `jour_jeu`, `jour_haut` et `obs_sud` refaits par le fil d'intégration, et sur le code.

- **R73 tenu.** Autour du héros, son ombre est la tache la plus sombre du sol. De haut, il ne reste que les vraies ombres portées. À juger en jeu : vu de haut, le sol est maintenant assez uniforme et gris froid, un peu sombre pour un plein jour.
- **R74 tenu.** Les corps bas ont gradins, créneaux et toits en croupe ; plus de boîte nue à l'horizon sud.
