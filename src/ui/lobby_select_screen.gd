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
const CelesteHeader := preload("res://src/ui/celeste_header.gd")
const HeroSheetView := preload("res://src/ui/hero_sheet_view.gd")

const HERO_RECT := Rect2(0.27, 0.1, 0.44, 0.78)
const STAGE_SIDE_RECT := Rect2(0.04, 0.1, 0.46, 0.78)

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
var _header: Control
var _stage_ctl: Control
var _list_scroll: Control
var _team_panel: Control
var _choose: Button
var _back: Button
var _bottom_actions: Control
var _phase := "hero"
var _host_chosen := false
var _phase_tween: Tween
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
	_title_status.visible = _title_status.text != "" and _phase == "settings"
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
	_back.visible = is_host   # l'invité déverrouille avec le bouton d'action
	var want := "settings" if (locked if not is_host else _host_chosen) else "hero"
	if want != _phase:
		_set_phase(want, true)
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
	(_sheet_panel as PanelContainer).call("show_hero", id)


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
# Deux étapes (demande de Juan David, 2026-11-25) : 1) le héros seul, comme la planche de sélection ; 2) le héros glisse
# à gauche et laisse la place à l'équipe et aux réglages. L'invité passe à l'étape 2 en verrouillant son héros, l'hôte
# en validant le sien ; l'étape suivante revient d'elle-même quand l'invité déverrouille.

func _place(node: Control, frac: Rect2) -> void:
	node.anchor_left = frac.position.x
	node.anchor_top = frac.position.y
	node.anchor_right = frac.end.x
	node.anchor_bottom = frac.end.y
	node.offset_left = 0
	node.offset_top = 0
	node.offset_right = 0
	node.offset_bottom = 0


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
	# héros au centre
	_stage_ctl = Control.new()
	_stage_ctl.name = "StageBox"
	_stage_ctl.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_place(_stage_ctl, HERO_RECT)
	_root.add_child(_stage_ctl)
	_stage = HeroStage.new()
	_stage.name = "Stage"
	_stage_ctl.add_child(_stage)
	_stage.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	# nom et rôle sous le plateau : retirés (déjà dans la fiche et la carte) ; les étiquettes restent pour les tests
	_stage_name = Label.new()
	_stage_name.name = "HeroName"
	_stage_name.hide()
	_stage_role = Label.new()
	_stage_role.hide()
	_stage_ctl.add_child(_stage_name)
	_stage_ctl.add_child(_stage_role)
	# en-tête
	_header = CelesteHeader.new()
	_header.title_text = tr("menu.game_name")
	_header.subtitle_text = tr("lobby.title")
	_place(_header, Rect2(0.25, 0.0, 0.5, 0.11))
	_root.add_child(_header)
	_title_status = Label.new()
	_title_status.name = "Status"
	_title_status.add_theme_font_size_override("font_size", 16)
	_title_status.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	_title_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	_title_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_place(_title_status, Rect2(0.04, 0.12, 0.46, 0.06))
	_root.add_child(_title_status)
	# liste des héros (étape 1)
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_place(scroll, Rect2(0.025, 0.12, 0.225, 0.8))
	_root.add_child(scroll)
	_list_scroll = scroll
	var cards := VBoxContainer.new()
	cards.name = "HeroGrid"
	cards.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	cards.add_theme_constant_override("separation", 8)
	scroll.add_child(cards)
	var group := ButtonGroup.new()
	for id: String in Roster.IDS:
		cards.add_child(_tile(id, group))
	# fiche (étape 1)
	_root.add_child(_sheet_column())
	_place(_sheet_panel, Rect2(0.715, 0.12, 0.26, 0.78))
	_sheet_panel.anchor_bottom = _sheet_panel.anchor_top   # la fiche épouse son contenu et grandit vers le bas
	_sheet_panel.grow_vertical = Control.GROW_DIRECTION_END
	# équipe et réglages (étape 2)
	_team_panel = _settings_column()
	_place(_team_panel, Rect2(0.56, 0.1, 0.4, 0.78))
	_root.add_child(_team_panel)
	_team_panel.hide()
	# boutons
	_leave = Button.new()
	_leave.name = "LeaveButton"
	_leave.text = tr("net.cancel")
	_leave.custom_minimum_size = Vector2(120, 40)
	_leave.add_theme_font_size_override("font_size", 16)
	_leave.pressed.connect(func() -> void: leave_pressed.emit())
	_place(_leave, Rect2(0.025, 0.035, 0.1, 0.055))
	_root.add_child(_leave)
	_choose = Button.new()
	_choose.name = "ChooseButton"
	_choose.text = tr("menu.choose")
	_choose.add_theme_font_size_override("font_size", 22)
	_choose.pressed.connect(_on_choose)
	_place(_choose, Rect2(0.37, 0.9, 0.26, 0.07))
	_root.add_child(_choose)
	var actions := HBoxContainer.new()
	actions.add_theme_constant_override("separation", 10)
	_place(actions, Rect2(0.56, 0.9, 0.4, 0.07))
	_root.add_child(actions)
	_bottom_actions = actions
	_action = Button.new()
	_action.name = "ActionButton"
	_action.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_action.custom_minimum_size = Vector2(0, 56)
	_action.add_theme_font_size_override("font_size", 20)
	_action.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_action.pressed.connect(func() -> void: action_pressed.emit())
	actions.add_child(_action)
	_back = Button.new()
	_back.name = "BackButton"
	_back.text = tr("menu.back")
	_back.custom_minimum_size = Vector2(150, 56)
	_back.pressed.connect(func() -> void:
		_host_chosen = false
		_set_phase("hero", true))
	actions.add_child(_back)
	actions.hide()


## Étape 2 : l'équipe (une ligne par joueur, état en toutes lettres) et les réglages de l'hôte.
func _settings_column() -> Control:
	var panel := PanelContainer.new()
	panel.name = "TeamPanel"
	panel.add_theme_stylebox_override("panel", UiTheme.celeste_panel(true, 22.0, 26))
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 10)
	panel.add_child(box)
	var head := Label.new()
	head.text = tr("lobby.players")
	head.theme_type_variation = &"HeaderLabel"
	head.add_theme_font_size_override("font_size", UiTheme.heading_size(30))
	box.add_child(head)
	_slots_box = VBoxContainer.new()
	_slots_box.name = "Slots"
	_slots_box.add_theme_constant_override("separation", 8)
	box.add_child(_slots_box)
	_mode_button = _cycler(func(step: int) -> void: mode_step.emit(step))
	_mode_button.name = "ModeButton"
	box.add_child(_mode_button)
	_difficulty_button = _cycler(func(step: int) -> void: difficulty_step.emit(step))
	_difficulty_button.name = "DifficultyButton"
	box.add_child(_difficulty_button)
	_options_label = Label.new()
	_options_label.name = "Options"
	_options_label.theme_type_variation = &"TechLabel"
	_options_label.add_theme_font_size_override("font_size", 18)
	_options_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(_options_label)
	return panel


## « Choisir » : l'invité verrouille son héros (l'état revenu du salon ouvre l'étape 2), l'hôte passe aux réglages.
func _on_choose() -> void:
	Audio.play("hero_lock")
	if bool(_last_view.get("is_host", false)):
		_host_chosen = true
		_set_phase("settings", true)
	else:
		action_pressed.emit()


func _set_phase(phase: String, animate: bool) -> void:
	if phase == _phase:
		return
	_phase = phase
	_header.call("set_subtitle", tr("menu.prepare_title") if phase == "settings" else tr("lobby.title"))
	_title_status.visible = _title_status.text != "" and phase == "settings"
	var hero_nodes: Array = [_choose, _leave, _sheet_panel, _list_scroll]
	var rect := STAGE_SIDE_RECT if phase == "settings" else HERO_RECT
	if _phase_tween != null:
		_phase_tween.kill()
	if not animate or not is_inside_tree():
		_stage_ctl.anchor_left = rect.position.x
		_stage_ctl.anchor_right = rect.end.x
		for n: Control in hero_nodes:
			n.visible = phase == "hero"
			n.modulate.a = 1.0
		_team_panel.visible = phase == "settings"
		_bottom_actions.visible = phase == "settings"
		return
	if phase == "settings":
		_stage.pulse()
		_team_panel.modulate.a = 0.0
		_team_panel.show()
		_bottom_actions.modulate.a = 0.0
		_bottom_actions.show()
	else:
		for n: Control in hero_nodes:
			n.modulate.a = 0.0
			n.show()
	_phase_tween = create_tween().set_parallel(true).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	var to_hero := phase == "hero"
	for n: Control in hero_nodes:
		if to_hero:
			_phase_tween.tween_property(n, "modulate:a", 1.0, 0.35).set_delay(0.25)
		else:
			_phase_tween.tween_property(n, "modulate:a", 0.0, 0.25)
	_phase_tween.tween_property(_stage_ctl, "anchor_left", rect.position.x, 0.5).set_delay(0.12)
	_phase_tween.tween_property(_stage_ctl, "anchor_right", rect.end.x, 0.5).set_delay(0.12)
	_phase_tween.tween_property(_team_panel, "modulate:a", 0.0 if to_hero else 1.0, 0.3).set_delay(0.0 if to_hero else 0.3)
	_phase_tween.tween_property(_bottom_actions, "modulate:a", 0.0 if to_hero else 1.0, 0.3).set_delay(0.0 if to_hero else 0.3)
	_phase_tween.chain().tween_callback(func() -> void:
		for n: Control in hero_nodes:
			n.visible = to_hero
		_team_panel.visible = not to_hero
		_bottom_actions.visible = not to_hero
		(_choose if to_hero else _action).grab_focus())


## À droite : la fiche condensée du héros (composant partagé avec le solo : `hero_sheet_view.gd`).
func _sheet_column() -> Control:
	_sheet_panel = HeroSheetView.new()
	return _sheet_panel


func _tile(id: String, group: ButtonGroup) -> Button:
	var button := Button.new()
	button.name = "Tile_%s" % id
	button.toggle_mode = true
	button.button_group = group
	button.custom_minimum_size = Vector2(0, 96)
	button.clip_contents = true
	button.alignment = HORIZONTAL_ALIGNMENT_LEFT
	for state in ["normal", "hover", "pressed", "hover_pressed", "focus"]:
		button.add_theme_stylebox_override(state, UiTheme.hero_card("pressed" if state == "hover_pressed" else state))
	button.pressed.connect(_on_tile_pressed.bind(id))
	button.mouse_entered.connect(func() -> void: Audio.play("hero_hover"))
	button.focus_entered.connect(func() -> void: Audio.play("hero_hover"))
	var face := TextureRect.new()   # buste à droite de la carte
	face.texture = Portraits.bust(id)
	face.mouse_filter = Control.MOUSE_FILTER_IGNORE
	face.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	face.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	face.anchor_left = 0.62
	face.anchor_right = 1.0
	face.anchor_bottom = 1.0
	face.offset_top = 3
	face.offset_bottom = -3
	face.offset_right = -3
	button.add_child(face)
	var box := VBoxContainer.new()
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.alignment = BoxContainer.ALIGNMENT_CENTER
	box.add_theme_constant_override("separation", 2)
	box.anchor_right = 0.62
	box.anchor_bottom = 1.0
	box.offset_left = 20
	button.add_child(box)
	var name_label := Label.new()
	name_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	name_label.theme_type_variation = &"TechLabel"
	name_label.add_theme_font_size_override("font_size", 16)
	name_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(name_label)
	var role := Label.new()
	role.mouse_filter = Control.MOUSE_FILTER_IGNORE
	role.text = str(Roster.data(id).get("role", ""))
	role.add_theme_font_size_override("font_size", 13)
	role.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	box.add_child(role)
	var picks := HBoxContainer.new()
	picks.mouse_filter = Control.MOUSE_FILTER_IGNORE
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
