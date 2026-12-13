extends SceneTree
## Capture de l'option « Vibrations de la manette » (audit AAA 2026-12-09, impacts) : onglet « Jeu » des options,
## puis journal des impulsions calculées pour chaque palier de secousse (feedback.json > haptics).
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_options_vibrations.gd
## Fichiers : production/qa/evidence/vibrations-2026-12-10/*.png
## Les réglages vont dans un fichier temporaire (user://qa_options_vibrations.cfg), jamais dans settings.cfg.

const DIR := "res://production/qa/evidence/vibrations-2026-12-10/"
const OPTIONS_MENU := "res://src/ui/options_menu.gd"
const HapticsModel := preload("res://src/core/feedback/haptics_model.gd")


func _initialize() -> void:
	_run.call_deferred()


func _shot(name: String) -> void:
	for i in 4:
		await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", name, " ", img.get_size(), " err=", img.save_png(ProjectSettings.globalize_path(DIR + name)))


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(DIR))
	var settings: Node = root.get_node("Settings")
	settings.set("save_path", "user://qa_options_vibrations.cfg")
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
	box.custom_minimum_size = Vector2(1100, 860)
	center.add_child(box)
	var menu: Control = (load(OPTIONS_MENU) as GDScript).new()
	box.add_child(menu)
	for i in 6:
		await process_frame
	var tabs: TabContainer = menu.get("_tabs")
	tabs.current_tab = 3
	await _shot("options-jeu.png")
	var fb: Node = root.get_node("Feedback")
	var cfg: Dictionary = (fb.get("cfg") as Dictionary).get("haptics", {})
	var shake: Dictionary = (fb.get("cfg") as Dictionary).get("shake", {})
	for kind in ["projectile", "hit", "crit", "explosion", "finisher", "hurt", "ultimate"]:
		print("PULSE ", kind, " trauma=", shake.get(kind), " -> ", HapticsModel.pulse(float(shake.get(kind, 0.0)), 1.0, cfg))
	quit()
