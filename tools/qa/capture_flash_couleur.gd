extends SceneTree
## Flash des ennemis touchés (code couleur, chantier 2 du 2026-11-23), depuis la caméra de jeu : ennemis figés, héros
## invulnérable, deux coups du combo et une rafale de captures pendant l'impact. Reprend `capture_kit_fx.gd`.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --fixed-fps 30 -s res://tools/qa/capture_flash_couleur.gd -- <suffixe> [héros]
## Sortie : production/qa/evidence/flash-<héros>-<n°>-<moment>-<suffixe>-2026-11-23.jpg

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
	var file := "flash-%s-%02d-%s-%s-%s.jpg" % [_hero, _n, name, _suffix, DATE]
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
	_player.set("_hurt_ticks", 1000000)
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
	for k in 2:
		await _tap(InputFrame.ATTACK)
		await _frames(2)
		await _shot("coup%d-a" % (k + 1))
		await _frames(2)
		await _shot("coup%d-b" % (k + 1))
		await _frames(4)
	quit()
