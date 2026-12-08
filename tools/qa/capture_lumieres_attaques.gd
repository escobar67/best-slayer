extends SceneTree
## Lumières des attaques (rendu AAA, 2026-12-08) depuis la caméra de jeu de La Fonderie : à l'image près, un pilon de
## boss (anneau d'impact rouge, rayon 4 m) au nord du héros, un coup lourd du héros sur sa droite et un impact turquoise
## au sol près du muret (flaques de la bordure). Pour une planche avant / après, lancer le script sur le code d'avant.
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 30 --audio-driver Dummy -s res://tools/qa/capture_lumieres_attaques.gd -- <suffixe>
## Sortie : production/qa/evidence/lumieres-attaques-2026-12-08/.

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/lumieres-attaques-2026-12-08/"
var _suffix := "v1"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _shot(name: String) -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%s.jpg" % [name, _suffix]
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))


func _run() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var settings := root.get_node("MatchSettings")
	settings.set("map", "fonderie")
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("mode", "tranche")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	for i in 90:
		await process_frame
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	player.global_position = Vector3(2.0, 0.1, -8.0)
	for i in 10:
		await process_frame
	await _shot("1-repos")
	var fx: GDScript = load("res://src/core/fx.gd")
	var hit: GDScript = load("res://src/vfx/hit_impact.gd")
	var parent := player.get_parent()
	fx.call("ring", parent, Vector3(-3.0, 0.0, -15.0), 4.0, Color(1.0, 0.3, 0.15, 0.9), 0.3)
	fx.call("ring", parent, Vector3(5.0, 0.0, -13.0), 2.5, Color("#40F2D9"), 0.3)
	var cfg: Dictionary = GameData.get_domain("feedback")["impact"]
	hit.call("spawn", parent, player.global_position + Vector3(1.4, 1.0, -0.6), Vector3.RIGHT, Color("#40F2D9"),
		1, cfg, 2, 1.0, "crit", false)
	for i in 3:
		await process_frame
	await _shot("2-impacts")
	quit()
