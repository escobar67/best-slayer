extends SceneTree
## Capture du faisceau de balise (Autel, Marchand, Faille) dans une scène de test minimale, caméra de jeu inclinée.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080
##   --audio-driver Dummy -s res://tools/qa/capture_faisceau.gd -- <étiquette>
const OUT := "res://production/qa/evidence/"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var tag: String = args[0] if args.size() > 0 else "v1"
	var world := Node3D.new()
	root.add_child(world)
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color(0.03, 0.04, 0.07)
	e.glow_enabled = true
	e.glow_intensity = 0.8
	e.glow_hdr_threshold = 0.9
	env.environment = e
	world.add_child(env)
	var floor_mesh := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(60, 60)
	floor_mesh.mesh = plane
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color(0.08, 0.08, 0.1)
	fm.roughness = 0.35
	floor_mesh.material_override = fm
	world.add_child(floor_mesh)
	var poi_script: GDScript = load("res://src/gameplay/events/event_poi.gd")
	var colors := [Color("#ffc93c"), Color("#b36bff"), Color("#5fe3f2")]
	for i in 3:
		var poi: Node3D = poi_script.new()
		poi.set("accent", colors[i])
		poi.set("title", ["Marchand Louche", "La Faille", "Autel du Pacte"][i])
		poi.set("pedestal", i != 1)
		poi.position = Vector3((i - 1) * 8.0, 0, 0)
		world.add_child(poi)
	var cam := Camera3D.new()
	cam.position = Vector3(0, 7.5, 15)
	cam.rotation_degrees = Vector3(-24, 0, 0)
	cam.fov = 55
	world.add_child(cam)
	cam.current = true
	await _wait(60)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", tag, " ", img.save_png(ProjectSettings.globalize_path(OUT + "aaa-faisceau-%s.png" % tag)))
	quit()
