extends SceneTree
## Captures de l'écran d'accueil (refonte AAA du 2026-12-10) : repos, survol, focus manette, appuyé.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_accueil_aaa.gd -- <étiquette> [langue]   (ex. « apres fr »)
## Fichiers : production/qa/evidence/accueil-aaa/accueil-<état>-<étiquette>-<largeur>x<hauteur>.png

const OUT := "res://production/qa/evidence/accueil-aaa/"

var _tag := "apres"
var _started := false
var _locale := ""


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_tag = args[0]
	if args.size() > 1:
		_locale = args[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(6)
	var img := root.get_viewport().get_texture().get_image()
	var name := "accueil-%s-%s-%dx%d.png" % [label, _tag, img.get_width(), img.get_height()]
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)))


func _buttons(menu: Node) -> Array:
	var out: Array = []
	for b in menu.find_children("*", "Button", true, false):
		if (b as Button).is_visible_in_tree():
			out.append(b)
	return out


func _run() -> void:
	if _started:
		return
	_started = true
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	root.scaling_3d_scale = 0.5
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_accueil_aaa")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_accueil_aaa"))
	ps.call("load_profile")
	if not _locale.is_empty():
		TranslationServer.set_locale(_locale)   # ex. « fr » : libellés français (plus longs)
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(30)
	# Repos : focus initial (manette) sur la première entrée
	await _shot("repos")
	var menu := current_scene
	var list := _buttons(menu)
	# Manette : croix bas (vraie entrée ui_down) → focus sur la 2e entrée, l'aide des touches passe en « A »
	for pressed: bool in [true, false]:
		var pad := InputEventJoypadButton.new()
		pad.button_index = JOY_BUTTON_DPAD_DOWN
		pad.pressed = pressed
		Input.parse_input_event(pad)
		await _wait(2)
	print("FOCUS ", root.gui_get_focus_owner().name if root.gui_get_focus_owner() != null else "aucun")
	await _shot("focus")
	# Survol souris de la 3e entrée (Options), le focus reste sur la 2e
	if list.size() > 2:
		var b: Button = list[2]
		var pos := b.get_global_rect().get_center()
		var ev := InputEventMouseMotion.new()
		ev.position = pos
		ev.global_position = pos
		root.push_input(ev)
	await _shot("survol")
	# Appuyé : bouton maintenu (sans relâcher, pour ne pas changer d'écran)
	if list.size() > 1:
		var b2: Button = list[1]
		var p2 := b2.get_global_rect().get_center()
		var down := InputEventMouseButton.new()
		down.button_index = MOUSE_BUTTON_LEFT
		down.pressed = true
		down.position = p2
		down.global_position = p2
		root.push_input(down)
	await _shot("appuye")
	# Lien secondaire au focus (filet gauche) : le hub
	var hub := menu.find_child("ExtraRow", true, false).get_child(0) as Button
	hub.grab_focus()
	await _shot("secondaire")
	print("FOCUS ", root.gui_get_focus_owner().name if root.gui_get_focus_owner() != null else "aucun")
	quit()
