extends Control
## Écran de fin de partie (GDD HUD de combat R7, CA-08) : Victoire / Défaite, cause, bilan (temps, kills, niveau,
## vague atteinte, dégâts), boutons « Rejouer » (Entrée, focus par défaut) et « Hub » (Échap).
## Panneau semi-transparent construit en code ; le texte vient de `combat_hud_model.end_summary()`.
## Il n'agit sur le jeu que par ses deux signaux (le HUD relance la scène ou retourne au hub).
## Exemple : `var s := HudEndScreen.new(); hud.add_child(s); s.show_summary(Model.end_summary(false, "time", 754.0, 120, 9, 7))`

signal replay_requested
signal hub_requested

const UiThemeScript := preload("res://src/ui/ui_theme.gd")
const MetaEndPanel := preload("res://src/ui/meta_end_panel.gd")
## Rouge de la cause d'une défaite (art bible : rouge = danger corps à corps / défaite), or d'une victoire.
const DEFEAT_COLOR := Color("#e0331f")

var title_label: Label
var cause_label: Label
var lines_label: Label
## Bloc « Maîtrise » (PM, objectifs, rang, déblocages — GDD Méta-progression) ; caché sans bilan.
var meta_panel: VBoxContainer
var replay_button: Button
var hub_button: Button


func _ready() -> void:
	name = "EndScreen"
	process_mode = Node.PROCESS_MODE_ALWAYS
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP
	var center := CenterContainer.new()
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var plate := PanelContainer.new()
	var style := StyleBoxFlat.new()
	style.bg_color = Color(UiThemeScript.INK, 0.78)
	style.border_color = Color(UiThemeScript.TEXT_DIM, 0.6)
	style.set_border_width_all(2)
	style.set_corner_radius_all(8)
	style.content_margin_left = 48
	style.content_margin_right = 48
	style.content_margin_top = 28
	style.content_margin_bottom = 32
	plate.add_theme_stylebox_override("panel", style)
	center.add_child(plate)
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(560, 0)
	box.add_theme_constant_override("separation", 14)
	plate.add_child(box)
	title_label = _label(box, 84, UiThemeScript.TEXT)
	title_label.theme_type_variation = &"TitleLabel"
	cause_label = _label(box, 30, DEFEAT_COLOR)
	lines_label = _label(box, 24, UiThemeScript.TEXT)
	meta_panel = MetaEndPanel.new()
	box.add_child(meta_panel)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 18)
	box.add_child(row)
	replay_button = _button(row, tr("Rejouer  (Entrée)"))
	replay_button.pressed.connect(func() -> void: replay_requested.emit())
	hub_button = _button(row, tr("Hub  (Échap)"))
	hub_button.pressed.connect(func() -> void: hub_requested.emit())
	replay_button.focus_neighbor_right = replay_button.get_path_to(hub_button)
	hub_button.focus_neighbor_left = hub_button.get_path_to(replay_button)
	visible = false


func _label(parent: Control, size: int, color: Color) -> Label:
	var l := Label.new()
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 6)
	parent.add_child(l)
	return l


func _button(parent: Control, text: String) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(260, 56)
	b.add_theme_font_size_override("font_size", 24)
	parent.add_child(b)
	return b


## Affiche le bilan `summary` = {title, cause, lines} et donne le focus à « Rejouer ».
func show_summary(summary: Dictionary) -> void:
	title_label.text = str(summary.get("title", ""))
	var cause := str(summary.get("cause", ""))
	cause_label.text = cause
	cause_label.visible = cause != ""
	if cause == "":
		title_label.add_theme_color_override("font_color", UiThemeScript.GOLD)
	lines_label.text = "\n".join(summary.get("lines", []))
	visible = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	replay_button.grab_focus()


## Affiche le bilan de méta-progression de la partie (`ProfileService.last_meta_report`) sous le bilan de combat.
func show_meta(report: Dictionary) -> void:
	meta_panel.call("show_report", report)


func _unhandled_input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		get_viewport().set_input_as_handled()
		hub_requested.emit()
