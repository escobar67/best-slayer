extends SceneTree
## Captures du HUD de combat depuis la caméra de jeu (preuves UI, epic HUD de combat).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 -s res://tools/qa/capture_hud.gd -- <scénario>
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . --resolution 1920x1080 -s res://tools/qa/capture_hud.gd -- <scénario>
## Scénarios : layout (défaut), corners, boss, lowhp, end_victory, end_defeat (écrans de fin, story hud-006 ; un 2e
## argument facultatif s'ajoute au nom du fichier, ex. « -- end_victory 1920 »). À faire : scale75, scale125.
## Fichiers : production/qa/evidence/hud-<scénario>-<date>.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-11"

var player: Node
var arena: Node
var wm: Node


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(OUT + name))
	print("SHOT ", name, " ", err, " ", img.get_size())


## Héros invulnérable pendant la capture (le temps de rendu logiciel est lent, les ennemis arrivent vite).
func _keep_alive() -> void:
	player.set("_hurt_left", 9999.0)


func _set_health(ratio: float) -> void:
	var m := float(player.get("max_health"))
	player.set("health", m * ratio)
	player.emit_signal("health_changed", m * ratio, m)


func _run() -> void:
	var scenario := "layout"
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		scenario = args[0]
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(2)
	arena = current_scene
	wm = arena.get_node("WaveManager")
	player = get_first_node_in_group("player")
	_keep_alive()
	await _wait(120)
	_keep_alive()
	await call("_scenario_" + scenario)
	quit()


func _scenario_layout() -> void:
	_set_health(0.45)
	player.call("add_ult_charge", float(player.call("ult_max")) * 0.6)
	player.set("_dash_cooldown_left", float(player.call("_dash_cooldown_total")) * 0.4)
	player.call("_use_skill")
	await _wait(2)
	await _shot("hud-layout-%s.png" % DATE)


func _scenario_corners() -> void:
	wm.call("_start_next_wave")
	await _wait(60)
	_keep_alive()
	_set_health(0.8)
	(wm.get("server") as Node).get("rerolls").call("consume", 1)
	await _shot("hud-top-and-corners-%s.png" % DATE)


func _scenario_boss() -> void:
	wm.set("_boss_is_final", false)
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	boss.global_position = (player as Node3D).global_position + Vector3(0.0, 0.3, -9.0)
	await _wait(90)
	_keep_alive()
	await _shot("hud-boss-zone-%s.png" % DATE)


func _scenario_lowhp() -> void:
	_set_health(0.6)
	await _wait(2)
	_set_health(0.22)
	await _wait(2)
	await _shot("hud-low-health-%s.png" % DATE)


# --- Écrans de fin (story hud-006) -----------------------------------------------------------

const END_DATE := "2026-11-12"


## Pose une partie crédible (niveau, kills, vague, chrono) puis attend que l'écran de fin soit déverrouillé.
func _end_shot(label: String, level: int, kills: int, wave: int, clock_s: float, finish: Callable) -> void:
	var server := wm.get("server") as Node
	player.set("level", level)
	for i in kills:
		server.call("register_kill")
	wm.set("current_wave", wave)
	server.set("tick", int(clock_s * 60.0))
	finish.call(server)
	await _wait(4)
	var screen := (arena.get_node("HUD") as Node).get("end_screen") as Control
	while screen != null and not bool(screen.get("unlocked")):
		await process_frame
	var args := OS.get_cmdline_user_args()
	var suffix := "-%s" % args[1] if args.size() > 1 else ""
	await _shot("hud-end-%s%s-%s.png" % [label, suffix, END_DATE])


func _scenario_end_victory() -> void:
	await _end_shot("victory", 14, 214, 20, 1575.0, func(server: Node) -> void: server.call("win"))


## Défaite par temps écoulé (CA-08) : le chrono est posé sur le plafond de durée, le serveur conclut au tick suivant.
func _scenario_end_defeat() -> void:
	var cap := float(((wm.get("server") as Node).get("mode_cfg") as Dictionary).get("hard_cap", 2400))
	await _end_shot("defeat-time", 11, 163, 17, cap, func(_server: Node) -> void: pass)
