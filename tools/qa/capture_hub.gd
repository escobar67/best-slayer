extends SceneTree
## Captures du hub depuis la caméra de jeu (avant / après la refonte du décor, 2026-11-15).
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_hub.gd -- <suffixe> [vues…]
## Vues : jeu (caméra du héros vers la porte), gauche (coin d'entraînement), droite (records, établi),
## dos (vers le sud), haut (vue d'ensemble), ouest et est (héros déplacé près des stations). Fichiers : production/qa/evidence/hub-<vue>-<suffixe>.png

const OUT := "res://production/qa/evidence/"
const YAWS := {"jeu": 0.0, "gauche": 62.0, "droite": -62.0, "dos": 180.0, "ouest": 75.0, "est": -75.0}
## Vues rapprochées : le héros est déplacé près des stations (ouest : entraînement et vestiaire ; est : records, établi)
const SPOTS := {"ouest": Vector3(-5.0, 0.5, 1.0), "est": Vector3(5.0, 0.5, 0.0)}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var tag := args[0] if args.size() > 0 else "test"
	var views: Array = Array(args.slice(1)) if args.size() > 1 else ["jeu", "gauche", "droite", "haut"]
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/hub/hub.tscn")
	for i in 30:
		await process_frame
	var hub := current_scene
	var player: Node3D = hub.get("player")
	for view: String in views:
		var overview: Camera3D = null
		if view == "haut":
			overview = Camera3D.new()
			hub.add_child(overview)
			overview.fov = 55.0
			overview.position = Vector3(0, 13, 9)
			overview.look_at(Vector3(0, 0, -5))
			overview.make_current()
		else:
			player.global_position = SPOTS.get(view, Vector3(0, 0.5, 6.0))
			var pivot := player.get_node("CameraPivot") as Node3D
			pivot.rotation.y = deg_to_rad(float(YAWS.get(view, 0.0)))
			(player.get_node("CameraPivot/SpringArm3D/Camera3D") as Camera3D).make_current()
		for i in 20:
			await process_frame
		await RenderingServer.frame_post_draw
		var img := root.get_viewport().get_texture().get_image()
		var path := OUT + "hub-%s-%s.png" % [view, tag]
		print("SHOT ", path, " err=", img.save_png(ProjectSettings.globalize_path(path)),
			" appels=", RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME),
			" objets=", RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME))
		if overview != null:
			overview.queue_free()
	quit()
