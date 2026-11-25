extends SceneTree
## Partie lancée sur une carte (choix de la carte, 2026-11-25), depuis la caméra de jeu : début de partie, puis la
## première vague arrivée. Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 \
##   --resolution 1920x1080 -s res://tools/qa/capture_carte.gd -- <cour|radome> [héros]
## Sortie : production/qa/evidence/carte-<carte>-<n°>-<moment>-2026-11-25.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
var _map := "radome"
var _hero := "fantassin"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	if args.size() > 1:
		_hero = args[1]
	_run.call_deferred()


func _shot(n: int, moment: String) -> void:
	for i in 2:
		await process_frame
	var file := "carte-%s-%02d-%s-2026-11-25.jpg" % [_map, n, moment]
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path("res://production/qa/evidence/" + file), 0.85))


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("map", _map)
	settings.set("hero", _hero)
	settings.set("mutators", "off")
	settings.set("mode", "tranche")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	await create_timer(2.0).timeout
	await _shot(1, "debut")
	var player := get_first_node_in_group("player")
	player.set("_hurt_ticks", 0)
	await create_timer(9.0).timeout
	await _shot(2, "vague")
	quit()
