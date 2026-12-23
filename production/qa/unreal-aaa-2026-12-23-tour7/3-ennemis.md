# Tour 7 : ennemis des vagues (402fba7a, PR 517, version Unreal)

| N° | verdict | preuve |
|---|---|---|
| E05 type de dégât de l'orbe renvoyé | **tenu** (lu dans le code) | `BSEnemyProjectile.cpp:160-173` : `Packet.DamageType = DamageType`, seul chemin utilisé par `HitEnemies`. Test des valeurs vert (Tank 100, Soigneur 120). Le test qui passe par l'acteur réel (`BSEnemyWorldTest.cpp`) n'a jamais tourné : il lui faut Unreal |
| E24 Fissureur tué en plongeant | **tenu** (lu dans le code) | `BSEnemySpecials.cpp`, `StepBodyLift` et `OnPhaseEntered` ; `BSEnemySpecialBrains.h:140-148` : le corps remonte en 0,1 s, attend la fin de l'arrêt sur image, maillage rendu visible. Le test couvre la règle, pas l'acteur |
| E25 fissure sans rameaux, avec dalles | **tenu** (aperçu hors moteur) ; accord de Juan David encore à obtenir | Rameaux retirés, dalles soulevées de chaque côté, bords du couloir lisibles. Image régénérée. Il reste une veine brisée centrale, sans branche |
| E26 annonces sur sol inégal | **tenu** (aperçu hors moteur) | `FBSFloorPatch`, `Trace` et `Pave` (`BSEnemyFx.cpp`). Mon essai : zone couverte à 100 % sur plat et sur rampes de 15° et 25°, 97 % autour d'un bloc de 90 cm. Obstacles des arènes de 0,5 à 1,0 m, sous la sonde de 1,2 m. Coût : voir E30 |
| E28 nom de l'Élite Volant | **tenu** (calcul) | Échelle 1,6 : étiquette à 405 cm des pieds, ailes à 360, cabré à 402 (`BSEliteComponent.cpp:82-84`, `WingTopCm = 225`). Marge presque nulle quand il se cabre : à voir en jeu |
| E29 aperçus aux valeurs du jeu | **partiel** | Images justes : valeurs lues dans `enemies.json`, foule de 20 avec 3 Tanks. Mais l'outil ne se construit plus sur ce commit : E36 |
| E30 coût en foule | **ouvert**, avis ci-dessous | Mesuré hors moteur seulement |

## Ce que j'ai exécuté
- `run.sh ennemis vagues_elites vfx` : 83 tests sur 83 verts. `check-engine.sh` : 334 fichiers, 0 erreur, 0 alerte (doublures du moteur, pas une compilation Unreal).
- `preview.sh` échoue tel quel. Avec une copie provisoire où j'ai ajouté les deux fichiers manquants, les vues cône, fissure, foule et relief sortent du code du commit et correspondent aux images livrées : `t7-ennemis-planche.png` et `t7-ennemis-relief.png`, à côté de ce rapport. Soigneur et Volant non régénérés (Godot absent).
- Deux essais à moi, couverture de zone et temps de calcul : `q/t7c-essai/`.
- Rien n'a été compilé dans Unreal ni vu en jeu. Notes plafonnées à 7.

## Points demandés
| Point | Constat |
|---|---|
| Sens des faces des dalles | Correct d'après le code : même inversion que l'arène (`BSArenaMeshBuilder.cpp:10, 53`), que `BSRadomeLogicTest.cpp:334` dit validée sur PC. Normales vers l'extérieur, testées. À confirmer d'un coup d'œil |
| Matière des dalles | Reprend celle du sol et son repère ; repli sur une pierre unie |
| Dessin et zone qui blesse | Cône : mêmes pieds, axe, portée et angle que le coup. Couloir : mêmes longueur et largeur. Des coins de dalles dépassent jusqu'à 10 cm (1,9 % des sommets), négligeable |
| Moment de l'impact | Le cône est plein quand le coup part ; il reste 0,15 s après. Le front de fissure dessiné et celui qui blesse utilisent la même fonction |
| Tué, étourdi, interrompu | Cône retiré aussitôt. À la mort du Fissureur, ses fissures disparaissent, comme dans Godot. S'il est seulement étourdi, elles vont au bout |
| 30, 60, 144 images/s | Règles à pas fixe de 1/60 s, 8 pas au plus par image : même durée jusqu'à environ 8 images/s. Lu, non mesuré |
| Pause | Aucun de ces acteurs ne tourne pendant la pause : annonce figée. Lu dans le code |
| Nettoyage | Retrait à la mort, à la fin de fissure et à la destruction de l'acteur. Aucun reste trouvé |
| Direction artistique | Ni cercle plat ni rameau. Orange feu respecté. Rouge du Tank : voir E37 |

## Règles et comportement : 7/10 (lu dans le code)
Les deux corrections de règles sont complètes, sur le chemin réellement utilisé. Aucun nouveau défaut de règle trouvé.
La note est au plafond de ce qui n'a pas été vu en jeu.

## Annonces et effets des ennemis : 6,5/10 (aperçu hors moteur)
La fissure est nettement meilleure : le sol se soulève et la largeur dangereuse se lit. Les annonces suivent le relief.
Il manque la lisibilité à plusieurs Tanks et la maîtrise du coût près des marches.

- **E37** [P2][probable] Cônes de plusieurs Tanks confondus — à trois Tanks, le joueur voit une nappe saumon à fronts presque blancs. Il ne sait plus quel coup part en premier, et le rouge « corps à corps » se perd. Preuve : `foule-3-tanks.jpg` et ma planche, ligne « foule », images 3 et 4 ; les voiles s'additionnent, et le front mêle 35 % de pêche avec une énergie qui monte (`BSEnemyFx.cpp:280, 319`). Reconnu en partie par l'auteur (HANDOFF). Limite : dans l'aperçu, les trois Tanks frappent en même temps, cas le plus dur. Godot : voile rouge à opacité 0,3 (`tank.gd:113`). Correction attendue : front plus rouge, voile plafonné quand les zones se recouvrent, cône le plus proche du coup mis en avant. Critère de réussite : avec 3 Tanks décalés de 0,2 s, on désigne le premier coup sur une image fixe, et la zone reste rouge.
- **E30** [P2, relevé de P3][certain pour le calcul, probable pour l'effet en jeu] Le coût du cône explose près d'une marche — risque de saccade quand plusieurs Tanks frappent au bord d'un socle ou d'une caisse. Preuve, mesures hors moteur sur cette machine, par Tank et par image :

| Situation | Sommets | Temps |
|---|---|---|
| Sol plat | 1 644 | 0,05 à 0,09 ms |
| Bord d'un socle de la Fonderie | 6 300 à 7 700 | 0,56 à 0,74 ms |
| Bloc de 90 cm devant lui | 12 180 | 1,5 ms |

  **Avis sur 60 ennemis** : sur sol plat, 10 Tanks en préparation prennent environ 1 ms, acceptable. Près des obstacles, 5 à 10 Tanks prendraient 3 à 15 ms sur 16,6 ms, avant l'envoi au moteur graphique : inacceptable. La fissure reste légère (0,02 ms à plat, 0,2 ms au bord d'un socle), hors envoi de ses dalles. S'ajoutent jusqu'à environ 570 sondes du sol à la première image d'une annonce. Cause : `Pave` recoupe chaque pan jusqu'à 4 fois, pour le voile et pour le remplissage, à chaque image (`BSEnemyFx.cpp:112-129, 307-314`). Correction attendue : découper le sol une fois par annonce, puis ne changer que les couleurs. Critère de réussite : moins de 0,2 ms par cône au bord d'un socle, et temps d'image relevé sur le PC avec 60 ennemis dont 8 Tanks près d'un îlot.
- **E36** [P3][certain] L'outil d'aperçu des ennemis ne se construit plus — sans effet pour le joueur, mais la preuve visuelle n'est plus reproductible avec la commande donnée dans HANDOFF. Preuve : `unreal/tools/enemy-fx-preview/preview.sh`, erreurs de liaison `BSRemains::Splash`, `Tear`, `Thud`. Cause : l'aperçu commun utilise `BSRemains` depuis la branche d'intégration (240329bd), et ce script n'a pas suivi à la fusion. Correction attendue : ajouter `Private/Presentation/BSRemains.cpp` et `Private/Hero/Control/BSHeroPoseMath.cpp` (vérifié : cela suffit). Critère de réussite : les deux commandes de HANDOFF produisent leurs planches.

## À vérifier sur le PC
Faces et matière des dalles, nom de l'Élite Volant cabré, temps d'image à 60 ennemis, test `BestSlayer.Enemies.World.ReflectedOrbKeepsItsType`.

## Ce qui est déjà bon
- La zone dessinée est celle qui blesse, y compris sur les socles et les caisses.
- Les dalles gardent le dessin du sol d'où elles sortent.
- Annonces retirées proprement dans tous les cas lus.
