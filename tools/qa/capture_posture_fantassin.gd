extends SceneTree
## Images successives d'un clip de repos du Fantassin (2026-11-27, « idle avec prestance »), modèle seul sur un sol
## quadrillé, vu de trois quarts face et de profil : balancement, pieds, pointe de l'épée contre le sol.
## xvfb-run -a <godot> --path . --rendering-driver opengl3 --resolution 900x700 --audio-driver Dummy \
##   -s res://tools/qa/capture_posture_fantassin.gd -- <clip> <images> <préfixe> [vue : face|profil|dos]
## Fichiers : <préfixe>-<n>.jpg (chemin absolu ou res://). Le clip est lu tel que `hero_animator.gd` l'installe.

func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var clip := args[0] if args.size() > 0 else "idle"
	var count := int(args[1]) if args.size() > 1 else 6
	var prefix := args[2] if args.size() > 2 else "/tmp/posture"
	var view := args[3] if args.size() > 3 else "face"
	var scene := Node3D.new()
	root.add_child(scene)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.30, 0.31, 0.34)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color.WHITE
	env.environment.ambient_light_energy = 0.75
	scene.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, 35, 0)
	sun.shadow_enabled = true
	scene.add_child(sun)
	var floor_mesh := MeshInstance3D.new()
	floor_mesh.mesh = PlaneMesh.new()
	(floor_mesh.mesh as PlaneMesh).size = Vector2(8, 8)
	var grid := ShaderMaterial.new()
	grid.shader = Shader.new()
	grid.shader.code = "shader_type spatial; void fragment(){ vec3 w = (INV_VIEW_MATRIX * vec4(VERTEX,1.0)).xyz; vec2 g = abs(fract(w.xz * 4.0) - 0.5); float l = step(0.47, max(g.x, g.y)); vec2 g2 = abs(fract(w.xz) - 0.5); float l2 = step(0.485, max(g2.x, g2.y)); ALBEDO = mix(vec3(0.42), vec3(0.25), max(l * 0.6, l2)); ROUGHNESS = 0.9; }"
	floor_mesh.material_override = grid
	scene.add_child(floor_mesh)
	var hero_data: Dictionary = (load("res://src/core/game_data.gd") as GDScript).call("get_domain", "hero_fantassin")
	var holder := CharacterBody3D.new()
	holder.set_script(load("res://tools/qa/pose_holder.gd"))
	holder.set("hero", hero_data)
	scene.add_child(holder)
	var model := (load("res://assets/models/characters/chr_fantassin_anim.glb") as PackedScene).instantiate() as Node3D
	holder.add_child(model)
	var animator: Node = (load("res://src/gameplay/player/hero_animator.gd") as GDScript).new()
	holder.add_child(animator)
	animator.call("setup", holder, model)
	animator.set_process(false)
	var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if args.size() > 4:   # bibliothèque d'essai (hors jeu) installée sous « essai/ »
		player.add_animation_library("essai", load(args[4]) as AnimationLibrary)
	if not player.has_animation(clip):
		print("clip absent : ", clip)
		quit(1)
		return
	var cam := Camera3D.new()
	scene.add_child(cam)
	# À lacet nul le modèle fait face à +Z (vers la caméra de face)
	match view:
		"profil":
			cam.position = Vector3(3.6, 1.05, 0.0)
		"proche":   # gros plan trois quarts face sur le buste et les mains
			cam.position = Vector3(0.9, 1.25, 1.7)
		"tete":   # buste et tête, de face
			cam.position = Vector3(0.6, 1.5, 2.2)
		"dos":
			cam.position = Vector3(-1.4, 2.1, -3.2)
		"jeu":   # caméra de jeu : 3,9 m derrière, 10° de plongée, champ 80°
			cam.position = Vector3(0, 1.6 + 3.9 * sin(deg_to_rad(10.0)), -3.9 * cos(deg_to_rad(10.0)))
		_:
			cam.position = Vector3(1.9, 1.15, 3.1)
	cam.fov = 80.0 if view == "jeu" else (30.0 if view == "proche" else 34.0)
	cam.look_at(Vector3(0, 1.4 if view == "tete" else 0.9, 0))
	if view == "jeu":
		cam.rotation_degrees = Vector3(-10, 180, 0)
	cam.make_current()
	var length := player.get_animation(clip).length
	player.play(clip, 0.0)
	player.speed_scale = 0.0
	for i in count:
		var t := length * float(i) / float(maxi(count - 1, 1)) if count > 1 else 0.0
		player.seek(minf(t, length - 0.001) if i == count - 1 else t, true)
		for k in 3:
			await process_frame
		var path := prefix + "-%02d.jpg" % i
		root.get_viewport().get_texture().get_image().save_jpg(ProjectSettings.globalize_path(path), 0.88)
	print("CAPTURE ", clip, " x", count, " -> ", prefix)
	quit()
