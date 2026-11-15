extends SceneTree
## Captures de l'écran de sélection des héros (menu principal → « Lancer une partie »), un cliché par héros.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080
##   --audio-driver Dummy -s res://tools/qa/capture_selection_heros.gd -- <étiquette> [scale=<taille de l'interface>] [héros…]
## Fichiers : production/qa/evidence/selection-<héros>-<étiquette>-<largeur>x<hauteur>.png

const OUT := "res://production/qa/evidence/"
const MENU := "res://src/ui/main_menu.tscn"
const IDS := ["fantassin", "breche", "severe", "demain_9"]


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var tag := args[0] if args.size() > 0 else "capture"
	var heroes: Array = []
	var ui_scale := 0.0
	for arg: String in args.slice(1):
		if arg.begins_with("scale="):
			ui_scale = float(arg.trim_prefix("scale="))
		else:
			heroes.append(arg)
	if heroes.is_empty():
		heroes = IDS
	change_scene_to_file(MENU)
	await _wait(30)
	if ui_scale > 0.0:   # taille de l'interface (Options) sans toucher aux réglages enregistrés
		root.content_scale_factor = ui_scale
		await _wait(5)
	var menu := current_scene
	menu.call("_open_launch")
	await _wait(10)
	var size := root.get_viewport().get_visible_rect().size
	for id: String in heroes:
		menu.call("_select_hero", id)
		await _wait(50)   # le modèle charge, prend sa pose de repos, l'entrée de la fiche se termine
		var img := root.get_viewport().get_texture().get_image()
		var path := OUT + "selection-%s-%s-%dx%d.png" % [id, tag, int(size.x), int(size.y)]
		print("SHOT ", path, " ", img.save_png(ProjectSettings.globalize_path(path)))
	quit()
