extends GdUnitTestSuite
## Story mutateurs-de-partie/story-004 — Double Boss : deux boss à PV réduits, le combat ne se conclut
## qu'à la mort du dernier (GDD Mutateurs de partie R3, Edge Case coop).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node
var server: Node
var waves: Node


func _open(mutators: String) -> void:
	MatchSettings.mutators = mutators
	MatchSettings.mode = "complete"
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")
	waves = arena.get_node("WaveManager")


func after_test() -> void:
	MatchSettings.mutators = "off"
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _bosses() -> Array:
	return get_tree().get_nodes_in_group("boss").filter(func(b: Node) -> bool: return not bool(b.get("is_dead")))


func _first_mid_boss_health() -> float:
	return float(GameData.get_domain("arena_waves")["modes"]["complete"]["mid_boss_health"][0])


func test_single_boss_without_mutator() -> void:
	await _open("off")
	waves.call("_start_mid_boss")
	await get_tree().physics_frame
	assert_int(_bosses().size()).is_equal(1)
	assert_float(_bosses()[0].get("max_health")).is_equal_approx(_first_mid_boss_health(), 1.0)


func test_double_boss_spawns_two_bosses_with_reduced_health() -> void:
	await _open("double_boss")
	var mult := float(GameData.get_domain("mutators")["mutators"]["double_boss"]["hooks"]["boss_health_mult"])
	waves.call("_start_mid_boss")
	await get_tree().physics_frame
	var list := _bosses()
	assert_int(list.size()).is_equal(2)
	for b: Node in list:
		assert_float(b.get("max_health")).is_equal_approx(_first_mid_boss_health() * mult, 1.0)
		assert_float(b.get("health")).is_equal_approx(_first_mid_boss_health() * mult, 1.0)
	assert_bool((list[0] as Node3D).global_position.distance_to((list[1] as Node3D).global_position) > 0.5).is_true()


func test_mid_fight_continues_until_the_last_boss_dies() -> void:
	await _open("double_boss")
	waves.call("_start_mid_boss")
	await get_tree().physics_frame
	var list := _bosses()
	var kills_before: int = server.kills
	list[0].call("_die")
	await get_tree().physics_frame
	assert_int(server.phase).is_equal(server.Phase.BOSS)
	assert_int(server.kills).is_equal(kills_before + 1)
	assert_object(waves.get("boss")).is_same(list[1])   # la barre de boss suit le survivant
	list[1].call("_die")
	await get_tree().physics_frame
	assert_int(server.phase).is_equal(server.Phase.BREAK)
	assert_int(server.kills).is_equal(kills_before + 2)


func test_killing_the_twin_first_keeps_the_primary_boss() -> void:
	await _open("double_boss")
	waves.call("_start_mid_boss")
	await get_tree().physics_frame
	var primary: Node = waves.get("boss")
	var twin: Node = _bosses().filter(func(b: Node) -> bool: return b != primary)[0]
	twin.call("_die")
	await get_tree().physics_frame
	assert_int(server.phase).is_equal(server.Phase.BOSS)
	assert_object(waves.get("boss")).is_same(primary)


func test_final_double_boss_wins_only_when_both_are_dead() -> void:
	await _open("double_boss")
	waves.call("_start_final_boss")
	await get_tree().physics_frame
	var list := _bosses()
	assert_int(list.size()).is_equal(2)
	list[0].call("_die")
	await get_tree().physics_frame
	assert_str(server.result).is_equal("")
	list[1].call("_die")
	await get_tree().physics_frame
	assert_str(server.result).is_equal("won")
