extends SceneTree
## Capture du menu pause v3 (fiche du héros) dans l'arène, entre deux vagues, en français.
## Linux : VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json BEST_SLAYER_LANG=fr xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_pause_v3.gd
## Fichier : production/qa/evidence/pause-v3-1600x900-2026-12-15.png

const OUT := "res://production/qa/evidence/pause-v3-1600x900-2026-12-15.png"
const ARENA := "res://src/levels/arena/arena.tscn"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	TranslationServer.set_locale("fr")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file(ARENA)
	for i in 45:
		await process_frame
	var player := get_first_node_in_group("player") as CharacterBody3D
	player.set("_hurt_left", 9999.0)
	var director: Node = current_scene.get_node("WaveManager")
	director.call("_enter", director.Phase.BREAK)
	for i in 20:
		await process_frame
	var menu := current_scene.find_child("PauseMenu", true, false)
	var esc := InputEventAction.new()
	esc.action = &"ui_cancel"
	esc.pressed = true
	menu.call("_input", esc)
	for i in 30:
		await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT pause-v3 ", img.save_png(ProjectSettings.globalize_path(OUT)))
	quit()
