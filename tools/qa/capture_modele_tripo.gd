extends SceneTree
## Planche d'un modèle de héros (2026-12-07, intégration Tripo de Sévère, Demain-9 et Brèche) : vues face, profil et
## dos, au repos ou sur un clip, cadrées sur le personnage, avec une règle de 2 m. Affiche la hauteur mesurée.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 600x800 \
##   --audio-driver Dummy -s res://tools/qa/capture_modele_tripo.gd -- <dossier absolu> <scène> [<clip>[@<0..1>] …]
## Bibliothèque en plus (ancienne banque de Sévère) : argument « lib=<nom>=<chemin res://> » avant les clips.
const VIEWS := {"face": Vector3(0, 0, -1), "profil": Vector3(1, 0, 0), "dos": Vector3(0, 0, 1), "34": Vector3(0.7, 0, -0.7)}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var out := args[0]
	var world := Node3D.new()
	root.add_child(world)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.16, 0.17, 0.2)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.8, 0.82, 0.88)
	world.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-40, 30, 0)
	sun.light_energy = 1.3
	world.add_child(sun)
	var floor_mesh := MeshInstance3D.new()
	floor_mesh.mesh = PlaneMesh.new()
	(floor_mesh.mesh as PlaneMesh).size = Vector2(10, 10)
	world.add_child(floor_mesh)
	var ruler := MeshInstance3D.new()
	ruler.mesh = BoxMesh.new()
	(ruler.mesh as BoxMesh).size = Vector3(0.03, 2.0, 0.03)
	ruler.position = Vector3(-0.9, 1.0, 0.0)
	world.add_child(ruler)
	var model := (load(args[1]) as PackedScene).instantiate() as Node3D
	world.add_child(model)
	await process_frame
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.fov = 30
	cam.make_current()
	var pb := model.find_child("RosterMotion", true, false) as AnimationPlayer
	if pb == null:
		pb = model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var shots: Array = []
	for a: String in args.slice(2):
		if a.begins_with("lib="):
			var parts := a.split("=")
			if pb != null and not pb.has_animation_library(parts[1]):
				pb.add_animation_library(parts[1], load(parts[2]) as AnimationLibrary)
		else:
			shots.append(a)
	if shots.is_empty():
		shots = ["repos"]
	for shot: String in shots:
		var clip := shot.get_slice("@", 0)
		var t := float(shot.get_slice("@", 1)) if "@" in shot else 0.0
		if clip != "repos" and pb != null and pb.has_animation(clip):
			pb.play(clip)
			pb.seek(pb.get_animation(clip).length * t, true)
			pb.pause()
		elif clip != "repos":
			print("absent ", clip)
			continue
		await process_frame
		var box := AABB()
		var first := true
		for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
			var b := mi.global_transform * mi.get_aabb()
			box = b if first else box.merge(b)
			first = false
		print("%s : hauteur AABB %.3f (bas %.3f, haut %.3f) largeur %.3f profondeur %.3f" % [shot, box.size.y,
			box.position.y, box.end.y, box.size.x, box.size.z])
		for view: String in VIEWS:
			var dir: Vector3 = VIEWS[view]
			cam.look_at_from_position(Vector3(0, 0.95, 0) + dir.normalized() * 4.6, Vector3(0, 0.95, 0))
			for k in 3:
				await process_frame
			var img := root.get_viewport().get_texture().get_image()
			img.save_jpg(out.path_join("%s-%s-%s.jpg" % [args[1].get_file().get_basename(), shot.replace("/", "_").replace("@", "-"), view]), 0.85)
	quit()
