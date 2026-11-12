# Audit gameplay des 4 héros — 2026-11-12

> **Périmètre** : kits de `fantassin`, `breche`, `severe`, `demain_9`. Lecture seule, jeu non lancé, aucun test exécuté.
> **Lu en entier** : `assets/data/heroes/*.json`, `player.gd`, `roster_kit.gd`, `severe_crescents.gd`, `boomerang.gd`,
> `demain_kicks.gd`, `hero_dash.gd`, `ultimate_gauge.gd`, `rust_marks.gd`, `attack_runner.gd`, `hero_kit.gd`, `combat.gd`,
> `damage_packet.gd`, `roster_animator.gd`, `local_input.gd`, `loot_items.json`, `stats.json`, GDD Héros & compétences.
> **Lu en partie** : GDD Contrôleur (l. 1-170), `hud.gd` (l. 1-120), `hub.gd` (l. 1-140).
> **Limite** : pas d'outil de recherche dans cette session. Les abonnés à un signal hors des fichiers ci-dessus ne sont
> pas vérifiés (signalé « à confirmer »). Les valeurs proposées sont des points de départ à régler en jeu.
> Tous les temps sont en ticks à 60 Hz (6 ticks = 0,1 s).

## 0. Constats transverses

| # | Constat | Où | Conséquence |
|---|---|---|---|
| T1 | Des valeurs en dur **écrasent** le JSON pour Sévère et Demain-9 : vitesse et durée du dash, puis `_dash_attack_cfg.merge(..., true)` appelé **après** `_load_hero()` | `player.gd` l. 198-210 | Ajouter `strike_speed`, `knockback`, `hit_radius`, `recover_ticks` dans `demain_9.json` ou un bloc `dash_attack` dans `severe.json` n'a aucun effet. Contraire à R11 du GDD |
| T2 | `hero_dash.gd` (modèle testé, GDD F4) n'est pas chargé par `player.gd` ; le dash réel est la logique en ligne (`_start_dash`, `_process_dash`) | `player.gd` l. 7-24, 492-527 | Deux implémentations du dash, une seule jouée |
| T3 | La mémoire d'entrée de 0,12 s (GDD Contrôleur F7) n'existe pas : `local_input.gd` ne garde un appui que jusqu'au tick suivant. Seule l'attaque pendant une attaque est mémorisée (`_attack_buffered`) | `player.gd` l. 565-589 | Clic perdu pendant la récupération d'un plongeon (10-14 ticks), pendant le retour des croissants, pendant un étourdissement |
| T4 | Le signal `combo_cue` (`dash_followup`, `plunge_followup`, `return_cut_ready`, `return_cut_spent`) n'alimente qu'un libellé du hub (`hub.gd` > `_combo_cue`). Aucun abonnement dans les 120 premières lignes de `hud.gd` (à confirmer pour le reste) | `player.gd` l. 52, 675, 744, 867, 1078 | En arène, les reprises de combo n'ont probablement aucun retour propre |
| T5 | Deux reprises communes existent déjà : percée qui touche → l'attaque suivante est le coup 2 ; plongeon qui touche → l'attaque suivante est le finisher. Absentes du GDD pour le Fantassin | `player.gd` l. 663-678, 737-744 | Combos réels mais non documentés, enseignés seulement par le guide du hub |
| T6 | Blocs `balance` faux pour deux héros (voir Brèche et Sévère) | `breche.json`, `severe.json` | Le score de puissance F1 est calculé sur des dégâts de compétence surestimés |
| T7 | GDD Héros : finisher du Fantassin à 22 (texte, réglages, CA-01) ; données à 34. Tableau des réglages : gains de jauge « 1 / 3 », F2 et données : 0,5 / 1 | GDD l. 87-88, 217, 224, 258 | Le GDD se déclare lui-même non prescriptif ; à trancher par le créateur |
| T8 | `stat_labels` : « recharge de la lame », « dégâts de la lame » pour les 4 héros | `loot_items.json` l. 890-901 | Libellé faux pour Brèche, Sévère, Demain-9 |

---

## 1. Fantassin Rouillé (Combattant)

### 1.1 Ce qui existe dans le code

| Action | Valeurs lues | Détail |
|---|---|---|
| Combo coup 1 / 2 | 10 dmg, recul 4, phases 3/3/8 (14 ticks) | Arc ±70°, 2,8 m, balayage inversé au coup 2, élan +2,5 m/s, vitesse ×0,35, +1 marque par ennemi, renvoie les orbes |
| Finisher | 34 dmg, recul 14, phases 22/4/14 (40 ticks) | Préparation de 22 ticks, élan +5 m/s. Combo complet : 54 dmg en 68 ticks |
| Fenêtre de combo | 24 ticks | Ouverte au début de la récupération ; gelée pendant un dash |
| Percée (attaque en dash) | 20 dmg, recul 10, 10 ticks à 26 m/s, rayon 1,3, récup 8 | Attaque pendant le dash ou ≤ 6 ticks après. Invulnérable. Pose 1 marque par ennemi traversé |
| Plongeon | 20 dmg, rayon 2,6, recul 10, chute 24 m/s, récup 14 | En l'air depuis ≥ 4 ticks. Ne pose pas de marque |
| Lame boomerang | 12 dmg par passage, 13 m, recharge 4 s | Aller et retour. Re-clic : rappel. Rattrapée : −50 % de recharge restante. Sans critique |
| Passif Rouille mordante | 3 marques max, 4 s, +8 dmg et −0,3 s par marque, éclat 10 dmg / 2 m à 3 marques | Éclat : +5 de jauge |
| Ultime Tempête de ferraille | 8 lames, 9 m, 18 dmg par passage, recul 5, préparation 0,3 s | Invulnérable pendant la préparation puis 0,2 s. Arrache les marques sans réduire la recharge |

**Écarts**
- `attack.duration`, `attack.close_range`, `attack.step_forward`, `attack.finisher_step_forward` : jamais lus pour le jeu. Les mêmes nombres sont en dur (`player.gd` l. 779 élan 2,5 / 5,0 ; l. 893 disque de 0,4 m). `attack.combo_window` est remplacé par `combo_window_ticks`.
- Vitesse de la lame (22 / 26 m/s), rayon 1,4 et recul 3 : en dur dans `boomerang.gd` l. 20-26.
- Percée, plongeon et « tranche chargée » (`skill.return_cut_ticks`, `return_cut_bonus`) : dans le code et les données, absents du GDD Héros.
- Un éclat déclenché par une lame de l'ultime donne +5 de jauge et chaque touche `rust_burst` +0,5 (`rust_rip` l. 1593 ne teste pas `from_ult`). Le GDD F2 dit que l'ultime ne remplit pas la jauge.
- Aucun son à la pose d'une marque ni à l'arrachement (`_add_rust`, `rust_rip`). Le GDD en demande un pour chacun.
- `on_blade_hit` (l. 1598) est vide.

### 1.2 Interactions déjà présentes

| # | Enchaînement | Effet | Retour visible |
|---|---|---|---|
| F-E1 | Combo → Lame | Arrachement, éclat à 3 marques | Losanges ◆◇, anneau orange. Pas de son |
| F-E2 | Lame → rattraper | −50 % de recharge restante | Flash turquoise, son `blade_catch` |
| F-E3 | Lame → rappel manuel → rattraper → Attaque sous 18 ticks | +6 dmg sur le coup ou la percée (× `recall_cut_mult`) | Épée qui pulse, arc plus large. Signal vers le hub seulement |
| F-E4 | Dash → Attaque (percée touchée) → Attaque | Reprise au coup 2 | **Aucun en arène** |
| F-E5 | Saut → Attaque (plongeon touché) → Attaque | Finisher direct ; fenêtre 28 ticks dont 14 de récupération où le clic est perdu | **Aucun en arène** |
| F-E6 | Coup 1, coup 2 → Dash → attendre ≥ 7 ticks → Attaque | Le dash garde le combo : finisher | **Aucun**. Piège : attaquer dans les 6 ticks après le dash lance la percée, qui remet le combo à zéro |
| F-E7 | Dash → Saut → Attaque | Le saut coupe le dash, plongeon dans la foulée | Aucun |

### 1.3 Diagnostic

1. **Lisibilité** : F-E3 à F-E6 existent mais rien ne les signale hors du hub ; le joueur ne sait pas qu'il a « gagné » un finisher.
2. **Profondeur** : la tranche chargée demande un rappel et un rattrapage pour +6 dégâts dans 0,3 s ; la récompense est trop faible pour changer une décision.
3. **Redondance** : la percée et le coup 1 mènent au même coup 2, et la règle F-E6 contredit F-E4 selon que l'on clique avant ou après 6 ticks.
4. **Temps morts** : préparation du finisher de 22 ticks et récupération du plongeon de 14 ticks sans mémoire d'entrée.
5. **Bouton peu décisionnel** : l'ultime ne dialogue avec la lame en vol ni avec la tranche chargée ; on le vide dès qu'il est plein.

### 1.4 Combos proposés

**F-A « Lame relais » — M (≈ 45 lignes)**
- Touches : Compétence → (la lame revient) → Attaque en visant.
- Effet : un coup d'épée dont l'arc couvre la lame principale en retour la renvoie dans la direction visée : nouveau vol de 9 m, dégâts ×1,5 (18 par passage), registre de touches remis à zéro (elle arrache les marques posées entre-temps). 1 relais par lancer.
- Fenêtre : lame à ≤ 4,0 m pendant un tick actif, soit ≈ 7 ticks à 26 m/s.
- Retour : arrêt sur image `heavy`, son `reflect`, étincelles turquoise, voile d'énergie de la lame plus vif.
- Arbitrage laissé au joueur : relayer pour les dégâts ou rattraper pour la recharge.
- Code : `boomerang.gd` nouvelle `relay(dir, mult, range)` ; `player.gd` > `_deal_attack_hits` (après le bloc des orbes).

**F-B « Rattrapé-tranché » — S (≈ 10 lignes, surtout des données)**
- Touches : Compétence → Compétence (rappel) → rattraper → Attaque.
- Effet : F-E3 élargi. Fenêtre 18 → 30 ticks, bonus 6 → 10, et si le coup armé est le finisher sa préparation passe de 22 à 10 ticks.
- Retour : existant (pulse 5,8, arc large) + `combo_cue` branché au HUD (chantier 1).
- Code : `player.gd` > `_start_attack` (choix des phases).

**F-C « Cueillette au vol » — S (≈ 12 lignes)**
- Touches : Compétence → Dash ou percée vers la lame.
- Effet : rattraper la lame pendant un dash ou une percée rend 100 % de la recharge du dash et arme la tranche chargée sans rappel manuel.
- Fenêtre : les 9 ticks du dash ou les 10 ticks de la percée.
- Retour : flash turquoise, `blade_catch`, traînée de dash.
- Code : `player.gd` > `_on_boomerang_caught`.

```json
"combos": {
  "blade_relay": {"radius": 4.0, "damage_mult": 1.5, "range": 9.0, "max_relays": 1},
  "return_cut": {"finisher_windup_ticks": 10},
  "dash_catch": {"dash_refund": 1.0, "arms_return_cut": true}
}
```
Et dans `skill` : `return_cut_ticks` 30, `return_cut_bonus` 10.0.

### 1.5 Couverture des augments

| Pièce | Augments | Trou |
|---|---|---|
| attack | aucun | Combo, percée, plongeon |
| skill | Boomerang Jumeau, Lame voyageuse ×2, Rappel fulgurant ×2, Lame en résonance ×2 | — |
| ultimate | Tempête élargie | — |
| passive | aucun | Marques (nombre, durée, éclat) |

---

## 2. Brèche (Rempart)

### 2.1 Ce qui existe dans le code

| Action | Valeurs lues | Détail |
|---|---|---|
| Coup 1 (droite) / coup 2 (gauche) | 15 / 18 dmg, recul 7 / 9, phases 7/3/11 (21 ticks) | Un rempart projeté à 5,8 m en 0,16 s, largeur 0,76, vitesse ×0,64 |
| Rupture | 34 dmg, recul 20, phases 15/4/15 (34 ticks) | Les deux remparts convergent à 3,1 m, puis onde de rayon 2,8. Combo : 67 dmg en 76 ticks |
| Bélier (dash) | 16 dmg, recul 8, 6 ticks à 19 m/s (1,9 m), rayon 0,92 | Chaque dash frappe. Recharge 1,0 s |
| Onde du Bélier | 29 dmg, recul 20, rayon 3,1, récup 9 | Attaque **pendant** les 6 ticks du dash (ou au même tick) |
| Plongeon | 35 dmg, rayon 4,3, recul 25, chute 29 m/s, récup 10 | Touché : ouvre la Rupture |
| Garde (1re pression) | 1,35 s, dégâts subis ×0,25, stock = dégâts finaux ×2, plafond 32 | Ni recul ni étourdissement en garde. La recharge de 5 s part à cette pression |
| Lancer (2e pression) | 26 + stock, portée 6,4, largeur 1,15, recul 5 (en dur) | **Une touche par ennemi** (registre commun aux deux remparts) |
| Passif Acier résonant | +0,5 % de dégâts par point d'armure **au-dessus de la base**, plafond +40 % | 0 sans objet d'armure |
| Ultime Citadelle de Faille | 76 dmg, rayon 8,3, recul 36, préparation 0,48 s, onde en 0,48 s | Annule la garde et jette le stock |

**Écarts**
- `balance.skill_hits_per_cast` vaut 2 ; le code ne touche qu'une fois par ennemi et par lancer (`roster_kit.gd` l. 435, 499-504).
- `ultimate.guard_time` (0.0) n'est jamais lu. `attack.half_angle_deg` (67) n'est pas utilisé par les remparts.
- Durées des volées et des ondes (0,16 / 0,44 / 0,19 / 0,20 s), largeurs 0,76 / 1,15 et recul 5 du lancer : en dur.
- Le GDD dit « projette chaque rempart à mi-distance » ; les coups 1 et 2 vont à pleine portée, seule la Rupture s'arrête à 3,1 m.
- Le combo de remparts ne renvoie pas les orbes, contrairement aux trois autres héros.
- Hors périmètre, à repasser par F1 : combo seul ≈ 53 dmg/s à 5,8 m, contre ≈ 48 pour le Fantassin, avec 165 PV et 32 d'armure.

### 2.2 Interactions déjà présentes

| # | Enchaînement | Effet | Retour visible |
|---|---|---|---|
| B-E1 | Compétence → encaisser → Compétence | Lancer à 26 + stock | Son `shield_block` par impact, anneau à la pose. **Aucune indication du niveau stocké** |
| B-E2 | Saut → Attaque (touché) → Attaque | Rupture directe | Aucun en arène |
| B-E3 | Dash + Attaque | Onde à l'arrivée | Faille au sol, secousse |
| B-E4 | Garde puis combo ou déplacement | La garde n'empêche ni d'attaquer ni de marcher : combo sous super-armure | Pose des remparts seulement, jamais expliqué |

### 2.3 Diagnostic

1. **Bouton sous-exploité** : remplir le stock demande 64 dégâts bruts en 1,35 s ; un coup de 15 donne +7,5. Appuyer deux fois de suite (26 dmg) est aussi bon et plus sûr.
2. **Passif fantôme** : Acier résonant vaut 0 sans objet, ne relie aucune pièce du kit (règle 5 du GDD) et n'a aucun retour.
3. **Fenêtre trop serrée** : l'onde du Bélier se décide en 6 ticks, sans tolérance après le dash.
4. **Redondance** : Rupture, onde du Bélier, plongeon et Citadelle sont quatre « ondes qui repoussent » (recul 20 à 36) ; elles éjectent les cibles au lieu de préparer le coup suivant.
5. **Temps morts** : récupérations verrouillées de 9 à 10 ticks et préparation d'ultime de 0,48 s sans mémoire d'entrée ; l'ultime détruit le stock.

### 2.4 Combos proposés

**B-A « Parade parfaite » — S (≈ 15 lignes)**
- Touches : Compétence juste avant l'impact → Compétence.
- Effet : si le premier impact arrive ≤ 12 ticks après la pose de la garde, le stock passe d'un coup au plafond (32 × `rempart_guard_mult`). Lancer suivant : 58 dmg.
- Retour : anneau et éclairs violets, sons `shield_block` + `breche_garde`, arrêt sur image `heavy`, étiquette `remparts_parfaits`.
- Code : `roster_kit.gd` > `use_skill` (noter le tick de pose), `store_impact`.

**B-B « Bélier-Rupture » — S (≈ 15 lignes)**
- Touches : Dash + Attaque → Attaque.
- Effet : si le Bélier a percuté au moins un ennemi, l'attaque suivante est la Rupture. Chaîne : 16 + 29 + 34 = 79 dmg.
- Fenêtre : récupération de 9 ticks + 14 ticks.
- Retour : pulse des remparts 2,6, son `breche_coup`, `combo_cue("ram_followup")`.
- Réglage lié : recul de l'onde du Bélier 20 → 10 pour que la Rupture touche.
- Code : `player.gd` > `_finish_ram_tick` ; extraire de `_plunge_land` une `open_finisher_link(kind, window)`.

**B-C « Citadelle chargée » — S (≈ 8 lignes)**
- Touches : Compétence (garde, stock) → Ultime.
- Effet : la Citadelle consomme le stock au lieu de le jeter : +stock × 2 dégâts (jusqu'à 76 + 64), rayon +15 % si le stock est au plafond.
- Retour : faille plus dense, lumière plus forte, `boss_slam`.
- Code : `roster_kit.gd` > `ultimate` (branche `breche`, l. 270-272).

```json
"combos": {
  "perfect_guard": {"window_ticks": 12, "store_ratio": 1.0},
  "ram_followup": {"window_ticks": 14, "requires_ram_hit": true},
  "charged_citadel": {"stock_mult": 2.0, "full_radius_bonus": 0.15}
}
```

### 2.5 Couverture des augments

| Pièce | Augments | Trou |
|---|---|---|
| attack | Arches télescopiques ×2, Bélier résonant ×2 | Plongeon |
| skill | Tank résonant ×2 | Durée de garde, conversion |
| ultimate | Faille profonde ×2 | — |
| passive | aucun (les objets d'armure génériques l'alimentent) | Passif à refaire avant d'en vendre |

---

## 3. Sévère (Arcaniste)

### 3.1 Ce qui existe dans le code

| Action | Valeurs lues | Détail |
|---|---|---|
| Croissant gauche / droit | 12 / 15 dmg, recul 3 / 4, phases 5/3/8 (16 ticks) | Vol courbe de 6,4 m en 0,27 s, rayon 0,72, puis posé 0,55 s, retour 0,25 s. Renvoie les orbes |
| Séparation (finisher) | 34 dmg (+8 par croissant forgé, en dur), recul 10, phases 8/4/12 (24 ticks) | Exige tous les croissants dehors. Écart latéral 2,6 m en 0,24 s. Cycle : 61 dmg en ≈ 70 ticks |
| Dash | 21 m/s, 9 ticks, recharge 0,8 s | **En dur** |
| Attaque en dash | 20 dmg, recul 7, 9 ticks à 20 m/s, rayon 1,6, récup 7 | **En dur**. Chaque touche ajoute une braise de 7 dmg / 1,4 m (en dur, `roster_kit.gd` l. 260) |
| Attaque aérienne | 28 dmg, rayon 3,4, recul 14, onde au 13e tick sur 26 | Une par envol. Fait détoner le sceau si elle est au-dessus |
| Sceau de braise | 3 pulsations de 12 dmg, rayon 2,5, à 4,7 m, recharge 4,8 s | Pulsations à 0 / 0,35 / 0,70 s, puis le sceau disparaît |
| Détonation | 26 dmg, rayon 3,0 | Finisher ou onde aérienne dans le sceau. **Annule les pulsations restantes** |
| Passif Braise royale | — | **Un nom, aucune donnée, aucun code** |
| Ultime Couronne ardente | 82 dmg, cône ±33°, 10,5 m, recul 24, préparation 1,0 s immobile | Aucun lien avec le sceau |

**Écarts**
- `balance` annonce 3 pulsations + 26 = 62 par lancer. Réel : 36 sans détonation, 50 au mieux (détonation entre la 2e et la 3e pulsation), 38 si elle part après la 1re.
- Pas de bloc `dash_attack` dans `severe.json` ; voir T1.
- La reprise « percée → coup 2 » est émise mais sans effet : l'étape du combo vient de l'état des croissants (`_start_attack` l. 753-757).
- Dans `_plunge_land`, la branche `severe` est du code mort (elle ne plonge jamais).
- `attack.half_angle_deg` et `attack.combo_window_ticks` ne pilotent rien pour elle.

### 3.2 Interactions déjà présentes

| # | Enchaînement | Effet | Retour visible |
|---|---|---|---|
| S-E1 | Attaque ×2 → Attaque | Séparation | Libellé HUD « Croissants… », traînées de flammes |
| S-E2 | Compétence → Séparation dans le sceau | Détonation | Anneau, son `severe_couronne` |
| S-E3 | Compétence → Saut → Attaque au-dessus du sceau | Détonation | Idem. Sceau posé à 4,7 m et vivant 0,7 s : quasi infaisable |
| S-E4 | Dash → Attaque | Braises de 7 dmg par cible | Anneau seul, non documenté |
| S-E5 | Lancer le 2e croissant | Prolonge la pose du 1er (`reserve`) | **Aucun** |

### 3.3 Diagnostic

1. **Récompense inversée** : détoner tôt fait perdre les pulsations restantes (gain net de +2 à +14) dans une fenêtre de 0,7 s. L'augment Soufflet ardent la réduit jusqu'à 0,32 s et travaille contre Cœur de fournaise.
2. **Passif absent** : Braise royale n'existe que par son nom.
3. **Temps morts** : pendant la séparation et le retour (≈ 14 ticks après la fin du finisher), puis à chaque retour de croissant, le clic est avalé sans son ni mémoire.
4. **Bouton hors sujet** : l'attaque en dash est une charge au corps à corps sur une héroïne à 83 PV, sans lien avec les croissants.
5. **Lisibilité** : l'onde aérienne part même quand les croissants sont dehors (`slam` n'anime que ceux en orbite) ; l'ultime (1,0 s) est plus long que la vie du sceau, donc sans combo possible.

### 3.4 Combos proposés

**S-A « Sceau armé » — S (≈ 25 lignes). Donne un contenu au passif Braise royale.**
- Touches : Compétence → Attaque ×3 dans le sceau, ou Saut + Attaque au-dessus.
- Effet : après la 3e pulsation le sceau reste armé 1,5 s (sans dégâts). La détonation n'annule plus rien : 26 + 12 par pulsation non jouée. Total constant de 62, ce qui aligne le bloc `balance`.
- Retour : l'anneau passe au blanc chaud quand il est armé ; détonation avec `Fx.impact`, secousse 0,5, son existant.
- Code : `roster_kit.gd` > `tick` (branche du sceau), `_detonate_braise_at`, `_clear_seal`, `reset`.

**S-B « Rappel tranchant » — M (≈ 55 lignes)**
- Touches : Attaque (1 ou 2 croissants posés) → Dash.
- Effet : les croissants dehors reviennent tout de suite vers elle et coupent sur leur trajet : 10 dmg chacun, une touche par ennemi et par croissant. Le cycle d'attaque repart plus tôt (répond au point 3).
- Fenêtre : tant qu'un croissant est en vol ou posé ; limitée par la recharge du dash (0,8 s).
- Retour : traînée de flammes au retour, son `severe_outils`, libellé HUD « Croissants rappelés ».
- Code : `severe_crescents.gd` nouvelle `recall()`, balayage dans la phase `RETURNING` ; `roster_kit.gd` > `_crescent_hit` ; `player.gd` > `_start_dash`.

**S-C « Couronne sur braise » — S (≈ 12 lignes). Dépend de S-A.**
- Touches : Compétence → Ultime en visant le sceau.
- Effet : si le centre du sceau est dans le cône à la libération, détonation ×2 (52) et rayon +1,0 m.
- Retour : colonne de braise sur le sceau, son `severe_onde`, secousse 0,6.
- Code : `roster_kit.gd` > `ultimate` (branche `severe`), paramètre de multiplicateur sur `_detonate_braise_at`.

```json
"combos": {
  "armed_seal": {"armed_time": 1.5, "pulse_carry": 1.0},
  "recall_cut": {"damage": 10.0, "knockback": 2.0, "radius": 0.72},
  "crown_ignite": {"detonation_mult": 2.0, "radius_bonus": 1.0}
}
```

### 3.5 Couverture des augments

| Pièce | Augments | Trou |
|---|---|---|
| attack | Éclat d'obsidienne | Attaque aérienne |
| skill | Braises rampantes ×2, Cœur de fournaise ×2, Soufflet ardent ×2 | Soufflet ardent à revoir (anti-synergie) |
| ultimate | aucun | Tout |
| passive | aucun | Le passif n'existe pas |

---

## 4. Demain-9 (Assassine)

### 4.1 Ce qui existe dans le code

| Action | Valeurs lues | Détail |
|---|---|---|
| Frontal / crochet | 10 / 12 dmg, recul 1,2 / 1,8, phases 4/3/6 (13 ticks) | Portée 2,15 m (×0,9 au crochet), demi-angles 24° / 41° **en dur**, élan +3,4 m/s en dur |
| Talon (finisher) | 26 dmg, recul 5,5, phases 9/4/12 (25 ticks) | Demi-angle 61° en dur. Marque 3 s chaque ennemi touché. Combo : 48 dmg en 51 ticks, critique 15 % |
| Dash | 30 m/s, 10 ticks (5 m), recharge 0,5 s | Vitesse et durée **en dur** |
| Coup de pied en dash | 24 dmg ; recul 4, 10 ticks à 34 m/s, rayon 0,9, récup 4 **en dur** | Touché : marque. Raté : 16 ticks sans dash ni saut |
| Talon plongeant | 23 dmg, rayon 1,75, recul 5, chute 30 m/s, récup 8 (+6 si raté) | Touché : ouvre le talon |
| Aller (1re pression) | Bond de 4,8 m, appui posé 1,35 s, recharge 3,6 s | **Aucun dégât, aucune marque, pas d'invulnérabilité** |
| Retour (2e pression) | 23 dmg sur le trajet (rayon 0,85), +12 sur cible marquée | Rembourse le dash de `runner_dash_refund`, qui vaut **0 sans augment** |
| Passif Temps volé | 12 % des dégâts directs, 4,5 % de zone, à ≤ 3 m ; réserve 8 PV, +6 PV/s | Les touches du retour soignent à toute distance |
| Ultime Trois secondes d'avance | 3 appuis de 18 dmg (rayon 1,65) tous les 0,095 s, puis 3 échos de 18 après 0,35 s | Triangle de 3,4 m de côté qui la ramène au départ |

**Écarts**
- Voir T1 : les valeurs en dur du dash et de la percée écrasent `demain_9.json`. Seuls `damage` et `miss_recover_ticks` sont réellement lus.
- `attack.half_angle_deg` (65) ne sert qu'au renvoi des orbes.
- Les cercles de l'ultime ne se recouvrent pas (2 × 1,65 < 3,4) : 36 dmg au plus par ennemi, contre 76 (Brèche) et 82 (Sévère).
- Le GDD dit que le dernier coup marque ; le coup de pied en dash marque aussi.

### 4.2 Interactions déjà présentes

| # | Enchaînement | Effet | Retour visible |
|---|---|---|---|
| D-E1 | Talon ou coup de pied en dash → Aller → Retour | 35 dmg, marque consommée, dash remboursé (augment) | Anneau de 0,2 à 0,3 s à la pose. **Aucun marqueur persistant** |
| D-E2 | Dash → Attaque (touché) → Attaque | Reprise au crochet | Aucun en arène |
| D-E3 | Saut → Attaque (touché) → Attaque | Talon direct | Aucun en arène |
| D-E4 | Tout coup au contact | Soin limité par la réserve | **Aucun** (ni effet, ni son, ni jauge de réserve) |
| D-E5 | Aller → Ultime → Retour | L'appui reste posé pendant l'ultime | Fortuit, jamais signalé |

### 4.3 Diagnostic

1. **Lisibilité** : on ne voit ni qui est marqué ni pour combien de temps ; le bonus du retour tient du hasard.
2. **Profondeur** : la marque ne rapporte que +12 ; la boucle « marque → retour → nouveau dash » n'existe qu'avec l'augment Nouvel appui.
3. **Bouton faible** : l'aller ne fait rien seul ; la compétence vaut 23 dégâts toutes les 3,6 s, moins qu'un talon.
4. **Ultime isolé** : 36 dégâts au plus par cible et aucun lien avec les marques ni l'appui.
5. **Passif invisible** : le soin et sa réserve n'ont aucun retour, le joueur ne peut pas jouer autour.

### 4.4 Combos proposés

**D-A « Boucle temporelle » — S (≈ 35 lignes, marqueur compris)**
- Touches : Talon (marque) → Compétence → Compétence (retour sur la cible) → Attaque.
- Effet : un retour qui touche une cible marquée rouvre le combo au talon (comme le plongeon) et rend 35 % de la recharge du dash sans augment. Boucle : 26 → 35 → 26, bornée par les 3,6 s de recharge.
- Fenêtre : 20 ticks après le retour.
- Retour : losange violet au-dessus de chaque cible marquée pendant 3 s (réutiliser `rust_marks.gd` avec une teinte) ; au retour marqué : arrêt sur image `heavy`, son `demain_echo`, `combo_cue("retour_followup")`.
- Code : `roster_kit.gd` > `_return_to_anchor`, `on_melee_hit`, `on_dash_hit` ; `player.gd` > `open_finisher_link` (la même que B-B) ; `rust_marks.gd` (teinte).

**D-B « Contretemps » — S (≈ 20 lignes)**
- Touches : Attaque, Attaque, courte pause, Attaque.
- Effet : un talon lancé dans les 10 derniers ticks de la fenêtre de combo (pause de 10 à 20 ticks après le crochet) frappe à ×1,5 (39) et remplit la réserve de Temps volé.
- Retour : à l'entrée dans la zone, flash vert des chaussures et tic sonore ; à l'impact, arc plus large et arrêt sur image `heavy`.
- Marteler le bouton donne le talon normal : le combo récompense le rythme, il n'est pas requis.
- Code : `player.gd` > `_start_attack` (lire la fenêtre restante avant `close_combo`), `_current_hit`, `_cancel_attack` ; `roster_kit.gd` nouvelle `refill_reserve()`.

**D-C « Trois temps » — S (≈ 10 lignes). Dépend du marqueur de D-A.**
- Touches : Ultime → Compétence → Compétence.
- Effet : les échos marquent les ennemis qu'ils touchent ; un aller-retour à travers la zone vaut 35 par cible marquée.
- Réglage lié : rayon des appuis 1,65 → 2,0 pour que les cercles se recouvrent.
- Code : `roster_kit.gd` > `tick` (branche des échos), `_area` qui renvoie les cibles touchées.

```json
"combos": {
  "loop": {"finisher_window_ticks": 20, "dash_refund": 0.35},
  "contretemps": {"late_ticks": 10, "damage_mult": 1.5, "refill_heal_reserve": true},
  "echo_marks": {"enabled": true}
}
```

### 4.5 Couverture des augments

| Pièce | Augments | Trou |
|---|---|---|
| attack | aucun | Coups de pied, durée et bonus de marque, coup de pied en dash |
| skill | Seconde suspendue ×2, Nouvel appui ×2 | — |
| ultimate | Paradoxe amplifié ×2 | — |
| passive | Rythme vital ×2 | — |

---

## 5. Règles communes aux combos proposés

- **Autorité** : chaque effet passe par `Combat.hit`, qui ne s'applique que sur le serveur. Les lancers restent validés par `HeroKit`.
- **Déterminisme** : toutes les fenêtres sont en ticks entiers ; aucun tirage ajouté. Les critiques restent tirés par `Combat.roll_crit` (`Rng.stream("combat")`).
- **Retour local** : effets, sons et arrêts sur image suivent ADR-0005 (affichage seul, simulation jamais ralentie).
- **Données** : un bloc `combos` par fiche ; un combo absent du bloc est désactivé. Prévoir `schema_version` 2 et la validation dans `HeroKit.validate`.
- **Tests** : un test GdUnit4 par combo dans `tests/unit/heroes/` (fenêtre respectée, fenêtre dépassée, valeurs lues du JSON).

## 6. Top 8 des chantiers (gain de ressenti / coût)

| Rang | Chantier | Héros | Taille | Pourquoi maintenant |
|---|---|---|---|---|
| 1 | Brancher `combo_cue` au HUD et aux sons en arène (reprises, tranche chargée, marques) | Tous | S | Révèle 6 combos déjà codés sans toucher au gameplay |
| 2 | S-A « Sceau armé » | Sévère | S | Répare une récompense inversée, crée le passif, corrige `balance` |
| 3 | D-A « Boucle temporelle » avec marqueur persistant | Demain-9 | S | Rend la marque lisible et donne une vraie boucle sans augment |
| 4 | B-A « Parade parfaite » | Brèche | S | Donne une raison de lire l'ennemi avant de garder |
| 5 | Mémoire d'entrée de 0,12 s (attaque, dash, saut) + tolérance après le dash pour l'onde du Bélier | Tous | S à M | Réactivité : supprime les clics avalés (T3) |
| 6 | F-A « Lame relais » | Fantassin | M | Le combo le plus expressif du lot ; réutilise le renvoi des orbes |
| 7 | D-B « Contretemps » | Demain-9 | S | Profondeur de rythme à coût minimal, lie le passif à l'attaque |
| 8 | Sortir les valeurs en dur vers les JSON (T1, braise du dash, angles des coups de pied, vitesses de la lame, durées des volées) | Sévère, Demain-9, Brèche, Fantassin | M | Condition pour régler tout le reste sans toucher au code |

Suite logique : F-B, B-B, B-C, S-C, D-C (tous S), puis S-B (M) et la refonte du passif de Brèche (décision de design à prendre : stock d'impacts persistant ou lien armure → garde).
