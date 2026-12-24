# PR 549, Records et signal d'équipe (tête a554e357)

Diff lu en entier par le fil de contrôle, modules relancés : `core` 73/73, `menus` 25/25, quatre images regardées. Note : **7** (plafond sans image du moteur). Fusion conseillée.

- **U80 tenu** : l'écran lit `BSMetaModel::ActiveObjectives` du profil, relu à chaque ouverture ; vrai aussi pour un profil neuf.
- **U81 tenu** : « Signal à l'équipe (coop) » a sa ligne, se remappe et annonce un conflit. Limite connue : la touche secondaire G peut être reprise par une autre action sans annonce, comme toutes les touches secondaires.
- **U82 tenu** : titre porté, bouton de changement (« aucun » compris) et trois derniers déblocages. HF-13 réécrite.
- **U83 tenu** : dix totaux, tableau par héros, date et niveau de chaque partie.

## Écart

- [P3][certain] **U98 — La barre de Maîtrise ne correspond pas à son chiffre** — « 610 / 800 PM » se lit comme trois quarts, la barre est remplie au tiers : le chiffre compte depuis zéro, la barre depuis le rang en cours. Godot fait pareil (`src/ui/meta_ui_model.gd:43-48`) ; l'écran de fin est à aligner aussi. Correction attendue : « encore 190 PM avant le rang 4 », ou une barre comptée comme le chiffre. Critère de réussite : le chiffre et la barre disent la même chose.
