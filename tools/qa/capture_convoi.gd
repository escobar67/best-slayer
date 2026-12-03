extends SceneTree
## Convoi Écrasé (GDD Événements aléatoires, R2) depuis la caméra de jeu : 1) l'épave et sa colonne d'or, invite au
## contact ; 2) escorte en cours (le convoi a avancé vers le centre) ; 3) pillage : anneaux de l'embuscade, puis ennemis.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --fixed-fps 30 -s res://tools/qa/capture_convoi.gd -- [héros] [cour|radome]
## Sortie : production/qa/evidence/convoi-ecrase-2026-12-03/<héros>-<n°>-<moment>.jpg

const OUT := "res://production/qa/evidence/convoi-ecrase-2026-12-03/"
const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")

var _hero := "fantassin"
var _map := "cour"
var _player: Node3D
var _n := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = args[0]
	if args.size() > 1:
		_map = args[1]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	var file := "%s-%02d-%s" % [_hero, _n, name]
	img.save_jpg(ProjectSettings.globalize_path(OUT + file + ".jpg"), 0.9)
	print("SHOT ", file)


## Héros à `back` m derrière le convoi (côté opposé à sa route), caméra tournée vers lui.
func _face(convoy: Node3D, to: Vector3, back: float) -> void:
	var dir := to - convoy.global_position
	dir.y = 0.0
	dir = dir.normalized() if dir.length() > 0.01 else Vector3.FORWARD
	_player.global_position = convoy.global_position - dir * back + Vector3(0.0, 0.2, 0.0)
	var d := convoy.global_position - _player.global_position
	(_player.get("pivot") as Node3D).rotation.y = atan2(-d.x, -d.z)


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var settings := root.get_node("MatchSettings")
	settings.set("mutators", "off")
	settings.set("hero", _hero)
	settings.set("map", _map)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	await _frames(12)
	var arena := current_scene
	var wm := arena.get_node("WaveManager")
	wm.set("current_wave", 3)
	wm.call("_enter", 2)   # pause après la vague 3
	_player = get_first_node_in_group("player") as Node3D
	(_player.get("camera") as Camera3D).make_current()
	var director: Node = wm.get("events")
	director.set("event_wave", 3)
	director.call("start_event", "convoi_ecrase")
	var convoy := director.call("convoy") as Node3D
	var to: Vector3 = director.get("convoy_to")
	# 1) L'épave, de loin puis au contact
	_face(convoy, to, 9.0)
	await _frames(20)
	await _shot("epave-de-loin")
	_face(convoy, to, 2.0)
	await _frames(15)
	await _shot("invite-au-contact")
	# 2) Escorte : le héros suit le convoi quelques secondes
	for i in 150:
		_face(convoy, to, 3.0)
		await physics_frame
	await _frames(4)
	print("PROGRESS ", director.get("convoy_progress"))
	await _shot("escorte-en-cours")
	# 3) Pillage : embuscade annoncée, puis surgie
	_face(convoy, to, 7.0)
	await _frames(4)
	director.call("request_loot", _player)
	await _frames(6)
	await _shot("embuscade-annoncee")
	await _frames(30)
	await _shot("embuscade")
	quit()
