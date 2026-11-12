extends CanvasLayer
## Indicateur de sauvegarde (autoload « SaveIndicator ») : petite icône en bas à droite pendant 1 s après chaque
## écriture réussie du profil, et message clair en haut de l'écran sur `save_failed` ou `load_notice`.
## GDD Profil & sauvegarde (Visual/Audio Requirements) ; logique dans save_indicator_model.gd.

const Model := preload("res://src/ui/save_indicator_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const UiThemeScript := preload("res://src/ui/ui_theme.gd")

var model := Model.new()
var _icon_box: HBoxContainer
var _spinner: Control
var _message_panel: PanelContainer
var _message: Label
var _spin := 0.0


func _ready() -> void:
	layer = 110
	process_mode = Node.PROCESS_MODE_ALWAYS
	model.configure(GameData.get_domain("hud"))
	_build()
	var profile := get_node_or_null("/root/ProfileService")
	if profile != null:
		profile.connect("saved", model.on_saved)
		profile.connect("save_failed", model.on_failed)
		profile.connect("load_notice", model.on_notice)
		for m: String in profile.call("take_pending_notices"):
			model.on_notice(m)
	_refresh()


func _build() -> void:
	var root := Control.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(root)
	_icon_box = HBoxContainer.new()
	_icon_box.anchor_left = 1.0
	_icon_box.anchor_right = 1.0
	_icon_box.anchor_top = 1.0
	_icon_box.anchor_bottom = 1.0
	_icon_box.offset_left = -230
	_icon_box.offset_right = -28
	_icon_box.offset_top = -64
	_icon_box.offset_bottom = -28
	_icon_box.alignment = BoxContainer.ALIGNMENT_END
	_icon_box.add_theme_constant_override("separation", 10)
	_icon_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(_icon_box)
	var label := Label.new()
	label.text = tr("save.icon_label")
	label.add_theme_color_override("font_color", UiThemeScript.TEXT_DIM)
	label.add_theme_color_override("font_outline_color", Color.BLACK)
	label.add_theme_constant_override("outline_size", 6)
	label.add_theme_font_size_override("font_size", 20)
	_icon_box.add_child(label)
	_spinner = Control.new()
	_spinner.custom_minimum_size = Vector2(30, 30)
	_spinner.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_spinner.draw.connect(_draw_spinner)
	_icon_box.add_child(_spinner)
	_message_panel = PanelContainer.new()
	_message_panel.anchor_left = 0.5
	_message_panel.anchor_right = 0.5
	_message_panel.offset_left = -440
	_message_panel.offset_right = 440
	_message_panel.offset_top = 96
	_message_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var style := StyleBoxFlat.new()
	style.bg_color = Color(UiThemeScript.INK, 0.92)
	style.border_color = UiThemeScript.ACCENT
	style.set_border_width_all(2)
	style.set_corner_radius_all(6)
	style.content_margin_left = 22
	style.content_margin_right = 22
	style.content_margin_top = 14
	style.content_margin_bottom = 14
	_message_panel.add_theme_stylebox_override("panel", style)
	root.add_child(_message_panel)
	_message = Label.new()
	_message.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_message.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_message.add_theme_color_override("font_color", UiThemeScript.TEXT)
	_message.add_theme_font_size_override("font_size", 22)
	_message_panel.add_child(_message)


## Cercle de sauvegarde : anneau discret et un arc qui tourne (couleur d'accent de l'interface, pas l'or des récompenses).
func _draw_spinner() -> void:
	var c := _spinner.size * 0.5
	var r := minf(c.x, c.y) - 3.0
	_spinner.draw_arc(c, r, 0.0, TAU, 32, Color(UiThemeScript.TEXT_DIM, 0.35), 2.0, true)
	_spinner.draw_arc(c, r, _spin, _spin + PI * 0.9, 24, UiThemeScript.ACCENT, 3.0, true)
	_spinner.draw_circle(c, 3.0, UiThemeScript.ACCENT)


func _process(delta: float) -> void:
	model.tick(delta)
	_spin = fmod(_spin + delta * TAU * 1.2, TAU)
	_refresh()


func _refresh() -> void:
	_icon_box.visible = model.icon_visible()
	_icon_box.modulate.a = model.icon_alpha()
	if _icon_box.visible:
		_spinner.queue_redraw()
	var text := model.message()
	_message_panel.visible = text != ""
	_message.text = text
	_message_panel.modulate.a = model.message_alpha()
