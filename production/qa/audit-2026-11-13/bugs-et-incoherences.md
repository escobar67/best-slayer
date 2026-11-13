# Audit qualité — bugs probables et incohérences (2026-11-13)

Auteur : qa-lead (agent), branche `claude/2026-11-13-audit`. **Lecture seule** : aucun fichier de jeu modifié, Godot
non lancé (une mesure de performance tournait en parallèle). Tous les constats viennent d'une lecture du code et des
données (grep, lecture ciblée, scripts Python de recoupement). Les performances sont traitées dans un autre rapport.

Légende : **certain** = vérifié dans le code ou les données ; **probable** = chemin de code établi, mais le
déclenchement en jeu n'a pas été observé ; **à vérifier** = soupçon, à confirmer en jeu ou par un test.
Sévérité : **bloquant** / **gênant** / **mineur**.

**Aucun constat bloquant.** Aucun plantage certain ni aucune corruption de partie n'ont été trouvés. Les règles
dures du projet (hasard à graine, autorité serveur sur les dégâts) sont respectées (voir « Contrôles sans constat »).

---

## Constats (du plus grave au moins grave)

### 1. Les valeurs de dash de Sévère et Demain-9 sont écrites dans le code et écrasent leurs fiches JSON — gênant, certain
- **Où** : `src/gameplay/player/player.gd:218-225` (`_ready`).
- **Preuve** :
  ```gdscript
  "severe":
      dash_speed = 21.0
      dash_ticks = 9
      _dash_attack_cfg.merge({"damage": 20.0, "knockback": 7.0, "strike_speed": 20.0, "strike_ticks": 9, "hit_radius": 1.6, "recover_ticks": 7}, true)
  "demain_9":
      dash_speed = 30.0
      dash_ticks = 10
      _dash_attack_cfg.merge({"knockback": 4.0, "strike_speed": 34.0, ...}, true)
  ```
  `_load_hero()` (l. 210, puis l. 1702 `_dash_attack_cfg.merge(hero.get("dash_attack", {}), true)`) s'exécute
  **avant** ce `match`. La fusion en dur passe donc après les données et les écrase. `severe.json` n'a pas de bloc
  `dash` ni `dash_attack`. `demain_9.json` n'a que `dash_attack.damage` et `miss_recover_ticks`. Seule Brèche lit
  son dash dans ses données (`hero.dash`).
- **Impact joueur** : régler le dash de ces deux héros dans `assets/data/heroes/*.json` ne fait rien (ou est écrasé
  sans bruit). C'est contraire à `.claude/rules/gameplay-code.md`, et la fiche de héros ne peut pas montrer ces valeurs.
- **Correction** : ajouter des blocs `dash` (`speed`, `ticks`) et `dash_attack` complets dans `severe.json` et
  `demain_9.json` avec les valeurs actuelles. Remplacer le `match` par une lecture générique de `hero.dash`, comme pour
  Brèche, et fusionner `dash_attack` une seule fois, depuis les données. Ajouter un test qui charge chaque fiche et
  vérifie `dash_speed`, `dash_ticks` et `_dash_attack_cfg`.

### 2. Le lint des textes en dur ne couvre pas `src/gameplay/` ni `src/core/` : environ 60 textes visibles échappent à `tr()` — gênant, certain
- **Où** : `tests/unit/ui/string_lint_test.gd:10` (`const ROOTS := ["res://src/ui/", "res://src/levels/hub/"]`).
  Exemples de textes affichés au joueur hors de ces dossiers (même règle de détection que le lint, messages
  `push_error` exclus) :
  - `src/gameplay/match/match_server.gd:464` `"Le forgeron est disponible entre les vagues"`, `:615` `"Seul le serveur valide les transactions"`, `:617` `"La partie est terminée"`. Ces refus sont lus par l'écran du Forgeron. À la ligne 467, la même fonction renvoie pourtant `tr("forge.no_effect")` : deux régimes dans une seule fonction.
  - `src/gameplay/match/run_forge.gd:108-123` : `"Service inconnu"`, `"Arme au rang maximal"`, `"Voie au maximum"`, `"Mutation active"`, `"Arme +%d requise"`.
  - `src/gameplay/economy/wallet.gd:97-102` : `"Coût invalide"`, `"Il manque " … " et "` (construction de phrase non traduisible).
  - `src/gameplay/events/event_director.gd:84,88` : `"Autel du Pacte"`, `"Marchand Louche"`.
  - `src/gameplay/player/player.gd:1170,1172` : invites `"Lancer les remparts"`, `"Rappeler la lame"`.
  - `src/core/launch_model.gd:8-143` (25 chaînes) : libellés des modes, statistiques du profil, historique, bouton « Reprendre la partie — … », fiche de héros (`"PV %d · Armure %d · Vitesse %.1f m/s"`…) affichés dans le hub (`src/levels/hub/hub.gd:362-393`).
- **Impact joueur** : ces écrans ne peuvent pas être traduits, et le lint donne une fausse assurance (« ne peut que
  décroître ») puisqu'il ne voit pas ces fichiers. Une partie des messages de refus du Forgeron passe par `tr()` et
  l'autre non.
- **Correction** : ajouter `res://src/core/` et `res://src/gameplay/` à `ROOTS`, avec un compteur initial par
  fichier dans la liste historique. Côté gameplay, renvoyer des **codes** de refus (`"forge.not_now"`,
  `"wallet.missing"`…) et faire la traduction dans l'interface, avec arguments via `tr(...) % [...]`. Migrer
  `launch_model.gd` vers des clés `hub.records.*` et `launch.mode.*`.

### 3. Mourir ne fait perdre ni la série ni les bonus actifs, contrairement au GDD — mineur, certain (écart GDD)
- **Où** : `src/gameplay/match/match_server.gd:263-279` (`_on_hero_died`) et `src/gameplay/player/player.gd:1890-1904` (`respawn`).
- **Preuve** : le GDD `design/gdd/gestion-de-partie.md` R8 (l. 72) dit : « Ce qu'on perd à la mort (tous modes) :
  les bonus actifs (modificateurs temporaires de Stats), les séries ». Or `_on_hero_died` ne touche pas à `streak`,
  et `respawn()` ne retire aucun modificateur temporaire de `stat_block` (ralentissement `slow`, etc.). De plus,
  `wave_manager.gd:571-572` compte **toute** mort d'ennemi dans la série (`server.register_kill()`), y compris
  pendant que le héros est mort. Le délai de réapparition (3 s, `arena_waves.json`) est plus court que la fenêtre de
  série (`STREAK_GAP` 4 s) : la série et son bonus de dégâts (jusqu'à +10 %) survivent donc à la mort.
- **Impact joueur** : la mort punit moins que prévu par le design. L'écart est faible en chiffres, mais il change
  une règle validée.
- **Correction** : dans `_on_hero_died`, mettre `streak = 0`, appeler `_apply_streak()` et
  `_last_kill_clock = -100.0`. Dans `respawn()`, retirer les sources temporaires (`stat_block.remove_source("slow")`
  et toute source à durée). Ajouter un test dans `tests/unit/match/`.

### 4. L'état de plongée n'est pas remis à zéro à la mort, sauf pour Brèche : risque de plongée gratuite à la réapparition — mineur, probable
- **Où** : `src/gameplay/player/player.gd:1289-1297` (`_die`) et `:1890` (`respawn`).
- **Preuve** : `_plunging`, `_plunge_recover`, `is_dashing` et `_cancel_attack()` ne sont remis à zéro que
  `if hero_id == "breche"`. Ni `respawn()` ni `_die()` ne remettent `_plunging = false` pour le Fantassin et
  Demain-9, qui ont une plongée (`plunge` dans leur fiche). Pendant la chute, la plongée ne rend pas invulnérable
  (`is_invulnerable`, l. 294). Au premier tick après la réapparition, `velocity.y = -fall_speed` (l. 420-421), puis
  `_plunge_land()` (l. 436-437) inflige les dégâts de plongée au point de réapparition et bloque le héros pendant
  `recover_ticks`. `_riposte_left` (Second souffle) n'est pas remis à zéro non plus.
- **Impact joueur** : un héros tué en pleine plongée réapparaît en frappant le sol, avec un court blocage des
  commandes. Le comportement est incohérent, mais rare.
- **Correction** : sortir la remise à zéro du `if hero_id == "breche"` et l'appliquer à tous les héros (`_plunging`,
  `_plunge_recover`, `is_dashing`, `_strike_ticks_left`, `_riposte_left`, `_return_cut`, `_cancel_attack()`).
  Reproduire : Fantassin, plongée au-dessus d'un Tireur avec 1 PV.

### 5. Un boss de mi-parcours déclenché à l'heure interrompt la vague sans la « terminer » : l'événement de cette vague est perdu — mineur, probable
- **Où** : `src/gameplay/waves/wave_manager.gd:471-474` (`_check_schedule` → `_start_mid_boss` en pleine vague) et
  `:541-558` (`_on_boss_died` → `BREAK` puis vague suivante).
- **Preuve** : `_end_wave()` (l. 226-234) est le seul endroit qui émet `wave_cleared` et appelle
  `events.on_wave_cleared(current_wave, …)`. Un boss déclenché par `mid_boss_times` (600 s et 1200 s en mode
  complet) pendant une vague passe directement en `BOSS`. Après le boss, `_start_next_wave()` incrémente
  `current_wave` sans que la vague interrompue ait été terminée. Si la vague interrompue est une vague à événement
  (3, 6, 9, 12, 15 ou 18, `events.json`), la fenêtre d'événement disparaît. La prime de fin de vague
  (`reward_short_wave`) n'est pas versée non plus, mais elle n'existe qu'en mode tranche, qui n'a pas de boss à
  l'heure.
- **Impact joueur** : selon le rythme de la partie, un Autel, une Anomalie ou un Marchand prévu n'apparaît jamais.
  Le nombre d'événements dépend donc de la vitesse du joueur, sans que ce soit une règle écrite dans le GDD.
- **Correction** : à décider avec le créateur. Soit appeler `wave_cleared` sans prime au début d'un boss à l'heure,
  soit reporter la fenêtre d'événement à la pause qui suit le boss si la vague interrompue en portait une. Le
  documenter dans `design/gdd/evenements-aleatoires.md` (Edge Cases).

### 6. Valeurs de jeu en dur restantes dans `src/` — mineur, certain
- `src/gameplay/player/player.gd:137-138` : valeurs par défaut de `_dash_attack_cfg` et `_plunge_cfg` (dégâts 20,
  recul 10, rayon 2,6…). Ce sont les valeurs réellement utilisées par Sévère (voir n° 1).
- `src/gameplay/player/player.gd:880` et `:989` : recul de l'explosion de « Finisher Explosif » `8.0` en dur, alors
  que `special_params.finisher_blast` contient déjà `damage` et `radius`.
- `src/gameplay/player/player.gd:1771` : recul de l'éclat de rouille `4.0` en dur (le reste vient de `passive`).
- `src/gameplay/player/player.gd:1242` : petit bond `velocity.y = 3.0` quand le héros est touché.
- `src/gameplay/match/match_math.gd:11-16` : `SOLO_RESPAWNS`, `STREAK_GAP` (4 s), `SAFE_ENEMY_DIST` (10 m),
  `SAFE_HAZARD_DIST` (4 m) et la pente de rage (`0.1` par minute, l. 70) sont des constantes. Le GDD les définit
  comme réglages et `arena_waves.json` porte déjà `respawn_delay`, `solo_respawns`, `enrage_start` et `enrage_max`.
- **Correction** : déplacer ces valeurs dans `special_params.finisher_blast.knockback`, `heroes/*.json > passive.burst_knockback`, `hero_controller.json` et `arena_waves.json`, avec la constante actuelle comme valeur de repli.

### 7. Plafond de réapparitions en double : une difficulté ne peut pas donner plus de 2 vies — mineur, certain
- **Où** : `src/gameplay/match/match_server.gd:267` et `src/gameplay/match/match_math.gd:31-32`.
- **Preuve** : `if MatchMath.can_respawn_solo(respawns_used) and respawns_used < respawns_total()`.
  `can_respawn_solo` compare à la constante `SOLO_RESPAWNS := 2`, alors que `respawns_total()` lit
  `cfg.solo_respawns`, que `DifficultyRules` ajuste selon la difficulté (GDD R5b).
- **Impact joueur** : aucun aujourd'hui (Normal 2, Difficile 1). Une difficulté « Facile » à 3 vies serait bloquée
  à 2 sans aucun message.
- **Correction** : ne garder que `respawns_used < respawns_total()`.

### 8. `Rng.end_match()` n'est jamais appelé : le hasard reste « en partie » après la fin — mineur, certain
- **Où** : `src/gameplay/match/match_server.gd:320-336` (`end_match`). Une recherche de `Rng.end_match` dans `src/`
  ne trouve aucun appel.
- **Preuve** : les garde-fous de type `Rng.get_state() == Rng.State.SEEDED`
  (`src/gameplay/enemies/enemy_base.gd:206`) sont toujours vrais après une première partie, même dans le hub ou le
  menu. Les flux de la partie terminée continuent d'avancer si quelque chose tire encore entre l'écran de fin et le
  changement de scène.
- **Impact joueur** : aucun visible aujourd'hui. L'état documenté par l'ADR-0007 (`UNSEEDED → SEEDED → ENDED`)
  n'est pas respecté, et un futur rejeu ou un test qui s'appuie sur `ENDED` serait faussé.
- **Correction** : appeler `Rng.end_match()` dans `MatchServer.end_match()` après `ProfileService.record_match`,
  et dans `_exit_tree`.

### 9. `Rng.stream()` peut renvoyer `null` et des appelants ne le vérifient pas — mineur, à vérifier
- **Où** : `src/gameplay/combat/combat.gd:70` (`Rng.stream("combat").chance(chance)`),
  `src/gameplay/enemies/enemy_ranged.gd:35,82-83`.
- **Preuve** : `Rng.stream` renvoie `null` hors partie (`State.UNSEEDED`). Le hub et `fonderie_test.gd` appellent
  `Rng.begin_match` pour cette raison (`hub.gd:54`, `fonderie_test.gd:37`), mais `cour_des_astres_morts.gd`
  (ouverte directement depuis le menu, `main_menu.gd:101`) ne le fait pas. Un héros à critique (Demain-9 :
  `crit_chance` 0,15) qui frappe une cible dans une scène non semée produirait une erreur sur `null`.
- **Impact joueur** : erreur de script, voire arrêt du coup, **si** la Cour contient une cible frappable. Je ne l'ai
  pas vérifié.
- **Correction** : faire renvoyer `false` à `Combat.roll_crit` quand le flux est `null`, ou appeler `Rng.begin_match`
  dans chaque scène jouable hors partie, comme le hub.

### 10. Le minuteur des marques de Rouille tourne dans `_process`, sur un nœud d'affichage — mineur, certain
- **Où** : `src/gameplay/player/rust_marks.gd:39-45`.
- **Preuve** : le nombre de marques (`count`), lu par `rust_rip()` pour calculer les dégâts bonus et l'éclat
  (`player.gd:1760`), expire dans `_process(delta)` d'un `Label3D`. L'expiration n'est donc pas alignée sur le tick
  fixe de 60 Hz (ADR-0006) et dépend de la cadence d'affichage. L'état de gameplay vit dans un nœud de présentation.
- **Impact joueur** : à la limite des 4 s, une marque peut expirer une image plus tôt ou plus tard selon la machine.
  Le rejeu et le futur réseau ne sont pas déterministes.
- **Correction** : passer le minuteur en `_physics_process` (ou en ticks), ou mieux, garder les marques côté héros
  et laisser le `Label3D` seulement les afficher.

### 11. La liste historique du lint est trop haute : des régressions passeraient sans être vues — mineur, certain
- **Où** : `tests/unit/ui/string_lint_baseline.json`.
- **Preuve** (recompté avec la règle du test) : `forge_shop.gd` 1 réel pour 20 tolérés, `combat_hud_model.gd` 8 pour
  23, `levelup_ui.gd` 11 pour 19, `main_menu.gd` 10 pour 18, `hud.gd` 5 pour 7.
- **Impact joueur** : indirect. On peut réintroduire jusqu'à 19 textes en dur dans l'écran du Forgeron, qui vient
  d'être refait, sans faire échouer la CI.
- **Correction** : baisser les compteurs aux valeurs réelles. Si possible, ajouter `forge_shop.gd` à `MIGRATED`
  une fois sa dernière chaîne migrée.

### 12. `wave_manager._ready` reprend après un `await` sans vérifier qu'il est toujours dans l'arbre — mineur, probable
- **Où** : `src/gameplay/waves/wave_manager.gd:106-111`.
- **Preuve** : `await get_tree().process_frame` puis `server.start(...)`, sans `is_instance_valid(self)` ni
  `is_inside_tree()`. Si la scène est quittée pendant cette image (test, retour rapide au hub), `start()` s'exécute
  sur un nœud sorti de l'arbre (`get_tree()` vaut `null` dans `start()` → erreur). Pendant l'attente,
  `_physics_process` tourne déjà avec un `server` non démarré (sans effet visible aujourd'hui).
- **Correction** : `if not is_inside_tree(): return` après l'`await`, et `set_physics_process(false)` jusqu'à la
  fin de `server.start()`. `levelup_ui.gd:107-110` montre le bon modèle.

---

## Contrôles sans constat (certains)
- **Hasard hors flux nommés** : aucun `randf()`, `randi()`, `RandomNumberGenerator.new()`, `shuffle()` ni
  `pick_random()` dans la simulation. Les seuls tirages hors `Rng.stream` passent par `Rng.cosmetic()` (secousse de
  caméra `player.gd:1605`, gemmes d'XP, chiffres de dégâts `fx.gd:292`, sons). ADR-0007 respecté.
- **Autorité** : `Combat.apply` refuse hors serveur (`combat.gd:26`). Kills, phases, transactions, offres et
  relances sont validés par `MatchServer` avec `Rng.is_authority()`.
- **Noms obsolètes** : « Rouillard », « Cracheur » et « Bastion » n'apparaissent plus que dans la table de
  compatibilité des parties suspendues (`wave_manager.gd:46`). Rien n'est visible par le joueur dans `src/`,
  `assets/data/` ou `fr.po`. « Vulcain 2.0 » reste volontairement dans `fr.po:242`, où il est présenté au joueur
  comme le demandait le créateur, et dans la liste des noms d'Uniques (`loot_items.json:1034`).
- **Clés de traduction** : toutes les clés `tr("…")`, `"sheet.…"`, `"cue.…"`, `"hud.…"`, `"forge.…"`, etc.
  utilisées dans `src/` existent dans `assets/i18n/fr.po`, et chaque `msgid` du `.po` est référencé dans `src/` ou
  `assets/data/`.
- **Descriptions d'objets ↔ valeurs** (`loot_items.json`, recoupement automatique des nombres des descriptions avec
  `stats` et `special_params`) : pas d'écart. Valeurs vérifiées : « Tempête élargie » (8 + 4 = 12 lames), « Cape du
  Dernier Souffle » (4 s de riposte, recharge en 30 kills), « Tranche rouillée » épique (+6 → +12 via
  `recall_cut_mult` 1,0), « Citadelle chargée » (1,2 s = `ultimate.charged_guard_time`), garde de Brèche (+2/+20 =
  `guard_armor_step`/`guard_armor_cap` × niveau), « Finisher Explosif » (3e coup, et les quatre héros ont un combo
  de 3).
- **Libellés de modes** (`launch_model.gd:8-9`) cohérents avec `arena_waves.json` : complet = 20 vagues, 2 boss de
  mi-parcours et le boss final ; tranche = 8 vagues et 1 boss.
- **Calendrier des boss** : 600 s, 1200 s, boss final au plus tard à 1620 s, conforme au GDD (« 10 et 20 min, final
  vers 25 – 27 min »).
- **`_prewarm` de l'écran d'amélioration** (`levelup_ui.gd:105-110`) : vérifie bien la validité après `await`.

## Non couvert dans cette passe (à faire)
- Recoupement complet des textes de `stats.json`, `forge.json`, `events.json`, `mutators.json` et `meta.json` avec
  leurs valeurs (seul `loot_items.json` a été recoupé automatiquement).
- Références aux cartes retirées le 2026-11-13 dans d'autres fichiers (tests, GDD, `fr.po`) : comparer
  `git show 776e1f3^:assets/data/loot_items.json` aux identifiants actuels.
- `petard.gd:65` : l'explosion à la mort est différée d'une image physique avec `CONNECT_ONE_SHOT` sur le Pétard
  lui-même. Si l'ennemi mort est libéré avant la prochaine image physique, la connexion disparaît avec lui et
  l'explosion n'a pas lieu. À vérifier : délai de libération dans `enemy_base._die`, et test « Pétard tué pendant
  la mèche → explosion ».
- Boss (`boss_base.gd`, `grand_recycleur.gd`) et HUD (`hud.gd`, `forge_shop.gd`) relus seulement en partie.

## Reproduire / vérifier
- Lint étendu (sans Godot) : la logique de `string_lint_test.gd` a été réécrite en Python dans le bac à sable de la
  session. Pour la CI : ajouter les racines (constat n° 2) puis lancer la commande `commands.test` de
  `project.yaml`, réduite à `res://tests/unit/ui`.
- Constat n° 4 : arène Fonderie, Fantassin ou Demain-9, mourir pendant une plongée, observer la réapparition.
- Constat n° 5 : mode complet, `MatchSettings.seed` fixe, rester dans la vague 9 jusqu'à 10:00, tuer le boss,
  vérifier qu'aucun événement n'apparaît pour la vague 9.
