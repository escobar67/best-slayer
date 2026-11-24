extends SceneTree
## Captures du blocage de l'arène « Le Radôme 12 » (2026-11-24) : vue en jeu depuis l'apparition, vague de 12 Faucheurs
## qui contournent les blocs, puis vue de dessus (plan) avec les points d'apparition.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_radome.gd -- [suffixe]
## Sortie : production/qa/evidence/radome-<n°>-<moment>-<suffixe>-2026-11-24.jpg

const SCENE := "res://src/levels/radome/radome_test.tscn"
var _suffix := "blocage"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(n: int, moment: String) -> void:
	await _frames(2)
	var img := root.get_viewport().get_texture().get_image()
	var file := "radome-%02d-%s-%s-2026-11-24.jpg" % [n, moment, _suffix]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path("res://production/qa/evidence/" + file), 0.85))


func _run() -> void:
	change_scene_to_file(SCENE)
	await _frames(20)
	var scene := current_scene
	scene.set("spawn_tank", false)
	await create_timer(1.0).timeout
	await _shot(1, "vue-en-jeu")
	scene.call("spawn_wave", 12)
	await create_timer(3.5).timeout
	await _shot(2, "vague")
	var top := Camera3D.new()
	top.projection = Camera3D.PROJECTION_ORTHOGONAL
	top.size = 72.0
	top.position = Vector3(0, 80, -4)
	top.rotation_degrees = Vector3(-90, 0, 0)
	top.far = 200.0
	scene.add_child(top)
	top.make_current()
	await _shot(3, "plan")
	var side := Camera3D.new()
	side.fov = 60.0
	side.position = Vector3(0, 16, 40)
	scene.add_child(side)
	side.look_at(Vector3(0, 4, -20))
	side.make_current()
	await _shot(4, "vue-large")
	quit()
