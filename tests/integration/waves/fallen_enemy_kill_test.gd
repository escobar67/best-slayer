extends GdUnitTestSuite
## Audit 2026-12-04 point 57 : un ennemi tombé hors de l'arène (`_die(false)`) ne compte pas comme un kill
## (compteur de kills, série). Un ennemi tué par un héros compte toujours. Arène réelle, MatchServer à 60 Hz.

var arena: Node
var wm: Node3D
var server: Node


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager") as Node3D
	server = arena.get_node("MatchServer")


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _two_enemies() -> Array:
	wm.call("_start_next_wave")
	for i in 120:
		await get_tree().physics_frame
		if get_tree().get_nodes_in_group("enemy").size() >= 2:
			break
	return get_tree().get_nodes_in_group("enemy")


func test_an_enemy_that_falls_out_of_the_arena_is_not_counted_as_a_kill() -> void:
	var enemies: Array = await _two_enemies()
	assert_int(enemies.size()).is_greater_equal(1)
	var before := int(server.kills)
	enemies[0].call("_die", false)
	assert_int(int(server.kills)).is_equal(before)
	assert_int(int(server.streak)).is_equal(0)


func test_an_enemy_killed_by_a_hero_still_counts() -> void:
	var enemies: Array = await _two_enemies()
	assert_int(enemies.size()).is_greater_equal(1)
	var before := int(server.kills)
	enemies[0].call("_die", true)
	assert_int(int(server.kills)).is_equal(before + 1)
