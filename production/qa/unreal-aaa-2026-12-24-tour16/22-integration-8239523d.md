# Tête d'intégration 8239523d : corrections relues

Diffs `159d77cd` et `8239523d` lus en entier, planche `mort-boss.png` regardée. Tests non relancés ici (897/897 annoncés par le fil d'intégration). Rien n'est vu dans le moteur.

- **C56 tenu** : les capsules des ennemis, des boss et des quatre héros ignorent la caméra ; les copies de l'invité en héritent, les modèles n'ont pas de collision. Un test lit la vraie réponse (PC).
- **B37 tenu** : étiquette du coup et ressenti séparés ; les trois coups de pilon, le crochet et la chute portent « pilon », comme Godot. G-03 corrigée.
- **B38 tenu** : plus aucun appel qui éjecte le héros, Contremaître et Mère-Crachat.
- **V91 tenu** : la vague est continue et inégale, l'or se détache de la poussière, étoile brève.
- **R75 partiel** : variantes et recul entier chez l'invité. L'identifiant d'aspect (`LookId`) n'est pas encore envoyé : hôte et invité ne voient pas le même aspect.

Verdicts attendus par l'intégration : PR 553 (Fonderie, `720433a8`), **fusion conseillée** (`20-fonderie-pr553.md`). PR 551 (effets, `6dd1d793`) : **fusion conseillée** (`23-effets-pr551.md`). Sons de `e84a6506` : S45 à corriger (`21-sons-manquants.md`).
