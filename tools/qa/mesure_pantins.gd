extends SceneTree
## Coût des petits ennemis en pantin (2026-12-30) : 12 ennemis tués au même tick, temps par tick avec et sans pantins.
## <godot> --headless --path . --fixed-fps 60 -s res://tools/qa/mesure_pantins.gd [-- <scène : enemy, volant, soigneur…>]

const COUNT := 12


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	(load("res://src/core/rng.gd") as GDScript).call("begin_match", 17)
	var ragdoll: GDScript = load("res://src/gameplay/enemies/enemy_ragdoll.gd")
	for round_i in 6:   # alterné, la première paire chauffe les caches
		ragdoll.set("allow_headless", round_i % 2 == 1)
		var world := Node3D.new()
		root.add_child(world)
		var body := StaticBody3D.new()
		var shape := CollisionShape3D.new()
		shape.shape = WorldBoundaryShape3D.new()
		body.add_child(shape)
		world.add_child(body)
		var crowd: Array[Node3D] = []
		for i in COUNT:
			var e := (load("res://src/gameplay/enemies/%s.tscn" % (OS.get_cmdline_user_args()[0] if not OS.get_cmdline_user_args().is_empty() else "enemy")) as PackedScene).instantiate() as Node3D
			world.add_child(e)
			e.global_position = Vector3((i % 4) * 2.0, 1.0, (i / 4) * 2.0)
			crowd.append(e)
		for t in 30:
			await physics_frame
		for e in crowd:
			(load("res://src/gameplay/combat/combat.gd") as GDScript).call("hit", e, 100000.0, e.global_position + Vector3.BACK, 4.0, {})
		var times: Array[float] = []
		for t in 60:
			var t0 := Time.get_ticks_usec()
			await physics_frame
			times.append((Time.get_ticks_usec() - t0) / 1000.0)
		var total := 0.0
		for v in times:
			total += v
		print("pantins=%s  moyenne %.2f ms  pire tick %.2f ms  (présents : %d)" % [round_i % 2 == 1, total / times.size(), times.max(),
			get_node_count_in_group(&"pantins_ennemis")])
		world.queue_free()
		await process_frame
	quit()
