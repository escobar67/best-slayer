extends SceneTree
## Saccades de première utilisation (audit du 2026-11-13) : coût de l'image où une action a lieu pour la première fois,
## comparé à la deuxième fois. Une grosse différence = chargement ou création de ressource pendant le combat.
## Linux : <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/bench_hitch.gd -- <héros>

const ARENA := "res://src/levels/arena/arena.tscn"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const TYPES := ["faucheur", "tireur", "tank", "petard"]

var _player: CharacterBody3D
var _manager: Node


func _initialize() -> void:
	_run.call_deferred()


func _step(buttons := 0, move := Vector2.ZERO) -> float:
	_player.set("_hurt_ticks", 600)
	if paused:
		var srv := current_scene.get_node_or_null("MatchServer")
		if srv:
			srv.call("set_paused", false)
		paused = false
	_player.submit_frame(InputFrame.make(0, move, _player.pivot.rotation.y, buttons))
	var start := Time.get_ticks_usec()
	await physics_frame
	await process_frame
	return (Time.get_ticks_usec() - start) / 1000.0


## Coût max des `frames` images qui suivent l'action.
func _action(buttons: int, frames := 20, move := Vector2.ZERO) -> float:
	var worst := await _step(buttons, move)
	for i in frames:
		worst = maxf(worst, await _step())
	return worst


func _run() -> void:
	var hero := "fantassin"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		hero = str(args[0])
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file(ARENA)
	for i in 30:
		await process_frame
	_player = get_first_node_in_group("player") as CharacterBody3D
	_manager = current_scene.get_node("WaveManager")
	_manager.call("_enter", _manager.Phase.BREAK)
	_manager.set_physics_process(false)
	for i in 60:
		await _step()
	var base := 0.0
	for i in 60:
		base = maxf(base, await _step())
	print("HITCH %s repos (pire image) %.1f ms" % [hero, base])
	for pass_i in 2:
		var tag := "1re" if pass_i == 0 else "2e "
		print("HITCH %s %s attaque     %.1f ms" % [hero, tag, await _action(InputFrame.ATTACK, 40)])
		print("HITCH %s %s competence  %.1f ms" % [hero, tag, await _action(InputFrame.SKILL, 90)])
		print("HITCH %s %s dash        %.1f ms" % [hero, tag, await _action(InputFrame.DASH, 30, Vector2(0, 1))])
		print("HITCH %s %s saut        %.1f ms" % [hero, tag, await _action(InputFrame.JUMP, 50)])
		_player.call("add_ult_charge", 1000.0)
		print("HITCH %s %s ultime      %.1f ms" % [hero, tag, await _action(InputFrame.ULTIMATE, 120)])
		for type: String in TYPES:
			var pos: Vector3 = _player.global_position + Vector3(12, 0, 0).rotated(Vector3.UP, randf() * TAU)
			var start := Time.get_ticks_usec()
			_manager.call("_spawn_enemy", {"type": type, "elite": false, "affix": ""}, pos)
			var spawn_ms := (Time.get_ticks_usec() - start) / 1000.0
			print("HITCH %s %s apparition %-8s %.1f ms (+ image %.1f ms)" % [hero, tag, type, spawn_ms, await _step()])
		for i in 120:
			await _step()
		# Montée de niveau (écran des cartes)
		var start_lv := Time.get_ticks_usec()
		_player.emit_signal("leveled_up", 2 + pass_i)
		print("HITCH %s %s niveau      %.1f ms" % [hero, tag, (Time.get_ticks_usec() - start_lv) / 1000.0])
		for i in 10:
			await _step()
		var ui := current_scene.get_node_or_null("LevelUpUI")
		if ui and bool(ui.get("_open")):
			ui.set("_opened_ms", -100000)
			ui.call("_pick", 0)
		for e in get_nodes_in_group("enemy"):
			e.queue_free()
		for i in 30:
			await _step()
	quit()
