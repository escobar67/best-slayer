extends SceneTree
## Validation du Fantassin v5 (ligne : ancien, v4, v5 x4) : charge le GLB hors import, applique une image du clip `idle` du modèle en jeu
## par nom d'os, et capture (studio + arène). Rien n'est écrit dans le projet.
func _initialize() -> void:
	_run.call_deferred()

func _load_v2(p := "res://.scratch/fantassin-v5/chr_fantassin_v5.glb") -> Node3D:
	var doc := GLTFDocument.new()
	var st := GLTFState.new()
	var err := doc.append_from_file(ProjectSettings.globalize_path(p), st)
	print("GLTF err=", err)
	return doc.generate_scene(st) as Node3D

func _skel(n: Node) -> Skeleton3D:
	if n is Skeleton3D:
		return n
	for c in n.get_children():
		var s := _skel(c)
		if s:
			return s
	return null

func _apply_clip(model: Node3D, old: Node3D, clip: String, t: float) -> int:
	var sk := _skel(model)
	var ap := old.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var an := ap.get_animation(clip)
	var n := 0
	for i in an.get_track_count():
		var path := String(an.track_get_path(i))
		var bone := path.get_slice(":", 1)
		var b := sk.find_bone(bone)
		if b < 0:
			b = sk.find_bone(bone.replace("mixamorig_", "mixamorig:"))
		if b < 0:
			continue
		match an.track_get_type(i):
			Animation.TYPE_ROTATION_3D:
				sk.set_bone_pose_rotation(b, an.rotation_track_interpolate(i, t)); n += 1
			Animation.TYPE_POSITION_3D:
				if bone.ends_with("Hips"):
					sk.set_bone_pose_position(b, an.position_track_interpolate(i, t))
	return n

func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var mode := args[0] if args.size() > 0 else "studio"
	var out := args[1] if args.size() > 1 else "res://.scratch/fantassin-v5/godot.jpg"
	var scene := Node3D.new()
	root.add_child(scene)
	var old_ps := load("res://assets/models/characters/chr_fantassin_anim.glb") as PackedScene
	if mode == "studio":
		var env := WorldEnvironment.new()
		env.environment = Environment.new()
		env.environment.background_mode = Environment.BG_COLOR
		env.environment.background_color = Color(0.2, 0.21, 0.24)
		env.environment.tonemap_mode = Environment.TONE_MAPPER_FILMIC
		env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		env.environment.ambient_light_color = Color.WHITE
		env.environment.ambient_light_energy = 0.55
		env.environment.glow_enabled = false
		scene.add_child(env)
		var sun := DirectionalLight3D.new()
		sun.rotation_degrees = Vector3(-45, 30, 0)
		scene.add_child(sun)
		var specs := [["old","idle",-0.5],["v2","idle",-0.5],["v3","idle",-0.5],["v3","attack_1",-0.5],["v3","idle",PI],["v3","run",-0.9]]
		for i in specs.size():
			var m: Node3D
			if specs[i][0] == "old":
				m = old_ps.instantiate() as Node3D
				var ap := m.find_child("AnimationPlayer", true, false) as AnimationPlayer
				ap.play("idle"); ap.advance(0.35); ap.pause()
			elif specs[i][0] == "v2":
				m = _load_v2("res://.scratch/fantassin-v4/chr_fantassin_v4.glb")
			else:
				m = _load_v2()
			scene.add_child(m)
			m.position = Vector3((i - 2.5) * 1.15, 0, 0)
			m.rotation.y = specs[i][2]
			if specs[i][0] != "old":
				var old := old_ps.instantiate() as Node3D
				print(specs[i], " pistes : ", _apply_clip(m, old, specs[i][1], 0.35))
				old.free()
		var sk := _skel(scene.get_child(4))
		var names := []
		for b in sk.get_bone_count():
			names.append(sk.get_bone_name(b))
		print("OS ", sk.get_bone_count(), " ", names.slice(0, 6))
		var cam := Camera3D.new()
		scene.add_child(cam)
		cam.position = Vector3(0, 1.0, 12.5)
		cam.fov = 36
		cam.keep_aspect = Camera3D.KEEP_WIDTH
		cam.make_current()
	else:
		var arena := (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
		scene.add_child(arena)
		var m := _load_v2()
		scene.add_child(m)
		m.position = Vector3(1.5, 0, 0)
		m.rotation.y = PI
		var old := old_ps.instantiate() as Node3D
		_apply_clip(m, old, "idle", 0.35)
		old.free()
		var cam := Camera3D.new()
		scene.add_child(cam)
		cam.position = Vector3(0.75, 2.3, 4.2)
		cam.look_at_from_position(cam.position, Vector3(0.75, 1.0, 0))
		cam.fov = 55
		cam.make_current()
	for i in 12:
		await process_frame
	root.get_viewport().get_texture().get_image().save_jpg(ProjectSettings.globalize_path(out), 0.92)
	print("OK -> ", out)
	quit()
