extends GdUnitTestSuite
## Arène générée dans la scène de jeu (GDD Arène procédurale) : le serveur tire le plan à la graine, la scène en
## construit les collisions et le décor, les apparitions et la réapparition restent sur le sol libre, les ennemis
## contournent les obstacles. L'arène d'origine reste intacte quand le générateur est coupé.

const Rng := preload("res://src/core/rng.gd")
const ArenaLayout := preload("res://src/gameplay/arena/arena_layout.gd")
const ArenaBuilder := preload("res://src/levels/arena/arena_builder.gd")

const SEED := 20261113
const ENEMY := "res://src/gameplay/enemies/enemy.tscn"

var arena: Node
var server: Node
var waves: Node
var player: Node3D


func _open(spec: String, seed_value := SEED) -> void:
	MatchSettings.arena = spec
	MatchSettings.seed = seed_value
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	for i in 4:
		await get_tree().physics_frame
	await get_tree().process_frame
	server = arena.get_node("MatchServer")
	waves = arena.get_node("WaveManager")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	MatchSettings.arena = "off"
	MatchSettings.seed = 0
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_legacy_arena_is_untouched_when_generator_is_off() -> void:
	await _open("off")
	assert_object(server.get("arena_layout")).is_null()
	assert_object(arena.get_node_or_null(ArenaBuilder.ROOT_NAME)).is_null()
	assert_object(arena.get_node_or_null("Block1")).is_not_null()


func test_same_seed_builds_the_same_arena_with_its_collisions() -> void:
	await _open("auto")
	var layout: ArenaLayout = server.get("arena_layout")
	assert_object(layout).is_not_null()
	var digest := layout.digest()
	var built := arena.get_node_or_null(ArenaBuilder.ROOT_NAME)
	assert_object(built).is_not_null()
	var expected := layout.obstacles.size() + layout.wall_rects().size() + layout.wall_wedges().size()
	assert_int(built.get_node("Collisions").get_child_count()).is_equal(expected)
	assert_object(arena.get_node_or_null("Block1")).is_null()
	arena.queue_free()
	await get_tree().process_frame
	await _open("auto")
	assert_str((server.get("arena_layout") as ArenaLayout).digest()).is_equal(digest)


func test_every_biome_builds_and_keeps_the_hero_start_clear() -> void:
	for biome: String in ArenaBuilder.THEMES:
		await _open(biome)
		var layout: ArenaLayout = server.get("arena_layout")
		assert_str(layout.biome).is_equal(biome)
		assert_object(arena.get_node_or_null(ArenaBuilder.ROOT_NAME + "/Decor")).is_not_null()
		assert_bool(layout.is_floor_at(player.global_position)).is_true()
		arena.queue_free()
		await get_tree().process_frame


func test_spawns_and_respawn_point_stay_on_free_floor() -> void:
	await _open(",octogone,quinconce")
	var layout: ArenaLayout = server.get("arena_layout")
	for k in 40:
		var pos: Vector3 = waves.call("_pick_spawn_position")
		assert_bool(layout.is_floor_at(pos)).override_failure_message("apparition hors du sol en %s" % pos).is_true()
	assert_bool(layout.is_floor_at(server.call("safe_point"))).is_true()


func test_enemy_walks_around_an_obstacle_to_reach_the_hero() -> void:
	await _open(",carre,croix")
	waves.set_physics_process(false)
	var layout: ArenaLayout = server.get("arena_layout")
	var wall: Dictionary = layout.obstacles[0]
	var centre := layout.obstacle_center(wall)
	# l'ennemi part derrière l'obstacle, dans l'axe du héros
	var away := Vector3(centre.x, 0.0, centre.z).normalized()
	var enemy := (load(ENEMY) as PackedScene).instantiate() as Node3D
	arena.add_child(enemy)
	enemy.global_position = centre + away * 5.0 + Vector3.UP * 0.3
	var start := enemy.global_position.distance_to(player.global_position)
	for i in 480:
		await get_tree().physics_frame
		if not is_instance_valid(enemy) or enemy.global_position.distance_to(player.global_position) < 3.0:
			break
	assert_bool(is_instance_valid(enemy)).is_true()
	assert_float(enemy.global_position.distance_to(player.global_position)).is_less(minf(start - 4.0, 4.0))
