# Comparaison E : vagues, événements, déroulé de partie

## Verdict
Fidèle : aucune règle de vague, d'événement ou de fin de partie n'est absente, et rien ne casse la partie.
4 écarts : 0 P0, 0 P1, 2 P2 (E86, V84), 2 P3 (E87, E88).
Tests lancés sans Unreal : `match` 35/35, `match_deroule` 10/10, `vagues_elites` 24/24, `fin_partie` 6/6. Aucun ne couvre E86 à E88.

Chemins : Godot sous `src/gameplay/` de `wt-gd` ; Unreal sous `unreal/BestSlayer/Source/BestSlayer/Private/` de `wt-ue`.

## Couverture

| Fichier Godot | Où en Unreal | État |
|---|---|---|
| waves/wave_manager.gd | Waves/ (déroulé), Match/BSMatchRun.cpp, BSMatchDirector.cpp | écarts E86, V84 ; reste fidèle |
| waves/wave_composer.gd, wave_schedule.gd, difficulty_rules.gd | Waves/ (composition, calendrier, règles, tables) | fidèle |
| waves/spawn_placer.gd | Waves/ (placement), BSWaveWorld.cpp | écart E87 (flaques), reste fidèle |
| waves/wave_gates.gd, rotating_gates.gd | Waves/ (portails) | fidèle |
| waves/boss_preload.gd | aucun équivalent trouvé dans Match/ et Bosses/ | non vérifié (technique, à-coup possible) |
| match/match_server.gd, match_math.gd | Match/BSMatchState.cpp, BSMatchRules.cpp, BSMatchRun.cpp, BSMatchDirector*.cpp | écart E87, reste fidèle |
| match/match_run_stats.gd | Match/BSMatchState.cpp, BSMatchRun.cpp | fidèle |
| match/revive_rules.gd | Match/BSMatchRules.cpp, BSMatchState.cpp | fidèle |
| match/revive_marker.gd | non comparé | non vérifié (visuel coop) |
| match/run_forge.gd | Hub/BSForgeSubsystem.cpp, BSForgeSession.cpp | accès, pause, suspension et reprise lus ; coûts et enchantements non vérifiés |
| match/practice_rules.gd | Tutorial/BSPractice*.cpp | non vérifié (hors partie) |
| match/team_signal_rules.gd | non comparé | non vérifié (réseau) |
| events/event_director.gd, event_rules.gd | Match/BSMatchEvents.cpp | écart E88, reste fidèle |
| events/rift_director.gd, rift_rules.gd | Match/BSMatchEvents.cpp, BSMatchRun.cpp | fidèle (carte de récompense : D-02) |
| events/event_poi.gd, breach_chest.gd | Match/BSMatchRun.cpp (portée 2,2 m et 1,1 m) | règles fidèles ; aspect non vérifié |
| mutators/mutator_set.gd, mutator_draw.gd | Progression/BSMutators.cpp | fidèle |
| core/rng.gd, game_rng.gd, seed_code.gd | Progression/BSGameRng.cpp, Match/BSMatchGameMode.cpp | fidèle (flux et dérivation identiques) |
| core/match_settings.gd | Match/BSMatchGameMode.cpp, UI/Menus/BSMenuTravel.cpp | fidèle |
| core/launch_model.gd, meta_model.gd, profile_service.gd | non comparés | non vérifié |
| ui/hud.gd (fin, rejouer), hud_extra.gd (annonces) | Match/BSMatchDirector.cpp, UI/Menus/BSMenuSubsystem.cpp | parcours fidèle |

Points demandés, sans écart : budget et composition, rythme, pauses, tirage des boss et jumeaux, rage, plafond de durée, série, tentatives, retour du héros, victoire, défaite, abandon, suspendre et reprendre, rejouer, remise à zéro, difficulté, mutateurs, nombre de joueurs.

- **Héros à terre pendant les cartes** : Unreal n'appelle jamais `SetOfferOpen` (`BSMatchRun.h:167`), mais en solo les cartes mettent tout le jeu en pause (`UI/BSCombatHud.cpp:109`). Le délai de retour est donc bien gelé.
- **Objets Unique à l'étal** : Godot les filtre, Unreal non ; aucun objet des données n'a cette rareté, donc aucun effet.
- **Ennemi tombé hors de l'arène ou Pétard qui explose seul** : ni butin ni élimination comptée, des deux côtés.
- **Joueur inactif** : aucune règle propre trouvée côté Godot en solo ; l'attente à plusieurs relève du réseau.

## Écarts

- [P2][certain] **E86 — XP du deuxième boss de mi-parcours non doublée** — le boss de 20:00 donne 40 XP au lieu de 80 ; avec Double Boss, chaque jumeau perd aussi sa part. Le héros arrive au boss final avec un peu moins de niveaux. Godot : `waves/wave_manager.gd:1719-1721` (rang), `:1814` et `:2027` (`xp_scale`), `bosses/boss_base.gd:85` (`xp × xp_scale`). Unreal : `Match/BSMatchDirector.cpp:1592` et `:1163`, XP du JSON sans facteur ; `FBSMatchBossOrder` ne porte pas le rang. Correction attendue : porter le rang du boss dans l'ordre et multiplier l'XP aux deux endroits. Critère de réussite : un test obtient 40 XP au premier boss, 80 au second, et 80 pour chacun des jumeaux à 20:00.

- [P2][certain] **V84 — La marque d'arrivée ne dit plus quel ennemi vient** — toutes les marques sont acier froid (violettes pour une vague de Faille). Le joueur ne repère plus d'avance un tireur, un Pétard ou un soigneur. Godot : `waves/wave_manager.gd:1256-1264` (tireur vert, Pétard et Fissureur orange, soigneur nacre, autres rouge). Unreal : `Match/BSMatchDirector.cpp` vers 958 ne transmet que Faille et élite ; `Match/BSMatchMarker.cpp:115`, `:479`. Le commentaire `BSMatchMarker.cpp:270` montre un choix voulu, mais aucun numéro dans `DECISIONS.md`. Correction attendue : transmettre la famille de l'ennemi et reprendre les quatre teintes, ou inscrire le choix dans `DECISIONS.md`. Critère de réussite : dans une vague mixte, tireur, Pétard et soigneur se distinguent à leur marque avant d'apparaître.

- [P3][certain] **E87 — Retour possible dans l'acide de Mère-Crachat** — après une mort, le héros peut revenir sur une flaque ; ses 2 s d'invulnérabilité limitent les dégâts. Les renforts peuvent aussi y apparaître. Godot : les flaques sont dans le groupe `hazard` (`bosses/mere_crachat.gd:254`, `enemies/hazard.gd:46`), écarté par le choix du point sûr (`match/match_server.gd`, `safe_point`, vers 761). Unreal : `Waves/BSWaveWorld.cpp:219-234` ne recense que `ABSEliteZone` ; les flaques sont dans `Bosses/BSCrapaud.cpp:368` (`GetPuddles`). Correction attendue : ajouter les centres de `GetPuddles()` à `CollectHazards`. Critère de réussite : avec une flaque sur le meilleur point de retour, le héros revient ailleurs, à 4 m au moins si un tel point existe.

- [P3][certain] **E88 — Marchand : or perdu sur un objet déjà au maximum** — si une carte prise après le tirage de l'étal porte l'objet à son maximum, l'achat prend l'or, marque « vendu », annonce l'objet et ne donne rien. Cas rare. Godot : `events/event_director.gd`, `request_buy` appelle toujours `add_item`, et `player/hero_items.gd:29` ajoute sans plafond. Unreal : `Match/BSMatchEvents.cpp:727-732` ignore le résultat ; `Progression/BSRunProgression.cpp:334-339` refuse ; `Match/BSMatchDirector.cpp`, `GiveItem`, ne renvoie rien. Correction attendue : donner l'objet comme Godot, ou refuser avant de payer. Critère de réussite : un test place un objet au maximum entre tirage et achat ; soit l'objet est ajouté, soit l'or reste intact avec un refus lisible.

## Clés JSON lues par Godot et absentes d'Unreal

| Fichier | Clés | Effet |
|---|---|---|
| arena_waves.json | `rift.reward_label` | texte remplacé par « Faille refermée » et les gains ; aucun effet de règle |
| arena_waves.json | `rift.look.*`, `gates.look.*`, `gate_portals.*` | aspect seulement |
| arena_waves.json | `solo_respawns` | valeur par défaut, remplacée par `difficulties.*.respawns` |
| arena_waves.json | `coop_hero_spawn_*`, `player_outline`, `clock_waves` | coop ou Débordement, hors périmètre |
| events.json | `announce_delay` | Godot attend 1,2 s avant le bandeau d'événement ou de Faille ; Unreal met les grands bandeaux en file, l'un après l'autre |
| mutators.json | `curse_*` | Débordement |
| arena_maps.json | `ui_line`, `reflection_probe.*`, `gate_portals.*`, `proto_portails` | aspect |
| arena_maps.json | `respawn_probe` | Unreal écarte toujours les points pris dans le décor ; sans danger |

## Non vérifié
- Rien n'a été joué ni compilé dans Unreal : lecture du code et tests sans moteur seulement.
- Coûts, voies et enchantements de la forge ; contenu détaillé de l'écran de fin ; aspect des repères d'événement et de réanimation.
- Profil, sauvegarde disque et progression permanente (`BSRunSave.cpp`, `BSProfileStore.cpp`, `BSMetaModel.cpp`).
- Préchargement du boss : aucun équivalent trouvé dans `Match/` et `Bosses/`, recherche limitée à ces dossiers.
