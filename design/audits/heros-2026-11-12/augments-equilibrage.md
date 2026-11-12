# Équilibrage des augments par kit — 2026-11-12

> **Périmètre** : lot non commité de `/tmp/augments.diff` (8 familles d'augments + règle `kit_offer_chance`).
> **Lu** : le diff entier, `loot_items.json`, `stats.json`, `progression.json`, `heroes/*.json`, `roles.json`,
> `loot_offer.gd`, `item_database.gd`, `item_budget.gd`, `stat_block.gd`, `combat_math.gd`, `hero_power.gd`,
> `roster_kit.gd`, `ultimate_gauge.gd`, `heroes_balance_test.gd`, `gameplay.md`, GDD Objets (entier), GDD Héros (l. 1-270),
> registre (`armor_damage_reduction`). `player.gd` et `severe_crescents.gd` en partie.
> **Non lu** : données et code des ennemis (portée de mêlée, résistance au recul, type de dégâts), GDD Combat (formule
> d'armure prise dans `combat_math.gd` et le registre). **Jeu non lancé, aucun test exécuté** : tout est calculé.

## 0. Hypothèses communes

- Une cible, combo enchaîné sans pause, 60 ticks/s, aucun autre objet sauf mention. Dégâts ennemis physiques (l'armure s'applique).
- DPS de rotation (F1, `hero_power.gd`) : Fantassin **53,6** ; Brèche **63,3** (58,1 si le lancer ne touche qu'une fois, audit T6) ;
  Sévère 78,3 selon `balance`, **≈ 60 réel** (cycle de 70 ticks, sceau à 36) ; Demain-9 **74,6**.
- « Points réels » : gain converti avec l'échelle F3 de `budget.unit` (+15 % dégâts, +30 % dégâts de compétence,
  −15 % recharge, 15 d'armure = 1 point ; couche mult = 1,5 × gain / unité).
- Les 15 nouveaux objets passent le test de budget **par construction** : leurs unités ont été choisies pour tomber sur
  2 / 3 / 5 / 8. Le test ne mesure donc rien pour eux.

## 1. Tableau par augment

| Augment (héros, pièce) | Valeurs | Gain réel estimé | Pts déclarés | Pts réels | Verdict |
|---|---|---|---|---|---|
| Flammèches (Sévère, skill) | rare +1, épique +2 | +27 / +54 dégâts par lancer sur 1 cible (têtes chercheuses, toutes touchent) : +75 % / +150 % du sceau, +9 % / +19 % de la rotation | 2 / 4 | ≈ 2 / ≈ 4,5 | Correct |
| Gerbe de tessons (Sévère, attack) | rare +2, épique +5 | Cible dans l'axe au point de séparation : +16 / +40 par cycle, soit +26 % / +66 % du DPS d'attaque. Cible hors axe ou plus proche que 6,4 m : ≈ 0 | 2 / 5 | 1,5 / 3,7 à 4,4 | Correct (mais jauge d'ultime, voir 2b) |
| Double couronne (Sévère, ultimate) | SR 0,3, lég 0,8 | +25 / +66 dégâts par ultime et par cible encore dans le cône 0,5 s plus tard | 3 / 8 | 3 / 8 sur cible qui résiste au recul, ≈ 0 sinon | Sous-côté en pratique (à vérifier, 2b) |
| Acier vivant (Brèche, passive) | rare +0,3, épique +0,7 | Passif au plafond (+80 d'armure gagnée) : tous les dégâts ×1,086 / ×1,20. Sans armure gagnée : 0 | 2 / 4,7 | 0,9 / 2,0 | Sous-côté seul ; plafond ×2,0 trop haut en fin de partie |
| Blindage réactif (Brèche, skill) | rare 1, épique 2 | +20 / +40 d'armure après 10 coups encaissés en garde (≈ 2 gardes) : PV effectifs +15 % / +30 %, dégâts +10 % / +20 % via le passif | 2 / 4 | 2,0 / 4,0 | Correct ; l'épique vaut 33 % de moins que Plaques épique (+60) |
| Rouille profonde (Fantassin, passive) | SR +1 (×2) | +8 dégâts et −0,3 s de recharge par arrachement, si 4 puis 5 coups sur la même cible en 4 s : ≈ +8 % de DPS par carte en boucle parfaite | 3 | ≈ 1 | Sous-côté |
| Allonge du vétéran (Fantassin, attack) | rare +15 %, épique +35 % | Portée 2,8 → 3,22 / 3,78 m ; surface de l'arc +32 % / +82 % (cibles et marques en mêlée de groupe) ; 0 sur une cible | 2 / 4,7 | 2 / 4,5 | Correct (aligné sur les autres augments de portée) |
| Tempo volé (Demain-9, attack) | rare 0,2 s, épique 0,45 s | Recharge effective 3,6 → 2,11 / 1,39 s (−41 % / −61 %) ; rotation +9 % / +21 % | 2 / 4,5 | 2,7 / 4,1 seul ; hors échelle en cumul | Sur-côté : rare +38 %, et aucun plancher en cumul (2c) |

## 2. Pires cumuls

### 2a. Brèche : armure, Acier vivant (AV), Blindage réactif (BR)

`mult_dégâts = damage_mult × (1 + min(armure_gagnée × taux × s, plafond × s))` · `PV_eff = PV / (1 − min(A / (A + 100), 0,6))`

| Symbole | Type | Plage | Description |
|---|---|---|---|
| armure_gagnée | float | 0 – 118 | `armor` (borne 150) moins la base 32 |
| taux, plafond | float | 0,005 ; 0,4 | `passive.armor_damage_per_point`, `armor_damage_cap` |
| s | float | 1 – 2,5 | `armor_power_mult` (couche add : 1 + 0,3 par rare + 0,7 par épique) |
| damage_mult | float | 0,1 – 10 | Stat de dégâts (les Puissance s'y additionnent) |
| A, PV | float | 0 – 150 ; 165 | Armure totale, PV max de Brèche |

**Plage** : le facteur du passif va de 1,0 (aucune armure gagnée) à **2,0** (armure gagnée ≥ 80 et s = 2,5) ; il est borné.
Produit théorique avec `damage_mult` à 10 : ×20. `PV_eff` de Brèche : 218 (A = 32) à 412,5 (A = 150).
**Exemple** : A = 112, une AV épique (s = 1,7) → 1 + min(80 × 0,005 × 1,7 ; 0,68) = ×1,68.

Comparaison à nombre de cartes égal (4 épiques + 3 rares, puis 10 + 10). Score = F1 recalculé avec les objets.

| Build | Armure | Réduction | PV eff. | Mult. dégâts | DPS | Score |
|---|---|---|---|---|---|---|
| Brèche sans objet | 32 | 24 % | 218 | ×1,00 | 63 | 1,36 |
| Brèche « tout armure + augments » : AV é×2 + r×2, BR é + r (+60), Plaques é (+60) | 150 (152 brut) | 60 % | 412 | ×2,00 | 127 | 1,21 |
| Brèche générique, déjà possible avant le lot : Plaques é×2, Puissance é×2 + r×3 | 150 | 60 % | 412 | 2,4 × 1,4 = ×3,36 | 213 | **1,49** |
| Fantassin, mêmes 7 cartes génériques | 130 | 56,5 % | 230 | ×2,40 | 129 | 1,00 |
| Brèche générique, 20 cartes (Plaques é×2 + 18 Puissance) | 150 | 60 % | 412 | 6,2 × 1,4 = ×8,68 | 549 | 1,49 |
| Brèche 20 cartes avec AV é×2 + r à la place de 3 Puissance | 150 | 60 % | 412 | 5,2 × 2,0 = ×10,4 | 658 | **1,60** |
| Fantassin, 20 cartes | 130 | 56,5 % | 230 | ×6,20 | 333 | 1,00 |

Lecture :
- **Le build « tout armure + augments » est plus faible que le build générique** à 7 cartes (×2,0 contre ×3,36). AV ne
  dépasse Puissance que si le héros a déjà plus de +233 % de dégâts additifs : c'est une carte de fin de partie.
- **Le saut de puissance vient du passif existant**, pas du lot : deux Plaques épiques suffisent pour +118 d'armure,
  60 % de réduction et ×1,4 multiplicatif. Le score passe de 1,36 à 1,49 sans aucun augment.
- Le lot ajoute un plafond multiplicatif : ×1,4 → ×2,0, soit **+20 % de dégâts à 20 cartes** (+43 % à l'infini), score 1,60.
- AV : la somme des 4 cartes vaut 3,0 pour une borne à 2,5 → 1,3 carte sans effet. BR : 6 pour une borne à 3.
- BR atteint son plafond en 10 coups quel que soit le niveau (pas et plafond montent ensemble) ; la garde ne donne pas
  d'invulnérabilité après coup, donc 2 gardes suffisent. « Pour toute la partie » revient à une armure fixe différée de ~15 s.
- En garde, les dégâts sont encore ×0,25 : 90 % de réduction à 150 d'armure. Hors lot mais à connaître : Recharge
  tactique au plancher (×0,3) donne une garde de 1,35 s toutes les 1,5 s (90 % du temps).

### 2b. Sévère

- **Flammèches ×3 + Canalisation légendaire (×2,8)** : pulsations 3 × 12 × 2,8 = 101 ; flammèches 9 × 9 × 2,8 = 227 ;
  total **328 par lancer** sur une cible (36 sans objet). 68 dps à 4,8 s de recharge, 180 dps avec Recharge légendaire
  (1,82 s), 227 dps au plancher (1,44 s). Un Fantassin avec des cartes de mêmes raretés (Puissance lég + é + r, Cadence lég)
  atteint ≈ 225 dps : le cumul reste **dans la courbe**. Les flammèches font 69 % des dégâts du lancer.
- **Réduction d'intervalle** (`braise_interval_mult`, borne 0,45) : 3 pulsations en 0,32 s au lieu de 0,70 s. Le nombre de
  pulsations ne change pas, donc **aucun gain de dégâts** ; seule la fenêtre de détonation rétrécit.
- **Anti-synergie** : la détonation annule les pulsations restantes, donc leurs flammèches. Avec 3 flammèches, détoner
  après la 1re pulsation perd 78 de base pour en gagner 26. Aggrave l'écart déjà noté dans `gameplay.md` (3.3, point 1).
- **Tessons ×8 + 4 croissants** : cycle de 107 + 64 = 171 dégâts en ≈ 1,70 s = **101 dps** (base 52, soit ×1,9) pour 4
  cartes. Avec 2 croissants seulement : 125 en 1,17 s = 107 dps. Le 3e et le 4e croissant espacent le finisher :
  Éclat d'obsidienne fait perdre 31 % de la valeur des tessons. Pas de dérive.
- **Jauge d'ultime (défaut réel)** : chaque tesson et chaque flammèche qui touche rapporte `gain_hit` 0,5, car leurs
  étiquettes ne sont pas dans `ultimate.tags`. Base : 1,5 point par cycle, un ultime toutes les ≈ 78 s. Avec 8 tessons
  dans l'axe : 5,5 par cycle, **un ultime toutes les ≈ 21 s** (cible du GDD F2 : 60 à 90 s). Flammèches ×3 : +4,5 par lancer.
- **Double couronne** : la 1re vague repousse à 24, soit ≈ 9,6 m (F5 : v² / 60) ; le cône fait 10,5 m et la 2e vague
  part 0,5 s après. Une cible repoussée sort du cône avant le passage de la 2e vague : elle ne touche que les cibles qui
  résistent au recul (boss, Élites) ou adossées à un mur. Résistances ennemies non lues : **à vérifier en jeu**.
  Contrainte de réglage : `echo_wave_delay` doit rester ≥ `travel_time` (0,34 s), sinon la 2e vague écrase la 1re.

### 2c. Demain-9 : Tempo volé + Recharge tactique

`T = C / (1 + c × h)` aujourd'hui · avec le plancher proposé : `T = min(C, F) + max(C − F, 0) / (1 + c × h)`

| Symbole | Type | Plage | Description |
|---|---|---|---|
| C | float | 1,08 – 7,2 s | Recharge de l'Aller-retour : 3,6 × `skill_cooldown_mult` (borné 0,3 – 2,0) |
| c | float | 0 – 1,0 s | `kick_cooldown_cut` (0,2 par rare, 0,45 par épique) |
| h | float | 0 – ≈ 11 /s | Coups de combo qui touchent par seconde : 3,53 sans objet, ≈ 11 à vitesse d'attaque ×3 |
| F | float | 1,0 s (proposé) | Recharge restante sous laquelle Tempo volé n'agit plus |
| T | float | voir plage | Recharge effective en combat soutenu |

**Plage** : sans plancher, T tend vers 0 (C = 1,08, c = 1, h = 11 → 0,09 s, moins qu'un intervalle entre deux coups :
la compétence est prête après chaque coup). **Valeur inutilisable, non bornée par les données.** Avec F : T ∈ [1,0 ; 7,2].
**Exemple** : c = 0,9 (épique ×2), h = 3,53, C = 3,6 → 3,6 / 4,18 = **0,86 s** ; avec F = 1,0 → 1,0 + 2,6 / 4,18 = 1,62 s.

| Cartes | T actuel | T avec F = 1,0 s |
|---|---|---|
| Aucune | 3,60 s | 3,60 s |
| Rare (0,2) | 2,11 s | 2,52 s (−30 %, proche de Recharge super rare) |
| Épique (0,45) | 1,39 s | 2,00 s (−44 %, proche de Recharge épique) |
| Épique ×2 (0,9) | **0,86 s** | 1,62 s |
| Épique ×2 + Recharge rare / épique / légendaire | 0,67 / 0,45 / **0,33 s** | 1,43 / 1,21 / 1,09 s |
| Épique ×2 + plancher de recharge (×0,3) | **0,26 s** | 1,02 s |

- Avec 70 % de coups qui touchent : 2,41 s (rare), 1,70 s (épique), 1,12 s (épique ×2).
- Tempo volé **multiplie** Recharge tactique au lieu de s'y additionner : il contourne le plancher ×0,3 de Stats.
- À 0,86 s, le retour (23 + 12 sur cible marquée) vaut ≈ 41 dps au lieu de 9,7 : rotation +41 %. Il déclenche aussi à
  chaque fois le soin de Temps volé (sans limite de distance) et le remboursement de dash de Nouvel appui.

### 2d. Fantassin : Allonge épique ×2

- Brut 1,70, borné à **1,6** : portée 4,48 m, surface de l'arc ×2,56. La 2e épique ne donne que +0,25 sur 0,35 ;
  les 4 cartes de la famille totalisent 2,0, soit plus d'une épique perdue.
- 4,48 m reste sous la portée de base de Brèche (5,8 m) et de Sévère (6,4 m) : la borne est saine. À surveiller : si
  4,48 m dépasse l'allonge du Faucheur, le combo frappe sans risque (portées ennemies non lues).
- Rouille profonde ×2 (5 marques) : arrachement 40 au lieu de 24, −1,5 s au lieu de −0,9 s par ennemi. L'éclat se
  déclenche toujours à 3 marques (le code lit `max_marks` de base). Aucun cumul dangereux.

## 3. Règle de carte de kit (`kit_offer_chance` 0,6)

`P_kit = 1 − (1 − p)³ + (1 − p)³ × chance × (1 − u³)`, avec `p = Σ_r w_r × k_r / (g_r + k_r) / 1015`

| Symbole | Type | Plage | Description |
|---|---|---|---|
| p | float | 0 – 1 | Probabilité qu'un tirage soit un augment de kit (w = poids de rareté, k et g = nombre d'augments et de génériques de cette rareté) |
| chance | float | 0 – 1 | `kit_offer_chance` |
| u | float | 0 – 1 | Part des cartes non-kit dont la rareté n'a aucun augment (commun, unique ; légendaire pour le Fantassin) |
| P_kit | float | 0 – 1 | Part des offres de 3 cartes avec au moins un augment de kit |

**Plage** : bornée [0 ; 1], rien d'inutilisable. **Exemple** (Sévère) : p = 0,118, u = 0,631 → 0,315 + 0,685 × 0,6 × 0,748 = 0,62.
Approximation : tirages indépendants, exclusion des familles ignorée (± 2 points), `luck` = 0, aucun exemplaire épuisé.

| Héros | Augments r / SR / é / lég, avant → après | Offres avec carte de kit : avant le lot | Après, sans la règle | Après, règle à 0,6 | Génériques rare et plus par offre |
|---|---|---|---|---|---|
| Fantassin | 3/1/4/0 → 4/2/5/0 | 24 % | 31 % | **61 %** | 1,07 → 0,69 (−36 %) |
| Brèche | 3/1/3/1 → 5/1/5/1 | 24 % | 32 % | **62 %** | 1,07 → 0,67 (−38 %) |
| Sévère | 2/1/3/1 → 4/2/5/2 | 20 % | 31 % | **62 %** | 1,12 → 0,67 (−40 %) |
| Demain-9 | 2/2/2/2 → 3/2/3/2 | 22 % | 27 % | **60 %** | 1,10 → 0,70 (−36 %) |

- **Rareté moyenne : effet nul, vérifié dans le code.** `ensure_kit_card` ne retient que les augments de la rareté de la
  carte remplacée (`loot_offer.gd` l. 88-93) ; le slot Unique et les communs ne sont jamais remplacés.
- **Puissance de l'offre** : nulle seulement si les augments sont au budget. Elle ne l'est pas pour Tempo volé.
- **Tarissement** : les communs (54 % des cartes) ne bougent pas. Les génériques rare et plus perdent 36 à 40 % de
  présence par rapport à avant le lot (dont ≈ 31 % dus à la règle). Sur 22 offres : ≈ 15 cartes génériques rare et plus
  vues, contre ≈ 24. Les objets qui changent le jeu (Gant de Surcharge, Vampirisme, Œil du Chasseur, Finisher Explosif,
  Cape, Sablier) sortent d'autant moins.
- **Cartes mortes** : `available_items` ne regarde que `max_stacks`, pas la borne de la stat. La règle peut donc
  remplacer une carte utile par un augment sans effet (AV à 2,5, Allonge à 1,6, BR à 3…). C'est le vrai risque.
- La règle s'applique aussi aux relances : avec 3 relances, 98 % de chances de voir une carte de kit sur un niveau.
- Sensibilité : 0 → 27 à 32 % ; 0,4 → 49 à 52 % ; 0,6 → 60 à 62 % ; 1,0 → 81 à 83 %.
- **Recommandation** : garder 0,6 pour le premier test **si** les corrections 1 à 3 sont faites (≈ 13 offres sur 22 avec
  une carte de kit, c'est l'intention du pilier 3). Si les builds génériques paraissent appauvris, descendre à 0,4.

## 4. Corrections recommandées

**À corriger avant de livrer**

| # | Clé | Actuel → proposé | Raison |
|---|---|---|---|
| 1 | `heroes/demain_9.json > skill.cooldown_cut_floor` (nouvelle clé, lue dans `player.gd > _deal_attack_hits` : `restant = max(restant − coupe, min(restant, plancher))`) | absente (0) → 1.0 | Plafond de cumul manquant : 0,86 s avec épique ×2, 0,26 s avec Recharge. Demande 1 ligne de code et 1 test (gameplay-programmer) |
| 1 bis | Si aucun code avant la livraison : `stats.json > stats.kick_cooldown_cut.max` | 1 → 0.45 | Limite à 1,39 s hors Recharge ; ne ferme pas le cumul avec Recharge ni avec la vitesse d'attaque |
| 2 | `heroes/severe.json > ultimate.tags` | ["couronne"] → ["couronne", "tesson", "flammeche"] | Tessons et flammèches remplissent la jauge : ultime toutes les ≈ 21 s. À confirmer : seul lecteur vu de `tags` = `ultimate_gauge.gd` |
| 3 | `loot_items.json > items[id].max_stacks` pour `ember_count_add_rare`, `ember_count_add_epique`, `shard_count_add_epique`, `couronne_echo_mult_super_rare`, `couronne_echo_mult_legendaire`, `armor_power_mult_rare`, `armor_power_mult_epique`, `guard_armor_add_rare`, `guard_armor_add_epique`, `sword_reach_mult_epique`, `kick_cooldown_cut_epique` | 2 → 1 | Les sommes dépassent les bornes (6/3, 14/8, 2,2/1, 3,0/2,5, 6/3, 2,0/1,6, 1,3/1) : des cartes sans effet restent proposées et la règle de kit les pousse |
| 4 | `stats.json > stats.armor_power_mult.max` | 2.5 → 2.0 | Plafond du passif ×2,0 → ×1,8 sur un héros déjà hors bande ; 2,0 = rare + épique exactement (aucune carte perdue avec la correction 3) |

**À surveiller en jeu**

| # | Clé | Actuel → piste | Quoi regarder |
|---|---|---|---|
| 5 | Double couronne (`severe.json > ultimate.echo_wave_delay`, 0.5) | pas de valeur à changer avant essai | Lancer l'ultime sur 3 ennemis ordinaires à 3 m : la 2e vague touche-t-elle ? Si non, la carte légendaire ne vaut rien hors boss (choix de design à faire) |
| 6 | `progression.json > kit_offer_chance` | 0.6 → 0.4 si besoin | Part d'offres avec carte de kit (cible 50 à 60 %) et fréquence des génériques rare et plus |
| 7 | `heroes/breche.json > skill.guard_armor_step` | 2.0 → 1.0 | Plafond atteint en 10 coups : le « gain sur toute la partie » ne se voit pas. À 1.0 : 20 coups, ≈ 4 gardes |
| 8 | `heroes/severe.json > attack.shard_damage` | 8.0 → 6.0 si besoin | Temps pour tuer un boss avec 7 ou 8 tessons (tous touchent une grande cible : +105 % de DPS d'attaque) |
| 9 | `loot_items.json > rust_marks_add_super_rare.rarity` et `budget.unit.rust_marks_add` | super_rare → rare ; 0.33 → 0.5 | Rouille profonde est-elle prise ? ≈ +8 % de DPS pour une super rare |
| 10 | `heroes/breche.json > passive` et `attack.combo_damage` | voir section 5 | Décision du créateur |

## 5. Brèche et « plus il a d'armure, plus il devient puissant »

**Oui, cela aggrave son écart, et le test ne le verra pas** : F1 se calcule sans objet, donc `heroes_balance_test.gd`
restera à 1,36 quoi qu'on ajoute.

- Chaque point d'armure donne à Brèche des PV effectifs **et** des dégâts, sur le héros qui a déjà les PV effectifs les
  plus hauts (×1,98) et un DPS de base au-dessus de la référence (×1,18 selon `balance`, ×1,08 corrigé).
- À cartes égales, il monte à 1,49 avec le seul passif existant et à 1,60 avec Acier vivant en fin de partie (2a).
- La promesse n'est tenue que sur 2 cartes : le passif plafonne à +80 d'armure et la stat à +118. Acier vivant relève le
  plafond de dégâts, pas la quantité d'armure utile. Au-delà de deux Plaques épiques, plus d'armure ne donne plus rien.
- Le bloc `balance` de Brèche est faux (2 touches par lancer au lieu de 1, audit T6) : son score réel est ≈ 1,31.

Contreparties possibles, de la plus simple à la plus structurante. **Le choix revient au créateur.**

| Option | Clé | Actuel → proposé | Effet | Coût |
|---|---|---|---|---|
| A. Dégâts de base réduits, l'armure les rachète | `breche.json > attack.combo_damage` (et `balance.skill_hits_per_cast` 2 → 1) | [15, 18, 34] → [8, 9, 18] | Score 1,04, dans la bande. DPS du combo 27,6 ; ×1,4 avec +80 d'armure = 38,7 ; ×1,8 avec Acier vivant = 49,7 (le combo du Fantassin fait 47,6) | Début de partie deux fois plus lent : sensation d'impact à vérifier |
| B. Demi-mesure | `breche.json > attack.combo_damage` | [15, 18, 34] → [11, 14, 26] | Score ≈ 1,19 ; Brèche reste dans `KNOWN_OUT_OF_BAND` | Écart réduit de moitié, pas fermé |
| C. Garder la base, étaler le passif | `breche.json > passive.armor_damage_per_point` | 0.005 → 0.0034 | Plafond du passif atteint à +118 (la borne de la stat) : chaque point d'armure compte jusqu'à 150. Avec une Plaques épique : +20 % au lieu de +30 % | Ne corrige pas le 1,36 ; tient mieux la promesse |

Recommandation : A répond à la fois à la bande F1 et à la demande (« il devient puissant » parce qu'il part de plus bas) ;
C se combine avec A ou B. La correction 4 vaut dans les trois cas. Si l'écart de 1,36 est assumé pour un Rempart, c'est
la fenêtre [0,95 ; 1,05] ou les poids de F1 qu'il faut revoir, et cette décision relève de la direction créative.
