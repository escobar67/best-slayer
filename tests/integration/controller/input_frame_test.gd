extends GdUnitTestSuite
## Intégration (ADR-0010) : le héros piloté par des InputFrame injectés ; rejouer les mêmes paquets donne la même trajectoire ;
## signaux jumped / dashed(direction) / landed.

const F := preload("res://src/gameplay/player/input_frame.gd")
const PlayerScene := preload("res://src/gameplay/player/player.tscn")

var root: Node3D


func _make_world() -> CharacterBody3D:
	root = Node3D.new()
	add_child(root)
	var floor_body := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(80, 1, 80)
	cs.shape = box
	floor_body.add_child(cs)
	floor_body.position.y = -0.5
	root.add_child(floor_body)
	var p: CharacterBody3D = PlayerScene.instantiate()
	p.set("is_local", false)
	p.position = Vector3(0, 0.05, 0)
	root.add_child(p)
	return p


func after_test() -> void:
	if is_instance_valid(root):
		root.queue_free()
	await get_tree().process_frame


func _script() -> Array:
	var frames: Array = []
	for t in 90:
		var b := 0
		if t == 10:
			b = F.JUMP
		if t == 50:
			b = F.DASH
		frames.append(F.make(t, Vector2(0.5, -1.0) if t < 70 else Vector2.ZERO, 0.3, b))
	return frames


func _run(p: CharacterBody3D) -> Vector3:
	for f in _script():
		p.submit_frame(f)
	for i in 95:
		await get_tree().physics_frame
	return p.global_position


func test_replay_is_deterministic() -> void:
	var a := _make_world()
	await get_tree().physics_frame
	var pos_a: Vector3 = await _run(a)
	root.queue_free()
	await get_tree().process_frame
	var b := _make_world()
	await get_tree().physics_frame
	var pos_b: Vector3 = await _run(b)
	assert_float(pos_a.distance_to(pos_b)).is_less(0.01)
	assert_float(pos_a.length()).is_greater(2.0)  # le héros a bien bougé


func test_signals_from_frames() -> void:
	var p := _make_world()
	await get_tree().physics_frame
	var got := {"jumped": 0, "landed": 0, "dash_dir": Vector3.ZERO}
	p.jumped.connect(func() -> void: got["jumped"] += 1)
	p.landed.connect(func() -> void: got["landed"] += 1)
	p.dashed.connect(func(d: Vector3) -> void: got["dash_dir"] = d)
	await _run(p)
	assert_int(got["jumped"]).is_greater_equal(1)
	assert_int(got["landed"]).is_greater_equal(1)
	assert_float((got["dash_dir"] as Vector3).length()).is_equal_approx(1.0, 0.01)


## CA-04 : dash de 9 ticks ; CA-05 : un seul dash aérien, rechargé à l'atterrissage.
func test_dash_ticks_and_single_air_dash() -> void:
	var p := _make_world()
	p.set("dash_cooldown", 0.0)
	for i in 5:
		await get_tree().physics_frame
	var dashes := [0]
	p.dashed.connect(func(_d: Vector3) -> void: dashes[0] += 1)
	# au sol : dash de 9 ticks
	p.submit_frame(F.make(0, Vector2(0, -1), 0.0, F.DASH))
	await get_tree().physics_frame
	var ticks := 0
	while p.get("is_dashing") and ticks < 30:
		await get_tree().physics_frame
		ticks += 1
	assert_int(ticks).is_between(8, 9)
	assert_int(dashes[0]).is_equal(1)
	# saut puis deux dashs en l'air : un seul accepté
	p.submit_frame(F.make(0, Vector2.ZERO, 0.0, F.JUMP))
	for i in 4:
		await get_tree().physics_frame
	p.submit_frame(F.make(0, Vector2(0, -1), 0.0, F.DASH))
	for i in 12:
		await get_tree().physics_frame
	p.submit_frame(F.make(0, Vector2(0, -1), 0.0, F.DASH))
	await get_tree().physics_frame
	assert_int(dashes[0]).is_equal(2)
	# atterrissage : le dash aérien est rechargé
	for i in 90:
		await get_tree().physics_frame
	assert_bool(p.get("_air_dash_used")).is_false()
