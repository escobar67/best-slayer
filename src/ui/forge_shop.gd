extends CanvasLayer
## Boutique de Vulcain 2.0. Les achats sont validés par le serveur de partie.

const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const ACCENT := Color(1.0, 0.73, 0.31)
const UiTheme := preload("res://src/ui/ui_theme.gd")

var server: Node
var _wallet: Label
var _purse: PanelContainer
var _counts := {}
var _panel: ColorRect
var _balance: Label
var _weapon: Label
var _materials: Label
var _status: Label
var _upgrade: Button
var _edge: Button
var _echo: Button
var _augment: Button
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
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 8)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_purse.add_child(row)
	for res: Array in [["gold", "res_or"], ["ferrite", "res_ferrite"], ["bones", "res_os"]]:
		var icon := TextureRect.new()
		icon.texture = UiTheme.texture(res[1])
		icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		icon.custom_minimum_size = Vector2(30, 34)
		row.add_child(icon)
		var count := _label("0", 20, UiTheme.TEXT)
		count.add_theme_font_override("font", UiTheme.display_font())
		count.custom_minimum_size = Vector2(44, 0)
		count.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
		row.add_child(count)
		_counts[res[0]] = count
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
	elif toggle and not get_tree().paused and server.can_use_forge():
		get_viewport().set_input_as_handled()
		open()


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
	box.add_theme_constant_override("separation", 10)
	plate.add_child(box)
	var title := _label("VULCAIN 2.0", 40, ACCENT)
	title.theme_type_variation = &"HeaderLabel"
	box.add_child(title)
	_balance = _label("", 20, ACCENT)
	box.add_child(_balance)
	_weapon = _label("", 18)
	box.add_child(_weapon)
	_materials = _label("", 15, Color(0.81, 0.79, 0.85))
	box.add_child(_materials)
	_upgrade = _offer(box, "", "upgrade")
	var price := "%d or + 1 os" % RunForge.MUTATION_GOLD
	_edge = _offer(box, "Tranchant · +%d %% de cadence de base · %s" % [
		roundi(RunForge.SPEED_BONUS * 100), price], "tranchant")
	_echo = _offer(box, "Résonance · recharge de compétence ×%s · %s" % [
		String.num(RunForge.SKILL_COOLDOWN, 2).replace(".", ","), price], "resonance")
	var hero_augment: Dictionary = server.forge_augment()
	if not hero_augment.is_empty():
		box.add_child(_label(str(hero_augment["effect"]), 15, Color(0.81, 0.79, 0.85)))
		_augment = _offer(box, "", "augment")
	_status = _label("", 18)
	box.add_child(_status)
	_close_button = _button(box, "Reprendre la partie", _close)
	_panel.hide()


func _refresh() -> void:
	var state: Dictionary = server.forge_state()
	var balance := "%d or  ·  %d ferrite  ·  %d os" % [state["gold"], state["ferrite"], state["bones"]]
	var available: bool = server.can_use_forge()
	_wallet.visible = not server.is_over() and not _panel.visible
	var kb := Settings.binding_label("interact", "kb")
	var pad := Settings.binding_label("interact", "pad")
	if pad == "Manette %d" % JOY_BUTTON_X:
		pad = "X"
	_purse.visible = _wallet.visible
	for key: String in _counts:
		(_counts[key] as Label).text = str(state[key])
	_wallet.text = "[%s / %s] Forgeron" % [kb, pad] if available else ""
	if not _panel.visible:
		return
	_balance.text = balance
	var rank := int(state["rank"])
	var branches: Array = state["mutations"]
	var mutation := ""
	for branch in branches:
		mutation += "  ·  " + ("Tranchant" if branch == "tranchant" else "Résonance")
	_weapon.text = "Arme +%d  ·  +%d %% de dégâts de base%s" % [rank, roundi(rank * RunForge.DAMAGE_PER_RANK * 100), mutation]
	var bones_source := "vagues 4 et 6" if server.mode == "tranche" else "boss intermédiaires"
	_materials.text = "Ferrite  %d/%d éliminations normales  ·  Os de rouille : %s" % [
		state["ferrite_progress"], RunForge.KILLS_PER_FERRITE, bones_source]
	_upgrade.text = "Forger +%d  ·  +%d %% de dégâts de base  ·  %d or + %d ferrite" % [
		rank + 1, roundi((rank + 1) * RunForge.DAMAGE_PER_RANK * 100), server.forge_upgrade_cost(), rank + 1] \
		if rank < RunForge.MAX_RANK else "Arme au rang maximal"
	_set_availability(_upgrade, "upgrade")
	_set_availability(_edge, "tranchant")
	_set_availability(_echo, "resonance")
	if _augment:
		var extra := int(state["augment_rank"])
		var label: String = server.forge_augment()["label"]
		_augment.text = "%s (%d/2) · %d or + %d ferrite" % [
			label, extra + 1, RunForge.AUGMENT_GOLD[extra], RunForge.AUGMENT_FERRITE[extra]] \
			if extra < RunForge.AUGMENT_GOLD.size() else "%s · 2/2" % label
		_set_availability(_augment, "augment")


func _set_availability(button: Button, action: String) -> void:
	var reason: String = server.forge_refusal(action)
	button.disabled = reason != ""
	var note: Label = _reasons[button]
	note.text = reason
	note.visible = button.disabled and not reason.is_empty()


func _buy(action: String) -> void:
	var reason: String = server.buy_at_forge(action)
	_status.text = "Arme améliorée." if action == "upgrade" else "Mutation appliquée."
	if action == "augment":
		_status.text = "Augmentation appliquée."
	if reason != "":
		_status.text = reason
	var focused := get_viewport().gui_get_focus_owner() as Button
	if focused == null or focused.disabled:
		_focus_available()


func _focus_available() -> void:
	for button: Button in [_upgrade, _edge, _echo, _augment, _close_button]:
		if button and not button.disabled:
			button.grab_focus()
			return


func _offer(box: VBoxContainer, content: String, action: String) -> Button:
	var row := VBoxContainer.new()
	row.add_theme_constant_override("separation", 3)
	box.add_child(row)
	var button := _button(row, content, _buy.bind(action))
	var note := _label("", 15, Color(0.81, 0.79, 0.85))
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
	button.custom_minimum_size.y = 42
	button.add_theme_font_size_override("font_size", 17)
	button.pressed.connect(action)
	box.add_child(button)
	return button
