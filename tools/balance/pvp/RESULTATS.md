# Débordement 2v2 : réglages par simulation (lot 2, 2026-12-16)

Story PVP-LOT2. GDD : `design/gdd/multijoueur-pvp.md` (D2, D5, F-P9 à F-P13, Tuning Knobs).
Outil : `tools/balance/pvp/debordement_sim.gd` (règles pures du jeu + modèle d'équipes `modele_equipes.json`),
lancé par `lancer_sim.gd`. Ce sont des résultats de **modèle**, pas des parties jouées : voir « Limites ».

## Commandes

```
G=<Godot 4.7.2>
# après (réglages livrés), 60 parties par profil = 240 parties, plus la matrice des stratégies (9 × 60)
$G --headless --path . -s res://tools/balance/pvp/lancer_sim.gd -- n=60
# avant (pvp.json du lot 1 et code du lot 1 : file retenue jetée, envois hors plafond de moitié)
git show 990a7c8:assets/data/pvp.json > /tmp/pvp_avant.json
$G --headless --path . -s res://tools/balance/pvp/lancer_sim.gd -- n=60 pvp=/tmp/pvp_avant.json regles=lot1
# essayer un réglage sans toucher au fichier
$G --headless --path . -s res://tools/balance/pvp/lancer_sim.gd -- n=24 court=1 "essai=foreuse.overflow_threshold=20;end.timeout_s=1300"
```

Graines 1 à 60, mêmes graines avant et après. Stratégie d'invasion des profils : tirée par équipe et par partie parmi
« deux », « un », « aucun ».

## Tableau avant / après (60 parties par profil)

« Foreuse » = une Foreuse tombe avant la mort subite ; « Mort subite » = elle tombe pendant ; « Aux % » = fin au
chronomètre final. Rancune dépensée : moyenne par équipe et par partie.

| Profil | | Médiane | p10 | p90 | Foreuse | Mort subite | Aux % | Chute 15-20 min | Chute 9-15 min | Boss tué | Rancune dépensée |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Égales fortes | avant | 25:00 | 21:27 | 25:00 | 0 % | 35 % | 65 % | 0 % | 0 % | 86 % | 2 777 |
| | **après** | 18:14 | 15:57 | 19:54 | 3 % | 92 % | 5 % | 92 % | 3 % | 46 % | 1 914 |
| Égales moyennes | avant | 23:09 | 21:22 | 25:00 | 3 % | 60 % | 37 % | 3 % | 0 % | 55 % | 1 942 |
| | **après** | 16:26 | 15:27 | 17:20 | 3 % | 97 % | 0 % | 97 % | 3 % | 52 % | 1 154 |
| Forte contre faible | avant | 13:51 | 10:21 | 17:04 | 100 % | 0 % | 0 % | 37 % | 63 % | 58 % | 945 |
| | **après** | 13:00 | 10:28 | 14:27 | 97 % | 3 % | 0 % | 3 % | 97 % | 21 % | 762 |
| Faible contre faible | avant | 16:27 | 13:13 | 18:55 | 100 % | 0 % | 0 % | 72 % | 28 % | 33 % | 846 |
| | **après** | 15:05 | 13:16 | 15:24 | 35 % | 65 % | 0 % | 65 % | 38 % | 14 % | 722 |

Cibles : égales → chute entre 15 et 20 min dans ≥ 60 % des parties (92 %, 97 %, 65 %) et < 10 % aux % (5 %, 0 %, 0 %) ;
forte contre faible → fin entre 9 et 15 min (97 %, l'équipe forte gagne 100 %).
Le constat de l'audit extérieur est confirmé par le modèle pour les équipes égales fortes et moyennes (65 % et 37 % de
parties finies aux % à 25:00, aucune chute avant 20 min) ; il ne l'est pas pour les équipes faibles, qui débordaient
déjà seules.

## Stratégies d'invasion (équipes moyennes, 60 parties par case, après)

Victoires de la ligne / nuls, durée médiane.

| Ligne \ Colonne | deux | un | aucun |
|---|---|---|---|
| deux envahissent | 45 % / 2 %, 14:44 | 47 % / 5 %, 15:34 | 33 % / 2 %, 16:25 |
| un défend, un envahit | 57 % / 2 %, 15:33 | 42 % / 2 %, 16:23 | 55 % / 2 %, 16:35 |
| personne n'envahit | 60 % / 3 %, 16:24 | 47 % / 2 %, 16:33 | 37 % / 32 %, 16:43 |

Aucune stratégie ne gagne plus de 60 % contre une autre (avant : « aucun » gagnait 82 % contre « deux » et 73 % contre
« un »). « Deux » reste la plus risquée (33 % contre « aucun »). Sur la diagonale, l'écart à 50 % est du bruit
d'échantillon (60 parties) : le modèle est symétrique (vérifié sur 300 parties, 47 % / 53 %).

## Boss commun

Secondes pour le tuer, hors trajet (`Sim.boss_kill_seconds`) :

| | Boss de 11:30, 2 héros | 4 héros | Boss de 17:30, 2 héros | 4 héros |
|---|---|---|---|---|
| Faibles, avant → après | 36 → 51 s | 18 → 26 s | 33 → 46 s | 17 → 24 s |
| Moyens, avant → après | 25 → **36 s** | 13 → 18 s | 23 → **33 s** | 12 → 17 s |
| Forts, avant → après | 20 → 28 s | 10 → 14 s | 18 → 25 s | 9 → 13 s |

Deux héros moyens le tuent en 33 à 36 s (cible 30 à 40 s) dans une fenêtre de 45 s. Deux héros faibles n'y arrivent
plus seuls : ils touchent alors la récompense partielle (Rancune × 0,6 × part des PV retirés), sans réparation ni offre.
Le taux de boss tué baisse (colonne « Boss tué ») : c'est voulu par la cible de 30 à 40 s, à surveiller en jeu.

## Valeurs changées (`assets/data/pvp.json > modes.debordement`)

| Réglage | Avant | Après | Raison |
|---|---|---|---|
| `end.sudden_death_s` | 1200 | 900 | Aucune Foreuse ne tombait avant 20 min entre équipes égales ; la mort subite ouvre la fenêtre 15-20 min |
| `end.timeout_s` | 1500 | 1200 | Fin au plus tard à 20 min (cible) |
| `foreuse.sudden_threshold_drop_per_min` | (absent) | 15 | **Règle nouvelle** : le seuil baisse en mort subite ; sans elle, deux équipes fortes qui restent chez elles ne débordent jamais (54 à 96 % aux % dans les essais de 24 parties sans cette règle ou avec une baisse lente) |
| `foreuse.sudden_death_mult` | 2 | 4 | Équipes fortes égales : 16 % aux % à ×3, 6 % à ×4 (essais de 50 parties) |
| `foreuse.overflow_threshold` | 18 | 22 | Moins de chutes avant 15 min entre équipes faibles égales (50 % des parties à 20, 35 % à 22, essais de 24 à 50 parties) |
| `foreuse.overflow_per_enemy_s` | 0,4 | 0,6 | Pèse surtout en mort subite (avant, le plafond par minute le borne) |
| `foreuse.overflow_cap_per_min` | 0,15 | 0,20 | Forte contre faible : fin à 13:00 au lieu de 15:49 une fois la moitié faible saturée |
| `foreuse.hero_hit_loss` | 1 | 2 | Une Brèche retirait ≤ 11 % ; l'invasion redevient un vrai choix (2 envahisseurs sans défense : jusqu'à 12 PV/s, 6 si la Foreuse est défendue) |
| `max_sent_alive` | 12 | 20 | 12 < seuil : les envois seuls ne pouvaient pas faire déborder |
| `troll_max_per_60s` / `troll_cooldown_s` | 5 / 10 s | 8 / 7 s | Les équipes fortes étaient bornées par le nombre d'envois, pas par la Rancune |
| `boss_hp_per_h` | 1750 | 2500 | Boss tué en 33-36 s par 2 héros moyens (25 s avant) |
| `centre_boss.partial_rancune_mult` | (absent) | 0,6 | **Règle nouvelle** : récompense partielle au prorata si le boss se retire |
| `breaches.respawn_mult` | (absent) | 0,5 | **Règle nouvelle** : une mort en Brèche (16-24 s) mangeait la moitié de la fenêtre de 45 s |

## Limites du modèle

- **Aucune mesure en jeu.** Le DPS vient du GDD (A1, build PVP-niveaux, 60 % du temps à frapper), le rendement de
  nettoyage d'une vague (`clear_eff`) est calé sur une seule estimation PvE (`production/audits/2026-11-30-equilibrage.md`),
  les taux de mort, la durée d'un duel (9 s) et les temps de trajet (7 s) sont **supposés**. Les trois profils
  (fort, moyen, faible) sont des écarts choisis (DPS ×1,3 / ×1 / ×0,7), pas des joueurs observés.
- Pas de positions : « défendue » = un défenseur vivant chez lui ; pas de combat entre héros dans la fosse du boss ; les
  envahisseurs restent jusqu'à la fermeture.
- Stratégie fixe par partie (pas d'adaptation), envois à tour de rôle comme les bots du jeu ; malédictions, cadeau
  empoisonné, vagues spéciales, objets PvP, affixes d'Élite et dégâts des Pétards sur les héros : hors modèle.
- Pas d'une seconde ; un Pétard explose seul après 6 s.
- Les résultats « avant » rejouent les anciens réglages avec les deux écarts de code du lot 1 (`regles=lot1`), pas le
  reste du code d'alors.
- Petits lots : à 60 parties, une part de 50 % est connue à ± 13 points.
- **À vérifier en jeu en premier** : la durée réelle de nettoyage d'une vague à 2 (CA-P19), qui décide de tout le
  reste ; le ressenti de la mort subite à 15:00 (seuil 22 → 0 en 1 min 28) ; le boss commun pour deux joueurs faibles.
