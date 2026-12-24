# Contrôle des effets, tour 9 (PR 526, commit 7e50dad6)

Rien n'a tourné dans Unreal. Les images sont un rendu approché, donc aucune note ne dépasse 7/10. Les chemins partent de `unreal/BestSlayer/Source/BestSlayer/`.

**Fusion : bloquée par un seul point, V40** (l'onde de choc des boss a maintenant de larges trous alors qu'elle blesse partout). C'est un recul causé par cette PR, à corriger dans une ligne ou deux. Le reste peut suivre après.

## Ce que j'ai vérifié
- Tests : aaa 14/14, vfx 22/22, match_effets 5/5, combat 45/45. `check-engine.sh` : 352 fichiers, 0 erreur, 0 alerte.
- J'ai refait les 36 planches : elles sont identiques, au pixel près, à celles livrées dans `tour5`. Elles viennent donc bien de ce code.
- J'ai mesuré l'onde des boss (60 ondes, 3 rayons, 2 boss) avant et après la PR, et le coût de la Faille.
- Pas mesuré : la part de sol nu sous la flaque, le vrai coût dans Unreal, le rendu réel.

## Verdict par numéro

| N° | Verdict | Preuve et ce qu'on voit |
|---|---|---|
| V37 parade | **tenu** | `Private/Enemies/BSEnemyTypes.cpp:148-156` note la parade avant le coup ; lue par `Vfx/BSAaaWorldHits.cpp:545,577-579`, `BSCombatFx.cpp:308,310`, `BSMatchFx.cpp:153`. L'ordre tient pour les 4 héros, même avec deux Tanks. Aucune planche ne montre deux parades. |
| V36 flaque | **tenu** | `BSMatchBody.cpp:465-483` garde la flaque tant qu'elle blesse, puis `:524-537` la sèche en 0,7 s. Image : pleine, puis trouée seulement à la fin. |
| V38 taille du héros | **tenu** | `BSRosterPresenter.cpp:464` utilise la taille de base (`BSAaaWorldHits.cpp:279-288`), plus la taille écrasée. |
| V35 coups d'objets | **tenu** | `BSMatchHeroRig.cpp:562` puis `BSAaaWorldHits.cpp:553` : éclat acier. Il reste la lumière (V43). |
| V39 aimant | **tenu** | Traits cuivre et orange, plus de blanc pur. |
| V33 chaîne et masse | **tenu** | `BSAaaWorld.cpp:716-717` : les têtes chauffent nettement. Plus orange que rouge. |
| V29 mêlée à dix | **tenu** | La planche existe. On lit les ennemis et la zone, mais l'éclat final blanc-turquoise cache trois cibles. Il n'y a ni tireurs, ni orbes, ni objets. |
| E19 Faille de partie | **tenu** | `BSMatchDirector.cpp:1210` → `BSMatchMarker.cpp:411-462` → `BSVfxWorld.cpp:1454` → `BSAaaRift::Draw`. Haute, violette, rien de plat au sol. Reste V41. |
| V04 Brèche | **partiel** | La ligne de pierres est belle, la garde est violette. `breche_swing`, `breche_ram`, `breche_leap_coup` et `breche_citadel` restent des feuilles lisses couleur crème. |
| V19 blancs des objets | **partiel** | Foudre bleue et plaques solides : bien. `objet_second_souffle`, `objet_arme`, `objet_egide_brisee`, `objet_riposte_tenue` restent presque blancs. |
| V22 foule | **partiel** | Plus de croissants, mais 20 à 25 gouttes crème qui ressemblent à des têtards. Ce n'est pas beau. |
| V30 et B03 bords de zone | **partiel** | Le bord déborde de 2 à 26 cm vers l'extérieur, les dégâts ne changent pas. Depuis la caméra de jeu, on lit encore un disque plein et un anneau. |
| C07 poids du héros | **partiel** | Bon pour Fantassin, Demain-9 et Brèche (`BSAaaWorldHits.cpp:672-693, 746-753, 782-789`). Sévère n'a que l'élan (`:717`), et ni son ultime (`:721-725`) ni celui de Demain-9 n'écrasent le corps. Aucune image ne le montre. |
| V15 orbe | **partiel** | Très lisible de loin (`BSAaaFlip.h:136`, `BSAaaWorldHits.cpp:835`), zone de coup inchangée. Mais l'orbe ne semble plus approcher (V42). |

Aucun numéro n'est resté ouvert.

## Combat et héros : 6/10 (aperçu hors moteur)
Les règles sont enfin justes : parade, taille, couleur. L'image reste trop claire dans les gros coups, et Brèche garde des lames lisses.

- [P3][certain] **V43 — La lumière d'un coup d'objet garde la couleur du héros.** Le joueur voit un éclat acier avec une lueur turquoise autour. Preuve : `Vfx/BSMatchFx.cpp:148-157` ne regarde pas `bItem`. Correction attendue : y prendre la teinte acier. Critère de réussite : éclat et lumière de la même couleur pour un coup d'objet.
- [P3][probable] **V44 — L'arme pâlit au mauvais moment.** Près d'une zone, la lame perd jusqu'à 45 % de largeur et la moitié de son opacité (`Vfx/BSVfxSim.cpp:1316-1353`). Mais le cône du Tank ne compte pas, et un long couloir est mesuré comme un grand disque (`Vfx/BSAaaWorldHits.cpp:382-397`). L'épée peut donc rester pâle loin du danger. Correction attendue : distance à la vraie forme, et cône du Tank inclus. Critère de réussite : à 3 m sur le côté d'un couloir, la lame est normale ; dans le cône du Tank, elle pâlit.

## Zones de danger : 6/10 (aperçu hors moteur)
La flaque dit la vérité et les couleurs sont claires. Les formes restent trop géométriques.

- [P2][certain] **V42 — L'orbe ne semble pas approcher entre 13 m et 7 m.** Sa taille grandit exactement comme la distance, donc elle garde la même taille à l'écran. Le joueur juge mal le moment d'esquiver. Preuve : `Public/Vfx/BSAaaFlip.h:136` ; les 4 images de `orbe_en_vol` ont la même taille. Correction attendue : grossir moins vite que la distance. Critère de réussite : taille à l'écran en hausse d'au moins 30 % entre 13 m et 7 m.

## Boss : 5/10 (aperçu hors moteur)
Poussière et gros blocs donnent du poids, la chaîne et l'aimant sont meilleurs. Mais l'onde de choc a reculé.

- [P1][certain] **V40 — L'onde de choc montre des passages qui n'existent pas.** Le joueur voit des cailloux épars, se place dans un trou et prend le coup.
  - Preuve, code : `Vfx/BSVfxSim.cpp:1498` retire maintenant 42 % des gravats bas (4 % avant). Les dégâts couvrent tout l'anneau : `Bosses/BSBossLogic.cpp:25-28`, appelé par `BSBossBase.cpp:721-775`.
  - Preuve, mesure : le plus grand trou passe de 49-71 cm à 129-187 cm en moyenne (jusqu'à 378 cm). Les ondes avec un trou de plus de 90 cm passent de 0-11 sur 60 à 52-60 sur 60.
  - Preuve, image : `t9-effets-onde-trouee.png`, à côté de ce rapport. Il y a une poussière basse dans les trous, mais elle est trop légère pour dire « danger ».
  - Même changement, autre souci : pour une crête demandée de 45 cm, la plus haute pierre atteint 123 à 128 cm (67 à 89 avant). L'onde se saute à 60 cm de haut dans les données, et le héros peut donc traverser des pierres de plus d'un mètre.
  - Correction attendue : garder des gravats bas et irréguliers, mais continus, et limiter les pierres hautes. Critère de réussite : aucun trou de plus de 80 cm sur 60 ondes, et aucune pierre plus haute qu'avant la PR.
- [P3][probable] **V45 — Les coups physiques de boss brûlent en orange.** `boss_disc`, `boss_sector` et `boss_rect` lancent des flammes orange, la couleur du feu. Correction attendue : braises rouges, sauf pour une vraie attaque de feu. Critère de réussite : on distingue un choc d'un jet de feu sur image fixe.

## Objets : 5,5/10 (aperçu hors moteur)
La foudre et les plaques sont réussies. Quatre effets restent presque blancs, `objet_foule` n'est pas beau et `objet_danse` garde de grands croissants pâles. Pas de nouveau défaut : ce sont V19 et V22.

## Faille de partie : 6,5/10 (aperçu hors moteur)
C'est la plus belle image du lot : on comprend tout de suite que c'est une Faille. Elle ressemble encore à un portail ovale classique plutôt qu'à une déchirure, et le bas est coupé droit au sol.

Points vérifiés : tourner vers le joueur ne gêne pas l'interaction, qui dépend seulement de la distance (`BSMatchRun.cpp:369,387`), et le repère n'a pas de collision. Coût du calcul, sur cette machine : 0,10 à 0,14 ms par image, 3 339 sommets lumineux et 576 de poussière. C'est acceptable, mais payé aussi quand on ne la regarde pas.

- [P2][certain] **V41 — Au tutoriel, la Faille est petite et ses pierres sont restées grandes.** Le joueur voit des pierres écartées du bord et un rayon qui flotte environ 2 m au-dessus. Preuve : taille 0,6 donnée par `Tutorial/BSTutorialStage.cpp:151`, suivie par la déchirure (`BSMatchMarker.cpp:458`) mais pas par les pierres ni le rayon (`:414`). Correction attendue : appliquer la même taille à tout. Critère de réussite : à 0,6, le rayon part du sommet et les pierres touchent le bord.
- [P3][certain] **V46 — La planche ne montre pas la Faille entière.** Il manque les pierres, le rayon et la lumière, donc V41 ne pouvait pas se voir. Critère de réussite : une planche complète à taille 1 et à taille 0,6.

## Ce qui est déjà bon
- La parade du Tank, la flaque et la taille du héros sont corrigées à la source.
- La ligne de pierres de Brèche, la foudre bleue et les plaques des objets.
- La limite de flashs pour les joueurs sensibles est maintenant partagée par tous les effets.
