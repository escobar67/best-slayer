extends SceneTree
## Captures du lot « forge et armes » (2026-11-12) :
##   severe-orbite-*      : 8 croissants en chaîne autour de Sévère (gros plan, trois instants : motifs différents)
##   severe-volee         : 8 croissants, caméra de jeu, une volée qui part en file
##   fantassin-epee       : épée fine qui brille (gros plan), puis avec la rallonge d'énergie, puis un coup
##   forge-<héros>        : écran du Forgeron (voies du héros avec leur effet avant → après)
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 --audio-driver Dummy -s res://tools/qa/capture_forge_armes.gd
## Fichiers : production/qa/evidence/forge-armes-<sujet>-<date>.png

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
	print("SHOT ", label, " ", img.save_png(ProjectSettings.globalize_path(OUT + "forge-armes-%s-%s.png" % [label, DATE])))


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
	await _severe()
	await _fantassin()
	for hero in ["fantassin", "breche", "severe", "demain_9"]:
		await _forge(hero)
	quit()


func _severe() -> void:
	await _open(HUB, "severe", true)
	_player.call("add_item", {"id": "capture_croissants", "stats": {"crescent_count_add": 6}})
	await _ticks(30)
	await _shot("severe-orbite-a", 3.4, 1.8, 1.7)
	await _ticks(100)
	await _shot("severe-orbite-b", 3.4, 1.8, 1.7)
	await _ticks(100)
	await _shot("severe-orbite-c", 3.4, 1.8, 1.7)
	await _open(HUB, "severe", false)
	_player.call("add_item", {"id": "capture_croissants", "stats": {"crescent_count_add": 6}})
	await _ticks(40)
	await _ticks(1, InputFrame.ATTACK)
	await _ticks(13)
	await _shot("severe-volee")


func _fantassin() -> void:
	await _open(HUB, "fantassin", true)
	await _ticks(40)
	await _shot("fantassin-epee", 2.4, 1.3, 1.5)
	_player.call("add_item", {"id": "capture_rallonge", "stats": {"sword_reach_mult": 0.65}})
	await _ticks(10)
	await _shot("fantassin-rallonge", 2.6, 1.4, 1.5)
	await _open(ARENA, "fantassin", false)
	_player.set("_hurt_left", 9999.0)
	_player.call("add_item", {"id": "capture_rallonge", "stats": {"sword_reach_mult": 0.65}})
	await _ticks(40)
	await _ticks(6, InputFrame.ATTACK)
	await _shot("fantassin-coup-rallonge")


func _forge(hero: String) -> void:
	await _open(ARENA, hero, false)
	_player.set("_hurt_left", 9999.0)
	var director: Node = current_scene.get_node("WaveManager")
	director.call("_enter", director.Phase.BREAK)
	var server: Node = current_scene.get_node("MatchServer")
	var first := str((server.call("forge_offer")["tracks"] as Array)[0]["id"])
	server.call("restore", {"forge": {"gold": 400, "ferrite": 12, "bones": 1, "tracks": {first: 1}}})
	var shop: Node = current_scene.get_node("HUD/ForgeShop")
	shop.call("open")
	await _wait(20)
	await _shot("forge-" + hero)
	shop.call("_close")
