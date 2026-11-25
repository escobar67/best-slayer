extends SceneTree
## Captures de l'écran de chargement : solo (héros de MatchSettings) et coop à 4 joueurs.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_chargement.gd -- <étiquette> [taille d'interface en %]
## Fichiers : production/qa/evidence/chargement-<cas>-<étiquette>.png

const OUT := "res://production/qa/evidence/"

var _tag := "apres"
var _scale := 0
var _started := false
var LoadingScreen: GDScript   # chargé à l'exécution : les autoloads ne sont pas visibles à la compilation d'un script `-s`


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_tag = args[0]
	if args.size() > 1:
		_scale = int(args[1])
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(6)
	var img := root.get_viewport().get_texture().get_image()
	var name := "chargement-%s-%s.png" % [label, _tag]
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)))


func _run() -> void:
	if _started:
		return
	_started = true
	LoadingScreen = load("res://src/ui/loading_screen.gd")
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_chargement")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_chargement"))
	ps.call("load_profile")
	var ms: Node = root.get_node("MatchSettings")
	ms.set("hero", "severe")
	ms.set("mode", "tranche")
	ms.set("difficulty", "normal")
	var solo: Node = LoadingScreen.begin(self, LoadingScreen.solo_info())
	solo.set("_raw", 0.45)
	await _wait(30)
	await _shot("solo")
	solo.queue_free()
	await _wait(4)
	var players := [{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "breche"},
			{"slot": 3, "hero_id": "severe"}, {"slot": 4, "hero_id": "demain_9"}]
	var coop: Node = LoadingScreen.begin(self, {"mode": "complete", "difficulty": "hard", "players": players, "my_slot": 2})
	coop.set("_raw", 0.8)
	await _wait(60)
	await _shot("coop4")
	coop.call("_on_swapped")
	coop.set("hold", func() -> bool: return true)
	await _wait(30)
	await _shot("coop4-attente")
	quit()
