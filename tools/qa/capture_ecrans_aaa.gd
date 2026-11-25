extends SceneTree
## Captures des écrans Céleste v2 (accueil, sélection du héros, options) pour la refonte AAA du 2026-11-25.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080
##   --audio-driver Dummy -s res://tools/qa/capture_ecrans_aaa.gd -- <étiquette> [héros]
## Fichiers : production/qa/evidence/aaa-accueil-<étiquette>.png, aaa-selection-<étiquette>.png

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
	var args := OS.get_cmdline_user_args()
	var tag := args[0] if args.size() > 0 else "v1"
	var hero := args[1] if args.size() > 1 else "severe"
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(30)
	await _shot("aaa-accueil-%s.png" % tag)
	var menu := current_scene
	menu.call("_open_launch")
	await _wait(10)
	menu.call("_select_hero", hero)
	await _wait(25)
	await _shot("aaa-selection-%s.png" % tag)
	menu.call("_enter_settings")
	await _wait(50)
	await _shot("aaa-reglages-%s.png" % tag)
	quit()
