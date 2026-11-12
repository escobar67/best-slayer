extends GdUnitTestSuite
## Story mutateurs-de-partie/story-002 — les mutateurs agissent dans la vraie partie : héros au début,
## ennemis à l'apparition (GDD Mutateurs de partie R4, R5).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node
var server: Node
var waves: Node
var player: Node3D


func _open(mutators: String, seed_value: int = 0) -> void:
	MatchSettings.mutators = mutators
	MatchSettings.seed = seed_value
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")
	waves = arena.get_node("WaveManager")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	MatchSettings.mutators = "off"
	MatchSettings.seed = 0
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _spawn(type: String) -> Node3D:
	waves.call("_spawn_enemy", {"type": type, "elite": false, "affix": ""}, Vector3(12.0, 0.0, 12.0))
	await get_tree().physics_frame
	var list := get_tree().get_nodes_in_group("enemy")
	return list[list.size() - 1] as Node3D


func test_no_mutator_when_off() -> void:
	await _open("off")
	assert_array(server.mutators.ids).is_empty()
	assert_float(player.call("stat", "gravity_mult")).is_equal(1.0)


func test_auto_draws_at_least_one_mutator_in_complete_mode() -> void:
	await _open("auto", 4242)
	assert_int(server.mutators.ids.size()).is_between(1, 2)


func test_same_seed_draws_same_mutators_in_match() -> void:  # CA-01, dans la partie
	await _open("auto", 987654)
	var first: Array = server.mutators.ids.duplicate()
	arena.queue_free()
	await get_tree().process_frame
	await _open("auto", 987654)
	assert_array(server.mutators.ids).is_equal(first)


func test_lunar_gravity_applies_to_hero_at_start() -> void:
	await _open("gravite_lunaire")
	assert_float(player.call("stat", "gravity_mult")).is_equal_approx(0.5, 0.0001)
	player.call("_do_jump")
	var expected := float(player.get("jump_velocity")) * float(player.call("stat", "jump_velocity_mult"))
	assert_float(player.velocity.y).is_equal_approx(expected, 0.001)
	assert_float(player.velocity.y).is_greater(float(player.get("jump_velocity")))


func test_lunar_gravity_slows_the_fall() -> void:
	await _open("gravite_lunaire")
	player.global_position.y = 6.0
	player.velocity = Vector3.ZERO
	for i in 20:
		await get_tree().physics_frame
	var lunar_speed := absf(player.velocity.y)
	var normal_speed := float(player.get("gravity")) * float(player.get("gravity_multiplier")) * 20.0 / 60.0
	assert_float(lunar_speed).is_less(normal_speed * 0.7)
	assert_float(lunar_speed).is_greater(0.0)


func test_enemy_gets_modifiers_at_spawn() -> void:
	await _open("cadence_folle")
	var base_recover := float(GameData.get_domain("enemies")["types"]["faucheur"]["recover"])
	var enemy := await _spawn("faucheur")
	assert_float((enemy.get("stat_block") as RefCounted).get_stat(&"attack_cooldown_mult")).is_equal_approx(0.6, 0.0001)
	assert_float(enemy.get("recover_time")).is_equal_approx(base_recover * 0.6, 0.0001)


func test_enemy_is_untouched_by_player_only_mutator() -> void:
	await _open("gravite_lunaire")
	var base_recover := float(GameData.get_domain("enemies")["types"]["faucheur"]["recover"])
	var enemy := await _spawn("faucheur")
	assert_float(enemy.get("recover_time")).is_equal_approx(base_recover, 0.0001)
	assert_float((enemy.get("stat_block") as RefCounted).get_stat(&"gravity_mult")).is_equal(1.0)


func test_forced_list_applies_several_mutators() -> void:
	await _open("gravite_lunaire,cadence_folle")
	assert_array(server.mutators.ids).is_equal(["gravite_lunaire", "cadence_folle"])
	assert_float(player.call("stat", "dash_cooldown_mult")).is_equal_approx(0.6, 0.0001)
	assert_float(player.call("stat", "dash_speed_mult")).is_equal_approx(1.25, 0.0001)
