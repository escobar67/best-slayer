# Relecture de La Fonderie sur Unreal, PR 539 (tête a8bcbaf6)

**Verdict : fusion conseillée.** Aucune régression bloquante dans la partie normale. Deux suites à prévoir : R49 (l'aperçu montre trois lampes que le jeu n'a pas) et R50 (ennemis encore noyés vers l'ouest).
Rien n'a été compilé ni vu dans Unreal : aucune note ne peut dépasser 7. Planche : `t15-fonderie.jpg`.

## Notes
| Bloc | Avant | Maintenant | Base |
|---|---|---|---|
| Décor et composition | 7 | 7 | aperçu hors moteur ; mieux qu'avant, mais plafonné à 7 |
| Lumière et ciel | 6 | 6,5 | aperçu hors moteur |
| Lisibilité du combat | 6 | 6,5 | aperçu hors moteur ; est réglé, ouest non |
| Solidité technique | 6 | 6,5 | code et contrôles du cloud |

## Méthode
- 14 aperçus après et 6 avant, 960x540, 28 échantillons, dont des angles que l'auteur n'a pas choisis (diagonales sud-est et sud-ouest, près des murs), avec 4 à 7 ennemis et deux vrais boss à l'échelle du jeu.
- Les 3 lampes en trop de l'aperçu (R49) sont retirées de mes images « après ».
- Contraste = rapport de luminance entre le corps entier et un anneau de fond autour de lui. 1:1 = même valeur.
- Luminances de 0 à 255. « Sol » = moyenne de toute la cour visible.

## Écarts demandés
| N° | Verdict | Preuve |
|---|---|---|
| R38 repli | **tenu en partie normale, pas en PvP** | Sans kit : valeurs d'avant la PR 529 et anciennes places de lampes (`FallbackLights`), relues contre l'ancien code. Le PvP ne passe pas de valeurs de repli (R51). |
| R39 échec des matières | **tenu dans le code** | J'ai retiré la matière Vitre : `check_fonderie.py` donne 2 erreurs. Le jeu écrit une erreur, `matin.ps1` affiche ROUGE. PowerShell non exécuté. |
| R40 reflets des lampes | **tenu** | Avec ou sans reflets : 0,5 % d'écart à l'est, 0,7 % à l'ouest ; pied du mur 0,4 et 0,5 % (seuil : 3 %). |
| R41 face à la lune | **tenu à l'est** | Sol 65 → 43 ; sur la zone claire de l'image de l'auteur, 81 → 48 : son chiffre est juste. Faucheur 1,12 → 2,37:1, Tank 1,80 → 3,08:1. Zones rouge, verte et orange simulées très lisibles. L'ouest reste faible (R50). |
| R42 tubes | **tenu** | Cœur (255, 222, 160), avant (254, 251, 245). Reste : les tubes morts, éclairés par l'appoint, montent à (217, 222, 228) et passent pour des néons blancs. |
| R43 porte du boss | **tenu** | Écart de luminance de la porte 8 → 25. Reconnue du centre, à environ 27 m. Contremaître devant elle 1,82:1, Grand Recycleur 2,50:1 : lisibles. |
| R44 orientation, nuages | **partiel** | Sans le ciel : nord (porte, four), ouest (brèche) et sud (verrières) sûrs ; est seulement par élimination, la grue sort du cadre quand la caméra baisse. Nuages mieux dessinés, encore un peu flous. |
| R45 coût du sol | **en attente** | Reconnu, attend le profileur. |
| R46 poids dans Git | **partiel** | Dossiers importés bien ignorés, rien de suivi n'est masqué. Le kit passe de 8,2 à 10,1 Mo, toujours hors LFS. |
| R47 chaud qui déborde | **partiel** | Seuil (183, 84, 56) → (175, 112, 67) : réglé. Pilier près d'une vasque (116, 82, 79) → (116, 85, 77) : toujours saumon. En bordure seulement. |
| R48 textes | **partiel** | F-09 et `_kit_note` corrigés. F-11 dit encore 7 lux, le fichier et F-24 disent 12. |
| R02 air immobile | **partiel** | Vapeur plus dense (0,30 → 0,42), visible de près, presque absente en vue de combat. Mouvement non vérifiable. |
| R03 étalonnage | **partiel, choix assumé** | Toujours neutre (F-23) ; la passe tourne sans rien changer. |
| R11 alcôves sans source | **tenu** | Lampes chaudes visibles et ambrées ; les verrières et la brèche n'ont qu'un appoint froid. |
| R20 jambes du héros | **tenu dans l'aperçu** | Pieds contre sol : nord 38/36 → 40/31, sud 41/29 → 52/24, est 66/43 → 88/27, ouest 51/28 → 53/25. Le nord reste le plus juste. |

## Le sol sombre fait-il perdre autre chose ?
- Héros, ombre portée et zones de danger : non, ils ressortent mieux. Les zones sont mes disques, pas les vrais effets du jeu.
- Matière : le détail fin du sol baisse de 45 % à l'est (9,2 → 5,1) et de 8 à 21 % ailleurs. Dalles et fissures restent lisibles ; l'effet mouillé face à la lune a presque disparu.
- Sol à 33-44 selon la vue, contre environ 64 sur la planche d'ambiance : ne pas descendre plus bas.
- Objets au sol : non testés.

## Défauts nouveaux
- **R49 [P2][certain] L'aperçu et les tests du cloud utilisent la mauvaise lune.** L'auteur juge le côté sud sur une image trop claire. Preuve : `moon_yaw_deg` est passé dans `kit`, mais `unreal/tools/cloud-tests/modules/fonderie.fixture.sh:39` le lit encore à la racine : lune à 35° au lieu de 75°. L'aperçu pose 6 appoints de cour, le jeu 3. Mur sud à 54 sur l'image publiée, 39 avec les lampes du jeu ; les verrières y sont bien plus ternes. Le jeu lui-même est juste. Correction attendue : lire `["kit"]`, refaire les images. Critère de réussite : 3 appoints, et un test qui l'exige (l'actuel accepte « au moins 3 »). Avec la bonne lune, les 4 tests restent verts.
- **R50 [P2][certain dans l'aperçu, déjà présent avant] Vers l'ouest, Tank et Faucheur ont la valeur du fond.** Tank 1,25 → 1,24:1, Faucheur 1,01 → 1,08:1 ; même chose au sud-ouest (1,38 et 1,25:1). La contre-lumière vient de l'ouest et n'éclaire que leur dos. Le Tank tombe devant les gravats gris de la brèche. Remettre les reflets de lune à 0,46 n'y change rien (1,29 et 1,05:1). Correction attendue : liseré propre aux ennemis, ou brèche assombrie. Critère de réussite : au moins 1,5:1 dans les quatre directions.
- **R51 [P3][certain dans le code] Le PvP reçoit les réglages du kit.** Preuve : `BSPvpArenaActor.cpp:116` et `:130`. Sans kit, il garde les feux faibles du nouveau décor (2,8 au lieu de 12). Avec kit, `door_color` remplace la teinte calmée de la porte (`#6A5A4A`) et le nouveau soleil orange n'est pas atténué. Correction attendue : passer les valeurs de repli et respecter `decor_tame`. Critère de réussite : porte sourde en PvP, image inchangée sans kit.
- **R52 [P3][certain dans l'aperçu] Les verrières ressemblent à du carrelage.** Carreaux gris unis et opaques, trous en damier, ni plomb ni transparence. Correction attendue : dégradé de lune, carreaux moins réguliers. Critère de réussite : lues comme du verre à 20 m.
- **R53 [P1][probable, antérieur à cette PR] Sol trop petit en PvP avec le kit.** Le sol du kit fait 64 m de côté, posé sans agrandissement (`BSFonderieKit.cpp:160`), alors que la cour PvP en fait 80. Il manquerait 8 m de sol tout autour, jusque sous une partie des Fanaux (à 31,8 m). À vérifier dans le moteur. Critère de réussite : sol visible jusqu'aux murs.

## Solidité
- Collisions, passages, apparitions : `BuildCollisions` et les données n'ont pas changé ; tout nouveau module est sans collision et hors navigation. Aucun n'entre dans la cour (test vert).
- Porte : les ferrures suivent les battants. J'ai rendu la porte bombée aux deux stades de l'arrivée du boss : pas de percée choquante.
- Module manquant : tout le décor de repli, avec une erreur au journal. Un PC avec l'ancien kit de 40 modules retombe donc sur l'ancien décor jusqu'à `matin.ps1 -Retour` ; sans cette option, le résumé ne le dit pas, seul le journal d'erreurs.
- Triangles : uniques 426 734 → 500 572 (+17 %) ; posés 1 865 760 → 1 811 814 (−3 %). Modules 40 → 49, matières 45 → 53, sections de matière 156 → 193 (+24 %). Lumières en jeu : 57 → 53, toujours 9 avec ombre.
- Contrôles : `run.sh fonderie` 4/4, `pvp` 52/52, `match_deroule` 10/10, `arrivee_boss` 8/8 ; `check-engine.sh` 464 fichiers, 0 erreur ; `check_fonderie.py` 0 erreur, 31 nœuds HLSL compilés. Le module de test « arena » n'existe pas : `BSArenaTest.cpp` ne tourne que sur le PC.

## Non vérifié
Rendu réel d'Unreal, Lumen, grain, images par seconde, mouvement, vrais télégraphes, interface, objets au sol, foule de 60 ennemis, animation réelle de la porte, PowerShell. Les personnages de l'aperçu ont leurs matières d'origine : leur lisibilité est sans doute flattée. La contre-lumière de 12 lux, plus de quatre fois la lune, peut les faire paraître collés sur le décor : à regarder d'abord sur le PC.

## Ce qui est déjà bon
La porte du boss devient la pièce forte du nord, la brèche donne enfin un visage à l'ouest, et le combat face à la lune est réglé.
