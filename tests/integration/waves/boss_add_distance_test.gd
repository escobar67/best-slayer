extends GdUnitTestSuite
## Avis extérieur du 2026-12-05 (priorité 2) dans l'arène réelle (Cour) : un renfort de boss demandé sur le héros est
## annoncé à au moins `boss_add_min_distance` m de lui (avant : collé au héros).

const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")

var arena: Node
var wm: Node3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	wm = arena.get_node("WaveManager") as Node3D
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_boss_add_requested_on_the_hero_is_announced_four_metres_away() -> void:
	var hero := get_tree().get_first_node_in_group("player") as Node3D
	assert_object(hero).is_not_null()
	var min_d := float((wm.get("cfg") as Dictionary)["boss_add_min_distance"])
	wm.call("spawn_boss_add", "faucheur", hero.global_position + Vector3(0.5, 0.0, 0.0))
	var announced: Array = wm.get("_announced")
	assert_int(announced.size()).is_greater(0)
	var pos: Vector3 = (announced[announced.size() - 1] as Dictionary)["pos"]
	assert_float(SpawnPlacer.flat_distance(pos, hero.global_position)).is_greater_equal(min_d)
