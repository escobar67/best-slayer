extends SceneTree
## Nouveau modèle du Fantassin (2026-12-06) : gros plans de la cape, de la main d'épée et des lames du dos (scène `chr_fantassin_tripo.tscn`, clips cuits), vue de dos et de trois
## quarts, sur les instants où les éclats de cape se détachaient (idle 20 %, run 20 %, attack_2 20 %, attack_3 80 %).
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_fantassin_eclats.gd -- <dossier absolu>
const MODEL := "res://assets/models/characters/chr_fantassin_tripo.tscn"
const SHOTS := [["death", 0.95], ["dash", 0.5], ["idle", 0.2], ["run", 0.2], ["run", 0.5], ["attack_2", 0.2], ["attack_3", 0.8], ["attack_1", 0.5]]
const VIEWS := {"dos": Vector3(-1.2, 1.3, -3.2), "face": Vector3(1.4, 1.4, 3.4)}

var _out := "/tmp"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "/tmp"
	_run.call_deferred()


func _run() -> void:
	var world := Node3D.new()
	root.add_child(world)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.16, 0.17, 0.2)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.55, 0.57, 0.62)
	world.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-40, 30, 0)
	sun.light_energy = 1.3
	world.add_child(sun)
	var floor_mesh := MeshInstance3D.new()
	floor_mesh.mesh = PlaneMesh.new()
	(floor_mesh.mesh as PlaneMesh).size = Vector2(10, 10)
	world.add_child(floor_mesh)
	var holder := Node3D.new()
	world.add_child(holder)
	var b := (load(MODEL) as PackedScene).instantiate() as Node3D
	b.rotation.y = PI   # comme en jeu (`player.tscn` > Model)
	holder.add_child(b)
	await process_frame
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.fov = 38
	cam.make_current()
	var pb := b.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for shot: Array in SHOTS:
		pb.play(shot[0])
		pb.seek(pb.get_animation(shot[0]).length * float(shot[1]), true)
		pb.pause()
		for view: String in VIEWS:
			cam.look_at_from_position(VIEWS[view], Vector3(0, 0.8, 0))
			for i in 4:
				await process_frame
			var img := root.get_viewport().get_texture().get_image()
			img.save_jpg(_out.path_join("%s-%d-%s.jpg" % [shot[0], int(float(shot[1]) * 100), view]), 0.9)
	quit()
