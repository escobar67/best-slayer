# Revue des augments de kit et des effets génériques — 2026-11-13

> **Statut** : propositions. Rien n'est décidé tant que le créateur ne l'a pas validé.
> **Méthode** : lecture seule, jeu non lancé, aucun test exécuté. Les chiffres sont **calculés** (une cible, combo
> enchaîné, 60 ticks/s) à partir des données et du code ; à confirmer en arène.
> **Lu** : `loot_items.json`, `stats.json`, `heroes/*.json`, `roster_kit.gd`, `player.gd` (dash, attaques, dégâts subis,
> kills, lame, ultime, rouille), `boomerang.gd`, `severe_crescents.gd` (en-tête), `hero_kit.gd`, `rust_marks.gd`,
> `kit_bolts.gd` (signatures), `levelup_model.gd` (`tags_for`), GDD Objets F2 bis à F5, audit du 2026-11-12 (5 fichiers).
> **Non lu** : `enemy_base.gd` (recul et résistances), cadence réelle des kills, taille de La Fonderie.

## 0. Ce qui a changé depuis l'audit du 12 (vérifié dans le code, à ne pas redemander)

| Correction | État |
|---|---|
| Cartes au plafond de stat exclues des offres | Fait (`item_database.gd` l. 77, `at_cap` / `at_floor`) |
| Étiquette de pièce de kit sur la carte | Fait (`levelup_model.gd` > `tags_for`, `KIT_TAG_KEYS`) |
| « Tempo volé » renommé « Mesure d'avance » + plancher `cooldown_cut_floor` 1,0 s | Fait (`demain_9.json`, `player.gd` l. 941-947) |
| Tessons et flammèches hors jauge d'ultime | Fait (`severe.json > ultimate.tags`) |
| Recul des flammèches à 0 | Fait (`skill.ember_knockback`) |
| Seuil d'éclat de rouille séparé du maximum | Fait (`rust_marks.gd > add_mark(limit, burst_threshold)`) |
| Passif de Brèche étalé (0,005 → 0,0034) et `armor_power_mult` borné à 2,0 | Fait |
| `kit_offer_chance` 0,6 → 0,3 | Fait (GDD F2 bis) |
| Seconde Couronne : portée ×1,4 pour rattraper les cibles repoussées | Fait, **toujours à vérifier en jeu** |

## 1. Évaluation

DPS de base (rotation F1, audit du 12) : Fantassin 53,6 · Brèche 63,3 · Sévère ≈ 60 · Demain-9 74,6.
« Décision » = la carte change-t-elle ce que le joueur fait ou vise ? Sans décision, la carte doit au moins valoir son
budget en chiffres ; sinon elle sort.

### 1.1 Fantassin

| Augment | Effet réel | Décision créée | Verdict |
|---|---|---|---|
| Boomerang Jumeau SR (`twin_boomerang`) | +1 lame à 22°. Une cible : la 2e lame passe à ≈ 2 m de côté à 5 m, rayon 1,4 → manque. Groupe : +100 % de la lame ≈ **+11 % du DPS** | Faible (viser un groupe) | **GARDER** (SR, max 3) |
| Lame de renfort É (`blade_count_add`) | **Exactement le même effet** que Jumeau, pour 5 points au lieu de 3 | Aucune | **RETIRER** (doublon strictement plus cher) |
| Lame voyageuse R/É | 13 → 15,3 / 18,2 m. 0 % sur une cible à moins de 13 m | Aucune | **RETIRER** (remplacée par Assaut rouillé, §3) |
| Rappel fulgurant R/É | Retour 12 → 14,4 / 17,4 : **+1,1 % / +2,5 %** du DPS | Aucune | **RETIRER** |
| Lame en résonance R/É | Coup armé +6 → +8,2 / +10,8, une fois par lancer : **≈ +1 %** | Aucune nouvelle (renforce une boucle trop chère) | **REFAIRE** → Tranche rouillée (§3) |
| Tempête élargie É | 8 → 12 lames. Une cible : 0. Groupe : +50 % de couverture, une fois par ultime (60-90 s) | Aucune | **GARDER** (épique, lisible) ; la vraie carte d'ultime est Tempête de rouille |
| Rouille profonde SR (×2) | 4e marque : +8 et −0,3 s par arrachement, si 4 coups en 4 s : **≈ +8 %** pour 3 points (≈ 1 point réel) | Faible | **RENFORCER** : rareté SR → rare, et `passive.mark_duration` +1,5 s par exemplaire (nouvelle stat `rust_duration_add`) |
| Rallonge d'énergie R/É | 2,8 → 3,22 / 3,78 m, arc +32 % / +82 % de surface, renvoi d'orbes plus large | Placement contre le Faucheur | **GARDER** (seule carte de stat acceptée : effet visible sur l'épée, sert la mêlée) |

### 1.2 Brèche

| Augment | Effet réel | Décision | Verdict |
|---|---|---|---|
| Arches télescopiques R/É | Remparts 5,8 → 7,0 / 8,4 m. Éloigne un Rempart du contact : contraire à « encaisse puis frappe » | Aucune | **RETIRER** |
| Bélier résonant R/É | Onde 3,1 → 3,7 / 4,4 m. 0 sur une cible | Aucune | **REFAIRE** → Bélier-Rupture (§3) |
| Faille profonde SR/L | Citadelle 8,3 → 10,3 / 12,9 m. La zone de base couvre déjà la mêlée ; **≈ 0 %** du DPS. 8 points pour un rayon | Aucune | SR **RETIRER** ; L **REFAIRE** → Citadelle chargée (§3) |
| Tank résonant R/É | Plafond du stock 32 → 41,6 / 52,8. Remplir 32 exige 64 dégâts bruts en 1,35 s : **plafond rarement atteint, gain ≈ 0** hors boss | Aucune | **REFAIRE** → Parade parfaite (§3). Le nom « Tank » est aussi celui d'un ennemi |
| Blindage réactif R/É | +20 / +40 d'armure après ≈ 2 gardes : PV effectifs +15 % / +30 %, dégâts +6,8 % / +13,6 % via le passif (0,0034/pt) | Oui : utiliser la garde tôt | **GARDER** |
| Acier vivant R/É | Avec +60 d'armure (Plaques épique) : passif +20,4 % → +26,5 % / +34,7 %, soit **+5 % / +12 %** de dégâts. **0** sans armure | Oui (engage un build armure) | É **GARDER** (carte de paiement) ; R **RETIRER** (trop faible, dilue l'offre) |

### 1.3 Sévère

| Augment | Effet réel | Décision | Verdict |
|---|---|---|---|
| Éclat d'obsidienne É (+1 croissant) | Cycle 61 dmg / 70 ticks → 81 / 86 ticks : **+9 %** sur une cible, plus en groupe ; réduit la cadence des tessons | Oui (nombre vs cadence) | **GARDER** ; renommer « Troisième croissant » |
| Gerbe de tessons R/É | +26 % / +66 % du DPS d'attaque si la cible est dans l'axe ; ≈ 0 sinon | Oui (viser à 6-13 m) | **GARDER** |
| Braises rampantes R/É | Rayon 2,5 → 2,9 / 3,4 m. 0 sur une cible | Aucune | **RETIRER** |
| Soufflet ardent R/É | Intervalle −16 / −36 % : **aucun dégât en plus**, fenêtre de détonation 0,70 → 0,45 s | Négative (travaille contre la détonation) | **REFAIRE** : +1 pulsation (`braise_pulses_add`, rare, max 2) : +12 dmg et +1 salve de flammèches, +33 % du sceau |
| Cœur de fournaise SR/L | Détonation 26 → 37,7 / 50,7 : **+4 % / +8,5 %** si on détone à chaque lancer (fenêtre 0,7 s) | Oui (pousse à détoner) | SR **GARDER** ; L **RETIRER** (8 points pour +25 dégâts toutes les 4,8 s) |
| Flammèches R/É | +9 % / +19 % de la rotation (têtes chercheuses) ; perdues si on détone tôt | Faible | **GARDER** ; Braise contenue (§3) supprime l'anti-synergie |
| Double couronne SR/L | +25 / +66 par cible encore dans le cône, une fois par ultime : **≈ 1 %** | Aucune | SR **RETIRER** ; L **GARDER sous condition** du test en jeu (3 ennemis à 3 m : la 2e vague touche-t-elle ?) |

### 1.4 Demain-9

| Augment | Effet réel | Décision | Verdict |
|---|---|---|---|
| Seconde suspendue R/É | Appui 1,35 → 1,73 / 2,16 s. 0 dégât | Faible (plus de temps pour placer le retour) | **REFAIRE** → Premier pas (§3) |
| Paradoxe amplifié SR/L | Écho 18 → 25,6 / 34,2 : +7,6 / +16 par cible et par ultime : **< 1 %**. Légendaire la plus faible du jeu | Aucune | SR **RETIRER** ; L **REFAIRE** → Trois temps (§3) |
| Rythme vital R/É | Soin ×1,16 / ×1,38, mais la réserve (8 PV, +6 PV/s) limite : 12 % × 75 dps = 9 PV/s demandés > 6. **Gain soutenu ≈ 0** | Aucune | **REFAIRE** → Temps rendu (§3) |
| Nouvel appui SR/L | Rend 27 % / 60 % de la recharge du **dash, qui ne dure que 0,5 s** : 0,135 / 0,30 s | Aucune perceptible | **REFAIRE** : rendre la recharge de l'**Aller-retour** (35 % SR / 70 % L, plancher `cooldown_cut_floor`) ; voir Boucle temporelle (§3) |
| Mesure d'avance R/É | Recharge 3,6 → 2,52 / 2,00 s (plancher 1,0 s) : rotation ≈ +7 % / +15 % | Oui (frapper pour recharger) | **GARDER** |

### 1.5 Les 8 effets spéciaux génériques

| Effet (rareté, points) | Effet réel | Verdict |
|---|---|---|
| `dash_echo` Dague Phase (C, 1) | 10 dmg, 2,8 m au départ de chaque dash ; ≈ 0,6 dash/s en combat → ≈ 6 dps, **+11 %** Fantassin. **Aucun `max_stacks`** : 5 exemplaires = 50 par dash | **GARDER** + `max_stacks` 3 |
| `overcharge_chain` Gant (R, 2) | Tous les 5 coups, 15 dmg sur 2 + n cibles. Une cible : ≈ +15 %. Groupe : un éclair par coup (compte toutes les cibles) | **GARDER** (fort mais au budget) |
| `vampire_kill` Vampirisme (R, 2) | 2 PV par kill ; une vague de 20 = 40 PV | **GARDER** |
| `twin_boomerang` (SR, 3) | Voir 1.1 | **GARDER** |
| `finisher_blast` (É, 5) | 22 dmg, 3,5 m à chaque finisher : ≈ +36 % Fantassin, zone | **GARDER** |
| `last_breath` Cape (L, 8) | Une fois par partie, 1 PV + 3 s. Invisible jusqu'au déclenchement, puis 1 PV sans moyen de remonter ; ne change aucune action. Moins utile que Réserve vitale L (+150 PV permanents) dans presque toutes les parties | **REFAIRE** (§2) |
| `hourglass` Sablier (L, 8) | −0,5 s dash et compétence par kill. **Contourne le plancher de 1,0 s de Demain-9** (`player.gd` l. 1312 : `maxf(... - cut, 0.0)`) | **GARDER** + appliquer `HeroKit.cooldown_after_cut` avec le plancher du héros |
| `storm_blades` (É, 5) | Voir Tempête élargie | **GARDER** |

**Synthèse** : 41 cartes de kit lues (22 familles). 14 cartes à retirer, 9 familles à refaire, 1 à renforcer. Les
retraits visent les cartes « +x % de rayon / portée » sans décision et les doublons.

## 2. Cape du Dernier Souffle refaite (légendaire, 8 points)

Contraintes respectées par les deux options : aucun tirage (compteurs seulement), calcul dans `on_damage` /
`on_enemy_killed` / `_on_hit_landed_for_ult` qui ne tournent que sur le serveur, valeurs dans `special_params`.

### Option A — « Second souffle » (préférée)

Carte : « Un coup mortel te laisse à 1 PV. 4 s de riposte : tes coups te soignent. Recharge : 30 kills. » (≈ 100 car.)

| Règle | Valeur (`special_params.last_breath`) |
|---|---|
| Coup mortel → PV à 1, invulnérable | `invuln` 1.5 (était 3) |
| Riposte : chaque coup du héros soigne une part des dégâts finaux infligés | `riposte_time` 4.0, `riposte_heal` 0.6, plafond `riposte_heal_cap` 0.5 × PV max |
| Recharge : se réarme après N kills du héros (compteur sur l'icône) | `recharge_kills` 30 |

- **Décision créée** : au moment critique, fuir (on reste à 1 PV) ou plonger dans la mêlée pour remonter à 50 %.
  Sert le pilier « facile à prendre en main, difficile à maîtriser » ; se déclenche 2 à 4 fois par partie au lieu d'une.
- **Budget** : chaque sauvetage ≈ un coup mortel annulé + jusqu'à 50 PV ; 2-3 par partie ≈ Réserve vitale L (+150 PV).
  Devant un boss (peu de kills), la recharge est lente : la tension du boss reste.
- **Code** : `player.gd > on_damage` l. 1194 (remplacer `_last_breath_used` par `_breath_kills_left` et
  `_riposte_left`) ; `on_enemy_killed` l. 1300 (décompte) ; `_on_hit_landed_for_ult` l. 1713 (soin si `_riposte_left > 0`
  et `packet.source == self`) ; tick pour décompter `_riposte_left` ; sauvegarde l. 1815 / 1829. ≈ 30 lignes.
- **Risques** : Demain-9 cumule riposte et Temps volé (acceptable, 4 s) ; Brèche en garde : la riposte s'applique aussi.

### Option B — « Souffle différé » (dette de vie, à la Bloodborne)

Carte : « 60 % des dégâts subis deviennent une dette qui s'écoule en 3 s. Frapper efface la dette. » (≈ 95 car.)

- `debt_share` 0.6, `debt_time` 3.0, `regain` 0.5 (dette effacée = 50 % des dégâts infligés). Mort seulement si la
  partie immédiate ou l'écoulement vide les PV.
- Décision à **chaque** coup reçu (rendre le coup tout de suite) : plus profonde, mais exige une barre de dette au HUD
  (travail UI), recoupe le passif de Demain-9, et la garde de Brèche stocke des dégâts qui deviennent ambigus.
- **Pourquoi pas ce soir** : plus juste comme passif de héros que comme légendaire générique ; coût UI.

**Préférence : A.** Elle garde le nom et le fantasme de l'objet, crée une décision forte au bon moment, ne demande pas
d'interface nouvelle (le compteur de kills est un bonus), et se branche sur trois fonctions existantes.

## 3. Nouveaux augments

Coût en points estimé avec l'échelle F3 (1 point ≈ +15 % de dégâts). Chaque nouvelle stat demande : une entrée
`stats.stats` et `stats.item_stats` (`stats.json`), une unité `budget.unit` (`loot_items.json`), un libellé HUD.
Les textes de carte font moins de 110 caractères.

### 3.1 Fantassin (soldat rouillé : la lame arrache ce que l'épée a posé)

| | **Tranche rouillée** | **Assaut rouillé** | **Tempête de rouille** |
|---|---|---|---|
| id | `rust_recall_marks_rare` / `_epique` | `charge_rust_marks_rare` | `storm_rust_legendaire` (special `storm_rust`) |
| Rareté, pièce | R / É, `skill` (remplace Lame en résonance) | R, `attack` (remplace Lame voyageuse) | **L** (comble « aucun légendaire »), `ultimate` |
| Carte | « Le coup armé par le rappel pose 2 marques de rouille de plus sur chaque cible. » (É : 3, va au max) | « La percée pose 2 marques au lieu d'1, et le plongeon marque chaque ennemi touché. » | « Les lames de la Tempête posent 2 marques au lieu de les arracher. Ta lame est rechargée. » |
| Effet | Si `_return_cut`, `_add_rust` appelé 1 + n fois | Percée : +1 marque ; plongeon : 1 marque par cible | Lames d'ultime : `add` au lieu de `rust_rip` ; `_skill_cooldown_left = 0` à la libération |
| Stat / special | `recall_rust_marks` add, max 3 | `charge_rust_marks` add, max 1 | special `storm_rust` (`marks` 2) |
| Points | 2 / 4 | 2 | 8 |
| Où brancher | `player.gd > _deal_attack_hits` l. 933 et `_process_dash_strike` l. 667 (`_add_rust(node, count)`) | `_process_dash_strike` l. 667 ; `_plunge_land` l. 746-747 (`_damage_area` ne rend pas les cibles : boucle dédiée pour le Fantassin) | `boomerang.gd > _hit_enemies` l. 155 (`from_ult`) ; `player.gd > _release_ultimate` l. 1765 |
| Combo | Rappel → rattraper → coup (3 marques) → lancer = arrachement + éclat sur tout le groupe | Dash-percée dans le groupe → lancer | Ultime → lancer immédiat : éclat sur tout l'écran |
| Risque | Chaque arrachement rend 0,3 s × marques **par cible** : 4 cibles à 3 marques = −3,6 s, la lame revient prête. **Plafonner la réduction par lancer** (`passive.cooldown_cut_max_per_throw` 1,5 s, `rust_rip`) | Faible | `rust_rip` donne +5 de jauge par éclat : 10 éclats après l'ultime = +50 → **boucle d'ultime**. Exiger : pas de `gain_burst` pendant 5 s après l'ultime (déjà signalé le 12) |

### 3.2 Brèche (rempart : garde → armure → dégâts)

| | **Parade parfaite** | **Citadelle chargée** | **Bélier-Rupture** |
|---|---|---|---|
| id | `perfect_guard_rare` / `_epique` | `citadel_charged_epique` (remplace Faille profonde L) | `ram_followup_rare` (remplace Bélier résonant) |
| Pièce | `skill` (remplace Tank résonant) | `ultimate` | `attack` |
| Carte | « Un coup encaissé dans les 0,17 s après la pose de la garde remplit le stock d'un coup. » (É : 0,27 s) | « La Citadelle consomme ton stock de garde (dégâts ×2) et te laisse 1 s de garde. » | « Si le Bélier percute un ennemi, ta prochaine attaque est la Rupture. » |
| Effet | Fenêtre `perfect_guard_ticks` 10 / 16 : stock = plafond. Lancer 26 + 32 = 58 au lieu de ≈ 36 | +stock × 2 aux dégâts (76 → 140 au plafond) ; `guard_left` = 1,0 s après la vague | Ouvre le finisher comme le plongeon ; recul de l'onde 20 → 10 pour que la Rupture touche |
| Stat | `perfect_guard_ticks` flat, max 16 | `citadel_stock_mult` add (2) + `citadel_guard_time` (lit enfin `ultimate.guard_time`, inutilisé) | `ram_followup` flat, max 1 ; `dash_attack.followup_knockback` 10 |
| Points | 2 / 4 | 5 | 2 |
| Où brancher | `roster_kit.gd > use_skill` l. 155 (noter `_guard_posed_at = _clock`) ; `store_impact` l. 121 | `roster_kit.gd > ultimate` l. 302-309 (aujourd'hui `stored_impact = 0.0` avant la vague) | `roster_kit.gd > ram_segment` l. 499 (rendre « touché ») ; `player.gd > _finish_ram_tick` l. 551, motif de `_plunge_land` l. 762-766 |
| Risque | Les ticks de zone (`soft`) déclenchent la parade sans risque : **exiger un paquet non `soft`** (passer `packet.soft` à `store_impact`) | Parade parfaite + Citadelle chargée : 140 en zone toutes les 60-90 s, acceptable. Avec Blindage réactif, la garde de sortie donne de l'armure | Chaîne 16 + 29 + 34 = 79 ; vérifier que la Rupture ne part pas dans le vide après le recul |

### 3.3 Sévère (arcaniste lévitante : croissants, sceau, couronne)

| | **Braise contenue** | **Sacre de braise** | **Chute ardente** |
|---|---|---|---|
| id | `seal_contained_rare` / `_epique` | `ember_crown_epique` | `air_detonate_rare` |
| Pièce | `skill` (comble l'inversion du sceau) | `passive` (comble le passif vide ; prototype de « Braise royale ») | `attack` (comble l'attaque aérienne) |
| Carte | « Détoner le sceau ajoute les dégâts des pulsations restantes et lance leurs flammèches. » (É : ×1,5) | « Tes coups de feu posent des braises (max 3). Détonation et Couronne les consument : +7 par braise. » | « L'onde aérienne fait détoner ton sceau à toute distance et rend 1 s de recharge au sceau. » |
| Effet | Dans `_detonate_braise_at` : + `_zone_left` × 12 × facteur ; `_launch_embers()` × `_zone_left` | Croissant, tesson, flammèche, pulsation : +1 braise (3 s). Consommées par détonation et Couronne | `severe_plunge` détone sans test de distance ; −1,0 s sur la recharge du sceau |
| Stat | `seal_contained_mult` add (1,0 / 1,5), max 1,5 | `braise_stacks_add` flat (3), `braise_stack_damage` 7 dans `severe.json` | `air_detonate` flat, max 1 ; `levitation.air_cast.seal_refund` 1.0 |
| Points | 2 / 4 (détoner tôt passe de −10 à +26 ; total 62 = valeur du bloc `balance`) | 5 (Couronne 82 → 103 par cible ; détonation 26 → 47) | 2 |
| Où brancher | `roster_kit.gd > _detonate_braise_at` l. 279, avant `_zone_left = 0` | `roster_kit.gd > _crescent_hit` l. 79 et l. 73 (Couronne), `_bolt_hit` l. 390, `_area` (tag `braise`) ; marqueur : `rust_marks.gd` teinté orange | `roster_kit.gd > severe_plunge` l. 275 ; `_detonate_braise_at` (paramètre `any_range`) |
| Risque | Flammèches ×3 + détonation au 1er tick : 9 flammèches d'un coup (même total qu'aujourd'hui, plus tôt) | Pulsations et flammèches remplissent 3 braises en 0,35 s : la borne de 3 tient. Une seule étiquette par ennemi (comme la rouille) | L'onde (13 ticks) devient un déclencheur à distance : vérifier qu'elle reste plus lente que le finisher |

> Recommandation hors carte : « Sceau armé » (S-A de l'audit) devrait être le **kit de base**. Si le créateur le
> retient, Braise contenue devient « +50 % de la valeur conservée » et reste valable.

### 3.4 Demain-9 (assassine temporelle : aller-retour, marques, échos)

| | **Premier pas** | **Boucle temporelle** | **Trois temps** | **Temps rendu** |
|---|---|---|---|---|
| id | `outbound_mark_rare` / `_epique` | refonte de `runner_dash_refund_*` → `return_skill_refund_super_rare` / `_legendaire` | `echo_marks_legendaire` (remplace Paradoxe L) | `return_reserve_rare` / `_epique` (remplace Rythme vital) |
| Pièce | `skill` (remplace Seconde suspendue) | `skill` | `ultimate` | `passive` |
| Carte | « L'aller marque les ennemis traversés. » (É : « … et leur inflige 50 % des dégâts du retour. ») | « Un retour sur une cible marquée rouvre le talon et rend 35 % de la recharge de l'Aller-retour. » (L : 70 %) | « Les échos de l'ultime marquent chaque ennemi touché et rechargent ton Aller-retour. » | « Un retour sur une cible marquée remplit ta réserve de Temps volé. » (É : réserve +50 %) |
| Effet | Balayage sur le trajet de l'aller (comme le retour) → `_marks` | Talon ouvert 20 ticks ; recharge réduite via `HeroKit.cooldown_after_cut` (plancher 1,0 s) | Échos : `_marks` sur chaque cible ; recharge à 0 au dernier écho. Rayon d'écho 1,65 → 2,0 (données) | `_heal_reserve` = capacité ; capacité × (1 + stat) |
| Stat | `outbound_mark` flat (1 / 2) | `return_skill_refund` add, max 0,7 ; `skill.loop_window_ticks` 20 | special `echo_marks` | `runner_reserve_mult` add, max 0,5 ; `return_reserve` flat |
| Points | 2 / 4 | 3 / 8 | 8 | 2 / 4 |
| Où brancher | `roster_kit.gd > use_skill` l. 169-172 (copier le `HitQuery.sweep` de l. 450) | `roster_kit.gd > _return_to_anchor` l. 459-460 ; `player.gd` : extraire `open_finisher_link` du motif `_plunge_land` l. 762-766 | `roster_kit.gd > tick` l. 228 (`_area` doit renvoyer les cibles) | `_return_to_anchor` l. 459 ; capacité lue l. 186 |
| Combo | Aller à travers le groupe → retour : 35 par cible au lieu de 23 | Talon (marque) → aller → retour → talon : la boucle du GDD existe enfin | Ultime → aller-retour dans la zone : 35 par cible | Retour marqué = soin de secours, réserve pleine pour le combo suivant |
| Risque | Premier pas + Boucle : boucle bornée par le plancher 1,0 s, ≈ 26 + 35 par seconde, à mesurer | Avec Mesure d'avance : les deux coupes passent par le même plancher, pas de cumul hors borne | Faible (une fois par ultime) | Faible ; vérifier qu'il n'y a pas de soin sans retour visible (ajouter un flash vert) |

## 4. À implémenter cette nuit (du plus rentable au moins rentable)

| # | Changement | Fichiers | Effort |
|---|---|---|---|
| 1 | Retirer les 14 cartes sans effet ou en doublon : Lame de renfort, Lame voyageuse ×2, Rappel fulgurant ×2, Arches ×2, Braises rampantes ×2, Faille profonde SR, Paradoxe SR, Double couronne SR, Cœur de fournaise L, Acier vivant R. Vérifier les tests qui citent ces id | `loot_items.json` | XS (données) |
| 2 | Sablier : plancher de recharge du héros ; Dague Phase `max_stacks` 3 | `player.gd` l. 1312 ; `loot_items.json` | XS |
| 3 | Nouvel appui → Boucle temporelle, partie recharge (rend l'Aller-retour au lieu du dash de 0,5 s) | `roster_kit.gd` l. 460, stat renommée | S (≈ 5 lignes) |
| 4 | Braise contenue (répare l'inversion du sceau) | `roster_kit.gd > _detonate_braise_at` | S (≈ 12 lignes) |
| 5 | Parade parfaite (remplace Tank résonant) | `roster_kit.gd > use_skill`, `store_impact` | S (≈ 12 lignes) |
| 6 | Cape refaite, option A « Second souffle » | `player.gd` (4 points d'accroche), `special_params` | S-M (≈ 30 lignes) |
| 7 | Premier pas (remplace Seconde suspendue) | `roster_kit.gd > use_skill` | S (≈ 15 lignes) |
| 8 | Tranche rouillée + plafond de réduction de recharge par lancer | `player.gd`, `rust_marks.gd` | S (≈ 15 lignes) |
| 9 | Temps rendu (remplace Rythme vital) | `roster_kit.gd` l. 186, 459 | XS (≈ 6 lignes) |
| 10 | Tempête de rouille (légendaire du Fantassin) + garde de jauge après l'ultime | `boomerang.gd`, `player.gd` | M (≈ 25 lignes) |

Plus tard : Sacre de braise (demande le passif de Sévère), Trois temps, Citadelle chargée, Bélier-Rupture (demandent
`open_finisher_link`), Assaut rouillé, Chute ardente, Soufflet ardent refait, Rouille profonde renforcée.

Pour chaque ligne : test GdUnit4 dans `tests/unit/heroes/` (fenêtre respectée / dépassée, valeur lue du JSON), puis
essai en arène sur une vague. Après les retraits, recalculer la part d'offres avec carte de kit (le nombre d'augments par
rareté baisse : à `kit_offer_chance` 0,3, la règle garde sa probabilité tant qu'il reste un augment par rareté).

## 5. Bilan d'équilibrage

**État : CONCERNS.** Aucune stratégie dominante. Deux défauts réels : Sablier contourne le plancher de Demain-9 ;
Dague Phase s'empile sans limite. Deux boucles à surveiller : Tranche rouillée (réduction de recharge par cible) et
Tempête de rouille (jauge rechargée par les éclats).
**Non évalué, faute de données** : cadence de kills par minute (nécessaire pour Vampirisme, Sablier et la recharge de la
Cape) ; recul réel des ennemis (Double couronne) ; DPS mesuré en jeu (tout est calculé).
