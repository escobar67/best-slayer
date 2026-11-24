extends SceneTree
## Vues d'une pose du héros (2026-11-24, estoc plongeant) : le modèle animé du Fantassin seul, figé sur un clip, vu de
## trois quarts, de profil et de face, sur fond neutre. Sert à régler `heroes/fantassin.json > poses`.
## Linux : xvfb-run -a <godot> --path . --rendering-driver opengl3 --resolution 1500x600 -s res://tools/qa/capture_pose.gd -- <clip> <sortie.jpg>

func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var clip := args[0] if args.size() > 0 else "proc/plunge_dive"
	var out := args[1] if args.size() > 1 else "res://production/qa/evidence/pose.jpg"
	var scene := Node3D.new()
	root.add_child(scene)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.32, 0.34, 0.38)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color.WHITE
	env.environment.ambient_light_energy = 0.7
	scene.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-45, 30, 0)
	scene.add_child(sun)
	var floor_mesh := MeshInstance3D.new()
	floor_mesh.mesh = PlaneMesh.new()
	(floor_mesh.mesh as PlaneMesh).size = Vector2(12, 12)
	scene.add_child(floor_mesh)
	var hero_data: Dictionary = (load("res://src/core/game_data.gd") as GDScript).call("get_domain", "hero_fantassin")
	# Trois exemplaires du modèle : trois quarts, profil, face (à lacet nul le modèle fait face à la caméra)
	var yaws := [-0.6, -PI * 0.5, 0.0]
	for i in 3:
		var holder := CharacterBody3D.new()
		holder.set_script(load("res://tools/qa/pose_holder.gd"))
		holder.set("hero", hero_data)
		scene.add_child(holder)
		holder.position = Vector3((i - 1) * 2.0, 0, 0)
		var model := (load("res://assets/models/characters/chr_fantassin_anim.glb") as PackedScene).instantiate() as Node3D
		holder.add_child(model)
		model.rotation.y = yaws[i]
		var animator: Node = (load("res://src/gameplay/player/hero_animator.gd") as GDScript).new()
		holder.add_child(animator)
		animator.call("setup", holder, model)
		animator.set_process(false)
		var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		player.play(clip, 0.0)
		player.advance(0.4)
	var cam := Camera3D.new()
	scene.add_child(cam)
	cam.position = Vector3(0, 1.0, 4.4)
	cam.fov = 32
	cam.make_current()
	for i in 6:
		await process_frame
	root.get_viewport().get_texture().get_image().save_jpg(ProjectSettings.globalize_path(out), 0.9)
	print("POSE ", clip, " -> ", out)
	quit()
