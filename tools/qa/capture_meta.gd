extends SceneTree
## Captures de la méta-progression (story meta-progression-004) : écran de fin avec PM, Tableau des records avec
## le bloc Maîtrise, Vestiaire. Profil de capture isolé (user://capture_meta), jamais le profil réel.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 -s res://tools/qa/capture_meta.gd

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-12"
const DIR := "user://capture_meta"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)), " ", img.get_size())


func _run() -> void:
	var ps: Node = root.get_node("ProfileService")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(DIR))
	for f in DirAccess.get_files_at(DIR):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(DIR + "/" + f))
	ps.set("dir", DIR)
	ps.call("load_profile")
	# Deux parties déjà jouées : un peu de PM et un titre avant la partie capturée
	for i in 2:
		ps.call("begin_match", 500 + i, "arena_solo_complete", "fantassin")
		ps.call("record_match", "won", 900.0, 160, 12, 500 + i, "fantassin", 40000,
			{"wave": 20, "max_streak": 35, "bosses_killed": 3, "best_boss_time": 50.0, "respawns_used": 1})
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(2)
	var arena := current_scene
	var wm: Node = arena.get_node("WaveManager")
	var player: Node = get_first_node_in_group("player")
	player.set("_hurt_left", 9999.0)
	await _wait(60)
	wm.set("current_wave", 12)
	var server: Node = wm.get("server")
	server.get("run_stats").call("note_wave", 12)
	server.get("run_stats").call("note_streak", 64)
	server.get("run_stats").call("note_boss_spawn", 1.0)
	server.get("run_stats").call("note_boss_kill", 46.0)
	server.call("win")
	await _wait(60)
	await _shot("meta-end-screen-%s.png" % DATE)
	paused = false
	Engine.time_scale = 1.0
	change_scene_to_file("res://src/levels/hub/hub.tscn")
	await _wait(30)
	var hub := current_scene
	hub.call("_on_station_used", "records")
	await _shot("meta-hub-records-%s.png" % DATE)
	hub.call("_close_panel")
	hub.call("_on_station_used", "mastery")
	await _shot("meta-hub-mastery-%s.png" % DATE)
	hub.call("_close_panel")
	hub.call("_on_station_used", "wardrobe")
	await _shot("meta-locker-%s.png" % DATE)
	hub.call("_close_panel")
	await _locked_locker(ps)
	ps.call("release_lock")
	for f in DirAccess.get_files_at(DIR):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(DIR + "/" + f))
	quit()


## Vestiaire verrouillé : mêmes données avec `unlock_all_heroes` à false (copie dans user://), profil neuf.
func _locked_locker(ps: Node) -> void:
	const GameData := preload("res://src/core/game_data.gd")
	var data_dir := DIR + "/data/"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(data_dir + "heroes"))
	for sub: String in ["", "heroes/"]:
		for f in DirAccess.get_files_at("res://assets/data/" + sub):
			if f.ends_with(".json"):
				var text := FileAccess.get_file_as_string("res://assets/data/" + sub + f)
				if f == "meta.json":
					text = text.replace("\"unlock_all_heroes\": true", "\"unlock_all_heroes\": false")
				var out := FileAccess.open(data_dir + sub + f, FileAccess.WRITE)
				out.store_string(text)
				out.close()
	print("DATA ", GameData.load_all(data_dir), " ", GameData.get_domain("meta").get("unlock_all_heroes"))
	ps.set("profile", ps.call("new_profile"))
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/hub/hub.tscn")
	await _wait(30)
	current_scene.call("_on_station_used", "wardrobe")
	await _shot("meta-locker-locked-%s.png" % DATE)
	GameData.load_all()
	for sub: String in ["heroes/", ""]:
		for f in DirAccess.get_files_at(data_dir + sub):
			DirAccess.remove_absolute(ProjectSettings.globalize_path(data_dir + sub + f))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(data_dir + "heroes"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(data_dir))
