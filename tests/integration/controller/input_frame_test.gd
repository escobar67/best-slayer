extends GdUnitTestSuite
## Story controleur-du-heros/003 : InputFrame, LocalInput et signaux de mouvement (CA-08 partie locale, CA-09),
## plus le dash dans la scène (CA-04, CA-05) avec des paquets d'entrées injectés.

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Rng := preload("res://src/core/rng.gd")

var arena: Node
var player: CharacterBody3D
var _events: Array = []


func before_test() -> void:
	Rng.authority_override = -1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	player = get_tree().get_first_node_in_group("player") as CharacterBody3D
	player.set("hub_mode", true)  # aucun dégât reçu pendant ces tests de mouvement
	for i in 30:
		await get_tree().physics_frame
		if player.is_on_floor():
			break
	_events.clear()
	player.connect("jumped", func() -> void: _events.append(["jumped"]))
	player.connect("landed", func() -> void: _events.append(["landed"]))
	player.connect("dashed", func(dir: Vector3) -> void: _events.append(["dashed", dir]))


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _push(buttons: Dictionary, move := Vector2.ZERO) -> void:
	player.call("push_input_frame", InputFrame.make(0, move, 0.0, buttons))


func _names() -> Array:
	return _events.map(func(e: Array) -> String: return e[0])


func test_jump_frame_emits_jumped_then_landed() -> void:  # CA-09
	assert_bool(player.is_on_floor()).is_true()
	_push({"jump": true})
	for i in 70:
		await get_tree().physics_frame
		if _names().has("landed"):
			break
	assert_array(_names()).contains_exactly(["jumped", "landed"])


func test_dash_frame_emits_dashed_with_direction() -> void:  # CA-09 : dashed(direction)
	_push({"dash": true}, Vector2(1, 0))
	await get_tree().physics_frame
	assert_array(_names()).contains(["dashed"])
	var dir: Vector3 = _events[_names().find("dashed")][1]
	assert_vector(dir).is_equal_approx(Vector3(1, 0, 0), Vector3(0.001, 0.001, 0.001))


func test_dash_lasts_nine_ticks_in_scene() -> void:  # CA-04 dans la scène
	var start := player.global_position
	_push({"dash": true}, Vector2(1, 0))
	var dashing_ticks := 0
	for i in 20:
		await get_tree().physics_frame
		if player.get("is_dashing"):
			dashing_ticks += 1
	assert_int(dashing_ticks).is_equal(9)
	var travelled := Vector2(player.global_position.x - start.x, player.global_position.z - start.z).length()
	assert_float(travelled).is_greater(3.5)


func test_second_air_dash_is_refused_until_landing() -> void:  # CA-05 dans la scène
	_push({"jump": true})
	for i in 4:
		await get_tree().physics_frame
	assert_bool(player.is_on_floor()).is_false()
	_push({"dash": true}, Vector2(0, -1))
	await get_tree().physics_frame
	assert_int(_names().count("dashed")).is_equal(1)
	# La recharge (0,7 s) bloquerait de toute façon : on la vide pour ne tester que la règle du dash aérien.
	for i in 9:
		await get_tree().physics_frame
	player.get("dash").call("reduce_cooldown", 5.0)
	assert_bool(player.is_on_floor()).is_false()
	_push({"dash": true}, Vector2(0, -1))
	await get_tree().physics_frame
	assert_int(_names().count("dashed")).is_equal(1)
	# Atterrissage : le dash aérien est rechargé
	for i in 90:
		await get_tree().physics_frame
		if player.is_on_floor():
			break
	await get_tree().physics_frame
	player.get("dash").call("reduce_cooldown", 5.0)
	_push({"dash": true}, Vector2(0, -1))
	await get_tree().physics_frame
	assert_int(_names().count("dashed")).is_equal(2)


func test_local_input_builds_one_frame_per_tick_with_edges() -> void:  # CA-08 (partie locale)
	var li: Node = player.get("local_input")
	assert_object(li).is_not_null()
	li.call("press", &"attack")
	var f1: RefCounted = li.call("build_frame", 5, 0.25)
	var f2: RefCounted = li.call("build_frame", 6, 0.25)
	assert_int(f1.tick).is_equal(5)
	assert_bool(f1.attack).is_true()
	assert_float(f1.camera_yaw).is_equal(0.25)
	assert_bool(f2.attack).is_false()  # un front n'est rendu qu'une fois


func test_frame_round_trips_through_dict() -> void:
	var f: RefCounted = InputFrame.make(42, Vector2(0.5, -0.5), 1.0, {"dash": true, "ultimate": true})
	var g: RefCounted = InputFrame.from_dict(f.to_dict())
	assert_int(g.tick).is_equal(42)
	assert_vector(g.move).is_equal(Vector2(0.5, -0.5))
	assert_bool(g.dash and g.ultimate and not g.jump and not g.attack).is_true()


func test_simulation_never_reads_input_singleton() -> void:  # CA-08 : seul LocalInput lit Input
	var files: Array = []
	_collect_scripts("res://src/gameplay", files)
	var rx := RegEx.create_from_string("(^|[^A-Za-z_])Input\\.")
	for path: String in files:
		if path.ends_with("local_input.gd"):
			continue
		var text := FileAccess.get_file_as_string(path)
		for line in text.split("\n"):
			if line.strip_edges().begins_with("#"):
				continue
			assert_bool(rx.search(line) != null).override_failure_message("%s : %s" % [path, line.strip_edges()]).is_false()


func _collect_scripts(dir: String, out: Array) -> void:
	for f in DirAccess.get_files_at(dir):
		if f.ends_with(".gd"):
			out.append(dir.path_join(f))
	for d in DirAccess.get_directories_at(dir):
		_collect_scripts(dir.path_join(d), out)
