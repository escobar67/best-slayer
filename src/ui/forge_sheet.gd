extends Control
## Onglet « Arme » du Forgeron, version v3 « fer forgé » (maquette forge v5 validée par Juan David le 2026-12-14) :
## à gauche la liste des voies de l'arme et des mutations (icône, nom, effet « avant → après », rang en losanges),
## à droite la fiche de la ligne choisie (grande valeur « avant → après », description, coût avec
## « Tu as N », bouton FORGER en laiton). L'onglet « Enchanter » garde l'ancienne plaque (refonte à part).
## Lecture seule : `refresh(server, slot)` relit l'état ; les achats passent par le signal `buy_requested`
## (forge_shop.gd → MatchServer.buy_at_forge, seul juge). Scène de 1920 × 1080 mise à l'échelle de la fenêtre.

signal buy_requested(action: String)
signal tab_requested(tab: String)
## Onglet Objets : passer à l'objet précédent (−1) ou suivant (+1) ; payer l'enchantement `enchant_id` de l'objet `item_id`.
signal item_step(step: int)
signal enchant_requested(item_id: String, enchant_id: String)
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
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Enchantments := preload("res://src/gameplay/items/enchantments.gd")

const BASE := Vector2(1920, 1080)
const INK := Color8(237, 230, 214)
const INK_DIM := Color8(181, 173, 158)
const GOLD := Color8(184, 151, 90)
const GOLD_LIGHT := Color8(226, 204, 151)
const IRON := Color8(30, 28, 26)
const IRON_DARK := Color8(17, 16, 15)
const RUST := Color8(164, 71, 58)
const WARN := Color(0.91, 0.81, 0.85)
const SLOT := preload("res://assets/ui/v3/slot_1x.png")
const BACKDROP := preload("res://assets/shaders/canvas_ui_menu_backdrop.gdshader")
const MARGIN := 96.0
const LIST_X := 96.0
const LIST_W := 700.0
const ROW_Y := 270.0
const ROW_H := 112.0
const SHOW_X := 820.0
const SHOW_W := 340.0
const DETAIL_X := 1184.0
const DETAIL_Y := 258.0
const DETAIL_W := 640.0
const DETAIL_H := 650.0
const PAD := 40.0


var server: Node
var slot := 1
## Onglet montré (« weapon » ou « items ») et objet montré de l'onglet Objets (−1 : le premier pas encore enchanté) ; posés par forge_shop.gd.
var tab := "weapon"
var enchant_index := -1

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
var _plate: Control
var _d_name: Label
var _d_sub: Label
var _d_box: Control
var _d_before: Label
var _d_arrow: Label
var _d_after: Label
var _d_delta: Label
var _d_values: HBoxContainer
var _d_stat: Label
var _d_desc: Label
var _cost_box: HBoxContainer
var _forge: Button
var _forge_key: Label
var _reason: Label
var _badge: Label
var _status: Label
var _hint_box: HBoxContainer
var _showcase: WeaponShowcase
var _weapon_name: Label
var _weapon_rank: Label
var _weapon_notches: Notches
var _last_ranks := -1
var _item_id := ""
var _item_art: TextureRect
var _item_prev: Button
var _item_next: Button
var _empty: Label


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	# Le jeu reste visible derrière (demande de Juan David, 2026-12-14), mais flouté, désaturé et assombri
	# (critique extérieure du 2026-12-14 : le décor et le héros faisaient concurrence au menu).
	var shade := ColorRect.new()
	shade.name = "Shade"
	shade.color = Color(0.02, 0.025, 0.035, 0.72)
	var mat := ShaderMaterial.new()
	mat.shader = BACKDROP
	shade.material = mat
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
	_build_showcase()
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
	var title := _label(tr("forge.screen_title").to_upper(), UiFonts.celeste_title(), 64, INK)
	title.name = "Title"
	title.position = Vector2(MARGIN - 3, 46)
	var intro := _label(tr("forge.intro"), UiFonts.body(), 22, Color(INK, 0.7))
	intro.position = Vector2(MARGIN, 124)
	_wallet_row = HBoxContainer.new()
	_wallet_row.alignment = BoxContainer.ALIGNMENT_END
	_wallet_row.position = Vector2(1100, 62)
	_wallet_row.size = Vector2(BASE.x - MARGIN - 1100, 56)
	_wallet_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_wallet_row)
	var purse := PanelContainer.new()
	var purse_style := _plate_style(Color(IRON_DARK, 0.85), Color(GOLD, 0.3))
	purse_style.content_margin_left = 22
	purse_style.content_margin_right = 22
	purse_style.content_margin_top = 6
	purse_style.content_margin_bottom = 6
	purse.add_theme_stylebox_override("panel", purse_style)
	purse.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_wallet_row.add_child(purse)
	_wallet = WalletBar.new()
	_wallet.name = "ForgeSheetWallet"
	_wallet.count_font_size = 26
	_wallet.icon_size = Vector2(32, 36)
	_wallet.per_row = 0
	purse.add_child(_wallet)
	var tabs := HBoxContainer.new()
	tabs.name = "Tabs"
	tabs.position = Vector2(MARGIN, 182)
	tabs.add_theme_constant_override("separation", 40)
	_stage.add_child(tabs)
	_tab_weapon = _tab(tabs, "weapon")
	_tab_items = _tab(tabs, "items")
	var rule := Rule.new()
	rule.position = Vector2(MARGIN, 238)
	rule.size = Vector2(BASE.x - 2.0 * MARGIN, 2)
	_stage.add_child(rule)


func _tab(parent: HBoxContainer, tab: String) -> Button:
	var b := Button.new()
	b.name = "SheetTab_" + tab
	b.add_theme_font_override("font", UiFonts.celeste_title())
	b.add_theme_font_size_override("font_size", 30)
	b.add_theme_color_override("font_color", Color(INK, 0.5))
	b.add_theme_color_override("font_hover_color", INK)
	b.add_theme_color_override("font_focus_color", INK)
	b.add_theme_color_override("font_pressed_color", INK)
	for state in ["normal", "hover", "pressed", "focus", "hover_pressed"]:
		var empty := StyleBoxEmpty.new()
		empty.content_margin_bottom = 8
		b.add_theme_stylebox_override(state, empty)
	b.pressed.connect(func() -> void: tab_requested.emit(tab))
	parent.add_child(b)
	return b


## Onglet affiché : texte plein et souligné d'or (2 px) sur toute la largeur du mot.
func _set_active_tab(b: Button) -> void:
	var lit := StyleBoxFlat.new()
	lit.bg_color = Color(0, 0, 0, 0)
	lit.border_color = GOLD
	lit.border_width_bottom = 2
	lit.content_margin_bottom = 8
	for state in ["normal", "hover", "pressed", "focus", "hover_pressed"]:
		b.add_theme_stylebox_override(state, lit)
	b.add_theme_color_override("font_color", INK)


## Colonne centrale : l'arme en 3D sur une lueur d'enclume, son nom et son rang (remplit le vide de la v3b).
func _build_showcase() -> void:
	_showcase = WeaponShowcase.new()
	_showcase.name = "Showcase"
	_showcase.position = Vector2(SHOW_X, 270)
	_showcase.size = Vector2(SHOW_W, 540)
	_stage.add_child(_showcase)
	_weapon_name = _label("", UiFonts.celeste_title(), 30, INK)
	_weapon_name.name = "WeaponName"
	_weapon_name.position = Vector2(SHOW_X - 40, 818)
	_weapon_name.size = Vector2(SHOW_W + 80, 40)
	_weapon_name.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_weapon_rank = _label("", UiFonts.celeste_tech(), 20, GOLD)
	_weapon_rank.name = "WeaponRank"
	_weapon_rank.position = Vector2(SHOW_X - 40, 862)
	_weapon_rank.size = Vector2(SHOW_W + 80, 28)
	_weapon_rank.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_weapon_notches = Notches.new()
	_weapon_notches.position = Vector2(SHOW_X, 896)
	_weapon_notches.size = Vector2(SHOW_W, 12)
	_weapon_notches.notch = Vector2(26, 8)
	_weapon_notches.centered = true
	_stage.add_child(_weapon_notches)
	_build_item_panel()


## Onglet Objets, colonne centrale : l'emblème de la famille du pouvoir à la place de l'arme, avec ◀ ▶ pour changer d'objet.
func _build_item_panel() -> void:
	_item_art = TextureRect.new()
	_item_art.name = "ItemArt"
	_item_art.position = Vector2(SHOW_X + 20, 330)
	_item_art.size = Vector2(SHOW_W - 40, SHOW_W - 40)
	_item_art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_item_art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_item_art.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_item_art)
	_item_prev = _picker("\u25C0", Vector2(SHOW_X, 812), -1)
	_item_next = _picker("\u25B6", Vector2(SHOW_X + SHOW_W - 50, 812), 1)
	_empty = _label("", UiFonts.body(), 24, INK_DIM)
	_empty.name = "EmptyHint"
	_empty.position = Vector2(LIST_X, ROW_Y + 20)
	_empty.size = Vector2(DETAIL_X - LIST_X - 60, 120)
	_empty.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_empty.visible = false


func _picker(glyph: String, pos: Vector2, step: int) -> Button:
	var b := Button.new()
	b.name = "ItemStep" + ("Next" if step > 0 else "Prev")
	b.text = glyph
	b.position = pos
	b.size = Vector2(50, 50)
	b.add_theme_font_override("font", UiFonts.symbols())
	b.add_theme_font_size_override("font_size", 30)
	b.add_theme_color_override("font_color", GOLD_LIGHT)
	b.add_theme_color_override("font_disabled_color", Color(INK, 0.2))
	for st in ["normal", "hover", "pressed", "focus", "disabled", "hover_pressed"]:
		b.add_theme_stylebox_override(st, _plate_style(Color(IRON_DARK, 0.7), Color(GOLD, 0.4 if st != "hover" else 0.9)))
	b.pressed.connect(func() -> void: item_step.emit(step))
	_stage.add_child(b)
	b.visible = false
	return b


func _build_detail() -> void:
	_plate = IronPlate.new()
	_plate.name = "Detail"
	_plate.position = Vector2(DETAIL_X, DETAIL_Y)
	_plate.size = Vector2(DETAIL_W, DETAIL_H)
	_stage.add_child(_plate)
	var w := DETAIL_W - 2.0 * PAD
	_d_name = _label("", UiFonts.celeste_title(), 44, INK, _plate)
	_d_name.name = "DetailName"
	_d_name.position = Vector2(PAD, 30)
	_d_name.size = Vector2(w, 56)
	_d_name.clip_text = true
	_d_name.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_d_sub = _label("", UiFonts.celeste_tech(), 20, GOLD, _plate)
	_d_sub.name = "DetailSub"
	_d_sub.position = Vector2(PAD, 92)
	# Encart de la statistique : libellé, valeur avant (pâle) → après (grande), écart en or, même ligne de base
	_d_box = InsetBox.new()
	_d_box.position = Vector2(PAD, 138)
	_d_box.size = Vector2(w, 148)
	_plate.add_child(_d_box)
	_d_stat = _label("", UiFonts.body(), 22, INK_DIM, _d_box)
	_d_stat.position = Vector2(22, 14)
	_d_values = HBoxContainer.new()
	_d_values.name = "DetailValues"
	_d_values.position = Vector2(22, 50)
	_d_values.size = Vector2(w - 44, 80)
	_d_values.add_theme_constant_override("separation", 18)
	_d_values.alignment = BoxContainer.ALIGNMENT_BEGIN
	_d_values.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_d_box.add_child(_d_values)
	_d_before = _label("", UiFonts.body(), 36, Color(INK, 0.55), _d_values)
	_d_arrow = _label("→", UiFonts.symbols(), 30, GOLD, _d_values)
	_d_after = _label("", UiFonts.celeste_number(), 60, INK, _d_values)
	_d_after.name = "DetailAfter"
	_d_delta = _label("", UiFonts.celeste_number(), 24, GOLD_LIGHT, _d_values)
	_d_delta.name = "DetailDelta"
	for l: Label in [_d_before, _d_arrow, _d_after, _d_delta]:
		l.size_flags_vertical = Control.SIZE_SHRINK_END
		l.vertical_alignment = VERTICAL_ALIGNMENT_BOTTOM
	_d_desc = _label("", UiFonts.body(), 22, INK, _plate)
	_d_desc.name = "DetailDesc"
	_d_desc.position = Vector2(PAD, 308)
	_d_desc.size = Vector2(w, 96)
	_d_desc.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_d_desc.max_lines_visible = 3
	_d_desc.add_theme_constant_override("line_spacing", 6)
	var rule := Rule.new()
	rule.position = Vector2(PAD, 424)
	rule.size = Vector2(w, 2)
	_plate.add_child(rule)
	_cost_box = HBoxContainer.new()
	_cost_box.name = "Cost"
	_cost_box.position = Vector2(PAD, 446)
	_cost_box.size = Vector2(w, 44)
	_cost_box.add_theme_constant_override("separation", 10)
	_cost_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_plate.add_child(_cost_box)
	_forge = Button.new()
	_forge.name = "ForgeButton"
	_forge.position = Vector2(PAD, 516)
	_forge.custom_minimum_size = Vector2(w, 72)
	_forge.size = Vector2(w, 72)
	var rest := _plate_style(Color(IRON, 0.95), GOLD, 2)
	var lit := _plate_style(GOLD, GOLD_LIGHT, 2)
	lit.bg_color = GOLD
	var off := _plate_style(Color(IRON_DARK, 0.9), Color(INK, 0.18), 1)
	_forge.add_theme_stylebox_override("normal", rest)
	_forge.add_theme_stylebox_override("hover", lit)
	_forge.add_theme_stylebox_override("pressed", lit)
	_forge.add_theme_stylebox_override("focus", lit)
	_forge.add_theme_stylebox_override("disabled", off)
	_forge.add_theme_font_override("font", UiFonts.celeste_title())
	_forge.add_theme_font_size_override("font_size", 32)
	_forge.add_theme_color_override("font_color", GOLD_LIGHT)
	for c in ["font_hover_color", "font_pressed_color", "font_focus_color"]:
		_forge.add_theme_color_override(c, Color8(28, 22, 14))
	_forge.add_theme_color_override("font_disabled_color", Color(INK, 0.4))
	_forge.pressed.connect(_buy_selected)
	_plate.add_child(_forge)
	# Touche dans le bouton, à gauche (plus de doublon posé à côté)
	_forge_key = _keycap(tr("Entrée"), _forge)
	_forge_key.position = Vector2(18, 20)
	_reason = _label("", UiFonts.body(), 20, WARN, _plate)
	_reason.name = "Reason"
	_reason.position = Vector2(PAD, 598)
	_reason.size = Vector2(w, 30)
	_reason.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_badge = _label("", UiFonts.celeste_tech(), 24, GOLD_LIGHT, _plate)
	_badge.name = "Badge"
	_badge.position = Vector2(PAD, 536)
	_badge.size = Vector2(w, 32)
	_badge.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER


func _build_footer() -> void:
	var line := Rule.new()
	line.position = Vector2(MARGIN, 990)
	line.size = Vector2(BASE.x - 2.0 * MARGIN, 2)
	_stage.add_child(line)
	_status = _label("", UiFonts.body(), 22, INK_DIM)
	_status.name = "SheetStatus"
	_status.position = Vector2(MARGIN, 1008)
	_status.size = Vector2(1000, 30)
	_hint_box = HBoxContainer.new()
	_hint_box.position = Vector2(1124, 1004)
	_hint_box.size = Vector2(BASE.x - MARGIN - 1124, 40)
	_hint_box.alignment = BoxContainer.ALIGNMENT_END
	_hint_box.add_theme_constant_override("separation", 12)
	_hint_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_hint_box)


# --- Données ---------------------------------------------------------------------------------

## Relit la forge du joueur `slot_id` (onglet Arme) : liste, vitrine, fiche, coût, bourse et aide des touches.
func refresh(server_node: Node, slot_id: int) -> void:
	server = server_node
	slot = slot_id
	if server == null:
		return
	_wallet.server = server
	_wallet.refresh()
	_tab_weapon.text = tr("forge.tab_weapon")
	var host := server.get("remote") == null
	_tab_items.text = tr("forge.tab_items") % server.wallet(slot).amount("sap")
	_tab_items.visible = host
	_set_active_tab(_tab_items if tab == "items" else _tab_weapon)
	_clear_tab(_tab_weapon if tab == "items" else _tab_items)
	if tab == "items":
		_refresh_items()
		return
	_set_items_mode(false)
	var state: Dictionary = server.forge_state(slot)
	var offer: Dictionary = server.forge_offer(slot)
	var mutation_cfg: Dictionary = RunForge.config().get("mutations", {})
	_rows = Model.sheet_rows(offer, state, mutation_cfg, RunForge.TRACK_PREFIX)
	_selected = Model.sheet_pick(_rows, _selected_action)
	var rank := int(state.get("rank", 0))
	_weapon_name.text = str(offer.get("weapon", ""))
	_weapon_rank.text = (tr("forge.sheet.weapon_rank") % rank).to_upper()
	_weapon_notches.rank = rank
	_weapon_notches.top = int(RunForge.config().get("max_rank", 7))
	_weapon_notches.queue_redraw()
	_showcase.show_weapon(server.forge_hero(slot))
	var ranks := _rank_total(state)
	if _last_ranks >= 0 and ranks > _last_ranks:
		_showcase.flash()   # achat réussi : la lueur d'enclume monte
	_last_ranks = ranks
	_build_rows(state)
	_show_detail()
	_fill_hints()


## Onglet inactif : texte atténué, sans soulignement.
func _clear_tab(b: Button) -> void:
	var empty := StyleBoxEmpty.new()
	empty.content_margin_bottom = 8
	for state in ["normal", "hover", "pressed", "focus", "hover_pressed"]:
		b.add_theme_stylebox_override(state, empty)
	b.add_theme_color_override("font_color", Color(INK, 0.5))


## Bascule entre la vitrine de l'arme (onglet Arme) et la colonne de l'objet (onglet Objets).
func _set_items_mode(on: bool) -> void:
	_showcase.visible = not on
	_weapon_notches.visible = not on
	_item_art.visible = on
	_item_prev.visible = on
	_item_next.visible = on
	# Le nom de l'objet tient entre les deux flèches ; celui de l'arme garde toute la largeur
	_weapon_name.position.x = SHOW_X + (56.0 if on else -40.0)
	_weapon_name.size.x = SHOW_W - (112.0 if on else -80.0)
	_weapon_name.clip_text = on
	_empty.visible = false
	_plate.visible = true
	_weapon_name.add_theme_color_override("font_color", INK)


## Onglet Objets : l'objet montré (◀ ▶), ses trois bonus en liste, le détail du bonus choisi et son prix en sève.
func _refresh_items() -> void:
	_set_items_mode(true)
	var hero: Node = server.forge_hero(slot)
	var items: Array = server.enchant_items(slot)
	var cursor := Model.enchant_cursor(items, enchant_index)
	var item: Dictionary = items[cursor] if cursor >= 0 else {}
	_item_id = str(item.get("id", ""))
	_rows = []
	_item_art.texture = null
	_weapon_name.text = ""
	_weapon_rank.text = ""
	if not item.is_empty():
		var info := ItemDB.rarity_info(str(item["rarity"]))
		_weapon_name.text = str(item["name"])
		_weapon_name.add_theme_color_override("font_color", Color(str(info.get("color", "#ffffff"))))
		_weapon_rank.text = (str(info.get("label", "")) + "  " + String.chr(0xB7) + "  " + str(cursor + 1) + " / " + str(items.size())).to_upper()
		_item_art.texture = _family_art(hero, _item_id)
		var choices: Array = []
		var enchanted := str(item.get("enchant", "")) != ""
		if enchanted:
			var e := str(item["enchant"])
			var entry: Dictionary = Enchantments.catalog().get(e, {})
			choices = [{"id": e, "label": str(entry.get("label", e)), "desc": str(entry.get("desc", "")),
				"stats": Enchantments.scaled_stats(e, str(item["rarity"]))}]
		else:
			choices = server.enchant_choices(slot, _item_id)
		for c: Dictionary in choices:
			_rows.append({"kind": "enchant", "id": str(c["id"]), "label": str(c["label"]), "desc": str(c.get("desc", "")),
				"stats": c.get("stats", {}), "action": str(c["id"]), "done": enchanted, "rank": 0, "max": 0, "required": 0})
	_weapon_rank.add_theme_color_override("font_color", GOLD)
	_item_prev.disabled = items.size() < 2
	_item_next.disabled = items.size() < 2
	_selected = Model.sheet_pick(_rows, _selected_action)
	_build_rows({})
	_empty.visible = _rows.is_empty()
	_empty.text = tr(Model.enchant_hint(items))
	_plate.visible = not _rows.is_empty()
	_show_detail()
	_fill_hints()


## Emblème de la famille du pouvoir `item_id` détenu par le héros (`assets/ui/cards/emblem_<famille>.png`), null s'il manque.
func _family_art(hero: Node, item_id: String) -> Texture2D:
	if hero == null:
		return null
	var picked: Array = hero.get("picked_items")
	for i in range(picked.size() - 1, -1, -1):
		var it: Dictionary = picked[i]
		if str(it.get("id", "")) == item_id:
			var path := "res://assets/ui/cards/emblem_" + str(it.get("family", "")) + ".png"
			return load(path) if ResourceLoader.exists(path) else null
	return null


func _rank_total(state: Dictionary) -> int:
	var total := int(state.get("rank", 0)) + (state.get("mutations", []) as Array).size()
	for v in (state.get("tracks", {}) as Dictionary).values():
		total += int(v)
	return total


## Texte de retour d'achat (« Arme renforcée » ou motif du refus) en pied d'écran.
func set_status(text: String, color: Color) -> void:
	_status.text = text
	_status.add_theme_color_override("font_color", color)


## Donne le focus à la ligne montrée (clavier, manette).
func focus_first() -> void:
	if _selected >= 0 and _selected < _row_nodes.size():
		(_row_nodes[_selected] as Button).grab_focus()


## Icône peinte d'une voie de forge (`assets/ui/v3/forge_<héros>_<voie>.png`) : remplace le pictogramme provisoire si le fichier existe.
func _apply_row_art(row_node: Control, glyph: Control, hero: Node, row: Dictionary) -> void:
	if hero == null or not (str(row["kind"]) in ["track", "mutation"]):
		return
	# Voies : une image par héros ; mutations (tranchant, résonance) : commune à tous les héros.
	var path := "res://assets/ui/v3/forge_" + (str(hero.get("hero_id")) + "_" if row["kind"] == "track" else "mut_") + str(row["id"]) + ".png"
	if not ResourceLoader.exists(path):
		return
	var art := TextureRect.new()
	art.texture = load(path)
	art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	art.mouse_filter = Control.MOUSE_FILTER_IGNORE
	art.position = glyph.position - Vector2(4, 4)
	art.size = glyph.size + Vector2(8, 8)
	row_node.add_child(art)
	glyph.visible = false


func _build_rows(state: Dictionary) -> void:
	for child in _list.get_children():
		_list.remove_child(child)
		child.queue_free()
	_row_nodes.clear()
	var hero: Node = server.forge_hero(slot)
	for i in _rows.size():
		var row: Dictionary = _rows[i]
		var locked: bool = row["kind"] == "locked"
		var b := Button.new()
		b.name = "Row_" + str(row["id"])
		b.position = Vector2(0, i * ROW_H)
		b.size = Vector2(LIST_W, ROW_H - 6)
		b.add_theme_font_size_override("font_size", 20)
		b.focus_mode = Control.FOCUS_ALL if not locked else Control.FOCUS_NONE
		b.mouse_filter = Control.MOUSE_FILTER_STOP if not locked else Control.MOUSE_FILTER_IGNORE
		for st in ["normal", "hover", "pressed", "focus", "disabled", "hover_pressed"]:
			b.add_theme_stylebox_override(st, StyleBoxEmpty.new())
		_list.add_child(b)
		_row_nodes.append(b)
		var plate := RowPlate.new()
		plate.name = "Plate"
		plate.locked = locked
		plate.size = b.size
		b.add_child(plate)
		b.mouse_entered.connect(func() -> void: plate.hover = true; plate.queue_redraw())
		b.mouse_exited.connect(func() -> void: plate.hover = false; plate.queue_redraw())
		var medal := Medallion.new()
		medal.position = Vector2(22, 17)
		medal.size = Vector2(72, 72)
		b.add_child(medal)
		var glyph := Glyph.new()
		glyph.kind = "lock" if locked else ("mutation" if row["kind"] == "mutation" else str(i % 3))
		glyph.position = Vector2(22, 17)
		glyph.size = Vector2(72, 72)
		b.add_child(glyph)
		_apply_row_art(b, glyph, hero, row)
		var name_text := tr("forge.mutations_header") if locked else str(row["label"])
		var title := _label(name_text, UiFonts.celeste_title(), 32, INK, b)
		title.name = "Name"
		title.position = Vector2(118, 14)
		title.size = Vector2(LIST_W - 118 - 150, 44)
		title.clip_text = true
		title.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
		var line := _label("", UiFonts.body(), 22, INK_DIM, b)
		line.name = "Effect"
		line.position = Vector2(118, 60)
		line.size = Vector2(LIST_W - 118 - (150 if row["kind"] == "track" else 24), 30)
		line.clip_text = true
		line.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
		if locked:
			line.text = tr("forge.sheet.needs_rank") % int(row["required"])
		else:
			line.text = _summary(hero, row)
		if row["kind"] == "track":
			var notches := Notches.new()
			notches.rank = int(row["rank"])
			notches.top = int(row["max"])
			notches.position = Vector2(LIST_W - 130, 34)
			notches.size = Vector2(104, 10)
			b.add_child(notches)
			var done := bool(row["done"])
			var rank := _label(tr("forge.mastered").to_upper() if done else str(int(row["rank"])) + " / " + str(int(row["max"])),
				UiFonts.celeste_tech(), 20, GOLD_LIGHT if done else INK_DIM, b)
			rank.position = Vector2(LIST_W - 150, 54)
			rank.size = Vector2(124, 26)
			rank.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		elif (row["kind"] == "mutation" or row["kind"] == "enchant") and bool(row["done"]):
			var on := _label((tr("forge.mutation_on") if row["kind"] == "mutation" else tr("forge.sheet.enchanted")).to_upper(), UiFonts.celeste_tech(), 20, GOLD_LIGHT, b)
			on.position = Vector2(LIST_W - 190, 40)
			on.size = Vector2(164, 26)
			on.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		if locked:
			b.modulate = Color(1, 1, 1, 0.55)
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


## Ligne de la liste : la valeur « avant → après » seule (le libellé de la stat est dans la fiche).
func _summary(hero: Node, row: Dictionary) -> String:
	var p := _preview(hero, row)
	if p.is_empty():
		return tr("forge.mastered") if bool(row["done"]) else str(row["desc"])
	if bool(row["done"]):
		return str(p["before"])
	return str(p["before"]) + "  →  " + str(p["after"])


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
		var plate := b.get_node("Plate") as RowPlate
		plate.selected = on
		plate.queue_redraw()
		(b.get_node("Name") as Label).add_theme_color_override("font_color", GOLD_LIGHT if on else INK)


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
		"enchant":
			_d_sub.text = (tr("forge.enchants_header") + "  " + String.chr(0xB7) + "  " + _weapon_name.text).to_upper()
			_d_desc.text = str(row["desc"])
		"mutation":
			_d_sub.text = (tr("forge.mutations_header") + "  " + String.chr(0xB7) + "  " + weapon).to_upper()
			_d_desc.text = tr("forge.mutations_open")
		_:
			_d_sub.text = ""
			_d_desc.text = tr("forge.mutations_locked") % [int(row["required"]),
				int(server.forge_state(slot).get("rank", 0))]
	var done := bool(row["done"])
	_d_box.visible = not p.is_empty()
	if not p.is_empty():
		_d_stat.text = str(p["label"])
		_d_before.visible = not done
		_d_arrow.visible = not done
		_d_before.text = str(p["before"])
		_d_after.text = str(p["before"]) if done else str(p["after"])
		_d_delta.text = "" if done else Model.delta_text(str(p["before"]), str(p["after"]))
	_d_desc.position.y = 308.0 if not p.is_empty() else 138.0
	_fill_cost(row)
	var action := str(row["action"])
	var can_buy := not locked and not done
	_forge.visible = can_buy
	_badge.visible = done
	var enchant := str(row["kind"]) == "enchant"
	_badge.text = (tr("forge.mastered") if row["kind"] == "track" else (tr("forge.sheet.enchanted") if enchant else tr("forge.mutation_on"))).to_upper()
	_reason.text = ""
	if can_buy:
		_forge.text = (tr("forge.sheet.forge") if row["kind"] == "track" else (tr("forge.sheet.enchant") if enchant else tr("forge.sheet.mutate"))).to_upper()
		var reason: String = server.enchant_refusal(slot, _item_id, action) if enchant else server.forge_refusal(action, slot)
		_forge.disabled = reason != ""
		_forge_key.visible = reason == ""
		var why: String = server.enchant_text(reason, slot) if enchant else server.forge_text(reason, action, slot)
		_reason.text = why if reason != "" else ""


func _fill_cost(row: Dictionary) -> void:
	for child in _cost_box.get_children():
		_cost_box.remove_child(child)
		child.queue_free()
	var show: bool = row["kind"] != "locked" and not bool(row["done"])
	_cost_box.visible = show
	if not show:
		return
	var cost: Dictionary = server.enchant_cost() if row["kind"] == "enchant" else server.forge_cost(slot)
	if row["kind"] == "mutation":
		var cfg: Dictionary = RunForge.config().get("mutations", {})
		cost = {"gold": int(cfg.get("gold", 75)), "bones": int(cfg.get("bones", 1))}
	var caption := _label(tr("forge.sheet.cost").to_upper(), UiFonts.celeste_tech(), 20, INK_DIM, _cost_box)
	caption.custom_minimum_size.x = 96
	caption.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	var config := GameData.get_domain("currencies")
	var amounts: Dictionary = server.wallet(slot).call("amounts")
	var icons := {}
	var tints := {}
	for r: Dictionary in WalletModel.rows(config, amounts):
		icons[r["id"]] = r["icon"]
		tints[r["id"]] = r["color"]
	for part: Array in Model.cost_parts(cost):
		var id := str(part[1])
		var need := int(part[0])
		var held := int(amounts.get(id, 0))
		var pill := PanelContainer.new()
		var st := _plate_style(Color(IRON_DARK, 0.9), Color(RUST if held < need else GOLD, 0.45))
		st.content_margin_left = 12
		st.content_margin_right = 16
		st.content_margin_top = 2
		st.content_margin_bottom = 2
		pill.add_theme_stylebox_override("panel", st)
		pill.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_cost_box.add_child(pill)
		var inner := HBoxContainer.new()
		inner.add_theme_constant_override("separation", 8)
		inner.mouse_filter = Control.MOUSE_FILTER_IGNORE
		pill.add_child(inner)
		if str(icons.get(id, "")) != "":
			var icon := TextureRect.new()
			icon.texture = UiTheme.texture(str(icons[id]))
			icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
			icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
			icon.custom_minimum_size = Vector2(30, 34)
			icon.mouse_filter = Control.MOUSE_FILTER_IGNORE
			inner.add_child(icon)
		else:
			# Monnaie sans icône peinte (sève, cendre, poussière) : losange de sa couleur, comme dans la bourse
			var gem := _label(String.chr(0x25C6), UiFonts.symbols(), 24, tints.get(id, INK), inner)
			gem.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		var n := _label(str(need), UiFonts.celeste_number(), 28, INK if held >= need else RUST, inner)
		n.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		var have := _label("/ " + str(held), UiFonts.body(), 20, INK_DIM, inner)
		have.size_flags_vertical = Control.SIZE_SHRINK_CENTER


func _fill_hints() -> void:
	for child in _hint_box.get_children():
		_hint_box.remove_child(child)
		child.queue_free()
	var interact := Settings.binding_label("interact", "kb")
	var verb := tr("forge.sheet.enchant") if tab == "items" else tr("forge.sheet.forge")
	for pair: Array in [[tr("Entrée"), verb], [interact, tr("forge.sheet.resume")]]:
		_keycap(str(pair[0]), _hint_box)
		var what := _label(str(pair[1]), UiFonts.body(), 22, INK, _hint_box)
		what.custom_minimum_size.x = 100


## Onglet Objets : flèches gauche et droite changent d'objet (clavier, manette).
func _input(event: InputEvent) -> void:
	if tab != "items" or not is_visible_in_tree() or _item_prev == null or _item_prev.disabled:
		return
	if event.is_action_pressed("ui_left"):
		get_viewport().set_input_as_handled()
		item_step.emit(-1)
	elif event.is_action_pressed("ui_right"):
		get_viewport().set_input_as_handled()
		item_step.emit(1)


func _buy_selected() -> void:
	if _selected < 0 or _selected >= _rows.size():
		return
	var row: Dictionary = _rows[_selected]
	if row["kind"] == "locked" or bool(row["done"]):
		return
	_selected_action = str(row["action"])
	if row["kind"] == "enchant":
		enchant_requested.emit(_item_id, str(row["id"]))
		return
	buy_requested.emit(_selected_action)


# --- Petits outils ---------------------------------------------------------------------------

static func _plate_style(bg: Color, border: Color, width: int = 1) -> StyleBoxFlat:
	var st := StyleBoxFlat.new()
	st.bg_color = bg
	st.border_color = border
	st.set_border_width_all(width)
	st.set_corner_radius_all(2)
	st.anti_aliasing = true
	return st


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


## Filet or qui s'efface vers les bords, avec une encoche au centre.
class Rule extends Control:
	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var gold := Color8(184, 151, 90)
		var y := size.y * 0.5
		var pts := PackedVector2Array([Vector2(0, y), Vector2(size.x * 0.5, y), Vector2(size.x, y)])
		draw_polyline_colors(pts, PackedColorArray([Color(gold, 0.0), Color(gold, 0.45), Color(gold, 0.0)]), 1.0, true)


## Encoches de rang (barres forgées) : pleines en or jusqu'au rang acquis, contour de fer ensuite.
class Notches extends Control:
	var rank := 0
	var top := 3
	var notch := Vector2(22, 8)
	var centered := false

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var gap := 6.0
		var total := top * notch.x + (top - 1) * gap
		var x0 := (size.x - total) * (0.5 if centered else 1.0)
		for i in top:
			var r := Rect2(Vector2(x0 + i * (notch.x + gap), (size.y - notch.y) * 0.5), notch)
			# biseau : un parallélogramme plutôt qu'un rectangle
			var sk := notch.y * 0.5
			var pts := PackedVector2Array([r.position + Vector2(sk, 0), r.position + Vector2(r.size.x, 0),
				r.end - Vector2(sk, 0), r.position + Vector2(0, r.size.y)])
			if i < rank:
				draw_colored_polygon(pts, Color8(214, 178, 104))
			else:
				draw_colored_polygon(pts, Color(0.09, 0.085, 0.08, 0.9))
				pts.append(pts[0])
				draw_polyline(pts, Color8(110, 104, 94), 1.0, true)


## Médaillon d'icône en fer forgé : bord sombre, filet or intérieur, fond en dégradé.
class Medallion extends Control:
	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var r := Rect2(Vector2.ZERO, size)
		draw_rect(r, Color(0.04, 0.038, 0.035, 0.95))
		var inner := r.grow(-4)
		draw_rect(inner, Color(0.13, 0.12, 0.11))
		draw_rect(Rect2(inner.position, Vector2(inner.size.x, inner.size.y * 0.5)), Color(1, 1, 1, 0.03))
		draw_rect(inner, Color(Color8(184, 151, 90), 0.45), false, 1.0)
		draw_rect(r, Color(0, 0, 0, 0.9), false, 2.0)


## Fond d'une ligne : plaque de fer, bord or et barre biseautée quand elle est choisie ; hachures si verrouillée.
class RowPlate extends Control:
	var selected := false
	var hover := false
	var locked := false

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var gold := Color8(184, 151, 90)
		var r := Rect2(Vector2.ZERO, size)
		if selected:
			var pts := PackedVector2Array([r.position, Vector2(r.end.x, 0), r.end, Vector2(0, r.end.y)])
			draw_polygon(pts, PackedColorArray([Color(0.16, 0.13, 0.09, 0.94), Color(0.09, 0.085, 0.08, 0.9),
				Color(0.09, 0.085, 0.08, 0.9), Color(0.16, 0.13, 0.09, 0.94)]))
			draw_rect(r, Color(gold, 0.6), false, 1.0)
			draw_colored_polygon(PackedVector2Array([Vector2(0, 0), Vector2(5, 4), Vector2(5, size.y - 4),
				Vector2(0, size.y)]), gold)
			var c := Vector2(size.x - 12, size.y * 0.5)
			draw_colored_polygon(PackedVector2Array([c + Vector2(-5, -7), c + Vector2(2, 0), c + Vector2(-5, 7)]),
				Color(gold, 0.9))
		elif hover:
			draw_rect(r, Color(1, 1, 1, 0.04))
			draw_rect(r, Color(gold, 0.25), false, 1.0)
		var sep := Color(gold, 0.12)
		draw_line(Vector2(0, size.y + 3), Vector2(size.x, size.y + 3), sep, 1.0)
		if locked:
			var h := size.y
			var x := -h
			while x < size.x:
				var t0 := maxf(0.0, -x / h)
				var t1 := minf(1.0, (size.x - x) / h)
				if t1 > t0:
					var p0 := Vector2(x, h)
					var d := Vector2(h, -h)
					draw_line(p0 + d * t0, p0 + d * t1, Color(1, 1, 1, 0.045), 1.0)
				x += 14.0


## Plaque de fer opaque de la fiche : bord or, filet intérieur, équerres et rivets aux coins.
class IronPlate extends Control:
	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var gold := Color8(184, 151, 90)
		var r := Rect2(Vector2.ZERO, size)
		var top := Color(0.085, 0.08, 0.075, 0.94)
		var bottom := Color(0.055, 0.052, 0.05, 0.94)
		draw_polygon(PackedVector2Array([r.position, Vector2(r.end.x, 0), r.end, Vector2(0, r.end.y)]),
			PackedColorArray([top, top, bottom, bottom]))
		draw_rect(r, Color(gold, 0.35), false, 1.0)
		draw_rect(r.grow(-7), Color(gold, 0.1), false, 1.0)
		var arm := 22.0
		for corner: Vector2 in [Vector2(0, 0), Vector2(1, 0), Vector2(0, 1), Vector2(1, 1)]:
			var p := Vector2(corner.x * size.x, corner.y * size.y)
			var dx := 1.0 if corner.x == 0.0 else -1.0
			var dy := 1.0 if corner.y == 0.0 else -1.0
			draw_line(p, p + Vector2(arm * dx, 0), Color(gold, 0.85), 2.0)
			draw_line(p, p + Vector2(0, arm * dy), Color(gold, 0.85), 2.0)
			draw_circle(p + Vector2(9 * dx, 9 * dy), 2.5, Color(gold, 0.8))


## Encart plus sombre de la statistique, dans la fiche.
class InsetBox extends Control:
	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var r := Rect2(Vector2.ZERO, size)
		draw_rect(r, Color(0.025, 0.024, 0.022, 0.75))
		draw_rect(r, Color(Color8(184, 151, 90), 0.14), false, 1.0)
		draw_line(Vector2(1, 1), Vector2(size.x - 1, 1), Color(0, 0, 0, 0.6), 2.0)


## Vitrine de l'arme : copie des pièces d'arme du héros dans un petit monde 3D à part, qui tourne lentement au-dessus
## d'une lueur d'enclume. Sans pièce d'arme reconnue, seule la lueur reste. Affichage seulement.
class WeaponShowcase extends Control:
	const PARTS := ["Epee*", "RempartL", "Fragment*", "Arme*", "Weapon*"]
	var _viewport: SubViewport
	var _holder: Node3D
	var _pivot: Node3D
	var _ember: TextureRect
	var _flash := 0.0
	var _hero_id := ""
	var _art: TextureRect

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE
		_ember = TextureRect.new()
		var g := Gradient.new()
		g.colors = PackedColorArray([Color(1.0, 0.55, 0.22, 0.55), Color(0.85, 0.35, 0.12, 0.18), Color(0.6, 0.2, 0.05, 0.0)])
		g.offsets = PackedFloat32Array([0.0, 0.45, 1.0])
		var t := GradientTexture2D.new()
		t.gradient = g
		t.fill = GradientTexture2D.FILL_RADIAL
		t.fill_from = Vector2(0.5, 0.5)
		t.fill_to = Vector2(1.0, 0.5)
		t.width = 256
		t.height = 64
		_ember.texture = t
		_ember.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		_ember.stretch_mode = TextureRect.STRETCH_SCALE
		_ember.position = Vector2(-30, size.y - 110)
		_ember.size = Vector2(size.x + 60, 120)
		_ember.mouse_filter = Control.MOUSE_FILTER_IGNORE
		add_child(_ember)
		var container := SubViewportContainer.new()
		container.stretch = true
		container.size = size
		container.mouse_filter = Control.MOUSE_FILTER_IGNORE
		add_child(container)
		_viewport = SubViewport.new()
		_viewport.own_world_3d = true
		_viewport.transparent_bg = true
		_viewport.msaa_3d = Viewport.MSAA_4X
		container.add_child(_viewport)
		var env := WorldEnvironment.new()
		env.environment = Environment.new()
		env.environment.background_mode = Environment.BG_CLEAR_COLOR
		env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		env.environment.ambient_light_color = Color(0.32, 0.3, 0.3)
		env.environment.ambient_light_energy = 0.6
		env.environment.glow_enabled = true
		env.environment.glow_intensity = 0.6
		_viewport.add_child(env)
		var cam := Camera3D.new()
		cam.position = Vector3(0, 0, 3.2)
		cam.fov = 34.0
		_viewport.add_child(cam)
		var key := DirectionalLight3D.new()
		key.light_color = Color(1.0, 0.82, 0.6)
		key.light_energy = 1.6
		key.rotation_degrees = Vector3(-30, 35, 0)
		_viewport.add_child(key)
		var rim := OmniLight3D.new()
		rim.light_color = Color(0.55, 0.75, 1.0)
		rim.light_energy = 2.2
		rim.omni_range = 6.0
		rim.position = Vector3(-1.4, 0.8, -1.6)
		_viewport.add_child(rim)
		var under := OmniLight3D.new()
		under.light_color = Color(1.0, 0.5, 0.2)
		under.light_energy = 1.4
		under.omni_range = 3.0
		under.position = Vector3(0, -1.4, 0.6)
		_viewport.add_child(under)
		_pivot = Node3D.new()
		_viewport.add_child(_pivot)
		# Arme sans pièce 3D reconnue (Demain-9 : des talons) : image peinte `assets/ui/v3/weapon_<héros>.png` si elle existe.
		_art = TextureRect.new()
		_art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		_art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		_art.position = Vector2(0, 20)
		_art.size = Vector2(size.x, size.y - 150)
		_art.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_art.visible = false
		add_child(_art)
		var tw := create_tween().set_loops()
		tw.tween_property(_ember, "modulate:a", 0.7, 1.0).set_trans(Tween.TRANS_SINE)
		tw.tween_property(_ember, "modulate:a", 1.0, 1.0).set_trans(Tween.TRANS_SINE)

	## Copie les pièces d'arme du héros (maillages « Epee* », « Rempart* »…) et les cadre dans la vitrine.
	func show_weapon(hero: Node) -> void:
		if hero == null or _pivot == null:
			return
		var id := str(hero.get("hero_id")) + ":" + str(hero.get_instance_id())
		if id == _hero_id:
			return
		_hero_id = id
		if _holder != null:
			_holder.queue_free()
			_holder = null
		# Arme peinte fournie pour ce héros (Demain-9 : aucune arme 3D lisible) : on la montre au lieu du modèle 3D.
		if ResourceLoader.exists("res://assets/ui/v3/weapon_%s.png" % str(hero.get("hero_id"))):
			_show_art(str(hero.get("hero_id")))
			return
		_holder = Node3D.new()
		_pivot.add_child(_holder)
		var parts: Array[MeshInstance3D] = []
		for pattern: String in PARTS:
			for mi: MeshInstance3D in hero.find_children(pattern, "MeshInstance3D", true, false):
				if mi.mesh != null and not parts.has(mi):
					parts.append(mi)
			if not parts.is_empty():
				break
		if parts.is_empty():
			_show_art(str(hero.get("hero_id")))
			return
		_art.visible = false
		# Une seule pièce si l'arme est faite de morceaux éloignés (éclats en orbite) : ceux collés à la première restent.
		var anchor := parts[0].global_transform * parts[0].mesh.get_aabb().get_center()
		var near: Array[MeshInstance3D] = []
		for mi in parts:
			if (mi.global_transform * mi.mesh.get_aabb().get_center()).distance_to(anchor) < 0.35:
				near.append(mi)
		parts = near
		var origin := parts[0].global_transform.affine_inverse()
		var box := AABB()
		var first := true
		for mi in parts:
			var copy := MeshInstance3D.new()
			copy.mesh = mi.mesh
			for s in mi.get_surface_override_material_count():
				copy.set_surface_override_material(s, mi.get_surface_override_material(s))
			copy.material_override = mi.material_override
			copy.transform = origin * mi.global_transform
			copy.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			_holder.add_child(copy)
			var b := copy.transform * mi.mesh.get_aabb()
			box = b if first else box.merge(b)
			first = false
		# Plus grand axe à la verticale, centre sur l'origine, cadré pour tenir dans la vitrine.
		var axis := box.get_longest_axis_index()
		var basis := Basis()
		if axis == Vector3.AXIS_X:
			basis = Basis(Vector3(0, 0, 1), PI * 0.5)
		elif axis == Vector3.AXIS_Z:
			basis = Basis(Vector3(1, 0, 0), -PI * 0.5)
		var turned := Transform3D(basis, Vector3.ZERO) * box   # boîte une fois dressée : tient en hauteur et en tournant
		var k := minf(1.75 / maxf(turned.size.y, 0.001), 0.8 / maxf(maxf(turned.size.x, turned.size.z), 0.001))
		_holder.transform = Transform3D(basis.scaled(Vector3(k, k, k)), Vector3.ZERO)
		_holder.position = -(_holder.transform.basis * box.get_center())
		_pivot.rotation_degrees = Vector3(0, 0, -12)

	func _show_art(hero_id: String) -> void:
		var path := "res://assets/ui/v3/weapon_%s.png" % hero_id
		_art.visible = ResourceLoader.exists(path)
		if _art.visible:
			_art.texture = load(path)

	## Éclat après un achat réussi : la lueur monte puis retombe.
	func flash() -> void:
		_flash = 1.0

	func _process(delta: float) -> void:
		if _pivot != null:
			_pivot.rotate_y(delta * 0.35)
		if _flash > 0.0:
			_flash = maxf(0.0, _flash - delta * 1.5)
			_ember.self_modulate = Color(1.0 + _flash, 1.0 + _flash * 0.8, 1.0 + _flash * 0.5)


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
