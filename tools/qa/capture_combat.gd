extends SceneTree
## Captures d'un vrai moment de combat depuis la caméra de jeu (visuels du combat, 2026-11-15) : un groupe mixte
## (Faucheurs, Tireur, Tank, Pétards) avec leur IA, le héros enchaîne combo, compétence et dash. Série d'images à
## intervalles de temps de JEU, pour comparer avant / après.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 -s res://tools/qa/capture_combat.gd -- <suffixe> [héros]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_combat.gd -- apres

const OUT := "res://production/qa/evidence/"
## Date du nom de fichier : celle du jour (elle était figée au 2026-11-15).
var DATE := Time.get_date_string_from_system()
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m)]
const GROUP := [["faucheur", 4.0, -1.5], ["faucheur", 4.5, 1.2], ["faucheur", 6.0, 0.0], ["tireur", 9.0, -4.0],
	["tank", 7.5, 3.0], ["petard", 5.5, -3.0], ["petard", 6.5, 3.5]]

var _suffix := "apres"
var _hero := "fantassin"
var _player: Node3D
var _buttons := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


## Attend `seconds` de jeu en retirant les gemmes d'XP : sans montée de niveau, l'écran « Niveau 2 ! » ne recouvre plus
## les captures de mêlée, dash et vague (audit extérieur du 2026-12-08 : images 5 à 8 des 4 héros perdues). Si une offre
## s'ouvre quand même, la première carte est prise et la partie reprend.
func _wait_s(seconds: float) -> void:
	var timer := create_timer(seconds)
	while timer.time_left > 0.0:
		for g: Node in get_nodes_in_group("xp_gem"):
			g.queue_free()
		_dismiss_levelup()
		await process_frame


func _dismiss_levelup() -> void:
	var ui := current_scene.get_node_or_null("LevelUpUI") if current_scene != null else null
	if ui != null and bool(ui.get("_open")):
		ui.set("_opened_ms", -100000)
		ui.call("_pick", 0)
	if paused:
		paused = false


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	var file := "combat-%s-%s-%s-%s.png" % [_hero, name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


func _spawn(arena: Node, type: String, pos: Vector3) -> Node3D:
	var e := (load(SCENES[type]) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 2.5)
	arena.add_child(e)
	e.global_position = pos
	return e


## Le héros appuie sur `buttons` pendant une image de simulation.
func _press(buttons: int) -> void:
	_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), buttons))


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	var waves: Node = arena.get_node("WaveManager")
	waves.set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	_player.set("_hurt_ticks", 0)
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	for entry: Array in GROUP:
		_spawn(arena, str(entry[0]), _player.global_position + fwd * float(entry[1]) + right * float(entry[2]))
	await _wait_s(1.2)
	await _shot("1-approche")
	# Combo au corps à corps : trois coups
	for k in 3:
		_press(InputFrame.ATTACK)
		await _wait_s(0.12)
	await _shot("2-combo")
	await _wait_s(0.25)
	await _shot("3-finisher")
	_press(InputFrame.SKILL)
	await _wait_s(0.2)
	await _shot("4-competence")
	for k in 3:
		_press(InputFrame.ATTACK)
		await _wait_s(0.14)
	await _wait_s(0.5)
	await _shot("5-melee")
	_press(InputFrame.DASH)
	await _wait_s(0.15)
	await _shot("6-dash")
	for k in 6:
		_press(InputFrame.ATTACK)
		await _wait_s(0.15)
	await _shot("7-vague")
	await _wait_s(1.0)
	await _shot("8-apres")
	quit()
