extends SceneTree
## Captures des armes des héros (épée du Fantassin, remparts de Brèche, croissants de Sévère) et de leurs effets.
## Deux passes par héros : gros plan dans le hub (rendu de l'arme, aura), puis caméra de jeu dans l'arène (coups).
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_weapons.gd

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-12"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const HEROES := ["fantassin", "breche", "severe"]

var _player: CharacterBody3D
var _close: Camera3D
var _hero := ""


func _initialize() -> void:
	_run.call_deferred()


func _ticks(count: int, buttons := 0, move := Vector2.ZERO) -> void:
	for i in count:
		_player.submit_frame(InputFrame.make(0, move, _player.pivot.rotation.y, buttons if i == 0 else 0))
		await physics_frame


func _shot(label: String, distance := 2.6, side := 1.4, height := 1.5) -> void:
	if _close:
		var facing: Vector3 = -_player.body.global_basis.z
		_close.global_position = _player.global_position + facing * distance + facing.cross(Vector3.UP) * side + Vector3.UP * height
		_close.look_at(_player.global_position + Vector3.UP * 1.1)
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "arme-%s-%s-%s%s.png" % [_hero, label, "gros-plan-" if _close else "", DATE]
	print("SHOT ", _hero, " ", label, " ", img.save_png(ProjectSettings.globalize_path(path)))


func _load(scene: String, close_up: bool) -> void:
	change_scene_to_file(scene)
	for i in 45:
		await process_frame
	_player = get_first_node_in_group("player") as CharacterBody3D
	if _close:
		_close.queue_free()
	_close = null
	if close_up:
		_close = Camera3D.new()
		_close.fov = 42.0
		root.add_child(_close)
		_close.current = true


func _run() -> void:
	for hero: String in HEROES:
		_hero = hero
		root.get_node("MatchSettings").set("hero", hero)
		await _load("res://src/levels/hub/hub.tscn", true)
		await _ticks(40)
		await _shot("repos")
		await _shot("dos", -2.6, 1.2, 1.6)
		await _ticks(6, InputFrame.ATTACK)
		await _shot("coup")
		await _load("res://src/levels/arena/arena.tscn", false)
		await _ticks(40)
		await _shot("repos")
		await _ticks(5, InputFrame.ATTACK)
		await _shot("coup-1")
		await _ticks(24)
		await _ticks(5, InputFrame.ATTACK)
		await _shot("coup-2")
		await _ticks(24)
		await _ticks(7, InputFrame.ATTACK)
		await _shot("coup-3")
		await _ticks(50)
		await _ticks(10, InputFrame.SKILL)
		await _shot("competence")
	quit()
