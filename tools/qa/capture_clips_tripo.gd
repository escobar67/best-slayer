extends SceneTree
## Planche de poses d'un ou plusieurs clips sur le modèle Tripo du Fantassin (2026-12-07, choix des clips UAL) :
## 4 instants par clip (0, 25, 50, 75 %), vues de trois quarts face et dos. Bibliothèques Tripo chargées : clips du GLB,
## « posture », « quaternius », « ual ».
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 640x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_clips_tripo.gd -- <dossier absolu> <clip> [<clip>…]
const MODEL := "res://assets/models/characters/chr_fantassin_tripo.tscn"
const LIBS := {"posture": "res://assets/animations/fantassin_tripo_posture.res",
	"quaternius": "res://assets/animations/fantassin_tripo_quaternius.res",
	"ual": "res://assets/animations/fantassin_tripo_ual.res"}
const TIMES := [0.0, 0.25, 0.5, 0.75]
const VIEWS := {"face": Vector3(1.2, 1.25, -2.5), "dos": Vector3(-1.2, 1.25, 2.5)}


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
	var b := (load(MODEL) as PackedScene).instantiate() as Node3D
	b.rotation.y = PI
	world.add_child(b)
	await process_frame
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.fov = 34
	cam.make_current()
	var pb := b.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for lib: String in LIBS:
		if not pb.has_animation_library(lib):
			pb.add_animation_library(lib, load(LIBS[lib]) as AnimationLibrary)
	for i in range(1, args.size()):
		var clip := args[i]
		if not pb.has_animation(clip):
			print("absent ", clip)
			continue
		for t: float in TIMES:
			pb.play(clip)
			pb.seek(pb.get_animation(clip).length * t, true)
			pb.pause()
			for view: String in VIEWS:
				cam.look_at_from_position(VIEWS[view], Vector3(0, 0.88, 0))
				for k in 3:
					await process_frame
				var img := root.get_viewport().get_texture().get_image()
				img.save_jpg(out.path_join("%s-%02d-%s.jpg" % [clip.replace("/", "_"), int(t * 100), view]), 0.85)
	quit()
