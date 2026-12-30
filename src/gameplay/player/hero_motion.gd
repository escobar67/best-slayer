extends RefCounted
## Pose et réglages du mouvement des héros (2026-12-30, présentation seule) : enchaînement par élan (`hero_inertia.gd`) et
## pieds plantés (`hero_feet.gd`), partagés par `hero_animator.gd` (Fantassin) et `roster_animator.gd` (roster).
## Réglages communs : `feedback.json > hero_motion` ; vitesse au sol du clip de course de chaque héros :
## `heroes/<id>.json > poses > kit > run_ground_mps`.
##   inertia = HeroMotion.install_inertia(skeleton, animation_player)
##   feet = HeroMotion.install_feet(skeleton, hero, flinch)
##   animation_player.speed_scale = HeroMotion.run_pace(feet, kit_cfg, speed, 7.0)

const GameData := preload("res://src/core/game_data.gd")
const HeroInertia := preload("res://src/gameplay/player/hero_inertia.gd")
const HeroFootsteps := preload("res://src/gameplay/player/hero_footsteps.gd")
const HeroFeet := preload("res://src/gameplay/player/hero_feet.gd")

## Outils de mesure et de capture seulement : vrai = rendu d'avant le 2026-12-30 (ni élan, ni pieds plantés).
static var bypass := false


## Bloc `feedback.json > hero_motion > key` (vide si les données ne sont pas chargées).
static func cfg(key: String) -> Dictionary:
	if bypass or GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	return (GameData.get_domain("feedback").get("hero_motion", {}) as Dictionary).get(key, {})


## Pose l'enchaînement par élan, premier modificateur du squelette. Null si le bloc `inertia` manque ou est coupé.
static func install_inertia(sk: Skeleton3D, player: AnimationPlayer) -> Node:
	var c := cfg("inertia")
	if sk == null or player == null or c.is_empty() or not bool(c.get("enabled", true)):
		return null
	var node := HeroInertia.new()
	node.name = "HeroInertia"
	sk.add_child(node)
	sk.move_child(node, 0)
	node.configure(c, player)
	return node


## Pose les pieds plantés juste après `after` (la réaction au coup), et leur bruit (`hero_footsteps.gd`). Null si le bloc `feet` manque ou est coupé.
static func install_feet(sk: Skeleton3D, hero: CharacterBody3D, after: Node = null) -> Node:
	var c := cfg("feet")
	if sk == null or hero == null or c.is_empty() or not bool(c.get("enabled", true)):
		return null
	var node := HeroFeet.new()
	node.name = "HeroFeet"
	sk.add_child(node)
	sk.move_child(node, after.get_index() + 1 if after != null else 0)
	node.configure(c, hero)
	var sound := cfg("footsteps")
	if not sound.is_empty() and bool(sound.get("enabled", true)):
		var steps := HeroFootsteps.new()
		steps.name = "HeroFootsteps"
		hero.add_child(steps)
		steps.setup(hero, node, sound)
	return node


## Vitesse de lecture de la course pour un héros qui va à `speed` m/s ; règle aussi la foulée de `feet`. Sans `feet` ou
## sans `run_ground_mps`, l'ancienne règle vaut : vitesse / `stride_ref`. `run_cadence` (kit du héros) presse ou calme ses
## pas (1,2 = un cinquième de pas en plus) ; la foulée se raccourcit d'autant, le pied ne glisse pas.
static func run_pace(feet: Node, kit_cfg: Dictionary, speed: float, stride_ref: float) -> float:
	var ground := float(kit_cfg.get("run_ground_mps", 0.0))
	if feet == null or ground <= 0.0:
		return clampf(speed / stride_ref, 0.55, 1.65)
	var c := cfg("feet")
	var g: Vector2 = HeroFeet.gait(speed, ground, float(c.get("cadence_share", 0.5)), float(c.get("stride_min", 0.8)),
		float(c.get("stride_max", 1.25)))
	var tempo := clampf(float(kit_cfg.get("run_cadence", 1.0)), 0.7, 1.4)
	feet.set("stride", g.y / tempo)
	return g.x * tempo
