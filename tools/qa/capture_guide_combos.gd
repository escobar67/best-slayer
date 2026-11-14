extends SceneTree
## Guide de combat du hub (station « combos ») avec les combos avancés du 2026-11-14, un écran par héros.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_guide_combos.gd
## Fichiers : production/qa/evidence/guide-combos-<héros>-2026-11-14.png

const OUT := "res://production/qa/evidence/"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	for hero: String in ["fantassin", "breche", "severe", "demain_9"]:
		root.get_node("MatchSettings").set("hero", hero)
		change_scene_to_file("res://src/levels/hub/hub.tscn")
		for i in 60:
			await process_frame
		current_scene.call("_on_station_used", "combos")
		for i in 8:
			await process_frame
		await RenderingServer.frame_post_draw
		var img := root.get_viewport().get_texture().get_image()
		var path := OUT + "guide-combos-%s-2026-11-14.png" % hero
		print("SHOT ", path, " err=", img.save_png(ProjectSettings.globalize_path(path)))
		paused = false
	quit()
