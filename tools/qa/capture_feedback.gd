extends SceneTree
## Captures du feedback depuis la caméra de jeu (stories feedback-002 et feedback-005).
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_feedback.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_feedback.gd
## Argument facultatif après « -- » : numbers | telegraph | hurt (défaut : tout).

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-11"
const ENEMY := "res://src/gameplay/enemies/enemy.tscn"
const RANGED := "res://src/gameplay/enemies/enemy_ranged.tscn"
const PETARD := "res://src/gameplay/enemies/petard.tscn"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(OUT + name))
	print("SHOT ", name, " ", err, " ", img.get_size())


func _what() -> String:
	var args := OS.get_cmdline_user_args()
	return str(args[0]) if args.size() > 0 else "all"


func _run() -> void:
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(30)
	var arena := current_scene
	var wm := arena.get_node_or_null("WaveManager")
	if wm != null:
		wm.set_process(false)
		wm.set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	var what := _what()
	if what in ["all", "numbers"]:
		await _numbers(arena, player, fwd, right)
	if what in ["all", "telegraph"]:
		await _telegraphs(arena, player, fwd, right)
	if what in ["all", "hurt"]:
		await _hurt(player)
	quit()


func _spawn(arena: Node, path: String, pos: Vector3) -> Node3D:
	var e := (load(path) as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	e.global_position = pos
	e.set("max_health", 9999.0)
	e.set("health", 9999.0)
	e.set_physics_process(false)
	return e


func _numbers(arena: Node, player: Node3D, fwd: Vector3, right: Vector3) -> void:
	var combat := load("res://src/gameplay/combat/combat.gd")
	var types := ["physique", "feu", "foudre", "faille", "physique"]
	var crits := [false, false, false, false, true]
	var enemies: Array = []
	for i in types.size():
		var pos := player.global_position + fwd * 6.0 + right * (float(i) - 2.0) * 2.2
		enemies.append(_spawn(arena, ENEMY, pos))
	await _wait(25)
	for i in types.size():
		combat.call("hit", enemies[i], 20.0, player.global_position, 0.0,
				{"team": "hero", "type": types[i], "is_crit": crits[i], "crit_damage": 2.0})
	# Regroupement : 8 coups rapides sur la cible du milieu (foudre)
	for k in 7:
		combat.call("hit", enemies[2], 6.0, player.global_position, 0.0, {"team": "hero", "type": "foudre"})
	await _wait(2)  # rendu logiciel (xvfb) : ~0,25 s par image, les chiffres vivent 0,6 s
	_shot("feedback-numbers-%s.png" % DATE)
	for e in enemies:
		(e as Node).queue_free()
	await _wait(40)


func _telegraphs(arena: Node, player: Node3D, fwd: Vector3, right: Vector3) -> void:
	var list := [[ENEMY, -3.0], [RANGED, 0.0], [PETARD, 3.0]]
	var spawned: Array = []
	for entry: Array in list:
		var e := _spawn(arena, str(entry[0]), player.global_position + fwd * 7.0 + right * float(entry[1]))
		spawned.append(e)
	await _wait(30)
	for e: Node in spawned:
		if e.has_method("set_phase"):
			e.call("set_phase", 1)  # MOVE
			e.call("set_phase", 2)  # WINDUP
	await _wait(8)
	_shot("feedback-telegraphs-%s.png" % DATE)
	# Élite qui prépare derrière le héros : flèche hors champ
	var behind := _spawn(arena, ENEMY, player.global_position - fwd * 6.0 + right * 3.0)
	behind.set("is_elite", true)
	await _wait(30)
	behind.call("set_phase", 1)
	behind.call("set_phase", 2)
	await _wait(8)
	_shot("feedback-offscreen-%s.png" % DATE)
	for e: Node in spawned:
		e.queue_free()
	behind.queue_free()
	await _wait(30)


func _hurt(player: Node3D) -> void:
	var combat := load("res://src/gameplay/combat/combat.gd")
	player.set("max_health", 9999.0)
	player.set("health", 9999.0)
	combat.call("hit", player, 25.0, player.global_position + Vector3(2, 0, 0), 2.0, {"team": "enemy"})
	await _wait(4)
	_shot("feedback-hurt-%s.png" % DATE)
