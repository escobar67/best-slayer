extends SceneTree
## Captures de l'écran « Nouvelle partie » (rangée Carte) et de l'écran de chargement d'une carte (jour et nuit selon la
## carte, 2026-12-02). Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 \
##   --resolution 1920x1080 --audio-driver Dummy -s res://tools/qa/capture_choix_carte.gd -- <carte> [étiquette]
## Fichiers : production/qa/evidence/jour-nuit-2026-12-02/{menu-carte,chargement}-<carte>-<étiquette>.jpg

const OUT := "res://production/qa/evidence/jour-nuit-2026-12-02/"

var _map := "cour_jour"
var _tag := "apres"
var _started := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	if args.size() > 1:
		_tag = args[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(6)
	var img := root.get_viewport().get_texture().get_image()
	var name := "%s-%s-%s.jpg" % [label, _map, _tag]
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	print("SHOT ", name, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.88))


func _run() -> void:
	if _started:
		return
	_started = true
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_choix_carte")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_choix_carte"))
	ps.call("load_profile")
	var ms: Node = root.get_node("MatchSettings")
	ms.set("hero", "fantassin")
	ms.set("mode", "tranche")
	ms.set("difficulty", "normal")
	var menu: Node = (load("res://src/ui/main_menu.tscn") as PackedScene).instantiate() \
		if ResourceLoader.exists("res://src/ui/main_menu.tscn") else (load("res://src/ui/main_menu.gd") as GDScript).new()
	root.add_child(menu)
	await _wait(20)
	menu.call("_open_launch")
	await _wait(10)
	menu.call("_enter_settings")
	await _wait(60)
	menu.call("_set_map", _map)
	await _wait(10)
	await _shot("menu-carte")
	menu.queue_free()
	await _wait(4)
	var loading: GDScript = load("res://src/ui/loading_screen.gd")
	var screen: Node = loading.begin(self, loading.solo_info())
	screen.set("_raw", 0.45)
	await _wait(30)
	await _shot("chargement")
	quit()
