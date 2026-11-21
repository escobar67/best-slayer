# Control Manifest

> **Engine**: Godot 4.7 (installé : 4.7.2)
> **Last Updated**: 2026-11-08
> **Manifest Version**: 2026-11-08
> **ADRs Covered**: ADR-0001 à ADR-0012 (12 Accepted)
> **Status**: Active — regenerate with `/create-control-manifest update` when ADRs change

`Manifest Version` is the date this manifest was generated. Stories embed it when
they are written, and `/story-readiness` compares a story's version with this one
to find stories written against old rules. It always equals `Last Updated`: the
same date, for different readers.

This manifest is a programmer's quick reference taken from the Accepted ADRs, the
technical preferences and the engine reference docs. For the reason behind a rule,
read its ADR.

---

## Foundation Layer Rules

*Applies to: données, événements et services, simulation et réseau, hasard*

### Required Patterns
- **Toute valeur d'équilibrage vit dans `assets/data/`** — source: ADR-0001
- **Chaque fichier de données déclare `schema_version` ; tout nouveau fichier est ajouté à `data_manifest.json`** — source: ADR-0001
- **Lire les données par `GameData.get_domain(name)` (lecture seule) ; `GameData.get_state()`, `data_version` et `content_hash` sont exposés par le même service** — source: ADR-0001
- **Chaque système possède ses signaux et les documente dans la section Interface de son GDD** — source: ADR-0002
- **Un nouvel événement transversal est un signal documenté dans le GDD de son émetteur ; les signaux portent des données, jamais des références à l'UI** — source: ADR-0002
- **Obtenir héros, ennemis, horloge et graine par `MatchContext` (façade en lecture seule du `MatchServer`)** — source: ADR-0002
- **Autoloads autorisés : `GameData`, `Rng`, `ProfileService`, `SettingsService`, `Feedback`, `Audio`, `Combat`, `MatchContext`** — source: ADR-0002
- **`MatchServer` est l'unique propriétaire de la graine, de l'horloge, des phases et des flux de hasard** — source: ADR-0002, ADR-0006
- **Toute logique de gameplay s'exécute dans `_physics_process` à 60 Hz ; les durées de gameplay sont exprimées en ticks** — source: ADR-0006
- **Tout code de gameplay fonctionne avec N héros** — source: ADR-0006
- **Le solo tourne via un `MatchServer` local (`OfflineMultiplayerPeer`), avec le même code que le multijoueur** — source: ADR-0006
- **Refuser la connexion si `data_version` ou `content_hash` diffèrent** — source: ADR-0001, ADR-0006
- **Obtenir le hasard par `Rng.stream(name, slot)` ; les noms de flux forment une liste fermée de constantes, un nouveau flux s'ajoute à la liste et au GDD Hasard** — source: ADR-0007
- **`Rng.stream` vérifie `multiplayer.is_server()` ; le hasard visuel ou sonore passe par `Rng.cosmetic()`** — source: ADR-0007
- **Sauvegarder et restaurer les flux avec `Rng.snapshot()` / `restore()`** — source: ADR-0007
- **La simulation lit uniquement des `InputFrame` (jamais `Input.*`) ; `LocalInput` produit un `InputFrame` par tick pour le héros local** — source: ADR-0010
- **Toute action est déclarée dans la carte d'entrées et dans l'ADR-0010 ; le remappage passe par `InputRemapper` et se persiste via `SettingsService`** — source: ADR-0010
- **Plafonds de contenu : 60 ennemis vivants, 2 000 appels de dessin, 48 voix audio ; budget d'image 16,6 ms (simulation 3,0 · physique 3,0 · rendu 7,0 · interface et feedback 1,0 · audio 0,5 · marge 2,1)** — source: ADR-0012
- **Mesurer à 60 ennemis avant chaque jalon ; tout nouvel effet récurrent déclare son coût estimé dans son GDD** — source: ADR-0012

### Forbidden Approaches
- **Never modifier un dictionnaire renvoyé par `GameData`** — source: ADR-0001
- **Never garder des valeurs d'équilibrage dans des `@export` ou en dur** — dispersé, non comparable entre client et serveur — source: ADR-0001
- **Never utiliser des ressources `.tres` pour l'équilibrage** — hachage, diff et validation plus lourds — source: ADR-0001
- **Never appeler `get_first_node_in_group("player")` dans le gameplay** — suppose un joueur unique — source: ADR-0002
- **Never créer un nouvel autoload sans ADR** — source: ADR-0002
- **Never utiliser un bus d'événements global (`EventBus`)** — couplage caché — source: ADR-0002
- **Never faire s'appeler directement des systèmes entre eux** — dépendances circulaires, multijoueur difficile — source: ADR-0002
- **Never mettre de la logique de gameplay dans `_process`** — source: ADR-0006
- **Never laisser un client tirer du hasard de gameplay ni valider une action** — source: ADR-0006
- **Never utiliser un verrouillage pair-à-pair (lockstep)** — déterminisme flottant et triche — source: ADR-0006
- **Never appeler `randf`, `randi`, `randf_range`, `randi_range`, `randomize`, `shuffle` ou `pick_random` dans le gameplay** — source: ADR-0007
- **Never utiliser un générateur global unique ni une graine de flux par simple addition** — décalages et corrélations — source: ADR-0007
- **Never appeler `Input.*` ni tester `event.device == 0` dans le code de simulation** — source: ADR-0010
- **Never dépasser 60 ennemis vivants ni réduire la fréquence de simulation pour tenir le budget** — source: ADR-0012

### Performance Guardrails
- **GameData** : chargement au démarrage uniquement, < 50 ms et < 2 Mo — source: ADR-0001
- **Réseau (coop à 4)** : < 40 ko/s descendants et < 6 ko/s montants par invité, envoi de l'hôte ≤ 60 % de son débit montant mesuré (mesuré : 22,95 ko/s à 20 Hz) — source: ADR-0015, ADR-0016 (remplace la cible de 64 kbit/s d'ADR-0006, 2026-11-21)
- **Rng** : coût négligeable (SHA-256 une fois par flux) — source: ADR-0007
- **Budget global** : 60 fps, répartition de l'image dans l'ADR-0012 (cibles à confirmer à la première mesure) ; mémoire provisoire 3 072 Mo RAM / 4 096 Mo VRAM — source: ADR-0012
### Engine API Constraints
- **ADR-0006 (risque HIGH)** : vérifier `MultiplayerSynchronizer`, `MultiplayerSpawner` et RPC en Godot 4.7 ; prototype à 2 joueurs avant l'Alpha — source: ADR-0006
- **ADR-0001** : vérifier que les `.json` sont inclus dans le filtre d'export — source: ADR-0001
- **ADR-0007** : rejouer les vecteurs de test (golden F1 et F3) à chaque montée de version du moteur — source: ADR-0007
- **ADR-0010 (risque MEDIUM)** : vérifier `InputMap` et le remappage à l'exécution en 4.7 avant d'implémenter — source: ADR-0010
---

## Core Layer Rules

*Applies to: entités de combat, détection des coups, résolution des dégâts*

### Required Patterns
- **Ennemis : `EnemyBase` (vie, recul, états, ciblage, mort) ; les types surchargent seulement `_choose_attack()` et `_move()`** — source: ADR-0003
- **Toute attaque est une ressource `EnemyAttack` jouée par `AttackRunner` et ses phases** — source: ADR-0003
- **Boss : `BossBase extends EnemyBase` + phases ; Héros : `HeroBase` = Contrôleur + composants `Health`, `Stats`, `AttackComponent`, `SkillComponent`, `UltimateComponent`, `PassiveComponent` configurés par `heroes/<id>.json`** — source: ADR-0003
- **Les affixes d'Élite sont des composants ajoutés à l'apparition** — source: ADR-0003
- **Profondeur d'héritage maximale : 2 niveaux sous la base ; les composants communiquent par les signaux de la base** — source: ADR-0003, ADR-0002
- **Détecter les coups par requêtes de forme (`PhysicsShapeQueryParameters3D` / `ShapeCast3D`) pendant la phase Active, dans `_physics_process`, sur la capsule de balayage du tick précédent au tick courant** — source: ADR-0004
- **Une attaque touche une cible au plus une fois (`HitRegistry` par attaque)** — source: ADR-0004
- **Résoudre les dégâts par `Combat.apply(packet: DamagePacket, target: Hurtbox)` ; les invulnérabilités sont vérifiées par Combat, pas par l'attaquant** — source: ADR-0004
- **Calques de collision : 1 monde, 2 héros, 3 ennemis, 4 projectiles ennemis, 5 projectiles de héros** — source: ADR-0004
- **Les valeurs viennent des données (ADR-0001)** — source: ADR-0003
- **Un `StatBlock` par combattant ; toute modification passe par `add_modifier(stat, couche, valeur, source, durée_en_ticks)` et se retire par `remove_source(source)`** — source: ADR-0008
- **Les stats appartiennent à un catalogue fermé (`assets/data/stats.json`) avec plafonds et planchers ; trois couches : plat, additif, multiplicatif** — source: ADR-0008
- **La couche multiplicative est réservée aux effets épiques, légendaires, Uniques, mutateurs et comeback** — source: ADR-0008
- **Lire une stat par `StatBlock.get_stat(stat)` ; réagir à `stat_changed` ; l'interface lit la décomposition par source** — source: ADR-0008
- **Profil, options et suspension : trois fichiers dans `user://` (`profile.json`, `settings.cfg`, `suspend.json`) via `ProfileService`, `SettingsService`, `SuspendService`** — source: ADR-0009
- **Écriture atomique : fichier `.tmp`, validation, rotation de 3 sauvegardes `.bak`, renommage ; migrations de schéma en chaîne au chargement** — source: ADR-0009
- **La suspension (solo, entre deux vagues) inclut `Rng.snapshot()` ; `suspend.json` est effacé avant la reprise** — source: ADR-0009, ADR-0007
- **`MatchServer` est l'unique propriétaire de l'état de partie ; `MatchContext` est une façade en lecture seule** — source: ADR-0011
- **Pause solo par `MatchServer.set_paused(on)` (`get_tree().paused`) ; tous les délais de partie sont en ticks et gelés par la pause ; l'interface en pause est en `PROCESS_MODE_ALWAYS`** — source: ADR-0011
- **`match_ended` est émis une seule fois ; quitter sans suspendre en solo = défaite enregistrée** — source: ADR-0011, ADR-0009

### Forbidden Approaches
- **Never réimplémenter la vie, le recul ou la mort dans un type d'ennemi** — source: ADR-0003
- **Never créer une classe par variation (`EliteFaucheur`…)** — explosion combinatoire avec les affixes — source: ADR-0003
- **Never construire les entités en ECS pur sans base** — trop abstrait pour le besoin — source: ADR-0003
- **Never détecter un coup par simple distance dans un script d'entité** — source: ADR-0004
- **Never utiliser des `Area3D` permanentes pour les coups** — signaux en retard d'une image, pas de balayage — source: ADR-0004
- **Never écrire une stat directement dans un héros ou un ennemi** — passer par `StatBlock` — source: ADR-0008
- **Never fournir un modificateur depuis la méta-progression** — source: ADR-0008
- **Never écrire le profil à chaque image ni écraser un profil d'un schéma plus récent** — source: ADR-0009
- **Never mettre en pause en multijoueur ni utiliser `Engine.time_scale = 0` pour la pause** — source: ADR-0011
- **Never créer un autoload `Match` distinct de `MatchServer`** — source: ADR-0011

### Performance Guardrails
- **Détection des coups** : cible < 0,5 ms par tick à 60 ennemis ; requêtes seulement en phase Active — source: ADR-0004
- **StatBlock** : recalcul seulement à la modification ; un petit dictionnaire par combattant — source: ADR-0008
- **Sauvegarde** : écriture ponctuelle < 50 ms, fichiers < 1 Mo — source: ADR-0009- **Entités** : quelques nœuds de plus par entité, négligeable à 60 ennemis — source: ADR-0003

### Engine API Constraints
- **ADR-0004** : vérifier le comportement des requêtes de forme sous Jolt en 4.7 (résultats identiques entre deux exécutions, coût à 60 ennemis) — source: ADR-0004
- **ADR-0009** : vérifier si `DirAccess.rename` remplace un fichier existant sous Windows en 4.7, sinon supprimer la cible juste avant ; test sur le PC cible — source: ADR-0009
- **ADR-0011** : vérifier que les nœuds d'interface en `PROCESS_MODE_ALWAYS` restent actifs en pause — source: ADR-0011
---

## Feature Layer Rules

*Applies to: IA ennemie, boss, héros, vagues*

### Required Patterns
- **Ajouter un type d'ennemi = une scène, un script court et une entrée de données** — source: ADR-0003
- **Les ennemis choisissent leur cible par `MatchContext.living_heroes()`, jamais par groupe global** — source: ADR-0002
- **Les valeurs de héros, d'ennemis, de vagues et de boss viennent de `assets/data/`** — source: ADR-0001
- **Les tirages des vagues, de l'IA et des boss utilisent les flux `waves`, `spawns`, `enemy_ai`, `boss`** — source: ADR-0007
- **La lame touche à l'aller et au retour : remettre le registre de touches à zéro au retour** — source: ADR-0004

### Forbidden Approaches
- **Never laisser un client décider d'un comportement de gameplay (IA, vagues, boss)** — source: ADR-0006
- **Never réimplémenter la vie, le recul ou la mort dans un boss** — source: ADR-0003

---

## Presentation Layer Rules

*Applies to: feedback visuel, juice, effets*

### Required Patterns
- **`Feedback` est un service purement visuel et local, abonné aux signaux de Combat** — source: ADR-0005
- **L'arrêt sur image fige l'affichage (animations, tweens, caméra) des nœuds concernés : `Feedback.hitstop(duration_ticks, nodes)`, durées fournies en ticks par Combat F9** — source: ADR-0005
- **Les arrêts se prolongent au plus long ; le plafond (120 ms par seconde) vit dans `feedback.json`** — source: ADR-0005
- **Toutes les valeurs d'effets viennent de `feedback.json`** — source: ADR-0005

### Forbidden Approaches
- **Never modifier `Engine.time_scale` en jeu** — seule exception : le ralenti cinématique de fin de partie, en solo hors ligne — source: ADR-0005
- **Never faire écrire `Feedback` dans l'état de la simulation** — source: ADR-0005
- **Never ralentir des entités dans la simulation pour simuler un arrêt sur image** — désynchronise — source: ADR-0005

---

## Global Rules (All Layers)

### Naming Conventions
| Element | Convention | Example | Source |
|---------|-----------|---------|--------|
| Classes | PascalCase | `PlayerController` | `naming.classes` in project.yaml |
| Variables | snake_case | `move_speed` | `naming.variables` in project.yaml |
| Signals/Events | snake_case, passé | `health_changed` | `naming.signals` in project.yaml |
| Files | snake_case | `player_controller.gd` | `naming.files` in project.yaml |
| Constants | SCREAMING_SNAKE | `MAX_HEALTH` | `naming.constants` in project.yaml |
| Scenes | snake_case | `player_controller.tscn` | `naming.scenes` in project.yaml |

### Performance Budgets
| Target | Value | Source |
|--------|-------|--------|
| Framerate | 60 fps | technical-preferences.md |
| Frame budget | 16,6 ms | technical-preferences.md |
| Draw calls | ≤ 2 000 par image | technical-preferences.md |
| Memory ceiling | 3 072 Mo RAM / 4 096 Mo VRAM (provisoire) | ADR-0012 |
| Audio | 48 voix, 4 instances par son | ADR-0012 |
| Ennemis vivants | ≤ 60 | ADR-0012 |

### Approved Libraries / Addons
- gdUnit4 — approved for tests (runner `GdUnitCmdTool.gd`) — source: technical-preferences.md (Testing)

### Forbidden APIs (Godot 4.7)
These APIs are deprecated or unverified for Godot 4.7:
- `yield()` → `await signal` — deprecated since 4.0
- `connect("signal", obj, "method")` (par chaîne) → `signal.connect(callable)` — since 4.0
- `instance()` / `PackedScene.instance()` → `instantiate()` — since 4.0
- `get_world()` → `get_world_3d()` — since 4.0
- `OS.get_ticks_msec()` → `Time.get_ticks_msec()` — since 4.0
- `duplicate()` sur des ressources imbriquées → `duplicate_deep()` — since 4.5
- `VisibilityNotifier3D` → `VisibleOnScreenNotifier3D` ; `Navigation3D` → `NavigationServer3D` — since 4.0
- `AnimationPlayer.method_call_mode` → `AnimationMixer.callback_mode_method` ; `AnimationPlayer.playback_active` → `AnimationMixer.active` — since 4.3
- `event.device == 0` pour détecter souris ou clavier → `event is InputEventMouse` / `InputEventKey` — since 4.7
- Chemins `$NodePath` dans `_process()` → `@onready var` ; `Array` / `Dictionary` non typés → types explicites
- GodotPhysics3D pour de nouveaux réglages → Jolt (déjà configuré)
- Source: `docs/engine-reference/godot/deprecated-apis.md`

### Forbidden Patterns (technical-preferences)
- Aucun configuré à ce jour.

### Cross-Cutting Constraints
- Le serveur fait autorité : aucune décision de gameplay côté client — source: ADR-0006
- Simulation en ticks à 60 Hz, N héros partout, données et hasard identiques client/serveur — source: ADR-0001, ADR-0006, ADR-0007
- Le feedback ne touche jamais la simulation — source: ADR-0005
- Un seul propriétaire par état : stats (`StatBlock`), partie (`MatchServer`), profil (`ProfileService`) — source: ADR-0008, ADR-0011, ADR-0009
