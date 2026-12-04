extends SceneTree
## Sol mat au centre (audit du 2026-12-04, point 15) : le Radôme 12 depuis la caméra de jeu au début de partie
## (centre de la piste devant le héros), puis vu de dessus pour lire le masque radial des flaques.
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver opengl3 --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_sol_centre.gd -- <suffixe>
## Sortie : production/qa/evidence/sol-centre-radome-<vue>-<suffixe>-2026-12-04.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
var _suffix := "apres"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _shot(name: String) -> void:
	for i in 2:
		await process_frame
	var file := "sol-centre-radome-%s-%s-2026-12-04.jpg" % [name, _suffix]
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path("res://production/qa/evidence/" + file), 0.85))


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
	await _shot("1-jeu")
	for layer in root.find_children("*", "CanvasLayer", true, false):
		(layer as CanvasLayer).visible = false
	var top := Camera3D.new()
	top.projection = Camera3D.PROJECTION_ORTHOGONAL
	top.size = 66.0
	top.far = 200.0
	current_scene.add_child(top)
	top.global_position = Vector3(0, 80, 0)
	top.rotation_degrees = Vector3(-90, 0, 0)
	top.make_current()
	await _shot("2-plan")
	quit()
