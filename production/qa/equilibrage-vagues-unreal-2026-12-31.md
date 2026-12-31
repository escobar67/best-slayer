# Courbe de danger des vagues, Unreal (2026-12-31)

Huit parties complètes par héros et par ligne. La progression, les objets, les cartes et les coups des héros viennent des classes du jeu.
Le danger de chaque vague vient d'un calcul simplifié (`BSWaveCurve.h`). Aucune image du moteur : le ressenti reste à juger sur le PC.

![Danger par vague, avant et après](evidence/equilibrage-vagues-2026-12-31/menace-par-vague.png)

« Menace » : barres de vie que la foule enlèverait à un héros qui n'esquive rien, moyenne géométrique des quatre héros.
Elle compare les vagues entre elles ; ce n'est ni un taux de mort ni un taux de victoire.

## Constat

En normal, la partie et le boss final étaient déjà dans la cible (13 à 25 min, 110 à 210 s). Le danger, lui, baissait :
la vague 1 était la plus dangereuse, le dernier acte le plus facile.

## Réglage (`reglages/arena_waves.json`)

| Clé | Avant | Après |
|---|---|---|
| `health_growth_per_wave` | 0,62 | 0,46 |
| `health_growth_late` | 0,017 | 0,07 |
| `damage_growth_per_wave` | 0,09 | 0,12 |

Effet : PV vague 8 × 5,4 → × 4,5, vague 20 × 16,1 → × 23,5. Dégâts vague 8 × 1,63 → × 1,84, vague 20 × 2,71 → × 3,28.

Des valeurs plus fortes donnaient une montée plus nette. Deux plafonds, tenus par des tests en normal, les arrêtent :

- aucun Pétard ordinaire, même en Faille, ne tue d'un coup un héros à pleine vie ;
- aucune Élite ne demande plus de 18 s de coups (16 s avant ce réglage).

Le budget de vagues ne bouge pas : le Débordement en tire ses prix. Ses anciennes montées sont figées dans `reglages/arena_maps.json` (fichier neuf).

## Durées

| Difficulté, joueur | Partie avant | après | Boss final avant | après |
|---|---|---|---|---|
| Normal, vif | 13,3 min | 13,5 min | 142 s | 142 s |
| Normal, vif sans rythme | 14,1 min | 14,3 min | 156 s | 156 s |
| Normal, lent | 21,6 min | 21,7 min | 140 s | 142 s |
| Difficile, vif | 14,6 min | 14,8 min | 143 s | 143 s |
| Difficile, lent | 24,3 min | 24,3 min | 141 s | 140 s |
| Cauchemar, vif | 15,5 min | 15,7 min | 128 s | 128 s |
| Cauchemar, lent | 26,2 min | 26,2 min | 128 s | 129 s |

## Menace

| Menace par vague | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Normal vif, avant | 2,8 | 1,9 | 2,4 | 2,5 | 2,7 | 2,6 | 2,2 | 2,3 | 1,5 | 1,7 | 2,2 | 1,7 | 2,1 | 2,4 | 2,1 | 2,2 | 1,5 | 1,8 | 1,7 | 1,8 |
| Normal vif, après | 2,8 | 1,8 | 2,2 | 2,3 | 2,5 | 2,4 | 2,1 | 2,3 | 1,5 | 1,8 | 2,4 | 2,0 | 2,6 | 3,2 | 2,9 | 3,2 | 2,3 | 2,7 | 2,7 | 3,0 |
| Normal lent, avant | 8,0 | 5,3 | 6,6 | 6,8 | 7,3 | 6,8 | 6,2 | 6,4 | 3,7 | 4,1 | 5,3 | 4,3 | 5,2 | 6,0 | 5,3 | 5,8 | 3,8 | 4,3 | 4,2 | 4,4 |
| Normal lent, après | 8,0 | 5,0 | 6,0 | 6,1 | 6,6 | 6,1 | 5,6 | 6,0 | 3,8 | 4,3 | 6,0 | 5,0 | 6,4 | 7,8 | 7,1 | 8,1 | 5,4 | 6,2 | 6,2 | 6,7 |
| Difficile vif, avant | 6,0 | 3,7 | 5,9 | 4,3 | 4,4 | 4,4 | 3,9 | 4,5 | 3,3 | 3,7 | 4,1 | 3,1 | 3,6 | 3,4 | 3,5 | 3,3 | 2,8 | 2,9 | 3,2 | 3,5 |
| Difficile vif, après | 6,0 | 3,4 | 5,4 | 4,0 | 4,1 | 4,0 | 3,6 | 4,2 | 3,3 | 3,9 | 4,6 | 3,7 | 4,5 | 4,5 | 4,9 | 4,8 | 4,2 | 4,6 | 5,2 | 5,9 |
| Cauchemar vif, avant | 13,2 | 5,1 | 7,9 | 7,1 | 6,5 | 6,9 | 5,2 | 6,2 | 4,4 | 5,4 | 5,8 | 4,5 | 5,3 | 5,3 | 5,5 | 5,0 | 4,4 | 4,4 | 4,4 | 4,9 |
| Cauchemar vif, après | 13,2 | 4,8 | 7,1 | 6,5 | 5,8 | 6,2 | 4,7 | 5,8 | 4,4 | 5,7 | 6,5 | 5,3 | 6,6 | 7,1 | 7,7 | 7,4 | 6,7 | 7,0 | 7,3 | 8,4 |

## Rythme et foule

| Durée d’une vague (s) | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Normal vif, avant | 14,0 | 13,2 | 16,1 | 17,9 | 20,0 | 18,3 | 19,5 | 20,5 | 15,1 | 17,6 | 19,4 | 18,4 | 21,5 | 20,7 | 21,8 | 22,9 | 19,0 | 20,3 | 19,2 | 20,2 |
| Normal vif, après | 14,0 | 12,3 | 14,4 | 15,6 | 17,1 | 15,5 | 16,5 | 17,7 | 13,7 | 16,5 | 18,9 | 18,6 | 22,6 | 22,7 | 24,8 | 27,0 | 22,8 | 25,1 | 24,3 | 26,3 |

| Ennemis debout, moyenne | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Normal vif, avant | 4,5 | 5,0 | 5,6 | 6,2 | 6,7 | 6,9 | 6,7 | 6,9 | 7,7 | 7,6 | 7,9 | 7,8 | 8,3 | 9,7 | 8,8 | 9,6 | 9,8 | 10,4 | 10,5 | 12,0 |
| Normal vif, après | 4,5 | 5,0 | 5,6 | 6,1 | 6,7 | 6,9 | 6,7 | 6,9 | 7,6 | 7,6 | 7,9 | 7,8 | 8,4 | 9,8 | 8,9 | 9,8 | 10,1 | 10,7 | 11,1 | 12,8 |
| Difficile vif, avant | 6,0 | 6,8 | 7,7 | 7,9 | 8,6 | 8,8 | 8,9 | 8,8 | 10,0 | 10,0 | 10,9 | 10,6 | 11,0 | 12,1 | 11,6 | 12,1 | 12,9 | 13,8 | 14,0 | 15,6 |
| Difficile vif, après | 6,0 | 6,8 | 7,6 | 7,8 | 8,5 | 8,6 | 8,7 | 8,7 | 9,8 | 9,9 | 10,8 | 10,7 | 11,1 | 12,2 | 11,9 | 12,5 | 13,5 | 14,4 | 14,9 | 16,7 |
| Cauchemar vif, avant | 8,3 | 9,0 | 9,8 | 10,8 | 10,8 | 11,5 | 10,9 | 11,7 | 13,6 | 12,6 | 13,9 | 14,7 | 14,8 | 16,1 | 15,4 | 15,9 | 17,3 | 17,0 | 18,8 | 19,9 |
| Cauchemar vif, après | 8,3 | 8,9 | 9,7 | 10,7 | 10,6 | 11,2 | 10,6 | 11,4 | 13,2 | 12,4 | 13,8 | 14,8 | 15,0 | 16,5 | 15,9 | 16,6 | 18,3 | 18,3 | 20,4 | 22,0 |

## Plafonds

Pétard : part de la barre pleine enlevée d'un coup, dans la partie la plus fragile, armure comptée.
Élite : temps pour abattre la plus solide de la vague, sans son armure ni son bouclier, joueur vif.

| Héros | Pétard : normal avant | normal après | après, en Faille | Élite, vague 8 | vague 16 | vague 20 |
|---|---|---|---|---|---|---|
| Fantassin | 35 % | 41 % | 47 % | 8 → 7 s | 13 → 16 s | 12 → 18 s |
| Brèche | 17 % | 20 % | 23 % | 8 → 7 s | 12 → 14 s | 11 → 17 s |
| Sévère | 72 % | 85 % | 98 % | 10 → 8 s | 13 → 16 s | 12 → 17 s |
| Demain-9 | 42 % | 46 % | 53 % | 6 → 5 s | 12 → 15 s | 12 → 17 s |

## Limites

- L'acte 1 monte peu en normal, et pas du tout en Difficile et en Cauchemar. En Cauchemar, et pour un joueur lent en Difficile, la vague 1 reste la plus dangereuse.
  La corriger demande de toucher aux difficultés ou au budget.
- Un Pétard Élite frappe une fois et demie plus fort : il peut tuer d'un coup Sévère dans ses parties les plus fragiles, comme avant.
  L'éviter demande un plafond par coup hors boss, donc une règle de combat.
- Joueur lent en Cauchemar : 26,2 min, au-dessus des 25 min, comme avant.
- La menace de Sévère vaut environ quatre fois celle de Brèche, comme avant ; c'est un réglage de héros.
- Renforts du boss final : ils suivent la vague 20 (Faucheur 483 → 704 PV, dégâts + 21 %). La durée du boss final est mesurée sans eux.
- Faille : les parties simulées touchent la récompense de trois Failles, mais leur surcroît de danger n'est pas dans la courbe.
- Le calcul de menace ignore la vie rendue par les orbes, les attaques tardives et les ennemis restés d'une vague à l'autre.
- Non mesurés : vagues spéciales, coop, partie rapide, taux de victoire. Partie rapide et coop suivent la nouvelle montée.
- `gestion-de-partie.md` (GDD) garde ses anciennes durées et montées ; la décision Q-68 dit encore 0,62.

## Refaire la mesure

    bash unreal/tools/cloud-tests/run.sh courbe_vagues
    BS_COURBE=8 BS_DIFFICULTE=normal BS_CAS=3 BS_SEUL=CourbeVagues.Rapport bash unreal/tools/cloud-tests/run.sh courbe_vagues

`BS_CAS` : 0 données de Godot, 1 vif sans rythme, 2 lent, 3 vif. `BS_ESSAI="damage_growth_per_wave=0.15"` essaie un nombre sans l'écrire.
