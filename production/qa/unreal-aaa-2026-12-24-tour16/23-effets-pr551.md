# PR 551 : effets visuels, relecture (tête 6dd1d793, base bbbc8a781)

**Verdict : fusion conseillée.** Aucun défaut bloquant, aucune régression nette. Trois points restent partiels (V69, V79, V63), V30 ne change pas.

Méthode : code lu en entier, scènes rendues par l'outil d'aperçu, 960 × 540, caméra de jeu (sauf mention). **Rien vu dans Unreal : notes plafonnées à 7.** Images et scripts : `SP/fx551`. Tests : aaa 16/16, vfx 34/34, scene 13/13.

## Suivi
| Id | État | Preuve |
|---|---|---|
| V69 | **partiel : 2 images sur 60 encore au-dessus du seuil** | Scène du contrôle t13 retrouvée (`q/t15fx/src/dense.inc`, `f_foule_tout`), 0,4 à 0,9 s, une image sur 60 par seconde : pic **2945 → 2666**, au-dessus de 2500 à 0,600 s (2666) et 0,617 s (2512) ; avant, 4 images. À outil d'aperçu égal, le passage de 30 à 20 % ne donne que 2738 → 2666 (−3 %) ; le reste vient de l'outil, modifié dans la même PR (`Cover > 0.2`). Scène de l'auteur : 968 → 795 ; `foule_coup_du_tank` 2003 → 1627. Le blanc restant est à l'impact du héros, loin du Tank : ce réglage ne peut pas l'atteindre. |
| V69, ressenti | bon | Tank au corps à corps : à 0,05, 0,12 et 0,26 s, lame, éclats et étincelles restent visibles ; pas d'extinction. L'entrée dure 0,05 s, la sortie 0,25 s (`BSVfxTypes.cpp:260`). |
| V79 | **partiel : le bleu ne passe pas** | Disque de 2,5 m seul, sol de jour, 6,5, 11 et 15 m, 88 % de l'annonce. Écart de couleur médian avec le sol (ΔE), sans → avec le profil : rouge 20 → 55-57, orange 18-20 → 59-62, vert 57-59 → 82-84, violet 20-22 → 45-49, **bleu 12 → 17-18** (12 à 15 % de l'annonce). Rouge et orange : ΔE 37 à 41 entre eux, teintes 6° et 37°, pas de confusion. Violet et bleu : 49 à 52. |
| V79, branchement | tenu dans le code | `SetDay` est appelé dans le `BeginPlay` des deux arènes. L'invité (`BSNetGuestGameMode.cpp:84`) et l'Entraînement construisent les mêmes acteurs ; toutes les zones M_DangerZone passent par `BSAaaZoneDecal::Apply`. Radôme en jour, Fonderie et Cour de nuit inchangées. |
| V30 | **non tenu, assumé (FX-112)** | Aucun changement de forme dans la PR : disque et couronne restent des formes complètes. De jour, la couronne est bien lisible, centre sûr net. À juger en jeu. |
| V63 | **partiel : aucune mesure en ms** | Triangles au pic, même mesure que les tours passés : onde de boss 3714 → **2486**, disque de Brèche 1932 → 1204, onde de Brèche 1374 → 778, Tank 1016 → 792, disque de boss 876 → 774. Image comparée avec et sans faces cachées : pas de trou, seuls des pixels de couture changent (726 au plus, artefact de l'outil). Pas d'ombre portée, donc pas d'effet de bord. La mesure Unreal à 60 ennemis reste à faire. |
| V85 | tenu | Caméra derrière le héros, seul, en foule et de jour : trois hauts jets, braises et langues au sol visibles 0,1 à 0,5 s ; le héros n'est jamais couvert. À côté d'une zone bleue de foudre, le cyan pâle et vertical ne se confond pas. Joué chez l'hôte et chez l'invité. |
| V86 | tenu, avec un reste (V93) | Placement, bornes et fondu identiques à `number_layout.gd`. Simulation, 5 cibles dans 400 px, 3 vagues de coups, 400 tirages : chiffre opaque sur le héros 4,8 → **0,1 %**, recouvrement de plus d'un quart 28 → **10 %**. Plafond de 6 chiffres comme Godot, total fusionné exact. Coût : 6 chiffres au plus, négligeable. « Fusionnent plus longtemps » (FX-106) est sans effet : `stack_merge_s` et `merge_max_s` valent déjà 0,6 s, au-dessus des 0,5 s ; même chose dans Godot, et le test met `StackMergeS` à 0. |
| V87 | tenu | `Register` rend 1 et n'ajoute rien pour les priorités 0 et 1, comme `readability_model.gd`. Voir V94. |
| V88 | tenu | À taille égale, largeur visible ×1,2 à 1,7 (métal), ×1,5 à 2,0 (chair), ×1,45 à 1,8 (pierre) ; surface ×1,7 à 3,2. Une Élite n'est plus fondue dans une autre mort. |

## Nouveaux écarts
- [P2][probable] **V92 — De jour, une zone bleue se fond dans le sol bleuté** — au soleil, le joueur voit mal une zone de foudre à 11-15 m ; elle ressemble à une dalle un peu plus vive. Preuve : ΔE médian 12 à 18 contre 45 à 84 pour les autres couleurs, écart de clarté de 3 à 6 seulement ; image `SP/fx551/jour.png` et `zones-au-soleil.png` de l'auteur. Le sol de l'aperçu est approché, à confirmer dans la Cour de jour. Correction attendue : pour les teintes proches du sol, pigment plus sombre et plus saturé ou bord foncé (`ZONE_PAINT`, `ZONE_COVER`). Critère de réussite : ΔE médian de 25 au moins pour les cinq couleurs, à 15 m, dès 30 % de l'annonce.
- [P3][certain] **V93 — Un chiffre qui grossit recouvre son voisin** — en mêlée serrée, un total qui passe à trois chiffres ou devient critique déborde sur le chiffre d'à côté. Preuve : `FBSDamageNumbers::Arrange` ne place qu'à la naissance (`bPlaced`) ; 10 % des chiffres recouverts de plus d'un quart dans ma simulation. Godot place aussi une seule fois. Correction attendue : réserver à la naissance la largeur d'un total à trois chiffres, ou replacer en douceur après une fusion. Critère de réussite : moins de 3 % dans la même simulation.
- [P3][probable] **V94 — Le tri des effets en surcharge ne se déclenche presque plus** — en grosse mêlée, l'ambiance ne baisse plus et rien n'allège l'écran. Preuve : l'éclat de chaque coup est joué en priorité 1 (`BSAaaWorldHits.cpp`, `HeroStruck`), hors budget depuis cette PR ; Godot compte impact, entaille et chiffre en priorité 3 (`feedback_service.gd:284, 327, 753`). À 15 coups par seconde, j'estime la charge des coups à environ 2 à 6, contre environ 17 dans Godot, pour un seuil de 60. Correction attendue : jouer les coups ordinaires en priorité 3 et compter les chiffres. Critère de réussite : même charge que Godot, à 20 % près, sur une même suite de coups.
- [P3][certain] **V95 — Plusieurs niveaux d'un coup : le même effet empilé brûle en blanc** — la colonne cyan devient un aplat blanc. Preuve : `BSRunProgression.cpp:190` émet un signal par niveau, `ABSAaaWorld::OnLevel` rejoue la même recette aux mêmes places ; trois niveaux : 8441 pixels brûlés à 0,3 s contre 363 pour un seul. Godot empile aussi. Correction attendue : un seul effet par image, un peu plus ample. Critère de réussite : moins de 2500 pixels pour trois niveaux.
- [P3][certain] **V96 — En coop, l'invité ne voit pas ses alliés monter de niveau** — l'hôte voit la colonne sur tous les héros, l'invité seulement sur le sien. Preuve : `OnLevel` prend `HeroOf(Slot)` pour tous les joueurs ; `BSNetGuestWorld.cpp:614-618` n'appelle `LevelUp` que pour le héros local. Godot : non comparé. Correction attendue : rejouer l'effet sur le corps répliqué quand le niveau d'un allié monte, atténué. Critère de réussite : à deux, chaque poste voit les deux effets.

## Notes
## Foule et coup du Tank : 7/10 (aperçu hors moteur)
Le Tank domine, les effets du héros restent vivants. Seuil manqué de peu, deux images, dans une seule des deux scènes.
## Zones de danger : 6,5/10 (aperçu hors moteur)
Grand progrès de jour pour quatre couleurs sur cinq ; le bleu reste faible (V92). Contours inchangés (V30).
## Montée de niveau : 7/10 (aperçu hors moteur)
Lisible, héros dégagé, aucun cercle plat.
## Chiffres de dégâts : 7/10 (lu dans le code et simulé)
Fidèle à Godot ; reste V93.
## Mort d'Élite : 7/10 (aperçu hors moteur)
Ampleur propre, visible sur les trois matières.
## Coût des pierres : 7/10 (mesuré hors moteur)
De 12 à 43 % de triangles en moins, image inchangée. Images par seconde inconnues.

## Non vérifié
Rendu, exposition et images par seconde dans Unreal ; coop en jeu ; vraie couleur du sol de la Cour de jour. Le profil de jour n'agit qu'après avoir relancé `setup_play_materials.py` sur le PC.
