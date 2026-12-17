extends Control
## Écran de pause v3 (maquette validée par Juan David le 2026-12-14) : colonne de gauche = titre, contexte de la
## partie, menu (le VBox du menu de pause y est déplacé) et bilan « Cette partie » ; à droite = fiche du héros
## (portrait, bandeau vie / dégâts / vitesse / recharge, objets avec leur effet, augments de kit avec leur effet).
## Lecture seule : `refresh(player, server, wave_manager, map_name)` relit tout à chaque ouverture.
## Mise en page sur une scène de 1920 × 1080 mise à l'échelle de la fenêtre. Réglages : `hud.json > pause_sheet`.

const UiFonts := preload("res://src/core/ui_fonts.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const GameData := preload("res://src/core/game_data.gd")
const Model := preload("res://src/ui/pause_sheet_model.gd")
const CombatModel := preload("res://src/ui/combat_hud_model.gd")
const CardArt := preload("res://src/ui/levelup_card_art.gd")

const BASE := Vector2(1920, 1080)
const INK := Color8(237, 230, 214)
const INK_DIM := Color8(181, 173, 158)
const GOLD := Color8(184, 151, 90)
const GOLD_LIGHT := Color8(226, 204, 151)
const BRASS := Color8(201, 164, 92)
const SLOT := preload("res://assets/ui/v3/slot.png")
const MAX_SLOTS := 9
const MAX_AUGMENTS := 6

## Colonne de gauche : le menu de pause s'y place (pause_menu.gd).
var menu_host: VBoxContainer

var _stage: Control
var _subtitle: Label
var _run_grid: GridContainer
var _portrait: TextureRect
var _name: Label
var _role: Label
var _band: HBoxContainer
var _slots: HBoxContainer
var _desc_name: Label
var _desc_tag: Label
var _desc_text: Label
var _aug_caption: Label
var _aug_grid: GridContainer
var _items: Array = []
var _selected := 0
var _rarities := {}


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_rarities = GameData.get_domain("loot_items").get("rarities", {})
	_stage = Control.new()
	_stage.name = "Stage"
	_stage.size = BASE
	_stage.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_stage)
	_build_left()
	_build_right()
	_build_footer()
	resized.connect(_fit)
	_fit()


func _fit() -> void:
	var k := minf(size.x / BASE.x, size.y / BASE.y) if size.x > 0.0 else 1.0
	_stage.scale = Vector2(k, k)
	_stage.position = (size - BASE * k) * 0.5


# --- Construction -----------------------------------------------------------------------------

func _build_left() -> void:
	var title := _label(tr("pause.title").to_upper(), UiFonts.celeste_title(), 84, INK)
	title.name = "Title"
	title.position = Vector2(112, 70)
	_subtitle = _label("", UiFonts.celeste_tech(), 19, INK_DIM)
	_subtitle.position = Vector2(116, 170)
	_rule(Vector2(116, 214), 500.0)
	menu_host = VBoxContainer.new()
	menu_host.name = "Menu"
	menu_host.position = Vector2(84, 250)
	menu_host.size = Vector2(560, 420)
	menu_host.add_theme_constant_override("separation", 4)
	_stage.add_child(menu_host)
	var cap := _caption(tr("pause.sheet.run"), Vector2(116, 742), 500.0)
	cap.name = "RunCaption"
	_run_grid = GridContainer.new()
	_run_grid.columns = 2
	_run_grid.position = Vector2(116, 782)
	_run_grid.add_theme_constant_override("h_separation", 70)
	_run_grid.add_theme_constant_override("v_separation", 14)
	_stage.add_child(_run_grid)


func _build_right() -> void:
	var x := 768.0
	var frame := TextureRect.new()
	frame.texture = SLOT
	frame.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	frame.position = Vector2(x, 100)
	frame.size = Vector2(122, 122)
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_portrait = TextureRect.new()
	_portrait.name = "Portrait"
	_portrait.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_portrait.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	_portrait.position = Vector2(x + 7, 107)
	_portrait.size = Vector2(108, 108)
	_portrait.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(frame)
	_stage.add_child(_portrait)
	_name = _label("", UiFonts.celeste_title(), 54, INK)
	_name.position = Vector2(x + 145, 118)
	_role = _label("", UiFonts.celeste_tech(), 16, GOLD_LIGHT)
	_role.position = Vector2(x + 148, 192)
	# Bandeau des stats clés
	var band_bg := Panel.new()
	band_bg.position = Vector2(x, 246)
	band_bg.size = Vector2(1056, 98)
	band_bg.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0, 0, 0, 0.38)
	sb.border_color = Color(INK, 0.14)
	sb.border_width_top = 1
	sb.border_width_bottom = 1
	band_bg.add_theme_stylebox_override("panel", sb)
	_stage.add_child(band_bg)
	_band = HBoxContainer.new()
	_band.name = "StatBand"
	_band.position = Vector2(x, 246)
	_band.size = Vector2(1056, 98)
	_band.add_theme_constant_override("separation", 0)
	_band.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_band)
	_caption(tr("pause.sheet.items"), Vector2(x, 380), 1056.0)
	_slots = HBoxContainer.new()
	_slots.name = "ItemSlots"
	_slots.position = Vector2(x - 4, 412)
	_slots.add_theme_constant_override("separation", 16)
	_stage.add_child(_slots)
	# Effet de l'objet choisi
	var desc := Panel.new()
	desc.name = "ItemDesc"
	desc.position = Vector2(x, 528)
	desc.size = Vector2(1056, 112)
	desc.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var dsb := StyleBoxFlat.new()
	dsb.bg_color = Color(0.02, 0.025, 0.035, 0.72)
	dsb.border_color = Color(INK, 0.16)
	dsb.set_border_width_all(1)
	desc.add_theme_stylebox_override("panel", dsb)
	desc.draw.connect(func() -> void:
		for c: Vector2 in [Vector2(0, 0), Vector2(1056, 0), Vector2(0, 112), Vector2(1056, 112)]:
			var dx := 14.0 if c.x == 0 else -14.0
			var dy := 14.0 if c.y == 0 else -14.0
			desc.draw_line(c, c + Vector2(dx, 0), GOLD, 2.0)
			desc.draw_line(c, c + Vector2(0, dy), GOLD, 2.0))
	_stage.add_child(desc)
	_desc_name = _label("", UiFonts.celeste_title(), 34, INK, desc)
	_desc_name.position = Vector2(24, 8)
	_desc_tag = _label("", UiFonts.celeste_tech(), 15, GOLD_LIGHT, desc)
	_desc_tag.position = Vector2(24, 22)
	_desc_text = _label("", UiFonts.body(), 20, INK, desc)
	_desc_text.position = Vector2(24, 62)
	_desc_text.size = Vector2(1008, 44)
	_desc_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_aug_caption = _caption("", Vector2(x, 674), 1056.0)
	_aug_grid = GridContainer.new()
	_aug_grid.name = "Augments"
	_aug_grid.columns = 2
	_aug_grid.position = Vector2(x, 712)
	_aug_grid.add_theme_constant_override("h_separation", 24)
	_aug_grid.add_theme_constant_override("v_separation", 14)
	_stage.add_child(_aug_grid)


func _build_footer() -> void:
	var line := ColorRect.new()
	line.color = Color(INK, 0.14)
	line.position = Vector2(60, 988)
	line.size = Vector2(1800, 1)
	line.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(line)
	var hints := HBoxContainer.new()
	hints.position = Vector2(1400, 1004)
	hints.size = Vector2(460, 40)
	hints.alignment = BoxContainer.ALIGNMENT_END
	hints.add_theme_constant_override("separation", 10)
	_stage.add_child(hints)
	for pair: Array in [[tr("Entrée"), tr("pause.sheet.validate")], [tr("Échap"), tr("pause.sheet.back")]]:
		var key := _label(str(pair[0]), UiFonts.celeste_tech(), 16, INK, hints)
		var cap := StyleBoxFlat.new()
		cap.bg_color = Color(0.05, 0.045, 0.04, 0.92)
		cap.border_color = Color8(120, 98, 60)
		cap.set_border_width_all(1)
		cap.set_corner_radius_all(3)
		cap.content_margin_left = 8
		cap.content_margin_right = 8
		key.add_theme_stylebox_override("normal", cap)
		var what := _label(str(pair[1]), UiFonts.celeste_tech(), 19, INK, hints)
		what.custom_minimum_size.x = 120


# --- Données ---------------------------------------------------------------------------------

## Relit la partie : héros local `player`, serveur de partie `server` (peut être null), `wave_manager`, nom de carte.
func refresh(player: Node, server: Node, wave_manager: Node, map_name: String) -> void:
	_fill_subtitle(wave_manager, map_name)
	_fill_run(player, server, wave_manager)
	if player == null:
		return
	var hero: Dictionary = player.get("hero") if player.get("hero") is Dictionary else {}
	var hero_id := str(player.get("hero_id"))
	_name.text = str(hero.get("name", hero_id))
	_role.text = (tr("pause.sheet.level_role") % [int(player.get("level")), str(hero.get("role", ""))]).to_upper()
	_portrait.texture = _portrait_texture(hero_id)
	_fill_band(Model.stat_band(player.get("stat_block"), float(player.get("health")), float(player.get("max_health"))))
	var split := Model.split_items(player.get("picked_items") as Array)
	_items = split["items"]
	_fill_slots()
	_select(0)
	_fill_augments(split["augments"])


func _fill_subtitle(wm: Node, map_name: String) -> void:
	var parts: Array[String] = []
	if wm != null:
		var total := int(wm.call("total_waves")) if wm.has_method("total_waves") else 0
		parts.append(CombatModel.wave_text(int(wm.get("current_wave")), total))
		parts.append(CombatModel.format_clock(float(wm.get("elapsed"))))
	if map_name != "":
		parts.append(map_name)
	_subtitle.text = ("  " + String.chr(0xB7) + "  ").join(parts)


func _fill_run(player: Node, server: Node, wm: Node) -> void:
	for c in _run_grid.get_children():
		c.queue_free()
	var stats := {"kills": int(wm.get("kills")) if wm != null else 0, "damage": 0, "taken": 0}
	var gold := 0
	if server != null and player != null and server.has_method("slot_of_hero"):
		var slot := int(server.call("slot_of_hero", player))
		if slot > 0:
			stats = server.call("player_stats", slot)
			if server.has_method("wallet") and bool(server.call("economy_enabled")):
				gold = int(server.call("wallet", slot).call("earned", "gold"))
	for tile: Dictionary in Model.run_tiles(int(stats.get("kills", 0)), gold, int(stats.get("taken", 0)),
			int(stats.get("damage", 0))):
		var box := VBoxContainer.new()
		box.custom_minimum_size = Vector2(200, 0)
		box.add_theme_constant_override("separation", -4)
		_label(str(tile["value"]), UiFonts.celeste_title(), 46, INK, box)
		_label(str(tile["label"]).to_upper(), UiFonts.celeste_tech(), 15, INK_DIM, box)
		_run_grid.add_child(box)


func _fill_band(rows: Array) -> void:
	for c in _band.get_children():
		c.queue_free()
	for i in rows.size():
		var row: Dictionary = rows[i]
		var cell := VBoxContainer.new()
		cell.custom_minimum_size = Vector2(318 if i == 0 else 246, 98)
		cell.add_theme_constant_override("separation", 0)
		cell.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var pad := MarginContainer.new()
		pad.add_theme_constant_override("margin_left", 22)
		pad.add_theme_constant_override("margin_top", 12)
		pad.add_theme_constant_override("margin_right", 18)
		pad.mouse_filter = Control.MOUSE_FILTER_IGNORE
		pad.add_child(cell)
		_band.add_child(pad)
		if i > 0:
			pad.draw.connect(func() -> void: pad.draw_line(Vector2(0, 0), Vector2(0, 98), Color(INK, 0.12), 1.0))
		_label(str(row["label"]).to_upper(), UiFonts.celeste_tech(), 14, GOLD_LIGHT if i == 0 else INK_DIM, cell)
		var line := HBoxContainer.new()
		line.add_theme_constant_override("separation", 6)
		cell.add_child(line)
		_label(str(row["value"]), UiFonts.celeste_title(), 40, INK, line)
		if row.has("max"):
			var mx := _label("/ " + str(row["max"]), UiFonts.celeste_title(), 22, INK_DIM, line)
			mx.size_flags_vertical = Control.SIZE_SHRINK_END
			var bar := ProgressBar.new()
			bar.show_percentage = false
			bar.custom_minimum_size = Vector2(278, 4)
			bar.max_value = 1.0
			bar.value = float(row["ratio"])
			var fill := StyleBoxFlat.new()
			fill.bg_color = CombatModel.hp_color(float(row["ratio"]))
			var bg := StyleBoxFlat.new()
			bg.bg_color = Color(0, 0, 0, 0.6)
			bar.add_theme_stylebox_override("fill", fill)
			bar.add_theme_stylebox_override("background", bg)
			cell.add_child(bar)


func _fill_slots() -> void:
	for c in _slots.get_children():
		c.queue_free()
	var art := CardArt.data()
	for i in mini(_items.size(), MAX_SLOTS):
		var it: Dictionary = _items[i]
		var b := Button.new()
		b.name = "Slot%d" % i
		b.flat = true
		b.focus_mode = Control.FOCUS_NONE
		b.custom_minimum_size = Vector2(92, 92)
		b.mouse_entered.connect(_select.bind(i))
		b.pressed.connect(_select.bind(i))
		var color := Color(str((_rarities.get(str(it["rarity"]), {}) as Dictionary).get("color", "#9aa0a6")))
		var emblem: Texture2D = load(CardArt.emblem_path(CardArt.art_key(it.get("item", {}) as Dictionary, art), art))
		var count := int(it["count"])
		b.draw.connect(func() -> void:
			b.draw_texture_rect(SLOT, Rect2(Vector2.ZERO, Vector2(92, 92)), false)
			if emblem != null:
				b.draw_texture_rect(emblem, Rect2(Vector2(16, 16), Vector2(60, 60)), false)
			b.draw_rect(Rect2(Vector2(18, 8), Vector2(56, 3)), color)
			if i == _selected:
				b.draw_rect(Rect2(Vector2(-3, -3), Vector2(98, 98)), BRASS, false, 2.0)
			if count > 1:
				var f := UiFonts.celeste_number()
				b.draw_string(f, Vector2(66, 84), str(count), HORIZONTAL_ALIGNMENT_LEFT, -1, 18, INK))
		_slots.add_child(b)
	if _items.size() > MAX_SLOTS:
		_label("+%d" % (_items.size() - MAX_SLOTS), UiFonts.celeste_title(), 30, INK_DIM, _slots)


func _select(i: int) -> void:
	_selected = i
	for c in _slots.get_children():
		c.queue_redraw()
	if _items.is_empty():
		_desc_name.text = tr("pause.sheet.no_items")
		_desc_tag.text = ""
		_desc_text.text = ""
		return
	var it: Dictionary = _items[clampi(i, 0, _items.size() - 1)]
	var rar: Dictionary = _rarities.get(str(it["rarity"]), {})
	_desc_name.text = str(it["name"])
	_desc_tag.text = "%s%s" % [str(rar.get("label", it["rarity"])).to_upper(),
		("  " + String.chr(0xB7) + "  " + String.chr(0xD7) + str(int(it["count"]))) if int(it["count"]) > 1 else ""]
	_desc_tag.add_theme_color_override("font_color", Color(str(rar.get("color", "#E2CC97"))).lerp(GOLD_LIGHT, 0.35))
	_desc_tag.position.x = 24.0 + _desc_name.get_minimum_size().x + 16.0
	_desc_tag.position.y = 24.0
	_desc_text.text = str(it["description"])


func _fill_augments(augments: Array) -> void:
	for c in _aug_grid.get_children():
		c.queue_free()
	_aug_caption.text = (tr("pause.sheet.augments") % augments.size()).to_upper()
	if augments.is_empty():
		_label(tr("pause.sheet.no_augments"), UiFonts.body(), 19, INK_DIM, _aug_grid)
		return
	for i in mini(augments.size(), MAX_AUGMENTS):
		var a: Dictionary = augments[i]
		var color := Color(str((_rarities.get(str(a["rarity"]), {}) as Dictionary).get("color", "#9aa0a6")))
		var box := VBoxContainer.new()
		box.custom_minimum_size = Vector2(516, 0)
		box.add_theme_constant_override("separation", 2)
		var head := HBoxContainer.new()
		head.add_theme_constant_override("separation", 8)
		box.add_child(head)
		_label(String.chr(0x25C6), UiFonts.symbols(), 14, color, head)
		_label(str(a["name"]), UiFonts.celeste_button(), 22, INK, head)
		if int(a["count"]) > 1:
			_label(String.chr(0xD7) + str(int(a["count"])), UiFonts.body(), 16, INK_DIM, head)
		var d := _label(str(a["description"]), UiFonts.body(), 17, INK_DIM, box)
		d.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		d.custom_minimum_size.x = 500
		_aug_grid.add_child(box)


## Portrait du héros (`hud.json > pause_sheet > portraits` : texture et région [x, y, l, h]) ; emblème sinon.
func _portrait_texture(hero_id: String) -> Texture2D:
	var cfg: Dictionary = (GameData.get_domain("hud").get("pause_sheet", {}) as Dictionary).get("portraits", {})
	var p: Dictionary = cfg.get(hero_id, {})
	if p.has("texture") and ResourceLoader.exists(str(p["texture"])):
		var tex: Texture2D = load(str(p["texture"]))
		var r: Array = p.get("region", [])
		if r.size() == 4:
			var atlas := AtlasTexture.new()
			atlas.atlas = tex
			atlas.region = Rect2(float(r[0]), float(r[1]), float(r[2]), float(r[3]))
			return atlas
		return tex
	var art := CardArt.data()
	return load(CardArt.emblem_path(hero_id, art))


# --- Petits outils ---------------------------------------------------------------------------

func _label(text: String, font: Font, px: int, color: Color, parent: Node = null) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", px)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	(parent if parent != null else _stage).add_child(l)
	return l


func _rule(pos: Vector2, width: float) -> void:
	var r := ColorRect.new()
	r.color = Color(GOLD, 0.45)
	r.position = pos
	r.size = Vector2(width, 1)
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(r)


func _caption(text: String, pos: Vector2, width: float) -> Label:
	var l := _label(text.to_upper(), UiFonts.celeste_tech(), 15, INK_DIM)
	l.position = pos
	l.add_theme_constant_override("outline_size", 0)
	var r := ColorRect.new()
	r.color = Color(INK, 0.12)
	r.position = pos + Vector2(150, 11)
	r.size = Vector2(width - 150, 1)
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(r)
	return l
