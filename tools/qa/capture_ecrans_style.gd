extends SceneTree
## Captures de l'écran titre et de la sélection des héros dans un style d'interface donné (maquette du 2026-11-23).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   --resolution 1920x1080 -s res://tools/qa/capture_ecrans_style.gd -- <celeste|classique> [dossier] [scale=<taille>]
## Fichiers : style-<style>-titre-<L>x<H>.png et style-<style>-selection-<L>x<H>.png (production/qa/evidence/ par défaut).

const UiTheme := preload("res://src/ui/ui_theme.gd")
const MENU := "res://src/ui/main_menu.tscn"

var _style := "celeste"
var _out := "res://production/qa/evidence/"
var _scale := 0.0


func _initialize() -> void:
	for arg: String in OS.get_cmdline_user_args():
		if arg.begins_with("scale="):
			_scale = float(arg.trim_prefix("scale="))
		elif arg in UiTheme.STYLES:
			_style = arg
		else:
			_out = arg.trim_suffix("/") + "/"
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(n: String) -> void:
	await _wait(2)
	var img := root.get_viewport().get_texture().get_image()
	var size := root.get_viewport().get_visible_rect().size
	var path := _out + "style-%s-%s-%dx%d.png" % [_style, n, int(size.x), int(size.y)]
	if path.begins_with("res://"):
		path = ProjectSettings.globalize_path(path)
	print("SHOT ", path.get_file(), " ", img.save_png(path))


func _run() -> void:
	(root.get_node("Settings").get("gameplay") as Dictionary)["ui_style"] = _style
	UiTheme.set_style(_style)
	change_scene_to_file(MENU)
	await _wait(30)
	if _scale > 0.0:
		root.content_scale_factor = _scale
		await _wait(5)
	await _wait(40)   # entrée animée du titre
	await _shot("titre")
	var menu := current_scene
	menu.call("_open_launch")
	await _wait(10)
	menu.call("_select_hero", "fantassin")
	await _wait(50)
	await _shot("selection")
	quit()
