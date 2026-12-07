extends SceneTree
## Captures « occlusion caméra en mêlée » (audit visuel du 2026-12-03, axe 5) depuis la caméra de jeu :
##  1-melee   : arène (Cour), héros encerclé, un Tank et des Faucheurs ENTRE la caméra et lui ;
##  2-cour-mur      : Cour, héros dos au mur ouest, caméra contre le mur (le bras raccourcit) ;
##  3-fonderie-mur  : La Fonderie (scène de test), dos au muret ouest, un Faucheur entre la caméra et le héros ;
##  4-fonderie-coin : La Fonderie, coin nord-ouest (deux murs autour de la caméra).
## Ligne « OCCL » à chaque capture : ennemis translucides, force du trou de décor, rayon caméra → héros bloqué ou non.
## `avant` coupe `feedback.json > hero_readability > occlusion` en mémoire (ancien comportement).
## `verre` garde l'occlusion mais en ancienne translucidité (`enemy_fade_mode` = "alpha", passe transparente) ; les
## autres suffixes prennent les données (fondu tramé depuis le 2026-12-07). Option `out=<dossier res://>` en 3e argument.
## Linux (Forward+ logiciel, Vulkan lavapipe) :
##   xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 30 --audio-driver Dummy -s res://tools/qa/capture_occlusion.gd -- <avant|apres> [héros]

const OUT := "res://production/qa/evidence/occlusion-camera-2026-12-03/"
## Hauteur visée sur le héros (m) : un obstacle bas qui cache les jambes compte aussi.
const TARGET_H := 0.8
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, angle autour du héros (degrés, 0 = devant, 180 = côté caméra), distance (m)]
const RING := [["faucheur", 0.0, 3.5], ["faucheur", 45.0, 3.2], ["tank", -60.0, 4.0], ["petard", 90.0, 3.5],
	["tank", 175.0, 2.4], ["faucheur", 150.0, 2.2], ["faucheur", -155.0, 2.0], ["tireur", 15.0, 8.0]]

var _suffix := "apres"
var _hero := "fantassin"
var _out := OUT
var _player: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	if args.size() > 2 and args[2].begins_with("out="):
		_out = args[2].substr(4)
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _press(buttons: int, move := Vector2.ZERO) -> void:
	_player.call("submit_frame", InputFrame.make(0, move, float(_player.get("pivot").rotation.y), buttons))


func _spawn(parent: Node, kind: String, pos: Vector3) -> Node3D:
	var e := (load(SCENES[kind]) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 40.0)
	parent.add_child(e)
	e.global_position = pos
	return e


func _forward() -> Vector3:
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	return fwd.normalized()


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["render_look"] = 1
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	if _suffix == "avant":
		var fb := root.get_node("Feedback")
		var cfg := (fb.get("cfg") as Dictionary).duplicate(true)
		((cfg["hero_readability"] as Dictionary)["occlusion"] as Dictionary)["enabled"] = false
		fb.set("cfg", cfg)
	elif _suffix == "verre":
		var fb := root.get_node("Feedback")
		var cfg := (fb.get("cfg") as Dictionary).duplicate(true)
		((cfg["hero_readability"] as Dictionary)["occlusion"] as Dictionary)["enemy_fade_mode"] = "alpha"
		fb.set("cfg", cfg)
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)

	# 1 — Mêlée dans la Cour
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	var arena := current_scene
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	var look := arena.get_node_or_null("ArenaLook")
	if look != null and look.has_method("apply_look"):
		look.call("apply_look")
	_player = get_first_node_in_group("player") as Node3D
	_player.set("hub_mode", true)
	var fwd := _forward()
	for entry: Array in RING:
		var dir := fwd.rotated(Vector3.UP, deg_to_rad(float(entry[1])))
		_spawn(arena, str(entry[0]), _player.global_position + dir * float(entry[2]))
	await _frames(40)
	for k in 3:
		_press(InputFrame.ATTACK)
		await _frames(5)
	await _shot("1-melee")
	for e in get_nodes_in_group("enemy"):
		(e as Node).queue_free()
	await _frames(40)

	# 2 — Dos au mur de la Cour : le bras raccourcit, le décor qui frôle l'objectif s'efface
	await _place(_wall_spot(Vector3.ZERO, Vector3.LEFT), -PI * 0.5)
	await _shot("2-cour-mur")

	# 3 — La Fonderie : dos au muret ouest (arcades et machines derrière la caméra), deux Faucheurs dont un devant
	change_scene_to_file("res://src/levels/fonderie/fonderie_test.tscn")
	await _frames(12)
	for e in get_nodes_in_group("enemy"):
		(e as Node).queue_free()
	_player = get_first_node_in_group("player") as Node3D
	_player.set("hub_mode", true)
	await _place(_wall_spot(Vector3(0, _player.global_position.y, 0), Vector3.LEFT), -PI * 0.5)
	fwd = _forward()
	_spawn(current_scene, "faucheur", _player.global_position - fwd * 1.3 + fwd.cross(Vector3.UP) * 0.3)
	_spawn(current_scene, "tank", _player.global_position + fwd * 3.5)
	await _frames(25)
	await _shot("3-fonderie-mur")
	# 4 — La Fonderie, coin nord-ouest (deux murs et leurs colonnes autour de la caméra)
	for e in get_nodes_in_group("enemy"):
		(e as Node).queue_free()
	await _place(_wall_spot(Vector3(0, _player.global_position.y, 0), Vector3(-1, 0, -1).normalized()), -PI * 0.75)
	await _shot("4-fonderie-coin")
	quit()


## Point au sol à 1,2 m du premier mur rencontré depuis `from` dans la direction `dir` (rayon à hauteur de poitrine).
func _wall_spot(from: Vector3, dir: Vector3) -> Vector3:
	var space := _player.get_world_3d().direct_space_state
	var o := from + Vector3.UP * 1.2
	var q := PhysicsRayQueryParameters3D.create(o, o + dir * 80.0, 1, [(_player as CollisionObject3D).get_rid()])
	var hit := space.intersect_ray(q)
	if hit.is_empty():
		print("MUR introuvable")
		return from
	var p: Vector3 = hit["position"]
	print("MUR à %.1f m" % o.distance_to(p))
	return Vector3(p.x, from.y, p.z) - dir * 1.2


## Pose le héros en `at`, caméra au lacet `yaw` (0 : caméra au sud du héros), puis laisse le bras et les fondus se poser.
func _place(at: Vector3, yaw: float) -> void:
	_player.global_position = at + Vector3.UP * 0.05
	(_player as CharacterBody3D).velocity = Vector3.ZERO
	(_player.get("pivot") as Node3D).rotation.y = yaw
	await _frames(30)


func _blocked(space: PhysicsDirectSpaceState3D) -> bool:
	var cam := _player.get("camera") as Camera3D
	var chest := _player.global_position + Vector3.UP * TARGET_H
	if cam.global_position.distance_to(chest) < 2.5:
		return false   # bras écrasé contre un mur : pas l'occlusion qu'on cherche
	var q := PhysicsRayQueryParameters3D.create(cam.global_position, chest, 1, [(_player as CollisionObject3D).get_rid()])
	var hit := space.intersect_ray(q)
	return not hit.is_empty() and (hit["position"] as Vector3).distance_to(chest) > 0.6


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var file := "occlusion-%s-%s-%s.jpg" % [_hero, name, _suffix]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(_out + file), 0.88))
	var r := _player.get_node_or_null(^"HeroReadability")
	var faded := 0
	var occl: RefCounted = r.get("occlusion") if r != null else null
	if occl != null:
		for e in get_nodes_in_group("enemy"):
			if float(occl.call("enemy_transparency", e)) > 0.05:
				faded += 1
	print("OCCL %s ennemis_translucides=%d trou=%.2f bloque=%s draw=%d" % [name, faded,
		float(occl.call("decor_strength")) if occl != null else 0.0,
		str(_blocked(_player.get_world_3d().direct_space_state)),
		Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME)])
