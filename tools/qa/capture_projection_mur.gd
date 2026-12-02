extends SceneTree
## Captures de la projection contre le décor (idée retenue du 2026-12-02) depuis la caméra de jeu, au Radôme : un
## Faucheur entre le héros et un bloc bas, vrai combo (deux coups puis le finisher), rafale pendant le choc puis
## pendant l'étourdissement. Les Faucheurs ne marchent ni ne bondissent (portée d'attaque et vitesse à 0) : leur
## physique tourne, le recul et l'étourdissement sont ceux du jeu.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver vulkan --resolution 1600x900 \
##   --fixed-fps 30 -s res://tools/qa/capture_projection_mur.gd -- <suffixe> <héros>
## Sortie : production/qa/evidence/projection-mur-<héros>-<n°>-<moment>-<suffixe>-2026-12-02.jpg

const OUT := "res://production/qa/evidence/"
const DATE := "2026-12-02"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const FAUCHEUR := "res://src/gameplay/enemies/enemy.tscn"

var _suffix := "v1"
var _hero := "fantassin"
var _player: Node3D
var _n := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	img.resize(1280, 720, Image.INTERPOLATE_LANCZOS)
	var file := "projection-mur-%s-%02d-%s-%s-%s.jpg" % [_hero, _n, name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85))


func _press(buttons: int) -> void:
	_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), buttons, 0))


func _tap(buttons: int) -> void:
	_press(buttons)
	await process_frame
	_press(0)


## Bloc bas du Radôme le plus proche (StaticBody3D dont la boîte mesure environ 2,6 × 0,75 × 1 m) : renvoie
## [centre, normale de la face tournée vers le centre de l'arène], ou [] s'il n'y en a pas.
func _barrier() -> Array:
	var best: Array = []
	var best_d := INF
	for n in _all(current_scene):
		if not (n is CollisionShape3D) or not ((n as CollisionShape3D).shape is BoxShape3D):
			continue
		var size := ((n as CollisionShape3D).shape as BoxShape3D).size
		if absf(size.x - 2.6) > 0.3 or size.y > 1.2:
			continue
		var c := (n as CollisionShape3D).global_position
		var d := Vector2(c.x, c.z).length()
		if d < best_d:
			best_d = d
			var inward := Vector3(-c.x, 0.0, -c.z).normalized()
			best = [c, inward]
	return best


func _all(node: Node) -> Array:
	var out: Array = [node]
	for child in node.get_children():
		out.append_array(_all(child))
	return out


func _run() -> void:
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	root.get_node("MatchSettings").set("map", "radome")
	change_scene_to_file("res://src/levels/radome/radome_arena.tscn")
	await _frames(20)
	var arena := current_scene
	var waves := arena.get_node_or_null("WaveManager")
	if waves != null:
		waves.set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var b := _barrier()
	if b.is_empty():
		print("FIN aucun bloc trouvé")
		quit(1)
		return
	var block: Vector3 = b[0]
	var inward: Vector3 = b[1]
	var fwd := -inward
	_player.global_position = Vector3(block.x, _player.global_position.y, block.z) + inward * 3.4
	(_player.get("pivot") as Node3D).rotation.y = atan2(-fwd.x, -fwd.z)
	var right := fwd.cross(Vector3.UP).normalized()
	print("BLOC ", block, " héros ", _player.global_position)
	await _frames(20)
	var enemies: Array[Node3D] = []
	for side: float in [-0.5, 0.6]:
		var e := (load(FAUCHEUR) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 60.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * 1.6 + right * side
		e.set("attack_trigger_range", 0.0)   # capture : ils ne bondissent pas, le recul et l'étourdissement sont réels
		e.set("move_speed", 0.0)
		enemies.append(e)
	await _frames(15)
	await _shot("repos")
	await _tap(InputFrame.ATTACK)
	await _frames(8)
	await _tap(InputFrame.ATTACK)
	await _frames(8)
	await _tap(InputFrame.ATTACK)
	for i in 7:
		await _frames(3)
		await _shot("finisher-%d" % i)
	for e in enemies:
		print("PHASE ", e.name, " ", e.get("ai_phase"), " dist ", e.global_position.distance_to(_player.global_position))
	await _frames(6)
	await _shot("sonne-a")
	await _frames(10)
	await _shot("sonne-b")
	print("FIN")
	quit()
