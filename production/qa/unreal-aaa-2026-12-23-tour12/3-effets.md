# PR 531 — effets, relecture (tête 275b6f46, base 8ae5c776)

Aperçus logiciels rendus avant et après (8 + 28 planches), mesures sur la simulation, code lu. **Rien vu dans Unreal : notes plafonnées à 7.** Images : `t12-effets.jpg` (haut : avant, bas : PR).

**Verdict : BLOQUANT — V61.** Régression certaine de couleur sur une attaque de feu, correctif court. Aucune zone de danger fausse trouvée. V62 est aussi une régression, à corriger dans la même passe si possible.

## Combat des héros : 6,5/10 (aperçu hors moteur)
Brèche passe enfin à la pierre taillée. Restent les grands croissants lisses (montante, Sévère) et le blanc de Demain-9.

## Zones de danger : 6,5/10 (aperçu hors moteur)
Fissures en éventail et souffle avant le coup : net progrès. Au moment du coup, disque et couronne se relisent pleins.

## Boss : 6/10 (aperçu hors moteur + code)
Onde continue et coulée fidèle, mais le feu de la Fonte devient rouge.

## Objets : 6/10 (aperçu hors moteur)
Les « têtards » ont disparu ; plusieurs objets restent des éclats blancs.

## Foule : 5,5/10 (aperçu hors moteur + mesure)
Héros et annonces restent lisibles, mais le budget de pierres efface le coup du Tank.

## Suivi
| Id | État | Preuve |
|---|---|---|
| V04 | tenu | `breche_swing`, `_ram`, `_citadel`, `_wave`, `_disc` en pierre et améthyste, plus de feuille crème (planches 19-21). Réserve : au swing, pierres flottantes en arche. |
| V19 | partiel | Égide bleue, soin et souffle jade. Encore presque blancs : `objet_foule`, `objet_eclats`, `objet_arme`, `objet_charges`, `frappe_armee`. |
| V22 | partiel | Plus de gouttes ni de gros croissants ; cinq étoiles blanches et leurs aiguilles restent (planche 02). |
| V30 = B03 | partiel | Intérieur et bord cassés ; disque et anneau complets au dernier instant (`aaa/planche_00`, case 3). |
| C07 | tenu dans le code, jamais montré | `BSAaaWorldHits.cpp:736-790` : ultimes de Sévère et Demain-9. Aucune image. |
| V43 | tenu | `BSMatchFx.cpp:~150` : acier pour un coup d'objet. |
| V44 | tenu | `BSAaaWorldHits.cpp:384-405`, forme réelle de la zone et cône du Tank ; test vert. |
| V45 | tenu, trop large | Chocs physiques rouges, mais emporte la Fonte : V61. |
| V46 | tenu | `faille_complete` et `faille_tutoriel` : pierres, rayon, lumière (planche 26). |
| V47 | tenu | Demi-largeur dessinée 92-107 cm pour 90 cm brûlants (75-100 avant). |

## Défauts
- [P2][certain][BLOQUANT] **V61 — Les trois ondes de feu de la Fonte sont rouges** — le joueur voit une annonce orange puis un choc rouge de mêlée. Preuve : `t12-effets.jpg` n° 1 ; `StruckLook` (`BSVfxRecipes.cpp:221-235`) appliqué par `MakeWave` à la signature « ferraille » (`BSVfxWorld.cpp:542`), appelé par `BSRecycleur.cpp:297-298` ; annonce orange `:211-215`. La signature « fonte » de `feedback.json` n'est employée par personne. Même cause : le disque aux pieds du four du Contremaître (`BSContremaitre.cpp:183`) rougit alors que sa coulée reste orange. Contredit FX-44. Godot : `grand_recycleur.gd:135-143`, `Color(1.0, 0.54, 0.12), "fonte"`. Correction attendue : passer la signature par attaque (« fonte » pour `meltdown_wave` et `furnace`). Critère de réussite : planche `grand_recycleur` + Fonte orange, griffes et pilon rouges, test sur les deux.
- [P2][certain] **V62 — Les pierres du Tank s'effacent d'un coup en mêlée** — avec une annonce de foudre au sol, le disque de Brèche supprime tout le coup du Tank à mi-vie. Preuve : mesure 29 pierres → 0 (base : 21 → 21) ; image n° 2, case 2. Budget resté à 112 (`vfx.json`) alors que le disque passe de 28 à 86 pierres et la citadelle de 0 à 80 ; `AddKeepingOmens` retire la plus ancienne sans fondu (`BSVfxSim.cpp:89-115`). Les dégâts ne changent pas. Godot : non comparé. Correction attendue : protéger les pierres ennemies, évincer d'abord celles du héros, ou réduire Brèche. Critère de réussite : 29 pierres sur 29 dans ce cas, et dans le cas Citadelle + onde (133 demandées).
- [P2][certain] **V63 — Coût des pierres en hausse de 60 à 80 %, bien plus pour Brèche** — risque de ralentissement en foule. Preuve, triangles au pic : onde de boss 2490 → 4356, disque de boss 830 → 1350, disque de Brèche 520 → 2358, coup de Brèche 210 → 1548. Aucune mesure en ms. Correction attendue : bloc allégé au loin. Critère de réussite : mesure dans Unreal en foule de 60.
- [P3][probable] **V64 — Limaille de l'aimant rose pâle, pas acier sombre** — image n° 4 ; contredit FX-70. Teintes 0,05-0,15 (`BSAaaExtra.cpp:437`) : l'éclairage de l'aperçu peut y contribuer. Critère de réussite : gris sombre dans Unreal, tranche rouge près du noyau seulement.
- [P3][certain] **V65 — Débords résiduels au sol** — pierres du Tank jusqu'à 49 cm hors du cône (80 avant). Côté héros, éclats jusqu'à 58 cm hors de l'onde de Brèche (0 avant) et 117 cm hors de l'ultime de Demain-9 (32 avant), alors que FX-55 annonce le bord exact. Critère de réussite : 15 cm au plus, testé sur la pointe et pas seulement la base.
- [P3][probable] **V66 — Le souffle des zones ignore l'option photosensible** — baisse de 62 % puis embrasement (`setup_play_materials.py:293-297`), sans lien avec l'option ; un seul battement par zone, mais les zones se décalent en foule. Critère de réussite : amplitude réduite quand l'option est active.
- [P3][certain] **V67 — Commentaires et données périmés** — « secteur de boss » (FX-52, FX-72) ne sert qu'au Tank (`BSVfxRecipes.cpp:819-841`) ; `breche_moves.leap_height`, `width`, `thickness`… ne sont plus lus ; commentaires placés au-dessus de la mauvaise fonction (`BSAaaExtra.h`, `BSAaaZone.h`).

## Ce qui est déjà bon
- Onde de boss : trou médian 57-87 cm → 30-34 cm, hauteur à sauter inchangée.
- Citadelle de Brèche, coulée du four et Failles.
- Annonces feu et foudre toujours lisibles en mêlée ; ni disque uni ni foudre en racine au sol.

## Tests
aaa 14/14, vfx 24/24, match_effets 5/5, match, breche, severe, demain9 et combat (45/45) verts. `check-engine.sh` : 357 fichiers, 0 erreur, 0 alerte. Aucun test ne couvre V61 ni V62.

## Limites
Aperçu approché : ni flou lumineux, ni exposition, ni ombres d'Unreal. Pas de fréquence d'images. C07 et l'option photosensible lus dans le code seulement.

## Suite, tête 8379d02c (relue par le fil de contrôle)
- V61 tenu : onde de la Fonte et four en orange, griffes et pilon rouges ; image des deux ondes regardée.
- V62 tenu : une pierre du héros n'évince plus une pierre ennemie ; test avec disque, Citadelle et onde de Brèche.
- Tests vfx 26/26, aaa 14/14. Fusion conseillée ; conflit simple dans `unreal/DECISIONS.md`. Boss remontés à 6,5.
