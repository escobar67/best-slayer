extends SceneTree
## Captures de l'écran de sélection des héros de la coop : vue de l'hôte (équipe de 3, une place libre) et vue d'un
## invité verrouillé. Les données du salon sont posées à la main (aucun réseau).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_selection_coop.gd -- <étiquette> [héros affiché]
## Fichiers : production/qa/evidence/selection-coop-<cas>-<étiquette>.png

const OUT := "res://production/qa/evidence/"

var _tag := "apres"
var _hero := "severe"
var _started := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_tag = args[0]
	if args.size() > 1:
		_hero = args[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(8)
	var img := root.get_viewport().get_texture().get_image()
	var name := "selection-coop-%s-%s.png" % [label, _tag]
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)))


func _run() -> void:
	if _started:
		return
	_started = true
	root.scaling_3d_scale = 0.5
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_selection")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_selection"))
	ps.call("load_profile")
	var game_data: GDScript = load("res://src/core/game_data.gd")
	var waves: Dictionary = game_data.get_domain("arena_waves")
	var screen: Node = (load("res://src/ui/lobby_select_screen.gd") as GDScript).new()
	root.add_child(screen)
	var players := [{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "breche"}, {"slot": 3, "hero_id": _hero}]
	screen.call("apply", {"players": players, "max_players": 4, "ready_slots": [1, 2], "my_slot": 1, "my_hero": "fantassin",
			"locked": false, "is_host": true, "waves": waves, "action_text": "Lancer la partie (joueurs : 3)",
			"action_disabled": true, "mode_text": "Mode : Tranche rapide", "difficulty_text": "Difficulté : Normal",
			"options_text": "", "status_text": "Donne ton adresse à tes amis : 192.168.1.20:7777"})
	await _wait(40)
	await _shot("hote-heros")
	screen.call("_on_choose")   # l'hôte valide son héros : étape 2
	await _wait(80)
	await _shot("hote-reglages")
	screen.call("apply", {"players": players, "max_players": 4, "ready_slots": [1, 2, 3], "my_slot": 3, "my_hero": _hero,
			"locked": true, "is_host": false, "waves": waves, "action_text": "DÉVERROUILLER", "action_disabled": false,
			"mode_text": "", "difficulty_text": "", "options_text": "Tranche rapide · Normal", "status_text": ""})
	await _wait(80)
	await _shot("invite-verrouille")
	screen.call("apply", {"players": players, "max_players": 4, "ready_slots": [1, 2], "my_slot": 3, "my_hero": _hero,
			"locked": false, "is_host": false, "waves": waves, "action_text": "VERROUILLER", "action_disabled": false,
			"mode_text": "", "difficulty_text": "", "options_text": "Tranche rapide · Normal", "status_text": ""})
	await _wait(80)
	await _shot("invite-heros")
	quit()
