extends SceneTree
## Portails AAA chez l'INVITÉ d'une coop en réseau (audit AAA 2026-12-09, constat 16, 2026-12-10) : la déchirure de
## vague que l'invité affiche en miroir (`WaveManager.mirror_gates`) porte bien le portail en couches, et le flash
## d'apparition part quand un ennemi répliqué naît à la porte. Hôte à lancer d'abord (sans écran) :
##   godot --headless --path . -- --net=host:24690 --expect=1 --bot --mode=tranche --quit-after=90
## puis :
##   xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##     --audio-driver Dummy -s res://tools/qa/capture_portails_invite.gd -- 24690
## Sortie : production/qa/evidence/vfx-aaa-portails-2026-12-10/invite-<n°>-<moment>.jpg

const NET_LAUNCH := "res://src/net/net_launch.gd"
const NET_SESSION := "res://src/net/net_session.gd"
const OUT := "res://production/qa/evidence/vfx-aaa-portails-2026-12-10/"

var _port := 24690


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_port = int(args[0])
	_run.call_deferred()


func _shot(file: String) -> void:
	await RenderingServer.frame_post_draw
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	print("SHOT ", file, " ", root.get_texture().get_image().save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))


func _face_gate(gate: Node3D) -> void:
	var hero: Node3D = null
	for p: Node in get_nodes_in_group(&"player"):
		if (p as Node3D).get_node_or_null("CameraPivot") != null and bool(p.get("is_local") if "is_local" in p else true):
			hero = p as Node3D
	if hero == null:
		return
	var d := gate.global_position - hero.global_position
	(hero.get_node("CameraPivot") as Node3D).rotation.y = atan2(-d.x, -d.z)


func _run() -> void:
	var NetLaunch: GDScript = load(NET_LAUNCH)
	var NetSession: GDScript = load(NET_SESSION)
	var running: int = NetSession.State["RUNNING"]
	var session: Node = NetLaunch.start(self, {"net": "join", "address": "127.0.0.1:%d" % _port, "bot": false,
		"hero": "fantassin"})
	var started := Time.get_ticks_msec()
	while int(session.get("state")) != running:
		await process_frame
		if Time.get_ticks_msec() - started > 60000 or not is_instance_valid(session):
			print("capture : la partie n'a pas démarré (", NetSession.take_notice(), ")")
			quit(1)
			return
	# Une porte annoncée chez l'invité, ouverte
	var gate: Node3D = null
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < 40000:
		await process_frame
		for g: Node in get_nodes_in_group(&"wave_gate"):
			if float(g.call("opening")) >= 0.95:
				gate = g as Node3D
		if gate != null:
			break
	if gate == null:
		print("capture : aucune porte ouverte chez l'invité")
		quit(1)
		return
	var tear := gate.get_node_or_null("Tear")
	print("PORTE invité : couches = ", tear.get_children().map(func(n: Node) -> String: return str(n.name)) if tear else [])
	_face_gate(gate)
	for i in 6:
		await process_frame
	await _shot("invite-01-porte-ouverte.jpg")
	# Un ennemi répliqué sort de la porte : flash d'apparition
	var t1 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t1 < 30000 and is_instance_valid(tear):
		await process_frame
		_face_gate(gate)
		if int(tear.get("bursts")) > 0:
			break
	if is_instance_valid(tear):
		print("PORTE invité : apparitions jouées = ", int(tear.get("bursts")))
		await _shot("invite-02-apparition.jpg")
	quit()
