# T15 — Cour des Astres Morts (nuit, jour) et observatoire, PR 522, a8c27233

Sur la planche, Q1 à Q8 = E70, R60, R61, R62, R63, V79, R64, R65.

**Verdict : fusion conseillée.** Aucun P0, aucun P1, aucune régression trouvée sur la Fonderie ou le Radôme. Restent 6 défauts P2 et 2 P3, à traiter après la fusion. Rien n'a été vu dans le moteur : aucune note ne dépasse 7.

Méthode : lecture du code comparée à Godot, et 17 rendus personnels hors moteur (graine 12) à la caméra de jeu (bras 3,9 m, épaule 1,1 m, 102°), avec les vrais modèles du héros, des ennemis et du Contremaître. Les zones colorées sont des contours approchés, pas la matière `M_DangerZone`. Planche : `t15-cour.jpg`.

Contrôles relancés : tests cour 13/13, tests partie 34/34, `check-engine.sh` 427 fichiers sans erreur, `check_cour.py` 96 matières et 53 nœuds HLSL sans erreur.

## Jeu et parité : 7/10 (lu dans le code, tests cloud)
Relief, murs, terrasses, socles, portes de vague et départ du héros suivent Godot. La sortie du boss est libre sur 200 graines, à la même place (x = 23,6 m).
Fonderie et Radôme gardent leur distance de sortie de boss. L'ambiance `amb_cour` et la réverbération sont branchées pour la nuit et le jour.
- [P2][certain] **E70. L'observatoire et son combat contre l'Astrarique sont absents du menu, alors que Godot les propose** — le joueur ne peut pas les lancer depuis l'accueil. Preuve : `BSMenuCatalog.cpp:456` masque l'entrée « court » avec le motif « parties en ligne », sans rapport ; l'entrée existe pourtant (`BSMenuHome.cpp:166`). Godot : `src/ui/main_menu.gd:229-230` ouvre `cour_des_astres_morts.tscn`. La décision A-01 (« Godot ne le propose pas non plus ») repose donc sur un constat faux ; D-14 dit que l'Astrarique reste dans ce lieu. Correction attendue : corriger A-01, puis rétablir l'entrée ou faire confirmer son absence. Critère de réussite : l'entrée ouvre `astres_morts` avec l'Astrarique, ou A-01 cite le vrai motif.

## Décor et composition : 7/10 (aperçu hors moteur)
Le nord est de niveau AAA : astrolabe, croissant, arches ruinées, châteaux dans le vide. Ogives, contreforts et flèches donnent une vraie silhouette gothique. La transition sol-mur est soignée (marches, plinthes, balustrades).
- [P2][certain] **R62. L'ouest et le sud se ressemblent** — en tournant pendant un combat, on ne sait plus lequel on regarde. Preuve : planche, « NUIT ouest » et « NUIT sud » : même travée de 6 m (`BSCourCourt.cpp:22`), mêmes bannières, festons et braseros. Correction attendue : un grand repère propre à chaque côté (rosace, tour, brèche). Critère de réussite : quatre captures sans le ciel, chaque côté reconnu d'un coup d'œil.

## Lumière et ciel : 7/10 (aperçu hors moteur)
Nuit froide et cohérente, ombres bleues non bouchées (1 à 4 % de l'image presque noire). Les braseros chauds restent au bord, comme le veut la direction artistique.
Pas de défaut démontré. Le brouillard volumétrique et Lumen ne sont pas simulés : les galeries peuvent être plus sombres en jeu.

## Lisibilité du combat : 7/10 (aperçu hors moteur)
Rouge, orange, vert, bleu et violet se distinguent de nuit comme de jour. Aucun bassin ni aucune lueur ne ressemble à une zone de danger dans mes vues.
- [P2][probable] **R60. La nuit, les ennemis ont presque la valeur du sol** — à 7-13 m, le faucheur et le tireur se repèrent surtout à leurs accents colorés. Preuve : contraste médian corps/sol de 1,0 à 1,4 (vues sud et ouest), contre 1,1 à 2,8 de jour. Le liseré du jeu n'est qu'approché dans mon aperçu. Correction attendue : à juger d'abord en jeu, puis renforcer le contre-jour des personnages dans la Cour de nuit. Critère de réussite : faucheur et tireur à 1,5 au moins à 12 m, face à l'ouest.
- [P2][probable] **V79. Le réglage de jour des zones de danger n'est pas porté** — de jour, l'intérieur des zones peut paraître trop pâle. Preuve : `feedback.json > telegraph.decal.profiles.day` (voile 0,22 au lieu de 0,08) n'est lu nulle part dans Unreal ; `M_DangerZone` a un éclat fixe. Godot : `src/vfx/telegraph_decal.gd:42-60`. Correction attendue : vérifier en jeu, et renforcer le voile dans la Cour de jour si besoin. Critère de réussite : les cinq couleurs lisibles à 15 m sur le sol ensoleillé.

## Variante de jour : 6/10 (aperçu hors moteur)
C'est une vraie variante : ciel, ombres et lueurs lui sont propres. Les silhouettes y sont plus nettes que la nuit. Elle a moins de caractère que la nuit.
- [P2][certain] **R61. Le sol de jour est un grand aplat gris** — il couvre plus de la moitié de l'écran et fait pauvre à côté des façades. Preuve : couleur médiane (81, 81, 85) au nord et (80, 81, 84) au sud ; variation de luminance de 0,15 contre 0,27 la nuit. Correction attendue : grandes variations de teinte, usure, poussière claire, flaques et ombres d'arches. Critère de réussite : variation d'au moins 0,25 dans la même vue, sans gêner les zones.
- [P3][certain] **R63. Le croissant s'éteint de jour** — le repère du nord se fond dans le ciel. Preuve : luminance 0,16 contre 0,12 pour le ciel, alors que l'anneau voisin est à 0,41. Correction attendue : pierre plus claire, métal, ou arête éclairée. Critère de réussite : le croissant se détache plus que l'anneau.

## Observatoire : 6/10 (aperçu hors moteur)
Le nord est superbe et l'arène est lisible. Le reste est nettement plus dépouillé que la Cour.
- [P3][certain] **R64. Le sud est vide** — une balustrade, puis du ciel sombre, sans silhouette. Preuve : planche ; les tours lointaines ne sont posées qu'au nord (`BSCourObservatory.cpp:125-132`). Correction attendue : quelques tours ou ruines flottantes au sud. Critère de réussite : au moins une silhouette lisible en regardant au sud depuis le centre.

## Solidité technique : 6/10 (lu dans le code, contrôles hors moteur)
Une pièce ou une matière manquante est journalisée et a un repli. Les tests couvrent les faces en double, les volumes sans collision et la graine.
- [P2][probable] **R65. Coût de rendu jamais mesuré** — risque de chute d'images par seconde. Preuve : décor proche de 600 000 triangles sans Nanite (A-16), et 8 braseros mobiles avec ombre portée (`BSCourArenaActor.cpp:558`), alors que ceux de Godot n'en ont pas (`arena_cour.gd:734`). Correction attendue : mesurer sur le PC, puis convertir en Nanite ou couper des ombres. Critère de réussite : 60 images par seconde avec 60 ennemis.

## Ce qui est déjà bon
La composition du nord, les ogives et les ombres de nuit.
Les bassins, lisibles comme de l'eau peu profonde et jamais comme un danger.
La sortie du boss, vérifiée sur 200 graines, et les replis en cas de pièce manquante.

## Non vérifié
- Rien dans le moteur : ni compilation, ni images par seconde, ni son écouté, ni mouvement (étoffes, braises, astrolabe).
- La vraie porte de forge : les aperçus, les miens comme ceux de l'auteur, montrent la grille de secours, pas la porte que verra le joueur.
- La vraie matière des zones de danger sur ces sols.
- Une seule graine rendue (12). `BSCourMesh.cpp` et `BSCourPieces.cpp` n'ont pas été relus en détail.
- L'ambiance sonore de l'observatoire : aucune trouvée dans Unreal, attendu de Godot non établi.
