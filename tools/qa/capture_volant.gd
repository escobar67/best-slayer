extends SceneTree
## Volant (2026-12-17) vu depuis la caméra de jeu à la Fonderie, au milieu des autres ennemis :
##   1. silhouettes : Faucheur, Tireur, Tank, Pétard, Fissureur, Soigneur et deux Volants en vol au-dessus d'eux ;
##   2. préparation : cabré, ailes dressées, yeux et veines rouges, ligne de piqué en l'air vers le héros ;
##   3. piqué : ailes repliées, traînée rouge depuis son point de départ ;
##   4. au sol : posé devant le héros, ailes étalées (fenêtre de punition), poussière de l'impact.
## L'IA est figée (phases et positions posées à la main). ~10 min en OpenGL logiciel.
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver opengl3 --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_volant.gd -- <suffixe>
## Fichiers : production/qa/evidence/volant-2026-12-17/<plan>-<suffixe>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const OUT := "res://production/qa/evidence/volant-2026-12-17/"
const FLYER := "res://src/gameplay/enemies/volant.tscn"
## Foule : scène, distance devant le héros (m), décalage latéral (m).
const CROWD := [
	["res://src/gameplay/enemies/enemy.tscn", 5.0, -3.6],
	["res://src/gameplay/enemies/enemy_ranged.tscn", 8.5, -5.0],
	["res://src/gameplay/enemies/tank.tscn", 6.0, 3.8],
	["res://src/gameplay/enemies/petard.tscn", 4.2, 1.4],
	["res://src/gameplay/enemies/fissureur.tscn", 7.0, 0.2],
	["res://src/gameplay/enemies/soigneur.tscn", 10.5, -1.0],
]
var _suffix := "apres"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var file := "%s-%s.jpg" % [name, _suffix]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))


func _spawn(arena: Node, path: String, at: Vector3, face_to: Vector3) -> Node3D:
	var e := (load(path) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 50.0)
	arena.add_child(e)
	e.global_position = at
	await _wait(2)
	e.set_physics_process(false)   # IA figée ; l'affichage (_process : marque, lave) et l'animateur tournent
	var to := face_to - at
	(e.get_node("Body") as Node3D).rotation.y = atan2(-to.x, -to.z)
	return e


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var prefs := root.get_node_or_null("Settings")
	if prefs != null:
		(prefs.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("map", "fonderie")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	await _wait(60)
	var arena := current_scene
	var waves := arena.find_child("WaveManager", true, false)
	if waves != null:
		waves.set_physics_process(false)
		waves.set_process(false)
	for e: Node in get_nodes_in_group("enemy"):
		e.queue_free()
	var hero := get_first_node_in_group("player") as Node3D
	hero.set("hub_mode", true)
	var cam := hero.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var side := fwd.cross(Vector3.UP)
	var h := hero.global_position
	var crowd: Array[Node3D] = []
	for spec: Array in CROWD:
		crowd.append(await _spawn(arena, spec[0], h + fwd * float(spec[1]) + side * float(spec[2]), h))
	var flyers: Array[Node3D] = []
	for slot: Array in [[6.5, -1.2, 1.4], [8.5, 3.2, 1.6]]:
		var f := await _spawn(arena, FLYER, h + fwd * float(slot[0]) + side * float(slot[1]), h)
		f.global_position.y = h.y + float(slot[2])
		flyers.append(f)
	await create_timer(1.0).timeout
	await _shot("1-silhouettes")
	var v := flyers[0]
	var start := v.global_position + Vector3(0.0, 0.5, 0.0)
	v.global_position = start
	v.call("set_phase", P.MOVE)   # depuis l'apparition, la préparation n'est pas permise (table des phases)
	v.set("aim_point", h)
	v.set("windup_time", 1.0)
	print("WINDUP ", v.call("set_phase", P.WINDUP))
	v.call("set_glow", 0.5)
	await create_timer(0.75).timeout
	await _shot("2-preparation")
	print("ACTIVE ", v.call("set_phase", P.ACTIVE))
	await _wait(2)
	v.global_position = start.lerp(h, 0.55)
	await create_timer(0.05).timeout
	await _shot("3-pique")
	v.global_position = h + fwd * 1.4
	print("RECOVER ", v.call("set_phase", P.RECOVER))
	await create_timer(0.3).timeout
	await _shot("4-au-sol")
	quit()
