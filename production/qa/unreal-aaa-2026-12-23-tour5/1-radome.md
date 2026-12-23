# Tour 5 — Radôme : R14, R15, R16 (commit 8829cbf3, PR 508)

Relu par ce fil : cinq aperçus hors moteur, code de la poussière et de son branchement, `run.sh radome` 18/18, `check_radome.py` 0 erreur
(les 40 nœuds HLSL n'ont pas été compilés). Rien n'a été vu dans Unreal.

- **R14 piste : `corrigé dans le code`, à voir en jeu.** À côté de la capture Godot, la piste a la même clarté et la même teinte (écart de
  luminance de 6 à 10 % annoncé par l'auteur, dans les 15 % demandés). En gris, le buste du héros se détache, ses jambes se fondent un peu ;
  l'aperçu n'a pas le liseré des personnages. Critère de silhouette à juger sur la première image du PC.
- **R15 poussière : `corrigé dans le code`, à voir en jeu.** Grains visibles à contre-jour, posés dans l'arène à sa construction,
  effacés avec elle ; absents si la matière manque, avec un avertissement.
- **R16 ciel et fissures : `corrigé dans le code`, à voir en jeu.** Nuages dorés et fissures visibles en vue de jeu.

## Nouveau défaut

- [P3][certain sur l'aperçu] R34. Traînée blanc-violet de la flaque de droite — elle attire l'œil et sa teinte approche le violet réservé à la
  Faille. Preuve : `vue-jeu.jpg`, à droite de la grille. Godot : traînée semblable mais plus fine et plus bleue. Correction attendue : reflet
  ambré, tiré du ciel. Critère de réussite : flaque dans la gamme du crépuscule.

## Arène du Radôme : 6,5/10 (aperçu hors moteur)
Composition, ciel et lumière au niveau de la capture Godot. Sous 7 : silhouette du héros à confirmer, flaque, intérieur du sol encore uni.
