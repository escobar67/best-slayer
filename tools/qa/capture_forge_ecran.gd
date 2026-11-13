extends SceneTree
## Captures de l'écran du Forgeron (refonte du 2026-11-13), depuis le jeu, pendant une pause entre deux vagues.
## Argument après « -- » : étiquette (ex. « avant », « apres »). La résolution vient de --resolution.
## Linux :
##   xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##     --audio-driver Dummy -s res://tools/qa/capture_forge_ecran.gd -- avant
## Fichiers : production/qa/evidence/forge-ecran-<étiquette>-<héros>-<largeur>x<hauteur>-2026-11-13.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-13"
const ARENA := "res://src/levels/arena/arena.tscn"
const HEROES := ["fantassin", "breche", "severe", "demain_9"]

var _label := "capture"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_label = str(args[0])
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var file := "forge-ecran-%s-%s-%dx%d-%s.png" % [_label, name, img.get_width(), img.get_height(), DATE]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


func _run() -> void:
	for hero in HEROES:
		await _forge(hero)
	quit()


func _forge(hero: String) -> void:
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file(ARENA)
	await _wait(45)
	var player := get_first_node_in_group("player") as CharacterBody3D
	player.set("_hurt_left", 9999.0)
	var director: Node = current_scene.get_node("WaveManager")
	director.call("_enter", director.Phase.BREAK)
	var server: Node = current_scene.get_node("MatchServer")
	var first := str((server.call("forge_offer")["tracks"] as Array)[0]["id"])
	server.call("restore", {"forge": {"gold": 400, "ferrite": 12, "bones": 1, "tracks": {first: 1}}})
	var shop: Node = current_scene.get_node("HUD/ForgeShop")
	shop.call("open")
	await _wait(20)
	await _shot(hero)
	shop.call("_close")
	await _wait(5)
