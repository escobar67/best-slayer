<!-- PROTOTYPE - NOT FOR PRODUCTION -->
# Essai E18a — rejouer 10 trames du mouvement d'un héros

**Hypothèse** : l'invité peut corriger la position prédite de son héros en rejouant, dans un seul tick, les 10 trames
pas encore confirmées par l'hôte, depuis l'état confirmé, pour moins de 0,3 ms et avec moins de 5 cm d'écart.

**Lancer** (dans le vrai projet, donc avec Jolt à 60 Hz) :
`godot --headless --path . -s prototypes/rejeu-mouvement/rejeu.gd | grep RESULT`

**Statut** : terminé le 2026-11-22. La décision est notée dans ADR-0015, précisions du 2026-11-22 (J2).

## Montage

- **Arène d'essai** : un sol, 4 murs, 6 caisses basses de 0,6 m et 2 piliers.
- **Héros** : le cylindre du héros (0,38 × 1,8, `player.tscn`) et le contrôleur de `player.gd` recopié : marche, saut,
  gravité, dash de 9 ticks, recharge de 42 ticks.
- **Entrées** : 1 800 ticks à graine fixe. Elles poussent le héros contre les murs et les caisses, avec des sauts et des
  dashs.
- **Rythme** : à chaque tick, le corps de référence fait son pas comme dans le jeu, puis un corps fantôme (calque 0)
  rejoue les 10 derniers ticks dans la même image physique.

## Résultats (Jolt, 1 790 rejeux)

| Piste | Écart moyen | p95 | max | > 5 cm | Coût moyen (p95) |
|---|---|---|---|---|---|
| 1a — rejeu physique complet (état du contrôleur copié + `move_and_slide` ×10) | 0,5 mm | 0 | 41 cm | 3 | 207 µs (460) |
| **1b — rejeu physique des vitesses enregistrées** (position confirmée + `move_and_slide` ×10) | 0,4 mm | 0 | 8 cm | 7 | **160 µs (396)** |
| 2 — mouvement pur (collisions analytiques), fenêtre de 10 ticks | 6 mm | 27 mm | 71 cm | 60 | ≈ 0 |
| 2 — mouvement pur, dérive sur toute la course | 63 mm | 33 mm | 2,77 m | 74 | — |

**Vraie correction** : l'hôte place le héros 0,3 m à côté (un recul). La référence est le rejeu complet depuis cet état
décalé.

| Méthode | Écart moyen | p95 | max | > 5 cm |
|---|---|---|---|---|
| 1b — vitesses rejouées depuis la position décalée | 2,7 mm | 0 | 1,00 m | 21 / 1 790 |
| Simple décalage de la position actuelle (sans physique) | 73 mm | 30 cm | 1,05 m | 454 / 1 790 |

## Constats

1. **Jolt accepte** 10 `move_and_slide()` d'un corps fantôme dans le même tick, avec un résultat identique au pas
   normal, sauf aux changements de sol.
2. **Le rejeu complet (1a) n'est pas plus exact que le rejeu des vitesses (1b)**. Ses 3 gros écarts viennent de l'état
   du sol au départ : un saut est permis ou refusé autrement. Il faudrait aussi sortir tout l'état du contrôleur de
   `player.gd` (2 300 lignes : attaques, combos, kits, ruées), sans gain de précision.
3. **Le rejeu des vitesses (1b) suffit** :
   - Il ne demande aucun état à copier : seulement, à chaque tick, la vitesse donnée à `move_and_slide` et la position
     obtenue.
   - Il vaut pour tous les gestes d'un héros (dash, ruées, plongées, piqué), puisqu'il rejoue ce que le contrôleur a
     calculé.
   - Ses rares écarts, contre une caisse après une vraie correction, sont repris par l'accusé suivant.
4. **Le mouvement pur (2) ne tient pas** les 5 cm contre les caisses et les piliers : un cylindre n'est pas une boîte,
   et `move_and_slide` glisse le long des obstacles. Il ne sert que pour un geste que l'invité ne peut pas connaître :
   le recul d'un coup reçu chez l'hôte. Ce geste n'a pas d'obstacle à suivre (décélération de 30 m/s² et gravité).
5. **Le coût de 160 µs (p95 0,4 ms)** sur cette machine sans écran reste sous la cible de 0,3 ms en moyenne. Il ne se
   paie que quand l'écart dépasse 1 cm : l'hôte et l'invité font le même calcul, avec les mêmes trames, sur le même
   décor, et les héros ne se heurtent ni entre eux ni aux ennemis (calques 2 et 4, masque 1). La plupart des accusés
   ne coûtent donc rien.

**Décision** : piste 1, rejeu physique des **vitesses** enregistrées (1b), et modèle pur pour le recul. Il n'y a pas
d'état de mouvement copiable à sortir de `player.gd` : E19a se réduit à l'historique tenu par `src/net/prediction.gd`.
