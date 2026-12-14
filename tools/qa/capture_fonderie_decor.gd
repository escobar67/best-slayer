extends SceneTree
## Avant / après du décor de La Fonderie (2026-12-10, « décor primitif » et « trait de lumière ») : vues FIXES depuis
## une caméra posée comme la caméra de jeu (hauteur ≈ 6,5 m, recul ≈ 9 m, tangage ≈ -28°), vague figée, héros posé.
## Les mêmes vues d'un passage à l'autre : la planche avant / après compare des images identiques hormis le décor.
##   export VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_fonderie_decor.gd -- <suffixe> [out=res://…/] [vues=1,8]

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
var _suffix := "avant"
var _out := "res://production/qa/evidence/fonderie-decor-2026-12-10/"

## Vues : nom, position du héros, position de la caméra, point visé.
const VIEWS := [
	["1-jeu-nord", Vector3(0, 0, 8), Vector3(0, 6.6, 17.0), Vector3(0, 1.2, 1.0)],
	["2-jeu-est", Vector3(4, 0, 2), Vector3(-4.5, 6.4, 4.5), Vector3(10, 0.8, 2.0)],
	["3-jeu-sud-ouest", Vector3(-4, 0, -4), Vector3(4.0, 6.4, 2.0), Vector3(-10, 0.8, -10)],
	["4-forge-ouest", Vector3(-16, 0, 6), Vector3(-8.0, 6.0, 10.0), Vector3(-24, 2.2, 4.0)],
	["5-large", Vector3(0, 0, 0), Vector3(-18, 16, 24), Vector3(6, 3, -16)],
	["6-ilots-proches", Vector3(-5, 0, -5), Vector3(-3.0, 4.2, -1.5), Vector3(-9.5, 0.3, -10.5)],
	["7-lingots-proches", Vector3(8, 0, 6), Vector3(6.5, 3.6, 8.0), Vector3(12.0, 0.3, 3.0)],
	["8-haut-fourneau", Vector3(2, 0, -12), Vector3(2.0, 5.2, -4.0), Vector3(3.0, 1.8, -28.0)],
]
## `vues=1,8` : ne prendre que ces vues (numéros), pour un avant / après rapide (2026-12-14)
var _only: PackedStringArray = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	for a: String in args.slice(1):
		if a.begins_with("out="):
			_out = a.substr(4)
		elif a.begins_with("vues="):
			_only = a.substr(5).split(",")
	_run.call_deferred()


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("map", "fonderie")
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	var st := root.get_node_or_null("Settings")
	if st != null:
		(st.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	for i in 40:
		await process_frame
	var manager := current_scene.get_node_or_null("WaveManager")
	if manager != null:
		manager.call("_enter", manager.Phase.BREAK)
		manager.set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	player.set_physics_process(false)
	var cam := Camera3D.new()
	cam.fov = 70.0
	root.add_child(cam)
	cam.current = true
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	for v: Array in VIEWS:
		if not _only.is_empty() and not _only.has(str(v[0]).get_slice("-", 0)):
			continue
		player.global_position = v[1]
		cam.global_position = v[2]
		cam.look_at(v[3])
		for i in 30:
			await process_frame
		var img := root.get_viewport().get_texture().get_image()
		var file := "fonderie-%s-%s.jpg" % [v[0], _suffix]
		print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(_out + file), 0.9),
			" draw=", Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
			" prims=", Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME))
	quit()
