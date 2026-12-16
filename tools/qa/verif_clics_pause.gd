extends SceneTree
## Vérification en jeu du menu pause v3 (bug du 2026-12-15 : aucun bouton ne répondait au clic). Lance La Fonderie,
## ouvre la pause par Échap, puis clique à la souris (événements de fenêtre, comme un joueur) au centre de chaque
## entrée : appui dessus puis relâché hors du bouton (aucune action) → « button_down » reçu ou non. Ensuite, vrais clics
## sur Combos, Options et Reprendre, avec captures.
## Linux : BEST_SLAYER_LANG=fr xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 \
##   --audio-driver Dummy --resolution 1920x1080 -s res://tools/qa/verif_clics_pause.gd
## Sortie : lignes « CLIC » et captures pause-clics-*-2026-12-15.png dans production/qa/evidence/.

const DATE := "2026-12-15"
## Chargé au lancement (load) : ses dépendances lisent les autoloads, absents à la compilation de ce script.
var _pause_script: Script
var _pause: CanvasLayer


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(n: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	var file := "pause-clics-%s-%s.png" % [n, DATE]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path("res://production/qa/evidence/" + file)))


func _mouse(pos: Vector2, pressed: Variant) -> void:
	var win := root.get_final_transform() * pos
	var mv := InputEventMouseMotion.new()
	mv.position = win
	mv.global_position = win
	root.push_input(mv)
	if pressed == null:
		return
	var ev := InputEventMouseButton.new()
	ev.button_index = MOUSE_BUTTON_LEFT
	ev.pressed = bool(pressed)
	ev.position = win
	ev.global_position = win
	root.push_input(ev)


func _center(b: Control) -> Vector2:
	return b.get_global_transform_with_canvas() * (b.size * 0.5)


func _click(b: Control) -> void:
	_mouse(_center(b), true)
	await _wait(1)
	_mouse(_center(b), false)
	await _wait(3)


func _escape() -> void:
	var k := InputEventAction.new()
	k.action = "ui_cancel"
	k.pressed = true
	Input.parse_input_event(k)
	await _wait(2)
	k = InputEventAction.new()
	k.action = "ui_cancel"
	k.pressed = false
	Input.parse_input_event(k)
	await _wait(3)


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	_pause_script = load("res://src/ui/pause_menu.gd")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(30)
	for n in current_scene.find_children("*", "CanvasLayer", true, false):
		if n.get_script() == _pause_script:
			_pause = n
	if _pause == null or _pause.get("sheet") == null:
		print("CLIC ERREUR : menu pause introuvable")
		quit(1)
		return
	await _escape()
	print("CLIC pause ouverte : ", (_pause.get("_root") as Control).visible)
	var main := _pause.get("_main") as Control
	var ok := 0
	var total := 0
	for c in main.get_children():
		var b := c as Button
		if b == null or not b.is_visible_in_tree():
			continue
		total += 1
		var downs := [0]
		var f := func() -> void: downs[0] += 1
		b.button_down.connect(f)
		_mouse(_center(b), true)
		await _wait(1)
		_mouse(Vector2(1900, 1060), false)
		await _wait(2)
		b.button_down.disconnect(f)
		ok += 1 if downs[0] > 0 else 0
		print("CLIC « %s » %s%s" % [b.text, "reçu" if downs[0] > 0 else "PERDU", " (désactivé)" if b.disabled else ""])
	print("CLIC bilan %d / %d" % [ok, total])
	_mouse(_center(main.find_child("CombosButton", false, false) as Control), null)
	await _shot("1-survol")
	await _click(main.find_child("CombosButton", false, false) as Control)
	print("CLIC Combos ouvre la liste : ", (_pause.get("_combos") as Control).visible)
	await _shot("2-combos")
	await _escape()
	var options_btn: Button = null
	for c in main.get_children():
		if c is Button and (c as Button).text == TranslationServer.translate("pause.options"):
			options_btn = c
	await _click(options_btn)
	print("CLIC Options ouvre les réglages : ", (_pause.get("_options") as Control).visible)
	await _shot("3-options")
	await _escape()
	await _click(main.get_child(2) as Control)   # Reprendre (0 = titre, 1 = note coop)
	print("CLIC Reprendre ferme la pause : ", not (_pause.get("_root") as Control).visible, " ; jeu en pause : ", paused)
	quit(0 if ok == total else 1)
