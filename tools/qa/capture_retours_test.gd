extends SceneTree
## Captures des retours du premier test entre amis (2026-11-22), depuis la caméra de jeu : pause à plusieurs qui attend
## un joueur à la forge (« on attend J2 », GDD Multijoueur PVE règle commune 8, CA-19), écran de fin d'une partie en
## ligne (« Rejouer ensemble », règle 9) et salon rouvert à l'accueil après la partie (CA-20).
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_retours_test.gd
## Fichiers : production/qa/evidence/coop-pause-attente-2026-11-22.png, fin-rejouer-ensemble-2026-11-22.png,
## salon-retour-2026-11-22.png.

const ARENA := "res://src/levels/arena/arena.tscn"
const MENU := "res://src/ui/main_menu.tscn"
const DIR := "res://production/qa/evidence/"
const SEED := 20261122


func _initialize() -> void:
	_run.call_deferred()


func _shot(name: String) -> void:
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(DIR + name))
	print("SHOT ", name, " ", img.get_size(), " err=", err)


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("seed", SEED)
	settings.set("mutators", "off")
	settings.set("mode", "tranche")
	settings.set("players", [{"slot": 1, "hero_id": "fantassin", "is_local": true, "bot": false},
		{"slot": 2, "hero_id": "breche", "is_local": false, "bot": true}])
	settings.set("team_mode", "coop")
	change_scene_to_file(ARENA)
	for i in 10:
		await process_frame
	var server := current_scene.get_node("MatchServer")
	var wm := current_scene.get_node("WaveManager")
	for h: Node in server.call("heroes"):
		h.set("hub_mode", true)   # invulnérables pour les captures
	for i in 90:
		await physics_frame
	# 1. Pause à plusieurs : le joueur 2 est à la forge, la pause de base est finie
	if wm.get("rift") != null:
		(wm.get("rift") as Node).set("cfg", {})
	wm.set("current_wave", 2)
	wm.call("_enter", 2)   # Phase.BREAK
	server.call("set_forge_open", 2, true)
	wm.set("_phase_time", float((wm.get("cfg") as Dictionary)["coop_break"]["base"]) + 2.0)
	for i in 30:
		await physics_frame
	print("HUD ", (current_scene.get_node("HUD").get("wave_label") as Label).text)
	await _shot("coop-pause-attente-2026-11-22.png")
	server.call("set_forge_open", 2, false)
	# 2. Écran de fin d'une partie en ligne (le libellé suit `online_match`)
	server.set_meta(&"online_match", true)
	server.call("lose", "team_wiped")
	for i in 200:
		await process_frame
	var screen: Node = current_scene.get_node("HUD").get("end_screen")
	print("END ", (screen.get("replay_button") as Button).text, " | ", (screen.get("hub_button") as Button).text)
	await _shot("fin-rejouer-ensemble-2026-11-22.png")
	# 3. Salon rouvert à l'accueil : session de l'hôte gardée après la partie, un invité au salon
	var session: Node = (load("res://src/net/net_session.gd") as GDScript).call("ensure", self)   # après les autoloads
	session.call("host", 24999, "fantassin")
	session.call("_back_to_lobby")
	(session.get("lobby") as Dictionary)[2] = {"hero_id": "breche"}
	session.set("nat_status", "open")
	session.set("public_address", "203.0.113.7")
	paused = false
	change_scene_to_file(MENU)
	for i in 20:
		await process_frame
	var panel := current_scene.find_child("NetLobbyPanel", true, false) as Control
	panel.set("local_addresses", ["192.168.1.20"])
	session.emit_signal("lobby_changed")
	for i in 10:
		await process_frame
	print("LOBBY visible=", panel.visible, " status=", (panel.get_node("Status") as Label).text.left(60))
	await _shot("salon-retour-2026-11-22.png")
	session.call("leave", true)
	quit()
