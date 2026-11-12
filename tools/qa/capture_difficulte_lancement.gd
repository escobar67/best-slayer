extends SceneTree
## Captures du lot « éclats de Sévère, boomerangs, difficulté et lancement » (2026-11-12) :
##   severe-eclats-*    : 8 éclats d'obsidienne autour de Sévère (gros plan), puis une volée (caméra de jeu)
##   fantassin-lames    : Fantassin avec 5 lames boomerang lancées en éventail (caméra de jeu)
##   menu-titre         : écran titre (« Lancer une partie »)
##   menu-lancement-*   : écran de lancement (héros, mode, difficulté, graine), en Normal puis en Cauchemar
##   hub-porte          : Porte de l'Arène du hub avec le choix de difficulté
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 --audio-driver Dummy -s res://tools/qa/capture_difficulte_lancement.gd [-- sujet]
## Fichiers : production/qa/evidence/lancement-<sujet>-<date>.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-12"
const HUB := "res://src/levels/hub/hub.tscn"
const ARENA := "res://src/levels/arena/arena.tscn"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var _player: CharacterBody3D
var _close: Camera3D


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _ticks(count: int, buttons := 0) -> void:
	for i in count:
		_player.submit_frame(InputFrame.make(0, Vector2.ZERO, _player.pivot.rotation.y, buttons if i == 0 else 0))
		await physics_frame


func _shot(label: String, distance := 3.0, side := 1.6, height := 1.6, look := 1.1) -> void:
	if _close:
		var facing: Vector3 = -_player.body.global_basis.z
		_close.global_position = _player.global_position + facing * distance + facing.cross(Vector3.UP) * side + Vector3.UP * height
		_close.look_at(_player.global_position + Vector3.UP * look)
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", label, " ", img.save_png(ProjectSettings.globalize_path(OUT + "lancement-%s-%s.png" % [label, DATE])))


func _open(scene: String, hero: String, close_up: bool) -> void:
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file(scene)
	await _wait(45)
	_player = get_first_node_in_group("player") as CharacterBody3D
	if _close:
		_close.queue_free()
	_close = null
	if close_up:
		_close = Camera3D.new()
		_close.fov = 45.0
		root.add_child(_close)
		_close.current = true


func _run() -> void:
	var only: PackedStringArray = OS.get_cmdline_user_args()
	for subject: String in ["severe", "fantassin", "menu", "hub"]:
		if only.is_empty() or only.has(subject):
			await call("_" + subject)
	quit()


func _severe() -> void:
	await _open(HUB, "severe", true)
	_player.call("add_item", {"id": "capture_croissants", "stats": {"crescent_count_add": 6}})
	await _ticks(30)
	await _shot("severe-eclats-a", 3.4, 1.8, 1.7)
	await _ticks(100)
	await _shot("severe-eclats-b", 2.2, 1.0, 1.5)
	await _open(HUB, "severe", false)
	_player.call("add_item", {"id": "capture_croissants", "stats": {"crescent_count_add": 6}})
	await _ticks(40)
	await _ticks(1, InputFrame.ATTACK)
	await _ticks(13)
	await _shot("severe-volee")


func _fantassin() -> void:
	await _open(HUB, "fantassin", false)
	_player.call("add_item", {"id": "capture_lames", "stats": {"blade_count_add": 4}})
	await _ticks(30)
	await _ticks(1, InputFrame.SKILL)
	await _ticks(9)
	await _shot("fantassin-lames")


func _menu() -> void:
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(30)
	var menu: Node = current_scene
	await _shot_ui("menu-titre")
	menu.call("_open_launch")
	menu.call("_set_difficulty", "normal")
	await _wait(20)
	await _shot_ui("menu-lancement-normal")
	menu.call("_select_hero", "severe")
	menu.call("_set_mode", "tranche")
	menu.call("_set_difficulty", "cauchemar")
	await _wait(20)
	await _shot_ui("menu-lancement-cauchemar")
	root.get_node("MatchSettings").set("difficulty", "normal")


func _hub() -> void:
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file(HUB)
	await _wait(45)
	current_scene.call("_on_station_used", "arena_door")
	await _wait(10)
	await _shot_ui("hub-porte")


func _shot_ui(label: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", label, " ", img.save_png(ProjectSettings.globalize_path(OUT + "lancement-%s-%s.png" % [label, DATE])))
