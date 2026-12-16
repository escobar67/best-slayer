# Débordement 2v2 : réglages par simulation (lot 2, 2026-12-16, version 2)

Story PVP-LOT2. GDD : `design/gdd/multijoueur-pvp.md` (D2, D5, F-P9 à F-P13, Tuning Knobs).
Outil : `tools/balance/pvp/debordement_sim.gd` (règles pures du jeu + modèle d'équipes `modele_equipes.json`),
lancé par `lancer_sim.gd`. Ce sont des résultats de **modèle**, pas des parties jouées : voir « Limites ».

Trois états comparés avec le même simulateur et les mêmes graines (1 à 60) :

- **avant** : `pvp.json` et écarts de code du lot 1 (`regles=lot1`) ;
- **v1** : premier réglage du lot 2 (seuil 22 → 0 en 88 s, ×4, sans plafond), refusé à la relecture ;
- **v2** : réglage livré (plancher du seuil, baisse lente, ×2, plafond de perte, usure commune).

## Commandes

```
G=<Godot 4.7.2>
# v2 (réglages livrés) : 60 parties par profil, essai d'avance, matrice des stratégies
$G --headless --path . -s res://tools/balance/pvp/lancer_sim.gd -- n=60
$G --headless --path . -s res://tools/balance/pvp/lancer_sim.gd -- n=40 seul=matrice
# avant et v1 : anciens fichiers de données rejoués
git show cc78951:assets/data/pvp.json > /tmp/pvp_lot1.json
git show cd439ed:assets/data/pvp.json > /tmp/pvp_v1.json
$G --headless --path . -s res://tools/balance/pvp/lancer_sim.gd -- n=60 pvp=/tmp/pvp_lot1.json regles=lot1
$G --headless --path . -s res://tools/balance/pvp/lancer_sim.gd -- n=60 pvp=/tmp/pvp_v1.json
# essayer un réglage sans toucher au fichier
$G --headless --path . -s res://tools/balance/pvp/lancer_sim.gd -- n=24 court=1 "essai=foreuse.sudden_drain_per_min=0.15"
```

Stratégie d'invasion des profils : tirée par équipe et par partie.

## Tableau avant / v1 / v2 (60 parties par profil)

« Foreuse » = une Foreuse tombe avant la mort subite ; « Mort subite » = elle tombe pendant ; « Chrono » = fin au
chronomètre final. « 2e boss » = parties qui atteignent le boss commun de 17:30. Rancune : moyenne par équipe.

| Profil | | Médiane | p10 | p90 | Foreuse | Mort subite | Chrono | Nuls | 2e boss | Boss tué | Rancune |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Égales fortes | avant | 25:00 | 21:27 | 25:00 | 0 % | 35 % | 65 % | 10 % | 100 % | 86 % | 2 777 |
| | v1 | 18:14 | 15:57 | 19:54 | 3 % | 92 % | 5 % | 5 % | 82 % | 46 % | 1 914 |
| | **v2** | 18:45 | 17:49 | 18:59 | 0 % | 100 % | 0 % | 12 % | 95 % | 89 % | 1 963 |
| Égales moyennes | avant | 23:10 | 21:22 | 25:00 | 3 % | 60 % | 37 % | 0 % | 100 % | 55 % | 1 943 |
| | v1 | 16:26 | 15:27 | 17:20 | 3 % | 97 % | 0 % | 2 % | 0 % | 52 % | 1 154 |
| | **v2** | 18:23 | 17:23 | 18:41 | 0 % | 100 % | 0 % | 10 % | 87 % | 49 % | 1 327 |
| Forte contre faible | avant | 13:51 | 10:28 | 17:04 | 100 % | 0 % | 0 % | 0 % | 7 % | 58 % | 948 |
| | v1 | 13:00 | 10:29 | 14:27 | 97 % | 3 % | 0 % | 0 % | 0 % | 21 % | 762 |
| | **v2** | 13:15 | 11:32 | 14:36 | 97 % | 3 % | 0 % | 0 % | 0 % | 61 % | 804 |
| Faible contre faible | avant | 16:27 | 13:08 | 18:55 | 100 % | 0 % | 0 % | 0 % | 27 % | 32 % | 841 |
| | v1 | 15:05 | 13:16 | 15:24 | 35 % | 65 % | 0 % | 0 % | 0 % | 14 % | 722 |
| | **v2** | 15:32 | 13:49 | 16:32 | 30 % | 70 % | 0 % | 0 % | 0 % | 45 % | 772 |

Cibles de la relecture (parties égales) et résultat v2 :

| Cible | Fortes | Moyennes | Faibles |
|---|---|---|---|
| Médiane 17 à 19 min | 18:45 | 18:23 | **15:32 (manquée)** |
| 2e boss atteint ≥ 60 % | 95 % | 87 % | **0 % (manquée)** |
| < 10 % au chronomètre | 0 % | 0 % | 0 % |
| +300 PV d'avance à 15:00 → victoire ≥ 65 % | 100 % | 100 % | non mesuré |
| Une mort seule ne fait pas perdre la Foreuse | perte plafonnée à 7 PV/s : 24 s de réapparition = 168 PV au plus (14 %) | | |

Deux équipes faibles entrent en mort subite avec 46 % de leurs PV (elles débordent déjà seules avant 15:00) : leur
partie finit avant le 2e boss. C'est le débordement d'avant 15:00 qui en décide, pas la mort subite.

## L'avance compte-t-elle ? (équipes égales, avance imposée à l'entrée en mort subite)

Victoires de l'équipe en avance :

| | avant | v1 | v2 |
|---|---|---|---|
| Moyennes, +150 PV | 72 % | 68 % | 95 % |
| Moyennes, +300 PV | 75 % | 78 % | 100 % |
| Fortes, +150 PV | 67 % | 67 % | 98 % |
| Fortes, +300 PV | 75 % | 73 % | 100 % |

PV moyens à l'entrée en mort subite (v2) : 91 % (fortes, moyennes), 55 % (forte contre faible), 46 % (faibles).

## Stratégies d'invasion (équipes moyennes, v2, 40 parties par case)

Victoires de la ligne / nuls. « …, Foreuse » = aux Brèches de boss, ignorer le boss et frapper la Foreuse.

| Ligne \ Colonne | deux | un | aucun | deux, Foreuse | un, Foreuse | Pire / meilleure hors miroir |
|---|---|---|---|---|---|---|
| deux envahissent | 35 / 3 | 68 / 3 | 55 / 13 | 58 / 3 | 30 / 3 | 30 % / 68 % |
| un défend, un envahit | 27 / 5 | 38 / 3 | 22 / 13 | 18 / 13 | 10 / 5 | 10 % / 27 % |
| personne n'envahit | 33 / 8 | 68 / 10 | 35 / 43 | 45 / 10 | 65 / 13 | 33 % / 68 % |
| deux, Foreuse | 38 / 5 | 68 / 8 | 58 / 5 | 55 / 13 | 45 / 13 | 38 % / 68 % |
| un, Foreuse | 58 / 0 | 68 / 8 | 33 / 15 | 45 / 5 | 35 / 13 | 33 % / 68 % |

Aucune stratégie ne gagne plus de 60 % contre toutes les autres. « Un défend, un envahit » perd contre toutes
(10 à 27 %) : elle est dominée, à revoir en jeu. À 40 parties, une case est connue à ± 15 points.

Pourquoi `hero_hit_loss` revient à 1 : à 2 (v1), « deux, Foreuse » gagnait 67 à 87 % contre toutes les autres
(24 parties par case) ; à 1,5, 54 à 75 %. À 1, deux envahisseurs sans défense retirent 270 PV par Brèche (22 %).

## Boss commun (secondes pour le tuer, trajet compris)

| | Boss de 11:30, 2 héros | 4 héros | Boss de 17:30, 2 héros | 4 héros |
|---|---|---|---|---|
| Faibles | 39,5 s | 21,5 s | 36,5 s | 20,5 s |
| Moyens | **28,5 s** | 16,5 s | **26,5 s** | 15,5 s |
| Forts | 23,5 s | 13,5 s | 21,5 s | 12,5 s |

`boss_hp_per_h` revient à 1750 (v1 : 2500, soit 36,5 à 39,5 s pour deux héros moyens dans une fenêtre de 45 s).
Cible 25 à 30 s pour deux héros moyens : tenue. Trajet compté : la moitié de `travel_s` (7 s), valeur supposée.

## Envois : pourquoi `max_sent_alive` 20 et `troll_*` 8 / 7 s

Secondes par équipe et par partie pendant lesquelles un envoi voulu est bloqué (v2) :

| Profil | Envois | Bloqué « moitié pleine » | Bloqué « plafond d'envoyés » |
|---|---|---|---|
| Égales fortes | 110 | 16 s | 34 s |
| Égales moyennes | 86 | 25 s | 16 s |
| Forte contre faible | 54 | 141 s | 24 s |
| Faible contre faible | 55 | 194 s | 38 s |

Avec les plafonds d'origine (12 vivants, 5 par minute, 10 s), une équipe restait bloquée « plafond » 144 à 171 s par
partie : sa Rancune ne servait plus. À 20 / 8 / 7 s, le blocage qui reste vient de la moitié adverse pleine (CA-P17),
donc d'une équipe déjà en train de perdre.

## File retenue (monstres de vague au-delà du plafond de 30 par moitié)

Bornée à **une vague de retard** : à la fin d'une vague, les retenus des vagues plus anciennes sont abandonnés. Un
retenu sort avec les PV et dégâts de **sa** vague d'origine. Raison : sans borne, une moitié saturée accumulait une
dette sans fin de monstres ; la moitié pleine paie déjà le débordement maximal, la dette n'ajoutait que de la mémoire.
Le simulateur fait pareil (rien n'apparaît pendant les 8 s de pause, comme `wave_manager._end_wave`).

## Valeurs (`assets/data/pvp.json > modes.debordement`)

| Réglage | Avant | v1 | v2 | Raison du v2 |
|---|---|---|---|---|
| `end.sudden_death_s` / `end.timeout_s` | 1200 / 1500 | 900 / 1200 | 900 / 1200 | inchangé |
| `end.draw_window_s` | (absent) | (absent) | 1,0 | **Règle nouvelle** : nul seulement si les deux Foreuses tombent à moins de 1 s d'écart |
| `foreuse.overflow_threshold` | 18 | 22 | 22 | inchangé |
| `foreuse.sudden_threshold_drop_per_min` | (absent) | 15 | 3 | Baisse lente : 22 → 12 en 3 min 20 |
| `foreuse.sudden_threshold_floor` | (absent) | (absent) | 12 | **Plancher** : une moitié tenue sous 12 monstres ne déborde jamais |
| `foreuse.sudden_death_mult` | 2 | 4 | 2 | Multiplicateur modéré |
| `foreuse.sudden_cap_per_min` | (absent) | (absent) | 0,35 | **Plafond** : 7 PV/s au plus en mort subite |
| `foreuse.sudden_drain_per_min` | (absent) | (absent) | 0,25 | **Règle nouvelle, à valider** : usure commune, voir ci-dessous |
| `foreuse.overflow_per_enemy_s` / `overflow_cap_per_min` | 0,4 / 0,15 | 0,6 / 0,20 | 0,6 / 0,20 | inchangé |
| `foreuse.hero_hit_loss` | 1 | 2 | 1 | Voir la matrice des stratégies |
| `boss_hp_per_h` | 1750 | 2500 | 1750 | Boss commun en 25 à 30 s |
| `max_sent_alive`, `troll_max_per_60s`, `troll_cooldown_s` | 12, 5, 10 | 20, 8, 7 | 20, 8, 7 | Voir « Envois » |
| `centre_boss.partial_rancune_mult`, `breaches.respawn_mult` | (absents) | 0,6, 0,5 | 0,6, 0,5 | inchangé |

### L'usure de mort subite (`sudden_drain_per_min`) : règle ajoutée, à valider

La relecture demandait plancher, baisse lente, multiplicateur modéré et plafond. Avec ces quatre réglages seuls
(plancher 12, baisse 3, ×2, plafond 0,25, sans usure), 80 à 97 % des parties égales fortes ou moyennes finissaient au
chronomètre : deux équipes qui tiennent leur moitié sous 12 monstres ne perdent plus rien. L'usure retire donc aux
**deux** Foreuses 25 % de leurs PV par minute (5 PV/s) en mort subite, plafond compris. Elle ne change pas l'écart
entre les équipes : celle qui a le plus de PV à 15:00 tombe la dernière.

## Limites et réserves

- **La fin ressemble à une horloge.** En v2 les parties égales finissent presque toutes entre 17:23 et 18:59 : c'est
  l'usure qui les termine. Une Foreuse à 91 % tient 3 min 38 sous l'usure seule.
- **Peu de retournement en mort subite.** Marge de rattrapage = plafond − usure = 2 PV/s : 300 PV d'avance donnent
  100 % de victoires, 150 PV 95 à 98 %. La cible (≥ 65 %) est tenue, sans doute trop largement. Baisser l'usure
  (0,15) ou monter le plafond rend du jeu à l'équipe en retard, au prix de parties plus longues.
- **Nuls : 10 à 12 %** des parties égales, surtout « personne n'envahit » des deux côtés (43 % dans cette case). Le pas
  du simulateur (1 s) égale la fenêtre de nul (1 s) : une partie de ces nuls vient du pas, pas de la règle.
- Équipes faibles égales : cibles de durée et de 2e boss manquées (voir plus haut).
- L'absence de stratégie dominante est montrée par la matrice ci-dessus, pas par un test automatique (trop long).
- **Aucune mesure en jeu.** DPS tiré du GDD, rendement de nettoyage d'une vague (`clear_eff`) calé sur une seule
  estimation PvE, taux de mort, durée d'un duel (9 s) et trajets (7 s) **supposés**. Profils = écarts choisis
  (DPS ×1,3 / ×1 / ×0,7), pas des joueurs observés.
- Pas de positions, stratégie fixe par partie, malédictions, cadeau empoisonné, vagues spéciales, objets PvP et
  affixes d'Élite hors modèle. Petits lots : à 60 parties, une part de 50 % est connue à ± 13 points.
- **À vérifier en jeu en premier** : la durée réelle de nettoyage d'une vague à 2 (CA-P19), puis le ressenti de
  l'usure de mort subite.
