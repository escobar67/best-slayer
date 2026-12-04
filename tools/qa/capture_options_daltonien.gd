extends SceneTree
## Captures de l'audit point 37 : écran d'options, onglets « Audio » et « Jeu » (valeur affichée à droite de chaque
## curseur, option « Mode daltonien »), puis planche des codes danger dans chaque mode (palettes de
## feedback.json > colorblind, passées par `DangerPalette.adapt` comme les télégraphes et le HUD).
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_options_daltonien.gd
## Fichiers : production/qa/evidence/options-daltonien-2026-12-04/*.png
## Les réglages sont écrits dans un fichier temporaire (user://qa_options_daltonien.cfg), jamais dans settings.cfg.

const DIR := "res://production/qa/evidence/options-daltonien-2026-12-04/"
## Chargés à l'exécution : ces scripts citent l'autoload `Settings`, inconnu à la compilation d'un SceneTree.
const OPTIONS_MENU := "res://src/ui/options_menu.gd"
const PALETTE := "res://src/core/danger_palette.gd"
const ROLE_LABELS := {"melee": "Corps à corps", "ranged": "Tirs", "fire": "Feu", "lightning": "Foudre", "rift": "Faille"}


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
	settings.set("save_path", "user://qa_options_daltonien.cfg")
	(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "deuteranopia"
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
	tabs.current_tab = 2
	await _shot("options-audio.png")
	tabs.current_tab = 3
	await _shot("options-jeu.png")
	var scroll := tabs.get_child(3) as ScrollContainer
	scroll.scroll_vertical = int(scroll.get_v_scroll_bar().max_value)
	await _shot("options-jeu-bas.png")
	tabs.current_tab = 1
	await _shot("options-video.png")
	box.queue_free()
	await process_frame
	_palette_board(center)
	await _shot("codes-danger-par-mode.png")
	quit()


## Planche : une ligne par mode, un disque par code danger (couleur passée par DangerPalette.adapt).
func _palette_board(parent: Control) -> void:
	var pal: GDScript = load(PALETTE)
	var cfg: Dictionary = pal.call("config")
	var base: Dictionary = cfg.get("base", {})
	var grid := GridContainer.new()
	grid.columns = 6
	grid.add_theme_constant_override("h_separation", 24)
	grid.add_theme_constant_override("v_separation", 18)
	parent.add_child(grid)
	grid.add_child(_label(""))
	for role: String in pal.get("ROLES"):
		grid.add_child(_label(str(ROLE_LABELS.get(role, role))))
	for mode: String in pal.get("MODES"):
		grid.add_child(_label(mode))
		for role: String in pal.get("ROLES"):
			var c: Color = pal.call("adapt", Color(str(base[role])), mode)
			var sw := Panel.new()
			sw.custom_minimum_size = Vector2(150, 90)
			var st := StyleBoxFlat.new()
			st.bg_color = Color(c, 0.35)
			st.border_color = c
			st.set_border_width_all(6)
			st.set_corner_radius_all(45)
			sw.add_theme_stylebox_override("panel", st)
			grid.add_child(sw)


func _label(text: String) -> Label:
	var l := Label.new()
	l.text = text
	l.custom_minimum_size = Vector2(170, 0)
	l.add_theme_font_size_override("font_size", 24)
	l.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	return l
