# Équilibrage et cohérence des augments refaits — 2026-11-13

> **Statut** : relecture indépendante, propositions. Rien n'est décidé tant que le créateur ne l'a pas validé.
> **Méthode** : lecture seule. Jeu non lancé, **aucun test GdUnit4 exécuté**, **`git diff` non exécuté** (pas de shell
> dans cette session) : j'ai lu l'état actuel des fichiers, pas le différentiel. Tous les chiffres sont **calculés**
> (une cible sauf mention, 60 ticks/s), à confirmer en arène.
> **Lu** : `loot_items.json` (objets, `special_params`, `budget`, `power_budget`), `stats.json` (plafonds des nouvelles
> stats), `heroes/{fantassin,breche,severe,demain_9}.json`, `player.gd` (recharges, rouille, dégâts subis, kills, Second
> souffle, ultime, sauvegarde), `roster_kit.gd` (garde, sceau, Aller-retour, ultimes), `hero_kit.gd`, `boomerang.gd`,
> `loot_offer.gd` (familles), `art-bible.md` §1 et §4, `revue.md`, `data_manifest.json` (`data_version` 10).
> **Non évalué (NOT ASSESSED)** : cadence de kills par minute (Cape, Sablier) ; recul réel des ennemis (Premier pas É) ;
> taux de réussite d'une parade à 0,17 s (Parade parfaite). Ces trois points ne sont pas « bons », ils sont inconnus.

## 0. Référence de valeur réelle

DPS de base (revue §1) : Fantassin 53,6 · Brèche 63,3 · Sévère ≈ 60 · Demain-9 74,6.
Repère de comparaison : une carte générique de même rareté (Frénésie rare +25 % de vitesse d'attaque ≈ +20 % DPS ;
Cœur de Réacteur épique ≈ +50 %). Une carte de kit qui crée une décision est jugée **au budget** entre 40 % et 150 % de
ce repère, **trop faible** sous 40 %, **trop forte** au-dessus de 150 % ou si elle ouvre une boucle. Les cartes d'ultime
(une fois par 60-90 s) sont jugées à part : leur part du DPS est toujours petite, on juge le moment créé.

## 1. Budget

### 1.1 Points nominaux (`budget.unit`, tolérance ±25 %)

| Carte | Rareté (pts) | Calcul | Points | Écart |
|---|---|---|---|---|
| Tranche rouillée R | 2 | 2 / 1,0 | 2,0 | 0 % |
| Tranche rouillée É | 5 | 3 / 1,0 + 0,36 / 0,18 | 5,0 | 0 % |
| Tempête de rouille L | 8 | effet 8 | 8 | 0 % |
| Parade parfaite R | 2 | 0,17 / 0,07 | 2,43 | +21 % |
| Parade parfaite É | 5 | 0,27 / 0,07 | 3,86 | −23 % |
| Citadelle chargée L | 8 | 3 / 0,375 | 8,0 | 0 % |
| Soufflet ardent R / É | 2 / 5 | 1 / 0,5 ; 2 / 0,5 | 2 / 4 | 0 / −20 % |
| Braise contenue R / É | 2 / 5 | 1 / 0,5 ; 2 / 0,5 | 2 / 4 | 0 / −20 % |
| Chute ardente R | 2 | 1 / 0,5 | 2 | 0 % |
| Premier pas R / É | 2 / 5 | 1 / 0,5 ; 2 / 0,5 | 2 / 4 | 0 / −20 % |
| Boucle temporelle SR / L | 3 / 8 | 0,35 / 0,1 ; 0,7 / 0,1 | 3,5 / 7 | +17 / −12,5 % |
| Temps rendu R / É | 2 / 5 | 1 / 0,5 ; 2 / 0,5 | 2 / 4 | 0 / −20 % |
| Trois temps L | 8 | effet 8 | 8 | 0 % |
| Cape (Second souffle) L | 8 | effet 8 | 8 | 0 % |

**Toutes passent la tolérance nominale**, mais les unités des stats de kit ont été choisies pour que la carte tombe
juste : le budget nominal ne mesure rien ici. Exemple : `recall_cut_mult` unité 0,18 = 1 point pour +1,1 dégât une fois
par lancer (≈ 0,3 dps, soit 0,5 % du DPS du Fantassin). La colonne qui compte est la suivante.

Hors sujet mais à noter : `budget.unit.armor` = 15 et `power_budget.stat_units.armor` = 20 — deux blocs de budget
divergent dans le même fichier (préexistant).

### 1.2 Valeur réelle

| Carte | Calcul (données des kits) | Gain réel | Verdict |
|---|---|---|---|
| **Tranche rouillée R** | Le coup armé pose 1 + 2 = 3 marques (= `max_marks`) sur chaque cible de l'arc. Une cible au corps à corps atteint déjà 3 marques avec le combo → **≈ 0 % mono-cible**. Groupe de 4 dans l'arc : ≈ +2 marques × 8 × 4 + éclats ≈ +140 dégâts par cycle de lancer | 0 % mono ; ≈ +20 % en groupe | Au budget (carte de groupe, décision : rappel manuel) |
| **Tranche rouillée É** | 1 + 3 = 4 marques, **plafonnées à 3** sans Rouille profonde : la marque de plus est perdue. `recall_cut_mult` +0,36 → bonus du coup armé 6 → **8,16** (+2,2 dégâts), pas « 36 % plus fort » | ≈ R + 1 % | **Trop faible pour 5 points, texte faux** → correction n° 1 |
| **Tempête de rouille L** | Les lames d'ultime (8 × 18) posent 3 marques **au lieu d'arracher** : on perd le bonus d'arrachement de l'ultime (jusqu'à 24 par cible déjà marquée) ; on gagne un lancer gratuit (12 × 2 + 24 par cible sur la ligne) et les éclats. Par ultime (≈ 75 s) : ≈ +50 dégâts mono, ≈ +280 en groupe dense | ≈ +1 % mono ; ≈ +5-7 % groupe | **Trop faible**, et cache un malus → correction n° 6 |
| **Parade parfaite R** | Stock = plafond 32 au lieu de ≈ 10 : +22 par rempart × 2 remparts = +44 par cycle de 5 s = +8,8 dps (+14 %) si réussie à chaque fois ; ≈ +7 % à 50 % de réussite (non mesuré) | +7 à +14 % | Au budget |
| **Parade parfaite É** | Fenêtre 10 → 16 ticks : même gain par réussite, seul le taux de réussite monte (≈ +3 % de plus que R) | ≈ +10-14 % | **Trop faible pour 5 points** → correction n° 2 |
| **Citadelle chargée L** | +3 × stock (≤ 96) par cible, puis 1,2 s de garde ; le lancer de remparts pendant cette garde est une **relance gratuite** (pas de recharge, `player.gd` l. 1082) : avec Parade, 2 × 58. ≈ +212 par cible et par ultime | ≈ +4,5 % mono ; ≈ +5-8 % groupe ; + 1,2 s de 75 % de réduction | Faible en DPS, comme toutes les cartes d'ultime ; crée un vrai combo (garde → ultime → garde → lancer). Garder, valider en jeu |
| **Soufflet ardent R / É** | +1 / +2 pulsations de 12 en zone, sceau toutes les 4,8 s : +2,5 / +5 dps | +4 % / +8 % mono, × cibles en groupe | Faible seul, au budget avec Braise contenue (moteur de synergie) |
| **Braise contenue R** | Détoner tôt : 12 + 26 + 2 × 12 = 62 au lieu de 36-50 : +12 à +26 par sceau | +4 à +9 % | Au budget (répare l'inversion) |
| **Braise contenue É** | ×2 (la revue proposait ×1,5) : 12 + 26 + 48 = 86 | +12 à +17 % | Au budget ; texte faux sur les flammèches → correction n° 3 |
| **Soufflet É + Braise É (+ Flammèches)** | 4 pulsations restantes × 12 × 2 + 12 + 26 = **134** d'un coup (158 avec R + É de Soufflet, `braise_pulses_add` plafonné à 3), + 4 salves de flammèches | ≈ +35-45 % mono, zone | Fort pour 3 épiques (15 points), pas cassé : borné par la recharge 4,8 s |
| **Chute ardente R** | Recharge du sceau −1 s sur 4,8 (+26 % de sceaux si répété) + détonation à distance | ≈ +5 % | Au budget (décision : sceau → saut) |
| **Premier pas R** | Garantit la marque du retour (+12 par cible traversée). La rotation de base suppose déjà un retour marqué | ≈ 0-5 % mono ; +10-15 % en ligne | Au budget ; surtout un **activateur** de Boucle et Temps rendu |
| **Premier pas É** | + 23 × 0,5 = 11,5 par cible à l'aller | ≈ +8 % | Au budget ; recul à vérifier (§3) |
| **Boucle temporelle SR** | Retour marqué : −1,26 s → cycle ≈ 2,35 s au lieu de 3,6 : compétence 9,7 → 14,9 dps | ≈ +7 % | Au budget |
| **Boucle temporelle L** | −2,52 s, plancher 1,0 s atteint à chaque retour : cycle ≈ 1,4 s, compétence 35 / 1,4 = 25 dps | **≈ +20 % mono**, +30 % avec Premier pas É, bien plus en ligne | Haut du budget, la plus forte légendaire de kit. OK seule ; voir la boucle de soin (§2) |
| **Temps rendu R / É** | Réserve remplie (8 / 12 PV) à chaque retour marqué : +2,2 / +3,3 PV/s d'offre au rythme de base (6 PV/s) | +37 % / +55 % de soin soutenu | Au budget seule ; **trop forte avec Boucle L** (§2) → correction n° 4 |
| **Trois temps L** | Échos ×1,5 (+9 par écho et par cible) + marques + recharge remise à 0 : ≈ +70 par cible et par ultime | ≈ +1-2 % | Faible comme les autres cartes d'ultime. Le rayon d'écho 1,65 → 2,0 prévu par la revue n'a pas été appliqué |
| **Cape (Second souffle)** | Par déclenchement : coup mortel annulé, 1,5 s d'invulnérabilité, onde 15 dégâts, puis soin 60 % des dégâts infligés plafonné à 50 % des PV max (Fantassin 50, Brèche 82, Sévère 41, Demain-9 38). Fréquence = 1 / 30 kills | Dépend de la cadence de kills : **NOT ASSESSED** | Voir §2 et « à valider » |

## 2. Combos et garde-fous (vérifiés dans le code)

| Combo | Garde-fou trouvé | Verdict |
|---|---|---|
| **Boucle temporelle + Mesure d'avance + Sablier** | Les trois passent par `HeroKit.cooldown_after_cut(..., skill.cooldown_cut_floor = 1,0)` (`player.gd` l. 533, l. 970, l. 1335). Cycle minimal = trajet + 1,0 s. | **Tient.** Exception assumée : `reset_skill_cooldown()` (Trois temps, l. 538) ignore le plancher, une fois par ultime. |
| **Boucle L + Premier pas + Temps rendu É** | Aucun. Retour marqué garanti toutes les ≈ 1,4 s → réserve +12 PV à chaque fois : offre 6 + 12 / 1,4 ≈ **14,6 PV/s** > demande d'omnivampirisme (12 % × 75-100 dps ≈ 9-12 PV/s). La réserve, seule limite du passif, disparaît : **≈ 12-16 % des PV max par seconde** tant qu'il y a une cible. | **Quasi sans fin** → correction n° 4 (temps de recharge interne = recharge de base 3,6 s) |
| **Parade parfaite + Citadelle chargée + Blindage réactif** | Stock plafonné (`impact_cap` 32 × `rempart_guard_mult`) ; parade une fois par garde (`_guard_posed_at = -100`) ; ticks de zone exclus (`soft`, `hero_kit.gd` l. 139) ; armure plafonnée (`guard_armor_cap` × niveau) ; R + É de Parade bornés à 0,3 s (`stats.json`). La garde de sortie de Citadelle donne une relance gratuite, une fois par ultime. | **Tient.** Pas de jauge qui se remplit seule. |
| **Second souffle + Temps volé (Demain-9)** | Riposte plafonnée à 50 % des PV max par déclenchement (38 PV) ; réserve 8 PV + 6 PV/s. ≈ 70 PV sur 76 en 4 s au mieux. Réarmement 30 kills. | **Borné par déclenchement.** Risque réel ailleurs : en vague dense (1-2 kills/s) la cape se réarme toutes les 15-30 s, soit une quasi-immortalité tant qu'on tue — cadence non mesurée. L'onde du Second souffle compte comme coup (soin immédiat ≈ 9 PV par ennemi touché) et ses kills avancent déjà le réarmement. |
| **Tempête de rouille + Boomerang Jumeau** | La première lame arrache toutes les marques (`take_all`) : les suivantes n'ont rien à arracher. Plafond de réduction par lancer partagé (`_rust_cut_left`, 2,4 s). Verrou d'éclats 5 s ≥ durée de marque 4 s. | **Tient.** Attention : si « Rouille profonde renforcée » (+1,5 s de marque par exemplaire, prévue) arrive, la marque durera 7 s > verrou 5 s → indexer `burst_gain_lock` sur `mark_duration` à ce moment-là. |
| **Tempête de rouille + Lame de renfort** | **Lame de renfort n'a pas été retirée** (`blade_count_epique`, `max_stacks` 0 = illimité, `stats.json` `blade_count_add` max 99) alors que la revue la retirait. Pas de boucle de recharge (arrachement non cumulable), mais nombre de lames sans borne. | → correction n° 5 |
| **Tranche rouillée + plafond par lancer** | `cooldown_cut_max_per_throw` 2,4 s (la revue proposait 1,5). Lancer 4,0 s, rappel tôt (0,6 s), −2,4 s, puis rattrapage ×0,5 : lame prête 0,5 s après le rattrapage (0,9 s avec 1,5). Sans rouille : 1,7 s. | Acceptable : le rattrapage domine déjà. À sentir en jeu. |
| Jauge d'ultime du Fantassin | Éclats verrouillés 5 s après l'ultime ; `gain_hit` des éclats non verrouillé : ≈ +16 % de jauge pour un lancer dans 8 ennemis. | Pas de boucle. |

## 3. Cohérence texte / code / style

| Carte | Écart | Gravité |
|---|---|---|
| Tranche rouillée É | « frappe 36 % plus fort » : le code multiplie le **bonus** de 6 (`_return_cut_bonus`, l. 922) → +2,2 dégâts. La 3e marque est perdue sans Rouille profonde (plafond 3). | Texte faux → n° 1 |
| Braise contenue É | « ajoute deux fois ses pulsations restantes … flammèches comprises » : les dégâts sont doublés, **les flammèches non** (`for i in pulses_left`, `roster_kit.gd` l. 322). | Texte faux → n° 3 |
| Soufflet ardent R / É | « (flammèches comprises) » : il n'y a de flammèches qu'avec l'augment Flammèches. | Mineur : « et leurs flammèches, si tu en as » |
| Chute ardente | « rend 1 s de recharge » : de quoi ? Le code rend au sceau, et seulement si un sceau est actif. | Mineur : « rend 1 s de recharge au sceau » |
| Tempête de rouille | « au lieu de l'arracher » : c'est un malus caché (perte du bonus d'arrachement de l'ultime). « ta lame est prête aussitôt » : faux si la lame est encore en vol (le clic devient un rappel). | → n° 6 |
| Boucle temporelle | Le plancher de 1 s n'est pas dit ; en L la carte revient à « recharge ramenée à 1 s ». | Acceptable |
| Parade parfaite, Citadelle, Premier pas, Temps rendu, Trois temps, Cape | Texte conforme au code. | — |
| Noms | Tranche/Tempête de rouille (soldat rouillé), Parade parfaite/Citadelle chargée (rempart), Soufflet ardent/Braise contenue/Chute ardente (feu), Premier pas/Boucle temporelle/Temps rendu/Trois temps (temps) : tous dans le style du héros. | OK |
| Pièce de kit | Tranche `skill`, Tempête `ultimate`, Parade `skill`, Citadelle `ultimate`, Soufflet/Braise `skill`, Chute `attack`, Premier pas/Boucle `skill`, Temps rendu `passive`, Trois temps `ultimate` : cohérent avec l'endroit où le code se branche. | OK |
| Couleurs | Second souffle en or : conforme (bible §4 : « or = sauvetage »). Chute ardente orange : conforme. Rouille orange : conforme (« Rouille mordante »). **Temps rendu** : flash `Color(0.55, 1.0, 0.7)`, très proche du vert acide `#6CFF4F` des tirs ennemis (`roster_kit.gd` l. 541). Parade parfaite : anneau crème `(1.0, 0.93, 0.7)` proche de l'or récompense, mineur. | Temps rendu → n° 7 |

**Défauts de code**

- `roster_kit.gd > reset()` (l. 489) remet `_heal_reserve` à la capacité de base (8) au lieu de `_heal_capacity()` (12 avec Temps rendu É) → n° 8.
- Premier pas É : `_hit` applique un recul fixe de 5,0 depuis le point de départ de l'aller (codé en dur dans `_hit`, l. 764) ; les cibles marquées peuvent sortir de la ligne du retour et le bonus est perdu. À vérifier en jeu (recul réel des ennemis non lu).
- Valeurs codées en dur dans les effets (couleurs et rayons d'anneaux) : présentation, toléré par le projet.
- Parade R + É, Boucle SR + L, Temps rendu R + É, Braise R + É se cumulent (la `family` n'empêche que deux cartes de la même famille dans une même offre, `loot_offer.gd` l. 27) ; les plafonds de `stats.json` bornent le total, mais la seconde carte prise peut ne presque rien valoir (ex. Boucle SR puis L : 1,05 plafonné à 0,7). L'exclusion `at_cap` ne joue que si la stat est déjà au plafond.
- Déterminisme : aucun tirage dans le nouveau code (compteurs et horloges seulement). Autorité : dégâts, soins et jauge passent par `on_damage`, `on_enemy_killed`, `_on_hit_landed_for_ult`, qui ne tournent que sur le serveur. OK.
- Sauvegarde : `breath_kills_left` et `guard_armor` sauvegardés, ancienne clé `last_breath_used` reprise. Non sauvegardés (transitoires, acceptable) : riposte en cours, verrou d'éclats, stock de garde, réserve de Temps volé.
- `data_version` = 10 (le HANDOFF cite 9 en dernier) : incrément fait, non vérifié par différentiel.

## 4. Corrections à appliquer maintenant

| # | Fichier, clé | Ancien → nouveau |
|---|---|---|
| 1 | `loot_items.json` > `recall_rust_marks_epique` | `stats` `{recall_rust_marks 3, recall_cut_mult 0.36}` → `{recall_rust_marks 2, recall_cut_mult 1.0}` ; texte → « Le coup armé par le rappel pose 2 marques de rouille de plus et son bonus passe de +6 à +12. » ; `budget.unit.recall_cut_mult` 0.18 → 0.33 (2 + 3 = 5 points ; seule carte qui utilise cette stat) |
| 2 | `loot_items.json` > `perfect_guard_epique` | `rarity` `epique` → `super_rare`, `perfect_guard_time` 0.27 → 0.25 (3,57 points, +19 %) ; texte « 0,25 s ». Garder l'`id` (sauvegardes) |
| 3 | `loot_items.json` > `seal_contained_epique` > `description` | → « Faire détoner le sceau ajoute deux fois les dégâts de ses pulsations restantes ; leurs flammèches partent aussitôt. » |
| 4 | `roster_kit.gd` l. 539 + `demain_9.json` > `passive` | Temps rendu au plus une fois par `passive.return_reserve_icd` = 3.6 s : `if player.stat("return_reserve") > 0.0 and _clock >= _reserve_ready_at:` puis `_reserve_ready_at = _clock + float(_runner_passive.get("return_reserve_icd", 3.6))` (nouvelle variable, remise à 0 dans `reset()`) |
| 5 | `loot_items.json` > `blade_count_epique` ; `stats.json` > `blade_count_add.max` | Retirer la carte comme prévu par la revue (et `heroes_kit_items_test.gd` l. 117), **ou** à défaut `max_stacks` 0 → 1 et `max` 99 → 2 |
| 6 | `player.gd > blade_rust` l. 1748-1750 | Arracher puis reposer : `var bonus := rust_rip(enemy, false)` ; `_add_rust(enemy, …marks…)` ; `return bonus`. Texte → « Les lames de la Tempête arrachent la rouille puis la reposent ; ta lame est rechargée. » |
| 7 | `roster_kit.gd` l. 541 | `Color(0.55, 1.0, 0.7, 0.85)` → `Color(accent, 0.85)` (pas de vert hors tirs ennemis) |
| 8 | `roster_kit.gd > reset()` l. 489 | `_heal_reserve = float(_runner_passive.get("heal_capacity", 0.0))` → `_heal_reserve = _heal_capacity()` |

Chaque correction de données incrémente `data_version` (10 → 11 une seule fois pour le lot). Tests à ajouter dans
`tests/unit/heroes/` : n° 4 (deux retours marqués à 1,4 s d'écart : un seul remplissage), n° 6 (lame d'ultime sur une
cible à 3 marques : bonus 24 renvoyé et 3 marques posées), n° 8 (réserve = 12 après `reset()` avec Temps rendu É).

## 5. À valider en jeu par le créateur

1. **Second souffle et cadence de kills** : compter les déclenchements sur une partie complète. Au-delà de 4 par partie,
   ajouter un plancher de temps (`special_params.last_breath.recharge_min_time`, ex. 30 s) ou passer `recharge_kills`
   30 → 40.
2. **Parade parfaite** : taux de réussite à 0,17 s (R) et 0,25 s (SR) contre Faucheur et Tank, depuis la caméra de jeu.
3. **Premier pas É** : après l'aller, le retour touche-t-il encore les cibles repoussées ? Sinon recul 0 sur l'aller.
4. **Boucle temporelle L** : le cycle Aller-retour à 1,4 s est-il lisible avec 6+ ennemis (traînées, marques) ?
5. **Citadelle chargée** : le joueur comprend-il qu'il peut relancer les remparts pendant la garde de sortie ?
6. **Chute ardente** : la fenêtre sceau → saut (≈ 0,8 s, 1,5 s avec Soufflet) est-elle atteignable sans y penser ?
7. **Trois temps / Tempête de rouille / Citadelle chargée** : les trois légendaires d'ultime valent ≈ 1-5 % du DPS ;
   le moment créé suffit-il ? Sinon appliquer le rayon d'écho 1,65 → 2,0 prévu par la revue (Trois temps).
8. **Plafond de réduction par lancer 2,4 s** (au lieu de 1,5 dans la revue) : la lame revient prête 0,5 s après le
   rattrapage en groupe ; sentir si le Fantassin lance trop souvent.

Reproduire : arène de test avec une vague de 8 ennemis, chaque héros, cartes ajoutées par la console de debug ; tests
`godot --headless -s -d --remote-debug tcp://127.0.0.1:0 res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests --ignoreHeadlessMode`.
