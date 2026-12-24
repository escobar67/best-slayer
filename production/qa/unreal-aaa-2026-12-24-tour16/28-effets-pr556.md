# PR 556 : effets visuels, relecture (tête 6c73acad, base e021979f)

**Verdict : fusion conseillée.** V69, V92, V93, V94 et V95 tenus ; V96 partiel (un appel manque côté invité). Aucun défaut bloquant, deux nouveaux P3.

Méthode : diff lu en entier, scènes rendues par l'outil d'aperçu en 960 × 540, simulation des chiffres reprise de la relecture 551 sans changement. **Rien vu dans Unreal : notes plafonnées à 7.** Images et scripts : `SP/fx556`. Tests : aaa 17/17, vfx 35/35, scene 14/14.

## Suivi
| Id | État | Preuve |
|---|---|---|
| V92 (V98) | **tenu** | Bleu à 15 m sur le même sol bleuté que la 551, écart de couleur médian avec le sol (ΔE), avant → après : 12 → 34 à 15 % de l'annonce, 14 → **39** à 30 %, 17 → 36 à 88 % (seuil 25). Sur le sol gris de la nouvelle scène : 55 à 61. Teinte 211 à 220° : le bleu reste bleu. Rouge, orange, vert inchangés (41, 43, 81 à 30 %). Le violet se détache mieux du sol (38 → 50) mais se rapproche du bleu : voir V98. |
| V93 (V99) | **tenu** | 5 cibles dans 400 px, 400 tirages : recouvrement de plus d'un quart 10 → **1 %** (seuil 3), tout recouvrement 34 → 7 %, chiffre opaque sur le héros 0,1 → 0,0 %. Rançon : distance à la cible, voir V99. |
| V94 (K3) | **tenu, par calcul** | 15 coups par seconde : Godot 8,45, Unreal 8,45 (coups légers) à 9,05 (tous lourds), soit 0 à +7 % (seuil 20). Au palier le plus chargé, la densité reste à 0,5 : coups et étoiles restent nets (`f_dens_5` contre `f_dens_1` : 2746 contre 3195 pixels brûlés). **Correction de mon rapport 551 :** mon « environ 17 » pour Godot était trop haut, les étincelles du héros n'y sont pas comptées. |
| V95 (K4) | **tenu** | Trois niveaux d'un coup, 0,05 à 0,5 s : pic 8441 → **973** pixels brûlés (seuil 2500). Un seul niveau : 798. |
| V96 (K5) | **partiel, comme annoncé** | La fonction est prête ; l'effet allié est visible, plus petit, presque sans blanc. Aucun appel pour un allié chez l'invité. **Le niveau des alliés arrive déjà** : l'hôte l'envoie (`BSNetHostWorld.cpp:1495-1501`), l'invité le range (`BSNetGuestWorld.cpp:1662-1672`). Aucun nouveau message n'est donc nécessaire. Reste à faire à cet endroit : comparer l'ancien et le nouveau `M.Level` ; s'il monte, que l'ancien n'était pas 0, que `bLive` est vrai et que ce n'est pas le joueur local, appeler `LevelUp(GetHeroOf(Slot), écart)`. Repartir de 0 après une reconnexion ou une nouvelle partie, sinon l'effet part à tort. |
| V69 | **tenu** | Scène t13 `f_foule_tout`, 0,4 à 0,9 s : pic 2945 → 2666 (551) → **2323**, sous 2500 à toutes les images. Scène de l'auteur 795 → 525. L'outil n'y est pour rien : trois scènes témoins donnent exactement les chiffres de la 551. Tank au corps à corps : la lame garde sa couleur et sa force. Hors critère : `f_tireur_foule` reste à 3151, sans zone de danger annoncée. |

## Honnêteté de la mesure
Le sol de jour par défaut de l'aperçu passe du bleuté au gris (`SunFloor` 0.75), ce qui aide le bleu. L'ancien sol reste disponible (`bPale`), l'auteur montre les deux, et V92 tient sur l'ancien. `extract.py` ajoute seulement `Color` à ZONE_COVER, comme le matériau. Aucun autre changement de rendu. Non retrouvé : la source de la valeur « 85, 85, 87 » de la vraie Cour.

## Nouveaux écarts
- [P3][certain] **V98 — De jour, le violet glisse vers le bleu** — au soleil, une zone de Faille ressemble davantage à une zone de foudre. Preuve : `setup_play_materials.py:313, 327`, le terme `cold` teste `Color.z - Color.x`, que le violet dépasse aussi (environ 0,65) ; teinte du violet 267 → 253° à 30 % de l'annonce, ΔE violet-bleu 42 → 25 (49 → 35 à 88 %). Correction attendue : exclure le violet du terme, par exemple en tenant compte de `Color.y - Color.x`. Critère de réussite : ΔE violet-bleu de 40 au moins dès 30 % de l'annonce, bleu toujours à 25 au moins contre le sol.
- [P3][probable] **V99 — En mêlée serrée, un chiffre peut se lire sur la mauvaise cible** — les chiffres ne se recouvrent plus, mais s'éloignent. Preuve : même simulation, chiffre plus proche d'une autre cible que de la sienne 14 → 24 % (10 % sans placement) ; 26 % à plus de 90 px, contre 0, et 114 px au plus, contre 86 (`FBSDamageNumbers::Place`, bornes de 90 px de côté et 70 en haut, cumulables). Cas serré, à juger en jeu. Correction attendue : borner la distance totale à 90 px et préférer, à place égale, la plus proche de la cible. Critère de réussite : 15 % au plus sur la mauvaise cible, recouvrement de plus d'un quart toujours sous 3 %.

## Notes
- Foule et coup du Tank : 7/10. Seuil tenu, coups du héros vivants.
- Zones au soleil : 7/10. Les cinq couleurs se détachent du sol ; violet et bleu à séparer.
- Montée de niveau : 7/10. Trois niveaux lisibles, sans aplat blanc.
- Chiffres de dégâts : 7/10. Lisibles ; rattachement à la cible à surveiller.

## Non vérifié
Unreal, la coop à deux postes, la vraie couleur du sol de la Cour, le coût en ms. Le nouveau matériau de zone n'agit qu'après avoir relancé `setup_play_materials.py` sur le PC.

## Suite : PR 558 (`7be0d125`), V98 et V99 revérifiés avec les mêmes mesures

- **V98 tenu.** Écart violet-bleu de jour à 30 % de l'annonce : 25 → 42 à 45 ; à 88 % : 33 → 50 à 54. Teinte du violet 278 à 287° : toujours violet, pas rose. Les quatre autres couleurs ne bougent pas, le bleu garde 34 à 61 contre le sol.
- **V99 tenu.** Chiffres plus proches d'une autre cible 24 → 10 %, comme sans placement ; écart maximal 114 → 90 px ; recouvrement de plus d'un quart 1 %, chiffre opaque sur le héros 0,1 %.
- Tests aaa 17/17, vfx 35/35, scene 14/14. Fusion conseillée. Rien vu dans Unreal : 7/10.
