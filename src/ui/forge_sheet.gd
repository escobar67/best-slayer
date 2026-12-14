extends Control
## Onglet « Arme » du Forgeron, version v3 « fer forgé » (maquette forge v5 validée par Juan David le 2026-12-14) :
## à gauche la liste des voies de l'arme et des mutations (icône, nom, effet « avant → après », rang en losanges),
## à droite la fiche de la ligne choisie (grande valeur « avant → après », description, schéma de portée, coût avec
## « Tu as N », bouton FORGER en laiton). L'onglet « Enchanter » garde l'ancienne plaque (refonte à part).
## Lecture seule : `refresh(server, slot)` relit l'état ; les achats passent par le signal `buy_requested`
## (forge_shop.gd → MatchServer.buy_at_forge, seul juge). Scène de 1920 × 1080 mise à l'échelle de la fenêtre.

signal buy_requested(action: String)
signal tab_requested(tab: String)
signal close_requested

const UiFonts := preload("res://src/core/ui_fonts.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const GameData := preload("res://src/core/game_data.gd")
const WalletBar := preload("res://src/ui/wallet_bar.gd")
const WalletModel := preload("res://src/ui/wallet_model.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const Model := preload("res://src/ui/forge_shop_model.gd")

const BASE := Vector2(1920, 1080)
const INK := Color8(237, 230, 214)
const INK_DIM := Color8(181, 173, 158)
const GOLD := Color8(184, 151, 90)
const GOLD_LIGHT := Color8(226, 204, 151)
const TEAL := Color8(92, 196, 190)
const WARN := Color(0.91, 0.81, 0.85)
const SLOT := preload("res://assets/ui/v3/slot_1x.png")
const BRASS := preload("res://assets/ui/v3/btn_brass.png")
const LIST_X := 115.0
const LIST_W := 985.0
const ROW_Y := 266.0
const ROW_H := 125.0
const DETAIL_X := 1176.0
const DETAIL_W := 630.0

var server: Node
var slot := 1

var _stage: Control
var _wallet_row: HBoxContainer
var _wallet: WalletBar
var _tab_weapon: Button
var _tab_items: Button
var _list: Control
var _rows: Array = []
var _row_nodes: Array = []
var _selected := 0
var _selected_action := ""
var _d_name: Label
var _d_sub: Label
var _d_before: Label
var _d_arrow: Label
var _d_after: Label
var _d_values: HBoxContainer
var _d_stat: Label
var _d_desc: Label
var _diagram: ReachDiagram
var _cost_box: HBoxContainer
var _forge: Button
var _forge_key: Label
var _reason: Label
var _badge: Label
var _status: Label
var _hint_box: HBoxContainer


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	# Fond plus sombre que l'ancienne plaque : la fiche se lit sans cadre (maquette forge v5)
	var shade := ColorRect.new()
	shade.name = "Shade"
	shade.color = Color(0.02, 0.025, 0.035, 0.55)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_stage = Control.new()
	_stage.name = "Stage"
	_stage.size = BASE
	_stage.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_stage)
	_build_header()
	_list = Control.new()
	_list.name = "List"
	_list.position = Vector2(LIST_X, ROW_Y)
	_list.size = Vector2(LIST_W, 600)
	_list.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_list)
	_build_detail()
	_build_footer()
	resized.connect(_fit)
	_fit()


func _fit() -> void:
	var k := minf(size.x / BASE.x, size.y / BASE.y) if size.x > 0.0 else 1.0
	_stage.scale = Vector2(k, k)
	_stage.position = (size - BASE * k) * 0.5


# --- Construction -----------------------------------------------------------------------------

func _build_header() -> void:
	var title := _label(tr("forge.screen_title").to_upper(), UiFonts.celeste_title(), 76, INK)
	title.name = "Title"
	title.position = Vector2(LIST_X - 3, 52)
	var intro := _label(tr("forge.intro"), UiFonts.body(), 20, INK_DIM)
	intro.position = Vector2(LIST_X, 140)
	_wallet_row = HBoxContainer.new()
	_wallet_row.alignment = BoxContainer.ALIGNMENT_END
	_wallet_row.position = Vector2(1000, 74)
	_wallet_row.size = Vector2(DETAIL_X + DETAIL_W - 1000, 48)
	_wallet_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_wallet_row)
	_wallet = WalletBar.new()
	_wallet.name = "ForgeSheetWallet"
	_wallet.count_font_size = 26
	_wallet.icon_size = Vector2(36, 40)
	_wallet.per_row = 0
	_wallet_row.add_child(_wallet)
	var tabs := HBoxContainer.new()
	tabs.name = "Tabs"
	tabs.position = Vector2(LIST_X + 50, 184)
	tabs.add_theme_constant_override("separation", 46)
	_stage.add_child(tabs)
	_tab_weapon = _tab(tabs, "weapon")
	_tab_items = _tab(tabs, "items")
	var rule := ColorRect.new()
	rule.color = Color(INK, 0.16)
	rule.position = Vector2(LIST_X, 232)
	rule.size = Vector2(DETAIL_X + DETAIL_W - LIST_X, 1)
	rule.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(rule)


func _tab(parent: HBoxContainer, tab: String) -> Button:
	var b := Button.new()
	b.name = "SheetTab_" + tab
	b.flat = true
	b.add_theme_font_override("font", UiFonts.celeste_title())
	b.add_theme_font_size_override("font_size", 30)
	b.add_theme_color_override("font_color", INK_DIM)
	b.add_theme_color_override("font_hover_color", INK)
	b.add_theme_color_override("font_focus_color", INK)
	b.add_theme_color_override("font_pressed_color", INK)
	for state in ["normal", "hover", "pressed", "focus", "hover_pressed"]:
		b.add_theme_stylebox_override(state, StyleBoxEmpty.new())
	var lit := StyleBoxFlat.new()
	lit.bg_color = Color(0, 0, 0, 0)
	lit.border_color = GOLD
	lit.border_width_bottom = 2
	b.add_theme_stylebox_override("focus", lit)
	b.pressed.connect(func() -> void: tab_requested.emit(tab))
	parent.add_child(b)
	return b


func _build_detail() -> void:
	_d_name = _label("", UiFonts.celeste_title(), 46, INK)
	_d_name.name = "DetailName"
	_d_name.position = Vector2(DETAIL_X, 262)
	_d_sub = _label("", UiFonts.celeste_tech(), 20, GOLD)
	_d_sub.name = "DetailSub"
	_d_sub.position = Vector2(DETAIL_X, 326)
	_d_values = HBoxContainer.new()
	_d_values.name = "DetailValues"
	_d_values.position = Vector2(DETAIL_X, 378)
	_d_values.add_theme_constant_override("separation", 22)
	_d_values.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_d_values)
	_d_before = _label("", UiFonts.body(), 38, INK_DIM, _d_values)
	_d_before.size_flags_vertical = Control.SIZE_SHRINK_END
	_d_arrow = _label("→", UiFonts.symbols(), 30, GOLD, _d_values)
	_d_arrow.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_d_after = _label("", UiFonts.celeste_number(), 56, INK, _d_values)
	_d_after.name = "DetailAfter"
	_d_stat = _label("", UiFonts.body(), 20, INK_DIM)
	_d_stat.position = Vector2(DETAIL_X, 462)
	_d_desc = _label("", UiFonts.body(), 21, INK)
	_d_desc.name = "DetailDesc"
	_d_desc.position = Vector2(DETAIL_X, 510)
	_d_desc.size = Vector2(560, 60)
	_d_desc.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_diagram = ReachDiagram.new()
	_diagram.name = "ReachDiagram"
	_diagram.position = Vector2(DETAIL_X + 30, 588)
	_diagram.size = Vector2(500, 160)
	_stage.add_child(_diagram)
	var rule := ColorRect.new()
	rule.color = Color(INK, 0.16)
	rule.position = Vector2(DETAIL_X, 770)
	rule.size = Vector2(DETAIL_W, 1)
	rule.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(rule)
	_cost_box = HBoxContainer.new()
	_cost_box.name = "Cost"
	_cost_box.position = Vector2(DETAIL_X, 790)
	_cost_box.size = Vector2(DETAIL_W, 40)
	_cost_box.add_theme_constant_override("separation", 10)
	_cost_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_cost_box)
	_forge = Button.new()
	_forge.name = "ForgeButton"
	_forge.position = Vector2(DETAIL_X, 850)
	_forge.custom_minimum_size = Vector2(360, 66)
	_forge.size = Vector2(360, 66)
	var brass := StyleBoxTexture.new()
	brass.texture = BRASS
	brass.set_texture_margin_all(28)
	var lit: StyleBoxTexture = brass.duplicate()
	lit.modulate_color = Color(1.18, 1.12, 1.0)
	var off: StyleBoxTexture = brass.duplicate()
	off.modulate_color = Color(0.45, 0.43, 0.4)
	_forge.add_theme_stylebox_override("normal", brass)
	_forge.add_theme_stylebox_override("hover", lit)
	_forge.add_theme_stylebox_override("pressed", lit)
	_forge.add_theme_stylebox_override("focus", lit)
	_forge.add_theme_stylebox_override("disabled", off)
	_forge.add_theme_font_override("font", UiFonts.celeste_title())
	_forge.add_theme_font_size_override("font_size", 30)
	for c in ["font_color", "font_hover_color", "font_pressed_color", "font_focus_color"]:
		_forge.add_theme_color_override(c, Color8(42, 29, 12))
	_forge.add_theme_color_override("font_disabled_color", Color8(30, 26, 20))
	_forge.pressed.connect(_buy_selected)
	_stage.add_child(_forge)
	_forge_key = _keycap(tr("Entrée"), _stage)
	_forge_key.position = Vector2(DETAIL_X + 380, 870)
	_reason = _label("", UiFonts.body(), 20, WARN)
	_reason.name = "Reason"
	_reason.position = Vector2(DETAIL_X, 928)
	_reason.size = Vector2(DETAIL_W, 30)
	_reason.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_badge = _label("", UiFonts.celeste_tech(), 20, GOLD_LIGHT)
	_badge.name = "Badge"
	_badge.position = Vector2(DETAIL_X, 870)


func _build_footer() -> void:
	var line := ColorRect.new()
	line.color = Color(INK, 0.14)
	line.position = Vector2(60, 988)
	line.size = Vector2(1800, 1)
	line.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(line)
	_status = _label("", UiFonts.body(), 20, INK_DIM)
	_status.name = "SheetStatus"
	_status.position = Vector2(62, 1004)
	_status.size = Vector2(1100, 30)
	_hint_box = HBoxContainer.new()
	_hint_box.position = Vector2(1160, 1002)
	_hint_box.size = Vector2(700, 40)
	_hint_box.alignment = BoxContainer.ALIGNMENT_END
	_hint_box.add_theme_constant_override("separation", 10)
	_hint_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_hint_box)


# --- Données ---------------------------------------------------------------------------------

## Relit la forge du joueur `slot_id` (onglet Arme) : liste, fiche, coût, bourse et aide des touches.
func refresh(server_node: Node, slot_id: int) -> void:
	server = server_node
	slot = slot_id
	if server == null:
		return
	_wallet.server = server
	_wallet.refresh()
	var state: Dictionary = server.forge_state(slot)
	var offer: Dictionary = server.forge_offer(slot)
	var mutation_cfg: Dictionary = RunForge.config().get("mutations", {})
	_rows = Model.sheet_rows(offer, state, mutation_cfg, RunForge.TRACK_PREFIX)
	_selected = Model.sheet_pick(_rows, _selected_action)
	_tab_weapon.text = tr("forge.tab_weapon")
	var host := server.get("remote") == null
	_tab_items.text = tr("forge.tab_items") % server.wallet(slot).amount("sap")
	_tab_items.visible = host
	_tab_weapon.add_theme_color_override("font_color", INK)
	_build_rows(state)
	_show_detail()
	_fill_hints()


## Texte de retour d'achat (« Arme renforcée » ou motif du refus) en pied d'écran.
func set_status(text: String, color: Color) -> void:
	_status.text = text
	_status.add_theme_color_override("font_color", color)


## Donne le focus à la ligne montrée (clavier, manette).
func focus_first() -> void:
	if _selected >= 0 and _selected < _row_nodes.size():
		(_row_nodes[_selected] as Button).grab_focus()


func _build_rows(state: Dictionary) -> void:
	for child in _list.get_children():
		_list.remove_child(child)
		child.queue_free()
	_row_nodes.clear()
	var hero: Node = server.forge_hero(slot)
	for i in _rows.size():
		var row: Dictionary = _rows[i]
		var b := Button.new()
		b.name = "Row_" + str(row["id"])
		b.position = Vector2(0, i * ROW_H)
		b.size = Vector2(LIST_W, ROW_H - 1)
		b.add_theme_font_size_override("font_size", 20)
		b.focus_mode = Control.FOCUS_ALL if row["kind"] != "locked" else Control.FOCUS_NONE
		b.mouse_filter = Control.MOUSE_FILTER_STOP if row["kind"] != "locked" else Control.MOUSE_FILTER_IGNORE
		for st in ["normal", "hover", "pressed", "focus", "disabled", "hover_pressed"]:
			b.add_theme_stylebox_override(st, StyleBoxEmpty.new())
		_list.add_child(b)
		_row_nodes.append(b)
		var glow := TextureRect.new()
		glow.name = "Glow"
		glow.texture = _row_glow()
		glow.size = b.size
		glow.mouse_filter = Control.MOUSE_FILTER_IGNORE
		b.add_child(glow)
		var bar := ColorRect.new()
		bar.name = "Bar"
		bar.color = GOLD
		bar.size = Vector2(3, ROW_H - 1)
		bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
		b.add_child(bar)
		var sep := ColorRect.new()
		sep.color = Color(INK, 0.08)
		sep.position = Vector2(0, ROW_H - 1)
		sep.size = Vector2(LIST_W - 165, 1)
		sep.mouse_filter = Control.MOUSE_FILTER_IGNORE
		b.add_child(sep)
		var frame := TextureRect.new()
		frame.texture = SLOT
		frame.position = Vector2(28, 22)
		frame.size = Vector2(80, 80)
		frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
		b.add_child(frame)
		var glyph := Glyph.new()
		glyph.kind = "lock" if row["kind"] == "locked" else ("mutation" if row["kind"] == "mutation" else str(i % 3))
		glyph.position = Vector2(28, 22)
		glyph.size = Vector2(80, 80)
		b.add_child(glyph)
		var locked: bool = row["kind"] == "locked"
		var name_text := tr("forge.mutations_header") if locked else str(row["label"])
		var title := _label(name_text, UiFonts.celeste_title(), 34, INK_DIM if locked else INK, b)
		title.position = Vector2(138, 22)
		var line := _label("", UiFonts.body(), 20, INK_DIM, b)
		line.position = Vector2(138, 70)
		if locked:
			line.text = tr("forge.mutations_locked") % [int(row["required"]), int(state.get("rank", 0))]
		else:
			line.text = _summary(hero, row)
		if row["kind"] == "track":
			var pips := Pips.new()
			pips.rank = int(row["rank"])
			pips.top = int(row["max"])
			pips.position = Vector2(LIST_W - 175, 34)
			pips.size = Vector2(150, 20)
			b.add_child(pips)
			var rank := _label((tr("forge.track_rank") % [int(row["rank"]), int(row["max"])]).to_upper(),
				UiFonts.celeste_tech(), 20, INK_DIM, b)
			rank.position = Vector2(LIST_W - 175, 62)
			rank.size = Vector2(150, 24)
			rank.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		elif row["kind"] == "mutation" and bool(row["done"]):
			var on := _label(tr("forge.mutation_on").to_upper(), UiFonts.celeste_tech(), 20, GOLD_LIGHT, b)
			on.position = Vector2(LIST_W - 175, 50)
			on.size = Vector2(150, 24)
			on.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		var index := i
		b.focus_entered.connect(func() -> void:
			if not Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT):
				_select(index))
		b.pressed.connect(func() -> void:
			if _selected == index:
				_buy_selected()
			else:
				_select(index))
	_paint_rows()


func _summary(hero: Node, row: Dictionary) -> String:
	var p := _preview(hero, row)
	if p.is_empty():
		return tr("forge.mastered") if bool(row["done"]) else str(row["desc"])
	if bool(row["done"]):
		return str(p["label"]) + "  " + str(p["before"])
	return str(p["label"]) + "  " + str(p["before"]) + "  →  " + str(p["after"])


## Première stat touchée par la ligne : {label, before, after} (valeurs sur une copie des stats du héros).
func _preview(hero: Node, row: Dictionary) -> Dictionary:
	var stats: Dictionary = row.get("stats", {})
	if hero == null or stats.is_empty():
		return {}
	var lines: Array = HudModel.item_preview(hero.get("stat_block"), {"id": "forge", "stats": stats},
		StatCatalog.apply_item, HudModel.stat_context(hero))
	if lines.is_empty():
		return {}
	var p: Dictionary = lines[0]
	var parts := Model.split_detail(str(p["before"]), str(p["after"]))
	return {"label": str(p["label"]), "before": str(parts["before"]), "after": str(parts["after"])}


func _select(index: int) -> void:
	if index < 0 or index >= _rows.size():
		return
	_selected = index
	_selected_action = str((_rows[index] as Dictionary)["action"])
	_paint_rows()
	_show_detail()


func _paint_rows() -> void:
	for i in _row_nodes.size():
		var b: Button = _row_nodes[i]
		var on := i == _selected
		(b.get_node("Glow") as CanvasItem).visible = on
		(b.get_node("Bar") as CanvasItem).visible = on


func _show_detail() -> void:
	if _selected < 0 or _selected >= _rows.size():
		return
	var row: Dictionary = _rows[_selected]
	var hero: Node = server.forge_hero(slot)
	var locked: bool = row["kind"] == "locked"
	var offer: Dictionary = server.forge_offer(slot)
	var weapon := str(offer.get("weapon", ""))
	_d_name.text = tr("forge.mutations_header") if locked else str(row["label"])
	var p := {} if locked else _preview(hero, row)
	match str(row["kind"]):
		"track":
			var r := int(row["rank"])
			var step := (tr("forge.track_rank") % [r, int(row["max"])]) if bool(row["done"]) \
				else (tr("forge.sheet.rank_step") % [r, r + 1])
			_d_sub.text = (step + "  " + String.chr(0xB7) + "  " + weapon).to_upper()
			_d_desc.text = str(row["desc"])
		"mutation":
			_d_sub.text = (tr("forge.mutations_header") + "  " + String.chr(0xB7) + "  " + weapon).to_upper()
			_d_desc.text = tr("forge.mutations_open")
		_:
			_d_sub.text = ""
			_d_desc.text = tr("forge.mutations_locked") % [int(row["required"]),
				int(server.forge_state(slot).get("rank", 0))]
	var done := bool(row["done"])
	_d_values.visible = not p.is_empty()
	_d_stat.visible = not p.is_empty()
	if not p.is_empty():
		_d_stat.text = str(p["label"])
		_d_before.visible = not done
		_d_arrow.visible = not done
		_d_before.text = str(p["before"])
		_d_after.text = str(p["before"]) if done else str(p["after"])
	_diagram.visible = not done and not p.is_empty() and Model.is_reach(row.get("stats", {}))
	if _diagram.visible:
		_diagram.before_text = str(p["before"])
		_diagram.after_text = str(p["after"])
		_diagram.ratio = clampf(Model.first_number(str(p["before"])) / maxf(Model.first_number(str(p["after"])), 0.01),
			0.3, 1.0)
		_diagram.caption = tr("forge.sheet.now_hit")
		_diagram.queue_redraw()
	_d_desc.position.y = 470.0 + (40.0 if not p.is_empty() else -110.0)
	_fill_cost(row)
	var action := str(row["action"])
	var can_buy := not locked and not done
	_forge.visible = can_buy
	_forge_key.visible = can_buy
	_badge.visible = done
	_badge.text = (tr("forge.mastered") if row["kind"] == "track" else tr("forge.mutation_on")).to_upper()
	_reason.text = ""
	if can_buy:
		_forge.text = (tr("forge.sheet.forge") if row["kind"] == "track" else tr("forge.sheet.mutate")).to_upper()
		var reason: String = server.forge_refusal(action, slot)
		_forge.disabled = reason != ""
		_reason.text = server.forge_text(reason, action, slot) if reason != "" else ""


func _fill_cost(row: Dictionary) -> void:
	for child in _cost_box.get_children():
		_cost_box.remove_child(child)
		child.queue_free()
	var show: bool = row["kind"] != "locked" and not bool(row["done"])
	_cost_box.visible = show
	if not show:
		return
	var cost: Dictionary = server.forge_cost(slot)
	if row["kind"] == "mutation":
		var cfg: Dictionary = RunForge.config().get("mutations", {})
		cost = {"gold": int(cfg.get("gold", 75)), "bones": int(cfg.get("bones", 1))}
	var caption := _label(tr("forge.sheet.cost").to_upper(), UiFonts.celeste_tech(), 20, INK_DIM, _cost_box)
	caption.custom_minimum_size.x = 110
	caption.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	var config := GameData.get_domain("currencies")
	var amounts: Dictionary = server.wallet(slot).call("amounts")
	var icons := {}
	for r: Dictionary in WalletModel.rows(config, amounts):
		icons[r["id"]] = r["icon"]
	for part: Array in Model.cost_parts(cost):
		var id := str(part[1])
		var icon := TextureRect.new()
		icon.texture = UiTheme.texture(str(icons.get(id, ""))) if str(icons.get(id, "")) != "" else null
		icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		icon.custom_minimum_size = Vector2(32, 34)
		icon.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_cost_box.add_child(icon)
		var held := int(amounts.get(id, 0))
		var n := _label(str(int(part[0])), UiFonts.celeste_number(), 28, INK if held >= int(part[0]) else WARN,
			_cost_box)
		n.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		var have := _label(tr("forge.sheet.have") % held, UiFonts.body(), 20, INK_DIM, _cost_box)
		have.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		have.custom_minimum_size.x = 110


func _fill_hints() -> void:
	for child in _hint_box.get_children():
		_hint_box.remove_child(child)
		child.queue_free()
	var interact := Settings.binding_label("interact", "kb")
	for pair: Array in [[tr("Entrée"), tr("forge.sheet.forge")], [interact, tr("forge.sheet.resume")]]:
		_keycap(str(pair[0]), _hint_box)
		var what := _label(str(pair[1]), UiFonts.celeste_tech(), 20, INK, _hint_box)
		what.custom_minimum_size.x = 110


func _buy_selected() -> void:
	if _selected < 0 or _selected >= _rows.size():
		return
	var row: Dictionary = _rows[_selected]
	if row["kind"] == "locked" or bool(row["done"]):
		return
	_selected_action = str(row["action"])
	buy_requested.emit(_selected_action)


# --- Petits outils ---------------------------------------------------------------------------

func _row_glow() -> GradientTexture2D:
	var g := Gradient.new()
	g.colors = PackedColorArray([Color(GOLD, 0.2), Color(GOLD, 0.05), Color(GOLD, 0.0)])
	g.offsets = PackedFloat32Array([0.0, 0.6, 1.0])
	var t := GradientTexture2D.new()
	t.gradient = g
	t.width = 256
	t.height = 8
	return t


func _keycap(text: String, parent: Node) -> Label:
	var key := _label(text, UiFonts.celeste_tech(), 20, INK, parent)
	var cap := StyleBoxFlat.new()
	cap.bg_color = Color(0.05, 0.045, 0.04, 0.92)
	cap.border_color = Color8(120, 98, 60)
	cap.set_border_width_all(1)
	cap.set_corner_radius_all(3)
	cap.content_margin_left = 8
	cap.content_margin_right = 8
	key.add_theme_stylebox_override("normal", cap)
	key.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	return key


func _label(text: String, font: Font, px: int, color: Color, parent: Node = null) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", px)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	(parent if parent != null else _stage).add_child(l)
	return l


## Losanges de rang : pleins (or) jusqu'au rang acquis, creux ensuite.
class Pips extends Control:
	var rank := 0
	var top := 3

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var step := 22.0
		var x0 := size.x * 0.5 - step * (top - 1) * 0.5
		for i in top:
			var c := Vector2(x0 + i * step, size.y * 0.5)
			var pts := PackedVector2Array([c + Vector2(0, -7), c + Vector2(7, 0), c + Vector2(0, 7), c + Vector2(-7, 0)])
			if i < rank:
				draw_colored_polygon(pts, Color8(226, 190, 110))
			pts.append(pts[0])
			draw_polyline(pts, Color8(226, 190, 110) if i < rank else Color8(140, 132, 118), 1.5, true)


## Pictogramme provisoire d'une ligne (en attendant les icônes peintes) : lame, plume, étoile, mutation, cadenas.
class Glyph extends Control:
	var kind := "0"

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var c := size * 0.5
		var ink := Color8(237, 230, 214)
		match kind:
			"0":
				draw_line(c + Vector2(-14, 14), c + Vector2(14, -14), ink, 3.0, true)
			"1":
				draw_colored_polygon(PackedVector2Array([c + Vector2(-13, 14), c + Vector2(4, -6), c + Vector2(14, -15),
					c + Vector2(6, 2)]), ink)
			"2":
				var pts := PackedVector2Array()
				for k in 8:
					var r := 16.0 if k % 2 == 0 else 4.5
					pts.append(c + Vector2.from_angle(-PI / 2.0 + k * PI / 4.0) * r)
				draw_colored_polygon(pts, ink)
			"mutation":
				draw_arc(c, 12.0, 0.0, TAU, 32, Color8(184, 151, 90), 2.5, true)
				draw_circle(c, 4.0, ink)
			"lock":
				var dim := Color8(140, 134, 124)
				draw_rect(Rect2(c + Vector2(-11, -2), Vector2(22, 17)), dim)
				draw_arc(c + Vector2(0, -3), 7.5, PI, TAU, 16, dim, 3.0, true)


## Schéma de portée (voies d'allonge) : cône de l'ancien rayon, arc de la nouvelle portée et ennemi « désormais
## touché » posé dessus.
class ReachDiagram extends Control:
	var ratio := 0.9
	var before_text := ""
	var after_text := ""
	var caption := ""

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var o := Vector2(10, size.y * 0.5)
		var r_new := 160.0
		var r_old := r_new * ratio
		var half := deg_to_rad(30.0)
		var cone := PackedVector2Array([o])
		for k in 17:
			cone.append(o + Vector2.from_angle(-half + 2.0 * half * k / 16.0) * r_old)
		draw_colored_polygon(cone, Color(0.16, 0.14, 0.12, 0.95))
		cone.append(o)
		draw_polyline(cone, Color8(150, 140, 120), 1.5, true)
		draw_arc(o, r_new, -half - 0.04, half + 0.04, 24, Color8(92, 196, 190), 5.0, true)
		draw_arc(o, r_new + 4.0, -half - 0.04, half + 0.04, 24, Color(0.36, 0.77, 0.75, 0.3), 3.0, true)
		draw_circle(o, 9.0, Color8(237, 230, 214), false, 2.0, true)
		draw_line(o + Vector2(9, 0), o + Vector2(28, 0), Color8(237, 230, 214), 2.0, true)
		var inside := o + Vector2.from_angle(-0.32) * r_old * 0.72
		draw_circle(inside, 5.0, Color8(200, 50, 46))
		var edge := o + Vector2(r_new - 2.0, 0)
		draw_circle(edge, 7.0, Color8(200, 50, 46))
		draw_circle(edge, 7.0, Color8(237, 230, 214), false, 1.5, true)
		var font := UiFonts.body()
		draw_string(font, o + Vector2(r_new + 22, -48), after_text, HORIZONTAL_ALIGNMENT_LEFT, -1, 20,
			Color8(237, 230, 214))
		draw_string(font, o + Vector2(r_new + 22, -28), before_text, HORIZONTAL_ALIGNMENT_LEFT, -1, 17,
			Color8(181, 173, 158))
		draw_string(font, o + Vector2(r_new + 22, 6), caption, HORIZONTAL_ALIGNMENT_LEFT, -1, 18,
			Color8(92, 196, 190))
