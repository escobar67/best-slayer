extends SceneTree
## Décor détaillé du Radôme 12 (2026-11-26) depuis la caméra de jeu : début de partie face au dôme, vague en cours,
## et une vue large (caméra reculée) pour comparer à la planche design/art/PNG/arene_radome_12_jour.png.
## Ligne « PERF » : appels de dessin, objets, primitives.
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 30 --audio-driver Dummy -s res://tools/qa/capture_radome_decor.gd -- <suffixe>

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
var _suffix := "apres"
## « novol » : brouillard volumétrique coupé (mesure de son effet, comparée à la même image avec)
var _novol := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_novol = args.size() > 1 and args[1] == "novol"
	_run.call_deferred()


func _shot(name: String) -> void:
	for i in 2:
		await process_frame
	var file := "radome-decor-%s-%s-2026-11-26.jpg" % [name, _suffix]
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path("res://production/qa/evidence/" + file), 0.88))
	print("PERF %s draw=%d objets=%d prims=%d" % [name, Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_OBJECTS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME)])


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("map", "radome")
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("mode", "tranche")
	(root.get_node("Settings").get("video") as Dictionary)["fx_quality"] = 2
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "radome"))
	for i in 60:
		await process_frame
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	await _shot("1-debut")
	for i in 300:
		await process_frame
	await _shot("2-vague")
	# Vue large : la caméra de jeu reculée et relevée, comme la « vue en jeu » de la planche
	var cam := player.get("camera") as Camera3D
	var arm := player.get("spring_arm") as SpringArm3D
	arm.spring_length = 14.0
	arm.rotation.x = deg_to_rad(-6.0)
	for i in 4:
		await process_frame
	await _shot("3-large")
	# Cadrage de la « vue en jeu » de la planche : près du bord sud, à hauteur d'homme, face au dôme ; sans interface
	if _novol:
		var we := current_scene.get_node_or_null("WorldEnvironment") as WorldEnvironment
		if we != null:
			we.environment.volumetric_fog_enabled = false
	var we2 := current_scene.get_node_or_null("WorldEnvironment") as WorldEnvironment
	if we2 != null:
		print("VOLFOG enabled=%s density=%.4f" % [we2.environment.volumetric_fog_enabled, we2.environment.volumetric_fog_density])
	for layer in root.find_children("*", "CanvasLayer", true, false):
		(layer as CanvasLayer).visible = false
	var shot_cam := Camera3D.new()
	current_scene.add_child(shot_cam)
	shot_cam.fov = 62.0
	shot_cam.global_position = Vector3(-14.0, 4.0, 46.0)   # dehors, au sud, sur la toundra (planche)
	shot_cam.look_at(Vector3(2.0, 10.0, -45.0), Vector3.UP)
	shot_cam.make_current()
	for e in get_nodes_in_group("enemy"):
		(e as Node3D).visible = false
	player.visible = false
	for i in 4:
		await process_frame
	await _shot("4-cadrage-planche")
	# Plan de la planche « vue en jeu » : au bord sud-ouest de la piste, à hauteur d'épaule, dôme à droite
	shot_cam.global_position = Vector3(-10.0, 2.4, 31.5)
	shot_cam.look_at(Vector3(8.0, 9.0, -60.0), Vector3.UP)
	for i in 4:
		await process_frame
	await _shot("6-bord-de-piste")
	# Contre-jour : face au soleil, le dôme entre la caméra et le soleil (rayons dans le brouillard et le ciel)
	var sun := current_scene.get_node_or_null("Sun") as DirectionalLight3D
	if sun != null:
		var to_sun := sun.global_basis.z.normalized()   # la lumière va vers -Z : le soleil est vers +Z
		var dome_c := Vector3(0, 12, -64)
		shot_cam.global_position = dome_c - Vector3(to_sun.x, 0, to_sun.z).normalized() * 75.0 + Vector3(0, 3.0, 0)
		shot_cam.look_at(shot_cam.global_position + to_sun * 100.0 - Vector3(0, 25.0, 0), Vector3.UP)
		for i in 4:
			await process_frame
		await _shot("5-contre-jour")
	quit()
