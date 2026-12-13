extends GdUnitTestSuite
## Apparition R1 du Grand Recycleur (2026-12-11, refaite le 2026-12-12) en partie : ses morceaux sont posés dès le
## début (3 solides dans l'aire de jeu, des débris au sol, d'autres dans le décor), ils volent jusqu'à lui un à un et le
## construisent (tous posés avant qu'il soit complet), puis retombent ailleurs à sa mort.

const SCENE := "res://src/levels/arena/arena.tscn"
const GameData := preload("res://src/core/game_data.gd")
const RecyclerScraps := preload("res://src/levels/recycler_scraps.gd")
const BAA := preload("res://src/vfx/boss_assemble_arrival.gd")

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
	var floor_bits: Array = scraps.get("floor_bits")
	print("MORCEAUX gros=", big.size(), " sol=", floor_bits.size(), " decor=", decor.size())
	assert_int(floor_bits.size()).is_between(int(c["floor"]["count_min"]), int(c["floor"]["count_max"]))
	assert_int(decor.size()).is_between(int(c["decor"]["count_min"]) - 2, int(c["decor"]["count_max"]))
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
	var n: int = (scraps.call("all_pieces") as Array).size()
	var pieces: Array = arrival.get("_pieces")
	assert_int(pieces.size()).is_equal(n)
	# Act : juste avant la première pose
	await _wait(BAA.land_time(0, n, a) - 0.2 - 0.1)
	# Assert : le premier a quitté sa place, aucun posé, corps pas encore là
	var first_up: Node3D = pieces[0]
	var first_home: Transform3D = (arrival.get("_homes") as Array)[0]
	assert_float(first_up.global_position.distance_to(first_home.origin)).is_greater(1.0)
	assert_int(int(arrival.get("landed"))).is_equal(0)
	assert_bool(model.visible).is_false()
	# Act : à mi-chemin des poses
	await _wait(BAA.land_time(n / 2, n, a) - BAA.land_time(0, n, a) + 0.15)
	# Assert : la moitié posée, des pièces du boss sont là (visible), le dernier morceau attend encore
	assert_int(int(arrival.get("landed"))).is_between(n / 2, n / 2 + 1)
	assert_bool(model.visible).is_true()
	assert_bool((pieces[n - 1] as Node3D).visible).is_true()
	assert_bool(first_up.visible).is_false()
	# Act : après la dernière pose et la vapeur
	await _wait(BAA.join_time(n, a) - BAA.land_time(n / 2, n, a) + 0.2)
	# Assert : tous posés, le boss est là avec sa matière, les morceaux cachés en lui
	assert_int(int(arrival.get("landed"))).is_equal(n)
	assert_bool(model.visible).is_true()
	assert_bool(first.visible).is_false()
	assert_bool((arrival.get("_build_mats") as Array).is_empty()).is_true()
	assert_int(int(arrival.get("parts_built"))).is_equal(int(arrival.call("part_count")))
	# Les scies ne tournent qu'après : figées au moment où le boss est complet
	var rouages := model.find_child("RouagesVivants", true, false)
	if rouages != null:
		assert_float(float(rouages.get("power"))).is_equal(0.0)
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


## Retour de Juan David (2026-12-12) : le boss flottait, perché sur un cube de Compactage posé contre lui. Il traverse
## désormais ses propres cubes et reste au sol.
func test_recycler_never_climbs_its_own_cubes() -> void:
	# Arrange
	var b: Dictionary = GameData.get_domain("bosses")["grand_recycleur"]
	var waves := arena.get_node("WaveManager")
	waves.call("practice_spawn_boss", "grand_recycleur")
	var boss := waves.get("boss") as CharacterBody3D
	await _wait(float(b["intro_time"]) + 0.3)
	var ground := boss.global_position.y
	# Act : un cube tombe pile sur lui
	boss.call("_drop_cube", boss.global_position)
	await _wait(1.0)
	# Assert
	print("BOSS Y avant=", snappedf(ground, 0.01), " après=", snappedf(boss.global_position.y, 0.01))
	assert_float(boss.global_position.y - ground).is_less(0.3)
