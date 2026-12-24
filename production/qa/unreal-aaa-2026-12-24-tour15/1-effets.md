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
