extends SceneTree
## Captures du salon du Débordement (« Veillée d'armes », design/ux/salon-pvp.md) :
## - « stage » : le décor 3D seul (`pvp_lobby_stage.gd`), pour régler cadrage et lumières ;
## - sinon l'écran complet (`pvp_lobby_screen.gd`) : repos, focus sur un adversaire, maintien de « Lancer » à 60 %.
## Mode daltonien forcé à « none », langue française, rien d'enregistré.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1920x1080 -s res://tools/qa/capture_salon_pvp.gd -- \
##     [dossier] [stage]
## Fichiers : <dossier>/salon-<vue>.png (défaut : production/qa/evidence/salon-pvp/)

var _out := ""
var _frames := 0
var _stage_only := false
var _stage: Node3D
var _lobby: Control
var _shots: Array = []
var _shot := 0
var _wait := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "res://production/qa/evidence/salon-pvp/"
	_stage_only = args.size() > 1 and args[1] == "stage"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	TranslationServer.set_locale("fr")


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == 2:
		var settings := root.get_node_or_null("Settings")
		if settings != null:
			(settings.get("gameplay") as Dictionary)["language"] = "fr"
			settings.call("apply_language")   # recharge aussi les données (rôles des héros en français)
		if _stage_only:
			_stage = (load("res://src/ui/pvp/pvp_lobby_stage.gd") as Script).new()
			root.add_child(_stage)
			_stage.call("show_slot", 1, "severe", false)
			_stage.call("show_slot", 3, "fantassin", false)
			_stage.call("show_slot", 2, "breche", false)
			_stage.call("show_slot", 4, "demain_9", true)
			_stage.call("focus_slot", 1)
			_shots = ["stage"]
		else:
			_lobby = (load("res://src/ui/pvp_lobby_screen.gd") as Script).new()
			root.add_child(_lobby)
			_lobby.set("roll_seed", 20261218)
			_lobby.set("choices", {1: "severe", 2: "breche", 3: "random", 4: "random"})
			_lobby.call("open", "severe", [])
			_shots = ["repos", "adversaire", "maintien"]
		return false
	if _frames < 120:
		return false
	if _wait == 0:
		_pose(str(_shots[_shot]))
		_wait = 40
		return false
	_wait -= 1
	if _wait == 0:
		var name := "salon-%s.png" % _shots[_shot]
		root.get_viewport().get_texture().get_image().save_png(ProjectSettings.globalize_path(_out.path_join(name)))
		print("capture ", name)
		_shot += 1
		if _shot >= _shots.size():
			return true
		_wait = 0
	return _frames > 6000


func _pose(shot: String) -> void:
	if _lobby == null:
		return
	var cards: Dictionary = _lobby.get("cards")
	match shot:
		"repos":
			(_lobby.get("launch_button") as Control).grab_focus()
		"adversaire":
			(cards[2] as Control).grab_focus()
		"maintien":
			(_lobby.get("launch_button") as Control).grab_focus()
			_lobby.call("set_hold", 0.6)
			_lobby.set_process(false)   # figé à 60 % : sinon la mèche se consume ou retombe pendant la prise
