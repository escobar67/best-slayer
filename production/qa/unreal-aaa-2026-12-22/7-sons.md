# 7. Sons (relecture sur le code du 2026-12-22)

Limite : aucun son n'a été entendu. Le dossier de preuves ne contient ni enregistrement ni rapport `import-audio.json`, et un journal de partie signale même l'appareil audio coupé à un moment, fenêtre sans focus (`partie-complete-mat.log:2053`). Tout est donc lu dans le code, plafond 7.

## Sons de combat (héros, ennemis, boss, objets) : 5/10 (lu dans le code)
Héros et quatre ennemis portés correctement : souffles, impacts par matière, critiques, préparations distinctes, morts.
Mais trois boss sur quatre sont presque muets hors de leur préparation et de leur arrivée : ni départ d'attaque, ni choc au sol, ni pas, ni cri de mort.

- **S01** [P1][certain] Contremaître, Grand Recycleur et Mère-Crachat : attaques, pas, étourdissement, changement de phase et mort muets — le joueur entend la préparation du boss, puis le pilon ou la presse part sans bruit. Preuve : `BSBossAnimator.cpp:82` et `:125` fabriquent bien `bos_<id>_<clip>` et `_step`, mais `BSModelPresenter.cpp:1111-1112` les vide (« pas encore de système sonore branché ici ») ; seul l'Astrarique a ses propres appels (`BSAstrarique.cpp:98-192, 311`). 49 événements concernés dans les données. Godot : `boss_model.gd:377, 392`. Correction attendue : jouer chaque signal à la position du boss, sauf pour l'Astrarique (déjà branché, sinon doublon) et l'intro (déjà jouée par `BSBossArrival`). Critère de réussite : pour ces trois boss, chaque attaque, pas, phase et mort demande son événement une seule fois.
- **S02** [P1][certain] Chocs au sol des mêmes trois boss muets — l'onde, le cratère et la secousse arrivent sans le fracas. Preuve : `ABSBossBase::GroundImpact` (`BSBossBase.cpp:679-687`) appelle `ABSVfxWorld::BossImpact` (`BSVfxWorld.cpp:396-416`), qui ne joue aucun son ; la clé `sound` est lue (`BSVfxConfig.cpp:109, 272`) puis jamais utilisée. Muets : `boss_impact_contremaitre`, `boss_impact_grand_recycleur`, `boss_impact_mere_crachat`, `boss_fonte_vague`. Godot : `boss_impact_fx.gd:187-190`. Correction attendue : jouer le son de l'attaque, sinon celui de la signature, au point d'impact (l'Astrarique le fait déjà). Critère : un fracas par zone qui frappe, avec baisse de la musique (`duck`).
- **S03** [P1][certain] Aucune présence continue des boss — entre deux attaques, le boss se tait : pas de moteur, de chaîne, de bourdon ni de gargouillis, pas de voix au repos. Preuve : `boss_soundscape` n'est lu nulle part dans `Source/` (écart reconnu dans `Audio/README.md`) ; le déclencheur `boss.vocal` n'est jamais appelé. Seule exception : la scie du Recycleur (`BSRecyclerShow.cpp:351-357`). Godot : `boss_soundscape.gd`, écrit après le retour « le boss ne fait aucun bruit ». Correction attendue : porter boucles et voix au repos. Critère : boss localisable à l'oreille, écran masqué.
- **S04** [P2][certain] Pas de couche élémentaire — un coup de feu ou de Faille sonne comme un coup neutre. Preuve : `FBSAudioRules::DamageTypeEvent` (`BSAudioRules.cpp:151`) n'a aucun appelant dans le jeu. Godot : `audio_service.gd > _on_damage_taken`. Correction attendue : jouer `damage_types[type]` sur l'ennemi touché, dans `PlayImpact`. Critère : la Sévère (feu) fait entendre `impact_feu` sur ses touches.
- **S05** [P2][certain] La Sévère renvoie une orbe en silence — le renvoi, geste de maîtrise, n'est pas confirmé à l'oreille. Preuve : `BSSevereKit.cpp:618-620` émet `ProjectileReflected`, mais `BSMatchHeroRig.cpp:479-486` ne traite que `Sound` ; `BSEnemyProjectile.cpp` ne joue rien. Godot : `projectile.gd:169`. Correction attendue : jouer `hero.reflect` à la position de l'orbe. Critère : un `reflect` par orbe renvoyée.
- **S06** [P2][certain] Scie du Recycleur importée sans boucle — toutes les 4 s environ (plus long quand la hauteur est basse), le sifflement s'arrête et repart. Preuve : `rec_scies_loop` n'a pas `loop` dans `audio.json`, donc `import_audio.py` la règle à `looping = False` (`referenced_files`) ; `BSRecyclerShow.cpp:349-357` la relance quand le composant a disparu. Correction attendue : `loop: true` sur les boucles de présence des boss. Critère : aucune coupure sur 30 s.
- **S07** [P2][certain] Compétence, ultime et Emprise du Fantassin sans son — conséquence du kit réduit : ces gestes n'existent pas dans la partie complète. Preuve : `BSMatchHeroRig.cpp > PressSkill / PressUltimate` ignorent le Fantassin ; `hero.blade_throw`, `hero.blade_catch`, `hero.ult_windup`, `hero.ult_release` ne sont jamais appelés. Godot : `hero_skill.gd:79, 170`, `hero_ultimate.gd:82, 166`. Correction attendue : à poser avec le kit. Critère : ces quatre déclencheurs ont un appelant.

Ce qui est déjà bon : sons de kit complets pour la Sévère, la Brèche et Demain-9 (hors renvoi) ; matière de la cible et critique joués pour les quatre héros, avec trois touches sonores au plus par image ; arrivées des quatre boss et chute du corps bien ponctuées.

## Musique adaptative et ambiances : 5/10 (lu dans le code)
La musique suit réellement la partie complète : accueil, vagues, boss, fin. Ambiance et thèmes par arène sont branchés.
Mais elle change de morceau sans jamais monter en tension pendant une vague, et le thème de vague revient au moment de la victoire.

Vérification des phases (mode par défaut `BSMatchGameMode`, `DefaultEngine.ini` ; `BSMatchDirector.cpp:483-520 PublishState` → `UBSMatchFeed` → `BSAudioSubsystem.cpp:796 TickMusic`) :

| Moment | Publié | Ce qui doit s'entendre |
|---|---|---|
| Accueil | rien (`IsLive` faux) | `hub`, volume 0,8 |
| Préparation | Prep | premier thème de l'arène |
| Vague | Wave | thème de l'arène, alterné toutes les 2 vagues, gong |
| Pause | Break | thème de la vague suivante, même volume |
| Boss | Boss | `boss_<id>` dès que le boss est là |
| Chute du boss final | Boss, boss mort | **thème de vague** (défaut ci-dessous) |
| Victoire / défaite | Victory / Defeat | `victory` / `defeat`, une fois |

- **S08** [P1][certain] La musique ne monte jamais en intensité — vague calme ou écran plein, 100 % ou 10 % de vie, première ou dernière phase du boss : même piste, même volume. Preuve : `assets/audio/music/` ne contient aucun fichier `<thème>_0/1/2`, donc `EnsureTheme` (`BSAudioSubsystem.cpp:741`) passe tout en piste unique et `SingleVolume` (`BSMusicModel.cpp`) prend la couche la plus forte, toujours 1 en partie. Le calcul d'intensité tourne sans effet audible. Godot : même limite (mêmes fichiers) ; ce n'est pas un écart de portage, mais c'est sous la référence AAA. Correction attendue : trois couches par thème, au minimum Fonderie et boss. Critère : une couche entre et sort au passage des seuils 0,35 et 0,7.
- **S09** [P1][certain] Le thème de vague repart quand le boss final tombe — pendant la chute, le combat musical recommence, puis la victoire le coupe. Preuve : `PublishState` garde `Boss` tant que `IsBossFalling()` (`BSMatchDirector.cpp:503`), mais `TickMusic` écarte un boss mort ; `ThemeFor` sans boss rend le thème d'arène, toutes couches à 1. Durée : 1,6 à 2,6 s selon le boss (`death_impacts` + 0,45 s). Godot : passe à OVER et lance la piste de fin (`music_service.gd > _follow_match`). Correction attendue : pendant la chute, garder le thème du boss en fondu de sortie ou le silence. Critère : aucun thème `arena_*` entre la mort du boss final et `victory`.
- **S10** [P2][certain] Pas de réverbération d'arène — le Radôme et la Fonderie sonnent aussi secs l'un que l'autre. Preuve : aucun `reverb` dans `Source/` (écart reconnu dans `Audio/README.md`). Godot : `wave_manager.gd:203`, `arena_maps.json > reverb`. Correction attendue : réverbération par carte sur les Effets. Critère : même coup, queue différente dans les deux arènes.
- **S11** [P3][certain] Portail de Faille sans bourdonnement — on le repère à l'œil seulement. Preuve : `portal_hum_db` n'est lu nulle part dans `Source/`. Godot : `rift_director.gd:211-222`. Correction attendue : boucle spatialisée tant que le portail est ouvert. Critère : portail localisable dos tourné.

Ce qui est déjà bon : thèmes propres aux deux arènes et aux quatre boss ; niveaux homogènes (−12,8 à −14,9 LUFS mesurés) ; pistes de fin et ambiances présentes, fondus et passe-bas de pause portés.

## Interface et mixage (priorités, voix, atténuation, ducking) : 6/10 (lu dans le code)
Le modèle de voix (48 voix, 4 par son, priorité 1 protégée), l'atténuation, les doublons et la baisse de musique sont fidèles à Godot. Les menus ont tous un son.
Il manque la protection du mixage final et des sons d'interface distincts.

- **S12** [P1][certain] Aucun compresseur ni limiteur du projet sur la sortie — boss, explosions et foule s'additionnent sans contrôle ; saturation probable aux moments forts. Preuve : aucun `Submix` dans `Source/` ni `Config/` ; chaque son part directement (`BSAudioSubsystem.cpp:535-552`). Godot : `default_bus_layout.tres`, compresseur (−12 dB, 3:1) puis limiteur sur le bus général. Correction attendue : submix maître avec les deux effets. Critère : crête sous 0 dBFS sur une vague pleine avec boss.
- **S13** [P2][probable] Le moteur peut couper des sons que le jeu croit protégés — la limite de voix du projet est 48, mais `Config/` ne règle pas le nombre de canaux d'Unreal (32 par défaut, à confirmer sur le PC), et la priorité 1 n'est pas transmise au moteur : seule la musique a `bAlwaysPlay` (`BSAudioSubsystem.cpp:788`). Un télégraphe pourrait disparaître dans la foule. Correction attendue : 64 canaux et priorité moteur tirée de la priorité du son. Critère : aucun télégraphe perdu avec 60 ennemis.
- **S14** [P2][certain] Survoler, choisir et ouvrir les cartes utilisent le même fichier — l'oreille ne distingue que le volume. Preuve : `card_hover`, `card_pick` et `offer_open` pointent tous vers `card_pick_1.wav`. Godot : identique. Correction attendue : trois sons distincts. Critère : les trois actions se reconnaissent les yeux fermés.
- **S15** [P2][certain] Refus et retour identiques et presque inaudibles dans les menus — un bouton verrouillé ne dit pas « non ». Preuve : `BSMenuSubsystem.cpp:798-799` leur donne `skill_hover` (−24 dB, plus −3 dB de bus), alors qu'en partie un refus joue `hero_lock` (`BSMatchDirector.cpp:120`). Correction attendue : un son de refus propre. Critère : refus audible par-dessus la musique d'accueil.
- **S16** [P2][certain] Aucune alerte sonore de vie basse — seul l'écran prévient. Preuve : `LowHealthRatio` et `LowHealthDb` chargés (`BSAudioDataLoader.cpp:231-232`) sans usage. Godot : le code existe (`music_service.gd > _update_low_health`), mais le fichier est privé, donc muet aussi dans la version publiée. Correction attendue : battement discret sous 20 % de vie. Critère : entendu sous le seuil, coupé au-dessus et à la mort.
- **S17** [P2][certain] Un import sonore oublié passe inaperçu — jeu muet sans avertissement. Preuve : le son absent n'est écrit qu'en `Verbose` (`BSAudioSubsystem.cpp`, `SoundFor`) ; `matin.ps1:163-166` ne lance `import_audio.py` qu'avec `-Retour`, et le relevé du 22 décembre ne l'a pas lancé (`resume.json`). Correction attendue : un avertissement unique avec le nombre de sons manquants au lancement. Critère : ce total apparaît dans le journal de chaque partie.

Ce qui est déjà bon : accueil, options, pause, hub, choix du héros et écran de fin ont chacun leurs sons, qui jouent aussi en pause ; pas de double carillon de victoire (`BSMenuEnd.cpp:415`) ; réglages de volume reliés à chaque bus.

## Table systématique

Méthode : script croisant les 267 événements d'`audio.json`, les appels de `src/`, les 45 lignes d'`audio_cues.json` et le C++ hors tests ; états relus à la main pour les cas dynamiques.

- **Bilan** : 155 joués, 12 partiels, 75 muets, 9 replis, 14 hors mode (PvP et signaux d'équipe), 2 orphelins dans les deux jeux.
- **Fichiers introuvables** : aucun. Tous les fichiers cités par `events` existent dans `assets/audio/sfx`. Côté musique, tous les thèmes d'arène, de boss et de fin existent ; `nordic_match` et `combat_contremaitre` sont des pistes privées absentes, avec repli prévu.
- **Clés appelées mais absentes des données** : aucune trouvée. Toutes les valeurs simples d'`audio_cues.json` existent dans `audio.json`.
- **Déclencheurs d'`audio_cues.json` jamais appelés** : `hero.blade_throw`, `hero.blade_catch`, `hero.parry`, `hero.ult_windup`, `hero.ult_release`, `enemy.wall_slam`, `boss.vocal`, `contremaitre.intro`, `contremaitre.step`. Sans gravité pour les deux derniers à l'arrivée (joués par leur nom d'événement) et pour `hero.parry` (la Brèche a son propre appel).
- **Fichiers sans événement** : `bos_contremaitre_step_1.wav`, `bos_grand_recycleur_step_1.wav`, `qvantor_portal_hum.wav` (ce dernier chargé directement par Godot).
- **Ennemis non portés** : Fissureur, Soigneur et Volant n'ont pas de classe Unreal ; leurs sons ne peuvent pas jouer.

### Événements sans son, partiels ou à part

| Événement | État | Unreal | Godot |
|---|---|---|---|
| as_bourdon_loop | MUET | boss_soundscape non porté | boss_soundscape.gd |
| blade_catch | REPLI | déclencheur jamais appelé | repli, hero_skill.gd |
| blade_throw | REPLI | déclencheur jamais appelé | repli, hero_skill.gd |
| bos_astrarique_hit | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_attack_chain | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_attack_furnace | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_attack_hook | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_attack_leap | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_attack_pilon | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_attack_ram | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_death | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_hit | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_phase | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_spent | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_step | PARTIEL | porte seulement (BSBossArrival.cpp:281), muet en marche | boss_model.gd:377 |
| bos_contremaitre_stunned | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_windup_chain | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_windup_furnace | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_windup_hook | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_windup_leap | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_windup_pilon | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_contremaitre_windup_ram | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_attack_claws | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_attack_cubes | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_attack_magnet | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_attack_meltdown | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_attack_press | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_attack_saws | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_death | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_hit | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_phase | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_step | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:377 |
| bos_grand_recycleur_stunned | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_windup_claws | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_windup_cubes | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_windup_magnet | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_windup_meltdown | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_windup_press | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_grand_recycleur_windup_saws | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_attack_brood | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_attack_gulp | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_attack_jet | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_attack_mortar | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_death | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_hit | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_hop | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_lock | MUET | aucun appel | mere_crachat.gd:354 |
| bos_mere_crachat_phase | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_step | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:377 |
| bos_mere_crachat_stunned | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_windup_brood | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_windup_gulp | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_windup_jet | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| bos_mere_crachat_windup_mortar | MUET | signal vidé, BSModelPresenter.cpp:1112 | boss_model.gd:392 (si le clip existe) |
| boss_arrival_rumble | MUET | aucun appel ; arrivée générique absente (4 boss mis en scène) | boss_arrival.gd:83 |
| boss_fonte_vague | MUET | clé lue (BSVfxConfig.cpp:109) mais jamais jouée | boss_impact_fx.gd:187-190 |
| boss_impact_contremaitre | MUET | clé lue (BSVfxConfig.cpp:109) mais jamais jouée | boss_impact_fx.gd:187-190 |
| boss_impact_grand_recycleur | MUET | clé lue (BSVfxConfig.cpp:109) mais jamais jouée | boss_impact_fx.gd:187-190 |
| boss_impact_mere_crachat | MUET | clé lue (BSVfxConfig.cpp:109) mais jamais jouée | boss_impact_fx.gd:187-190 |
| boss_projectile_impact | ORPHELIN | aucun appel | aucun appel |
| breche_coup | REPLI | son de repli si la fiche du héros n’a pas la clé | repli |
| ct_chaine_loop | MUET | boss_soundscape non porté | boss_soundscape.gd |
| dash | REPLI | son de repli si la fiche du héros n’a pas la clé | repli |
| demain_coup | REPLI | son de repli si la fiche du héros n’a pas la clé | repli |
| enemy_fissureur_death | MUET | ennemi non porté (BSWaveWorld.cpp:122) | audio.json |
| enemy_fissureur_voc | MUET | ennemi non porté (BSWaveWorld.cpp:122) | audio.json |
| fantassin_blade_catch | PARTIEL | objet kill_shards seulement | hero_skill.gd:170 |
| fantassin_blade_throw | PARTIEL | objets seulement (BSItemEffects.cpp:13) | hero_skill.gd:79 |
| fantassin_emprise_burst | MUET | kit réduit : pas d’ultime (BSMatchHeroRig.cpp, PressUltimate) | hero_ultimate.gd / hero_emprise.gd |
| fantassin_emprise_rip | MUET | kit réduit : pas d’ultime (BSMatchHeroRig.cpp, PressUltimate) | hero_ultimate.gd / hero_emprise.gd |
| fantassin_ult_release | MUET | kit réduit : pas d’ultime (BSMatchHeroRig.cpp, PressUltimate) | hero_ultimate.gd / hero_emprise.gd |
| fantassin_ult_windup | MUET | kit réduit : pas d’ultime (BSMatchHeroRig.cpp, PressUltimate) | hero_ultimate.gd / hero_emprise.gd |
| finisher | REPLI | son de repli si la fiche du héros n’a pas la clé | repli |
| fissureur_eruption | MUET | ennemi non porté (BSWaveWorld.cpp:122) | gameplay/enemies/fissureur.gd:255 |
| fuse_beep | ORPHELIN | aucun appel | aucun appel |
| imp_fissureur_claque | MUET | ennemi non porté (BSWaveWorld.cpp:122) | audio.json |
| imp_fissureur_masse | MUET | ennemi non porté (BSWaveWorld.cpp:122) | audio.json |
| impact_faille | PARTIEL | éclatement de l’Astrarique seulement | audio_service.gd _on_damage_taken |
| impact_feu | PARTIEL | dissolution seulement (presentation.json:381) | audio_service.gd _on_damage_taken |
| mc_gargouille_loop | MUET | boss_soundscape non porté | boss_soundscape.gd |
| pvp_breach_close | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_breach_open | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_defeat | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_draw | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_fanal_danger | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_fanal_destroyed | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_guide | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_lobby_fuse | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_lobby_horn | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_lobby_swap | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_miniboss_emerge | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_miniboss_warn | HORS MODE | PvP / coop non branché | voir Godot |
| pvp_send_in | HORS MODE | PvP / coop non branché | voir Godot |
| rec_etincelles | MUET | aucun appel | rouages_vivants.gd:297 |
| rec_moteur_loop | MUET | boss_soundscape non porté | boss_soundscape.gd |
| rec_scies_loop | PARTIEL | un seul bruit de scie, BSRecyclerShow.cpp:357 ; importé sans boucle | boss_soundscape.gd |
| reflect | PARTIEL | Fantassin et Demain-9 ; muet pour la Sévère | projectile.gd:169 |
| severe_coup | REPLI | son de repli si la fiche du héros n’a pas la clé | repli |
| soigneur_soin | MUET | ennemi non porté (BSWaveWorld.cpp:122) | gameplay/enemies/soigneur.gd:397 |
| team_signal | HORS MODE | PvP / coop non branché | voir Godot |
| telegraph | REPLI | les 4 ennemis et 4 boss ont chacun le leur | repli |
| telegraph_fissureur | MUET | ennemi non porté (BSWaveWorld.cpp:122) | audio.json |
| telegraph_soigneur | MUET | ennemi non porté (BSWaveWorld.cpp:122) | audio.json |
| telegraph_volant | MUET | ennemi non porté (BSWaveWorld.cpp:122) | audio.json |
| ultimate | REPLI | son de repli si la fiche du héros n’a pas la clé | repli |
| voc_astrarique | PARTIEL | avec la préparation seulement ; boss.vocal jamais appelé | boss_soundscape.gd:146 |
| voc_contremaitre | PARTIEL | avec la préparation seulement ; boss.vocal jamais appelé | boss_soundscape.gd:146 |
| voc_grand_recycleur | PARTIEL | avec la préparation seulement ; boss.vocal jamais appelé | boss_soundscape.gd:146 |
| voc_mere_crachat | PARTIEL | avec la préparation seulement ; boss.vocal jamais appelé | boss_soundscape.gd:146 |
| volant_impact | MUET | ennemi non porté (BSWaveWorld.cpp:122) | gameplay/enemies/volant.gd:482 |
| volant_pique | MUET | ennemi non porté (BSWaveWorld.cpp:122) | gameplay/enemies/volant.gd:375 |
| wall_slam | PARTIEL | fin de vague seulement (BSMatchDirector.cpp:322) ; enemy.wall_slam jamais appelé | enemy_base.gd:978 |

### Événements joués

| Événement | État | Unreal | Godot |
|---|---|---|---|
| amb_cour | JOUÉ | LoadMapAmbience | wave_manager.gd:206 |
| amb_fonderie | JOUÉ | LoadMapAmbience | wave_manager.gd:206 |
| amb_radome | JOUÉ | LoadMapAmbience | wave_manager.gd:206 |
| bos_astrarique_attack_alignment | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_attack_dial | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_attack_orbits | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_attack_pendulum | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_death | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_intro | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_phase | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_recover | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_stunned | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_windup_alignment | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_windup_dial | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_windup_orbits | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_astrarique_windup_pendulum | JOUÉ | BSAstrarique.cpp:98-192, 311 | boss_model.gd:392 |
| bos_contremaitre_intro | JOUÉ | arrivée, BSBossArrival.cpp | boss_model.gd:392 |
| bos_grand_recycleur_intro | JOUÉ | arrivée, BSBossArrival.cpp | boss_model.gd:392 |
| bos_mere_crachat_intro | JOUÉ | arrivée, BSBossArrival.cpp | boss_model.gd:392 |
| boss_charge_depart | JOUÉ | contremaitre.ram_start, BSContremaitre.cpp:617 | contremaitre.gd:544 |
| boss_corpse_fall | JOUÉ | Match/BSMatchDirector.cpp:366 | gameplay/bosses/boss_model.gd:578 |
| boss_corpse_rumble | JOUÉ | Match/BSMatchDirector.cpp:372 | gameplay/bosses/boss_model.gd:589 |
| boss_grappin_plante | JOUÉ | contremaitre.hook_planted, BSContremaitre.cpp:331 | contremaitre.gd:271 |
| boss_impact_astrarique | JOUÉ | BSAstrarique.cpp:117 | boss_impact_fx.gd:187 |
| boss_slam | JOUÉ | Presentation/BSBossArrival.cpp:284 | vfx/boss_shatter.gd:53 |
| boss_spawn | JOUÉ | boss.spawn, HandleBossSpawned | wave_manager.gd:1830 |
| boss_victory | JOUÉ | Match/BSMatchDirector.cpp:379 | gameplay/bosses/boss_model.gd:603 |
| breche_charge | JOUÉ | BSBrecheKit.cpp:1338 | hero_moves.gd:213 |
| breche_dash | JOUÉ | BSBrecheKit.cpp EmitSound | roster_kit.gd |
| breche_finisher | JOUÉ | BSBrecheKit.cpp EmitSound | roster_kit.gd |
| breche_garde | JOUÉ | Hero/Breche/BSBrecheKit.cpp:1080 | gameplay/player/roster_kit.gd:269 |
| breche_impact | JOUÉ | BSBrecheKit.cpp EmitSound | roster_kit.gd |
| breche_lance | JOUÉ | Hero/Breche/BSBrecheKit.cpp:727 | gameplay/player/roster_kit.gd:244 |
| breche_parade | JOUÉ | BSBrecheKit.cpp EmitSound | roster_kit.gd |
| breche_plunge | JOUÉ | BSBrecheKit.cpp EmitSound | roster_kit.gd |
| breche_shockwave | JOUÉ | Hero/Breche/BSBrecheKit.cpp:1309 | gameplay/player/roster_kit.gd:1222 |
| breche_skill_layer | JOUÉ | Hero/Breche/BSBrecheKit.cpp:1122 | gameplay/player/roster_kit.gd:245 |
| breche_swing | JOUÉ | BSBrecheKit.cpp EmitSound | roster_kit.gd |
| breche_thrust | JOUÉ | BSBrecheKit.cpp EmitSound | roster_kit.gd |
| breche_ult_release | JOUÉ | BSBrecheKit.cpp EmitSound | roster_kit.gd |
| breche_ult_windup | JOUÉ | BSBrecheKit.cpp EmitSound | roster_kit.gd |
| bulwark_pulse | JOUÉ | BSItemEffects.cpp | hero_items.gd:134 |
| card_hover | JOUÉ | BSOfferScreenWidget.cpp:204-260 et menus | levelup_ui.gd:579-1058 |
| card_pick | JOUÉ | BSOfferScreenWidget.cpp:204-260 et menus | levelup_ui.gd:579-1058 |
| coop_revive | JOUÉ | objets (vfx.json:70, 75) ; pas de coop | match_server.gd:667 |
| crachat_atterrissage | JOUÉ | Presentation/BSBossArrival.cpp:320 | vfx/boss_leap_arrival.gd:229 |
| crachat_chute | JOUÉ | Presentation/BSBossArrival.cpp:311 | vfx/boss_leap_arrival.gd:195 |
| crachat_saut | JOUÉ | Presentation/BSBossArrival.cpp:307 | vfx/boss_leap_arrival.gd:192 |
| crit | JOUÉ | hero.crit, BSMatchHeroRig.cpp:352 | audio_service.gd _on_combat |
| demain_charge | JOUÉ | ChargeFull, BSDemain9Kit.cpp:1125 | hero_moves.gd:213 |
| demain_dash | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_echo | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_finisher | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_impact | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_plunge | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_retour | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_saut | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_swing | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_thrust | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_ult_release | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| demain_ult_windup | JOUÉ | BSDemain9KitComponent.cpp SoundFor | roster_kit.gd / hero_moves.gd |
| enemy_die | JOUÉ | boss.death (boss sans mort propre), PollBosses | audio_service.gd _on_combat |
| enemy_faucheur_death | JOUÉ | enemy.death, BSAudioSubsystem.cpp HandleEnemyDied | audio_service.gd _on_combat |
| enemy_faucheur_voc | JOUÉ | enemy.windup, BSAudioSubsystem.cpp HandleEnemyPhase | enemy.gd:53 |
| enemy_petard_death | JOUÉ | enemy.death, BSAudioSubsystem.cpp HandleEnemyDied | audio_service.gd _on_combat |
| enemy_petard_voc | JOUÉ | enemy.windup, BSAudioSubsystem.cpp HandleEnemyPhase | enemy.gd:53 |
| enemy_tank_death | JOUÉ | enemy.death, BSAudioSubsystem.cpp HandleEnemyDied | audio_service.gd _on_combat |
| enemy_tank_voc | JOUÉ | enemy.windup, BSAudioSubsystem.cpp HandleEnemyPhase | enemy.gd:53 |
| enemy_tireur_death | JOUÉ | enemy.death, BSAudioSubsystem.cpp HandleEnemyDied | audio_service.gd _on_combat |
| enemy_tireur_shot | JOUÉ | enemy.shot, BSAudioSubsystem.cpp HandleActorSpawned | enemy_ranged.gd:109 |
| enemy_tireur_voc | JOUÉ | enemy.windup, BSAudioSubsystem.cpp HandleEnemyPhase | enemy.gd:53 |
| esquive_lue | JOUÉ | hero.read_dodge, BSMatchHeroRig.cpp:511 | hero_hurt.gd:57 |
| explosion | JOUÉ | BSEliteZone.cpp:157, objets | item_behaviors.gd:224 |
| faille_dechirure | JOUÉ | Presentation/BSBossArrival.cpp:356 | vfx/boss_rift_arrival.gd:221 |
| faille_fermeture | JOUÉ | Presentation/BSBossArrival.cpp:386 | vfx/boss_rift_arrival.gd:241 |
| faille_fissure | JOUÉ | Presentation/BSBossArrival.cpp:351 | vfx/boss_rift_arrival.gd:217 |
| faille_sortie | JOUÉ | Presentation/BSBossArrival.cpp:372 | vfx/boss_rift_arrival.gd:231 |
| fantassin_dash | JOUÉ | cue hero.*, BSAudioSubsystem.cpp HandleCombatEvent | hero_hit_present.gd:284, hero_rush.gd, hero_plunge.gd |
| fantassin_finisher | JOUÉ | cue hero.*, BSAudioSubsystem.cpp HandleCombatEvent | hero_hit_present.gd:284, hero_rush.gd, hero_plunge.gd |
| fantassin_impact | JOUÉ | hero.impact, HandleHitLanded | hero_attack.gd:391 |
| fantassin_plunge | JOUÉ | cue hero.*, BSAudioSubsystem.cpp HandleCombatEvent | hero_hit_present.gd:284, hero_rush.gd, hero_plunge.gd |
| fantassin_spin | JOUÉ | cue hero.*, BSAudioSubsystem.cpp HandleCombatEvent | hero_hit_present.gd:284, hero_rush.gd, hero_plunge.gd |
| fantassin_swing | JOUÉ | cue hero.*, BSAudioSubsystem.cpp HandleCombatEvent | hero_hit_present.gd:284, hero_rush.gd, hero_plunge.gd |
| fantassin_thrust | JOUÉ | cue hero.*, BSAudioSubsystem.cpp HandleCombatEvent | hero_hit_present.gd:284, hero_rush.gd, hero_plunge.gd |
| gate_announce | JOUÉ | match.gate_announce, BSMatchDirector.cpp:741 | wave_gate_marker.gd:184 |
| gate_open | JOUÉ | BSMatchDirector.cpp:740 | wave_gate_marker.gd:194 |
| gem | JOUÉ | pickup.gem, BSProgressionSubsystem.cpp:676 | xp_gem.gd:67 |
| hero_arrival | JOUÉ | hero.arrival, BSMatchDirector.cpp:233 | hero_entrance.gd:129 |
| hero_hover | JOUÉ | UI/Menus/BSMenuSubsystem.cpp:801 | ui/hero_card.gd:131 |
| hero_lock | JOUÉ | UI/Menus/BSMenuSubsystem.cpp:802 | ui/lobby_select_screen.gd:390 |
| hit | JOUÉ | tank.slam, BSEnemyTypes.cpp:70 | tank.gd:151 |
| hurt | JOUÉ | hero.hurt, BSMatchHeroRig.cpp:516 | hero_hurt.gd:348 |
| imp_astrarique | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_contremaitre | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_faucheur_claque | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_faucheur_masse | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_grand_recycleur | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_mere_crachat | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_petard_claque | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_petard_masse | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_tank_claque | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_tank_masse | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_tireur_claque | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| imp_tireur_masse | JOUÉ | ImpactLayers, BSMatchHeroRig.cpp PlayImpact et HandleHitLanded | audio_service.gd impact_layers |
| item_gain | JOUÉ | Match/BSMatchDirector.cpp:835 | gameplay/player/hero_items.gd:48 |
| item_gain_high | JOUÉ | Match/BSMatchDirector.cpp:837 | loot_items.json:1814 |
| level_up | JOUÉ | hero.level_up, BSProgressionSubsystem.cpp:206 | hero_progress.gd:83 |
| menu_mode_pick | JOUÉ | UI/Menus/BSMenuSubsystem.cpp:803 | ui/main_menu.gd:188 |
| offer_open | JOUÉ | BSOfferScreenWidget.cpp:204-260 et menus | levelup_ui.gd:579-1058 |
| petard_explosion | JOUÉ | petard.explode, BSEnemyTypes.cpp:159 | petard.gd:79 |
| porte_arrachee | JOUÉ | Presentation/BSBossArrival.cpp:244 | vfx/boss_door_arrival.gd:235 |
| porte_chute | JOUÉ | Presentation/BSBossArrival.cpp:269 | levels/recycler_scraps.gd:345 |
| porte_coup_1 | JOUÉ | BSBossArrival.cpp:255 | boss_door_arrival.gd:238 |
| porte_coup_2 | JOUÉ | BSBossArrival.cpp:255 | boss_door_arrival.gd:238 |
| porte_coup_3 | JOUÉ | BSBossArrival.cpp:255 | boss_door_arrival.gd:238 |
| porte_grincement | JOUÉ | Presentation/BSBossArrival.cpp:262 | vfx/boss_assemble_arrival.gd:349 |
| rarity_flash | JOUÉ | Match/BSMatchHeroRig.cpp:415 | ui/levelup_ui.gd:954 |
| rarity_flash_high | JOUÉ | BSOfferScreenWidget.cpp:204-260 et menus | levelup_ui.gd:579-1058 |
| recycleur_emboite | JOUÉ | Presentation/BSBossArrival.cpp:431 | vfx/boss_assemble_arrival.gd:371 |
| recycleur_envol | JOUÉ | Presentation/BSBossArrival.cpp:419 | vfx/boss_assemble_arrival.gd:361 |
| recycleur_vapeur | JOUÉ | Presentation/BSBossArrival.cpp:444 | vfx/boss_assemble_arrival.gd:381 |
| rift_close | JOUÉ | Match/BSMatchDirector.cpp:821 | net/replica_world.gd:674 |
| rift_enter | JOUÉ | Match/BSMatchDirector.cpp:816 | gameplay/events/rift_director.gd:106 |
| rift_open | JOUÉ | BSMatchDirector.cpp:805 | rift_director.gd:73 |
| severe_braise | JOUÉ | Hero/Severe/BSSevereKit.cpp:866 | gameplay/player/roster_kit.gd:278 |
| severe_charge | JOUÉ | BSSevereKit.cpp:971 | hero_moves.gd:213 |
| severe_couronne | JOUÉ | BSSevereKit.cpp:1148 | roster_kit.gd:502 |
| severe_envol | JOUÉ | Hero/Severe/BSSevereKit.cpp:826 | gameplay/player/player.gd:750 |
| severe_finisher | JOUÉ | BSSevereKit.cpp Sound(Config.Sounds.*) | roster_kit.gd / hero_moves.gd |
| severe_fireball | JOUÉ | Hero/Severe/BSSevereKit.cpp:1103 | gameplay/player/roster_kit.gd:279 |
| severe_glisse | JOUÉ | Hero/Severe/BSSevereKit.cpp:645 | gameplay/player/hero_rush.gd:46 |
| severe_impact | JOUÉ | BSSevereKit.cpp Sound(Config.Sounds.*) | roster_kit.gd / hero_moves.gd |
| severe_onde | JOUÉ | objets (vfx.json:64) | roster_kit.gd:463 |
| severe_outils | JOUÉ | Hero/Severe/BSSevereKit.cpp:884 | gameplay/player/roster_kit.gd:433 |
| severe_plunge | JOUÉ | BSSevereKit.cpp Sound(Config.Sounds.*) | roster_kit.gd / hero_moves.gd |
| severe_pose | JOUÉ | Hero/Severe/BSSevereKit.cpp:298 | gameplay/player/hero_tick.gd:185 |
| severe_swing | JOUÉ | BSSevereKit.cpp Sound(Config.Sounds.*) | roster_kit.gd / hero_moves.gd |
| severe_thrust | JOUÉ | BSSevereKit.cpp Sound(Config.Sounds.*) | roster_kit.gd / hero_moves.gd |
| severe_ult_release | JOUÉ | BSSevereKit.cpp Sound(Config.Sounds.*) | roster_kit.gd / hero_moves.gd |
| severe_ult_windup | JOUÉ | BSSevereKit.cpp Sound(Config.Sounds.*) | roster_kit.gd / hero_moves.gd |
| shield_block | JOUÉ | tank.shield_block, BSEnemyTypes.cpp:80 ; Brèche | tank.gd:167 |
| skill_hover | JOUÉ | UI/Menus/BSMenuSubsystem.cpp:798 | ui/hero_sheet_view.gd:220 |
| spawn_group | JOUÉ | match.group_spawn, BSMatchDirector.cpp:767 | arena_waves.json:111 |
| stage_start | JOUÉ | match.*, BSAudioSubsystem.cpp HandleMatchPhase | wave_manager.gd:811-813 |
| telegraph_astrarique | JOUÉ | boss.windup, BSAudioSubsystem.cpp PollBosses | boss_base.gd:259 |
| telegraph_contremaitre | JOUÉ | boss.windup, BSAudioSubsystem.cpp PollBosses | boss_base.gd:259 |
| telegraph_faucheur | JOUÉ | enemy.windup, BSAudioSubsystem.cpp HandleEnemyPhase | enemy.gd:53 |
| telegraph_grand_recycleur | JOUÉ | boss.windup, BSAudioSubsystem.cpp PollBosses | boss_base.gd:259 |
| telegraph_mere_crachat | JOUÉ | boss.windup, BSAudioSubsystem.cpp PollBosses | boss_base.gd:259 |
| telegraph_petard | JOUÉ | enemy.windup, BSAudioSubsystem.cpp HandleEnemyPhase | enemy.gd:53 |
| telegraph_tank | JOUÉ | enemy.windup, BSAudioSubsystem.cpp HandleEnemyPhase | enemy.gd:53 |
| telegraph_tireur | JOUÉ | enemy.windup, BSAudioSubsystem.cpp HandleEnemyPhase | enemy.gd:53 |
| transformation | JOUÉ | BSMatchDirector.cpp:829 | hero_items.gd:83 |
| victory | JOUÉ | BSEndStage.cpp:186 | hud.gd:818 |
| wave_start | JOUÉ | match.*, BSAudioSubsystem.cpp HandleMatchPhase | wave_manager.gd:811-813 |
