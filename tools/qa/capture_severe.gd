extends SceneTree
## Captures de Sévère : repos, déplacement, élévation, attaque aérienne, combo, dash.
## Deux passes : caméra de jeu (preuves dans production/qa/evidence/) puis gros plan de contrôle des poses.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_severe.gd

const OUT := "res://production/qa/evidence/"
const SCENE := "res://src/levels/hub/hub.tscn"  # hub : pas d'ennemis pendant les captures
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var _player: CharacterBody3D
var _close: Camera3D


func _initialize() -> void:
	_run.call_deferred()


func _ticks(count: int, buttons := 0, move := Vector2.ZERO) -> void:
	for i in count:
		_player.submit_frame(InputFrame.make(0, move, _player.pivot.rotation.y, buttons if i == 0 else 0))
		await physics_frame


func _shot(label: String) -> void:
	if _close:
		var facing: Vector3 = -_player.body.global_basis.z
		_close.global_position = _player.global_position + facing * 3.4 + facing.cross(Vector3.UP) * 2.0 + Vector3.UP * 1.5
		_close.look_at(_player.global_position + Vector3.UP * 1.15)
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "severe-%s-%s2026-11-11.png" % [label, "gros-plan-" if _close else ""]
	print("SHOT ", label, " ", img.save_png(ProjectSettings.globalize_path(path)))


func _run() -> void:
	root.get_node("MatchSettings").set("hero", "severe")
	for close_up in [false, true]:
		change_scene_to_file(SCENE)
		for i in 40:
			await process_frame
		_player = get_first_node_in_group("player") as CharacterBody3D
		_close = null
		if close_up:
			_close = Camera3D.new()
			_close.fov = 45.0
			root.add_child(_close)
			_close.current = true
		await _ticks(50)
		await _shot("repos")
		await _ticks(34, 0, Vector2(0.0, -1.0))
		await _shot("deplacement")
		await _ticks(30)
		await _ticks(16, InputFrame.JUMP)
		await _shot("elevation")
		await _ticks(7, InputFrame.ATTACK)
		await _shot("attaque-aerienne-armement")
		await _ticks(4)
		await _shot("attaque-aerienne-onde")
		await _ticks(90)
		await _ticks(7, InputFrame.ATTACK)
		await _shot("combo")
		await _ticks(70)
		await _ticks(4, InputFrame.DASH, Vector2(0, -1))
		await _shot("dash")
		await _ticks(60)
		await _ticks(12, InputFrame.SKILL)
		await _shot("sceau")
		if _close:
			_close.queue_free()
	quit()
