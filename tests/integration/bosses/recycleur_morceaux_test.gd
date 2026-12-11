extends GdUnitTestSuite
## Apparition R1 du Grand Recycleur (2026-12-11) en partie : ses morceaux sont posés dès le début (3 solides dans
## l'aire de jeu, 6 à 8 dans le décor), ils volent jusqu'à lui et s'assemblent, puis retombent ailleurs à sa mort.

const SCENE := "res://src/levels/arena/arena.tscn"
const GameData := preload("res://src/core/game_data.gd")
const RecyclerScraps := preload("res://src/levels/recycler_scraps.gd")

var arena: Node3D


func before_test() -> void:
	MatchSettings.mutators = "off"
	MatchSettings.practice = true
	arena = (load(SCENE) as PackedScene).instantiate()
	add_child(arena)
	for i in 6:
		await get_tree().physics_frame


func after_test() -> void:
	MatchSettings.practice = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _wait(seconds: float) -> void:
	for i in ceili(seconds * Engine.physics_ticks_per_second):
		await get_tree().physics_frame


func _scraps() -> Node3D:
	return arena.get_node_or_null(^"RecyclerScraps") as Node3D


func test_scraps_are_in_the_arena_from_the_start() -> void:
	# Arrange
	var c: Dictionary = (GameData.get_domain("bosses")["grand_recycleur"] as Dictionary)["scraps"]
	var scraps := _scraps()
	# Assert : 3 épaves solides au sol dans l'aire, hors du centre ; 6 à 8 petits morceaux hors de l'aire
	assert_object(scraps).is_not_null()
	var big: Array = scraps.get("big")
	var decor: Array = scraps.get("decor")
	assert_int(big.size()).is_equal((c["big"] as Array).size())
	for b: StaticBody3D in big:
		var flat := Vector2(b.global_position.x, b.global_position.z).length()
		print("GROS ", b.name, " ", b.get_meta(&"recycler_scrap"), " ", b.global_position, " r=", snappedf(flat, 0.1))
		assert_int(b.collision_layer).is_equal(1)
		assert_float(flat).is_greater_equal(7.9)
		assert_float(absf(b.global_position.y)).is_less(0.2)
	assert_int(decor.size()).is_between(int(c["decor"]["count_min"]), int(c["decor"]["count_max"]))
	var edge := float((arena.get_node("WaveManager").get("cfg") as Dictionary).get("arena_half_size", 27.0))
	for d: Node3D in decor:
		print("DECOR ", d.name, " ", d.global_position)
		assert_float(maxf(absf(d.global_position.x), absf(d.global_position.z))).is_greater(edge * 0.9)


func test_recycler_assembles_from_its_scraps_then_they_fall_elsewhere() -> void:
	# Arrange
	var b: Dictionary = GameData.get_domain("bosses")["grand_recycleur"]
	var a: Dictionary = b["arrival"]
	var waves := arena.get_node("WaveManager")
	var scraps := _scraps()
	var first: StaticBody3D = (scraps.get("big") as Array)[0]
	var home := first.global_position
	# Act : apparition
	waves.call("practice_spawn_boss", "grand_recycleur")
	var boss := waves.get("boss") as Node3D
	await _wait(0.2)
	var model := boss.get_node("Body/Model") as Node3D
	var arrival := model.get_node("Arrival")
	# Assert : assemblage choisi, boss caché, morceaux plus solides, caméra cadrée
	assert_str(arrival.get_script().resource_path).ends_with("boss_assemble_arrival.gd")
	assert_bool(model.visible).is_false()
	assert_int(first.collision_layer).is_equal(0)
	assert_bool(boss.has_meta(&"intro_focus")).is_true()
	# Act : en plein vol
	await _wait(float(a["lift_t"]) + 0.6 - 0.2)
	# Assert : le premier morceau a quitté sa place et monte
	assert_float(first.global_position.distance_to(home)).is_greater(1.0)
	# Act : après l'assemblage
	await _wait(float(a["join_t"]) - float(a["lift_t"]) - 0.6 + 0.2)
	# Assert : le boss est là, les morceaux cachés en lui
	assert_bool(model.visible).is_true()
	assert_bool(first.visible).is_false()
	# Act : fin de l'entrée puis mort
	await _wait(float(b["intro_time"]))
	assert_bool(boss.has_meta(&"intro_focus")).is_false()
	assert_int(int(boss.get("state"))).is_not_equal(0)
	var death_at := boss.global_position
	waves.call("practice_clear_boss")
	await _wait(float(b["scraps"]["scatter_delay_s"]) + float(b["scraps"]["scatter_flight_s"]) + 1.0)
	# Assert : retombé ailleurs, au sol, solide, loin du héros
	assert_bool(first.visible).is_true()
	assert_int(first.collision_layer).is_equal(1)
	assert_float(absf(first.global_position.y)).is_less(0.2)
	var d := Vector2(first.global_position.x - death_at.x, first.global_position.z - death_at.z).length()
	print("RETOMBE ", first.global_position, " d=", snappedf(d, 0.1))
	assert_float(d).is_between(5.0, 19.5)
	var hero := get_tree().get_first_node_in_group("player") as Node3D
	assert_float(Vector2(first.global_position.x - hero.global_position.x,
			first.global_position.z - hero.global_position.z).length()).is_greater(2.5)
