extends SceneTree
## Capture de l'arène depuis la caméra de jeu et d'une vue large (audit du 2026-11-13 : décor regroupé).
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_arene_decor.gd -- <étiquette>

const OUT := "res://production/qa/evidence/"


func _initialize() -> void:
	_run.call_deferred()


func _shot(name: String) -> void:
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var label := "capture" if OS.get_cmdline_user_args().is_empty() else str(OS.get_cmdline_user_args()[0])
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + "audit-arene-%s-%s-2026-11-13.png" % [name, label])),
		" appels de dessin ", Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME))


func _run() -> void:
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	for i in 40:
		await process_frame
	var manager := current_scene.get_node("WaveManager")
	manager.call("_enter", manager.Phase.BREAK)
	manager.set_physics_process(false)
	await _shot("jeu")
	var cam := Camera3D.new()
	root.add_child(cam)
	cam.global_position = Vector3(-18, 16, 24)
	cam.look_at(Vector3(6, 4, -20))
	cam.current = true
	await _shot("large")
	quit()
