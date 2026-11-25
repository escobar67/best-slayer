extends GdUnitTestSuite
## La carte « Radôme 12 » se joue en vraie partie (2026-11-25) : la scène de partie hérite de l'arène, déclare sa carte,
## remplace le décor de la Cour par celui du Radôme, place le héros au sud et passe l'arène ronde aux vagues.

const GameData := preload("res://src/core/game_data.gd")
const SCENE := "res://src/levels/radome/radome_arena.tscn"

var arena: Node3D


func before_test() -> void:
	MatchSettings.mutators = "off"
	arena = (load(SCENE) as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_scene_declares_the_radome_map() -> void:
	var waves := arena.get_node("WaveManager")
	assert_str(str(waves.call("map_id"))).is_equal("radome")
	assert_float(float((waves.get("cfg") as Dictionary)["arena_radius"])).is_greater(0.0)
	assert_float(float(waves.call("boss_arena_edge"))).is_equal(20.0)


func test_radome_decor_replaces_the_court() -> void:
	assert_object(arena.get_node("Terrain").get_script()).is_equal(load("res://src/levels/radome/radome_terrain.gd"))
	assert_int(get_tree().get_nodes_in_group("radome_barrier").size()).is_greater(0)
	assert_bool((arena.get_node("WallN/Mesh") as Node3D).visible).is_false()


func test_hero_starts_south_facing_the_dome() -> void:
	var p := (arena.get_node("Player") as Node3D).global_position
	assert_float(p.z).is_greater(5.0)
	assert_float(absf(p.x)).is_less(1.0)


func test_safe_respawn_point_stays_on_the_pad() -> void:
	var server := arena.get_node("MatchServer")
	var p: Vector3 = server.call("safe_point")
	assert_float(Vector2(p.x, p.z).length()).is_less(28.5)


func test_court_arena_still_plays_the_court() -> void:
	var cour := (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	assert_str(str(cour.get_meta(&"map_id", "cour"))).is_equal("cour")
	cour.free()
