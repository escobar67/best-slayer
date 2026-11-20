---
name: bs-savoir
description: "Références Godot 4.7 et gamedev (24 modules : GDScript, scènes, signaux, physique, shaders, audio, UI, multijoueur, tests headless, game feel, caméra, input, perf, IA, level design, assets, sauvegarde, roguelike). Ne PAS charger de façon autonome : chargé uniquement par bs-studio ou une équipe bs-team-* qui a besoin d'un savoir moteur."
user-invocable: true
---

# Best Slayer — Savoir moteur (Godot 4.7, GDScript)

Un seul skill listé pour 24 modules. Ce sont des fichiers `modules/<nom>/MODULE.md` lus à la demande, pas des skills : aucun déclenchement parasite, aucun coût tant qu'une équipe n'en a pas besoin.

## Règles
1. Le projet l'emporte : `docs/engine-reference/godot/`, ADR et GDD priment en cas de désaccord.
2. Lis **2 ou 3 modules maximum** pour la tâche, choisis dans la table ci-dessous ; ne lis pas l'index entier des modules.
3. Chaque module a des fichiers voisins (`references/`, `assets/`, `scripts/`) : ne les ouvre que si le module les cite.
4. Dans un module, `${CLAUDE_SKILL_DIR}` désigne `modules/<nom>/` (ex. `modules/create-game-assets/scripts/asset_report.py`), pas le dossier du hub.
5. Un module dit « Not for X » : c'est le signe qu'une équipe `bs-team-*` ou un autre module couvre X.

## Qui lit quoi
| Équipe ou porte | Modules |
|---|---|
| `bs-team-ennemi` | `godot-gdscript`, `ai-behavior-trees-utility-ai`, `godot-animation`, `godot-physics`, `roguelike` |
| `bs-team-boss` | `ai-behavior-trees-utility-ai`, `godot-animation`, `camera-systems`, `game-feel` |
| `bs-team-arene` | `godot-3d-essentials`, `level-design`, `godot-nodes-scenes`, `godot-physics`, `camera-systems` |
| `bs-team-asset` | `create-game-assets`, `godot-3d-essentials` |
| `bs-team-equilibrage` | `roguelike`, `godot-resources`, `godot-gdscript-headless-testing` |
| `bs-team-vfx` | `game-feel`, `shader-programming`, `godot-shaders`, `performance-optimization` |
| `bs-team-son` | `audio-design`, `godot-audio` |
| `bs-team-objet / augment / competence` | `godot-gdscript`, `godot-resources`, `godot-signals-groups`, `roguelike`, `input-systems`, `game-feel` |
| `bs-team-multijoueur` | `godot-multiplayer`, `godot-signals-groups`, `godot-gdscript-headless-testing` |
| `bs-team-interface` | `godot-ui-control`, `input-systems` |
| `bs-team-performance` | `performance-optimization`, `godot-3d-essentials` |
| `bs-team-economie-meta` | `save-systems`, `roguelike`, `godot-resources` |
| G2 Performance | `performance-optimization` |
| G4 Multijoueur | `godot-multiplayer` |
| G8 Validation | `godot-gdscript-headless-testing`, `godot-gdscript` |

## Modules
- `ai-behavior-trees-utility-ai` — Engine-neutral behavior tree and utility AI code for NPCs in any language: Blackboard, reactive composites, decora… (boss, ennemi)
- `audio-design` — Engine-neutral game audio technique: bus layout, volume sliders in decibels, loudness, ducking music under dialogu… (son)
- `camera-systems` — Builds and tunes game cameras, engine-neutral with Godot and Cinemachine 3 mappings: 2D follow with deadzone and l… (arene, boss)
- `create-game-assets` — Plans, generates or sources, and validates consistent game art: style guides, sprites, pixel art, tilesets, icons… (asset)
- `game-feel` — Adds engine-neutral juice to a working mechanic: trauma-based screen shake, hit-stop, eased tweens, squash and str… (boss, objet / augment / competence, vfx)
- `godot-3d-essentials` — Godot 4.7 3D scene setup: Camera3D, lights, WorldEnvironment (sky, ambient, tonemap, fog), StandardMaterial3D, Gri… (arene, asset, performance)
- `godot-animation` — Godot 4.7 animation APIs: AnimationPlayer, AnimationTree state machines, AnimatedSprite2D and create_tween() Tween… (boss, ennemi)
- `godot-audio` — Godot 4.7 audio APIs: AudioStreamPlayer 2D and 3D, the bus layout, AudioServer volume and mute, polyphony, looping… (son)
- `godot-gdscript` — GDScript 2.0 for Godot 4.7: static typing, @export and @onready, await and coroutines, and porting 3.x code. (G8 Validation, ennemi, objet / augment / competence)
- `godot-gdscript-headless-testing` — Runs Godot 4.7 GDScript tests with godot --headless and a SceneTree runner that exits non-zero on failure, so CI c… (G8 Validation, equilibrage, multijoueur)
- `godot-multiplayer` — Godot 4.7 high-level multiplayer: ENet host and join, @rpc with rpc_id(), MultiplayerSpawner and MultiplayerSynchr… (G4 Multijoueur, multijoueur)
- `godot-nodes-scenes` — Godot 4.7 scene-tree structure: reusable .tscn scenes, instantiate(), autoloads and a checker for broken res:// pa… (arene)
- `godot-physics` — Godot 4.7 physics API in 2D and 3D: body and Area types, collision_layer and mask bits, Area signals for hurtboxes… (arene, ennemi)
- `godot-resources` — Godot 4.7 data-driven design with custom Resources: class_name and @export fields, .tres files, shared references… (economie-meta, equilibrage, objet / augment / competence)
- `godot-shaders` — Godot 4.7 Shading Language syntax and pipeline: canvas_item, spatial and particle shaders, built-ins, ShaderMateri… (vfx)
- `godot-signals-groups` — Godot 4.7 signals and node groups: typed signals, connect() with Callables, one-shot and deferred connections, eve… (multijoueur, objet / augment / competence)
- `godot-ui-control` — Godot 4.7 Control-node API for menus and HUDs: anchors, Containers, Theme and StyleBox, focus neighbours and stret… (interface)
- `input-systems` — Engine-neutral input architecture with Godot InputMap code: named actions, stick deadzones, buffered presses and r… (interface, objet / augment / competence)
- `level-design` — Engine-neutral level design with Godot checks: player metrics from the real controller, key and ability gating wit… (arene)
- `performance-optimization` — Finds and fixes game frame-rate problems by measurement in Godot, Unity, Unreal or Roblox: CPU- vs GPU-bound, then… (G2 Performance, performance, vfx)
- `physics-tuning` — Engine-neutral physics tuning with Godot checks: fixed timestep and interpolation, CCD against tunnelling, damping… ()
- `roguelike` — Designs run-based roguelikes and roguelites in any engine: run structure, permadeath, meta-progression, seeded and… (economie-meta, ennemi, equilibrage, objet / augment / competence)
- `save-systems` — Engine-neutral save and load with Godot and Python code: what to serialize, slots and autosave, atomic writes and… (economie-meta)
- `shader-programming` — Engine-neutral shader technique in GLSL with HLSL equivalents: how dissolve, outline, fresnel rim and post effects… (vfx)

Source : github.com/gamedev-skills/awesome-gamedev-agent-skills (Apache-2.0).
