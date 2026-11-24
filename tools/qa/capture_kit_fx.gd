extends SceneTree
## Planche des effets d'un kit de héros (refonte des effets, 2026-11-22), depuis la caméra de jeu : ennemis figés (IA
## coupée), héros invulnérable, vraies commandes (combo, finisher, compétence, coup chargé, ultime, dash) et rafales
## de captures à des instants connus. Avec `--fixed-fps 30`, chaque image avance le jeu de 1/30 s.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver vulkan --resolution 1600x900 \
##   --fixed-fps 30 -s res://tools/qa/capture_kit_fx.gd -- <suffixe> <héros> <rendu 0|1>
## Sortie : production/qa/evidence/kit-<héros>-<n°>-<moment>-<suffixe>-2026-11-22.jpg

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-23"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m)]
const GROUP := [["faucheur", 2.4, -1.0], ["faucheur", 2.6, 1.1], ["tank", 4.2, 0.2], ["tireur", 6.5, -2.2],
	["faucheur", 5.5, 2.6]]

var _suffix := "apres"
var _hero := "fantassin"
var _look := 1
var _player: Node3D
var _n := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	if args.size() > 2:
		_look = int(args[2])
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	img.resize(1280, 720, Image.INTERPOLATE_LANCZOS)
	var file := "kit-%s-%02d-%s-%s-%s.jpg" % [_hero, _n, name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.82))


func _press(buttons: int, held := 0) -> void:
	_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), buttons, held))


## Appui bref : la dernière trame est répétée par le serveur, donc on relâche à l'image suivante (sinon l'attaque
## maintenue devient un coup chargé).
func _tap(buttons: int) -> void:
	_press(buttons)
	await process_frame
	_press(0)


func _run() -> void:
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["render_look"] = _look
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var look := arena.get_node_or_null("ArenaLook")
	if look != null:
		look.call("apply_look")
	_player = get_first_node_in_group("player") as Node3D
	# Pas d'invulnérabilité forcée (2026-11-24) : elle fait clignoter le héros (player.gd > body.visible) et il
	# disparaissait d'une capture sur deux. Les ennemis sont figés : ils ne peuvent pas le toucher.
	_player.set("_hurt_ticks", 0)
	var start := _player.global_position
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 60.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(entry[1]) + right * float(entry[2])
	await _frames(4)
	# Ennemis figés : ils restent en place, n'attaquent pas, ne télégraphient rien
	for e in get_nodes_in_group("enemy"):
		e.set_physics_process(false)
	await _frames(10)
	await _shot("repos")
	# Combo : trois coups espacés de 8 images (0,27 s), rafale pendant chaque coup
	await _tap(InputFrame.ATTACK)
	await _frames(3)
	await _shot("coup1")
	await _frames(5)
	await _tap(InputFrame.ATTACK)
	await _frames(3)
	await _shot("coup2")
	await _frames(5)
	await _tap(InputFrame.ATTACK)
	await _frames(11)
	await _shot("finisher-a")
	await _frames(4)
	await _shot("finisher-b")
	await _frames(8)
	await _shot("finisher-sol")
	await _frames(20)
	# Compétence
	await _tap(InputFrame.SKILL)
	await _frames(6)
	await _shot("competence-a")
	await _frames(8)
	await _shot("competence-b")
	await _frames(30)
	# Coup chargé : la charge est simulée par l'outil (le maintien du clic dépend du rythme des trames de l'outil) :
	# pulsations d'aspiration jouées par le vrai code d'effet, puis vrai relâchement de l'Estoc chargé
	if _hero == "fantassin":
		var fx_script: GDScript = load("res://src/vfx/fantassin_fx.gd")
		for i in 6:
			fx_script.call("charge_pulse", arena, _player.global_position + Vector3.UP * 1.2, float(i) / 5.0, i == 5)
			await _frames(4)
	else:
		await _frames(20)
	await _shot("charge")
	var release := {"fantassin": "_release_lunge", "demain_9": "_release_lunge", "breche": "_release_push",
		"severe": "_release_fan"}
	var mv: Variant = _player.get("_moves")
	if mv is Object:
		(mv as Object).call(str(release.get(_hero, "_release_lunge")), fwd, 1.0)
	await _frames(3)
	await _shot("charge-relache-a")
	await _frames(5)
	await _shot("charge-relache-b")
	await _frames(25)
	# Ultime : le héros revient à sa place de départ (l'Estoc l'a emmené dans le groupe)
	_player.global_position = start
	(_player as CharacterBody3D).velocity = Vector3.ZERO
	await _frames(6)
	var gauge: Variant = _player.get("_ult")
	if gauge is Object:
		(gauge as Object).call("set_charge", 1000.0)
	await _tap(InputFrame.ULTIMATE)
	await _frames(2)
	await _shot("ultime-prepa")
	await _frames(9)
	await _shot("ultime-a")
	await _frames(6)
	await _shot("ultime-b")
	await _frames(10)
	await _shot("ultime-c")
	await _frames(30)
	await _tap(InputFrame.DASH)
	await _frames(3)
	await _shot("dash")
	await _frames(25)
	# Attaque en dash (2026-11-24) : dash vers le groupe puis clic dans la fenêtre de l'attaque en dash
	_player.global_position = start - fwd * 0.8
	await _frames(4)
	_player.call("submit_frame", InputFrame.make(0, Vector2(0.0, -1.0), float(_player.get("pivot").rotation.y),
		InputFrame.DASH, 0))
	await process_frame
	_press(0)
	await _frames(2)
	await _tap(InputFrame.ATTACK)
	await _frames(3)
	await _shot("dash-attaque-a")
	await _frames(4)
	await _shot("dash-attaque-b")
	await _frames(25)
	# Attaque aérienne : saut (élévation pour Sévère) puis attaque en l'air
	_player.global_position = start
	await _frames(4)
	await _tap(InputFrame.JUMP)
	await _frames(10)
	await _tap(InputFrame.ATTACK)
	await _frames(10)
	await _shot("air-a")
	await _frames(6)
	await _shot("air-b")
	await _frames(10)
	await _shot("air-c")
	quit()
