extends SceneTree
## Captures de l'écran de crédits (mission du 2026-12-02) : accueil avec le bouton « Crédits », écran ouvert en haut,
## au milieu, licences du moteur dépliées.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_credits.gd -- <étiquette>
## Fichiers : production/qa/evidence/credits-<écran>-<étiquette>-<largeur>x<hauteur>.jpg

const OUT := "res://production/qa/evidence/"

var _tag := "2026-12-02"
var _started := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_tag = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	var name := "credits-%s-%s-%dx%d.jpg" % [label, _tag, img.get_width(), img.get_height()]
	print("SHOT ", name, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.88))


func _run() -> void:
	if _started:
		return
	_started = true
	root.scaling_3d_scale = 0.5
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_credits")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_credits"))
	ps.call("load_profile")
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(20)
	var menu := current_scene
	var button := menu.find_child("CreditsButton", true, false) as Button
	button.grab_focus()
	await _shot("accueil")
	button.pressed.emit()
	await _wait(6)
	await _shot("haut")
	var credits := menu.find_child("CreditsScreen", true, false) as Control
	var scroll := credits.find_child("Scroll", true, false) as ScrollContainer
	scroll.scroll_vertical = int(scroll.get_v_scroll_bar().max_value * 0.5)
	await _shot("milieu")
	scroll.scroll_vertical = int(scroll.get_v_scroll_bar().max_value)
	await _shot("bas")
	(credits.find_child("EngineLicensesButton", true, false) as Button).pressed.emit()
	await _wait(8)
	await _shot("moteur")
	print("FIN")
	quit()
