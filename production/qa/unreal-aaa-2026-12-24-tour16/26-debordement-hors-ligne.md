# Débordement hors ligne : comparaison finale Unreal / Godot

Arbre jugé : `wt-555` (tête 578bbe3d), contre `wt-gd`. Lecture seule. Rien n'a été vu dans le moteur.
Chemins : `S` = `unreal/BestSlayer/Source/BestSlayer/Private`, `G` = racine Godot.

## Verdict

Portage fidèle dans l'ensemble : calendrier, économie, envois, Fanal, boss du centre, bots, salon, HUD et fin suivent Godot.
**7 écarts : 0 P0, 2 P1 (E100, E101), 4 P2 (H64 à E102), 1 P3 (S46).** Six sont certains, un est probable (E102).
Les tests ne les voient pas : « 72 / 72 tests verts » (`run.sh pvp`).

## Notes par sous-bloc (7 au plus, rien n'est vu dans le moteur)

| Sous-bloc | Note | Raison |
|---|---|---|
| Règles, calendrier, chute, mort subite | 7 | aucun écart trouvé |
| Envois, économie, rythme des vagues | 6 | E100, E101 |
| Fanal et boss du centre | 7 | aucun écart de règle trouvé |
| Cadeau empoisonné | 6 | S46, et ses Pétards suivent E100 |
| Combat entre héros | 6 | H64 |
| Bots | 7 | relus ligne à ligne |
| Salon et fin de partie | 7 | aucun écart hors décisions |
| HUD, annonces, textes | 7 | tous les textes `pvp.*` sont lus |
| Sons et musique | 6 | S46 |
| Arène et effets dans le monde | 6 | V97, R76 ; détails fins non contrôlés |

## Tableau de couverture

| Fichier Godot | Dans Unreal | État |
|---|---|---|
| `gameplay/pvp/debordement_rules.gd` | `BSDebordementRules`, `BSDebordementSends` | fidèle, sauf **V97** (`_no_pool`) |
| `pvp_economy.gd`, `pvp_match_state.gd`, `pvp_match_stats.gd` | `BSPvpEconomy`, `BSPvpMatchState`, `BSPvpEnd` | fidèle |
| `pvp_wave_pacer.gd` | `BSPvpWavePacer` | fidèle |
| `debordement_director.gd` | `BSPvpMatch`, `BSPvpDirector` | écarts **E101, V97, E102, S46** |
| `pvp_combat_rules.gd`, `pvp_hero_combat.gd` | `BSPvpCombatRules`, `BSPvpDuel`, `BSPvpDuelGuard`, `BSPvpHeroes` | écart **H64** ; pas de recharge du dernier souffle : voulu, V-15 |
| `enemies/enemy_base.gd` (parties PvP) | `BSEnemyBase`, `BSPvpDirector` | écarts **E100, E102** |
| `waves/wave_manager.gd` (parties PvP) | `BSPvpMatch`, `BSPvpDirector` | écarts **E101, V97** ; retour des monstres sortis de l'arène non vérifié |
| `fanal.gd` | `BSPvpFanalActor`, `BSFanalRules` | règles fidèles ; V-25, V-26, V-42 |
| `fanal_look.gd` | `BSPvpFanalModel`, `BSPvpFx` | non vérifié en détail |
| `centre_boss.gd` | `BSPvpMatch`, `BSPvpDirector` | fidèle ; V-04, V-19, V-27, V-31, V-34 |
| `poisoned_gift.gd` | `BSPvpGiftActor`, `BSPvpDirector` | fidèle, sauf **S46** |
| `pvp_bot_brain.gd`, `pvp_bot_pilot.gd` | `BSPvpBotBrain`, `BSPvpBotPilot` | fidèle ; V-35, V-36, V-49 |
| `debordement_mirror.gd` | aucun hors ligne | hors sujet (réseau) |
| `ui/debordement_hud.gd`, `ui/pvp/*` (barre, menu, fil, guide, mèche) | `BSPvpHud`, `BSPvpHudView`, `BSPvpHudActor` | fidèle ; V-38, V-44, V-50, V-52, V-58 |
| `pvp_lobby_model.gd`, `pvp_lobby_screen.gd` | `BSPvpLobby`, `BSPvpLobbyShow` | modèle fidèle ; fin de l'écran non relue ; V-33, V-51 |
| `pvp_lobby_stage.gd` | `BSPvpLobbyStage` | non vérifié |
| `pvp_end_model.gd`, `pvp_end_screen.gd` | `BSPvpEnd`, `BSPvpEndShow` | fidèle ; scène voulue, V-60 |
| `ui/pvp/pvp_forge_draw.gd` | `BSPvpForge*` | hors sujet, relu ailleurs |
| `levels/pvp/debordement_layout.gd` (murs, fosse, herses) | `BSDebordementLayout`, `BSPvpArenaActor` | fidèle |
| `debordement_ramparts.gd`, `debordement_yard.gd` | `BSDebordementLayout` | tracé relu côté Unreal seulement, mêmes clés lues |
| `debordement_arena.gd` (`tame_decor`) | `BSPvpArenaActor` (`CalmFonderie`) | écart **R76** |
| `vfx/fog_curse_fx.gd`, `vfx/heavy_curse_fx.gd` | `BSPvpFx::Fog`, `BSPvpFx::Yoke` | mêmes éléments ; brume dessinée avec d'autres valeurs, à juger en jeu |
| `pvp_miniboss_arrival.gd` | `BSPvpFx::Rift` | non comparé en détail ; refait selon V-59 |
| `core/music_service.gd` (`_follow_pvp`) | `BSAudioSubsystem`, `BSMusicModel` | fidèle ; V-21, V-40 |
| `pvp_items.json` | aucun | non porté voulu, V-02 |

## Écarts

- [P1][certain] **E100 — L'explosion d'un monstre envoyé blesse ceux qui l'ont payé** — un envahisseur qui se bat près des Pétards de son équipe prend leurs dégâts et leur recul ; cela vaut aussi pour les Pétards du cadeau empoisonné. Godot : `G/src/gameplay/enemies/enemy_base.gd:517-520` et `:528-531` (l'équipe de `pvp_sent_by` est épargnée, CA-P13). Unreal : `S/Enemies/BSEnemyBase.cpp:610-649`, `Blast` touche tout héros à portée et ne connaît pas l'envoyeur. Correction attendue : donner au monstre l'équipe qui l'a envoyé, et sauter ses héros dans `Blast`. Critère de réussite : test où un Pétard envoyé par Rouge explose entre un héros rouge et un bleu ; seul le bleu perd des PV.
- [P1][certain] **E101 — En 2 contre 2, chaque gemme donne 20 % d'XP en moins** — les niveaux et les cartes arrivent plus tard que prévu. Godot : `G/src/gameplay/waves/wave_manager.gd:1279-1280` et `wave_schedule.gd:72-73`, palier divisé par 1 + 0,6 × (N − 1), soit 1,6 à deux (`G/assets/data/arena_waves.json:81`). Unreal : `S/PvP/BSPvpDirector.cpp:954` divise par le nombre de héros, soit 2, alors que `BSWaveSchedule::XpScale` (`S/Waves/BSWaveSchedule.cpp:72`) fait déjà le bon calcul. V-13 parle du partage à 15 m, pas de ce diviseur. Correction attendue : appeler `BSWaveSchedule::XpScale`. Critère de réussite : à palier 1, échelle de 0,625 à deux héros et de 1 à un seul.
- [P2][certain] **H64 — Brèche perd « Acier résonant » contre un héros** — l'armure gagnée n'augmente plus ses dégâts en duel, alors qu'elle les augmente toujours contre les monstres. Godot : `G/src/gameplay/pvp/pvp_hero_combat.gd:190-191` ajoute `armor_power_bonus()` (`G/src/gameplay/player/player.gd:932-938`) à la puissance du duel. Unreal : `S/PvP/BSPvpDuel.cpp:87-109`, `PowerBonus` ne lit que les bonus de `damage_mult` ; le passif reste dans `BSBrecheKit.cpp:319-328`, dont la valeur est remplacée en duel. Correction attendue : ajouter le bonus d'armure de Brèche avant `PowerFactor`. Critère de réussite : avec 40 d'armure gagnée, le facteur de duel égale celui de Godot avec un bonus de +0,2.
- [P2][certain] **V97 — L'arrivée d'un envoi ne porte pas la couleur de l'envoyeur** — la lueur au sol d'un monstre envoyé ressemble à celle d'un monstre de vague ; le mini-boss, lui, garde une lueur au sol que Godot cache sous sa colonne. Godot : `G/src/gameplay/waves/wave_manager.gd:1146-1150` et `:1163-1164`, `G/src/gameplay/pvp/debordement_rules.gd:267`. Unreal : `S/PvP/BSPvpDirector.cpp:830-838` pose toujours la même marque ; `bNoPool` est rempli (`BSDebordementSends.cpp:44`, `BSPvpMatch.cpp:921`) mais jamais lu. Correction attendue : teinter la marque des envois à la couleur relative de l'envoyeur, et ne pas en poser quand `bNoPool` est vrai. Critère de réussite : capture d'une Meute adverse et d'une vague côte à côte, distinctes au sol ; aucune lueur sous le mini-boss.
- [P2][certain] **R76 — Vapeur et flammes restent allumées autour des Fanaux** — les jets de vapeur peuvent passer pour la fumée d'une tour blessée, et les vasques gardent leur flamme alors que leur lumière est éteinte. Godot : `G/src/levels/pvp/debordement_arena.gd:91-138`, `tame_decor` coupe la vapeur à moins de 48 m d'un Fanal (`steam_clear_m`) et cache lumière et cœur des feux à moins de 34 m (`forge_cold_m`). Unreal : `S/PvP/BSPvpArenaActor.cpp:146-184`, `CalmFonderie` n'éteint que les lampes « Brasero » ; les modules `vapeur` et `flamme` de `S/Arena/BSFonderieKit.cpp:318` et `:344` restent posés ; `steam_clear_m` n'est jamais lu. Correction attendue : retirer ces modules dans les mêmes rayons. Critère de réussite : aucune instance de `vapeur` à moins de 48 m ni de `flamme` à moins de 34 m d'un Fanal, et une capture de chaque Fanal.
- [P2][probable] **E102 — Les monstres d'une moitié visent les héros descendus dans la fosse** — pendant le boss du centre, ils continuent de suivre ou de tirer sur un héros qui n'est plus dans leur moitié. Godot : `G/src/gameplay/enemies/enemy_base.gd:451-457`, la fosse est une zone à part (« centre »), donc hors de leur vue. Unreal : `S/PvP/BSPvpDirector.cpp:364-377` et `:943` ne regardent que le signe de X. V-04 dit « sa moitié » sans parler de la fosse. Le code est lu des deux côtés ; l'effet ressenti dépend des murs de la fosse, à voir en jeu. Correction attendue : exclure les héros à moins de `pit_radius` du centre. Critère de réussite : test où un héros en (3, 0) n'est vu par aucun monstre de moitié, mais l'est par le boss.
- [P3][certain] **S46 — Le cadeau ouvert joue d'autres sons** — l'or sonne comme un objet ramassé au lieu d'une gemme, et les Pétards ont un son d'annonce que Godot n'a pas. Godot : `G/src/gameplay/pvp/debordement_director.gd:1058-1060`, son `sound_gold` = « gem » (`G/assets/data/currencies.json:57`), rien pour les Pétards. Unreal : `S/PvP/BSPvpDirector.cpp:876-878`, « item_gain » et « gate_announce » écrits en dur. Correction attendue : lire `sound_gold` et ne rien jouer pour les Pétards, ou inscrire ce choix dans DECISIONS.md. Critère de réussite : le son demandé à l'ouverture suit la donnée.

## Clés JSON ignorées par Unreal

Comparaison par script des noms de clés présents dans le code Godot et absents des textes du code Unreal. Unreal lit les fichiers de `assets/data`, sans copie propre au mode.

- **Avec effet de jeu :** `last_breath_recharge_s` et `last_breath_per_life` (voulu, V-15) ; `decor_tame.steam_clear_m` (R76).
- **Chargée mais sans effet :** `enemy_bar.sent_team_color`. La barre est toujours teintée ; la donnée vaut « vrai », donc rien ne change aujourd'hui.
- **Écrite en dur, même valeur :** `capped_feedback.every_ticks` (12).
- **Apparence du mini-boss (V-59) :** tout le bloc `miniboss_arrival` (`shaft_*`, `burst_every_s`, `rock_*`, `dust_count`, `emerge_mult`, `shake_emerge`, `sound_warn`, `sound_emerge`).
- **Apparence des malédictions :** les blocs `curse_fog.look` et `curse_heavy.look`. Pour la brume, nombre, durée et zone sont les mêmes ; hauteur, taille et opacité sont écrites en dur.
- **Apparence du Fanal :** dans `fanal_look`, `rift_pool_*`, `flame_shadows`, `plume_amount`, `pane_*`, `smoke_*`, `column_*`, une partie de `collapse_*`, `materials.*`.
- **Arène :** `floor.inlay_clear_half`, `sun_shadow.normal_bias`, `bias` et `blend_splits`, `islands.metal_*`, `decor_tame.alcove_back_color`, `neon_mult`, `neon_color`, `arch_fill.y_m` et `every`, `emblem.cloth_darken`, `pleat`, `sway`, une partie de `layout.materials`.
- **HUD :** `ref_height_px`, `arrow_alpha` (V-52), `markers.occlusion_mask`, `compact.max_bottom_px`.
- **Sans objet hors ligne :** `predicted_hit.*` (réseau) ; `pvp_items.json` (V-02).
- **Lues par aucun des deux jeux,** notées « prévues » dans Godot : `item_health_soft_cap_k`, `armor_nonphysical_ratio`, `ult_telegraph_min_s`, `rust_mark_duration_on_hero_s`.

Les clés d'apparence ne sont pas comptées comme écarts : seule une image dirait si le résultat s'éloigne.

## Non vérifié

- Tout le rendu : aucune image, aucun son écouté, aucune partie lancée dans le moteur.
- Détail visuel du Fanal (chute de la tour, fumée, colonne), scène du salon, colonne du mini-boss.
- Monstre poussé hors de l'arène : Godot le ramène après 2 s à plus de 4 m des murs ; en PvP, Unreal ne ramène que celui passé 8 m sous le sol. Non compté : aucune sortie par les murs démontrée.
- Garde et recul de Sévère et du Fantassin en duel, non relus ici (Brèche et Demain-9 l'ont été).
- Ultime rempli par un coup de héros : Godot compte après les boucliers, Unreal semble compter avant ; chaîne non remontée jusqu'au bout.
- Usure de la mort subite, renforts du boss commun et son de début de vague : non suivis jusqu'à l'affichage.
