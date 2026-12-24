# PR 536 — effets, relecture (tête 08724320, base 0e5d31a5)

Aperçus logiciels rendus avant et après (8 + 28 planches), 12 scènes en plus depuis la caméra de jeu (bras 3,9 m, épaule 1,1 m, 102°), dont une foule chargée. **Rien vu dans Unreal : notes plafonnées à 7.** Images : `t13-effets.jpg` (gauche : base, droite : PR).

**Verdict : fusion conseillée.** Aucun défaut bloquant. Aucune zone de danger fausse trouvée. Aucune régression de règle.

## Foule : 6/10 (aperçu hors moteur)
Scène : 14 ennemis, 3 héros, un boss, zones rouge, orange, bleue et verte, 5 objets, 2 morts, un coup de Tank. Le héros et les quatre annonces restent lisibles. Au plus fort, les pixels brûlés baissent de 24 % (6471 → 4891), mais l'amas central cache encore le coup du Tank.

## Combat des héros : 6,5/10 (aperçu hors moteur)
La baisse près d'un danger ne rend pas les coups mous : entaille, gerbe et taillade restent nettes. Les étoiles blanches de Brèche et de Demain-9 demeurent.

## Zones de danger : 6,5/10 (aperçu hors moteur + mesure)
Bord exact conservé. Le changement au moment du coup est réel, mais presque invisible depuis la caméra de jeu.

## Boss : 6,5/10 (aperçu hors moteur)
Limaille enfin sombre, onde 41 % moins lourde, aspect inchangé à l'œil.

## Objets : 6,5/10 (aperçu hors moteur)
Les étoiles blanches ont disparu. L'acier bleui se rapproche trop de la foudre.

## Suivi
| Id | État | Preuve |
|---|---|---|
| V19 | tenu | Les cinq objets cités ne sont plus blancs (image n° 4, planche vfx 02). Réserves : V68 ; `skill_nova` et `whirl_cleave` gardent des éclats presque blancs (planches vfx 02 et 05). |
| V22 | partiel | Étincelles teintées dès la naissance. Restent l'amas du coup final en mêlée (aaa planche 04, case 3) et les étoiles blanches de l'onde de Brèche et de l'ultime de Demain-9 (`Flare(..., R.Core, ...)`). |
| V30 = B03 | partiel | Moyenne de 24 graines, à 97 % de l'annonce, disque rouge de 3 m : surface allumée 75 → 70 %, tour allumé 79 → 69 %, plus long arc éteint 13 → 19°. À 93 % : surface 75 → 60 %. Couronne encore perçue pleine (image n° 3). |
| V63 | partiel | Triangles au pic (ma mesure) : onde de boss 6066 → 3594, disque de boss 1260 → 892, Tank 1620 → 1140, onde de Brèche 1422 → 1374, disque de Brèche 2358 → 2182 (moins 7 %, FX-78 annonce 1838). Le critère, une mesure dans Unreal avec 60 ennemis, reste à faire. |
| V64 | tenu | Limaille gris sombre, plus de rose (aaa planche 07). À confirmer dans Unreal. |
| V65 | tenu | Débord maximal, pointe comprise : Tank 29 → 7 cm, onde de Brèche 42 → 9, disque de Brèche 45 → 13, poussée 28 → 7, ultime de Demain-9 69 → 0. Les pierres atteignent toujours le bord. |
| V66 | tenu dans le code | `BSAaaZoneDecal.cpp:34`. Disque rouge, lumière moyenne entre 88 et 97 % : multipliée par 7,4 sans l'option, par 1,8 avec. |
| V67 | tenu | Clés `leap_*` inutiles retirées, commentaires remis en place. Une phrase périmée ailleurs : voir V68. |

## Nouveaux défauts
- [P2][certain pour la mesure, probable pour la confusion] **V68 — Les objets prennent la teinte de la foudre** — le joueur voit des éclats bleus autour de lui et peut croire à un danger de foudre. Preuve : à l'écran, teinte médiane 210-212° pour les objets contre 207-208° pour la zone bleue ; saturation des objets passée de 0,17 à 0,32 (zone : 0,62). Image n° 4 ; `vfx.json` `items.look` : `dash_strike` #5f86c0, `skill_empower` et `hurt_recharge` #6285b0. Contredit la note du même bloc (`_doc` : « ni bleu de la foudre », « bronze = compétence prête »). Godot : non comparé ; la règle vient de l'art bible, section 4. Correction attendue : acier plus gris ou plus vert, saturation sous 0,2, assombri plutôt que bleui ; corriger la note. Critère de réussite : écart de teinte de 25° au moins, ou saturation affichée sous 0,2, sans retour au blanc.
- [P2][certain] **V69 — En foule, le coup du Tank disparaît sous l'amas des coups du héros** — on ne voit pas d'où vient le coup. Défaut déjà présent, réduit par la PR. Preuve : image n° 1, coup final + critiques + objets + onde de Sévère, 0,2 s après le coup du Tank. Godot : non comparé. Correction attendue : plafonner la lumière cumulée des impacts au même endroit, ou afficher les deux côtés rouges du Tank par-dessus. Critère de réussite : les deux côtés du cône lisibles dans cette scène, moins de 2500 pixels brûlés en 960 × 540.
- [P3][certain] **V70 — La baisse « de 40 % » vaut 64 % pour les éclairs, et touche aussi les ennemis** — un impact ennemi ou un signal « charge prête » faiblit aussi quand un autre danger est annoncé. Preuve : `BSVfxSim.cpp`, `BuildParticles` : `Hush` multiplie la longueur ET l'intensité ; lumière totale mesurée 241 → 87. Aucune distinction ami / ennemi. FX-80 annonce 40 %, pour les coups du héros. Godot : non comparé. Correction attendue : appliquer `Hush` une seule fois, l'épargner aux effets ennemis et aux signaux de charge. Critère de réussite : 145 environ au lieu de 87 ; éclair du Tank inchangé.
- [P3][certain pour le seuil, probable pour la gêne] **V71 — La pierre allégée change d'un coup, sans fondu, encore assez grande** — une pierre de 60 cm bascule vers 7,8 m, à 60 pixels de haut en 1080p ; les dalles d'une onde de boss basculent quand elle approche. Preuve : `SeenSmall`, seuil unique à 13 fois la taille ; image comparée avec et sans allègement : onde de boss, jusqu'à 2655 pixels nettement différents. La silhouette générale tient et je n'ai pas vu de gêne sur image fixe. Godot : sans objet. Correction attendue : seuil à 20 fois, ou choix figé à la naissance de la pierre. Critère de réussite : aucun saut visible en jeu, caméra en mouvement.

## Ce qui est déjà bon
- Débords au sol réglés, avec un test qui mesure la pointe.
- Héros et annonces lisibles dans la foule ; tour de zone visible (lumière ou noircissement) à 95 % ou plus au moment du coup.
- Aucun croissant ajouté, ni disque uni, ni foudre en racine au sol. Budget de pierres ennemies toujours protégé.

## Tests
aaa 14/14, vfx 28/28, match_effets 5/5, match 34/34, combat 45/45, breche 38/38. `check-engine.sh` : 417 fichiers, 0 erreur, 0 alerte. Ce contrôle utilise des en-têtes factices, pas une compilation Unreal. Aucun test ne couvre V68 à V71.

## Limites
Rendu approché : ni exposition, ni flou lumineux, ni ombres d'Unreal. Aucune fréquence d'images. Fluidité des bascules jugée sur images fixes. Le souffle réduit n'agit qu'une fois `M_DangerZone` régénéré par `setup_play_materials.py`.
