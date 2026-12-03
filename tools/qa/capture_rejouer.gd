extends SceneTree
## Captures du « Rejouer » de l'écran de fin : la fin de partie, puis l'écran de chargement qui recouvre la relance,
## puis l'arène relancée. Prouve en image que « Rejouer » ne gèle plus l'écran de fin (audit 2026-11-30, chantier 5).
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_rejouer.gd -- [carte : cour | radome]
## Fichiers : production/qa/evidence/rejouer-<étape>-<carte>-2026-12-03.jpg

const OUT := "res://production/qa/evidence/"

var _map := "cour"
var _started := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(step: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	var name := "rejouer-%s-%s-2026-12-03.jpg" % [step, _map]
	print("SHOT ", name, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.9))


func _hud() -> Node:
	return current_scene.find_child("HUD", true, false) if current_scene != null else null


func _run() -> void:
	if _started:
		return
	_started = true
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_rejouer")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_rejouer"))
	ps.call("load_profile")
	var ms: Node = root.get_node("MatchSettings")
	ms.set("hero", "fantassin")
	ms.set("map", _map)
	ms.set("intro", true)
	var maps: Dictionary = (load("res://src/core/game_data.gd") as GDScript).call("get_domain", "arena_maps")
	var path := str((load("res://src/core/map_catalog.gd") as GDScript).call("scene", maps, _map))
	change_scene_to_file(path)
	await _wait(40)
	var hud := _hud()
	var server: Node = (hud.get("wave_manager") as Node).get("server")
	server.call("win")
	await _wait(10)
	var screen: Control = hud.get("end_screen")
	screen.set("lock", 0.0)
	screen.set("lock_quiet", 0.0)
	await _wait(10)
	await _shot("1-fin")
	hud.call("_replay")
	await _wait(8)
	var loading: Node = root.get_node_or_null("LoadingScreen")
	print("LOADING_SCREEN ", loading != null)
	await _shot("2-chargement")
	var frames := 0
	while root.get_node_or_null("LoadingScreen") != null and frames < 900:
		await process_frame
		frames += 1
	print("LOADING_CLOSED_AFTER_FRAMES ", frames, " SCENE ", current_scene.scene_file_path if current_scene else "")
	await _wait(30)
	await _shot("3-relance")
	quit()
