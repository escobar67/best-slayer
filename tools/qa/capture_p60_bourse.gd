extends SceneTree
## Audit p60 : bourse de l'écran du Forgeron sur une seule ligne, toutes les ressources détenues en grande quantité.
## Linux :
##   xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##     --audio-driver Dummy -s res://tools/qa/capture_p60_bourse.gd   (puis --resolution 1280x720)
## Fichiers : production/qa/evidence/p60-bourse-2026-12-04/forge-<largeur>x<hauteur>.png

const OUT := "res://production/qa/evidence/p60-bourse-2026-12-04/"
const ARENA := "res://src/levels/arena/arena.tscn"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file(ARENA)
	await _wait(45)
	var player := get_first_node_in_group("player") as CharacterBody3D
	player.set("_hurt_left", 9999.0)
	var director: Node = current_scene.get_node("WaveManager")
	director.call("_enter", director.Phase.BREAK)
	var server: Node = current_scene.get_node("MatchServer")
	server.call("restore", {"forge": {"gold": 9999, "ferrite": 99, "bones": 99, "tracks": {"rallonge": 1}}})
	server.call("grant", 1, {"sap": 99, "ash": 99, "rift_dust": 99})
	var shop: Node = current_scene.get_node("HUD/ForgeShop")
	shop.call("open")
	await _wait(20)
	var bar := (shop.get("_panel") as Control).find_child("ForgeWalletBar", true, false) as Control
	print("P60 bar size ", bar.size, " min ", bar.get_combined_minimum_size())
	var plate := (shop.get("_panel") as Control).find_child("Plate", true, false) as Control
	print("P60 plate ", plate.get_global_rect(), " ecran ", root.get_visible_rect().size)
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	var file := "forge-%dx%d.png" % [img.get_width(), img.get_height()]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))
	quit()
