# Comparaison A — Fantassin, combat, caméra et commandes

**Verdict.** Règles du Fantassin fidèles : aucun enchaînement, tampon, dash, recharge, dégât ou remise à zéro faux trouvé, sauf le renvoi d'orbes (C51) et l'onde de plongée à travers les murs (C52). Les autres écarts sont surtout dans les retours au joueur et le confort.
Dix écarts : **0 P0, 1 P1, 5 P2, 4 P3** (neuf `certain`, un `probable`).
Tests lancés : `combat` 45/45 verts ; aucun ne couvre les écarts ci-dessous. Rien n'a été vu en jeu.

## Écarts

Chemins Godot sous `src/`, Unreal sous `unreal/BestSlayer/Source/BestSlayer/Private/`.

- [P1][certain] **U78 — Le mode daltonien ne change rien dans l'arène** — le joueur choisit protanopie, deutéranopie ou tritanopie : seuls le HUD et la zone du tutoriel changent. Les annonces des ennemis, les zones des boss et les flaques gardent leurs couleurs d'origine, là où l'option sert le plus.
  Godot : `core/danger_palette.gd` (`adapt`), appelé par `vfx/telegraph_decal.gd:325`, `vfx/aaa/fx_ground_zone.gd:155`, `gameplay/enemies/hazard.gd:115`, `gameplay/enemies/enemy_base.gd:560`, `gameplay/bosses/boss_base.gd:113`.
  Unreal : `Vfx/BSVfxWorld.cpp:205` appelle `Config.Load(Src, LoadErrors)` sans palette ni mode, alors que `Vfx/BSVfxConfig.cpp:41-48, 117, 188` sait les recevoir ; couleurs brutes dans `Enemies/BSEnemyBase.cpp:70-73, 93`, `Bosses/BSBossBase.cpp:70, 87`, `Presentation/BSDangerZoneDecals.cpp:98`. Seuls lecteurs du réglage : `Match/BSMatchHud.cpp:250`, `Net/BSNetGuestHud.cpp:283`, `UI/BSCombatHudWidget.cpp:160`, `Tutorial/BSTrainingStage.cpp:127`.
  Correction attendue : passer la palette et le mode à `FBSVfxConfig::Load`, adapter `TelegraphColor` et `Zone.Color` à l'affichage, et relire au changement d'option.
  Critère de réussite : en deutéranopie, l'annonce d'un Faucheur passe de `#E0331F` à `#FFC20A` et celle du Tireur de `#6CFF4F` à `#3E7CFF`, en pleine partie, sans relancer. (L'orbe en vol n'est pas adaptée dans Godot non plus.)

- [P2][certain] **V81 — Fantassin : les dégâts de ses objets n'ont pas de chiffre** — éclair en chaîne, épines, éclats, onde de finisher : l'ennemi perd de la vie sans chiffre. Les trois autres héros l'ont.
  Godot : `core/feedback_service.gd:112-121`, un chiffre pour tout coup de son héros, objets compris.
  Unreal : l'objet annonce son coup par `OnItemHit` (`Items/BSHeroItemsComponent.cpp:758-766`), relayé par `Match/BSMatchHeroRig.cpp:565-576`. `Presentation/BSCombatFx.cpp:172` n'écoute que `Combat->OnHitLanded` ; `Match/BSMatchFx.cpp:108-111` s'arrête si le héros est le Fantassin.
  Correction attendue : pour le Fantassin, afficher aussi le chiffre des coups marqués `bItem`, sans doubler les siens.
  Critère de réussite : avec le Gant de Surcharge, chaque cible de la chaîne montre un chiffre ; un coup d'épée n'en montre toujours qu'un.

- [P2][certain] **C50 — Manette : la vibration ne suit pas la force du coup** (même cause que C50) — dans Godot, chaque secousse du héros local fait vibrer la manette de la même force.
  - percée et Estoc sans critique : 0,25 au lieu de 0,55, donc moteur lourd muet ;
  - plongée : aucune vibration sans cible au lieu de 0,60, 0,25 par cible sinon ;
  - lame lancée : 0,25 par touche au lieu de 0,15 ; lames de l'ultime : 0,25 au lieu de 0,05 ;
  - éclat d'Emprise : pas de vibration propre au lieu de 0,30 ;
  - coup reçu en plein combo sans être interrompu : 0,70 au lieu de 0,35 ;
  - explosion de Pétard, frappe du Tank, choc contre un mur : la caméra tremble, la manette non.
  Godot : `gameplay/player/hero_camera.gd:434-448`, `hero_rush.gd:242`, `hero_plunge.gd:144`, `boomerang.gd:271`, `hero_emprise.gd:113`, `hero_hurt.gd:349` ; `core/feedback_service.gd:622`.
  Unreal : `Match/BSMatchHeroRig.cpp:491-494, 561, 678`. Les bonnes forces existent (`Combat/BSHeroCombat.cpp:633-690`, `Combat/BSFantassinKit.cpp:574, 671`) mais ne vont qu'à la caméra (`Combat/BSHeroCombatComponent.cpp:739-745, 833-837`) ; `Presentation/BSBossStage.cpp:788-808` ne transmet rien à la manette.
  Correction attendue : vibrer selon la secousse réellement demandée, une fois par événement, à la place de `RumbleHit` et du `hurt` fixe.
  Critère de réussite : une percée active le moteur lourd ; une plongée dans le vide vibre ; un coup encaissé en combo vibre deux fois moins.

- [P2][certain] **C51 — Percée, Estoc, plongée et Lame montante renvoient les orbes** — dans Godot, seuls les coups d'épée du combo et la lame lancée renvoient. Ici, une percée à travers une orbe la renvoie, et une plongée renvoie toutes celles de son cercle : le Fantassin est plus fort face aux Tireurs.
  Godot : ces coups ne cherchent que `LAYER_ENEMY` (`gameplay/player/hero_rush.gd:213`, `hero_plunge.gd:64, 77`, `hero_moves.gd:434`) ; renvoi en `hero_attack.gd:366-369` et `boomerang.gd:244-250`.
  Unreal : `Combat/BSHeroCombatComponent.cpp:436-468` ramasse aussi les orbes ; elles sont écartées pour le combo seulement (`:565-568`), puis renvoyées par `TryHit` dans `LungeSweep` (`:581-594`), `PlungeLand` (`:595-622`) et `RisingSlash`. Aucune décision ne le prévoit ; C08 ne parle que de l'épée.
  Correction attendue : écarter les orbes de ces trois cas comme pour `SwingActive`, ou inscrire l'écart comme décision.
  Critère de réussite : une percée puis une plongée sur une orbe la laissent continuer ; un coup d'épée la renvoie toujours.

- [P2][certain] **V82 — Chiffres de dégâts sans couleur de type ni gris « réduit »** — tout est blanc ou or. Le joueur ne voit plus que le bouclier du Tank absorbe son coup (gris sous la moitié des dégâts bruts), ni qu'un dégât est de feu, de foudre ou de Faille.
  Godot : `core/feedback_service.gd:116-121, 736-737`, `core/feedback/damage_number_model.gd` (`is_reduced`, `color_for`), `feedback.json > numbers.colors` et `reduced_ratio`.
  Unreal : `Presentation/BSCombatFxConfig.cpp:148-149` ne lit que `physique` et `crit` ; `Presentation/BSCombatFx.cpp:76, 320` et `Match/BSMatchFx.cpp:167` ne reçoivent ni type ni dégâts bruts.
  Correction attendue : transmettre type et dégâts bruts ; priorité critique, puis réduit, puis type.
  Critère de réussite : coup de face sur un Tank au bouclier levé = chiffre `#9AA0A6` ; chaîne de foudre = `#3FA8FF`.

- [P2][certain] **C52 — L'onde de l'Estoc plongeant traverse les murs** — un ennemi derrière une colonne ou un fût prend l'onde (20 dégâts, 2,6 m) ; dans Godot, le décor l'arrête. La pointe, coup direct, n'est pas concernée.
  Godot : `gameplay/player/hero_plunge.gd:77-81` (`area`), puis `gameplay/combat/combat.gd` (`AreaCover.blocks`) ; l'étiquette `plunge` n'est pas exemptée.
  Unreal : `Combat/BSHeroCombatComponent.cpp:615-621` passe par `TryHit` et `ApplyMelee` (`:651-685`), sans contrôle ; `HasClearShot` n'est appelé que par `ApplyHit` (`Combat/BSHeroCombatWorld.cpp:235`). Même famille que E75.
  Correction attendue : tester `HasClearShot` pour les coups `bArea` de `ApplyMelee`. Critère de réussite : plongée contre un fût, ennemi juste derrière : aucun dégât ; sans fût, 20.

- [P3][certain] **V83 — Le corps du héros ne s'éclaire plus quand il est touché** — pas d'éclair rouge sur le coup, ni orange sur une brûlure. Restent les étincelles, le clignotement, le son et le HUD.
  Godot : `gameplay/player/hero_hurt.gd:339, 347, 386`, `player.gd:1357`. Unreal : `Presentation/BSCombatFx.cpp:342-352` et `Presentation/BSModelPresenter.cpp:1002-1022` ; `Vfx/BSAaaWorldHits.cpp:227` n'éclaire que les cibles.
  Correction attendue : éclair bref du corps, par la limite de flashs photosensible. Critère de réussite : un coup donne un éclair rouge, une brûlure un éclair orange.

- [P3][probable] **C53 — La caméra de combat de boss recule dès l'entrée du boss** — le recul et l'élargissement commencent pendant l'apparition, au lieu d'après. L'effet peut être caché par le plan d'entrée.
  Godot : `gameplay/camera/boss_focus.gd:146-149` exclut un boss qui entre. Unreal : `Presentation/BSBossCamera.cpp:23-31` n'écarte que les morts.
  Correction attendue : ignorer l'état `Intro`. Critère de réussite : part de recul nulle jusqu'à la fin de l'entrée.

- [P3][certain] **C54 — Sortie de percée qui dépend des bonus de vitesse** — avec un bonus de vitesse, le héros glisse un peu plus loin après la percée ; Godot utilise la vitesse de base.
  Godot : `gameplay/player/hero_rush.gd:249-250`. Unreal : `Combat/BSHeroCombat.cpp:820-821` avec `MoveSpeed` déjà multiplié (`Match/BSMatchPlay.cpp:155`).
  Correction attendue : garder la vitesse de base pour cette sortie. Critère de réussite : même vitesse de sortie avec et sans bonus.

- [P3][certain] **C55 — Dash sans direction pendant un demi-tour** — Unreal part vers l'orientation visée, Godot vers celle du corps affiché, qui tourne encore. Différence seulement pendant la rotation.
  Godot : `gameplay/player/hero_rush.gd:40`. Unreal : `Combat/BSHeroCombat.cpp:714`.
  Correction attendue : aucune urgente ; aligner ou décider. Critère de réussite : choix inscrit.

## Couverture

« Golden » : formules déjà comparées par la branche voisine, non refaites.

| Fichier Godot | Où en Unreal | État |
|---|---|---|
| `combat/combat.gd`, `combat_math.gd`, `damage_packet.gd` | `Combat/BSHeroCombatComponent.cpp`, `BSCombatMath` | fidèle ; formules : golden (`combat_math.gd` non relu) |
| `combat/attack_runner.gd`, `hit_registry.gd`, `hit_query.gd` | `Combat/BSAttackRunner.cpp`, `BSHitGeometry.cpp` | fidèle |
| `combat/area_cover.gd` | `Combat/BSHeroCombatWorld.cpp:218-235` | coups de zone du kit fidèles ; C52 |
| `combat/combat_events.gd` | délégués du composant et du rig | V81 |
| `camera/boss_focus.gd` | `Presentation/BSBossStage.cpp`, `BSBossCamera.cpp` | C53, reste fidèle |
| `camera/shot_rules.gd` | `Hero/Control/BSHeroShot.cpp` | fidèle sur la partie lue (choix du plan, échantillon, mode réduit) |
| `camera/sequence_camera.gd`, `victory_stage.gd` | `BSHeroShot.cpp`, `Presentation/BSEndStage.cpp` | non vérifié |
| `stats/stat_catalog.gd` | `Match/BSMatchPlay.cpp` (`TuneFantassin`) | fidèle |
| `stats/stat_block.gd`, `stat_formulas.gd` | `FBSStatValue` | non vérifié |
| `player.gd`, `hero_tick`, `hero_movement`, `hero_dash` | `Combat/BSHeroCombat.cpp`, `BSDashModel.cpp` | fidèle ; C55 |
| `hero_attack.gd` | `Combat/BSHeroCombat.cpp`, `BSHeroCombatComponent.cpp` | fidèle |
| `hero_rush.gd`, `hero_plunge.gd`, `hero_moves.gd` (Fantassin) | mêmes fichiers | C50, C51, C54, C52 |
| `hero_skill`, `boomerang`, `hero_emprise`, `hero_ultimate` | `Combat/BSFantassinKit.cpp` | règles fidèles ; C50 |
| `ultimate_gauge.gd` | `Hero/Common/BSUltimateGauge.cpp` | fidèle |
| `hero_hurt.gd`, `hero_life.gd` | `BSHeroCombatComponent.cpp`, `Match/BSMatchHeroes.cpp` | fidèle ; C50, V83 |
| `hero_camera.gd`, `cast_camera.gd` | `Game/BSPlayableHero.cpp`, `Hero/Control/BSHeroViewComponent.cpp`, `BSHeroLensGuard.cpp` | fidèle ; C50 |
| `aim_rules.gd`, `aim_assist_rules.gd` | `Hero/Control/BSHeroAimRules.cpp`, `BSHitGeometry.cpp` | fidèle |
| `input_frame.gd`, `local_input.gd` | `Match/BSMatchPlayerController.cpp`, `Hero/Control/BSHeroInput*.cpp`, `BSHeroKeyGate.cpp` | fidèle |
| `hero_setup.gd`, `hero_sheet.gd` | `Combat/BSCombatDataLoader.cpp` | fidèle |
| `hero_flinch.gd`, `hero_lean.gd` | `Presentation/BSModelPresenter.cpp`, `Hero/Control/BSHeroLean.cpp` | fidèle |
| `core/feedback_service.gd` et ses modèles | `Combat/BSFeedbackModels.cpp`, `Presentation/BSCombatFx.cpp`, `Vfx/` | V81, C50, V82 ; gel, budget, secousse et kick fidèles |
| `core/settings_model.gd`, `settings_service.gd` | `Core/BSSettingsModel.cpp`, `BSInputBinder.cpp` | lu en partie, sans écart |
| `core/danger_palette.gd` | `UI/BSHudModels.cpp` | U78 |
| `vfx/hero_readability.gd` | `BSHeroCameraRules.cpp`, `Vfx/BSAaaHero*.cpp` | recul de foule fidèle ; reste non vérifié |
| `hero_kit`, `hero_items`, `hero_entrance`, `entrance_rules`, `hero_sequence`, `hero_animator`, `hero_hit_present`, `rust_marks`, `rust_mark_state`, `bras_sous_cape`, `cape_vivante`, `pose_builder`, `hero_roster`, `hero_progress`, `hero_power`, `rig_retarget`, `tripo_swap`, `bot_driver`, `scripted_input` | — | non vérifié |

Doutes levés, sans écart : aimant de mêlée, tirage du critique par cible, champ de vision du dash, réaction « lourde » de l'animation des ennemis, clignotement suspendu pendant l'arrivée, particules arrêtées pendant le gel, résistances de type du héros (aucune donnée n'en donne).

## Clés JSON lues par Godot et ignorées par Unreal

Recherche par script sur les noms de clé : un nom courant présent ailleurs peut masquer un oubli.
- **`hero_controller.json`** : `dash.fov_kick_deg` ; Unreal lit `feedback.json > dash_fov_kick`, même valeur (12), donc sans effet aujourd'hui. `read_dodge.flash_strength` et `read_dodge.hit_sparks` : éclat et étincelles de l'esquive lue non réglables par ces clés. `damage_cap.*` : voulu (S-27).
- **`feedback.json`, avec effet** : `numbers.reduced_ratio` et les couleurs réduites et élémentaires (V82) ; `numbers.merge_window_overload_s` (regroupement non élargi quand l'écran est chargé) ; `numbers.evict_fade_s`, `numbers.crit_outline_px` ; `hero_readability.numbers.*` (les chiffres n'évitent plus la silhouette du héros par ces réglages).
- **`feedback.json`, effet à voir en jeu** : `hit_react` et `hit_common.recoil` (bascule et recul visuel de l'ennemi touché), `impact.heavy_tags`.
- **`feedback.json`, sans effet constaté** : `screen.*` (non lu par Godot non plus) ; `hitstop_freeze.particle_speed` (0, et Unreal arrête ses particules) ; `flash.catch` (éclat coupé dans les données).
- **`heroes/fantassin.json`** : `weapon.extension_*`, `poses.plunge.*`, une partie de `vfx.*` et de `look.*` : rendu refait côté Unreal, non comparé clé par clé. `role_id` et `balance.*` ne sont pas des règles.
- **`stats.json`** : aucune.

## Ce qui n'a pas pu être vérifié

- Rien ne compile ni ne se lance dans Unreal ici : ressenti, vibration réelle, rendu et collisions restent à voir en jeu.
- Fichiers marqués « non vérifié » ci-dessus, dont les arrivées, relèves et poses.
- Allonge visuelle de la lame quand la portée augmente ; bascule et recul visuel du corps des ennemis.
