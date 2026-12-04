extends SceneTree
## Capture de la barre de boss depuis la caméra de jeu (preuve UI, story boss-006).
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_boss_bar.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_boss_bar.gd

const OUT := "res://production/qa/evidence/"
## Date des noms de fichiers : premier argument après `--` (ex. `-- 2026-12-04`), sinon celle de la story boss-006.
const DEFAULT_DATE := "2026-11-10"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(OUT + name))
	print("SHOT ", name, " ", err, " ", img.get_size())


func _date() -> String:
	var args := OS.get_cmdline_user_args()
	return args[0] if args.size() > 0 else DEFAULT_DATE


func _run() -> void:
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(30)
	var arena := current_scene
	var wm := arena.get_node("WaveManager")
	var player := get_first_node_in_group("player") as Node3D
	wm.set("_boss_is_final", false)
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	boss.global_position = player.global_position + Vector3(0.0, 0.3, -9.0)
	await _wait(150)
	# Phase 1 entamée : 70 % de PV, jauge à moitié
	boss.call("_enter", 1)
	boss.set("health", float(boss.get("max_health")) * 0.70)
	boss.emit_signal("boss_health_changed", boss.get("health"), boss.get("max_health"))
	var gauge: RefCounted = boss.get("stagger_gauge")
	for i in 6:
		gauge.call("add_hit", "finisher", false)
	boss.call("_emit_stagger")
	await _shot("boss-bar-phase1-%s.png" % _date())
	# Étourdi
	for i in 8:
		_combat_hit(boss, player)
	await _shot("boss-bar-stunned-%s.png" % _date())
	quit()


func _combat_hit(boss: Node, player: Node3D) -> void:
	var combat := load("res://src/gameplay/combat/combat.gd")
	combat.call("hit", boss, 1.0, player.global_position, 0.0, {"team": "hero", "tag": "finisher"})
