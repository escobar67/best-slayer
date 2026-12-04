extends SceneTree
## Capture de l'onglet « Vidéo » des options avec la pile de rendu par défaut (audit 2026-12-04, point 47) :
## MSAA coupé, TAA actif, option « Résolution native ». Deux images : réglages par défaut, puis résolution native cochée.
## Les réglages du profil local ne sont ni lus pour l'image (défauts posés en mémoire) ni écrits (save_path détourné).
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_options_video.gd
## Fichiers : production/qa/evidence/rendu-defauts-2026-12-04/options-video-*.png

const OUT_DIR := "res://production/qa/evidence/rendu-defauts-2026-12-04"
const Model := preload("res://src/core/settings_model.gd")
## Chargé à l'exécution : le script d'options cite l'autoload `Settings`, inconnu à la compilation d'un SceneTree.
const OPTIONS_MENU := "res://src/ui/options_menu.gd"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var settings := root.get_node("Settings")
	# Jamais user://settings.cfg (profil partagé) : toute écriture éventuelle part dans un fichier temporaire
	settings.set("save_path", OS.get_temp_dir().path_join("bs_capture_options_video.cfg"))
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT_DIR))
	settings.set("video", Model.clamp_video({}))
	await _shot("options-video-defauts.png")
	var native: Dictionary = Model.clamp_video({"native_resolution": true})
	settings.set("video", native)
	await _shot("options-video-resolution-native.png")
	quit()


func _shot(file: String) -> void:
	var layer := CanvasLayer.new()
	root.add_child(layer)
	var bg := ColorRect.new()
	bg.color = Color(0.03, 0.05, 0.07)
	bg.set_anchors_preset(Control.PRESET_FULL_RECT)
	layer.add_child(bg)
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	layer.add_child(center)
	var box := PanelContainer.new()
	box.custom_minimum_size = Vector2(1100, 760)
	center.add_child(box)
	var menu: Control = (load(OPTIONS_MENU) as GDScript).new()
	box.add_child(menu)
	for i in 6:
		await process_frame
	var tabs: TabContainer = menu.get("_tabs")
	tabs.current_tab = 1   # Commandes, Vidéo, Audio, Jeu
	for i in 6:
		await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var path := ProjectSettings.globalize_path(OUT_DIR.path_join(file))
	print("SHOT ", file, " ", img.get_size(), " err=", img.save_png(path))
	layer.queue_free()
	await process_frame
