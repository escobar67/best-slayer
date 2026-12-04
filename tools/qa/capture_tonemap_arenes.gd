extends SceneTree
## Tonemapper commun des arènes (audit du 2026-12-04, point 46) : une image par arène depuis la caméra de jeu, au début
## de la partie (héros invulnérable), pour comparer l'exposition avant / après. Mode rapide : 960×540, peu d'images.
## Affiche aussi le tonemapper, l'exposition et le blanc AgX de l'environnement actif (ligne « TONEMAP »).
##   xvfb-run -a -s "-screen 0 960x540x24" <godot> --path . --rendering-driver opengl3 --resolution 960x540 \
##     --audio-driver Dummy -s res://tools/qa/capture_tonemap_arenes.gd -- <avant|apres> [carte]
## Sortie : production/qa/evidence/tonemap-arenes-2026-12-04/<carte>-<étiquette>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/tonemap-arenes-2026-12-04/"
const MAPS := ["cour", "cour_jour", "fonderie", "radome"]

var _tag := "apres"
var _only := ""


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_tag = str(args[0])
	if args.size() > 1:
		_only = str(args[1])
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	for id: String in MAPS:
		if _only != "" and id != _only:
			continue
		var settings := root.get_node("MatchSettings")
		settings.set("map", id)
		settings.set("hero", "fantassin")
		settings.set("mutators", "off")
		settings.set("mode", "tranche")
		change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), id))
		await _frames(25)
		var player := get_first_node_in_group("player")
		if player != null:
			player.set("hub_mode", true)
		await _frames(5)
		var cam := root.get_viewport().get_camera_3d()
		var env: Environment = cam.get_world_3d().environment if cam != null else null
		if env != null:
			print("TONEMAP %s mode=%d exposure=%.3f agx_white=%.2f agx_contrast=%.2f" % [id, env.tonemap_mode,
				env.tonemap_exposure, env.tonemap_agx_white, env.tonemap_agx_contrast])
		var img := root.get_viewport().get_texture().get_image()
		var file := "%s-%s.jpg" % [id, _tag]
		print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))
	quit()
