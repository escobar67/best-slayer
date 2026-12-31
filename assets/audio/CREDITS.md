# Crédits audio

| Fichiers | Source | Licence |
|---|---|---|
| `sfx/*_N.wav` (50 variantes, 27 événements) | Montés le 2026-11-11 par `tools/audio/build_sfx.py` à partir du **Sonniss #GameAudioGDC Bundle 2026** (344 Audio, David Dumais Audio, Epic Stock Media, Cinematic Sound Design, Alexander Kopeikin, InMotionAudio, Ivo Vicic, Jake Fielding, Federico Soler, The Noisery, SoundBits…) et de **Flame Sound — Free Cinematic SFX** (Firestarter, Inferno) | Sonniss : libre de droits, usage commercial, sans attribution ; interdit de revendre les sons seuls et de s'en servir pour entraîner une IA. Flame Sound : libre de droits intégré à une production ; interdit de redistribuer les fichiers seuls ou de les rendre publics hors du jeu |
| `sfx/fantassin_swing_N.wav`, `fantassin_impact_N.wav`, `fantassin_spin_N.wav`, `fantassin_blade_throw_N.wav`, `fantassin_blade_catch_N.wav`, `fantassin_dash_N.wav`, `fantassin_finisher_N.wav`, `fantassin_thrust_N.wav`, `fantassin_plunge_N.wav`, `fantassin_ult_windup_1.wav`, `fantassin_ult_release_N.wav`, `fantassin_emprise_rip_N.wav`, `fantassin_emprise_burst_N.wav`, `crit_N.wav` (28 fichiers) | Montés le 2026-11-23 (couche « Emprise » ajoutée le 2026-11-25 : respirations, murmures et drone de la même banque) par `tools/audio/build_attack_sfx.py` à partir de **« Oculus Audio Pack 01 » d'Oculus VR, LLC** (https://developers.meta.com/vr/downloads/package/oculus-audio-pack-1/), récupéré via github.com/facebookincubator/meta-open-sound (release `oculus-audio-pack-v1.0.0`), et de synthèse maison (graves, crépitement d'énergie, tintement, pierre fendue). Extraits découpés, transposés, filtrés et superposés. | **CC BY 4.0** — crédit obligatoire : « "Oculus Audio Pack 01" by Oculus VR, LLC, licensed under CC BY 4.0 », à faire figurer dans les crédits du jeu. Usage commercial permis. |
| `sfx/severe_*.wav` — tous les sons de Sévère : `severe_swing_N`, `severe_impact_N`, `severe_coup_N`, `severe_finisher_N`, `severe_thrust_N`, `severe_plunge_N`, `severe_onde_1`, `severe_ult_windup_1`, `severe_ult_release_N`, `severe_braise_1`, `severe_couronne_1`, `severe_envol_1`, `severe_pose_1`, `severe_glisse_1`, `severe_outils_1`, `severe_charge_1` (29 fichiers) | Remontés le 2026-11-25 (4e version, **le feu d'abord**, prises de son réelles uniquement) par `tools/audio/build_severe_sfx.py`. Sources listées une à une dans `tools/audio/severe_sources.json` (téléchargées par `tools/audio/fetch_severe_sources.py`) : enregistrements Freesound de DanielVega, Electroviolence, EpicSoundEffects, GrimGrum, julianmateo_, Julien Matthey, kingsrow, Kreastricon62, LilMati, LookIMadeAThing, magnuswaker, NearTheAtmoshphere, qubodup, ReadeOnly, Sauron974, sergeeo, Za-Games ; « Fireball » de **qubodup** (Freesound 442827) ; BigSoundBank de Joseph Sardin (embrasement, grand feu, coup sourd) ; velours et drapeau de l'**Oculus Audio Pack 01** (Oculus VR, LLC). | CC0 pour toutes les prises Freesound et BigSoundBank sauf « Fireball » de qubodup : **CC BY 4.0** — mention « Fireball by qubodup (freesound.org/s/442827) » obligatoire dans les crédits du jeu, comme « Oculus Audio Pack 01, Oculus VR, LLC » (CC BY 4.0). |
| `sfx/breche_*.wav` — tous les sons d'attaque de Brèche : `breche_swing_N`, `breche_impact_N`, `breche_finisher_N`, `breche_thrust_N`, `breche_charge_1`, `breche_garde_N`, `breche_parade_N`, `breche_lance_N`, `breche_dash_N`, `breche_plunge_N`, `breche_ult_windup_1`, `breche_ult_release_1` (26 fichiers ; les `breche_coup_N` ne sont pas concernés) | Montés le 2026-11-25 (**prises de son réelles uniquement**, aucune synthèse) par `tools/audio/build_breche_sfx.py` à partir de **BigSoundBank** de Joseph Sardin (bigsoundbank.com ; lu depuis le miroir github.com/mydevspace2/free-sfx-download, dont `SOURCES.md` liste chaque original) : dalle de béton, pierre tombale, os qui craque, barre de fer, grille et couvercle métalliques, poêle, gong et cloche d'église, chute d'un corps, tom, battement de cœur, tonnerres, vent de cheminée, chuchotement, gémissement, souffles de tube, de corde et d'aile, grêle de pièces, de dés et de maïs — tous transposés, filtrés et superposés. Aucune prise de l'Oculus Audio Pack dans ces fichiers. | BigSoundBank : **CC0 / domaine public** (aucune mention requise). |
| `sfx/demain_*.wav` — tous les sons d'attaque de Demain-9 : `demain_swing_N`, `demain_impact_N`, `demain_finisher_N`, `demain_dash_N`, `demain_thrust_N`, `demain_plunge_N`, `demain_charge_1`, `demain_echo_N`, `demain_ult_windup_1`, `demain_ult_release_1` (24 fichiers ; `demain_dash_1..3` et `demain_echo_1` remplacent les anciens montages de `build_sfx.py` ; les `demain_coup_N` ne sont pas concernés) | Montés le 2026-11-25 (**prises de son réelles uniquement**, aucune synthèse) par `tools/audio/build_demain_sfx.py` à partir de **BigSoundBank** de Joseph Sardin (bigsoundbank.com ; lu depuis le miroir github.com/mydevspace2/free-sfx-download, dont `SOURCES.md` liste chaque original) : coups de poing, claque, tape et chute d'un corps (transposés en coups de pied), souffles de lame, de bambou, de drap et de corde, ventouse et jouets en caoutchouc (crissement de semelle), « chut » de souffle, horloge, minuteur, serrure, agrafeuse, machine à écrire, ressort, battement de cœur, verre et miroir brisés — tous transposés, filtrés, retournés, répétés en échos et superposés. Aucune prise de l'Oculus Audio Pack ni de Kenney dans ces fichiers. | BigSoundBank : **CC0 / domaine public** (aucune mention requise). |
| `sfx/porte_coup_1..3.wav`, `porte_grincement_1.wav`, `porte_arrachee_1.wav`, `porte_chute_1.wav` (porte de forge, apparition du Contremaître) | Montés le 2026-12-10 par `tools/audio/build_door_sfx.py` à partir de prises réelles d'OpenGameArt : [100 CC0 metal and wood SFX](https://opengameart.org/content/100-cc0-metal-and-wood-sfx) et [Metal Impact Sounds](https://opengameart.org/content/metal-impact-sounds), transposées, superposées au grave de `boss_slam_1.wav`, réverbération de halle | **CC0** (aucune mention requise) ; le grave de `boss_slam_1` suit la ligne Sonniss |
| `sfx/crachat_saut_1.wav`, `crachat_chute_1.wav`, `crachat_atterrissage_1.wav` (saut géant, apparition de la Mère-Crachat) | Montés le 2026-12-11 par `tools/audio/build_leap_sfx.py` à partir de sons du projet (`boss_slam_1`, `porte_chute_1`, `porte_coup_3`, `bos_mere_crachat_attack_gulp_1`, `petard_explosion_1`) transposés, plus souffle et infra-grave de synthèse | Licences des sons d'origine (voir leurs lignes) |
| `sfx/faille_fissure_1.wav`, `faille_dechirure_1.wav`, `faille_sortie_1.wav`, `faille_fermeture_1.wav` (très grande Faille, apparition de l'Astrarique) | Montés le 2026-12-11 par `tools/audio/build_rift_sfx.py` à partir de sons du projet (`gate_open_1`, `gate_announce_1`, `boss_arrival_rumble_1`, `breche_impact_3`, `boss_slam_1`) transposés, inversés, plus souffle et infra-grave de synthèse | Licences des sons d'origine (voir leurs lignes) |
| `sfx/recycleur_envol_1.wav`, `recycleur_emboite_1.wav`, `recycleur_vapeur_1.wav` (assemblage du Grand Recycleur) | Montés le 2026-12-11 par `tools/audio/build_recycler_sfx.py` à partir de sons du projet (`bos_grand_recycleur_attack_magnet_1`, `bos_grand_recycleur_attack_press_1`, `porte_coup_1`, `porte_coup_3`, `boss_slam_1`) transposés et filtrés, plus vapeur et infra-grave de synthèse | Licences des sons d'origine (voir leurs lignes) |
| `sfx/boss_impact_<boss>_1..3.ogg` (contremaitre, grand_recycleur, astrarique, mere_crachat), `boss_grappin_plante_1.ogg`, `boss_charge_depart_1.ogg`, `boss_fonte_vague_1..2.ogg` (impacts au sol propres à chaque boss, audit des ondes de choc du 2026-12-13) | Montés le 2026-12-13 par `tools/audio/build_boss_impact_sfx.py` à partir de sons du projet (`imp_<boss>_*`, `porte_coup_*`, `bos_grand_recycleur_attack_press_1`, `recycleur_vapeur_1`, `bos_astrarique_attack_dial_1`, `mc_pas_*`, `ct_pas_1`, `boss_projectile_impact_1`, `explosion_1..2`, `boss_slam_1`, `boss_arrival_rumble_1`) transposés, filtrés et superposés ; aucune synthèse | Licences des sons d'origine (voir leurs lignes) |
| `sfx/bos_<boss>_*` (préparations, attaques, phases, pas et morts des quatre boss, sauf le laser de la Mère-Crachat, plus bas) | Synthèse pure du projet, sans prise tierce : `tools/audio/gen_boss_sfx.py`. | Création du projet |
| `sfx/pvp_breach_open_1.wav`, `pvp_breach_close_1.wav`, `pvp_send_in_1.wav`, `pvp_fanal_danger_1.wav`, `pvp_fanal_destroyed_1.wav`, `pvp_defeat_1.wav`, `pvp_draw_1.wav`, `pvp_miniboss_warn_1.wav`, `pvp_miniboss_emerge_1.wav` (mode PvP Débordement, lot 8) — **PROVISOIRES** | Montés le 2026-12-16 par `tools/audio/build_pvp_sfx.py` à partir de sons du projet (`gate_open_1`, `gate_announce_1`, `ct_chaine_loop`, `boss_slam_1`, `boss_arrival_rumble_1`, `porte_chute_1`, `recycleur_vapeur_1`, `rec_moteur_loop`, `fuse_beep_1`, `stage_start_1`, `wave_start_1`, `victory_1`, `bos_grand_recycleur_death_1`, `enemy_fissureur_voc_1`, `fissureur_eruption_1`) découpés, transposés, filtrés et superposés ; aucune nouvelle source. Certaines sources sont elles-mêmes de synthèse (`boss_arrival_rumble_1`, vapeur de `recycleur_vapeur_1`) ou provisoires (Fissureur) : ce ne sont donc pas des prises CC0 pures. À remplacer après écoute. L'événement `pvp_guide` rejoue `card_pick_1.wav` transposé. | Licences des sons d'origine (voir leurs lignes) |

Liste exacte des fichiers de banque utilisés : `tools/audio/sfx_sources.json`. Les banques brutes ne sont **jamais**
versionnées : le dépôt doit rester **privé** tant qu'il contient ces sons montés (licence Flame Sound).

## Musique (assets/audio/music)

`hub.ogg` est [Cathedral in the forest](https://opengameart.org/content/cathedral-in-the-forest-ambient-loop) de congusbongus, publiée sous [CC0](https://creativecommons.org/publicdomain/zero/1.0/). La piste tourne en boucle dans le hub et le tutoriel.

`arena.ogg` (musique de combat des vagues) est [Determined Pursuit (Epic Orchestra Loop)](https://opengameart.org/content/determined-pursuit-epic-orchestra-loop) d’emmama, publiée sous [CC0](https://creativecommons.org/publicdomain/zero/1.0/). Boucle de 108 s, convertie du WAV d’origine en OGG Vorbis (q5) ; tempo relevé à 80 BPM (`audio.json > music.tempo.arena`).

`victory.ogg` (fin de partie gagnée) est [Medieval: Victory Theme](https://opengameart.org/content/medieval-victory-theme) de RandomMind, publiée sous [CC0](https://creativecommons.org/publicdomain/zero/1.0/). 32 s, jouée une fois sans boucle (`audio.json > music > end_themes > victory`). Convertie du WAV d'origine (`victory.wav`, sha256 91f35879…8538f4) en OGG Vorbis q5, volume ramené à −14 LUFS, crête −1,5 dBTP. Ajoutée le 2026-12-12.

`defeat.ogg` (fin de partie perdue) est [Medieval: Defeat Theme](https://opengameart.org/content/medieval-defeat-theme) de RandomMind, publiée sous [CC0](https://creativecommons.org/publicdomain/zero/1.0/). 45 s, jouée une fois sans boucle (`audio.json > music > end_themes > defeat`). Même conversion (`defeat.wav`, sha256 832a9062…bb122fc8). Ajoutée le 2026-12-12.

`boss_contremaitre.ogg` est [Boss Battle #9 [Metal]](https://opengameart.org/content/boss-battle-9-metal) de nene (boucle `boss_battle_9_metal_loop.wav`), `boss_grand_recycleur.ogg` est [Boss Battle Theme](https://opengameart.org/content/boss-battle-theme) de CleytonRX (version `Var_0.ogg`) et `boss_mere_crachat.ogg` est [Boss Battle Music](https://opengameart.org/content/boss-battle-music) (« Epic Boss Battle [Seamlessly Looping] ») de Juhani Junkala (page SubspaceAudio). Les trois pages sont publiées sous [CC0](https://creativecommons.org/publicdomain/zero/1.0/) (relevé le 2026-12-13). Converties en OGG Vorbis q5, volume ramené à −14 LUFS, crête −1,5 dBTP ; boucles utilisées telles quelles (`music_model.gd > BOSS_THEMES`), sans calage sur la mesure (bpm 0). L'Astrarique a le sien depuis le 2026-12-18 (voir plus bas). Ajoutées le 2026-12-13, retour du questionnaire (« un thème de boss »).

**Thèmes de combat par arène et thème de l'Astrarique (ajoutés le 2026-12-18, « le jeu ne joue qu'un thème de combat »).** Six pistes réelles d'OpenGameArt, toutes publiées sous [CC0](https://creativecommons.org/publicdomain/zero/1.0/) (licence relevée sur chaque page le 2026-12-18). Converties en OGG Vorbis q5 ; silences de tête et de queue rognés sous −60 dB (pistes marquées « rognée »), micro-fondus de 8 ms au raccord de `arena_fonderie_b.ogg` ; volume ramené à −13 LUFS (comme `arena.ogg`, −12,9 LUFS) pour les thèmes d'arène et à −14 LUFS pour le boss, crête ≤ −1,5 dBTP. Choix d'arène : `audio.json > music > arena_themes`.

| Fichier | Piste d'origine | Auteur | Usage | Durée |
|---|---|---|---|---|
| `arena_cour_b.ogg` | [Call to Battle](https://opengameart.org/content/call-to-battle) (`trampent.wav`, sha256 5eaa5d8d…82b26e), rognée | Eldritch Grim | Cour des Astres (2e piste, après `arena.ogg`) | 73 s |
| `arena_radome_a.ogg` | [QaziJamJam (orchestral battle theme)](https://opengameart.org/content/qazijamjam-orchestral-battle-theme) (`QaziJamJam.wav`, sha256 120613c0…7e2bce), rognée | Emma_MA (emmama, autrice d'`arena.ogg`) | Radôme 12 | 233 s |
| `arena_radome_b.ogg` | [The Final Battle](https://opengameart.org/content/the-final-battle) (`the_final_battle.ogg`, sha256 401fa62b…b0df1c), rognée ; l'auteur remercie d'un crédit facultatif : « skrjablin » | skrjablin | Radôme 12 | 146 s |
| `arena_fonderie_a.ogg` | [Heavy Battle 1](https://opengameart.org/content/heavy-battle-1) (`heavy_battle_1_bpm190_0.ogg`, sha256 86b3328d…f85b924), boucle d'origine | MintoDog | La Fonderie | 81 s |
| `arena_fonderie_b.ogg` | [KOHLE UND STAHL KEMISCHER KRIEGSPRODUKTION](https://opengameart.org/content/kohle-und-stahl-kemischer-kriegsproduktion) (sha256 9e59afb4…62d58) | Spring Spring | La Fonderie | 107 s |
| `boss_astrarique.ogg` | [Fall of Nightmares [Epic, Orchestral]](https://opengameart.org/content/fall-of-nightmares-epic-orchestral) (`Fall of Nightmares [orchestral]_mastered.wav`, sha256 08495161…f962), rognée ; voix de Helena Kesti et Matias Lindgren (mention de la page) | nene | thème de l'Astrarique | 83 s |

Boss : aucune piste générée (les boucles synthétiques « 8 bits » ont été retirées le 2026-12-10 à la demande de Juan David, ne jamais en remettre). Sans thème de boss publié, le combat de boss joue `arena.ogg` ; dans l'éditeur, les pistes locales `combat_<boss>.wav`, `combat_final.wav` ou `combat_contremaitre.wav` (`audio.json > music.boss_local_fallback`).

## Fichiers attendus (à produire) — epic Sons & musique, 2026-11-12

Le code est prêt : il suffit de déposer le fichier et de remplir le nom d'événement dans `assets/data/audio.json`.

| Fichier(s) | Événement / table | Usage (GDD Sons & musique) |
|---|---|---|
| `sfx/telegraph_boss_N.wav` | à déclarer, puis à appeler à la place de `telegraph` dans `boss_base.gd` | R6 : couche commune sous les préparations propres des boss (`bos_<id>_windup_*`) ; les ennemis ont les leurs depuis le 2026-12-02 (voir plus bas) |
| `sfx/impact_feu_N.wav`, `impact_foudre_N.wav`, `impact_faille_N.wav` | `damage_types.feu / foudre / faille` | R6 : « couleur » sonore par type de dégâts à l'impact |
| `sfx/offer_open_1.wav`, `card_hover_1.wav`, `rarity_flash_1.wav`, `rarity_flash_high_1.wav` | événements du même nom (réutilisent `card_pick_1.wav` / `level_up_1.wav`) | R8 : écran d'amélioration, éclat de rareté croissant |
| `music/<thème>_0|1|2.ogg` (base, percussions, cuivres/chœurs ; même durée) | thèmes `arena`, `boss_<id>` | R9, F1 : musique adaptative par couches |
| `music/<thème>.ogg` (piste unique) | repli si les 3 couches manquent | voir `music_model.gd` (`resolve_files`) |

Ne jamais publier `music/_local/` (musique sous droits, ignorée par Git).

## Sélection des héros (2026-11-25)

Montés par `tools/audio/build_select_sfx.py` à partir de prises réelles CC0 (BigSoundBank de Joseph Sardin via le miroir `github.com/mydevspace2/free-sfx-download`, plus « bamboo stick weapon swooshes » de qubodup, OpenGameArt, CC0) : découpe, transposition, filtrage, superposition, carillon retourné, réverbération de pierre. Aucune source synthétique.

| Fichier | Événement | Usage |
|---|---|---|
| `sfx/hero_hover_1..3.wav` | `hero_hover` | survol ou focus d'une carte de héros (solo et coop) : note de carillon éolien sur un souffle léger |
| `sfx/skill_hover_1..2.wav` | `skill_hover` | survol d'un médaillon de compétence : attaque brève de petite cloche, plus aiguë et plus discrète |
| `sfx/hero_lock_1.wav` | `hero_lock` | bouton « Choisir » : crescendo retourné, gong très bas, boum grave, peau de tom, traîne de carillon (≈ 3 s) |

## Son d'arrivée des héros (2026-11-27)

| Fichier | Source | Événement | Usage |
|---|---|---|---|
| `sfx/hero_arrival_spaceship.wav` | `risers-sweeps/spaceship-rise-pass.wav` (BigSoundBank, CC0, via `github.com/mydevspace2/free-sfx-download`), tronqué à 2,5 s | `hero_arrival` | arrivée d'un héros dans l'arène, jouée au début de la phase `arrival` (`hero_entrance.gd`) |

## Son d'apparition de boss (2026-11-27)

| Fichier | Source | Événement | Usage |
|---|---|---|---|
| `sfx/boss_spawn_bionic.wav` | `risers-sweeps/bionic-power-effect.wav` (BigSoundBank, CC0, via `github.com/mydevspace2/free-sfx-download`), tronqué à 2,5 s | `boss_spawn` | apparition d'un boss (`wave_manager.gd`, après `boss_spawned`) |
| `sfx/boss_arrival_rumble_1.wav` | synthèse maison (`tools/audio/gen_boss_arrival_sfx.py`, 2026-12-04) : grave filtré, sous-basse, craquements de roche ; aucun échantillon tiers | `boss_arrival_rumble` | grondement du sol pendant que le boss sort de terre (`src/vfx/boss_arrival.gd`) |
## Son d'apparition d'un groupe d'ennemis (2026-12-05)

| Fichier | Source | Événement | Usage |
|---|---|---|---|
| `sfx/spawn_group_1..2.wav` | BOOM Library, « Cinematic Series » gratuite (libre de droits pour les jeux, banque locale de Juan David) : `DSGNMisc_ZAP-Warp` et `WHSH_CINEMATIC ORGANIC FAST-Blurb` (Cinematic Motion - Designed), découpés, transposés, filtrés, réverbération de cour (`tools/audio/build_spawn_sfx.py`) | `spawn_group` | apparition d'un groupe d'ennemis et des renforts de boss, spatialisée (`wave_manager.gd > _announce_group_sound`) |

### Victoire

| Fichier | Source | Événement | Usage |
|---|---|---|---|
| `sfx/victory_1.wav` | Flame Sound « Free Cinematic SFX » (Inferno Free, `Boom - Big Reveal`) et BOOM Library « Nordic War Horns » gratuit (`WAR HORN-Freyrs Fanfare`, 4e prise), banque locale de Juan David ; impact puis cor, fondu de 1,6 s (`tools/audio/build_victory_sfx.py`) | `victory` | temps fort de la victoire, quand le boss final tombe (`hud.gd > _on_victory`) |

### Portail de Faille

- Ouverture, fond sonore et fermeture par Qvantor, [Magic SFX: Spells, Sparkles, Teleports & Portals](https://qvantor.itch.io/magic-sfx-spells-sparkles-teleports-portals), [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Le fond sonore a été ajusté pour le raccord en boucle.

## Préparations propres à chaque ennemi (2026-12-02)

Montées par `tools/audio/build_telegraph_sfx.py` à partir de **prises réelles uniquement** (aucune synthèse) de
**BigSoundBank** de Joseph Sardin (bigsoundbank.com, lu depuis le miroir `github.com/mydevspace2/free-sfx-download`,
dont `SOURCES.md` liste chaque original) : découpe, transposition, filtrage, retournement, superposition, réverbération
de cour de pierre. Licence : **CC0 / domaine public** (aucune mention requise).

| Fichier | Événement | Ennemi | Prises utilisées |
|---|---|---|---|
| `sfx/telegraph_faucheur_1..2.wav` | `telegraph_faucheur` | Faucheur : lame tirée du fourreau qui siffle, tintement d'acier aigu | épée sortie du fourreau (#0129), lame aiguisée sur la pierre (#0327), lame de couteau qui vibre (#2574) |
| `sfx/telegraph_tireur_1..2.wav` | `telegraph_tireur` | Tireur : gorge qui se remplit, bulles, aspiration juste avant le tir | gargarisme (#1652), bulles d'eau (#0150), ventouse sur vitre retournée (#1262), bouteille qu'on ouvre retournée (#0012) |
| `sfx/telegraph_tank_1..2.wav` | `telegraph_tank` | Tank : acier qui se tend, claquements de verrou, grondement | porte qui grince (#3205, #0306), culasse de pistolet (#1984), chien de pistolet armé (#1992), gargouillis d'estomac très transposé vers le grave (#1280) |

## Sons publiés des 7 événements « locaux » (2026-12-02)

Les prises du « catalogue Edge » (origine inconnue) n'étaient lues que dans l'éditeur ; elles sont remplacées dans le jeu
publié par des prises **CC0 1.0** (BigSoundBank, Kenney, OpenGameArt) via le miroir
`github.com/mydevspace2/free-sfx-download`. Montage : `tools/audio/build_export_sfx.py` (mono, 48 kHz, 16 bits, longueur
bornée, fondu de sortie).

| Fichier | Source | Événement |
|---|---|---|
| `sfx/menu_mode_pick_1.wav` | `ui-clicks/ui-select` | choix du mode au menu |
| `sfx/stage_start_1.wav` | `impacts-hits/gong-strike` | début de la vague 1 |
| `sfx/coop_revive_1.wav` | `notifications-alerts/success-chime` | relève en coop |
| `sfx/breche_shockwave_1.wav` | `booms-explosions/explosion-blast` | onde de Brèche |
| `sfx/breche_skill_layer_1.wav` | `whooshes-transitions/metal-tube-whoosh-deep` | couche de compétence de Brèche |
| `sfx/severe_fireball_1.wav` | `booms-explosions/fire-ignition-whoomp` | boule de feu de Sévère |
| `sfx/boss_projectile_impact_1.wav` | `impacts-hits/punch-impact-dry` | impact des projectiles de la Mère Crachat |

## Portes des vagues (2026-12-02)

Montés par `tools/audio/build_gate_sfx.py` à partir de **prises réelles uniquement** (aucune synthèse), lues depuis le
miroir `github.com/mydevspace2/free-sfx-download` (`SOURCES.md` liste chaque original) : découpe, transposition vers le
grave, filtrage, superposition, réverbération de cour de pierre. Licence : **CC0 1.0** (aucune mention requise).

| Fichier | Événement | Usage | Prises utilisées |
|---|---|---|---|
| `sfx/gate_announce_1..2.wav` | `gate_announce` (P1, spatialisé) | une porte de vague se dresse pendant la pause : deux coups de tambour de guerre, pierre qui frotte, sol qui gronde | Bass Tom #1 (BigSoundBank #2338), Tombstone: Opening (#0580), Thunder #6 (#3179) |
| `sfx/gate_open_1..2.wav` | `gate_open` (P2, spatialisé) | la vague commence, la porte s'ouvre : herse de métal qui grince et claque, coup sourd, air qui s'engouffre | Metal Barrier: Closure #2 (BigSoundBank #2359), Kenney Sci-fi Sounds `lowFrequency_explosion_001`, « Wind, hit, time morph » de qubodup (OpenGameArt) |

## Ennemis et ambiances d'arène (2026-12-09, audit AAA constat 15)

Montés par `tools/audio/build_enemy_ambience_sfx.py` à partir de **prises réelles CC0 d'OpenGameArt** (licence vérifiée
sur chaque page le 2026-12-09 ; archives brutes hors dépôt) : découpe, transposition, filtrage, superposition,
réverbération, boucles en fondu enchaîné. Aucune prise d'un son de héros, aucun son sous licence restrictive.
Licence : **CC0 1.0** (aucune mention requise ; créditée par courtoisie). OGG Vorbis 44,1 kHz.

| Fichiers | Événement | Usage | Prises (auteur, page OpenGameArt) |
|---|---|---|---|
| `sfx/enemy_<type>_hit_1..3.ogg` (faucheur, tireur, tank, petard) | `imp_<type>_claque` (P4) | matière touchée : bois sec et lame (Faucheur), pot creux (Tireur), tôle grave (Tank), fer-blanc (Pétard) | rubberduck : [100 CC0 metal and wood SFX](https://opengameart.org/content/100-cc0-metal-and-wood-sfx), [80 CC0 RPG SFX](https://opengameart.org/content/80-cc0-rpg-sfx), [100 CC0 SFX](https://opengameart.org/content/100-cc0-sfx), [75 CC0 breaking / falling / hit sfx](https://opengameart.org/content/75-cc0-breaking-falling-hit-sfx) |
| `sfx/enemy_<type>_body_1..3.ogg` | `imp_<type>_masse` (P4) | poids du coup : chair, giclée visqueuse, coup sourd lourd, petit bruit sourd | rubberduck : [100 CC0 SFX #2](https://opengameart.org/content/100-cc0-sfx-2), [100 CC0 SFX](https://opengameart.org/content/100-cc0-sfx), [40 CC0 water / splash / slime SFX](https://opengameart.org/content/40-cc0-water-splash-slime-sfx), [75 CC0 breaking / falling / hit sfx](https://opengameart.org/content/75-cc0-breaking-falling-hit-sfx) |
| `sfx/enemy_<type>_voc_1..3.ogg` | `enemy_<type>_voc` (P3, avec la préparation) | cri strident, gargouillis, grognement grave, couinement | rubberduck : [80 CC0 creature SFX](https://opengameart.org/content/80-cc0-creature-sfx), [80 CC0 creture SFX #2](https://opengameart.org/content/80-cc0-creture-sfx-2), [80 CC0 RPG SFX](https://opengameart.org/content/80-cc0-rpg-sfx) |
| `sfx/enemy_<type>_death_1..2.ogg` | `enemy_<type>_death` (P3, `enemy_deaths`) | mort propre au type : cri et os qui se brisent, corps qui se vide, râle et armure qui tombe, couic et pop | mêmes packs de rubberduck (créatures, cassures, chutes de métal, visqueux) |
| `sfx/amb_cour.ogg` | `amb_cour` (bus Ambiance) | Cour des Astres (nuit et jour) : vent bas et gouttes, rafales, rumeur de foule lointaine | JaggedStone, [Loopable Dungeon Ambience](https://opengameart.org/content/loopable-dungeon-ambience) ; IgnasD, [Wind](https://opengameart.org/content/wind) ; StarNinjas, [Crowd Shouting/Speaking Ambience](https://opengameart.org/content/crowd-shoutingspeaking-ambience) |
| `sfx/amb_radome.ogg` | `amb_radome` (bus Ambiance) | Radôme 12 : vent de montagne, bourdonnement d'appareils | SketchMan3, [wind whoosh loop](https://opengameart.org/content/wind-whoosh-loop) ; IgnasD, [Wind](https://opengameart.org/content/wind) ; rubberduck, [30 CC0 SFX loops](https://opengameart.org/content/30-cc0-sfx-loops) et [100 CC0 SFX #2](https://opengameart.org/content/100-cc0-sfx-2) |
| `sfx/amb_fonderie.ogg` | `amb_fonderie` (bus Ambiance) | La Fonderie : grondement de four, machines, marteaux au loin | PagDev, [Fireplace Sound loop](https://opengameart.org/content/fireplace-sound-loop) ; rubberduck, [100 CC0 SFX #2](https://opengameart.org/content/100-cc0-sfx-2), [30 CC0 SFX loops](https://opengameart.org/content/30-cc0-sfx-loops), [100 CC0 metal and wood SFX](https://opengameart.org/content/100-cc0-metal-and-wood-sfx) |

Sons des 4 boss (2026-12-12) : `sfx/{rec,ct,as,mc}_*`, `sfx/telegraph_{grand_recycleur,contremaitre,astrarique,mere_crachat}_1.ogg`,
`sfx/voc_<boss>_*.ogg`, `sfx/imp_<boss>_*.ogg`, `sfx/rec_etincelles_*.ogg` et les boucles `*_loop.wav`. Montés par
`tools/audio/build_boss_sounds_sfx.py` à partir de prises réelles (découpe, transposition, filtres, superposition) :
OpenGameArt CC0 : rubberduck, [30 CC0 SFX loops](https://opengameart.org/content/30-cc0-sfx-loops),
[100 CC0 SFX](https://opengameart.org/content/100-cc0-sfx), [100 CC0 SFX #2](https://opengameart.org/content/100-cc0-sfx-2),
[100 CC0 metal and wood SFX](https://opengameart.org/content/100-cc0-metal-and-wood-sfx), « 80 CC0 RPG SFX », « 80 CC0
creature SFX » 1 et 2, « 40 CC0 water/splash/slime SFX », « 25 CC0 mud SFX » ; bart, « Chain winch sounds » ; thimras,
« Metal footsteps on concrete » ; antumdeluge, « Mutant frog » ; darsycho, « Big scary troll sounds » ; « 4 space portal
sounds » ; spring-spring, « Steamboat engine sound » ; qubodup, « Ghost/monster voice ». Banque de Juan David (licences
des packs gratuits, sources jamais versionnées brutes) : BOOM Library « Free sounds cinematic series » et « Processed
impacts », Flame Sound « Free Cinematic SFX », Qvantor.

Fissureur (2026-12-11, sons PROVISOIRES) : `sfx/enemy_fissureur_{hit,body,voc,death}_*.ogg`, `telegraph_fissureur_1.wav`,
`fissureur_eruption_1.wav` sont dérivés par ffmpeg (transposition vers le grave, passe-bas) des fichiers ci-dessus du Tank
(`enemy_tank_body/voc/death`), de `boss_projectile_impact_1.wav`, `bos_contremaitre_step_1.wav` et `boss_slam_1.wav` :
mêmes licences que leurs sources. À remplacer par des sons de la banque de Juan David après écoute.

Prises écartées à la vérification de licence : « 15 monster grunt/pain/death sounds » (CC-BY 3.0), « Fleshy Fight
Sounds » (OGA-BY), « Fire Loop » de qubodup (CC-BY 3.0), « 12/13 Ambient Machine Sounds » et « Dark Factory » (CC-BY),
« Free General Ambience Sounds » (CC-BY-SA). Les impacts « 10 Impact/Shield Blocks » (CC0) sont saturés à la source.

Voix (bus Voix) : aucune réplique publiée. Le branchement est prêt (`audio.json > voice_events`, vide) : voir
`production/HANDOFF.md`, entrée du constat 15.
| `sfx/bos_mere_crachat_lock_1.wav`, `bos_mere_crachat_windup_jet_1.wav`, `bos_mere_crachat_attack_jet_1.wav` (laser du Crapaud : verrou, charge, tir) | Montés par `tools/audio/build_laser_crapaud_sfx.py` (2026-12-10) à partir de la banque de Juan David (`tools/audio/SFX`, packs et extraits nommés dans l'en-tête du script) ; charge et tir rendus audibles le 2026-12-12 par `tools/audio/build_laser_crapaud_presence.py`, puis refaits le même jour par `tools/audio/build_laser_crapaud_v3.py` : vrais sons de laser CC0 d'OpenGameArt (canon Doomsday de tad, « Laser Beam » de frosty-ham, électricité de faxcorp, « Sci-Fi Sounds » de Kenney, « 60 CC0 Sci-Fi SFX » de rubberduck) sur le grave de la v1 | Licences des packs d'origine de la banque ; CC0 pour les sons OpenGameArt |

Salon PvP « Veillée d'armes » (2026-12-18, `design/ux/salon-pvp.md`), tout en CC0 (licence vérifiée sur chaque page) :
`music/` `pvp_lobby.ogg` (thème `pvp_lobby`, normalisé à −14 LUFS) : cynicmusic,
[Epic Endgame Cinematic](https://opengameart.org/content/epic-endgame-cinematic) (fichier « ChoirChordsBassMaster ») ;
`sfx/pvp_lobby_horn_1.ogg` : StumpyStrust, [Their Coming](https://opengameart.org/content/their-coming-generic-horn-sound) (fondu de fin) ;
`sfx/pvp_lobby_fuse_1.ogg` : themightyglider, [Simple Fuse Sound](https://opengameart.org/content/simple-fuse-sound).

Chute des petits ennemis (2026-12-30) : `sfx/pantin_chute_{leger,lourd}_*.wav` montés par
`tools/audio/build_enemy_ragdoll_sfx.py` (sur `main`). OpenGameArt, tout en CC0 : rubberduck,
[100 CC0 metal and wood SFX](https://opengameart.org/content/100-cc0-metal-and-wood-sfx).

## Sons propres à la version Unreal (2026-12-24)

`unreal/BestSlayer/Audio/sfx/ue_*` : corps des héros, annonces, frappes, boss, raretés, lieux. Montages de prises CC0
d'OpenGameArt ; la liste complète (fichier, auteur, page) est dans `unreal/BestSlayer/Audio/sources/cc0/README.md`.
Auteurs : Aj_, aquinn, bart, blacklodgegames, BMacZero, cicifyre, Cough-E, EmoPreben, faxcorp, fvcalderan, IgnasD, Kenney, mikeask, Nocturnal_Vanguard, PagDev, PWL, qubodup, rubberduck, SketchMan3, StarNinjas, themightyglider, Thimras, TinyWorlds, Vehicle, wolfwoot, YCbCr.
