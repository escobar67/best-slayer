extends Control
## Bandeau des mutateurs au début de la partie (GDD Mutateurs de partie R7, UI Requirements) :
## « Mutateur : Sang Chaud — … », une ligne par mutateur, en haut de l'écran pendant quelques secondes.
## Lit les mutateurs du MatchServer (aucune règle de jeu ici) ; durées dans mutators.json.

const GameData := preload("res://src/core/game_data.gd")
const HudModel := preload("res://src/ui/hud_model.gd")

## Directeur de vagues (donne accès au MatchServer une fois la partie démarrée)
var wave_manager: Node

var _panel: PanelContainer
var _box: VBoxContainer
var _shown := false
var _wait := 0.0
var _tween: Tween


func _ready() -> void:
	name = "MutatorBanner"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_panel = PanelContainer.new()
	_panel.name = "Panel"
	_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_panel.anchor_left = 0.5
	_panel.anchor_right = 0.5
	_panel.anchor_top = 0.0
	_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_panel.offset_top = 176.0
	_panel.add_theme_stylebox_override("panel", UiTheme.hud_plate(0, UiTheme.ACCENT, 26, 12))   # cadre unique du HUD
	add_child(_panel)
	_box = VBoxContainer.new()
	_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_panel.add_child(_box)
	_panel.visible = false
	_wait = float(GameData.get_domain("mutators").get("banner_delay", 0.6))


func _process(delta: float) -> void:
	if _shown:
		return
	_wait -= delta
	if _wait > 0.0:
		return
	var server: Node = wave_manager.get("server") if wave_manager != null else null
	if server == null or not is_instance_valid(server):
		return
	_shown = true
	show_lines(server.get("mutators").call("lines"))
	if server.has_signal("mutators_changed"):
		server.connect("mutators_changed", func() -> void: show_lines(server.get("mutators").call("lines")))


## Affiche les lignes puis les efface après `banner_seconds`. Liste vide : rien n'est affiché.
func show_lines(lines: Array) -> void:
	for child in _box.get_children():
		child.queue_free()
	if _tween and _tween.is_valid():
		_tween.kill()
	_panel.visible = not lines.is_empty()
	if lines.is_empty():
		return
	for line: Dictionary in lines:
		var label := Label.new()
		label.text = HudModel.mutator_line(tr("mutators.banner_line"), line)
		label.add_theme_font_size_override("font_size", 22)
		label.add_theme_color_override("font_color", UiTheme.TEXT)
		label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		label.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_box.add_child(label)
	_panel.modulate.a = 0.0
	_tween = create_tween()
	_tween.tween_property(_panel, "modulate:a", 1.0, 0.3)
	_tween.tween_interval(float(GameData.get_domain("mutators").get("banner_seconds", 6.0)))
	_tween.tween_property(_panel, "modulate:a", 0.0, 0.6)
	_tween.tween_callback(func() -> void: _panel.visible = false)
