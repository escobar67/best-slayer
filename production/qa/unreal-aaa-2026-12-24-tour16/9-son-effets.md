# Bloc J — Son, musique et présence des effets visuels

Commit Unreal lu : 6183ff773. Lecture du code et des données seulement : rien n'a été joué ni écouté.

## Verdict

1. **Son et musique fidèles**, à deux détails près : la relève d'un allié est muette et les impacts sont plafonnés en foule.
2. **Effets visuels presque tous présents et déclenchés**. Il manque surtout les façons de mourir et les variantes d'aspect des ennemis, et leur bascule quand on les touche.
3. **10 écarts : 0 P0, 0 P1, 4 P2 (S43 à R71), 6 P3 (S44 à V88).** Écarts déjà signalés non recomptés : U78, V81 à V84, B30, B33, B35, C50, S08, onde de montée de niveau.

## Tests lancés

`audio` 21/21, `vfx` 31/31, `match_effets` 5/5, `aaa` 14/14 : tous verts. Aucun ne couvre les écarts ci-dessous.

## Écarts

Chemins Godot depuis `wt-gd/`, chemins Unreal depuis `wt-ue/unreal/BestSlayer/Source/BestSlayer/`.

- [P2][certain] **S43 — Relève d'un allié muette** — le héros relevé en coop revient sans le son de relève. Godot : `src/gameplay/match/match_server.gd:667` (`coop_revive`, à la place du héros), et `src/gameplay/player/hero_life.gd:114`. Unreal : `Private/Match/BSMatchDirector.cpp:856-863` change la pose et replace le héros, sans son ; l'événement n'est cité que dans `Data/vfx.json:92,97`. Correction attendue : jouer `coop_revive` à la position du héros sur `HeroRevived`. Critère de réussite : une relève par un allié s'entend, une réapparition normale garde son propre son.
- [P2][certain] **R69 — Les ennemis meurent tous de la même façon** — en Godot, le corps se tourne vers le coup, glisse (0,3 m, ou 0,8 m sur un coup lourd) et suit l'une de quatre morts : chute en arrière, chute en avant, projeté, agonie. En Unreal, seul le clip `death` joue. Godot : `src/gameplay/enemies/enemy_animator.gd:334-393`, `src/vfx/crowd_variety.gd:71`, `src/vfx/enemy_variety.gd:134`, `feedback.json > crowd_variety > death, death_styles`. Unreal : `Private/Animation/BSEnemyAnimator.cpp:157-172` ; `Private/Animation/BSAnimationData.cpp:87-112` ne lit pas ces clés. Correction attendue : porter le plan de mort et les quatre styles, sur la dépouille seulement. Critère de réussite : même identifiant et même coup, même style et même glissade qu'en Godot ; un coup lourd projette dans 70 % des cas.
- [P2][certain] **R70 — Ennemis touchés sans bascule ni recul** — en Godot, le corps frappé penche dans le sens du coup (0,2 rad ; 0,42 si lourd) et recule un instant (0,08 à 0,15 m, moitié moins pour une Élite). En Unreal, il reste l'écrasement, l'éclat et le sursaut du squelette. Godot : `src/core/feedback_service.gd:190-215`, `src/core/feedback/hit_recoil_model.gd`, `feedback.json > hit_react, hit_common.recoil`. Unreal : `Private/Vfx/BSAaaWorldHits.cpp:227-251` (éclat et écrasement seulement), `Private/Vfx/BSAaaHit.cpp:39-43` (ne lit que `hit_common.squash`). Correction attendue : appliquer les deux mouvements au modèle seul, pas aux boss ni aux dégâts continus. Critère de réussite : amplitudes et durées de `feedback.json`, capsule immobile.
- [P2][certain] **R71 — Foule de clones** — chaque type a en Godot trois variantes (teinte, rugosité, carrure) et ±5 % de taille par individu ; en Unreal, tous ceux d'un type sont identiques. Godot : `src/gameplay/enemies/enemy_shapes.gd:171-187`, `src/vfx/enemy_variety.gd:33`, `feedback.json > crowd_variety > looks`. Unreal : `Private/Animation/BSAnimationData.cpp:87-112` ne lit que `loops`, `flinch` et `strike`. Correction attendue : porter `looks` sur le modèle seul, sauf Élites. Critère de réussite : les trois variantes d'un Faucheur se voient dans une vague, collisions inchangées.
- [P3][certain] **S44 — Impacts plafonnés à trois par image** — pour Sévère, Demain et Brèche, et pour les objets de tous, un coup qui touche plus de trois cibles perd le son de critique, d'élément et de matière des suivantes, même s'il s'agit du boss. Godot : `src/core/audio_service.gd:178-185`, seulement limité à 4 voix par son et au dédoublonnage. Unreal : `Private/Match/BSMatchHeroRig.cpp:437-446` (`LoudPerFrame = 3`). Correction attendue : laisser la limite au modèle de voix, ou servir d'abord le boss et les critiques. Critère de réussite : un critique ou un boss touché en quatrième s'entend.
- [P3][certain] **E89 — Fin de vague par un allié ressentie comme la sienne** — en coop, Godot donne 40 % de la secousse et ne fige pas le héros local ; si le dernier coup est le sien, la caméra reçoit en plus un coup sec. Unreal donne toujours la secousse pleine (0,75) et l'arrêt sur image, jamais le coup de caméra. Godot : `src/core/feedback_service.gd:392-414`. Unreal : `Private/Match/BSMatchDirector.cpp:460-474` et `1211-1216` (`LastKillAt` sans auteur). Clés ignorées : `last_kill.ally_share`, `burst_mult`. Correction attendue : retenir le tueur. Critère de réussite : tueur allié, secousse 0,30 sans gel du héros local ; tueur local, coup de caméra `finisher`.
- [P3][certain] **V86 — Chiffres de dégâts posés sur le héros et entre eux** — Godot les écarte les uns des autres, les éloigne du héros et les rend presque transparents devant lui ; en surcharge, il les regroupe sur 0,5 s. Unreal alterne seulement gauche et droite. Godot : `src/core/feedback_service.gd:717-721, 824-869, 1024`, `src/core/feedback/number_layout.gd`. Unreal : `Private/Presentation/BSCombatFxSim.cpp:261-303`, `Private/Presentation/BSCombatFxConfig.cpp:132-150`. Correction attendue : porter le placement et `merge_window_overload_s`. Critère de réussite : aucun chiffre opaque sur le héros, pas de recouvrement entre cibles voisines.
- [P3][certain] **U97 — Barres de vie ennemies par-dessus le héros** — en Godot, une barre qui recouvre le héros tombe à 10 % d'opacité ; en Unreal, elle reste pleine. Godot : `src/vfx/hero_readability.gd:202-203`, `src/ui/health_bar_3d.gd:110-114`, `feedback.json > hero_readability.bars`. Unreal : `Private/UI/Hud/BSRunHudBoard.cpp:429-466`, `Private/UI/Hud/BSRunHudWidget.cpp:270-306` (aucun test avec le héros). Les tailles, elles, sont proches. Correction attendue : même effacement. Critère de réussite : une barre devant le héros descend à 0,1 puis revient.
- [P3][certain] **V87 — Effets secondaires réduits plus tôt** — les effets vitaux comptent en Unreal pour 2 dans la charge, alors que Godot les laisse hors budget. À charge égale, poussières et étincelles baissent donc avant. Godot : `src/core/feedback/readability_model.gd:63-71`. Unreal : `Private/Vfx/BSVfxFeedback.cpp:86-99`, avec `Priority = 1` par défaut dans `Public/Vfx/BSVfxWorld.h:65`. Un commentaire du code dit que c'est voulu, mais aucune ligne de DECISIONS ne le couvre. Correction attendue : sortir la priorité 1 du calcul, ou écrire la décision. Critère de réussite : cent effets vitaux ne réduisent rien.
- [P3][certain] **V88 — Mort d'Élite sans ampleur propre** — Godot grossit la gerbe, la planche et l'onde de 1,6 pour une Élite ; Unreal ne regarde que la taille du corps. Godot : `src/core/feedback_service.gd:367-385`, `feedback.json > death_burst.elite_mult`. Unreal : `Private/Vfx/BSAaaWorldHits.cpp:324-355`. Correction attendue : multiplier par `elite_mult`. Critère de réussite : à taille égale, la mort d'une Élite est 1,6 fois plus large.

## Couverture : son et musique

`audio.json` est identique dans les deux arbres (267 événements). Les 177 appels directs à `Audio.play` hors PvP et réseau ont été extraits par script ; `audio_cues.json` et les appels C++ ont servi de vis-à-vis.

| Fichier Godot | Unreal | État |
|---|---|---|
| `core/audio_service.gd`, `audio_voice_model.gd` | `Audio/BSAudioSubsystem`, `BSVoiceModel`, `BSAudioRules` | fidèle : 48 voix, 4 par son, priorité 1 jamais volée, dédoublonnage, hauteur, volume, distance, atténuation des autres sons |
| Bus, limiteur, réverbération, volumes | `Audio/`, réglages | fidèle |
| `core/music_service.gd`, `music_model.gd` | `Audio/BSMusicMixer`, `BSMusicModel` | fidèle : menus, carte, boss, victoire, défaite, pause étouffée ; couches = S08 ; pistes privées, voir plus bas |
| Ambiance par arène | `Audio/BSAudioSubsystem` | fidèle, fondu compris |
| Kits des quatre héros | `audio_cues.json`, `BSMatchHeroRig`, kits | fidèle ; S44 |
| Ennemis : préparations, voix, tirs, morts | règles `@telegraph`, `@death`… | fidèle |
| Boss : arrivées, présence, attaques, chute | `BSMatchDirector`, `BSBossStage` | fidèle (S11, S14, S16 déjà ouverts) |
| Vagues, portes, Faille | `BSMatchDirector` | fidèle ; sons ajoutés à la Faille et à la fin de vague |
| Coop : relève | `BSMatchDirector` | **S43** |
| Butin, gemmes, objets, transformations, cartes | `BSProgressionSubsystem`, `BSItemEffects`, `BSOfferScreenWidget` | fidèle ; `ui_refuse` et jauge d'ultime pleine sont des ajouts |
| Menus, tutoriel, victoire | `BSMenuSubsystem`, `BSTutorialStage` | fidèle |

## Couverture : effets visuels

| Fichier Godot | Unreal | État |
|---|---|---|
| `fantassin_fx`, `severe_fx`, `demain_fx`, `breche_fx`, `sword_arc`, `dash_trail`, `seal_light` | `BSVfxWorld`, `BSVfxRecipes`, `BSAaaWorld` | tous déclenchés |
| `hit_impact`, `impact_sparks`, `rim_flash`, `hit_flash_curve`, `hit_squash` | `BSAaaWorldHits`, `BSCombatFx`, `BSMatchFx` | déclenchés |
| `hit_recoil_model`, bascule | — | **R70** |
| `enemy_dissolve` | `BSDissolveSkin` | déclenché |
| `crowd_variety`, `enemy_variety` | `BSCrowdVariety` | boucles, sursaut et frappe portés ; **R69**, **R71** |
| `boss_*_arrival`, `boss_shatter`, `boss_impact_fx` | `BSBossStage`, `BSVfxWorld` | déclenchés ; B33 déjà ouvert |
| `telegraph_decal`, `shockwave_fx`, `fissure_fx`, `coulee_fx`, `chaine_au_sol`, `laser_beam_fx`, `wall_slam_fx`, `obsidian_shard`, `rock_mesh` | `BSVfxWorld`, `BSEnemyFx` | déclenchés, refaits par décisions FX |
| `fog_curse_fx`, `heavy_curse_fx`, `item_pickup_fx`, `transformation_aura`, `weapon_aura` | `BSItemEffects`, `BSMatchFx`, `BSVfxWorld` | déclenchés |
| `hero_key_light`, `hero_accent`, `hero_glow_light`, `hero_light`, `hero_occlusion` | — | choix FX-01, FX-02, FX-04 |
| `hero_readability` | `BSRunHudBoard`, `BSCombatFxSim` | **V86**, **U97** |
| `wave_gate_marker`, `screen_punch` | `BSMatchDirector`, `BSBossStage` | déclenchés |
| `flash_gate`, `haptics_model`, `shake_model`, `hitstop_model`, `camera_kick_model` | `BSVfxFeedback`, `BSFeedbackModels` | fidèle, un seul compteur d'éclats ; E89 |
| `readability_model` | `BSVfxFeedback` | seuils fidèles ; **V87** |
| `pvp_miniboss_arrival` | — | hors périmètre (Débordement) |

Nettoyage entre parties : les états d'effets et de lisibilité sont remis à zéro à la fin du monde (`EndPlay`, `Reset`).

## Clés JSON lues par Godot et ignorées par Unreal

| Clé | Effet |
|---|---|
| `feedback > crowd_variety > death, death_styles, looks` | R69, R71 |
| `feedback > hit_react`, `hit_common.recoil` | R70 |
| `feedback > last_kill.ally_share, burst_mult` | E89 |
| `feedback > hero_readability.numbers`, `numbers.merge_window_overload_s` | V86 |
| `feedback > hero_readability.bars` | U97 |
| `feedback > hero_readability.bar_size` | tailles écrites en dur, proches |
| `feedback > death_burst.elite_mult` | V88 |
| `feedback > boss_death.dust_wave, reward_color` | B33 |
| `feedback > readability.fx_max_alive, projectile_lights_max` | plafonds remplacés par ceux du simulateur Unreal |
| `feedback > screen.hurt_vignette_*` | voile de blessure refait dans le HUD |
| `feedback > telegraph.decal.*`, `zones.*`, `ground_hit.*`, `impact.*` | effets refaits, décisions FX |
| `audio > portal_hum_db` | S11 |
| `audio > music.match_theme, boss_local_fallback` et dossier `audio-prive` | pistes privées non chargées ; sans effet dans une version publique, à trancher pour une version entre amis |
| Nombre maximal d'ennemis dans l'intensité musicale | fixé à 30 (`BSAudioSubsystem.cpp:40`) ; inaudible tant que S08 reste ouvert |

## Non vérifié

- Rendu réel : aucun son écouté, aucun effet regardé en jeu.
- Réglages des sons une fois importés dans l'éditeur Unreal (boucles, compression).
- Son d'élément sur des dégâts qui ne viennent pas d'un héros : Godot le joue, Unreal ne le joue que par le héros ; aucun cas concret courant trouvé, non compté.
- `BSVfxRecipes::BodyTrail` n'a aucun appelant dans le code Unreal. C'est peut-être un reste ; aucun effet Godot manquant ne lui a été rattaché.
