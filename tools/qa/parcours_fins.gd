extends SceneTree
## Écrans de fin par les VRAIS boutons (audit du 2026-11-30, priorité 5 : l'audit avait émis `hub_requested` à la main).
## Trois parties lancées comme depuis le menu (écran de chargement, Cour des Astres) ; chaque fin passe par une vraie
## entrée envoyée à la fenêtre, jamais par un appel de fonction de l'écran :
##   1. défaite par le temps → appuis pendant le verrou (rien ne doit partir) → clic souris sur « Rejouer »
##   2. victoire → touche Échap → hub
##   3. défaite → flèche droite puis Entrée (manette / clavier) → hub
## Après chaque action : scène attendue, plus de pause, `Engine.time_scale` à 1, partie neuve (phase, éliminations).
## Ligne « FINS OK n/n » à la fin ; toute vérification ratée imprime « FINS ÉCHEC … » et le code de sortie vaut 1.
## Linux : <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/parcours_fins.gd
## Captures (xvfb-run, --rendering-driver opengl3) : ajouter `-- captures` (vérifie aussi la capture de la souris) ; sortie
## production/qa/evidence/fins-boutons-2026-12-02/.

const ARENA_KEY := "cour"
const HUB := "res://src/levels/hub/hub.tscn"
const DIR := "res://production/qa/evidence/fins-boutons-2026-12-02/"

var _ok := 0
var _checks := 0
var _shots := false
var _shot_n := 0


func _initialize() -> void:
	_run.call_deferred()


func _check(label: String, cond: bool) -> void:
	_checks += 1
	if cond:
		_ok += 1
		print("FINS ok : ", label)
	else:
		print("FINS ÉCHEC : ", label)


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	if not _shots:
		return
	await _frames(2)
	_shot_n += 1
	var img := root.get_viewport().get_texture().get_image()
	var file := "%02d-%s.jpg" % [_shot_n, name]
	print("FINS image ", file, " ", img.save_jpg(ProjectSettings.globalize_path(DIR + file), 0.85))


func _run() -> void:
	_shots = OS.get_cmdline_user_args().has("captures")
	if _shots:
		DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(DIR))
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("map", ARENA_KEY)
	settings.set("seed", 4242)
	settings.set("mode", "complete")
	settings.set("intro", false)
	var maps: Dictionary = (load("res://src/core/game_data.gd") as GDScript).get_domain("arena_maps")
	var arena := str((load("res://src/core/map_catalog.gd") as GDScript).scene(maps, ARENA_KEY))
	var loading := load("res://src/ui/loading_screen.gd") as GDScript
	loading.launch(self, arena, loading.solo_info())
	await _until_arena(arena)

	# 1. Défaite → appuis pendant le verrou → clic sur « Rejouer »
	var first_id := current_scene.get_instance_id()
	await _play_a_little()
	_server().call("lose", "time")
	var screen := await _end_screen()
	_check("défaite : écran de fin affiché", screen != null)
	if screen == null:
		return _finish()
	await _shot("defaite")
	_tap_key(KEY_ENTER)
	_click(screen.get("replay_button") as Button)
	await _frames(3)
	_check("défaite : rien ne part pendant le verrou", current_scene.get_instance_id() == first_id and not bool(screen.get("answered")))
	await _until_unlocked(screen)
	await _shot("defaite-deverrouillee")
	_click(screen.get("replay_button") as Button)
	await _until_new_scene(first_id)
	_check("Rejouer (clic) : nouvelle arène chargée", current_scene != null and current_scene.get_instance_id() != first_id
			and current_scene.scene_file_path == arena)
	await _frames(30)
	_check_fresh_match("Rejouer")
	await _shot("rejouer-arene-neuve")

	# 2. Victoire → Échap → hub
	var second_id := current_scene.get_instance_id()
	await _play_a_little()
	_server().call("win")
	screen = await _end_screen()
	_check("victoire : écran de fin affiché", screen != null)
	if screen == null:
		return _finish()
	await _until_unlocked(screen)
	await _shot("victoire")
	_tap_action("ui_cancel")
	await _until_new_scene(second_id)
	await _frames(20)
	_check("Échap après victoire : hub", current_scene != null and current_scene.scene_file_path == HUB)
	_check("hub : jeu sans pause ni ralenti", not paused and is_equal_approx(Engine.time_scale, 1.0))
	await _shot("hub-apres-victoire")

	# 3. Défaite → flèche droite + Entrée → hub
	loading.launch(self, arena, loading.solo_info())
	await _until_arena(arena)
	var third_id := current_scene.get_instance_id()
	await _play_a_little()
	_server().call("lose", "time")
	screen = await _end_screen()
	await _until_unlocked(screen)
	var replay := screen.get("replay_button") as Button
	var hub_button := screen.get("hub_button") as Button
	_check("focus sur « Rejouer » au déverrouillage", replay.has_focus())
	_tap_action("ui_right")
	await _frames(2)
	_check("flèche droite : focus sur « Hub »", hub_button.has_focus())
	_tap_action("ui_accept")
	await _until_new_scene(third_id)
	await _frames(20)
	_check("Entrée sur « Hub » : hub", current_scene != null and current_scene.scene_file_path == HUB)
	_check("hub : jeu sans pause ni ralenti (2)", not paused and is_equal_approx(Engine.time_scale, 1.0))
	_finish()


func _finish() -> void:
	print("FINS %s %d/%d" % ["OK" if _ok == _checks else "ÉCHEC", _ok, _checks])
	quit(0 if _ok == _checks else 1)


func _server() -> Node:
	var waves := current_scene.find_child("WaveManager", true, false)
	return waves.get("server") as Node


func _hud() -> Node:
	return current_scene.find_child("HUD", true, false)


func _until_arena(path: String) -> void:
	for i in 900:
		await process_frame
		var screen: Variant = (load("res://src/ui/loading_screen.gd") as GDScript).get("current")
		if current_scene != null and current_scene.scene_file_path == path and get_first_node_in_group("player") != null \
				and (screen == null or not is_instance_valid(screen)):
			break
	await _frames(20)


func _until_new_scene(old_id: int) -> void:
	for i in 900:
		await process_frame
		if current_scene != null and current_scene.get_instance_id() != old_id and current_scene.is_node_ready():
			return


## Quelques secondes de jeu (offres de niveau choisies), pour que la fin arrive dans une vraie partie.
func _play_a_little() -> void:
	for i in 90:
		_close_offer()
		await physics_frame


func _close_offer() -> void:
	var ui := current_scene.get_node_or_null("LevelUpUI") if current_scene != null else null
	if paused and ui and bool(ui.get("_open")):
		ui.set("_opened_ms", -100000)
		ui.call("_pick", 0)


func _end_screen() -> Node:
	for i in 600:
		var hud := _hud()
		var screen: Variant = hud.get("end_screen") if hud != null else null
		if screen != null and is_instance_valid(screen):
			return screen
		await process_frame
	return null


## Le verrou se compte en temps réel (`Time.get_ticks_msec`) : avec `--fixed-fps`, les images vont plus vite que
## l'horloge, d'où une attente bornée en millisecondes et non en images.
func _until_unlocked(screen: Node) -> void:
	var start := Time.get_ticks_msec()
	while Time.get_ticks_msec() - start < 8000:
		if bool(screen.get("unlocked")):
			break
		await process_frame
	await _frames(2)


## Clic gauche réel au centre du bouton, envoyé à la fenêtre (comme la souris du joueur).
func _click(button: Button) -> void:
	var at := button.get_global_rect().get_center()
	var xform := button.get_viewport().get_screen_transform()
	at = xform * at
	for pressed: bool in [true, false]:
		var e := InputEventMouseButton.new()
		e.button_index = MOUSE_BUTTON_LEFT
		e.pressed = pressed
		e.position = at
		e.global_position = at
		root.push_input(e)


func _tap_key(key: Key) -> void:
	for pressed: bool in [true, false]:
		var e := InputEventKey.new()
		e.keycode = key
		e.physical_keycode = key
		e.pressed = pressed
		root.push_input(e)


func _tap_action(action: String) -> void:
	for pressed: bool in [true, false]:
		var e := InputEventAction.new()
		e.action = action
		e.pressed = pressed
		root.push_input(e)


func _check_fresh_match(label: String) -> void:
	var server := _server()
	var hud := _hud()
	_check(label + " : partie en cours (pas finie)", server != null and not bool(server.call("is_over")))
	_check(label + " : éliminations remises à 0", server != null and int(server.get("kills")) == 0)
	_check(label + " : plus d'écran de fin", hud != null and hud.get("end_screen") == null)
	_check(label + " : jeu sans pause ni ralenti", not paused and is_equal_approx(Engine.time_scale, 1.0))
	if _shots:   # avec une vraie fenêtre seulement (le serveur d'affichage headless ne capture pas la souris)
		_check(label + " : souris recapturée pour la caméra", Input.mouse_mode == Input.MOUSE_MODE_CAPTURED)
