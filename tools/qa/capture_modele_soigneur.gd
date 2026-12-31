extends SceneTree
## Modèle du Soigneur seul, sur fond neutre, caméra de contrôle (pas une vue du jeu) : quatre angles, puis à 9 m.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 --fixed-fps 60 \
##   --audio-driver Dummy -s res://tools/qa/capture_modele_soigneur.gd -- <dossier absolu>


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var out: String = OS.get_cmdline_user_args()[0]
	DirAccess.make_dir_recursive_absolute(out)
	(load("res://src/core/rng.gd") as GDScript).call("begin_match", 17)
	var world := Node3D.new()
	root.add_child(world)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.27, 0.29, 0.33)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.55, 0.62, 0.75)
	env.environment.ambient_light_energy = 0.6
	world.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-42, 150, 0)
	sun.light_energy = 1.7
	sun.shadow_enabled = true
	world.add_child(sun)
	var e := (load("res://src/gameplay/enemies/soigneur.tscn") as PackedScene).instantiate() as Node3D
	world.add_child(e)
	e.set_physics_process(false)
	(e.get("health_bar") as Node3D).visible = false
	var tris := 0
	for mi: MeshInstance3D in e.get_node("Body").find_children("*", "MeshInstance3D", true, false):
		if mi.is_visible_in_tree():
			for s in mi.mesh.get_surface_count():
				var a := mi.mesh.surface_get_arrays(s)
				tris += ((a[Mesh.ARRAY_INDEX] as PackedInt32Array).size() if a[Mesh.ARRAY_INDEX] != null else (a[Mesh.ARRAY_VERTEX] as PackedVector3Array).size()) / 3
	print("triangles : ", tris)
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.fov = 38.0
	cam.make_current()
	for i in 40:
		await process_frame
	for i in 4:
		var a: float = [0.35, 1.5, PI, -0.9][i]
		cam.look_at_from_position(Vector3(sin(a) * 4.6, 2.0, -cos(a) * 4.6), Vector3(0, 1.35, 0))
		for k in 3:
			await process_frame
		root.get_viewport().get_texture().get_image().get_region(Rect2i((root.size.x - root.size.y * 3 / 4) / 2, 0, root.size.y * 3 / 4, root.size.y)).save_png(out.path_join("modele-%d.png" % i))
	quit()
