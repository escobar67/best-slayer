# Courbe de danger des vagues, Unreal (2026-12-31)

Trente-deux parties complètes par héros et par ligne (huit sur les lignes marquées *). La progression, les objets, les cartes et les coups des héros viennent des classes du jeu.
Le danger de chaque vague vient d'un calcul simplifié (`BSWaveCurve.h`). Aucune image du moteur : le ressenti reste à juger sur le PC.

![Danger par vague, avant et après](evidence/equilibrage-vagues-2026-12-31/menace-par-vague.png)

« Menace » : barres de vie que la foule enlèverait à un héros qui n'esquive rien, moyenne géométrique des quatre héros.
Elle compare les vagues entre elles ; ce n'est ni un taux de mort ni un taux de victoire.

## Constat

En normal, la partie et le boss final étaient déjà dans la cible (13 à 25 min, 110 à 210 s). Le danger, lui, baissait :
il culminait dans le premier acte, et le dernier était le plus facile.

## Réglage (`reglages/arena_waves.json`)

| Clé | Avant | Après |
|---|---|---|
| `health_growth_per_wave` | 0,62 | 0,50 |
| `health_growth_late` | 0,017 | 0,06 |
| `damage_growth_per_wave` | 0,09 | 0,12 |

Effet : PV vague 8 × 5,4 → × 4,7, vague 20 × 16,1 → × 22,3. Dégâts vague 8 × 1,63 → × 1,84, vague 20 × 2,71 → × 3,28.

Des valeurs plus fortes donnaient une montée plus nette. Trois plafonds, tenus par des tests en normal, les arrêtent :

- dans les parties jouées, aucun Pétard ordinaire, même en Faille, ne tue d'un coup un héros à pleine vie ;
- l'Élite la plus solide demande moins de 20 s de coups en moyenne à la vague 20 (19 s au pire sur 32 parties ; le test, sur 8 graines, exige moins de 18 s) ;
- les pièges changent la durée d'une partie de 45 s au plus (test déjà présent, `Equilibre.Pieges` ; Brèche y est à 44 s).

Les tests rejouent peu de graines, toujours les mêmes (8 par héros pour les actes, 6 aux trois difficultés, 3 pour les pièges). Ils gardent contre une régression ; ils ne prouvent pas que ces cas n'arrivent jamais.

Le budget de vagues ne bouge pas : le Débordement en tire ses prix. Ses anciennes montées sont figées dans `reglages/arena_maps.json` (fichier neuf).

## Durées

| Difficulté, joueur | Partie avant | après | Boss final avant | après |
|---|---|---|---|---|
| Normal, vif | 13,9 min | 14,2 min | 153 s | 153 s |
| Normal, lent | 22,5 min | 22,7 min | 152 s | 152 s |
| Difficile, vif | 14,9 min | 15,1 min | 143 s | 143 s |
| Difficile, lent * | 24,3 min | 24,4 min | 141 s | 140 s |
| Cauchemar, vif | 15,7 min | 15,9 min | 130 s | 130 s |
| Cauchemar, lent * | 26,2 min | 26,3 min | 128 s | 129 s |

## Menace

| Menace par vague | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Normal vif, avant | 2,8 | 2,0 | 2,6 | 2,6 | 2,6 | 3,2 | 2,4 | 2,3 | 1,8 | 2,1 | 2,4 | 1,9 | 2,2 | 2,2 | 2,2 | 2,2 | 1,7 | 1,9 | 1,9 | 2,2 |
| Normal vif, après | 2,8 | 2,0 | 2,5 | 2,5 | 2,5 | 3,0 | 2,4 | 2,3 | 1,9 | 2,3 | 2,8 | 2,2 | 2,7 | 2,8 | 3,0 | 3,1 | 2,4 | 2,9 | 3,0 | 3,5 |
| Normal lent, avant | 8,0 | 5,6 | 7,3 | 7,1 | 6,9 | 8,7 | 6,6 | 6,2 | 4,4 | 5,0 | 5,8 | 4,6 | 5,4 | 5,4 | 5,6 | 5,4 | 3,9 | 4,6 | 4,6 | 5,3 |
| Normal lent, après | 8,0 | 5,4 | 6,9 | 6,7 | 6,5 | 8,2 | 6,3 | 6,2 | 4,6 | 5,6 | 6,8 | 5,6 | 6,8 | 7,1 | 7,4 | 7,6 | 5,6 | 6,6 | 6,8 | 8,0 |
| Difficile vif, avant | 6,0 | 3,8 | 6,0 | 4,4 | 4,8 | 5,0 | 4,0 | 4,2 | 3,2 | 3,7 | 3,9 | 3,3 | 3,5 | 3,4 | 3,7 | 3,5 | 2,8 | 3,1 | 3,2 | 3,5 |
| Difficile vif, après | 6,0 | 3,6 | 5,7 | 4,2 | 4,6 | 4,8 | 3,9 | 4,2 | 3,4 | 4,0 | 4,5 | 3,9 | 4,4 | 4,4 | 5,0 | 5,0 | 4,1 | 4,7 | 5,0 | 5,7 |
| Cauchemar vif, avant | 13,2 | 6,0 | 8,3 | 6,6 | 6,8 | 7,6 | 5,4 | 6,0 | 4,6 | 5,8 | 6,0 | 4,7 | 5,3 | 5,3 | 5,5 | 5,3 | 4,3 | 4,5 | 4,7 | 5,3 |
| Cauchemar vif, après | 13,2 | 5,7 | 7,8 | 6,3 | 6,5 | 7,2 | 5,2 | 5,9 | 4,7 | 6,3 | 6,8 | 5,6 | 6,7 | 7,0 | 7,6 | 7,5 | 6,4 | 6,9 | 7,4 | 8,6 |

## Rythme et foule

| Durée d’une vague (s) | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Normal vif, avant | 14,0 | 13,2 | 17,3 | 17,8 | 19,4 | 21,3 | 19,4 | 19,7 | 16,5 | 20,3 | 21,4 | 20,1 | 22,2 | 21,1 | 22,4 | 22,6 | 20,0 | 21,4 | 21,0 | 22,8 |
| Normal vif, après | 14,0 | 12,5 | 15,9 | 16,1 | 17,3 | 18,7 | 17,2 | 17,8 | 15,4 | 19,4 | 21,1 | 20,5 | 23,4 | 23,0 | 25,1 | 26,1 | 23,4 | 25,7 | 25,8 | 28,7 |
| Normal lent, avant | 34,1 | 31,7 | 43,6 | 45,0 | 48,9 | 52,6 | 49,7 | 49,4 | 37,4 | 44,6 | 47,8 | 45,7 | 50,5 | 47,9 | 50,1 | 51,3 | 41,9 | 45,0 | 43,9 | 47,9 |
| Normal lent, après | 34,1 | 29,6 | 39,6 | 40,1 | 43,4 | 47,0 | 43,7 | 44,8 | 34,9 | 42,9 | 47,3 | 46,7 | 52,6 | 51,6 | 54,5 | 56,6 | 47,9 | 52,1 | 51,6 | 58,2 |

| Ennemis debout, moyenne | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Normal vif, avant | 4,5 | 5,0 | 5,6 | 6,4 | 6,5 | 6,6 | 7,0 | 7,2 | 7,6 | 7,4 | 7,9 | 7,9 | 8,7 | 9,4 | 9,2 | 9,9 | 9,8 | 10,4 | 11,2 | 11,6 |
| Normal vif, après | 4,5 | 5,0 | 5,6 | 6,4 | 6,5 | 6,6 | 6,9 | 7,2 | 7,5 | 7,4 | 7,9 | 7,9 | 8,7 | 9,5 | 9,3 | 10,0 | 10,1 | 10,7 | 11,7 | 12,1 |
| Difficile vif, avant | 6,0 | 6,9 | 7,6 | 8,1 | 8,7 | 8,6 | 9,0 | 9,4 | 10,0 | 9,9 | 10,5 | 10,5 | 11,2 | 12,0 | 12,2 | 12,8 | 12,8 | 13,6 | 14,2 | 15,2 |
| Difficile vif, après | 6,0 | 6,9 | 7,6 | 8,0 | 8,6 | 8,5 | 8,9 | 9,3 | 9,9 | 9,8 | 10,4 | 10,6 | 11,3 | 12,1 | 12,4 | 13,1 | 13,3 | 14,2 | 15,0 | 16,1 |
| Cauchemar vif, avant | 8,3 | 9,1 | 10,0 | 11,1 | 11,2 | 11,7 | 11,7 | 12,2 | 12,8 | 12,9 | 13,4 | 14,0 | 14,5 | 16,0 | 16,1 | 16,5 | 17,1 | 17,0 | 18,5 | 19,3 |
| Cauchemar vif, après | 8,3 | 9,0 | 9,9 | 10,9 | 11,1 | 11,5 | 11,4 | 12,0 | 12,6 | 12,8 | 13,4 | 14,0 | 14,7 | 16,4 | 16,5 | 17,2 | 18,0 | 18,2 | 19,9 | 21,0 |

## Plafonds

Pétard : part de la barre pleine enlevée d'un coup, dans la partie la plus fragile, armure comptée. C'est la pire partie de chaque série : elle dépend du tirage et peut baisser d'une difficulté à l'autre.
Élite : temps pour abattre la plus solide de la vague, sans son armure ni son bouclier, joueur vif en normal, moyenne des parties. En Faille, compter un quart de plus.

| Héros | Pétard, normal : avant | après | après, en Faille | Difficile, après | Cauchemar, après | Élite, vague 8 | vague 16 | vague 20 |
|---|---|---|---|---|---|---|---|---|
| Fantassin | 41 % | 47 % | 54 % | 46 % | 63 % | 9 → 8 s | 13 → 16 s | 13 → 18 s |
| Brèche | 20 % | 24 % | 28 % | 27 % | 39 % | 9 → 8 s | 13 → 15 s | 12 → 17 s |
| Sévère | 72 % | 85 % | 98 % | 80 % | 72 % | 10 → 9 s | 14 → 18 s | 14 → 19 s |
| Demain-9 | 59 % | 68 % | 78 % | 60 % | 65 % | 8 → 7 s | 12 → 15 s | 12 → 16 s |

## Limites

- Les vagues 2 à 8 perdent environ 5 % de danger : leurs ennemis ont un peu moins de vie. Les dégâts, eux, montent.
- L'acte 1 ne monte presque pas en normal, et pas du tout en Difficile et en Cauchemar. En Difficile et en Cauchemar, la vague 1 reste la plus dangereuse.
  La corriger demande de toucher aux difficultés ou au budget.
- Joueur lent : la fin rejoint le début sans le dépasser (vague 20 : 8,0 ; vague 1 : 8,0 ; vague 6 : 8,2). Les tests lui laissent donc une marge de 5 à 10 %. L'image ne montre que le joueur vif.
- Joueur lent : la vague 16 dure en moyenne 57 s, tout près des 65 s où la suivante arrive. Des ennemis peuvent rester debout.
- Le banc fait toujours venir le Bourdon à la vague 10. En jeu, la graine peut l'amener dès la 3 : une Élite sera alors plus longue à abattre plus tôt.
- Un Pétard Élite frappe une fois et demie plus fort. Dans leur partie la plus fragile, il peut tuer d'un coup Sévère (108 → 127 %, comme avant) et, c'est nouveau, Demain-9 (89 → 102 %).
  L'éviter demande un plafond par coup hors boss, donc une règle de combat.
- Joueur lent en Cauchemar : 26,3 min, au-dessus des 25 min. Il l'était déjà (26,2).
- La menace de Sévère vaut environ quatre fois celle de Brèche, comme avant ; c'est un réglage de héros.
- Renforts du boss final : ils suivent la vague 20 (Faucheur 483 → 668 PV, dégâts + 21 %). La durée du boss final est mesurée sans eux.
- Faille : les parties simulées touchent la récompense de trois Failles, mais leur surcroît de danger n'est pas dans la courbe.
- Le calcul de menace ignore la vie rendue par les orbes, les attaques tardives et les ennemis restés d'une vague à l'autre.
- Non mesurés : vagues spéciales, coop, partie rapide, taux de victoire. Partie rapide et coop suivent la nouvelle montée.
- `gestion-de-partie.md` (GDD) garde ses anciennes durées et montées ; la décision Q-68 dit encore 0,62.

## Refaire la mesure

    bash unreal/tools/cloud-tests/run.sh courbe_vagues
    BS_COURBE=8 BS_DIFFICULTE=normal BS_CAS=3 BS_SEUL=CourbeVagues.Rapport bash unreal/tools/cloud-tests/run.sh courbe_vagues

`BS_CAS` : 0 données de Godot, 1 vif sans rythme, 2 lent, 3 vif. `BS_ESSAI="damage_growth_per_wave=0.15"` essaie un nombre sans l'écrire.
