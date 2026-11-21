extends SceneTree
## Capture de la scène « coop locale » (plan multijoueur E03c) depuis la caméra du héros local : 1 héros joueur
## (immobile, invulnérable pour la capture) + 3 bots `scripted_input.gd`, quelques secondes après le début des vagues.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_coop_local.gd -- [secondes]
## Fichier : production/qa/evidence/coop-local-2026-11-21.png

const OUT := "res://production/qa/evidence/coop-local-2026-11-21.png"
const SCENE := "res://src/levels/arena/coop_local_test.tscn"
const SEED := 20261121

var _seconds := 9.0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_seconds = float(args[0])
	_run.call_deferred()


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("seed", SEED)
	settings.set("mutators", "off")
	change_scene_to_file(SCENE)
	for i in 5:
		await process_frame
	var local := current_scene.get_node("Player")
	local.set("hub_mode", true)
	var arm := local.get("spring_arm") as Node3D
	arm.rotation.x = deg_to_rad(-28.0)   # un peu plus en plongée pour voir les trois bots autour du héros
	for i in int(_seconds * 60.0):
		await physics_frame
	await process_frame
	await process_frame
	var server := current_scene.get_node("MatchServer")
	var heroes: Array = server.call("heroes")
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(OUT))
	print("SHOT coop ", img.get_size(), " err=", err, " héros=", heroes.size(), " tick=", server.get("tick"),
		" éliminations=", server.get("kills"), " caméra locale=", root.get_viewport().get_camera_3d() == local.get("camera"))
	quit()
