# T15 — PvP « Débordement » (Unreal), PR 543, tête d641e8c0

## Verdict : fusion conseillée. Aucun défaut bloquant.

- À faire avant de fusionner : résoudre le conflit de `production/HANDOFF.md` avec la base actuelle, en gardant les deux entrées. C'est le seul conflit ; `DECISIONS.md` se fusionne seul.
- Les six écarts annoncés sont tenus dans le code. U62 et U64 restent à confirmer en jeu : rien n'a été vu dans Unreal.
- Deux défauts nouveaux, non bloquants : U77 (P2) et V80 (P3).
- Planche : `t15-pvp.jpg` (aperçus hors moteur).

| Bloc | Avant | Maintenant |
|---|---|---|
| Règles et équilibre | 7 | 7 |
| Héros et effets | 6,5 | 7 |
| HUD | 7 | 7 |
| Salon et fin | 6 | 7 |
| Bots | 6 | 6 |

Toutes les notes sont plafonnées à 7 : rien n'a été vu ni entendu dans le moteur.

## Les six écarts

Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/`, sauf mention contraire.

| Écart | État | Preuve |
|---|---|---|
| U62 contour d'équipe | Tenu dans le code et sur aperçu, à confirmer en jeu | `Private/PvP/BSPvpTeamOutline.cpp`, réglages `unreal/BestSlayer/Data/vfx_aaa.json > team_outline`. Jamais à travers un mur, coupé quand le héros est à terre, contour propre au héros local. Aperçu 1080p (30 monstres, 1 allié, 2 adversaires) : camps lus tout de suite en couleur. En gris, l'écart d'épaisseur est faible ; le losange, l'écusson et le nom font le travail. Le critère « quatre Fantassins et 30 monstres en capture » n'est pas vérifiable ici. |
| U64 scène de fin | Tenu dans le code, à confirmer en jeu | `BSPvpEndShow.cpp`, `BSPvpEndStage.cpp`, `Data/pvp_fin.json`. Victoire : vos deux héros de face, Fanal allumé. Défaite : Fanal éteint et tombé, adversaires de dos, vos héros au sol. Égalité : deux camps de profil. 0,6 s d'image nue, puis titre, puis tableau à 2,2 s. L'aperçu se comprend sans le titre, mais il montre des silhouettes, pas les vrais modèles ni les lumières. |
| E60 auteur du KO | Tenu | `FBSPvpKoCredit` (`Public/PvP/BSPvpDuelGuard.h`), lu en `BSPvpDirector.cpp:594`. Même règle que Godot (`src/gameplay/pvp/debordement_director.gd:585-594`). Test DuelAuteur vert. |
| H61 portée du duel | Tenu | `BSPvpDirector.cpp:615-625` : la limite de 14 m a disparu. Test PartieBreche : touches à plus de 40 m. |
| U65 vouvoiement et flèche | Tenu | `BSPvpCanvas.cpp:382+`, flèche `BSPvpHud.cpp:1249-1266`, mise à jour à chaque image, mouvement réduit respecté. Test vert. |
| V60 faille de Brèche | Tenu sur aperçu | `BSPvpFx.cpp:607+` : colonne de nuit, filets à la couleur de l'expéditeur, dalles de pierre ; lampe réduite à 0,4. Ne se lit plus comme un feu. |

## Règles et équilibre : 7/10 (lu dans le code)

Règles et valeurs d'équilibrage inchangées ; seules corrections de fond : l'auteur du KO et la portée du duel, toutes deux alignées sur Godot.
Tests PvP 57/57 et match 35/35 verts. Le ressenti d'une partie entière reste inconnu.

Aucun défaut nouveau.

## Héros et effets : 7/10 (aperçu hors moteur)

Le contour manquant était le principal trou de lisibilité ; il est comblé, et la faille a sa propre forme.
La note ne monte pas plus haut : matière du contour jamais compilée, et teinte adverse trop proche du feu.

- [P2][probable] U77. Contour adverse dans la teinte de l'orange du feu — près d'une explosion, de braises ou de l'aura du Sévère, le joueur perd l'indice de couleur « adversaire ». Preuve : `vfx_aaa.json > team_outline.enemy_tint` = `#D9742B` (teinte 25°, saturation 0,80), contre `#FF8A1F` réservé au feu (29°, 0,88) ; l'art bible §4 (l. 123-125) interdit de reprendre à la fois teinte et saturation d'une couleur réservée. ΔE2000 au feu : 17,9, contre 29,8 pour l'ambre du HUD `#E8A25A`. Atténué par le losange, le nom et l'épaisseur. Godot : le GDD PvP, D6 (l. 467-480), écartait déjà l'orange. Correction attendue : une teinte éloignée à la fois du feu et de l'or, mesurée ; l'ambre du HUD tel quel ne convient pas (ΔE 14,3 à l'or). Critère de réussite : ΔE supérieur à 25 envers le feu et l'or, et adversaire reconnu en moins d'une seconde sur une capture avec explosion, Sévère et butin.

Déjà bon : teintes allié et adversaire distinctes du rouge réservé ; aucun contour à travers les murs ; brouillard pris en compte.

## HUD : 7/10 (aperçu hors moteur)

Le vouvoiement est cohérent et la flèche d'alerte du Fanal donne enfin une direction. Les images 16:9 et 4:3 tiennent.
Reste à juger en jeu : la charge d'écran en pleine Brèche.

Aucun défaut nouveau.

## Salon et fin : 7/10 (aperçu hors moteur)

Victoire, défaite et égalité ont chacune leur image, et les boutons restent sourds jusqu'au tableau : plus de sortie par accident.
Salon inchangé, sauf le stick, qui doit revenir au neutre avant de naviguer.

- [P3][probable] V80. Restes d'attaque du Contremaître à l'écran de fin — si la partie finit pendant son crochet ou son tourbillon, une chaîne, un halo ou un rideau rouge peut flotter sans boss, au bord gauche du tableau. Preuve (lecture et calcul, non observé) : `ClearCourt` (`Private/PvP/BSPvpDirector.cpp:1115-1141`) cache le boss, déjà figé par sa dilatation de temps à 0 ; `StepForeman` (`BSAaaWorldBoss.cpp:169+`) et `BSDangerZoneDecals.cpp:102` ne testent pas s'il est caché. Godot : non comparé. Correction attendue : ignorer un boss caché, ou effacer ses effets dans `ClearCourt`. Critère de réussite : finir un match pendant un crochet puis pendant un tourbillon, et ne rien voir rester.

Déjà bon : attente de la chute du Fanal avant la scène ; mouvement réduit prévu ; la caméra de fin n'est pas reprise par celle du héros.

## Bots : 6/10 (lu dans le code)

Aucune ligne des bots ne change dans cette PR : la note ne bouge pas.
Leur comportement contre un humain n'a pas pu être jugé.

Aucun défaut nouveau.

## Solo et coop

Aucune régression trouvée à la lecture. Fichiers partagés touchés : `Private/Vfx/BSAaaHeroLook.cpp:301` et `Private/Vfx/BSAaaWorld.cpp:751` n'agissent que sur des acteurs cachés ; l'alias de `Data/presentation.json` fait aussi jouer le geste de victoire du Fantassin en solo, comme dans Godot.
Les tests réseau et coop n'ont pas été lancés.

## Vérifications faites

- Tests hors moteur, tous verts : pvp 57/57, match 35/35, menus 25/25, core 72/72, vfx 30/30, fin_partie 6/6, match_deroule 10/10, combat 45/45.
- `check-engine.sh` : 467 fichiers .cpp, 0 erreur. Ce n'est pas une vraie compilation.
- `check_materials.py` : 14 matières, 0 erreur, mais 59 nœuds HLSL **non compilés** (outil absent).
- Aperçus HUD, fin, salon et contour regardés.

## Non vérifié

- Rendu réel dans Unreal : éclat du contour, lumières de fin, vrais modèles, gestes, sens de chute.
- Compilation MSVC et compilation des matières ; tests qui demandent un monde Unreal (BSPvpWorldTest).
- Coût du contour plein écran (environ 27 lectures de texture par pixel).
- Sons, ressenti des bots, partie en ligne ou en coop.
- Suites non lancées : réseau/coop, severe, breche, demain9.

Note de méthode : aucun fichier, commit ni branche modifié. Pour tester la fusion, j'ai lancé `git merge-tree --write-tree`, qui dépose des objets temporaires dans la base git : c'est un écart à la consigne « aucune commande git qui écrit », sans effet sur les branches.
