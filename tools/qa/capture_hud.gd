extends SceneTree
## Captures du HUD de combat depuis la caméra de jeu (preuves UI, epic HUD de combat).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 -s res://tools/qa/capture_hud.gd -- <scénario>
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . --resolution 1920x1080 -s res://tools/qa/capture_hud.gd -- <scénario>
## 3e argument optionnel : héros joué. Scénarios : layout (défaut), corners, boss, lowhp, pause, end, scale75, scale125. Fichiers : production/qa/evidence/hud-<scénario>-<date>.png

const OUT := "res://production/qa/evidence/"
## Suffixe des fichiers : 2e argument (ex. « avant », « apres »), sinon la date de la première série de captures.
var DATE := "2026-11-12"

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
	if args.size() > 1:
		DATE = args[1]
	if args.size() > 2:   # 3e argument : héros joué (fantassin, breche, severe, demain_9 ; audit 2026-12-04 point 18)
		root.get_node("MatchSettings").set("hero", args[2])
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


## Audit du 2026-12-04, point 39 : recharges chiffrées (dash 3,2 s → « 4 », compétence), ultime en pourcentage,
## puis ultime plein (halo net, sans chiffre).
func _scenario_recharges() -> void:
	_set_health(0.8)
	player.set("ult_charge", 0.0)
	player.call("add_ult_charge", float(player.call("ult_max")) * 0.64)
	for i in 3:
		player.set("_dash_cooldown_left", 3.2)
		player.set("_skill_cooldown_left", float(player.call("_skill_cooldown_total")) * 0.7)
		await _wait(1)
	await _shot("hud-recharges-%s.png" % DATE)
	player.call("add_ult_charge", float(player.call("ult_max")))
	player.set("_dash_cooldown_left", 0.6)
	await _shot("hud-ultime-plein-%s.png" % DATE)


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
func _scenario_pause() -> void:
	wm.call("_start_next_wave")
	await _wait(30)
	_keep_alive()
	_pause_menu().call("open")
	await _shot("pause-mid-wave-%s.png" % DATE)


## HUD unifié (audit visuel du 2026-12-03) : aide des touches des premières parties, annonce de vague en bandeau,
## plaques de coin (éliminations, bourse, relances, vies), vie haute.
func _scenario_unifie() -> void:
	var hud := arena.get_node("HUD")
	# Aide des touches : profil « nouveau joueur » le temps de la capture (rien n'est sauvegardé)
	var stats: Dictionary = (root.get_node("ProfileService").get("profile") as Dictionary).get("stats", {})
	var played := int(stats.get("played", 0))
	stats["played"] = 0
	if hud.has_method("_layout_controls_hint") and hud.get("root").get_node_or_null("ControlsPlate") == null:
		hud.call("_layout_controls_hint")
	stats["played"] = played
	hud.call("_show_banner", "VAGUE 3", "Dernière vague avant le boss !", false)
	await _wait(6)
	_keep_alive()
	_set_health(0.85)
	await _wait(2)
	await _shot("hud-unifie-%s.png" % DATE)
