# D : les boss et leur mise en scène

Verdict : **fidèle pour les règles**. Attaques, phases, étourdissement, armure, adaptation, renforts et ondes des quatre boss tiennent, à une règle près : le choix de cible en coop.
8 écarts nouveaux : 0 P0, 1 P1, 5 P2, 2 P3. S'y ajoute E73 (`cmp-C-ennemis.md`), qui touche aussi les boss et n'est pas recompté.
Rien n'a été lancé dans Unreal. Les modules boss, crapaud, recycleur, astrarique, arrivee_boss et boss_adaptatif passent (66 tests) ; aucun ne voit ces écarts.

## Couverture

| Godot | Unreal | État |
|---|---|---|
| boss_base.gd | Bosses/BSBossBase, BSBossLogic | B29, E73 ; reste fidèle |
| boss_attack_selector, boss_phases, boss_stagger, boss_armor, boss_rules | Bosses/BSBossLogic | fidèle (minuteur de phase éteint : D-01 ; armure : D-12) |
| boss_adaptive, boss_observer | Bosses/BSBossAdaptive, BSBossObserver | fidèle (D-05) |
| contremaitre.gd | Bosses/BSContremaitre | B32 ; reste fidèle |
| mere_crachat.gd, boss_egg.gd, laser_lock.gd | Bosses/BSCrapaud, BSCrapaudEgg, BSCrapaudLogic | E73 (œufs) ; reste fidèle |
| grand_recycleur.gd | Bosses/BSRecycleur, BSRecycleurLogic, BSRecycleurProps | fidèle (D-16) |
| astrarique.gd, boss_guard.gd | Bosses/Astrarique/BSAstrarique, BSAstrariqueLogic, BSAstrariqueData | B30 ; règles fidèles (D-11, D-14) |
| boss_guard_shell.gd | Bosses/Astrarique/BSAstrariqueLogic (FBSAstrariqueShell) | logique fidèle, dessin non vérifié |
| wave_manager.gd (boss) | Match/BSMatchDirector, BSMatchDirectorBuild | E86, B31 ; reste fidèle |
| boss_door, leap, rift, assemble_arrival.gd, boss_arrival.gd | Presentation/BSBossArrival, BSBossStage | porte et saut comparés ligne par ligne, fidèles ; Faille, assemblage et sortie de terre lus côté Unreal seulement |
| camera/boss_focus.gd | Presentation/BSBossStage (TickCamera) | fidèle |
| boss_impact_fx.gd | Vfx/BSVfxWorld | B30 ; son et secousse fidèles pour les trois autres boss |
| boss_model.gd (_death_impact) | Match/BSMatchDirector (TickBossDeath) | B33 |
| boss_shatter.gd | Presentation/BSBossRemains | B35 ; reste lu côté Unreal seulement |
| boss_ragdoll.gd | aucun | déjà relevé (B19, B21) |
| boss_soundscape.gd | Audio/BSAudioSubsystem (TickPresence) | fidèle |
| hud_boss_bar.gd, hud_boss_show.gd | UI/BSCombatHudWidget, Match/BSMatchHud | B34 ; carte, bandes et éclat non comparés en détail |
| chaine_vivante, grappin_chaine, rouages_vivants, recycler_scraps | Animation, Presentation, BSRecyclerShow | non vérifié |

## Écarts

- [P1][certain] **B29 — En coop, le boss ne change jamais de cible** — il poursuit et vise le même héros jusqu'à ce que celui-ci tombe ; un coéquipier ne peut pas l'attirer en le frappant. Godot : `src/gameplay/enemies/enemy_base.gd:322` et `:398-404`, `target_selector.gd`, `bosses.json > targeting` (dégâts récents 10 m, demi-vie 4 s, marge 3 m, délai 3 s, cible tenue pendant préparation et coup). Unreal : `Private/Bosses/BSBossBase.cpp`, `StepBoss` (`if (!HasTarget()) AcquireTarget()`) et `AcquireTarget` (le plus proche). Correction attendue : réévaluer la cible hors préparation et coup avec les réglages `targeting`. Critère de réussite : à deux héros, celui qui frappe seul le boss pendant 4 s à distance égale devient sa cible, et elle ne change jamais pendant une préparation.
- [P2][certain] **E86 — Deuxième boss de mi-parcours : moitié moins d'XP** — il donne 40 XP au lieu de 80, donc moins de niveaux avant la fin. Godot : `src/gameplay/waves/wave_manager.gd:1707-1721`, `:1814` et `boss_base.gd:85` (XP × rang du boss). Unreal : `Private/Match/BSMatchDirector.cpp:1586-1592`, et `:1163` pour un jumeau, toujours `xp` seul. Correction attendue : multiplier par le rang du boss de mi-parcours. Critère de réussite : 40 XP au premier, 80 au second.
- [P2][certain] **B30 — Astrarique : un disque plein recouvre le Cadran, et la secousse compte deux fois** — à chaque détonation, débris et dalles jaillissent sur tout le disque de 14 m, y compris dans les quartiers sûrs ; la secousse est jusqu'à deux fois plus forte que réglée. Les sons, eux, ne sont pas doublés (`boss_own_sounds`). Godot : `src/gameplay/bosses/astrarique.gd` (`_detonate` : `BossImpactFx.sector` ; pendule et alignement : `feel` seul) et `src/vfx/boss_impact_fx.gd:201-202` (plancher, jamais une somme). Unreal : `Private/Bosses/Astrarique/BSAstrarique.cpp:106-130` (`BossImpact` puis `Shake`), `Private/Presentation/BSBossStage.cpp:875-882` (plancher puis ajout). Correction attendue : effet limité aux quartiers qui frappent, une seule secousse. Critère de réussite : rien ne jaillit dans un quartier sûr, et une détonation à bout portant donne la secousse `trauma` de `feedback.json > boss_impacts.attacks`, pas le double.
- [P2][certain] **B31 — Double Boss : le second arrive plus tard et sans entrée** — il surgit 1,2 s après la fin de l'entrée du premier, déjà vulnérable et prêt à attaquer ; Godot fait entrer les deux ensemble, invulnérables pendant leur entrée. Cela semble voulu (commentaire « L'entrée du premier garde la scène pour elle »), mais aucune décision ne le note. Godot : `wave_manager.gd:2023-2036`. Unreal : `Private/Match/BSMatchDirectorBuild.cpp:138-169`, `BSMatchDirector.cpp` (`SpawnBoss`, `Order.bTwin`). Correction attendue : l'inscrire dans DECISIONS.md, ou faire entrer les deux ensemble. Critère de réussite : décision écrite, ou deux entrées simultanées.
- [P2][certain] **B32 — Le Grappin s'arrête sur le décor** — se cacher derrière un pilier protège, alors que le couloir rouge annonce toujours toute la longueur ; dans Godot le crochet traverse. Cela semble voulu (commentaire dans le code), mais aucune décision ne le note. Godot : `src/gameplay/bosses/contremaitre.gd:254-272`. Unreal : `Private/Bosses/BSContremaitre.cpp:345-370`. Correction attendue : l'inscrire dans DECISIONS.md et couper le couloir annoncé au même obstacle, ou laisser passer le crochet. Critère de réussite : zone annoncée = zone qui frappe, derrière un pilier aussi.
- [P2][probable] **B33 — Chute du boss sans vague de poussière ni gerbe dorée** — les sons et les secousses y sont, mais rien ne court au sol à l'impact du corps et le carillon de victoire n'a pas son éclat doré. Godot : `src/gameplay/bosses/boss_model.gd:571-606`. Unreal : `Private/Match/BSMatchDirector.cpp:505-530` ne joue que son, secousse et vibration ; `dust_wave_m`, `dust_wave_s` et `reward_color` ne sont lus nulle part. Le Recycleur a son cratère et la Mère-Crachat sa flaque ; le Contremaître n'a rien. Correction attendue : poussière à chaque choc, vague au dernier, gerbe dorée avec le carillon. Critère de réussite : les trois se voient à la mort du Contremaître.
- [P3][certain] **B34 — Barre de l'Astrarique fermée trop discrète** — « PROTÉGÉE » s'écrit bien sous la jauge, mais la barre reste rouge : ni voile violet, ni hachures, ni « DÉGÂTS ×0,1 », ni « OUVERTE ! » quand elle s'ouvre. Godot : `src/ui/hud_boss_bar.gd:214-252` et `:286-317`. Unreal : `Private/Match/BSMatchHud.cpp:1159-1163`, `Private/UI/BSCombatHudWidget.cpp` (`PaintBossBar`, sans garde). Correction attendue : reprendre ces quatre signes. Critère de réussite : on voit sur la barre seule si elle est fermée ou ouverte.
- [P3][certain] **B35 — Mort de l'Astrarique : le son de Faille qui se referme manque** — seul le premier son de l'éclatement est joué. Godot : `src/vfx/boss_shatter.gd:325`, `bosses.json > astrarique > model > shatter > sound_2` (`rift_close`). Unreal : `sound_2` n'est lu nulle part (`BSAstrarique.cpp`, `Tick`). Correction attendue : jouer aussi `sound_2`. Critère de réussite : les deux sons s'entendent.

- [P3][probable] **B36 — Zones des boss sans limite de hauteur** — un héros très haut (Gravité Lunaire, grand bond) serait touché à tort. Godot : disques limités à 2,4 m (`hit_query.gd:79`). Unreal : hauteur ignorée (`Private/Bosses/BSBossBase.cpp:670-681`). Correction attendue : même limite. Critère de réussite : héros à 3 m de haut, aucun dégât d'un disque.

**Tranché par ce contrôle** : B31 et B32 suivent Godot (les deux boss entrent ensemble ; le crochet traverse le décor, l'annonce dit donc vrai).

## Déjà compté ailleurs

- **E73 vaut aussi pour les boss et les œufs** : la capsule du boss n'ignore les héros qu'à sa mort (`BSBossBase.cpp:545`) et pendant la Charge (`BSContremaitre.cpp:612`) ; l'œuf bloque (`BSCrapaudEgg.cpp:18`). Dans Godot le héros les traverse (`player.tscn:27`, scènes de boss en couche 4, `boss_egg.gd:33`). En corrigeant E73, traiter boss et œufs, mais garder les cubes du Recycleur solides.

## Clés JSON lues par Godot et absentes du code Unreal

Script : `cmpD/keys.py`. Il cherche le nom de la clé dans tout le code ; un nom employé ailleurs lui échappe donc.
- `bosses.json > targeting` (`damage_threat_bonus`, `damage_half_life`, `switch_margin`, `switch_cooldown`, `lock_states`) : B29.
- `feedback.json > boss_death` (`dust_wave_m`, `dust_wave_s`, `reward_color`) : B33. `fall_sound`, `rumble_sound` et `reward_sound` sont écrits en dur avec les mêmes valeurs.
- `hud.json > boss_bar` (`color_guard`, `color_guard_fill`, `guard_fade_s`, `guard_hatch_px`, `guard_open_flash_s`) : B34. `color_fill`, `color_fill_top`, `color_marker`, `color_trail` : la barre prend ses couleurs dans le code, valeurs non comparées.
- `model.shatter.sound_2` : B35.
- `model.ragdoll.*` : pas de chute physique, déjà relevé (B19, B21).
- `jet.beam.*`, `arrival.portal.*`, `arrival.door.*` (teintes), `rouages_vivants.stream.*`, `model.materials`, `glow_*` : aspect seulement, refait autrement côté Unreal ; non comparé.
- `chain` (attaque enchaînée, `boss_base.gd:421`) : Unreal ne la gère pas, mais aucun boss ne l'utilise. Sans effet aujourd'hui.

## Ce que couvre boss_golden

Règles communes (durées, recharges, phases, déséquilibre, sélecteur, armure) et fonctions pures. Il ne couvre ni le choix de cible, ni l'XP, ni les collisions, ni la mise en scène.

## Non vérifié

- Hauteur des zones : Godot limite les disques à 2,4 m de haut (`hit_query.gd:79`), Unreal ignore la hauteur (`BSBossBase.cpp:670-681`). Un héros très haut (Gravité Lunaire, grand bond) serait touché à tort ; hauteurs de saut non calculées.
- Effets dessinés : laser, coque, chaîne, scies, ferraille au sol.
- Tout ce qui se juge en jeu : rythme, cadrage, volume.
