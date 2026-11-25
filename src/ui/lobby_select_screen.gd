extends CanvasLayer
## Écran de sélection des héros de la coop, dans l'esprit de Valorant et de League of Legends : à gauche l'équipe (une
## ligne par joueur, héros choisi, verrouillé ou non), au centre le héros choisi en pied et en grand, à droite sa fiche,
## en bas la grille des héros et le bouton « Verrouiller » (invité) ou « Lancer » (hôte).
## Affichage seulement (règle UI) : chaque action est un signal que le salon (`net_lobby_panel.gd`) transforme en
## demande à `NetSession` ; l'état arrive par `apply(view)`. Tous les textes passent par `assets/i18n/fr.po`.
## Clavier et manette : les tuiles et les boutons prennent le focus (gauche / droite pour changer de héros, valider
## pour choisir) ; le choix retenu est marqué d'un losange et d'un texte, pas par la couleur seule.
##
## `view` : {players, max_players, ready_slots, my_slot, my_hero, locked, is_host, waves, action_text, action_disabled,
##   mode_text, difficulty_text, options_text, status_text}.

signal hero_picked(hero_id: String)
signal action_pressed
signal mode_step(step: int)
signal difficulty_step(step: int)
signal leave_pressed

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const Model := preload("res://src/ui/lobby_screen_model.gd")
const Sheet := preload("res://src/ui/hero_sheet_model.gd")
const Portraits := preload("res://src/ui/hero_portraits.gd")
const HeroStage := preload("res://src/ui/hero_stage.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")

const LAYER := 90
const TILE_SIZE := Vector2(150, 204)

var hero_shown := ""

var _root: Control
var _title_status: Label
var _mode_button: Button
var _difficulty_button: Button
var _options_label: Label
var _slots_box: VBoxContainer
var _stage: HeroStage
var _stage_name: Label
var _stage_role: Label
var _sheet_panel: PanelContainer
var _sheet_style: StyleBoxFlat
var _sheet := {}
var _tiles := {}
var _action: Button
var _leave: Button
var _focused_once := false
var _last_view := {}


func _ready() -> void:
	layer = LAYER
	_build()


## Met l'écran à jour (appelé par le salon à chaque changement : joueurs, prêts, réglages).
func apply(view: Dictionary) -> void:
	if _root == null:
		return
	_last_view = view
	var waves: Dictionary = view.get("waves", {})
	var is_host := bool(view.get("is_host", false))
	var locked := bool(view.get("locked", false))
	var players: Array = view.get("players", [])
	var my_hero := Roster.valid_id(str(view.get("my_hero", "fantassin")))
	_title_status.text = str(view.get("status_text", ""))
	_title_status.visible = _title_status.text != ""
	_mode_button.visible = is_host
	_difficulty_button.visible = is_host
	_mode_button.text = str(view.get("mode_text", ""))
	_difficulty_button.text = str(view.get("difficulty_text", ""))
	_options_label.visible = not is_host
	_options_label.text = str(view.get("options_text", ""))
	_fill_slots(Model.slots(players, int(view.get("max_players", 4)), view.get("ready_slots", []),
			int(view.get("my_slot", 0)), waves))
	_mark_tiles(Model.picks(players), my_hero, locked)
	_show_hero(my_hero)
	_action.text = str(view.get("action_text", ""))
	_action.disabled = bool(view.get("action_disabled", false))
	if not _focused_once and visible_in_tree():
		_focused_once = true
		(_tiles[my_hero]["button"] as Button).grab_focus.call_deferred()


## Vrai si l'écran est affiché.
func visible_in_tree() -> bool:
	return visible and _root != null and _root.is_visible_in_tree()


## Montre ou cache l'écran (le salon l'ouvre dès qu'on est dans le salon, le ferme à la sortie).
func set_shown(on: bool) -> void:
	visible = on
	if not on:
		_focused_once = false


func _unhandled_input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		leave_pressed.emit()
		get_viewport().set_input_as_handled()


func _show_hero(id: String) -> void:
	if id == hero_shown:
		return
	hero_shown = id
	_stage.show_hero(id)
	var s := Sheet.sheet(id)
	var color: Color = Roster.COLORS.get(id, Color.WHITE)
	_stage_name.text = str(s["name"])
	_stage_name.add_theme_color_override("font_color", color)
	_stage_role.text = str(s["role"])
	_fill_sheet(s, color)


func _fill_slots(rows: Array[Dictionary]) -> void:
	for c in _slots_box.get_children():
		_slots_box.remove_child(c)
		c.queue_free()
	for r: Dictionary in rows:
		_slots_box.add_child(_slot_row(r))


## Une place de l'équipe : bande à la couleur du joueur, « J2 · Brèche », et l'état en toutes lettres.
func _slot_row(r: Dictionary) -> Control:
	var empty := str(r["state"]) == Model.STATE_EMPTY
	var panel := PanelContainer.new()
	panel.name = "Slot%d" % int(r["slot"])
	panel.custom_minimum_size = Vector2(0, 84)
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.03, 0.04, 0.06, 0.55 if empty else 0.85)
	style.border_width_left = 6
	style.border_color = (r["slot_color"] as Color).darkened(0.5) if empty else r["slot_color"]
	style.set_corner_radius_all(4)
	style.content_margin_left = 18
	style.content_margin_right = 12
	style.content_margin_top = 8
	style.content_margin_bottom = 8
	panel.add_theme_stylebox_override("panel", style)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	panel.add_child(row)
	if not empty:
		var portrait := TextureRect.new()
		portrait.texture = Portraits.portrait(str(r["hero_id"]))
		portrait.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		portrait.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
		portrait.custom_minimum_size = Vector2(56, 64)
		row.add_child(portrait)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_child(box)
	var head := Label.new()
	head.theme_type_variation = &"TechLabel"
	head.add_theme_font_size_override("font_size", 20)
	if empty:
		head.text = "J%d" % int(r["slot"])
		head.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	else:
		head.text = tr("lobby.slot_tag") % [int(r["slot"]), str(r["name"])]
		if bool(r["me"]):
			head.text += "  ·  " + tr("lobby.you")
		head.add_theme_color_override("font_color", r["hero_color"])
	box.add_child(head)
	var state := Label.new()
	state.name = "State"
	state.theme_type_variation = &"TechLabel"
	state.add_theme_font_size_override("font_size", 14)
	state.text = ("◆  " if str(r["state"]) in [Model.STATE_LOCKED, Model.STATE_HOST] else "") + tr(Model.state_key(str(r["state"])))
	state.add_theme_color_override("font_color", UiTheme.GOLD if str(r["state"]) == Model.STATE_LOCKED else UiTheme.TEXT_DIM)
	box.add_child(state)
	return panel


## Tuiles : le héros choisi est marqué (losange et texte), les places des autres joueurs apparaissent dessous.
func _mark_tiles(picks: Dictionary, my_hero: String, locked: bool) -> void:
	for id: String in Roster.IDS:
		var t: Dictionary = _tiles[id]
		var button: Button = t["button"]
		var chosen := id == my_hero
		button.set_pressed_no_signal(chosen)
		button.disabled = locked and not chosen
		(t["name"] as Label).text = ("◆  " if chosen else "") + str(Roster.data(id).get("name", id))
		(t["name"] as Label).add_theme_color_override("font_color", UiTheme.GOLD if chosen else UiTheme.IVORY)
		var row: HBoxContainer = t["picks"]
		for c in row.get_children():
			row.remove_child(c)
			c.queue_free()
		var waves: Dictionary = _last_view.get("waves", {})
		for slot: int in picks.get(id, []):
			var tag := Label.new()
			tag.text = "J%d" % slot
			tag.theme_type_variation = &"TechLabel"
			tag.add_theme_font_size_override("font_size", 13)
			tag.add_theme_color_override("font_color", Model.PlayerColors.of(slot, waves))
			row.add_child(tag)


func _on_tile_pressed(id: String) -> void:
	hero_picked.emit(id)


# --- Construction ----------------------------------------------------------------------------------------

func _build() -> void:
	_root = Control.new()
	_root.name = "Root"
	add_child(_root)
	_root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var base := ColorRect.new()
	base.color = Color(0.03, 0.04, 0.06)
	_root.add_child(base)
	base.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_root.add_child(UiTheme.backdrop("bg_selection_heros", 0.7))
	var shade := ColorRect.new()
	shade.color = Color(0.0, 0.0, 0.0, 0.3)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var margin := MarginContainer.new()
	margin.add_theme_constant_override("margin_left", 64)
	margin.add_theme_constant_override("margin_right", 64)
	margin.add_theme_constant_override("margin_top", 36)
	margin.add_theme_constant_override("margin_bottom", 32)
	_root.add_child(margin)
	margin.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 14)
	margin.add_child(column)
	column.add_child(_top_bar())
	var middle := HBoxContainer.new()
	middle.size_flags_vertical = Control.SIZE_EXPAND_FILL
	middle.add_theme_constant_override("separation", 22)
	column.add_child(middle)
	middle.add_child(_team_column())
	middle.add_child(_stage_column())
	middle.add_child(_sheet_column())
	column.add_child(_bottom_bar())


func _top_bar() -> Control:
	var bar := HBoxContainer.new()
	bar.add_theme_constant_override("separation", 24)
	var left := VBoxContainer.new()
	left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	left.add_theme_constant_override("separation", 2)
	bar.add_child(left)
	var title := Label.new()
	title.text = tr("lobby.title")
	title.theme_type_variation = &"HeaderLabel"
	title.add_theme_font_size_override("font_size", UiTheme.heading_size(46))
	left.add_child(title)
	_title_status = Label.new()
	_title_status.name = "Status"
	_title_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_title_status.add_theme_font_size_override("font_size", 16)
	_title_status.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	left.add_child(_title_status)
	var options := VBoxContainer.new()
	options.add_theme_constant_override("separation", 6)
	bar.add_child(options)
	_mode_button = _cycler(func(step: int) -> void: mode_step.emit(step))
	_mode_button.name = "ModeButton"
	options.add_child(_mode_button)
	_difficulty_button = _cycler(func(step: int) -> void: difficulty_step.emit(step))
	_difficulty_button.name = "DifficultyButton"
	options.add_child(_difficulty_button)
	_options_label = Label.new()
	_options_label.name = "Options"
	_options_label.theme_type_variation = &"TechLabel"
	_options_label.add_theme_font_size_override("font_size", 18)
	options.add_child(_options_label)
	return bar


func _team_column() -> Control:
	var column := VBoxContainer.new()
	column.custom_minimum_size = Vector2(340, 0)
	column.add_theme_constant_override("separation", 8)
	var head := Label.new()
	head.text = tr("lobby.players")
	head.theme_type_variation = &"TechLabel"
	head.add_theme_font_size_override("font_size", 15)
	head.add_theme_color_override("font_color", UiTheme.ACCENT)
	column.add_child(head)
	_slots_box = VBoxContainer.new()
	_slots_box.name = "Slots"
	_slots_box.add_theme_constant_override("separation", 8)
	column.add_child(_slots_box)
	return column


## Au centre : le héros en pied, son nom et son rôle dessous.
func _stage_column() -> Control:
	var column := VBoxContainer.new()
	column.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	column.add_theme_constant_override("separation", 0)
	_stage = HeroStage.new()
	_stage.name = "Stage"
	_stage.size_flags_vertical = Control.SIZE_EXPAND_FILL
	column.add_child(_stage)
	_stage_name = Label.new()
	_stage_name.name = "HeroName"
	_stage_name.theme_type_variation = &"HeaderLabel"
	_stage_name.add_theme_font_size_override("font_size", UiTheme.heading_size(48))
	_stage_name.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_stage_name.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	column.add_child(_stage_name)
	_stage_role = Label.new()
	_stage_role.theme_type_variation = &"TechLabel"
	_stage_role.add_theme_font_size_override("font_size", 20)
	_stage_role.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	_stage_role.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	column.add_child(_stage_role)
	return column


## À droite : la fiche du héros (style, prise en main, présentation, stats, kit).
func _sheet_column() -> Control:
	_sheet_panel = PanelContainer.new()
	_sheet_panel.name = "HeroSheet"
	_sheet_panel.custom_minimum_size = Vector2(440, 0)
	_sheet_style = StyleBoxFlat.new()
	_sheet_style.bg_color = Color(0.03, 0.04, 0.06, 0.82)
	_sheet_style.border_width_left = 3
	_sheet_style.set_corner_radius_all(6)
	_sheet_style.content_margin_left = 24
	_sheet_style.content_margin_right = 22
	_sheet_style.content_margin_top = 16
	_sheet_style.content_margin_bottom = 16
	_sheet_panel.add_theme_stylebox_override("panel", _sheet_style)
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_sheet_panel.add_child(scroll)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 6)
	scroll.add_child(box)
	_sheet["style"] = _label(box, 15, UiTheme.TEXT, true)
	var pips_row := HBoxContainer.new()
	pips_row.add_theme_constant_override("separation", 10)
	box.add_child(pips_row)
	var pips_caption := _label(pips_row, 14, UiTheme.TEXT_DIM, false)
	pips_caption.text = tr("hero.sheet.difficulty")
	_sheet["pips"] = _label(pips_row, 16, UiTheme.GOLD, false)
	_sheet["level"] = _label(pips_row, 14, UiTheme.TEXT, false)
	_sheet["pitch"] = _label(box, 15, UiTheme.TEXT, true)
	box.add_child(HSeparator.new())
	var stats := {}
	for key: String in Sheet.STATS:
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 10)
		box.add_child(row)
		var caption := _label(row, 14, UiTheme.TEXT_DIM, false)
		caption.text = tr("hero.stat.%s" % key)
		caption.custom_minimum_size.x = 118
		var track := Panel.new()
		track.custom_minimum_size = Vector2(0, 10)
		track.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		track.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		track.add_theme_stylebox_override("panel", UiTheme.bar_background())
		row.add_child(track)
		var fill := Panel.new()
		fill.mouse_filter = Control.MOUSE_FILTER_IGNORE
		fill.anchor_bottom = 1.0
		track.add_child(fill)
		var value := _label(row, 14, UiTheme.IVORY, false)
		value.custom_minimum_size.x = 60
		value.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		stats[key] = [fill, value]
	_sheet["stats"] = stats
	box.add_child(HSeparator.new())
	var kit := {}
	for piece: String in Sheet.KIT:
		var head := HBoxContainer.new()
		head.add_theme_constant_override("separation", 10)
		box.add_child(head)
		var tag := _label(head, 12, UiTheme.TEXT_DIM, false)
		tag.text = tr("hero.kit.%s" % piece).to_upper()
		tag.custom_minimum_size.x = 104
		var piece_name := _label(head, 16, UiTheme.IVORY, false)
		var desc := _label(box, 12, UiTheme.TEXT_DIM, true)
		kit[piece] = [piece_name, desc]
	_sheet["kit"] = kit
	return _sheet_panel


func _fill_sheet(s: Dictionary, color: Color) -> void:
	_sheet_style.border_color = color
	(_sheet["style"] as Label).text = tr(str(s["style_key"]))
	var level := int(s["difficulty"])
	(_sheet["pips"] as Label).text = "◆".repeat(level) + "◇".repeat(3 - level)
	(_sheet["level"] as Label).text = tr(str(s["difficulty_key"]))
	(_sheet["pitch"] as Label).text = tr(str(s["pitch_key"]))
	for row: Dictionary in s["stats"]:
		var pair: Array = (_sheet["stats"] as Dictionary)[row["key"]]
		(pair[0] as Panel).anchor_right = float(row["ratio"])
		(pair[0] as Panel).add_theme_stylebox_override("panel", UiTheme.bar_fill(color))
		(pair[1] as Label).text = str(snappedf(float(row["value"]), 0.1))
	for row: Dictionary in s["kit"]:
		var pair: Array = (_sheet["kit"] as Dictionary)[row["piece"]]
		(pair[0] as Label).text = str(row["name"])
		(pair[1] as Label).text = tr(str(row["desc_key"]))


## En bas : quitter, la grille des héros, puis verrouiller (invité) ou lancer (hôte).
func _bottom_bar() -> Control:
	var bar := HBoxContainer.new()
	bar.add_theme_constant_override("separation", 24)
	_leave = Button.new()
	_leave.name = "LeaveButton"
	_leave.text = tr("net.cancel")
	_leave.custom_minimum_size = Vector2(200, 64)
	_leave.size_flags_vertical = Control.SIZE_SHRINK_END
	_leave.pressed.connect(func() -> void: leave_pressed.emit())
	bar.add_child(_leave)
	var center := VBoxContainer.new()
	center.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	center.add_theme_constant_override("separation", 6)
	bar.add_child(center)
	var caption := Label.new()
	caption.text = tr("lobby.heroes")
	caption.theme_type_variation = &"TechLabel"
	caption.add_theme_font_size_override("font_size", 14)
	caption.add_theme_color_override("font_color", UiTheme.ACCENT)
	caption.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	center.add_child(caption)
	var grid := HBoxContainer.new()
	grid.name = "HeroGrid"
	grid.alignment = BoxContainer.ALIGNMENT_CENTER
	grid.add_theme_constant_override("separation", 14)
	center.add_child(grid)
	var group := ButtonGroup.new()
	for id: String in Roster.IDS:
		grid.add_child(_tile(id, group))
	_action = Button.new()
	_action.name = "ActionButton"
	_action.custom_minimum_size = Vector2(320, 64)
	_action.size_flags_vertical = Control.SIZE_SHRINK_END
	_action.add_theme_font_size_override("font_size", 20)
	_action.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_action.pressed.connect(func() -> void: action_pressed.emit())
	bar.add_child(_action)
	return bar


func _tile(id: String, group: ButtonGroup) -> Button:
	var button := Button.new()
	button.name = "Tile_%s" % id
	button.toggle_mode = true
	button.button_group = group
	button.custom_minimum_size = TILE_SIZE
	button.pressed.connect(_on_tile_pressed.bind(id))
	var box := VBoxContainer.new()
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_theme_constant_override("separation", 3)
	button.add_child(box)
	box.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 8)
	var portrait := TextureRect.new()
	portrait.texture = Portraits.portrait(id)
	portrait.mouse_filter = Control.MOUSE_FILTER_IGNORE
	portrait.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	portrait.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	portrait.size_flags_vertical = Control.SIZE_EXPAND_FILL
	box.add_child(portrait)
	var name_label := Label.new()
	name_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	name_label.theme_type_variation = &"TechLabel"
	name_label.add_theme_font_size_override("font_size", 13)
	name_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	name_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART   # « ◆ Le Fantassin Rouillé » passe sur deux lignes
	name_label.custom_minimum_size = Vector2(0, 34)
	box.add_child(name_label)
	var picks := HBoxContainer.new()
	picks.mouse_filter = Control.MOUSE_FILTER_IGNORE
	picks.alignment = BoxContainer.ALIGNMENT_CENTER
	picks.add_theme_constant_override("separation", 6)
	picks.custom_minimum_size = Vector2(0, 18)
	box.add_child(picks)
	_tiles[id] = {"button": button, "name": name_label, "picks": picks}
	return button


func _label(parent: Control, size: int, color: Color, wrap: bool) -> Label:
	var l := Label.new()
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	if wrap:
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	else:
		l.theme_type_variation = &"TechLabel"
	parent.add_child(l)
	return l


## Bouton à choix : appui ou droite → suivant, gauche → précédent (clavier et manette).
func _cycler(action: Callable) -> Button:
	var b := Button.new()
	b.custom_minimum_size = Vector2(380, 40)
	b.add_theme_font_size_override("font_size", 17)
	b.pressed.connect(action.bind(1))
	b.gui_input.connect(func(event: InputEvent) -> void:
		if event.is_action_pressed("ui_left") or event.is_action_pressed("ui_right"):
			action.call(-1 if event.is_action_pressed("ui_left") else 1)
			b.accept_event())
	return b
