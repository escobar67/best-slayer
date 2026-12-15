extends SceneTree
## Captures du HUD de combat depuis la caméra de jeu (preuves UI, epic HUD de combat).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 -s res://tools/qa/capture_hud.gd -- <scénario>
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . --resolution 1920x1080 -s res://tools/qa/capture_hud.gd -- <scénario>
## Scénarios : layout (défaut), corners, boss, lowhp, pause, end, scale75, scale125. Fichiers : production/qa/evidence/hud-<scénario>-<date>.png

const OUT := "res://production/qa/evidence/"
var DATE := "avant"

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
	var a := OS.get_cmdline_user_args()
	if a.size() > 1:
		DATE = a[1]
	var scenario := "layout"
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		scenario = args[0]
	if scenario == "practice":
		TranslationServer.set_locale("fr")
		root.get_node("MatchSettings").set("practice", true)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(2)
	arena = current_scene
	wm = arena.get_node("WaveManager")
	player = get_first_node_in_group("player")
	_keep_alive()
	await _wait(25)
	_keep_alive()
	await call("_scenario_" + scenario)
	quit()


func _scenario_layout() -> void:
	_set_health(0.45)
	player.call("add_ult_charge", float(player.call("ult_max")) * 0.6)
	player.set("_dash_cooldown_left", float(player.call("_dash_cooldown_total")) * 0.4)
	player.call("_use_skill")
	var srv: Node = wm.get("server")
	if srv != null and srv.has_signal("streak_changed"):
		srv.emit_signal("streak_changed", 14, 0.01)
	await _wait(2)
	await _shot("aaa-hud-layout-%s.png" % DATE)


## HUD v3 : ultime chargé (braise) et série visible.
func _scenario_ultready() -> void:
	_set_health(0.54)
	player.call("add_ult_charge", float(player.call("ult_max")))
	player.set("_dash_cooldown_left", float(player.call("_dash_cooldown_total")) * 0.4)
	var srv: Node = wm.get("server")
	if srv != null and srv.has_signal("streak_changed"):
		srv.emit_signal("streak_changed", 14, 0.01)
	await _wait(2)
	await _shot("aaa-hud-ultready-%s.png" % DATE)


func _scenario_corners() -> void:
	wm.call("_start_next_wave")
	await _wait(60)
	_keep_alive()
	_set_health(0.8)
	(wm.get("server") as Node).get("rerolls").call("consume", 1)
	await _shot("aaa-hud-corners-%s.png" % DATE)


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


func _pause_menu() -> Node:
	return arena.find_children("*", "CanvasLayer", true, false).filter(func(n: Node) -> bool:
		return n.get_script() != null and str(n.get_script().resource_path).ends_with("pause_menu.gd"))[0]


## Taille du HUD (story hud-007, R8) : réglage appliqué comme par le curseur des options (sans écrire settings.cfg).
func _scaled(scale: float, opacity: float, file: String) -> void:
	var settings := root.get_node("Settings")
	(settings.get("gameplay") as Dictionary)["hud_scale"] = scale
	(settings.get("gameplay") as Dictionary)["hud_opacity"] = opacity
	wm.call("_start_next_wave")
	await _wait(40)
	_keep_alive()
	_set_health(0.55)
	player.call("add_ult_charge", float(player.call("ult_max")) * 0.6)
	settings.emit_signal("gameplay_changed")
	await _shot(file)


func _scenario_scale75() -> void:
	await _scaled(0.75, 1.0, "hud-scale75-%s.png" % DATE)


func _scenario_scale125() -> void:
	await _scaled(1.25, 1.0, "hud-scale125-%s.png" % DATE)


func _scenario_opacity50() -> void:
	await _scaled(1.0, 0.5, "hud-opacity50-%s.png" % DATE)


## Écran de fin (story hud-006, CA-08) : défaite par temps écoulé à la vague 7.
func _scenario_end() -> void:
	wm.call("_start_next_wave")
	await _wait(20)
	_keep_alive()
	wm.set("current_wave", 7)
	(wm.get("server") as Node).call("lose", "time")
	await _wait(60)   # fondu de l'illustration de fin
	var screen := (arena.get_node("HUD") as Node).get("end_screen") as Control
	while screen != null and not bool(screen.get("unlocked")):   # verrou levé : boutons actifs, focus visible
		await process_frame
	await _wait(2)
	await _shot("hud-end-%s.png" % DATE)


## Pause en pleine vague (story menus-et-hub-004, CA-06) : « Suspendre » grisé.
## Pause v3 : héros avec des objets et des augments de kit, partie entamée.
## Panneau F1 du mode Entraînement (v3, 2026-12-14) : ouvert, boss invoqué, invincible actif.
func _scenario_practice() -> void:
	await _wait(10)
	var panel := arena.get_node_or_null("PracticePanel")
	if panel == null:
		print("NO PANEL")
		return
	panel.call("toggle")
	panel.call("_toggle_invincible")
	panel.call("_summon", "contremaitre")
	await _wait(30)
	await _shot("practice-v3-%s.png" % DATE)


func _scenario_pausefull() -> void:
	var loot: Dictionary = load("res://src/core/game_data.gd").get_domain("loot_items")
	var by_id := {}
	for it: Dictionary in loot["items"]:
		by_id[str(it["id"])] = it
	var hero_id := str(player.get("hero_id"))
	var kit := (loot["items"] as Array).filter(func(it: Dictionary) -> bool: return str(it.get("hero", "")) == hero_id and str(it.get("kit", "")) != "")
	for id: String in ["lame_aiguisee", "lame_aiguisee", "bottes_legeres", "dague_phase", "gant_surcharge", "puissance_epique"]:
		if by_id.has(id):
			player.call("add_item", by_id[id])
	for i in mini(kit.size(), 3):
		player.call("add_item", kit[i])
	wm.call("_start_next_wave")
	await _wait(30)
	_keep_alive()
	_set_health(0.54)
	_pause_menu().call("open")
	await _shot("pause-v3-%s.png" % DATE)


func _scenario_pause() -> void:
	wm.call("_start_next_wave")
	await _wait(30)
	_keep_alive()
	_pause_menu().call("open")
	await _shot("pause-mid-wave-%s.png" % DATE)
