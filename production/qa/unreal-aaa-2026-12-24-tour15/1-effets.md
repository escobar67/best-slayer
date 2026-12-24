# PR 540 — effets, relecture (tête 8750e1af, base 2b12871b)

**Verdict : fusion bloquée sur un seul point, V77.** Juste avant le coup, les quartiers éteints d'une zone ressemblent presque au sol nu : on peut y voir une allée sûre alors qu'elle frappe. La correction tient en deux termes de formule ; je l'ai essayée hors dépôt et elle marche à l'image. Tout le reste est bon à fusionner : V74, V75 et V76 sont tenus, V69 progresse beaucoup.

Aperçus logiciels avant et après, mêmes scènes, 960 × 540, caméra de jeu (102°) sauf mention. **Rien vu dans Unreal : notes plafonnées à 7.** Pixel brûlé = trois canaux à 226 ou plus. Images : `t15-effets.jpg`.

## Foule : 7/10 (aperçu hors moteur)
Dans la scène de l'auteur, le blanc a presque disparu et le Tank domine enfin. Il reste un amas bref dans la scène du contrôle précédent.

## Combat des héros : 7/10 (aperçu hors moteur)
Les flammes de Sévère sont orange au lieu d'être blanches, sans devenir molles. Critique et ultimes gardent leur force. Les signaux de charge sont entiers.

## Zones de danger : 6/10 (aperçu hors moteur + mesure)
Le tour reste lisible, mais la surface dangereuse se comprend moins bien qu'avant au pire moment (V77).

## Boss : 6,5/10 (aperçu hors moteur)
Onde un peu plus légère, même aspect. La couronne du Contremaître subit V77.

## Objets : 7/10 (aperçu hors moteur)
Pas de changement de teinte dans cette PR.

## Suivi
| Id | État | Preuve |
|---|---|---|
| V69 | **partiel** | Une image sur 60 par seconde. Scène `foule_coup`, de 0,3 à 0,88 s : pic 3402 → **1019**, tenu. Scène du contrôle précédent, de 0,4 à 0,9 s : pic des coups 3413 → **2924**, au-dessus de 2500 pendant 3 images (0,05 s) ; puis **7300** (avant : 8931) à 0,9 s, à cause de l'embrasement des zones elles-mêmes (V78). Le relecteur précédent n'avait pas rendu cet instant. |
| V74 | tenu dans le code, coop non vue | `BSVfxWorld.cpp`, `Tick` : chaque allié recopie les coups du meneur avant de dessiner. Test ajouté : flamme et lame d'un allié à 30 % au cœur du coup. Portée réelle : le seul appel qui crée ces alliés suivis (`ABSVfxWorld::Accompany`) est dans `BSPvpDirector.cpp:387`, donc le PvP. Je n'en ai trouvé aucun côté coop : le correctif n'y change sans doute rien aujourd'hui, à confirmer par l'auteur. |
| V75 | **tenu** | Charge tenue de Sévère 67 → 100 % (danger et Tank ensemble), charge pleine du Fantassin 56 → 100 %, épée tenue 75 → 100 %. |
| V76 | **tenu** | Vraies recettes, danger et Tank ensemble : Fissureur 44 → 100 %, Soigneur 26 → 100 %, Volant 30 → 100 %. |
| V30 | **partiel, non acceptable en l'état** | À 97 % de l'annonce, surface allumée : disque 70 → 48 %, couronne 71 → 50 %. La forme n'est plus pleine, mais la surface devient trompeuse : V77. |
| V63 | partiel | Même mesure que le relecteur précédent : onde de boss 3930 → **3714** (−5 %, encore au-dessus des 3594 d'avant la PR 537), disque de Brèche 2020 → **1932** (−4 %). Tank 1016, onde de Brèche 1374, disque de boss 876 : inchangés. Mesure Unreal à 60 ennemis toujours à faire. |

## Zones : la surface dangereuse est-elle comprise ?
- **Bord : oui.** Tour visible (lumière ou noircissement) 95-96 → 92-93 % sur sol moyen. Sur sol sombre (Fonderie simulée, dalles à 35 %), bord marqué à 92 % pour le disque et 95 % pour la couronne, à 97 % de l'annonce. Lisible aussi en foule (image 2).
- **Ligne : identique** au pixel près sur 8 instants. **Cône du Tank** : sa recette n'est pas touchée par la PR ; non rendu à part.
- **Surface : non, pas toujours.** Voir V77. Le sol sombre aide ; le pire est le sol moyen.
- **Godot** : `fx_telegraph_decal.gdshader` garde un voile sur toute la surface (`veil_alpha` 0,12) et la montée finit pleine : aucun quartier n'y paraît sûr. Les plaques y varient, sans zone éteinte.
- **Art bible et règle « aucun cercle plat »** : respectées, avant comme après.

## Nouveaux défauts
- [P1][certain pour la mesure, probable pour la confusion] **V77 — Les quartiers éteints passent pour des allées sûres** — dans une couronne, on voit deux bandes de feu et, entre elles, une allée sombre de deux mètres ou plus ; elle fait mal aussi. Le Contremaître a en plus une attaque en couloirs de la même couleur, donc la lecture « bandes » est naturelle.
  Preuve : image 1 (couronne 9/4 m, graine 37, 92 % de l'annonce) et image 3. À 97 %, sur sol moyen, le tiers le plus sombre de la zone ne se distingue plus du sol nu que de 12-13 niveaux sur 255, contre 24-26 avant ; sur sol sombre 19-21, contre 34-38. À 88 %, une poche sans marque assez large pour un héros (rayon 40 cm) existe dans 15 disques sur 60 (avant : 0) et 60 couronnes sur 60 (avant : 36). À 97 %, une allée sombre de 80 cm va du centre au bord dans 43 disques sur 60 (avant : 19). Dans les couronnes, ces allées existaient déjà : la PR les pâlit au point de les confondre avec le sol. Cause : `setup_play_materials.py`, `quarter` descend à 0,08 au lieu de 0,16, sur plus de quartiers.
  Godot : voile partout. Correction attendue : garder l'idée d'un quartier sur deux, mais teindre les autres. Essai fait hors dépôt : ajouter `0.022 * (1.0 - quarter) * inside * smoothstep(0.05, 0.5, Progress)` à `light` et le même terme avec `0.22` à `cover`. Résultat : écart au sol 37-41 à 97 %, bandes toujours contrastées, pas plus de blanc (image 7). Critère de réussite : tiers le plus sombre à 25 niveaux au moins du sol nu à 97 % et 15 au moins à 88 %, sol moyen ; à l'image, l'allée est de la couleur du danger.
- [P2][certain pour la mesure] **V78 — L'embrasement final des zones brûle en blanc** — dans le dernier dixième de l'annonce, la zone vire au blanc et perd sa couleur réservée. Défaut ancien, un peu réduit par la PR. Preuve : à 95-97 % de l'annonce, une couronne de 9 m donne 11592 → 11335 pixels brûlés sur un tirage, 5947 → 5022 sur un autre ; un disque de 3,5 m 5317 → 4418 ; image 5. Cause : `surge` et `white` dans `ZONE_LIGHT`. Godot : seul le bord blanchit. Correction attendue : plafonner la lumière du corps pendant `surge`, monter en couleur plutôt qu'en blanc. Critère de réussite : moins de 2500 pour un disque de 3,5 m sous le héros, sans perdre le signal « maintenant ».

## Effets de bord cherchés
- **Couleurs réservées** : flammes de Sévère à 24-30° de teinte avant comme après, saturation 0,54 → 0,58 sous un Tank. Elles restent orange, loin du rouge du Tank (image 6). Les ultimes et coups turquoise testés sont inchangés près d'un danger. Rien de violet n'est modifié hors flammes, lames et traits en foule.
- **Sauts de teinte** : 30 images de suite, avec un coup de Tank au milieu : la teinte médiane ne bouge jamais de plus de 4° d'une image à l'autre. La bascule vers l'orange prend 2 à 3 images, au moment du choc. Pas de clignotement.
- **Coups forts** : critique isolé identique. Final critique sous un Tank : même étendue lumineuse (écart de 1 %), moitié moins de blanc au départ. Éruption de Sévère près d'un danger : blanc 5492 → 1967, étendue −3 %, toujours puissante. Ultime de Demain-9, Tempête et Emprise du Fantassin : identiques.
- **Coût** : construction des effets hors moteur 0,41 ms avant, 0,29 ms après, machine partagée : pas de surcoût détecté, le gain n'est pas prouvé. V77 : deux termes de plus dans un matériau déjà lourd.
- **Liste des coups chez les alliés suivis (PvP d'après le code, voir V74)** : copie par valeur, 6 coups au plus, aucune référence gardée. Meneur détruit : la dernière copie vieillit dans la simulation de l'allié et s'efface en 0,65 s au plus. Changement de carte : `Clear` la vide et le meneur est tenu par référence faible. Seule limite : si le meneur renaissait sans ses alliés, ceux-ci ne le suivraient plus ; je n'ai pas trouvé de cas en jeu.
- **Dalles allégées de l'onde** : pas de différence gênante à l'image.

## Ce qui est déjà bon
- Le feu ressemble enfin à du feu en pleine foule.
- Le coup du Tank garde ses deux côtés rouges lisibles.
- Signaux et ennemis à pleine force, avec un test qui le vérifie.

## Tests
aaa 14/14, vfx 31/31, match_effets 5/5, breche 38/38, demain9 32/32. `check-engine.sh` : 464 fichiers, 0 erreur, 0 alerte, avec des en-têtes factices : ce n'est pas une compilation Unreal. Aucun test ne mesure la lisibilité des zones.

## Non vérifié
Rendu réel (exposition, flou lumineux, sol de la Fonderie), images par seconde, 60 ennemis, coop en jeu. L'effet de V77 sur de vrais joueurs n'est pas testé : je le déduis des images et des mesures. La formule des zones n'agit qu'après avoir relancé `setup_play_materials.py` sur le PC.

## Ajout du fil de contrôle (vérification de V74)
- [P1][probable] **E69 — En coop, les coups des alliés n'auraient aucun effet visuel** — taillades, éclats et flammes d'un allié ne s'affichent que si `ABSVfxWorld::Accompany` suit son corps. Seul `BSPvpDirector.cpp:387` l'appelle ; rien dans `Private/Net` ne le fait, ni chez l'hôte ni chez l'invité, et `ABSVfxWorld` ne suit sinon que le héros local (`BSVfxWorld.cpp:321`). Lu dans le code, à confirmer par le fil Réseau. Correction attendue : suivre chaque allié comme en PvP, effets atténués pour garder les annonces lisibles à 4. Critère de réussite : à deux, chaque poste voit les coups de l'autre ; V74 s'applique alors aussi à la coop.

# Nouvelle tête eea1b265

**Verdict : fusion conseillée.** V77 est corrigé, V78 aussi pour l'annonce, et l'éclat du coup reste intact. Zones **7/10** (plafond hors moteur), boss **6,5/10** (V63 reste partiel). Ces notes remplacent celles du haut pour ces deux blocs. Mêmes scènes, graines et seuils ; planche `t15-effets-b.jpg`. Fichiers de menus ignorés.

| Mesure | 2b12871b | 8750e1af | eea1b265 | Cible |
|---|---|---|---|---|
| Tiers sombre contre sol nu, 88 %, sol moyen (disque / couronne) | 12 / 12 | 10 / 10 | **16 / 17** | 15 |
| Idem, 97 %, sol moyen | 24 / 26 | 12 / 13 | **36 / 40** | 25 |
| Idem, sol sombre, 88 % puis 97 % | 13 / 14, puis 34 / 38 | 10 / 12, puis 19 / 21 | **27 / 29**, puis **54 / 58** | 15, puis 25 |
| Poche sans marque de 40 cm de rayon, 88 % (disques / couronnes, sur 60) | 0 / 36 | 15 / 60 | **0 / 9** | |
| Allée plus sombre du centre au bord, 97 % (sur 60) | 19 / 60 | 43 / 60 | **3 / 38** | |
| Allée traversante à moins de 15 niveaux du sol, 88 et 97 % (sur 60) | 0 | 0 | **0** | 0 |

- **V77 : corrigé.** Les 38 allées restantes des couronnes sont seulement plus sombres que leurs voisines ; elles portent la couleur du danger. La marge à 88 % est mince (16 pour 15). La dernière ligne est une mesure nouvelle : elle montre aussi qu'à 8750e1af les allées étaient pâles, mais pas totalement nues.
- **V78 : corrigé pour l'annonce.** Pixels brûlés à 95-97 % : disques de 3,5 m 4418 / 3134 / 2625 → **0**, couronnes 11335 / 5022 / 6349 → **0**. Foule avec deux zones : 11277 → 0 au même instant. Le reste, au plus 314 dans ces scènes, est vers 90 %. Juste après le coup (0,01 s) : disque 1091, couronne 4167, puis 1229 à 0,025 s et 505 à 0,04 s, comme avant. C'est l'impact, bref et attendu.
- **Signal « maintenant » : net.** Lumière moyenne de la couronne (échelle 0 à 1) : souffle retenu 0,105, embrasement 0,235, coup 0,502. La marche vers l'embrasement est un peu plus douce qu'à 2b12871b (×2,2 contre ×3,0), celle du coup plus franche (×2,1 contre ×1,6). La couleur est plus saturée avant le coup (0,69 contre 0,62), puis pâlit au coup (0,51) : les deux instants ne se confondent pas.
- **Clignotement** : sur une annonce de 0,9 s, un creux, une montée, un éclat, puis une descente continue : moins de trois éclairs par seconde, même rythme qu'avant. Estimation par courbe de lumière, pas un test de photosensibilité homologué ; plusieurs zones décalées et mode photosensible non mesurés.
- **V30 : pas de disque plein et plat, mais le gain recule.** À 97 %, surface vive de la couronne 69 → 47 → **76 %** (seuil d'affichage 120/255). L'écart avec le sol passe de 36 dans le tiers sombre à 157 dans le quart vif (11 et 160 à 8750e1af) : les quartiers se voient, moins contrastés. À 88 % la surface vive n'est que de 32 %. Cela dure moins d'un dixième de seconde. V30 reste partiel, non bloquant : c'est le prix de V77, et une zone lisible passe avant.

## Teinte : l'or venait de la couleur d'aperçu
La PR ne tire pas la couronne vers l'or. L'image de l'auteur utilise (1 ; 0,45 ; 0,04), un ambre à 37-41° dans les trois versions, proche de l'or légendaire `#FFC93C` (43°). L'orange réel des données, `#FF7A1E`, donne 21° à 97 % : franchement orange (dernière ligne de la planche). Conseil sans blocage : mettre les vraies couleurs dans `preview.cpp`.

Teinte médiane à 97 %, carte du sol, puis au coup :

| Couleur réelle | 2b12871b | 8750e1af | eea1b265 | Au coup (les trois) |
|---|---|---|---|---|
| Rouge `#E0331F` | 4° | 4° | 4° | 6° |
| Orange `#FF7A1E` | 24° | 24° | 21° | 32-33° |
| Vert acide `#9BFF3C` | 80° | 80° | 82° | 79° |
| Bleu `#299EFF` | 204° | 205° | 209° | 197-198° |
| Violet `#A45CFF` | 271° | 271° | 269° | 276-277° |

L'écart ne dépasse pas 5°, et va vers la teinte d'origine : moins de blanc, plus de couleur. Mesuré aussi à l'image, avec halo : l'orange fait 26 → 26 → 24°.

**Tests** : vfx 31/31, aaa 14/14. **Non vérifié** : rendu Unreal, foule réelle, joueurs. Il faut relancer `setup_play_materials.py` sur le PC.
