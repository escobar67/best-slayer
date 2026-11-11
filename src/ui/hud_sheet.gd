extends Control
## Tableau de bord (touche Tab, maintenue) : objets groupés et triés par rareté à gauche,
## stats avec détail par source à droite. Se reconstruit à chaque ouverture ; ne met pas le jeu en pause.

const HudModel := preload("res://src/ui/hud_model.gd")
const GameData := preload("res://src/core/game_data.gd")

var _player: Node
var _items_box: VBoxContainer
var _stats_box: VBoxContainer
var _panel: PanelContainer
var _rarity_colors := {}
var _item_names := {}


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	z_index = 50   # au-dessus de tout le HUD de combat (barres, plaques, aide des touches)
	_player = get_tree().get_first_node_in_group("player")
	var loot: Dictionary = GameData.get_domain("loot_items")
	for r: String in loot.get("rarities", {}):
		_rarity_colors[r] = Color(str(loot["rarities"][r].get("color", "#ffffff")))
	for it: Dictionary in loot.get("items", []):
		_item_names[str(it["id"])] = str(it.get("name", it["id"]))
	_build()
	visible = false


func _build() -> void:
	var shade := ColorRect.new()
	shade.color = Color(0.02, 0.02, 0.04, 0.86)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_panel = PanelContainer.new()
	_panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	center.add_child(_panel)
	var cols := HBoxContainer.new()
	cols.add_theme_constant_override("separation", 40)
	_panel.add_child(cols)
	_items_box = _column(cols, "OBJETS", 380)
	_stats_box = _column(cols, "STATISTIQUES", 520)


func _column(parent: Control, title: String, width: int) -> VBoxContainer:
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(width, 520)
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(scroll)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	scroll.add_child(box)
	var t := Label.new()
	t.text = title
	t.theme_type_variation = &"HeaderLabel"
	t.add_theme_font_size_override("font_size", 26)
	box.add_child(t)
	return box


func _process(_delta: float) -> void:
	var want := Input.is_action_pressed("sheet") and _player != null and not get_tree().paused
	if want and not visible:
		_refresh()
	visible = want


func _clear(box: VBoxContainer) -> void:
	for i in range(box.get_child_count() - 1, 0, -1):  # garde le titre
		box.get_child(i).queue_free()


func _line(parent: Control, text: String, size: int, color: Color) -> void:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(l)


func _refresh() -> void:
	_clear(_items_box)
	_clear(_stats_box)
	var items := HudModel.group_items(_player.get("picked_items"))
	if items.is_empty():
		_line(_items_box, "Aucun objet pour l'instant.", 18, Color(0.7, 0.7, 0.75))
	for it: Dictionary in items:
		var c: Color = _rarity_colors.get(it["rarity"], Color.WHITE)
		_line(_items_box, "%s%s" % [it["name"], ("  ×%d" % it["count"]) if it["count"] > 1 else ""], 20, c)
		_line(_items_box, str(it["description"]), 14, Color(0.72, 0.72, 0.78))
	var block: Object = _player.get("stat_block")
	for row: Dictionary in HudModel.stat_rows(block, _item_names, HudModel.stat_context(_player)):
		_line(_stats_box, "%s :  %s%s" % [row["label"], row["text"], "  (plafond)" if row["at_cap"] else ""], 20, Color.WHITE)
		var shown := 0
		for ln: Dictionary in row["lines"]:
			if shown >= 4:
				break
			shown += 1
			_line(_stats_box, "      %s  %s" % [HudModel.format_modifier(ln["layer"], ln["value"], row["fmt"]), ln["source"]], 14, Color(0.62, 0.66, 0.75))
