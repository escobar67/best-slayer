extends SceneTree
## Captures image par image de l'arrivée, de la mort, de la réapparition et de la relève d'un héros, dans l'arène et
## depuis la caméra de jeu (refonte squelettique du 2026-11-25). Ne pas lancer en même temps que la suite de tests
## (profil joueur partagé).
## Le temps est piloté : lancer avec `--fixed-fps 60` (chaque image avance d'exactement 1/60 s, quel que soit le temps
## de rendu logiciel) ; les images sont prises aux instants réguliers de la séquence.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy --fixed-fps 60 -s res://tools/qa/capture_entrance.gd -- <héros> <arrivee|mort|releve|reapparition|partie> [dos|34] [images] [préfixe] [full|reduced|off]
## Depuis le 2026-11-25 (caméras de séquence) les images viennent de la VRAIE caméra pilotée (`SequenceCamera`) : préfixe
## « camera » par défaut, « entree » pour l'ancien nom ; le dernier argument impose le réglage « Plans cinématiques ».
## À la remise de l'image, ligne RACCORD : écart de position / angle / champ de vision entre la caméra du plan et la
## caméra de jeu, et ticks de verrou restants (doit valoir 0 pour l'arrivée).
## « partie » : vraie partie lancée depuis le menu principal (`MainMenu._start`, `MatchSettings.intro = true`) ; après
## l'arrivée, avance 0,6 s et vérifie que le contrôle est rendu (ligne CONTROLE).
## Fichiers : production/qa/evidence/<préfixe>-<héros>-<séquence>[-34][-mode]-<n>-2026-11-25.png (n = 1 à images)
## Planche : python3 tools/qa/planche_entree.py <héros> <séquence> [34] [0] <préfixe> [mode]

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-25"
const SEED := 20261125
const PHASES := {"arrivee": "arrival", "mort": "death", "releve": "revive", "reapparition": "respawn"}

var _hero := "fantassin"
var _part := "arrivee"
var _view := "dos"
var _count := 8
var _prefix := "camera"
var _mode := "full"
var _player: CharacterBody3D
var _times: Array = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = str(args[0])
	if args.size() > 1:
		_part = str(args[1])
	if args.size() > 2:
		_view = str(args[2])
	if args.size() > 3:
		_count = int(args[3])
	if args.size() > 4:
		_prefix = str(args[4])
	if args.size() > 5:
		_mode = str(args[5])
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(index: int, t: float) -> void:
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "%s-%s-%s%s-%d-%s.png" % [_prefix, _hero, _part, _suffix(), index, DATE]
	_times.append(snappedf(t, 0.01))
	var cam := root.get_viewport().get_camera_3d()
	print("SHOT ", index, " t=%.2f err=" % t, img.save_png(ProjectSettings.globalize_path(path)), " camera=",
		cam.name if cam != null else "aucune")
	var f := FileAccess.open("/tmp/%s-%s-%s%s-times.json" % [_prefix, _hero, _part, _suffix()], FileAccess.WRITE)
	f.store_string(JSON.stringify(_times))


func _suffix() -> String:
	return ("" if _view == "dos" else "-" + _view) + ("" if _mode == "full" else "-" + _mode)


## Réglage « Plans cinématiques » imposé pour la capture (sans l'écrire dans le profil du joueur).
func _apply_mode() -> void:
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		(settings.get("gameplay") as Dictionary)["cinematic_camera"] = _mode


## Écoute la remise de l'image par la caméra de séquence : écart avec la caméra de jeu (doit être nul).
func _watch_release(p: Node) -> void:
	var sc: Node = p.get_node_or_null("SequenceCamera")
	if sc == null:
		print("RACCORD pas de caméra de séquence")
		return
	sc.connect("shot_released", func(phase: String) -> void:
		var a: Camera3D = sc.get("cam")
		var b: Camera3D = p.get("camera")
		print("RACCORD %s écart=%.4f m angle=%.4f° fov=%.3f° verrou=%d courante=%s" % [phase,
			a.global_position.distance_to(b.global_position),
			rad_to_deg(a.global_basis.get_rotation_quaternion().angle_to(b.global_basis.get_rotation_quaternion())),
			absf(a.fov - b.fov), int(p.call("entrance_lock_ticks")), root.get_viewport().get_camera_3d() == b]))
	sc.connect("shot_started", func(phase: String) -> void: print("PLAN ", phase))


func _run() -> void:
	if _part == "partie":
		await _real_match()
		return
	_apply_mode()
	var settings := root.get_node("MatchSettings")
	settings.set("hero", _hero)
	settings.set("seed", SEED)
	settings.set("intro", false)   # l'arrivée est relancée ci-dessous, à un instant connu
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(20)
	_player = get_first_node_in_group("player") as CharacterBody3D
	if _view == "34":
		# Trois quarts arrière : la caméra tourne de 40° autour du héros
		(_player.get_node("CameraPivot") as Node3D).rotation.y += deg_to_rad(40.0)
	elif _view == "coop":
		# Coop : un allié (héros distant, Brèche) à 5 m ; la caméra de mort doit le garder dans le cadre
		var ally := (load("res://src/gameplay/player/player.tscn") as PackedScene).instantiate() as Node3D
		ally.set("is_local", false)
		ally.set("use_roster_selection", false)
		ally.set("hero_id", "breche" if _hero != "breche" else "severe")
		ally.set("hub_mode", true)
		_player.get_parent().add_child(ally)
		ally.global_position = _player.global_position + Vector3(4.0, 0.0, 2.5)
		await _wait(5)
	var ent: Node = _player.get_node("HeroEntrance")
	var phase: String = PHASES.get(_part, "arrival")
	_watch_release(_player)
	await _wait(10)
	match phase:
		"arrival":
			_player.call("begin_entrance")
		"death":
			_player.call("_die")
		"revive", "respawn":
			# Mort non signalée au serveur de partie : sinon sa réapparition automatique, 3 s après la mort, écrase la
			# relève en cours de capture (vu le 2026-11-26 sur Demain-9)
			for c: Dictionary in _player.get_signal_connection_list("died"):
				var cb: Callable = c["callable"]
				var target: Object = cb.get_object()
				if target != null and target.get_script() != null \
						and str((target.get_script() as Script).resource_path).ends_with("match_server.gd"):
					_player.disconnect("died", cb)
			_player.call("_die")
			ent.call("seek", 99.0)
			await _wait(160)   # la caméra de mort a fini sa grue (2,6 s), avant la réapparition automatique du serveur (3 s)
			_player.call("respawn", _player.global_position, 1.0, 0.5 if phase == "revive" else 1.0)
	var total := float(ent.call("length_of", phase))
	if phase == "death":
		total = maxf(total, 2.9)   # grue de la caméra de mort jusqu'à la tenue
	print("PHASE ", phase, " length ", total, " playing ", ent.call("is_playing"))
	# Images régulières de 0 à la fin (la dernière : 0,25 s après la fin, pose tenue ou contrôle rendu)
	var frames := 0
	for i in _count:
		var target: float = (total + 0.25) * float(i) / float(_count - 1)
		while float(frames) / 60.0 < target:
			await process_frame
			frames += 1
		await _shot(i + 1, float(frames) / 60.0)
	print("END playing=", ent.call("is_playing"), " body=", (_player.get_node("Body") as Node3D).position,
		" scale=", (_player.get_node("Body") as Node3D).scale)
	quit()


## Partie lancée depuis le menu, comme un joueur : l'arrivée est jouée par MatchServer.start, puis le héros avance.
func _real_match() -> void:
	_apply_mode()
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(10)
	root.get_node("MatchSettings").set("hero", _hero)   # le menu reprend le héros du profil : on impose le nôtre
	current_scene.call("_start", "solo", SEED)
	var frames := 0
	while get_first_node_in_group("player") == null:
		await process_frame
		frames += 1
	_player = get_first_node_in_group("player") as CharacterBody3D
	await process_frame
	_watch_release(_player)
	var ent: Node = _player.get_node("HeroEntrance")
	var total := float(ent.call("length_of", "arrival"))
	# L'arrivée attend que l'écran de chargement s'efface (HeroEntrance._waiting) : les images partent de là
	var held := 0
	while bool(ent.get("_waiting")):
		await process_frame
		frames += 1
		held += 1
	print("PARTIE intro=", root.get_node("MatchSettings").get("intro"), " playing=", ent.call("is_playing"), " length=", total,
		" attente écran de chargement=%.2f s" % (float(held) / 60.0))
	var start := frames
	for i in _count:
		var target: float = (total + 0.25) * float(i) / float(_count - 1)
		while float(frames - start) / 60.0 < target:
			await process_frame
			frames += 1
		await _shot(i + 1, float(frames - start) / 60.0)
	var body := _player.get_node("Body") as Node3D
	var before := _player.global_position
	Input.action_press("move_forward")
	await _wait(36)
	Input.action_release("move_forward")
	var animator: Node = ent.get("_animator")
	print("CONTROLE deplacement=%.2f m playing=%s suspendu=%s corps=%s echelle=%s anim=%s" % [
		before.distance_to(_player.global_position), ent.call("is_playing"), animator.get("suspended"), body.position,
		body.scale, (animator.call("anim_player") as AnimationPlayer).current_animation])
	await _shot(_count + 1, -1.0)
	var sc: Node = _player.get_node_or_null("SequenceCamera")
	print("CAMERA apres arrivee courante_jeu=%s plan_actif=%s" % [root.get_viewport().get_camera_3d() == _player.get("camera"),
		sc.call("is_active") if sc != null else "?"])
	# Mort puis réapparition solo, par le vrai serveur de partie (signal `died` → délai → `respawn`)
	_part = "partie-mort"
	_times.clear()
	_player.call("_die")
	var t0 := frames
	for i in 10:
		var target := 4.6 * float(i) / 9.0
		while float(frames - t0) / 60.0 < target:
			await process_frame
			frames += 1
		await _shot(i + 1, float(frames - t0) / 60.0)
	await _wait(90)
	print("CAMERA apres reapparition courante_jeu=%s plan_actif=%s mort=%s" % [
		root.get_viewport().get_camera_3d() == _player.get("camera"), sc.call("is_active") if sc != null else "?",
		_player.get("_dead")])
	quit()
