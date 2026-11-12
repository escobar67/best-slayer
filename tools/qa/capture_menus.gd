extends SceneTree
## Captures des menus & du hub (stories menus-001/002/003).
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_menus.gd

const OUT := "res://production/qa/evidence/"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)))


func _run() -> void:
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_menus")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_menus"))
	ps.call("load_profile")
	for i in 6:
		ps.call("begin_match", 1000 + i * 77, "arena_solo_complete", ["fantassin", "severe", "breche"][i % 3])
		ps.call("record_match", "won" if i % 2 == 0 else "lost", 600.0 + i * 130.0, 40 + i * 9, 6 + i * 2, 1000 + i * 77, ["fantassin", "severe", "breche"][i % 3], 5000 * i)
	ps.call("save_suspend", {"data_version": root.get_node("ProfileService").get_script().resource_path.length() * 0 + 1, "content_hash": "x", "wave": 7, "elapsed": 754.0, "seed": 5, "hero": "fantassin", "mode": "complete"})
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(20)
	await _shot("title-resume-2026-11-12.png")
	change_scene_to_file("res://src/levels/hub/hub.tscn")
	await _wait(30)
	var hub := current_scene
	hub.call("_on_station_used", "records")
	await _shot("records-board-2026-11-12.png")
	hub.call("_close_panel")
	hub.call("_on_station_used", "wardrobe")
	await _shot("locker-2026-11-12.png")
	hub.call("_close_panel")
	hub.call("_launch", "complete")
	await _shot("hub-resume-confirm-2026-11-12.png")
	ps.call("take_suspend", -1, "")
	ps.call("release_lock")
	for f in DirAccess.get_files_at("user://capture_menus"):
		DirAccess.remove_absolute(ProjectSettings.globalize_path("user://capture_menus/" + f))
	quit()
