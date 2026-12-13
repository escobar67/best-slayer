extends Control
## Tableau de bord (touche Tab, maintenue) : objets groupés et triés par rareté à gauche,
## stats avec détail par source à droite. Se reconstruit à chaque ouverture ; ne met pas le jeu en pause.

const HudModel := preload("res://src/ui/hud_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const WalletModel := preload("res://src/ui/wallet_model.gd")

var _player: Node
var _items_box: VBoxContainer
var _stats_box: VBoxContainer
var _panel: PanelContainer
var _seed_label: Label
var _mutators_label: Label
var _rarity_colors := {}
var _rarity_labels := {}
var _item_names := {}


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	z_index = 50   # au-dessus de tout le HUD de combat (barres, plaques, aide des touches)
	_player = Feedback.local_hero_near(self)   # héros local (plan multijoueur E03b)
	var loot: Dictionary = GameData.get_domain("loot_items")
	for r: String in loot.get("rarities", {}):
		_rarity_colors[r] = Color(str(loot["rarities"][r].get("color", "#ffffff")))
		_rarity_labels[r] = str(loot["rarities"][r].get("label", r))
	for it: Dictionary in loot.get("items", []):
		_item_names[str(it["id"])] = str(it.get("name", it["id"]))
	# Sources « mutator:<id> » du détail des stats : nom lisible du mutateur
	var mutator_catalog: Dictionary = GameData.get_domain("mutators").get("mutators", {})
	for id: String in mutator_catalog:
		_item_names["mutator:" + id] = str(mutator_catalog[id].get("label", id))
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
	var page := VBoxContainer.new()
	page.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_panel.add_child(page)
	var cols := HBoxContainer.new()
	cols.add_theme_constant_override("separation", 40)
	page.add_child(cols)
	_items_box = _column(cols, tr("OBJETS"), 380)
	_stats_box = _column(cols, tr("STATISTIQUES"), 520)
	# Graine de la partie : hors du défilement pour rester toujours visible (GDD HUD R4)
	_seed_label = Label.new()
	_seed_label.name = "SeedLabel"
	_seed_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_seed_label.add_theme_font_size_override("font_size", 18)
	_seed_label.add_theme_color_override("font_color", Color(0.8, 0.8, 0.85))
	_seed_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	page.add_child(_seed_label)
	# Mutateurs de la partie (GDD Mutateurs de partie R7) : toujours visibles, sous la graine
	_mutators_label = Label.new()
	_mutators_label.name = "MutatorsLabel"
	_mutators_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_mutators_label.add_theme_font_size_override("font_size", 18)
	_mutators_label.add_theme_color_override("font_color", UiTheme.TEXT)
	_mutators_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	page.add_child(_mutators_label)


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
		_line(_items_box, tr("Aucun objet pour l'instant."), 18, Color(0.7, 0.7, 0.75))
	for section: Dictionary in HudModel.rarity_sections(items):
		var rarity := str(section["rarity"])
		var c: Color = _rarity_colors.get(rarity, Color.WHITE)
		_line(_items_box, "—  %s  (%d)" % [str(_rarity_labels.get(rarity, rarity)).to_upper(), int(section["count"])], 16, c.darkened(0.15))
		for it: Dictionary in section["items"]:
			_line(_items_box, "%s%s" % [it["name"], ("  ×%d" % it["count"]) if it["count"] > 1 else ""], 20, c)
			_line(_items_box, str(it["description"]), 14, Color(0.72, 0.72, 0.78))
	# Ressources de la partie (GDD Monnaies & matériaux) : solde, plafond et usage de chacune
	var match_server := _player.get_parent().get_node_or_null("MatchServer") if _player.get_parent() != null else null
	if match_server != null and match_server.has_method("wallet") and bool(match_server.call("economy_enabled")):
		_line(_items_box, tr("wallet.sheet_title"), 16, Color(0.9, 0.78, 0.4))
		for res: Dictionary in WalletModel.rows(GameData.get_domain("currencies"), match_server.call("wallet", Feedback.local_slot(self)).call("amounts")):
			_line(_items_box, tr("wallet.sheet_line") % [res["label"], res["amount"], res["cap"]], 18, res["color"])
			_line(_items_box, str(res["usage"]), 14, Color(0.72, 0.72, 0.78))
	var block: Object = _player.get("stat_block")
	for row: Dictionary in HudModel.stat_rows(block, _item_names, HudModel.stat_context(_player)):
		_line(_stats_box, "%s :  %s%s" % [row["label"], row["text"], tr("  (plafond)") if row["at_cap"] else ""], 20, Color.WHITE)
		var shown := 0
		for ln: Dictionary in row["lines"]:
			if shown >= 4:
				break
			shown += 1
			_line(_stats_box, "      %s  %s" % [HudModel.format_modifier(ln["layer"], ln["value"], row["fmt"]), ln["source"]], 14, Color(0.62, 0.66, 0.75))
	_seed_label.text = HudModel.seed_line(int(Rng.master_seed()))
	_mutators_label.text = "\n".join(_mutator_lines())


## Lignes « Mutateurs » : une par mutateur actif, ou la mention qu'il n'y en a pas.
func _mutator_lines() -> PackedStringArray:
	var out := PackedStringArray()
	var server: Node = _player.get_parent().get_node_or_null("MatchServer") if _player.get_parent() != null else null
	var lines: Array = server.get("mutators").call("lines") if server != null and server.get("mutators") != null else []
	for line: Dictionary in lines:
		out.append(HudModel.mutator_line(tr("mutators.banner_line"), line))
	if out.is_empty():
		out.append(tr("mutators.sheet_none"))
	return out
