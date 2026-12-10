extends SceneTree
## Preuve « mise à mort qui vide la vague » (audit AAA 2026-12-09, impacts) : le Fantassin tue un Faucheur seul, puis
## `Feedback.wave_finale()` est appelé comme à la fin d'une vague (`wave_manager.gd > _end_wave`). Mode « off » : même
## mise à mort sans ponctuation (rendu d'avant). Captures depuis la caméra de jeu.
## xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_fin_de_vague.gd -- <dossier> on|off
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
var _out := ""
var _mode := "on"
var _player: Node3D


func _initialize() -> void:
	var a := OS.get_cmdline_user_args()
	_out = a[0]
	_mode = a[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	img.save_jpg(_out + "/fin-de-vague-%s-%s.jpg" % [_mode, name], 0.92)


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(_out)
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 0.05)
	arena.add_child(e)
	e.global_position = _player.global_position + fwd * 1.8
	await _wait(20)
	e.set_physics_process(false)   # l'ennemi reste devant la caméra pour la photo
	e.global_position = _player.global_position + fwd * 1.6
	var fb: Node = root.get_node("Feedback")
	var yaw := float(_player.get("pivot").rotation.y)
	for i in 90:
		if bool(e.get("is_dead")):
			break
		_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, yaw, InputFrame.ATTACK if i % 6 == 0 else 0))
		await physics_frame
	if not bool(e.get("is_dead")):
		# Coup final porté par le héros (même chemin que le combat : Combat.hit, source = héros)
		load("res://src/gameplay/combat/combat.gd").call("hit", e, 9999.0, _player.global_position, 4.0, {"source": _player, "team": "hero"})
	print("KILLED dead=", e.get("is_dead"), " last=", fb.get("_last_kill"))
	var played := false
	if _mode == "on":
		played = bool(fb.call("wave_finale"))
	print("FINALE mode=", _mode, " played=", played, " frozen=", fb.call("is_frozen"))
	await _shot("1-impact")
	await _wait(5)
	await _shot("2-plus-80ms")
	await _wait(12)
	await _shot("3-onde")
	quit()
