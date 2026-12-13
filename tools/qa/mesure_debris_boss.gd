extends SceneTree
## Débris de mort des boss en corps rigides (boss_shatter.gd) : après N s, chaque morceau doit reposer au sol, à plat
## (hauteur du bas de son enveloppe ≈ 0) et immobile. Sans rendu :
##   <godot> --headless --path . -s res://tools/qa/mesure_debris_boss.gd -- <boss> [secondes]

const BossShatter := preload("res://src/vfx/boss_shatter.gd")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var boss := str(args[0]) if args.size() > 0 else "astrarique"
	var secs := float(args[1]) if args.size() > 1 else 8.0
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/bosses.json"))
	var cfg: Dictionary = data[boss]["model"]
	var holder := Node3D.new()
	root.add_child(holder)
	var model := (load(str(cfg["scene"])) as PackedScene).instantiate() as Node3D
	holder.add_child(model)
	model.scale = Vector3.ONE * float(cfg.get("scale", 2.0))
	var shatter: Node = BossShatter.install(model, cfg["shatter"])
	for i in 30:
		await process_frame
	shatter.call("burst")
	var frames := int(secs * 60.0)
	for i in frames:
		await physics_frame
	var worst := 0.0
	for p: Dictionary in shatter.get("_pieces"):
		if not p.has("rb"):
			print("PIECE sans corps rigide")
			continue
		var rb := p["rb"] as RigidBody3D
		var low := INF
		for c in rb.get_children():
			if c is MeshInstance3D:
				var cm := (c as MeshInstance3D)
				for si in cm.mesh.get_surface_count():
					for v: Vector3 in cm.mesh.surface_get_arrays(si)[Mesh.ARRAY_VERTEX]:
						low = minf(low, (cm.global_transform * v).y)
		worst = maxf(worst, absf(low))
		print("PIECE %s bas=%.2f vit=%.2f dort=%s pos=%s" % [rb.name, low, rb.linear_velocity.length(), rb.sleeping,
				rb.global_position.snapped(Vector3.ONE * 0.1)])
	print("DEBRIS %s pire=%.2f" % [boss, worst])
	quit()
