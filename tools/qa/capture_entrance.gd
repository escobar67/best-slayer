extends SceneTree
## Captures de l'arrivée, de la mort, de la réapparition et de la relève d'un héros, depuis la caméra de jeu
## (cadrage 2026-11-25). Ne pas lancer en même temps que la suite de tests (profil joueur partagé).
## Second argument : « arrivee » (défaut) ou « suite » (mort puis relève).
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_entrance.gd -- <héros>
## Fichiers : production/qa/evidence/entree-<héros>-<étape>-2026-11-25.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-25"
const SEED := 20261125

var _hero := "fantassin"
var _part := "arrivee"
var _player: CharacterBody3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = str(args[0])
	if args.size() > 1:
		_part = str(args[1])
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(2)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", label, " err=", img.save_png(ProjectSettings.globalize_path(OUT + "entree-%s-%s-%s.png" % [_hero, label, DATE])))


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", _hero)
	settings.set("seed", SEED)
	settings.set("intro", true)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(30)
	_player = get_first_node_in_group("player") as CharacterBody3D
	var ent: Node = _player.get_node("HeroEntrance")
	var total := float(ent.call("length_of", "arrival"))
	print("ARRIVAL length ", total, " active ", ent.call("is_active"))
	if _part == "arrivee":
		# Arrivée : on rejoue pour la capturer à des instants réguliers
		ent.call("play", "arrival")
		var shots := 0
		for frac in [0.25, 0.45, 0.7]:
			var target: float = total * frac
			while float(ent.get("_time")) < target:
				await process_frame
			await _shot("arrivee-%d" % int(frac * 100))
			shots += 1
		await _wait(int(total * 60.0))
		await _shot("arrivee-fin")
		quit()
		return
	# Mort
	_player.call("_die")
	await _wait(40)
	await _shot("mort")
	# Relève
	_player.call("respawn", _player.global_position, 1.0, 0.5)
	await _wait(20)
	await _shot("releve-debut")
	await _wait(40)
	await _shot("releve-milieu")
	await _wait(90)
	await _shot("releve-fin")
	quit()
