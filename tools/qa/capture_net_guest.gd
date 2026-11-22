extends SceneTree
## Capture de ce que voit un INVITÉ d'une coop en réseau (plan multijoueur E10a, E13) : il rejoint un hôte lancé à part
## (sans écran), la partie démarre, son héros (joué par le bot), celui de l'hôte et les ennemis répliqués bougent
## d'après l'hôte. Hôte à lancer d'abord (`--net-stress=N` : N ennemis de charge en plus des vagues) :
##   godot --headless --path . -- --net=host:24690 --expect=1 --bot --mode=tranche --quit-after=60 [--net-stress=20]
## puis :
##   xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_net_guest.gd -- 24690 [secondes de jeu avant la capture] [fichier] [decor]
## Fichier : production/qa/evidence/<fichier> (par défaut net-invite-vue-2026-11-22.png). `decor` : après le délai,
## attend qu'un télégraphe ou un accessoire de boss répliqué soit visible chez l'invité (hôte lancé avec
## `--net-boss=<id>`), puis capture.

## Chargés au lancement, pas à la compilation : un script lancé par `-s` est compilé AVANT l'enregistrement des
## autoloads (Audio, Feedback…) ; précharger la session tirerait des scripts de jeu qui les nomment (gemme, orbe,
## butin) et leur compilation échouerait (vu le 2026-11-22).
const NET_LAUNCH := "res://src/net/net_launch.gd"
const NET_SESSION := "res://src/net/net_session.gd"
const OUT_DIR := "res://production/qa/evidence/"
## Captures au plus en mode `decor`.
const DECOR_SHOTS := 4

var _port := 24690
var _seconds := 6.0
var _out := OUT_DIR + "net-invite-vue-2026-11-22.png"
var _wait_decor := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_port = int(args[0])
	if args.size() > 1:
		_seconds = float(args[1])
	if args.size() > 2 and args[2].get_file() == args[2] and args[2].ends_with(".png"):
		_out = OUT_DIR + args[2]
	_wait_decor = args.size() > 3 and args[3] == "decor"
	_run.call_deferred()


func _run() -> void:
	var NetLaunch: GDScript = load(NET_LAUNCH)
	var NetSession: GDScript = load(NET_SESSION)
	var running: int = NetSession.State["RUNNING"]
	# Mode `decor` : le héros de l'invité reste sur place (caméra stable, le boss vient en face, plan multijoueur E13c)
	var session: Node = NetLaunch.start(self, {"net": "join", "address": "127.0.0.1:%d" % _port, "bot": not _wait_decor,
		"hero": "breche"})
	var started := Time.get_ticks_msec()
	scene_changed.connect(func() -> void: print("capture : scène posée à ", Time.get_ticks_msec() - started, " ms"))
	session.connect("state_changed", func(st: int) -> void:
		print("capture : état ", (NetSession.State as Dictionary).keys()[st], " à ", Time.get_ticks_msec() - started, " ms"))
	while int(session.get("state")) != running:
		await process_frame
		if Time.get_ticks_msec() - started > 60000 or not is_instance_valid(session):
			print("capture : la partie n'a pas démarré (", NetSession.take_notice(), ")")
			quit(1)
			return
	var running_at := Time.get_ticks_msec()   # temps réel : une machine lente rend peu d'images par seconde
	while Time.get_ticks_msec() - running_at < int(_seconds * 1000.0):
		await process_frame
	if _wait_decor:
		# Télégraphes brefs : jusqu'à DECOR_SHOTS captures, chacune dès qu'un décor de boss est visible (au moins 1,5 s
		# d'écart), nommées <fichier>_1.png… ; la meilleure est choisie à l'œil et copiée sous le nom final
		var shots := 0
		var last_shot := 0
		var decor_at := Time.get_ticks_msec()
		while shots < DECOR_SHOTS and Time.get_ticks_msec() - decor_at < 90000 and int(session.get("state")) == running:
			await process_frame
			var seen := _visible_decor(session)
			if seen > 0 and Time.get_ticks_msec() - last_shot > 1500:
				await RenderingServer.frame_post_draw
				shots += 1
				last_shot = Time.get_ticks_msec()
				var path := _out.get_basename() + "_%d.png" % shots
				root.get_texture().get_image().save_png(ProjectSettings.globalize_path(path))
				var hud := current_scene.get_node_or_null("HUD") if current_scene else null
				print("capture : ", path, " (décor de boss visible : ", seen, ", ", Engine.get_frames_per_second(),
					" i/s, bannière ", (hud.get("banner") as Label).modulate.a if hud else -1.0, ")")
		quit()
		return
	if int(session.get("state")) != running:
		print("capture : la partie s'est arrêtée avant la capture (", NetSession.take_notice(), ")")
		quit(1)
		return
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(ProjectSettings.globalize_path(_out))
	var enemies := get_nodes_in_group("enemy").size()
	print("capture : ", _out, " (héros : ", ",".join(session.call("hero_roster")), ", ennemis répliqués : ", enemies, ")")
	quit()


## Décor de boss répliqué, visible et dans le champ de la caméra de l'invité (marques, accessoires, zones).
func _visible_decor(session: Node) -> int:
	var world: Variant = session.get("_world")
	var cam := root.get_viewport().get_camera_3d()
	if world == null or cam == null:
		return 0
	var n := 0
	var entities: Dictionary = (world as RefCounted).get("_entities")
	for id: int in entities:   # boss trop près de la caméra : il cache tout, on attend
		var be: Dictionary = entities[id]
		if bool(be["boss"]) and is_instance_valid(be["node"]) \
				and cam.global_position.distance_to((be["node"] as Node3D).global_position) < 7.0:
			return 0
	for id: int in entities:
		var e: Dictionary = entities[id]
		var node: Variant = e["node"]
		if str(e["kind"]) in ["deco", "hazard"] and is_instance_valid(node) and (node as Node3D).visible and _flat(node) \
				and cam.is_position_in_frustum((node as Node3D).global_position) \
				and cam.global_position.distance_to((node as Node3D).global_position) < 25.0:
			n += 1
	return n


## Marque au sol (télégraphe) : zone, secteur plat ou couloir plat de BossZones.
static func _flat(node: Node) -> bool:
	if not (node is MeshInstance3D):
		return node.get_script() != null   # zone (flaque, explosion)
	var mesh := (node as MeshInstance3D).mesh
	return mesh is ArrayMesh or (mesh is BoxMesh and (mesh as BoxMesh).size.y <= 0.05)
