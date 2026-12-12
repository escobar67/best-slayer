extends SceneTree
## Mesure, clip par clip, le point le plus bas du maillage skinné d'un boss (m, échelle du jeu) : un corps qui
## « s'enfonce dans le sol » descend sous 0. Headless, sans rendu.
## <godot> --headless --path . -s res://tools/qa/mesure_sol_boss.gd -- <boss_id> [échantillons]


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var boss_id := str(args[0]) if args.size() > 0 else "astrarique"
	var samples := int(args[1]) if args.size() > 1 else 12
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/bosses.json"))
	var b: Dictionary = data[boss_id] if data.has(boss_id) else data["bosses"][boss_id]
	var cfg: Dictionary = b["model"]
	var scene := load(str(cfg["scene"])) as PackedScene
	var holder := Node3D.new()
	root.add_child(holder)
	var model := scene.instantiate() as Node3D
	holder.add_child(model)
	await process_frame
	model.rotation.y = PI
	model.scale = Vector3.ONE * float(cfg.get("scale", 2.0))
	model.position.y = float(cfg.get("offset_y", 0.0))
	var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var meshes := model.find_children("*", "MeshInstance3D", true, false)
	for clip in player.get_animation_list():
		var anim := player.get_animation(clip)
		var line := "%-20s" % clip
		var worst := INF
		for k in samples + 1:
			var t := anim.length * float(k) / float(samples)
			player.play(clip)
			player.seek(t, true)
			var low := INF
			for mi: MeshInstance3D in meshes:
				low = minf(low, _lowest(mi))
			worst = minf(worst, low)
			line += " %+.2f" % low
		print(line, "   min ", "%+.2f" % worst)
	quit()


func _lowest(mi: MeshInstance3D) -> float:
	var skel := mi.get_node_or_null(mi.skeleton) as Skeleton3D
	var skin := mi.skin
	var low := INF
	for s in mi.mesh.get_surface_count():
		var arr := mi.mesh.surface_get_arrays(s)
		var verts: PackedVector3Array = arr[Mesh.ARRAY_VERTEX]
		var xf := mi.global_transform
		if skel == null or skin == null or arr[Mesh.ARRAY_BONES] == null:
			for i in range(0, verts.size(), 7):
				low = minf(low, (xf * verts[i]).y)
			continue
		var bones: PackedInt32Array = arr[Mesh.ARRAY_BONES]
		var weights: PackedFloat32Array = arr[Mesh.ARRAY_WEIGHTS]
		var per := bones.size() / verts.size()
		var mats: Array[Transform3D] = []
		for bi in skin.get_bind_count():
			var bone := skin.get_bind_bone(bi)
			if bone < 0:
				bone = skel.find_bone(skin.get_bind_name(bi))
			mats.append(skel.global_transform * skel.get_bone_global_pose(bone) * skin.get_bind_pose(bi))
		for i in range(0, verts.size(), 7):
			var p := Vector3.ZERO
			for j in per:
				var w := weights[i * per + j]
				if w > 0.0:
					p += (mats[bones[i * per + j]] * verts[i]) * w
			low = minf(low, p.y)
	return low
