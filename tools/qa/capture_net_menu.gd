extends SceneTree
## Captures du salon réseau PROVISOIRE de l'accueil (plan multijoueur E10a) : accueil avec la ligne « Héberger une coop »
## / « Rejoindre… », salon de l'hôte (port, joueurs, Lancer) et message d'un refus de version au retour au menu.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_net_menu.gd
## Fichiers : production/qa/evidence/net-accueil-2026-11-22.png, net-salon-hote-2026-11-22.png,
##            net-refus-version-2026-11-22.png

const MENU := "res://src/ui/main_menu.tscn"
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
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
	# Session de la racine sur un transport en mémoire : la capture n'ouvre aucun port
	var session: Node = NetSession.new()
	session.name = NetSession.NODE_NAME
	session.set("transport", FakeTransport.new())
	session.set("config", (GameData.get_domain("net") as Dictionary).duplicate())
	root.add_child(session)
	change_scene_to_file(MENU)
	for i in 10:
		await process_frame
	await _shot("net-accueil-2026-11-22.png")
	(current_scene.find_child("NetHostButton", true, false) as Button).pressed.emit()
	await _shot("net-salon-hote-2026-11-22.png")
	session.call("leave", true)
	NetSession.notice = {"code": "refused", "args": ["data_version", "27", "29"]}
	change_scene_to_file(MENU)
	for i in 10:
		await process_frame
	await _shot("net-refus-version-2026-11-22.png")
	quit()
