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


## Signalement du 2026-11-27 : un ennemi derrière le muret bloquait la vague. Il est ramené sur la piste après
## `escape_delay` secondes, sans perdre sa vie ni sa vague.
func test_enemy_stuck_behind_the_wall_is_brought_back_on_the_pad() -> void:
	var waves := arena.get_node("WaveManager")
	var cfg: Dictionary = waves.get("cfg")
	waves.call("_spawn_enemy", {"type": "faucheur", "elite": false, "affix": ""}, Vector3(0, 0, -20))
	var enemy: Node3D = waves.get_children().filter(func(n: Node) -> bool: return n.is_in_group("enemy")).back()
	enemy.global_position = Vector3(34.0, 0.3, 0.0)   # sur la toundra, derrière le muret est
	var frames := ceili((float(cfg["escape_delay"]) + 0.5) * Engine.physics_ticks_per_second)
	for i in frames:
		await get_tree().physics_frame
	assert_bool(is_instance_valid(enemy)).is_true()
	assert_float(Vector2(enemy.global_position.x, enemy.global_position.z).length()).is_less(float(cfg["arena_radius"]) + 0.01)


## Signalement du 2026-11-27 : baisser la qualité des effets en pleine partie ne changeait rien sur le Radôme (l'éclairage
## n'était lu qu'au lancement). Il suit maintenant les options vidéo ; le rebond de lumière bruité reste coupé.
func test_video_options_apply_to_the_radome_during_the_match() -> void:
	var look := arena.get_node("ArenaLook")
	var env := (arena.get_node("WorldEnvironment") as WorldEnvironment).environment
	var sun := arena.get_node("Sun") as DirectionalLight3D
	look.call("apply_quality", {"fx_quality": 0, "ssao": true, "glow": true, "taa": true})
	assert_bool(env.ssr_enabled).is_false()
	assert_bool(env.volumetric_fog_enabled).is_false()
	assert_float(sun.light_angular_distance).is_equal(0.0)
	look.call("apply_quality", {"fx_quality": 2, "ssao": true, "glow": true, "taa": true})
	assert_bool(env.ssr_enabled).is_true()
	assert_bool(env.ssil_enabled).is_false()
	assert_float(sun.light_angular_distance).is_greater(0.0)
	look.call("apply_quality", {"fx_quality": 2, "ssao": true, "glow": true, "taa": false})
	assert_float(sun.light_angular_distance).is_equal(0.0)   # pénombre bruitée sans lissage temporel
	assert_bool(Settings.is_connected("video_changed", Callable(look, "_on_video_changed"))).is_true()
