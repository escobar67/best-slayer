extends SceneTree
## Capture du menu pause EN COOP (plan multijoueur E06a) dans la scène « coop locale » (1 joueur + 3 bots), depuis la
## caméra du héros local : Échap ouvre le menu par-dessus le jeu, qui continue (l'horloge du serveur avance, les bots
## se battent). Le héros local est rendu invulnérable pour la capture.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_coop_pause.gd -- [secondes de jeu avant Échap]
## Fichier : production/qa/evidence/coop-pause-2026-11-21.png

const OUT := "res://production/qa/evidence/coop-pause-2026-11-21.png"
const SCENE := "res://src/levels/arena/coop_local_test.tscn"
const SEED := 20261121

var _seconds := 7.0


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
	var local := current_scene.get_node("Player") as Node3D
	local.set("hub_mode", true)   # invulnérable pour la capture
	var arm := local.get("spring_arm") as Node3D
	arm.rotation.x = deg_to_rad(-28.0)
	for i in int(_seconds * 60.0):
		await physics_frame
	var server := current_scene.get_node("MatchServer")
	var menu := current_scene.find_child("PauseMenu", true, false)
	var esc := InputEventAction.new()
	esc.action = &"ui_cancel"
	esc.pressed = true
	menu.call("_input", esc)
	var tick_open := int(server.get("tick"))
	for i in 60:
		await physics_frame
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(OUT))
	print("SHOT coop-pause ", img.get_size(), " err=", err, " menu=", menu.get("_open"), " pause=", paused,
		" tick ", tick_open, " -> ", server.get("tick"), " ennemis=", get_nodes_in_group("enemy").size())
	quit()
