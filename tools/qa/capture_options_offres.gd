extends SceneTree
## Capture de l'écran d'options, onglet « Commandes », descendu jusqu'au groupe « Offres d'amélioration (coop) »
## (plan multijoueur E05b) : les quatre actions remappables et leurs touches clavier / manette.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_options_offres.gd
## Fichier : production/qa/evidence/coop-offre-options-2026-11-21.png

const OUT := "res://production/qa/evidence/coop-offre-options-2026-11-21.png"
## Chargé à l'exécution : le script d'options cite l'autoload `Settings`, inconnu à la compilation d'un SceneTree.
const OPTIONS_MENU := "res://src/ui/options_menu.gd"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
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
	tabs.current_tab = 0
	var scroll := tabs.get_child(0) as ScrollContainer
	for i in 4:
		await process_frame
	scroll.scroll_vertical = int(scroll.get_v_scroll_bar().max_value)
	for i in 4:
		await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT options ", img.get_size(), " err=", img.save_png(ProjectSettings.globalize_path(OUT)))
	quit()
