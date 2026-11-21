# Best Slayer — Master Architecture

## Document Status
- Version: 1
- Last Updated: 2026-11-08
- Engine: Godot 4.7 (installé 4.7.2), GDScript, Forward+, Jolt
- GDDs Covered: donnees-equilibrage, hasard-a-graine, controleur-du-heros, stats-et-modificateurs, combat-et-degats, gestion-de-partie, xp-et-niveaux, objets-et-raretes, profil-et-sauvegarde, heros-et-competences, ia-ennemie, vagues-et-apparitions, boss-scriptes, feedback-et-juice, hud-de-combat, ecran-d-amelioration, menus-et-hub, sons-et-musique
- ADRs Referenced: ADR-0001 à ADR-0012 (tous Accepted) ; ADR-0015 et ADR-0016 (réseau) Accepted le 2026-11-21
- TD-ARCHITECTURE: 2026-11-08 — skipped — lean mode
- LP-FEASIBILITY: 2026-11-08 — skipped — lean mode

## Engine Knowledge Gap Summary
Godot 4.7 est postérieur à la connaissance du modèle (≈ 4.3). Domaines concernés :
- **HIGH — Réseau** (ADR-0006) : `MultiplayerSynchronizer`, `MultiplayerSpawner`, RPC et `OfflineMultiplayerPeer` en 4.7 non décrits dans la référence locale. Prototype à 2 joueurs obligatoire avant l'Alpha.
- **MEDIUM — Physique** (ADR-0004, ADR-0012) : requêtes de forme sous Jolt en 4.7 ; Jolt par défaut depuis 4.6.
- **MEDIUM — Entrées** (ADR-0010) : en 4.7, souris et clavier ne rapportent plus `device == 0`.
- **MEDIUM — Fichiers** (ADR-0009) : comportement de `DirAccess.rename` sous Windows à vérifier.
- **LOW** : signaux, autoloads, `ConfigFile`, `RandomNumberGenerator` (avec vecteurs de test), Tweens, `AnimationPlayer`.

## System Layer Map

```
┌───────────────────────────────────────────────────────────────┐
│ PRESENTATION  Feedback & juice (24) · HUD (25) · Écran       │
│               d'amélioration (26) · Menus & hub (27) · Sons  │
│               & musique (28)                                  │
├───────────────────────────────────────────────────────────────┤
│ FEATURE       Héros & compétences (9) · IA ennemie (10) ·    │
│               Vagues (11) · Boss scriptés (12)                │
├───────────────────────────────────────────────────────────────┤
│ CORE          Stats & modificateurs (4) · Combat & dégâts (5)│
│               · Gestion de partie (6) · XP & niveaux (7) ·   │
│               Objets & raretés (8) · Profil & sauvegarde (21)│
├───────────────────────────────────────────────────────────────┤
│ FOUNDATION    Données (1) · Hasard à graine (2) · Contrôleur │
│               (3) · Entrées · Simulation à tick fixe et       │
│               réseau · Signaux et services · Budget de perf.  │
├───────────────────────────────────────────────────────────────┤
│ PLATFORM      Godot 4.7, Jolt, ENet, Windows/Steam            │
└───────────────────────────────────────────────────────────────┘
```

Hors périmètre du MVP (couches définies plus tard) : Boss adaptatifs (13), Mutateurs (14), Événements (15), Arène procédurale (16), Comeback (17), Méta-progression (18), Artisanat (19), Monnaies (20), Réseau (22), Objectifs PVP (23), PNJ (29), Emotes (30), Tutoriel (31), Sessions & classement (32).

## Module Ownership

### Foundation
| Module | Owns | Exposes | Consumes | Engine APIs |
|---|---|---|---|---|
| GameData (autoload) | Fichiers JSON, `data_version`, `content_hash` | `get_domain`, `get_state`, `validate` | `res://assets/data/` | `FileAccess`, `JSON`, `HashingContext` (LOW) |
| Rng (autoload) | Graine maître, flux nommés | `begin_match`, `stream`, `snapshot`, `cosmetic` | `HashingContext` | `RandomNumberGenerator` (MEDIUM) |
| LocalInput / InputRemapper | Actions, remappage | `InputFrame` par tick | `SettingsService` | `Input`, `InputMap` (MEDIUM) |
| MatchServer | Tick, phases, graine, héros, ennemis, mode | `set_paused`, `start`, `submit_input` | GameData, Rng | `SceneTree`, `OfflineMultiplayerPeer`, ENet (HIGH) |
| MatchContext (autoload) | Rien : vue en lecture | `heroes`, `living_heroes`, `enemies`, `tick` | MatchServer | — |
| Hero controller | État de mouvement du héros | `is_dashing`, `state`, signaux de mouvement | InputFrame, StatBlock | `CharacterBody3D`, `SpringArm3D` (LOW) |

### Core
| Module | Owns | Exposes | Consumes | Engine APIs |
|---|---|---|---|---|
| StatBlock | Stats finales, modificateurs | `add_modifier`, `get`, `get_breakdown`, `stat_changed` | GameData | `RefCounted` (LOW) |
| Combat (autoload sans état) | Ordre de résolution des dégâts | `apply(packet, target)`, signaux de combat | StatBlock, Rng (`combat`) | — |
| AttackRunner + HitRegistry | Phases d'attaque, touches déjà faites | `start(attack)`, requêtes de forme | Combat | `PhysicsDirectSpaceState3D`, `PhysicsShapeQueryParameters3D` (MEDIUM) |
| Progression + XpDistributor | XP, niveaux, gemmes | `add_xp`, `leveled_up` | Combat (`killed`), StatBlock | `Area3D`/distance (LOW) |
| OfferService + Inventory + ItemEffect | Offres, relances, objets possédés | `roll`, `reroll`, `choose`, `list` | Rng (`loot*`, `uniques`), StatBlock, Combat | — |
| ProfileService / SettingsService / SuspendService | Fichiers `user://` | `save`, `record_match`, `suspend`, `resume` | GameData, Rng, MatchServer | `FileAccess`, `DirAccess`, `ConfigFile` (MEDIUM) |

### Feature
| Module | Owns | Exposes | Consumes |
|---|---|---|---|
| HeroBase + composants de kit | Kit du héros, passif, ultime | `can_use`, `use`, signaux de kit | Contrôleur, StatBlock, Combat, `heroes/<id>.json` |
| EnemyBase / BossBase | Vie, états, mort des ennemis | `died(enemy, killer)`, `phase_changed` | AttackRunner, MatchContext, Rng (`enemy_ai`, `boss`) |
| WaveDirector + SpawnPlacer | Composition des vagues, placement | `start_wave`, `compose`, `enemy_spawned` | MatchServer, Rng (`waves`, `spawns`), GameData |

### Presentation
| Module | Owns | Exposes | Consumes |
|---|---|---|---|
| Feedback (autoload) | Effets visuels locaux | `hitstop`, `shake`, `number`, `flash` | Signaux de Combat, `feedback.json` |
| Audio (autoload) | Bus, voix, musique adaptative | `play`, `set_intensity`, `play_music` | Signaux de jeu, `audio.json` |
| CombatHUD, Écran d'amélioration, Menus/hub | Interface | — | MatchContext (héros local), OfferService, SettingsService |

### Dépendances
```
Presentation ──lit──> Feature ──utilise──> Core ──utilise──> Foundation
(signaux vers le haut ; appels vers le bas ; jamais de référence de Core vers Presentation)
MatchServer ─┬─> Combat ─> StatBlock ─> GameData
             ├─> WaveDirector ─> EnemyBase ─> AttackRunner ─> Combat
             └─> OfferService ─> Rng
```

## Data Flow

### 1. Chemin d'une image de simulation (60 Hz, `_physics_process`)
`LocalInput` → `InputFrame(tick)` → `MatchServer.submit_input` → contrôleurs des héros → `AttackRunner` (phase Active, requêtes de forme) → `Combat.apply` → `StatBlock` / vie → signaux (`hit_landed`, `damage_taken`, `killed`) → XP, Objets, Feedback, Audio, HUD. Synchrone dans le tick pour la simulation ; les signaux vers Feedback et Audio sont locaux et sans retour.

### 2. Événements
Chaque système possède ses signaux (ADR-0002). Combat émet, XP/Objets/Feedback/Audio/HUD écoutent. Le niveau ou la partie assemble les abonnements. Aucun bus global.

### 3. Sauvegarde et chargement
Fin de partie (`match_ended`) → `ProfileService.record_match` → `profile.json.tmp` → validation → rotation `.bak1-3` → renommage. Suspension (solo, entre deux vagues) → `SuspendService.suspend(snapshot)` incluant `Rng.snapshot()`. Reprise : lecture, effacement du fichier, restauration. Les options passent par `SettingsService`. Aucun thread séparé au MVP.

### 4. Ordre d'initialisation
1. `GameData` (charge et valide) → 2. `SettingsService` et `ProfileService` → 3. `Rng` → 4. `Feedback`, `Audio`, `Combat`, `MatchContext` → 5. scène titre/hub → 6. `MatchServer.start` (graine, mode, héros) → 7. `WaveDirector`.

### 5. Réseau (Alpha)
Client : `InputFrame` → serveur. Serveur : simulation, hasard, validations → état et événements horodatés → clients (prédiction du héros local, interpolation du reste). Seuls `data_version` et `content_hash` sont comparés à la connexion. Aucun thread dédié au MVP.

## API Boundaries

```gdscript
# Données (ADR-0001)
GameData.get_domain(name: String) -> Dictionary   # lecture seule
GameData.get_state() -> int                        # Ready | Degraded
GameData.data_version: int
GameData.content_hash: String

# Hasard (ADR-0007) — serveur uniquement
Rng.begin_match(master_seed: int) -> void
Rng.stream(name: StringName, slot: int = 0) -> GameRng
Rng.snapshot() -> Dictionary
Rng.cosmetic() -> RandomNumberGenerator

# Stats (ADR-0008)
StatBlock.add_modifier(stat: StringName, layer: StringName, value: float, source: StringName, duration_ticks: int = -1) -> void
StatBlock.remove_source(source: StringName) -> void
StatBlock.get(stat: StringName) -> float
signal stat_changed(stat: StringName, old_value: float, new_value: float)

# Combat (ADR-0004)
Combat.apply(packet: DamagePacket, target: Hurtbox) -> void
signal attack_started; signal hit_landed; signal damage_taken; signal crit
signal killed; signal interrupted; signal projectile_reflected

# Contrôleur (interface imposée par Combat)
hero.set_slowed(factor: float); hero.apply_stagger(duration_ticks: int)
hero.face_direction(dir: Vector3); hero.apply_knockback(velocity: Vector3)

# Partie (ADR-0011)
MatchServer.start(mode: MatchMode, heroes: Array, seed: int) -> void
MatchServer.set_paused(on: bool) -> void     # refusé hors solo
MatchContext.living_heroes() -> Array

# Objets (ADR-0006, ADR-0007)
OfferService.roll(slot: int) -> Offer
OfferService.reroll(slot: int) -> Offer
OfferService.choose(slot: int, offer_id: int, index: int) -> bool   # validé par le serveur

# Feedback (ADR-0005)
Feedback.hitstop(duration_ticks: int, nodes: Array) -> void
```
Invariants : un appelant n'écrit jamais dans les données renvoyées par `GameData` ; `Rng.stream` n'est appelé que sur le serveur ; `Combat.apply` ignore les cibles invulnérables ou alliées ; `Feedback` ne modifie jamais la simulation. Types moteur utilisés (`CharacterBody3D`, `RandomNumberGenerator`, `ConfigFile`, `PhysicsShapeQueryParameters3D`) : présents en 4.x, à revérifier en 4.7 pour la physique (ADR-0004).

## ADR Audit

| ADR | Engine Compat | Version | GDD Linkage | Conflits | Valid |
|---|---|---|---|---|---|
| ADR-0001 Données JSON | ✅ | ✅ 4.7 | ✅ | Aucun (nommage corrigé) | ✅ |
| ADR-0002 Signaux et services | ✅ | ✅ | ✅ | Aucun (`Combat`, `MatchContext` précisés) | ✅ |
| ADR-0003 Entités et composants | ✅ | ✅ | ✅ | Aucun | ✅ |
| ADR-0004 Détection des coups | ✅ | ✅ | ✅ | Aucun (contrat `Combat.apply`) | ⚠️ requêtes Jolt à vérifier |
| ADR-0005 Feedback local | ✅ | ✅ | ✅ | Aucun (ticks, plafond dans les données) | ✅ |
| ADR-0006 Tick fixe et serveur | ✅ | ✅ | ✅ | Budget réseau remplacé par ADR-0015/0016 (2026-11-21) | ✅ ENet 4.7.2 prototypé (`prototypes/reseau-2-instances/`) |
| ADR-0015 Réseau détaillé | ✅ | ✅ 4.7.2 | ✅ | Aucun | ⚠️ latence et pertes non mesurées |
| ADR-0016 Transport et plateforme | ✅ | ✅ 4.7.2 | ✅ | Aucun | ⚠️ GodotSteam v4.24 à essayer (App ID 480) |
| ADR-0007 Hasard à graine | ✅ | ✅ | ✅ | Aucun | ✅ vecteurs golden requis |
| ADR-0008 Stats et modificateurs | ✅ | ✅ | ✅ | Aucun | ✅ |
| ADR-0009 Sauvegarde | ✅ | ✅ | ✅ | Aucun | ⚠️ renommage Windows à vérifier |
| ADR-0010 Entrées | ✅ | ✅ | ✅ | Aucun | ⚠️ API d'entrées 4.7 |
| ADR-0011 Cycle de vie de la partie | ✅ | ✅ | ✅ | Aucun | ✅ |
| ADR-0012 Budget de performance | ✅ | ✅ | ✅ | Aucun | ⚠️ cibles à mesurer |

Couverture des exigences : 55 sur 72 (76 %) par des ADR Accepted ; voir `architecture-review-2026-11-08-b.md` et `requirements-traceability.md`.

## Required ADRs

**Avant le codage (Foundation et Core) :** aucun ADR bloquant ne manque.

**Avant le système concerné :**
- Architecture audio (bus, musique adaptative, priorités) avant l'épopée Sons.
- Interface et localisation (échelle d'interface, tables de traduction) avant l'épopée Menus.
- Réseau multijoueur détaillé (réplication, prédiction, réconciliation) avant l'Alpha, précédé d'un prototype à 2 joueurs.

**Peut attendre :** artisanat, méta-progression, boss adaptatifs, arène procédurale, mutateurs, événements, comeback, objectifs PVP, sessions et classement.

## Architecture Principles
1. **Le serveur fait autorité** : aucune décision de gameplay côté client, même en solo (serveur local).
2. **Tout en ticks** : la simulation tourne à 60 Hz fixe ; les durées sont des ticks.
3. **Tout est données** : aucune valeur d'équilibrage dans le code (`assets/data/`).
4. **Les systèmes possèdent leurs signaux** : couplage faible, pas de bus global, pas de joueur unique.
5. **Le feedback ne touche jamais la simulation** et le hasard de gameplay passe uniquement par des flux nommés.

## Open Questions
- Cibles de performance du budget (ADR-0012) : à confirmer à la première mesure à 60 ennemis.
- Comportement de `DirAccess.rename` sous Windows 4.7 (ADR-0009).
- API réseau 4.7 (`MultiplayerSynchronizer`, `OfflineMultiplayerPeer`) : prototype à 2 joueurs avant l'Alpha.
- Hub 3D dès le MVP ou menu 2D d'abord (GDD Menus, question 2).
- Victoire PVE par « boss final » : à confirmer en test de jeu.
