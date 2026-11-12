extends CanvasLayer
## Boutique de Vulcain 2.0 : forge de l'arme du héros (voies propres à chaque héros, `forge.json`) et mutations.
## Chaque offre montre ce qu'elle change en clair (« Portée du combo d'épée : 3,08 m → 3,36 m »).
## Les achats sont validés par le serveur de partie ; l'écran ne fait que lire l'état.

const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const ACCENT := Color(1.0, 0.73, 0.31)
const BETTER := Color(0.55, 0.95, 0.6)
const MUTED := Color(0.81, 0.79, 0.85)
const UiTheme := preload("res://src/ui/ui_theme.gd")
const WalletBar := preload("res://src/ui/wallet_bar.gd")

var server: Node
var _wallet: Label
var _purse: PanelContainer
var _bar: WalletBar
var _panel: ColorRect
var _balance: Label
var _weapon: Label
var _materials: Label
var _status: Label
## Bouton de chaque voie de l'arme (id de voie → Button) et ligne « avant → après » associée.
var _track_buttons: Dictionary = {}
var _track_previews: Dictionary = {}
var _edge: Button
var _echo: Button
var _mutation_previews: Dictionary = {}
var _close_button: Button
var _reasons: Dictionary = {}


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 12
	# Haut droite (maquette design/art/PNG) : éclat sombre, une icône et un nombre par ressource, rappel du Forgeron dessous
	_purse = PanelContainer.new()
	_purse.theme_type_variation = &"PlatePanel"
	_purse.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_purse)
	_purse.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_purse.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE, 6)
	# Une icône et un nombre par ressource détenue (GDD Monnaies & matériaux) : voir wallet_bar.gd
	_bar = WalletBar.new()
	_bar.name = "WalletBar"
	_bar.server = server
	_purse.add_child(_bar)
	_wallet = _label("", 15, UiTheme.TEXT)
	add_child(_wallet)
	_wallet.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	_wallet.offset_left = -420
	_wallet.offset_right = -24
	_wallet.offset_top = 66
	_wallet.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_wallet.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_build()
	server.forge_changed.connect(_refresh)
	server.phase_changed.connect(func(_phase: int) -> void: _refresh())
	server.hero_died.connect(func(_hero: Node3D) -> void: _refresh())
	server.hero_respawned.connect(func(_hero: Node3D) -> void: _refresh())
	Settings.bindings_changed.connect(_refresh)
	_refresh()


func _input(event: InputEvent) -> void:
	var toggle := event.is_action_pressed("interact")
	if _panel.visible and (toggle or event.is_action_pressed("ui_cancel")):
		get_viewport().set_input_as_handled()
		_close()
	elif toggle and not get_tree().paused and server.can_use_forge() and not _hero_at_event():
		get_viewport().set_input_as_handled()
		open()


## Vrai si un héros se tient dans un point d'intérêt d'événement (autel, marchand) : Interagir lui revient,
## le Forgeron ne doit pas intercepter la touche.
func _hero_at_event() -> bool:
	for poi in get_tree().get_nodes_in_group("event_poi"):
		if poi.has_method("hero_inside") and poi.call("hero_inside") != null:
			return true
	return false


func open() -> void:
	if get_tree().paused or not server.can_use_forge():
		return
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_status.text = ""
	_panel.show()
	_refresh()
	_focus_available()


func _close() -> void:
	if not _panel.visible:
		return
	_panel.hide()
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_refresh()


func _build() -> void:
	_panel = ColorRect.new()
	_panel.color = Color(0.04, 0.03, 0.05, 0.92)
	add_child(_panel)
	_panel.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_panel.add_child(UiTheme.backdrop("bg_forge", 0.95))
	var center := CenterContainer.new()
	_panel.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var plate := PanelContainer.new()
	center.add_child(plate)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 4)
	plate.add_child(box)
	var title := _label(tr("forge.title"), 30, ACCENT)
	title.theme_type_variation = &"HeaderLabel"
	box.add_child(title)
	_balance = _label("", 18, ACCENT)
	box.add_child(_balance)
	_weapon = _label("", 19)
	box.add_child(_weapon)
	_materials = _label("", 14, MUTED)
	box.add_child(_materials)
	# Deux colonnes (voies à gauche, mutations à droite) : l'écran tient en hauteur à toutes les tailles d'interface
	var columns := HBoxContainer.new()
	columns.add_theme_constant_override("separation", 24)
	box.add_child(columns)
	var left := VBoxContainer.new()
	left.add_theme_constant_override("separation", 4)
	left.custom_minimum_size.x = 560
	columns.add_child(left)
	var right := VBoxContainer.new()
	right.add_theme_constant_override("separation", 4)
	right.custom_minimum_size.x = 340
	columns.add_child(right)
	left.add_child(_label(tr("forge.tracks_title"), 16, ACCENT))
	for track: Dictionary in server.forge_offer().get("tracks", []):
		var id := str(track["id"])
		var button := _offer(left, "", RunForge.TRACK_PREFIX + id)
		var row := button.get_parent() as VBoxContainer
		var desc := _label(str(track.get("desc", "")), 13, MUTED)
		desc.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		row.add_child(desc)
		row.move_child(desc, 1)
		var preview := _label("", 15, BETTER)
		preview.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		row.add_child(preview)
		row.move_child(preview, 2)
		_track_buttons[id] = button
		_track_previews[id] = preview
	right.add_child(_label(tr("forge.mutations_title"), 16, ACCENT))
	_edge = _offer(right, "", "tranchant")
	_echo = _offer(right, "", "resonance")
	for pair in [[_edge, "tranchant"], [_echo, "resonance"]]:
		var row := (pair[0] as Button).get_parent() as VBoxContainer
		var preview := _label("", 15, BETTER)
		preview.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		row.add_child(preview)
		row.move_child(preview, 1)
		_mutation_previews[pair[1]] = preview
	_status = _label("", 17)
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	right.add_child(_status)
	_close_button = _button(box, tr("forge.resume"), _close)
	_panel.hide()


func _refresh() -> void:
	var state: Dictionary = server.forge_state()
	var available: bool = server.can_use_forge()
	_wallet.visible = not server.is_over() and not _panel.visible
	var kb := Settings.binding_label("interact", "kb")
	var pad := Settings.binding_label("interact", "pad")
	if pad == "Manette %d" % JOY_BUTTON_X:
		pad = "X"
	_purse.visible = _wallet.visible
	_bar.refresh()
	_wallet.offset_top = _purse.get_combined_minimum_size().y + 6.0   # sous la bourse, même à deux lignes
	_wallet.text = tr("forge.prompt") % [kb, pad] if available else ""
	if not _panel.visible:
		return
	_balance.text = tr("forge.balance") % [state["gold"], state["ferrite"], state["bones"]]
	var offer: Dictionary = server.forge_offer()
	var mutation_cfg: Dictionary = RunForge.config().get("mutations", {})
	var listed: Dictionary = mutation_cfg.get("list", {})
	var weapon := tr("forge.weapon") % [str(offer.get("weapon", "")), int(state["rank"]), RunForge.max_rank()]
	for branch in state["mutations"]:
		weapon += "  ·  " + str((listed.get(branch, {}) as Dictionary).get("label", branch))
	_weapon.text = weapon
	var bones_source := tr("forge.bones_tranche") if server.mode == "tranche" else tr("forge.bones_complete")
	_materials.text = tr("forge.materials") % bones_source
	var cost: Dictionary = server.forge_cost()
	for track: Dictionary in offer.get("tracks", []):
		var id := str(track["id"])
		if not _track_buttons.has(id):
			continue
		var button: Button = _track_buttons[id]
		var full := int(track["rank"]) >= int(track.get("max", 3)) or int(state["rank"]) >= RunForge.max_rank()
		button.text = (tr("forge.track_max") % [str(track["label"]), int(track["rank"]), int(track.get("max", 3))]) if full \
			else tr("forge.track") % [str(track["label"]), int(track["rank"]), int(track.get("max", 3)),
				int(cost.get("gold", 0)), int(cost.get("ferrite", 0))]
		(_track_previews[id] as Label).text = "" if full else _preview_text(track.get("stats", {}))
		_set_availability(button, RunForge.TRACK_PREFIX + id)
	for pair in [[_edge, "tranchant"], [_echo, "resonance"]]:
		var branch: String = pair[1]
		var entry: Dictionary = listed.get(branch, {})
		var active: bool = (state["mutations"] as Array).has(branch)
		(pair[0] as Button).text = (tr("forge.mutation_active") % str(entry.get("label", branch))) if active \
			else tr("forge.mutation") % [str(entry.get("label", branch)), int(mutation_cfg.get("gold", 75)),
				int(mutation_cfg.get("bones", 1))]
		(_mutation_previews[branch] as Label).text = "" if active else _preview_text(entry.get("stats", {}))
		_set_availability(pair[0], branch)


## Ligne « libellé : avant → après » (une par stat touchée) calculée sur une copie des stats du héros.
func _preview_text(item_stats: Dictionary) -> String:
	var hero: Node = server.forge_hero()
	if hero == null or item_stats.is_empty():
		return ""
	var lines: Array[String] = []
	for p: Dictionary in HudModel.item_preview(hero.get("stat_block"), {"id": "forge", "stats": item_stats},
			StatCatalog.apply_item, HudModel.stat_context(hero)):
		lines.append(tr("forge.preview") % [p["label"], p["before"], p["after"]])
	return "\n".join(lines)


func _set_availability(button: Button, action: String) -> void:
	var reason: String = server.forge_refusal(action)
	button.disabled = reason != ""
	var note: Label = _reasons[button]
	note.text = reason
	note.visible = button.disabled and not reason.is_empty()


func _buy(action: String) -> void:
	var reason: String = server.buy_at_forge(action)
	_status.text = tr("forge.bought") if action.begins_with(RunForge.TRACK_PREFIX) else tr("forge.mutated")
	if reason != "":
		_status.text = reason
	var focused := get_viewport().gui_get_focus_owner() as Button
	if focused == null or focused.disabled:
		_focus_available()


func _focus_available() -> void:
	var order: Array = _track_buttons.values()
	order.append_array([_edge, _echo, _close_button])
	for button: Button in order:
		if button and not button.disabled:
			button.grab_focus()
			return


func _offer(box: VBoxContainer, content: String, action: String) -> Button:
	var row := VBoxContainer.new()
	row.add_theme_constant_override("separation", 3)
	box.add_child(row)
	var button := _button(row, content, _buy.bind(action))
	var note := _label("", 14, MUTED)
	note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	row.add_child(note)
	_reasons[button] = note
	return button


func _label(content: String, size: int, color := Color.WHITE) -> Label:
	var label := Label.new()
	label.text = content
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", color)
	label.add_theme_color_override("font_outline_color", Color.BLACK)
	label.add_theme_constant_override("outline_size", 5)
	return label


func _button(box: VBoxContainer, content: String, action: Callable) -> Button:
	var button := Button.new()
	button.text = content
	button.custom_minimum_size.y = 38
	button.add_theme_font_size_override("font_size", 17)
	button.pressed.connect(action)
	box.add_child(button)
	return button
