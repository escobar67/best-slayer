extends SceneTree
## Captures des arènes générées (GDD Arène procédurale) : caméra de jeu, vue large et vue de dessus.
## xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_arenes.gd -- <étiquette> <arène> [graine] [héros]
## <arène> : "auto" ou "univers,contour,gabarit" (ex. "astres_morts", "terminus,rond,anneau").
## Fichiers : production/qa/evidence/arene-<étiquette>-{jeu,large,plan}.png

const OUT := "res://production/qa/evidence/"


func _initialize() -> void:
	_run.call_deferred()


func _shot(label: String, view: String) -> void:
	for i in 4:
		await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", view, " ", img.save_png(ProjectSettings.globalize_path(OUT + "arene-%s-%s.png" % [label, view])),
		" appels de dessin ", Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME))


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var label := str(args[0]) if args.size() > 0 else "essai"
	var settings := root.get_node("MatchSettings")
	settings.set("arena", str(args[1]) if args.size() > 1 else "auto")
	settings.set("seed", int(args[2]) if args.size() > 2 else 20261113)
	if args.size() > 3:
		settings.set("hero", str(args[3]))
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	for i in 50:
		await process_frame
	var manager := current_scene.get_node("WaveManager")
	manager.call("_enter", manager.Phase.BREAK)
	manager.set_physics_process(false)
	var layout: Variant = current_scene.get_node("MatchServer").get("arena_layout")
	if layout != null:
		print("PLAN ", layout.biome, " ", layout.shape, " ", layout.template, " ", layout.obstacles.size(), " obstacles, secours ", layout.fallback)
	for layer in current_scene.find_children("*", "CanvasLayer", true, false):
		(layer as CanvasLayer).visible = false
	await _shot(label, "jeu")
	var cam := Camera3D.new()
	current_scene.add_child(cam)
	cam.fov = 60.0
	cam.far = 400.0
	cam.current = true
	# vue large depuis un angle, puis vue du côté opposé
	cam.look_at_from_position(Vector3(24.0, 13.0, 26.0), Vector3(-6.0, 3.0, -10.0))
	await _shot(label, "large")
	cam.look_at_from_position(Vector3(-22.0, 9.0, -24.0), Vector3(8.0, 4.0, 14.0))
	await _shot(label, "large2")
	cam.projection = Camera3D.PROJECTION_ORTHOGONAL
	cam.size = 76.0
	cam.look_at_from_position(Vector3(0.0, 80.0, 0.01), Vector3.ZERO, Vector3(0, 0, -1))
	await _shot(label, "plan")
	quit()
