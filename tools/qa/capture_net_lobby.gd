extends SceneTree
## Captures du salon coop (plan multijoueur E23) : salon de l'hôte avec deux invités (l'un prêt, l'autre pas : « Lancer »
## attend), adresses à donner, carte choisie (Radôme) ; puis salon d'un invité (son héros, « Je suis prêt », mode,
## difficulté et carte de l'hôte).
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_net_lobby.gd
## Fichiers : production/qa/evidence/net-salon-{hote,invite}-carte-2026-12-05.png (choix du héros) et
## net-salon-{hote,invite}-reglages-carte-2026-12-05.png (réglages : mode, difficulté, carte)

const MENU := "res://src/ui/main_menu.tscn"
## Chargées au moment de servir (`load`) : la session appelle des autoloads, qu'un script `extends SceneTree` ne voit
## pas à la compilation d'un `preload` (leçon du 2026-12-03).
var NetSession: GDScript
var FakeTransport: GDScript
const GameData := preload("res://src/core/game_data.gd")
const DIR := "res://production/qa/evidence/"


func _initialize() -> void:
	_run.call_deferred()


func _shot(name: String) -> void:
	for i in 6:
		await process_frame
	await RenderingServer.frame_post_draw
	var img := root.get_texture().get_image()
	img.save_png(ProjectSettings.globalize_path(DIR + name))
	print("capture : ", DIR + name)


func _run() -> void:
	NetSession = load("res://src/net/net_session.gd")
	FakeTransport = load("res://src/net/fake_transport.gd")
	# Session de la racine sur un transport en mémoire : la capture n'ouvre aucun port
	var session: Node = NetSession.new()
	session.name = NetSession.NODE_NAME
	session.set("transport", FakeTransport.new())
	session.set("config", (GameData.get_domain("net") as Dictionary).duplicate())
	root.add_child(session)
	change_scene_to_file(MENU)
	for i in 10:
		await process_frame
	var panel := current_scene.find_child("NetLobbyPanel", true, false) as Control
	panel.set("local_addresses", ["127.0.0.1", "192.168.1.20", "100.101.2.3"])
	(current_scene.find_child("NetHostButton", true, false) as Button).pressed.emit()
	var lobby: Dictionary = session.get("lobby")
	lobby[2] = {"hero_id": "breche"}
	lobby[3] = {"hero_id": "fantassin"}
	(session.get("lobby_ready") as Dictionary)[3] = true
	session.call("set_lobby_options", "complete", "difficile", "radome")
	await _shot("net-salon-hote-carte-2026-12-05.png")
	_settings_phase(panel)
	await _shot("net-salon-hote-reglages-carte-2026-12-05.png")
	session.call("leave", true)
	# Salon d'un invité (emplacement 2) tel qu'il le reçoit de l'hôte
	panel.call("open_join")
	session.set("role", "guest")
	session.set("my_slot", 2)
	session.set("lobby", {1: {"hero_id": "fantassin"}, 2: {"hero_id": "severe"}, 3: {"hero_id": "demain_9"}})
	session.set("lobby_ready", {3: true})
	session.set("lobby_options", {"mode": "tranche", "difficulty": "cauchemar", "map": "radome"})
	session.set("state", NetSession.State.LOBBY)
	panel.call("_on_accepted", 2)
	await _shot("net-salon-invite-carte-2026-12-05.png")
	# L'invité verrouille son héros (« Je suis prêt ») : il voit l'équipe et les réglages de l'hôte
	session.set("_my_choice", {"hero_id": "severe", "ready": true})
	session.set("lobby_ready", {2: true, 3: true})
	session.emit_signal("lobby_changed")
	_settings_phase(panel)
	await _shot("net-salon-invite-reglages-carte-2026-12-05.png")
	session.set("state", NetSession.State.OFFLINE)
	session.set("role", "")
	quit()


## Écran plein cadre du salon : passe à la phase « réglages » (équipe, mode, difficulté, carte) sans animation.
func _settings_phase(panel: Node) -> void:
	var screen: Node = panel.get("_screen")
	if screen != null:
		screen.call("_set_phase", "settings", false)
