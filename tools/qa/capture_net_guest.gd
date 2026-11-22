extends SceneTree
## Capture de ce que voit un INVITÉ d'une coop en réseau (plan multijoueur E10a) : il rejoint un hôte lancé à part
## (sans écran), la partie démarre, son héros (joué par le bot) et celui de l'hôte bougent d'après l'hôte. Pas encore
## d'ennemis chez l'invité (E13). Hôte à lancer d'abord :
##   godot --headless --path . -- --net=host:24690 --expect=1 --bot --mode=tranche --quit-after=60
## puis :
##   xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_net_guest.gd -- 24690 [secondes de jeu avant la capture]
## Fichier : production/qa/evidence/net-invite-vue-2026-11-22.png

const NetLaunch := preload("res://src/net/net_launch.gd")
const NetSession := preload("res://src/net/net_session.gd")
const OUT := "res://production/qa/evidence/net-invite-vue-2026-11-22.png"

var _port := 24690
var _seconds := 6.0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_port = int(args[0])
	if args.size() > 1:
		_seconds = float(args[1])
	_run.call_deferred()


func _run() -> void:
	var session := NetLaunch.start(self, {"net": "join", "address": "127.0.0.1:%d" % _port, "bot": true, "hero": "breche"})
	var started := Time.get_ticks_msec()
	scene_changed.connect(func() -> void: print("capture : scène posée à ", Time.get_ticks_msec() - started, " ms"))
	session.connect("state_changed", func(st: int) -> void:
		print("capture : état ", NetSession.State.keys()[st], " à ", Time.get_ticks_msec() - started, " ms"))
	while int(session.get("state")) != NetSession.State.RUNNING:
		await process_frame
		if Time.get_ticks_msec() - started > 60000 or not is_instance_valid(session):
			print("capture : la partie n'a pas démarré (", NetSession.take_notice(), ")")
			quit(1)
			return
	var running_at := Time.get_ticks_msec()   # temps réel : une machine lente rend peu d'images par seconde
	while Time.get_ticks_msec() - running_at < int(_seconds * 1000.0):
		await process_frame
	if int(session.get("state")) != NetSession.State.RUNNING:
		print("capture : la partie s'est arrêtée avant la capture (", NetSession.take_notice(), ")")
		quit(1)
		return
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(ProjectSettings.globalize_path(OUT))
	print("capture : ", OUT, " (héros : ", ",".join(session.call("hero_roster")), ")")
	quit()
