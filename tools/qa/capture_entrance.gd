extends SceneTree
## Captures image par image de l'arrivée, de la mort, de la réapparition et de la relève d'un héros, dans l'arène et
## depuis la caméra de jeu (refonte squelettique du 2026-11-25). Ne pas lancer en même temps que la suite de tests
## (profil joueur partagé).
## Le temps est piloté : lancer avec `--fixed-fps 60` (chaque image avance d'exactement 1/60 s, quel que soit le temps
## de rendu logiciel) ; les images sont prises aux instants réguliers de la séquence.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy --fixed-fps 60 -s res://tools/qa/capture_entrance.gd -- <héros> <arrivee|mort|releve|reapparition|partie> [dos|34] [images]
## « partie » : vraie partie lancée depuis le menu principal (`MainMenu._start`, `MatchSettings.intro = true`) ; après
## l'arrivée, avance 0,6 s et vérifie que le contrôle est rendu (ligne CONTROLE).
## Fichiers : production/qa/evidence/entree-<héros>-<séquence>[-34]-<n>-2026-11-25.png (n = 1 à images)
## Planche : python3 tools/qa/planche_entree.py <héros> <séquence> [34]

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-25"
const SEED := 20261125
const PHASES := {"arrivee": "arrival", "mort": "death", "releve": "revive", "reapparition": "respawn"}

var _hero := "fantassin"
var _part := "arrivee"
var _view := "dos"
var _count := 8
var _player: CharacterBody3D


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
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(index: int, t: float) -> void:
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	var suffix := "" if _view == "dos" else "-" + _view
	var path := OUT + "entree-%s-%s%s-%d-%s.png" % [_hero, _part, suffix, index, DATE]
	print("SHOT ", index, " t=%.2f err=" % t, img.save_png(ProjectSettings.globalize_path(path)))


func _run() -> void:
	if _part == "partie":
		await _real_match()
		return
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
	var ent: Node = _player.get_node("HeroEntrance")
	var phase: String = PHASES.get(_part, "arrival")
	await _wait(10)
	match phase:
		"arrival":
			_player.call("begin_entrance")
		"death":
			_player.call("_die")
		"revive", "respawn":
			_player.call("_die")
			ent.call("seek", 99.0)
			await _wait(30)
			_player.call("respawn", _player.global_position, 1.0, 0.5 if phase == "revive" else 1.0)
	var total := float(ent.call("length_of", phase))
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
	quit()
