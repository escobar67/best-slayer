# Comparaison G — Arènes, hub, tutoriel, entraînement

## Verdict

Bloc **fidèle dans l'ensemble** : dimensions, collisions, portes, relief, objets du hub, dix étapes du tutoriel et options de l'Entraînement concordent.
**7 écarts : 0 P0, 0 P1, 3 P2, 4 P3.** Aucun ne bloque une partie, le tutoriel ou une séance.
Le plus utile à corriger : T11 (bord d'arène des boss à l'Entraînement). Lecture de code et tests hors moteur ; rien n'a été vu en jeu.

## Couverture

Chemins Unreal : `Source/BestSlayer/`. Godot : `src/` sauf mention.

| Fichier Godot | Où en Unreal | État |
|---|---|---|
| `core/map_catalog.gd`, `assets/data/arena_maps.json` | `Private/Arena/BSArenaStage.cpp`, `Private/Match/BSMatchDirector.cpp`, `BSMatchRun.cpp` | fidèle en partie ; écart T11 à l'Entraînement |
| `levels/fonderie/fonderie_terrain.gd`, `fonderie_islands.gd`, `fonderie_arena.tscn`, `arena_fonderie.json` | `Private/Arena/BSArenaLayout.cpp`, `BSArenaActor.cpp` | collisions, portes, porte du boss fidèles ; écarts R66, R67 |
| `levels/radome/radome_layout.gd`, `radome_terrain.gd`, `radome_arena.tscn`, `arena_radome.json` | `Private/Arena/Radome/` | fidèle ; écart R68 |
| `levels/arena/arena_layout.gd`, `arena_terrain.gd`, `arena_cour.gd`, `arena_layout.json` (Cour, nuit et jour) | `Private/Arena/Cour/` | fidèle (dalle absente sous le relief : A-04) |
| `levels/astres_morts/` (observatoire) | `Private/Arena/Cour/BSCourLayout.cpp`, `BSCourDecor.cpp` | collisions fidèles ; absent de l'accueil : E70 déjà ouvert, adresse seule (A-01) |
| `levels/fonderie/fonderie_test.gd`, `radome/radome_test.gd`, `arena/*_local_test.*` | aucun | scènes d'essai, hors sujet |
| `levels/wave_gate_portal.gd` | aucun | sans effet : `gate_portals.enabled` est faux partout |
| `levels/wave_gate_slab.gd` | `BSRadomeLayout.cpp:489`, `BSCourLayout.cpp:695` | écart R67 (Fonderie) |
| `levels/forge_door.gd` | `Private/Arena/BSArenaStage.cpp:156` et mise en scène du boss | fidèle |
| `levels/recycler_scraps.gd` | `Private/Presentation/BSRecyclerScraps.cpp`, `BSBossStage.cpp` | fidèle en partie ; écart T12 à l'Entraînement |
| Réapparition du héros (`match_server.gd`) | `Private/Match/BSMatchRules.cpp:155-210` | fidèle (acide : voir E3) |
| Aspect : `*_decor.gd`, `*_look.gd`, `arena_atmosphere.gd`, `arena_grade.gd`, `pbr_floor.gd`, `neon_night.gd`, etc. | `Arena/` | aspect non jugé (consigne) ; collisions du décor vérifiées |
| `levels/hub/hub.gd`, `hub_station.gd`, `hub_decor.gd` | `Private/UI/Menus/BSMenuHubActor.cpp`, `BSMenuHub.cpp`, `BSMenuSubsystem.cpp` | fidèle ; différences voulues HF-1 à HF-25 |
| `levels/hub/training_dummy.gd` | `BSMenuHub`, `Private/Hub/BSHubMoves.cpp`, `BSHubPractice.cpp`, `BSHubComboCue.cpp` | fidèle au hub ; écart T13 au tutoriel |
| `levels/tutorial/tutorial.gd`, `tutorial_model.gd`, `tutorial.json` | `Private/Tutorial/BSTutorialModel.cpp`, `BSTutorialStage.cpp`, `BSTutorialScreens.cpp` | étapes et seuils fidèles ; différences voulues T-01 à T-30 ; écarts S42, T13 |
| `gameplay/match/practice_rules.gd`, `practice_panel.gd`, entraînement de `wave_manager.gd` | `BSPracticeRules.cpp`, `BSPracticeScreens.cpp`, `BSPracticeStage.cpp` | options fidèles ; absent de la version publiée : T-10 ; écarts T11, T12 |
| Ambiance et écho (`wave_manager.gd:203-207`) | `Private/Audio/BSAudioSubsystem.cpp` | fidèle en partie et à l'Entraînement ; écart S42 au tutoriel |
| `levels/pvp/`, `levels/proto_portails/` | — | hors consigne |

Vérifié sans écart, entre autres : hub 30 × 20 m, départ à (0, 6), rayon d'interaction 2,2 m, 8 + 16 objectifs, vague d'essai (1,8 s, 0,85 s, 2,6 s ; 4 m ; 8 dégâts) ; tutoriel : 10 étapes, cartes par rareté, Faille ; Entraînement : 4 boss, Ctrl 1 à 4, F1, vider, invincible, recharges × 0,3, dégâts 1 / 3 / 10, niveau +1, dégâts par seconde sur 5 s, retour en 1,6 s avec 2 s de protection, rien d'écrit au profil.

## Écarts

- [P2][certain] **T11 — Entraînement : les boss croient l'arène large de 30 m sur toutes les cartes** — dans la Fonderie et le Radôme, la chute de la presse du Contremaître et les crachats et œufs de Mère-Crachat peuvent être visés au-delà de la limite de la carte. On s'entraîne donc contre un boss qui ne se place pas comme en partie. La ferraille du Recycleur prend aussi ce bord. Godot : `src/gameplay/waves/wave_manager.gd:1817` et `1947-1948` (20 m Radôme, `assets/data/arena_maps.json:65` ; 24 m Fonderie, ligne 94 ; 30 m Cour), lu par `contremaitre.gd:499, 614`, `mere_crachat.gd:82`, `grand_recycleur.gd:72, 323, 379, 397`. Unreal : `Private/Tutorial/BSPracticeStage.cpp:52` (`ArenaHalfM = 30.f`), utilisé lignes 227, 353, 426, 527 ; lu par `BSContremaitre.cpp:280, 578, 723`, `BSCrapaud.cpp:289, 577`. La partie est juste (`BSMatchDirector.cpp:1084`). Correction attendue : prendre `boss_arena_edge` de la carte choisie, comme en partie. Critère de réussite : à l'Entraînement, `ArenaHalfSizeM` vaut 24 en Fonderie, 20 au Radôme, 30 dans la Cour ; héros collé au muret, aucune zone de la presse n'est centrée à plus de 19,5 m de l'axe en Fonderie (24 moins le rayon de 4,5).
- [P2][certain] **R66 — Fonderie : le héros commence au centre de la cour** — il est au milieu des points d'apparition, au lieu d'avoir la cour et la porte de forge devant lui. Vaut en partie et à l'Entraînement. Godot : `src/levels/fonderie/fonderie_arena.tscn:10-11` (0 ; 0,1 ; 9), soit 9 m au sud. Unreal : `Public/Arena/BSArenaLayout.h:105-106` (`HeroStart` à zéro, jamais rempli), lu par `Private/Arena/BSArenaActor.cpp:1122-1126`. Aucune décision ne le demande. Correction attendue : départ à (0, 9) en mètres Godot, soit X = −900 cm, Y = 0, face au nord ; adapter `BSArenaTest.cpp:141, 169, 182`, qui supposent le centre. Critère de réussite : au lancement en Fonderie, le héros est à 9 m au sud du centre, libre de tout obstacle, face à la porte.
- [P2][certain] **S42 — Le tutoriel joue l'ambiance et l'écho de l'arène chargée dessous** — on apprend dans le hub avec le bruit de fond et la réverbération de la Fonderie. S27 a corrigé ce défaut pour le hub seul. Godot : `src/gameplay/waves/wave_manager.gd:203-207` est le seul endroit qui lance ambiance et écho ; le tutoriel n'a pas de WaveManager, donc ni l'un ni l'autre. Unreal : `Private/Audio/BSAudioSubsystem.cpp:155` ne reconnaît que `ABSMenuHubGameMode` ; pour `ABSTutorialGameMode`, `SoundArena()` (ligne 461) passe le filtre de `BSAudioRules.cpp:228-230`. Correction attendue : traiter le mode tutoriel comme le hub (pas d'écho d'arène ; ambiance du hub selon HF-16). Critère de réussite : au tutoriel, aucune ambiance `amb_*` de la carte chargée et aucun écho d'arène ; à l'Entraînement, rien ne change.
- [P3][certain] **R67 — Fonderie : pas de dalle gravée aux points de porte** — rien au sol ne montre d'avance d'où viennent les ennemis ; le Radôme et la Cour ont ces repères. Godot : `src/gameplay/waves/wave_manager.gd:1490-1505`, `assets/data/arena_waves.json:136` (`gate_slabs` actif, au-delà de 18 m ; la Fonderie ne le change pas). Unreal : `gate_slabs` lu seulement par `BSRadomeLayout.cpp:489-492` et `BSCourLayout.cpp:695-700` ; la Fonderie n'a que des flèches d'éditeur (`BSArenaActor.cpp:1088-1111`). A-04 et A-27 ne couvrent pas ce cas. Correction attendue : poser les 8 dalles (3,2 × 1,6 m, 6 cm) aux points de porte extérieurs, ou noter une décision qui les retire. Critère de réussite : 8 dalles visibles en Fonderie, tournées vers le centre, sans gêner la marche.
- [P3][certain] **R68 — Radôme en solo : départ décalé de 2,5 m** — le héros n'est pas dans l'axe du dôme. Godot : `src/levels/radome/radome_arena.tscn:10-11` (0 ; 0,1 ; 9) ; `hero_spawns` ne sert qu'à la scène d'essai. Unreal : `Private/Arena/Radome/BSRadomeArenaActor.cpp:523-526` prend `hero_spawns[0]` = (−2,5 ; 9). Correction attendue : (0, 9) pour le premier héros seul. Critère de réussite : départ en Y = 0, X = −900 cm.
- [P3][certain] **T12 — Entraînement : les épaves du Recycleur ne sont pas là dès le début** — elles n'arrivent qu'avec le Grand Recycleur et partent quand on vide l'arène ; Godot les pose pour toute la séance, comme obstacles. Godot : `src/levels/recycler_scraps.gd:46-47` et `wave_manager.gd:1743-1757`. Unreal : `Private/Presentation/BSBossStage.cpp:231-236`, balayage dans `Private/Tutorial/BSPracticeStage.cpp:266`. Correction attendue : les poser à l'ouverture et les garder, ou noter la différence comme voulue (une arène vide se défend aussi). Critère de réussite : épaves présentes avant tout boss et encore là après « vider », ou décision écrite.
- [P3][certain] **T13 — Tutoriel : le mannequin ne nomme pas les enchaînements** — il affiche « Percée » ou « Finisher » au lieu de « Reprise de percée », « Finisher de plongée », « Tranche de rappel », « Percée de rappel ». Le hub Unreal, lui, les nomme. Godot : `src/levels/hub/training_dummy.gd:108-114`. Unreal : `Private/Tutorial/BSTutorialStage.cpp:339-353` (nom tiré de l'étiquette brute), sans `FBSHubMoves` (`Private/Hub/BSHubMoves.cpp:3`, utilisé par le seul `BSMenuSubsystem.cpp:1126`). Correction attendue : passer le coup par `FBSHubMoves`. Critère de réussite : même coup, même nom au hub et au tutoriel.

## Clés JSON lues par Godot et ignorées par Unreal

Recherche automatique du nom de chaque clé dans tout le code Unreal, puis lecture des clés de jeu. Une clé dont le nom existe ailleurs peut échapper à cette recherche.

| Clé | Effet |
|---|---|
| `arena_maps.json > boss_arena_edge` | ignorée à l'Entraînement seulement : T11 |
| `arena_waves.json > gate_slabs.*` | ignorée en Fonderie seulement : R67 |
| `arena_maps.json > respawn_probe` | aucun : Unreal vérifie toujours que le point de retour est libre |
| `arena_maps.json` et `arena_waves.json > gate_portals.*` | aucun : portails coupés partout |
| `arena_maps.json > ui_line` | la couleur des filets du HUD ne suit pas la carte ; aspect d'interface, signalé sans numéro |
| `arena_waves.json > coop_hero_spawn_radius`, `coop_hero_spawn_min_spacing` | réseau : non jugé |
| `arena_waves.json > solo_respawns`, `rift.reward_label` | règles de partie, bloc E : non jugé ici |
| `arena_maps.json > reflection_probe.*` ; matières, brume, ciel et lueurs de `arena_layout`, `arena_radome`, `arena_fonderie` ; `gates.look`, `rift.look` | aspect seulement, non jugé |
| `tutorial.json` | aucune clé lue par Godot n'est absente du code Unreal |

## Non vérifié

- Rien n'a été lancé dans Unreal : placement réel, sons entendus, lisibilité et passage du héros entre les obstacles restent à voir en jeu.
- Lumière du tutoriel : `ABSHubNight::Raise` n'est appelé que par le mode du hub (`BSMenuHubActor.cpp:597`), pas par `ABSTutorialGameMode::StartPlay` (`BSTutorialStage.cpp:856`). HF-17 ne parle que du hub. Le tutoriel garderait donc la lumière de la carte chargée ; c'est de l'aspect, à regarder en jeu.
- Observatoire lancé par adresse comme une partie : `arena_maps.json` n'a pas d'entrée `astres_morts`, donc les limites de base (27 et 30 m) s'appliquent avec des murs à 24 m. Hors des menus, non compté.
- Départs à plusieurs et Débordement : hors consigne.
- Tests hors moteur passés : fonderie 4/4, radome 18/18, cour 13/13, tutoriel 9/9, hub_forge 19/19. Ils ne couvrent aucun des sept écarts, et ceux de la Fonderie supposent même le départ au centre (R66).
