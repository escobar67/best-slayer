# PR 552, corps des ennemis (tête 45e1d7cd)

Code de présentation lu en entier et comparé à Godot (`enemy_animator.gd:334-393`), modules relancés : `corps` 6/6, `animation` 32/32 ; trois planches regardées (rendu Blender sur les vrais modèles). Note : **7** en solo et chez l'hôte (plafond sans image du moteur). **Fusion conseillée**, sans conflit avec la PR 551.

- **R69 tenu** : quatre morts, tirage, glissade et bascule comme Godot, sur la dépouille seule. L'ajout du demi-tour en 0,1 s évite un saut visible.
- **R70 tenu** : bascule et recul du modèle seul, capsule immobile, boss exclus, moitié moins pour une Élite.
- **R71 tenu** : trois variantes par type et ±5 % de taille ; les variantes survivent au gonflement du Pétard et à la dissolution. La rugosité attend `setup_materials.py` sur le PC.

## Écart

- [P2][certain] **R75 — Chez l'invité en ligne, la foule reste un groupe de clones et recule moitié moins** — Toutes les copies d'ennemis de l'invité dérivent des classes Élite (`Public/Net/BSNetReplicaActors.h:82-242`) et portent donc toujours un `UBSEliteComponent`. Le nouveau test « ce composant existe » (`Private/Presentation/BSModelPresenter.cpp`, `bEliteBody`) les prend toutes pour des Élites : aucune variante d'aspect, recul divisé par deux. Correction attendue : lire l'état réel de la copie (`IsElite()` ou `bElite`, connu avant l'apparition) au lieu de la présence du composant, et tirer la variante d'un identifiant commun aux deux postes (celui du réseau) pour que l'hôte et l'invité voient le même ennemi. Critère de réussite : dans une vague sans Élite, l'invité voit les trois variantes d'un Faucheur, les mêmes que l'hôte.
