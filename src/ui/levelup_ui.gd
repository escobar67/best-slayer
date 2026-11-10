extends CanvasLayer
## Écran de montée de niveau : met le jeu en pause et propose 3 objets.
## Touches 1 / 2 / 3 (ou clic) pour choisir, R pour relancer (nombre limité par partie).

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const GameData := preload("res://src/core/game_data.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const RerollState := preload("res://src/gameplay/items/reroll_state.gd")

## Délai pendant lequel les choix sont ignorés à l'ouverture (anti-clic accidentel, GDD Progression)
const INPUT_DELAY := 0.3

## Joueur local (multijoueur : slot attribué par le réseau, Alpha).
const SLOT := 1

## Relances restantes : lues dans le compteur du serveur (MatchServer.rerolls). Conservé comme propriété pour la
## suspension de partie (WaveManager.suspend / _restore).
var rerolls_left: int:
	get:
		return _rerolls().remaining(SLOT)
	set(value):
		_rerolls().set_remaining(SLOT, value)

## Compteur de secours quand la scène n'a pas de MatchServer (écran testé seul).
var _local_rerolls := RerollState.new()

var _player: Node
var _choices_count := 3
var _pending := 0
## Offres de boss en attente (rareté minimale épique)
var _boss_pending := 0
var _boss_offer := false
var _open := false
var _choices: Array = []
var _root: Control
var _title: Label
var _cards: HBoxContainer
var _reroll_button: Button
var _opened_ms := 0
var _hint: Label


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 10
	var progression := GameData.get_domain("progression")
	_local_rerolls.reset(int(progression.get("rerolls_per_game", 3)))
	_choices_count = int(progression.get("choices_per_level", 3))
	_build_ui()
	_root.visible = false
	_player = get_tree().get_first_node_in_group("player")
	if _player:
		_player.connect("leveled_up", _on_leveled_up)


func _build_ui() -> void:
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(_root)
	var dim := ColorRect.new()
	dim.color = Color(0.0, 0.0, 0.0, 0.7)
	dim.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.add_child(dim)
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.add_child(center)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 22)
	center.add_child(column)
	_title = Label.new()
	_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_title.add_theme_font_size_override("font_size", 52)
	_title.add_theme_constant_override("outline_size", 14)
	_title.add_theme_color_override("font_color", Color(0.5, 0.95, 1.0))
	_title.add_theme_color_override("font_outline_color", Color.BLACK)
	column.add_child(_title)
	_cards = HBoxContainer.new()
	_cards.add_theme_constant_override("separation", 22)
	_cards.alignment = BoxContainer.ALIGNMENT_CENTER
	column.add_child(_cards)
	_hint = Label.new()
	_hint.text = "Clic, touches 1 / 2 / 3 ou manette (gauche/droite + A) pour choisir  ·  Relancer : R / Y"
	_hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_hint.modulate = Color(1, 1, 1, 0.7)
	column.add_child(_hint)
	_reroll_button = Button.new()
	_reroll_button.custom_minimum_size = Vector2(320, 44)
	_reroll_button.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	_reroll_button.pressed.connect(_reroll)
	column.add_child(_reroll_button)


func _input(event: InputEvent) -> void:
	if not _open:
		return
	var pad := event as InputEventJoypadButton
	if pad != null and pad.pressed and pad.button_index == JOY_BUTTON_Y:
		if _unlocked():
			_reroll()
			get_viewport().set_input_as_handled()
		return
	var key := event as InputEventKey
	if key == null or not key.pressed or key.echo:
		return
	if not _unlocked():
		get_viewport().set_input_as_handled()
		return
	match key.physical_keycode:
		KEY_1, KEY_KP_1:
			_pick(0)
		KEY_2, KEY_KP_2:
			_pick(1)
		KEY_3, KEY_KP_3:
			_pick(2)
		KEY_R:
			_reroll()
		_:
			return
	get_viewport().set_input_as_handled()


func _unlocked() -> bool:
	return HudModel.input_unlocked(Time.get_ticks_msec(), _opened_ms, INPUT_DELAY)


func _on_leveled_up(_level: int) -> void:
	_pending += 1
	if not _open:
		_open_next()


## Récompense d'un boss de mi-parcours : une offre dont toutes les cartes sont au moins épiques.
func open_boss_offer() -> void:
	_boss_pending += 1
	if not _open:
		_open_next()


func _open_next() -> void:
	_boss_offer = _boss_pending > 0
	if _boss_offer:
		_boss_pending -= 1
	else:
		_pending -= 1
	_open = true
	_set_offer_open(true)
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_title.text = "RÉCOMPENSE DU BOSS !" if _boss_offer else "NIVEAU %d !" % (int(_player.get("level")) - _pending)
	_opened_ms = Time.get_ticks_msec()
	_roll()
	_root.visible = true
	_root.modulate.a = 0.0
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.15)


## Le délai de réapparition est gelé tant qu'une offre est ouverte (Gestion de partie F2).
func _set_offer_open(value: bool) -> void:
	var server := get_parent().get_node_or_null("MatchServer")
	if server:
		server.set("offer_open", value)


func _roll(stream_name := "loot:1") -> void:
	_choices = ItemDB.roll_choices(_choices_count, _player.get("inventory"), stream_name, "epique" if _boss_offer else "", float(_player.call("stat", "luck")))
	for child in _cards.get_children():
		child.queue_free()
	for i in _choices.size():
		_cards.add_child(_make_card(_choices[i], i))
	if _cards.get_child_count() > 0:
		(_cards.get_child(0) as Control).call_deferred("grab_focus")  # navigation manette
	_reroll_button.text = "Relancer [R]  —  %d restante%s" % [rerolls_left, "s" if rerolls_left > 1 else ""]
	_reroll_button.disabled = rerolls_left <= 0


func _reroll() -> void:
	if not _unlocked() or not _rerolls().consume(SLOT):
		return  # GDD : à 0 relance la touche ne fait rien (bouton déjà grisé)
	_roll(RerollState.stream_key(SLOT))


func _rerolls() -> RerollState:
	var server: Node = get_parent().get_node_or_null("MatchServer") if is_inside_tree() else null
	if server != null and server.get("rerolls") != null:
		return server.get("rerolls")
	return _local_rerolls


func _pick(index: int) -> void:
	if not _open or index >= _choices.size() or not _unlocked():
		return
	Audio.play("card_pick")
	_player.call("add_item", _choices[index])
	if _pending > 0 or _boss_pending > 0:
		_open_next()
		return
	_open = false
	_set_offer_open(false)
	_root.visible = false
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _make_card(item: Dictionary, index: int) -> Button:
	var rarity := str(item.get("rarity", "commun"))
	var info := ItemDB.rarity_info(rarity)
	var color := Color(str(info.get("color", "#ffffff")))
	var button := Button.new()
	button.custom_minimum_size = Vector2(270, 340)
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.07, 0.06, 0.09, 0.96)
	style.border_color = color
	style.set_border_width_all(4)
	style.set_corner_radius_all(12)
	var hover := style.duplicate() as StyleBoxFlat
	hover.bg_color = Color(0.15, 0.13, 0.19, 0.98)
	hover.set_border_width_all(7)
	button.add_theme_stylebox_override("normal", style)
	button.add_theme_stylebox_override("hover", hover)
	button.add_theme_stylebox_override("pressed", hover)
	button.add_theme_stylebox_override("focus", hover)
	button.pressed.connect(_pick.bind(index))

	var box := VBoxContainer.new()
	box.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 18)
	box.add_theme_constant_override("separation", 10)
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	button.add_child(box)

	var key_label := _label("[%d]" % (index + 1), 16, Color(1, 1, 1, 0.5))
	box.add_child(key_label)
	box.add_child(_label(str(info.get("label", rarity)).to_upper(), 16, color))
	box.add_child(_label(str(item.get("name", "?")), 26, Color.WHITE))
	var description := _label(str(item.get("description", "")), 17, Color(0.85, 0.85, 0.9))
	description.size_flags_vertical = Control.SIZE_EXPAND_FILL
	box.add_child(description)
	var block: Object = _player.get("stat_block")
	if block != null and item.has("stats"):
		for p: Dictionary in HudModel.item_preview(block, item, StatCatalog.apply_item):
			var col := Color(0.55, 1.0, 0.6) if p["better"] else Color(1.0, 0.5, 0.45)
			box.add_child(_label("%s : %s → %s" % [p["label"], p["before"], p["after"]], 15, col))
	var owned := int((_player.get("inventory") as Dictionary).get(str(item.get("id", "")), 0))
	if owned > 0:
		box.add_child(_label("Possédé : x%d" % owned, 15, Color(0.6, 0.9, 1.0)))
	return button


func _label(text: String, size: int, color: Color) -> Label:
	var label := Label.new()
	label.text = text
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.custom_minimum_size = Vector2(234, 0)
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", color)
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return label
