extends SceneTree
## Captures de la caméra à l'épaule (2026-11-23) depuis la caméra de jeu, dans l'arène :
##  1-calme   : le héros avance vers deux Faucheurs qui arrivent de loin (vue de la référence) ;
##  2-melee   : héros encerclé par 8 ennemis (recul et recentrage de la caméra) ;
##  3-mur     : héros collé à un mur sur sa droite (la caméra ne doit pas traverser le mur).
## Ligne « CAM » à chaque capture : longueur du bras, décalage d'épaule, tangage, distance caméra → héros.
## Linux (Forward+ logiciel, Vulkan lavapipe) :
##   xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 30 --audio-driver Dummy -s res://tools/qa/capture_camera_epaule.gd -- <suffixe> [héros]

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-23"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, angle autour du héros (degrés, 0 = devant, 180 = côté caméra), distance (m)]
const RING := [["faucheur", 0.0, 3.5], ["faucheur", 45.0, 3.2], ["faucheur", -45.0, 3.2], ["tank", 90.0, 4.0],
	["petard", -90.0, 3.5], ["faucheur", 140.0, 3.0], ["faucheur", -140.0, 3.0], ["tireur", 15.0, 8.0]]

var _suffix := "apres"
var _hero := "fantassin"
var _player: Node3D
var _arena: Node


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


func _press(buttons: int, move := Vector2.ZERO) -> void:
	_player.call("submit_frame", InputFrame.make(0, move, float(_player.get("pivot").rotation.y), buttons))


func _spawn(kind: String, pos: Vector3) -> Node3D:
	var e := (load(SCENES[kind]) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 40.0)
	_arena.add_child(e)
	e.global_position = pos
	return e


func _forward() -> Vector3:
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	return fwd.normalized()


func _run() -> void:
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["render_look"] = 1
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	_arena = current_scene
	(_arena.get_node("WaveManager") as Node).set_physics_process(false)
	var look := _arena.get_node_or_null("ArenaLook")
	if look != null and look.has_method("apply_look"):
		look.call("apply_look")
	_player = get_first_node_in_group("player") as Node3D
	_player.set("hub_mode", true)   # invulnérable : la capture ne finit pas sur une mort
	var start := _player.global_position

	# 1 — Au calme : deux Faucheurs arrivent de loin, le héros marche vers eux
	var fwd := _forward()
	var far: Array[Node3D] = [_spawn("faucheur", start + fwd * 14.0 + fwd.cross(Vector3.UP) * 1.5),
		_spawn("faucheur", start + fwd * 17.0 - fwd.cross(Vector3.UP) * 2.5)]
	for k in 20:
		_press(0, Vector2(0.0, -1.0))
		await _frames(1)
	await _frames(20)
	await _shot("1-calme")
	for e in far:
		e.queue_free()

	# 2 — Mêlée : encerclé, il frappe ; la caméra recule, monte et recentre le héros
	await _frames(2)
	fwd = _forward()
	for entry: Array in RING:
		var dir := fwd.rotated(Vector3.UP, deg_to_rad(float(entry[1])))
		_spawn(str(entry[0]), _player.global_position + dir * float(entry[2]))
	await _frames(75)
	for k in 3:
		_press(InputFrame.ATTACK)
		await _frames(5)
	await _shot("2-melee")
	for e in get_nodes_in_group("enemy"):
		(e as Node).queue_free()

	# 3 — Contre un mur à droite : on cherche le mur le plus proche à droite et on y colle le héros
	await _frames(70)   # la caméra revient à l'épaule
	var right := (_player.get("pivot") as Node3D).global_basis.x
	var from := _player.global_position + Vector3.UP * 1.6
	var q := PhysicsRayQueryParameters3D.create(from, from + right * 60.0)
	q.exclude = [(_player as CollisionObject3D).get_rid()]
	var hit := _player.get_world_3d().direct_space_state.intersect_ray(q)
	if not hit.is_empty():
		var p: Vector3 = hit["position"]
		_player.global_position = Vector3(p.x, _player.global_position.y, p.z) - right * 0.7
		print("MUR à %.1f m" % from.distance_to(p))
	else:
		print("MUR introuvable à droite")
	await _frames(45)
	await _shot("3-mur")
	quit()


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var file := "camera-%s-%s-%s-%s.jpg" % [_hero, name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85))
	var cam := _player.get("camera") as Camera3D
	var arm := _player.get("spring_arm") as SpringArm3D
	print("CAM %s bras=%.2f epaule=%.2f tangage=%.1f cam_heros=%.2f" % [name, arm.spring_length, arm.position.x,
		rad_to_deg(arm.rotation.x), cam.global_position.distance_to(_player.global_position + Vector3.UP * 1.0)])
