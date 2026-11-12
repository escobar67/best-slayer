extends CanvasLayer
## Écran de montée de niveau : met le jeu en pause et propose 3 objets.
## Touches 1 / 2 / 3 (ou clic) pour choisir, R pour relancer (nombre limité par partie).

const UiTheme := preload("res://src/ui/ui_theme.gd")
const Fx := preload("res://src/core/fx.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const GameData := preload("res://src/core/game_data.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const RerollState := preload("res://src/gameplay/items/reroll_state.gd")

## Verrou anti-clic (GDD Écran d'amélioration R4) : au moins LOCK_MIN s, puis tant que le joueur clique encore
## (il faut LOCK_QUIET s sans appui), au plus LOCK_MAX s. Valeurs dans progression.json (offer_lock_*).
var LOCK_MIN := 0.5
var LOCK_QUIET := 0.35
var LOCK_MAX := 1.5

## Relances : le compteur vit dans le MatchServer (autorité) ; repli local si absent (tests)
var _local_rerolls := 3
var rerolls_left: int:
	get:
		var srv := _server()
		return srv.rerolls_left() if srv else _local_rerolls

@onready var _player: Node = $"../Player"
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
const HINT_TEXT := "Clic, touches 1 / 2 / 3 ou manette (gauche/droite + A) pour choisir  ·  Relancer : R / Y"
var _opened_ms := 0
var _last_press_ms := 0
var _is_unlocked := false
var _hint: Label


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 10
	var progression := GameData.get_domain("progression")
	_local_rerolls = int(progression.get("rerolls_per_game", 3))
	_choices_count = int(progression.get("choices_per_level", 3))
	LOCK_MIN = float(progression.get("offer_lock_min", LOCK_MIN))
	LOCK_QUIET = float(progression.get("offer_lock_quiet", LOCK_QUIET))
	LOCK_MAX = float(progression.get("offer_lock_max", LOCK_MAX))
	_build_ui()
	_root.visible = false
	if _player:
		_player.connect("leveled_up", _on_leveled_up)
		_prewarm.call_deferred()


## Préchauffage au lancement : la première montée de niveau compilait le shader du pilier de lumière, rasterisait la police
## des cartes et envoyait la texture au GPU en plein jeu (freeze). On le fait ici, une fois, de façon invisible.
## Aucun tirage de hasard : la carte de test est fixe (le flux « loot » reste déterministe).
func _prewarm() -> void:
	if _player == null or not is_inside_tree():
		return
	Fx.pillar(get_parent(), (_player as Node3D).global_position, Color(0.45, 0.92, 1.0, 0.0), 0.05, 0.05, 0.1)
	var card := _make_card({"name": "Échauffement 0123456789", "rarity": "commun", "description": "Texte de préchauffage."}, 0)
	_cards.add_child(card)
	_root.modulate.a = 0.01
	_root.visible = true
	var tree := get_tree()
	await tree.process_frame
	await tree.process_frame
	# Scène quittée pendant l'attente (tests, retour au hub) ou offre ouverte entre-temps : on ne touche plus à rien
	if not is_instance_valid(self) or not is_inside_tree() or _open:
		return
	if is_instance_valid(card):
		card.queue_free()
	_root.visible = false
	_root.modulate.a = 1.0


func _build_ui() -> void:
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(_root)
	var dim := ColorRect.new()
	dim.color = Color(0.0, 0.0, 0.0, 0.55)
	dim.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.add_child(dim)
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.add_child(center)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	center.add_child(column)
	_title = Label.new()
	_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_title.theme_type_variation = &"TitleLabel"
	_title.add_theme_font_size_override("font_size", 44)
	_title.add_theme_color_override("font_color", UiTheme.ACCENT)
	_title.add_theme_color_override("font_outline_color", Color.BLACK)
	column.add_child(_title)
	_cards = HBoxContainer.new()
	_cards.add_theme_constant_override("separation", 22)
	_cards.alignment = BoxContainer.ALIGNMENT_CENTER
	column.add_child(_cards)
	_hint = Label.new()
	_hint.text = HINT_TEXT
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
	# Tant que c'est verrouillé, tout appui (clic, touche, bouton manette) prolonge le verrou et est absorbé
	if not _unlocked():
		if _is_press(event):
			_last_press_ms = Time.get_ticks_msec()
			get_viewport().set_input_as_handled()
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
	if not _is_unlocked and HudModel.offer_unlocked(Time.get_ticks_msec(), _opened_ms, _last_press_ms, LOCK_MIN, LOCK_QUIET, LOCK_MAX):
		_is_unlocked = true
	return _is_unlocked


static func _is_press(event: InputEvent) -> bool:
	if event is InputEventMouseButton:
		return (event as InputEventMouseButton).pressed
	if event is InputEventKey:
		return (event as InputEventKey).pressed
	if event is InputEventJoypadButton:
		return (event as InputEventJoypadButton).pressed
	return false


## Affichage du verrou : cartes grisées et non cliquables tant que c'est verrouillé.
func _process(_delta: float) -> void:
	if _prof_frames > 0:
		_prof_frames -= 1
		print("[LVLUP] frame delta %.1f ms (process %.1f ms, physics %.1f ms)" % [_delta * 1000.0,
			Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0, Performance.get_monitor(Performance.TIME_PHYSICS_PROCESS) * 1000.0])
	if not _open:
		return
	var locked := not _unlocked()
	for c in _cards.get_children():
		var b := c as Button
		if b != null:
			b.disabled = locked
			b.modulate.a = 0.45 if locked else 1.0
	_reroll_button.disabled = locked or rerolls_left <= 0
	_hint.text = "Arrête de cliquer pour choisir…" if locked else HINT_TEXT


# --- PROFILAGE TEMPORAIRE (à retirer une fois le freeze trouvé) ---
var _prof_t := 0
var _prof_frames := 0

func _prof(label: String) -> void:
	var now := Time.get_ticks_usec()
	print("[LVLUP] %-24s +%.1f ms" % [label, float(now - _prof_t) / 1000.0])
	_prof_t = now


## Vrai une fois la partie terminée : plus aucune offre ne s'ouvre (elle mettrait le jeu en pause, recouvrirait
## l'écran de fin et reprendrait la souris au moment où le joueur lit son bilan).
func _match_over() -> bool:
	var srv := _server()
	return srv != null and bool(srv.call("is_over"))


func _on_leveled_up(_level: int) -> void:
	if _match_over():
		return
	_prof_t = Time.get_ticks_usec()
	_prof_frames = 12
	print("[LVLUP] --- montée de niveau (frame précédente : %.1f ms) ---" % (Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0))
	_pending += 1
	if not _open:
		_open_next()


## Récompense d'un boss de mi-parcours : une offre dont toutes les cartes sont au moins épiques.
func open_boss_offer() -> void:
	if _match_over():
		return
	_boss_pending += 1
	if not _open:
		_open_next()


func _open_next() -> void:
	_boss_offer = _boss_pending > 0
	if _boss_offer:
		_boss_pending -= 1
	else:
		_pending -= 1
	_prof("début _open_next")
	_open = true
	_set_offer_open(true)
	_prof("set_offer_open")
	get_tree().paused = true
	_prof("paused = true")
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_prof("mouse_mode")
	_title.text = "RÉCOMPENSE DU BOSS !" if _boss_offer else "NIVEAU %d !" % (int(_player.get("level")) - _pending)
	_opened_ms = Time.get_ticks_msec()
	_last_press_ms = _opened_ms
	_is_unlocked = false
	_roll()
	_prof("_roll total")
	_root.visible = true
	_root.modulate.a = 0.0
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.15)
	_prof("visible + tween")


func _server() -> Node:
	return get_parent().get_node_or_null("MatchServer") if get_parent() else null


## Le délai de réapparition est gelé tant qu'une offre est ouverte (Gestion de partie F2).
func _set_offer_open(value: bool) -> void:
	var server := get_parent().get_node_or_null("MatchServer")
	if server:
		server.set("offer_open", value)


func _roll(stream_name := "loot:1") -> void:
	var hero_id := str(_player.get("hero_id"))
	var excluded_stats := ["crescent_count_add"] if hero_id == "severe" and float(_player.call("stat", "crescent_count_add")) >= 2.0 else []
	_choices = ItemDB.roll_choices(_choices_count, _player.get("inventory"), stream_name, "epique" if _boss_offer else "", float(_player.call("stat", "luck")), hero_id, excluded_stats)
	_prof("  roll_choices")
	for child in _cards.get_children():
		child.queue_free()
	for i in _choices.size():
		_cards.add_child(_make_card(_choices[i], i))
	_prof("  build 3 cartes")
	if _cards.get_child_count() > 0:
		(_cards.get_child(0) as Control).call_deferred("grab_focus")  # navigation manette
	_reroll_button.text = "Relancer [R]  —  %d restante%s" % [rerolls_left, "s" if rerolls_left > 1 else ""]
	_reroll_button.disabled = rerolls_left <= 0


func _reroll() -> void:
	if not _unlocked():
		return
	var srv := _server()
	if srv != null:
		if not srv.try_reroll():
			return
	elif _local_rerolls <= 0:
		return
	else:
		_local_rerolls -= 1
	_roll("loot_reroll:1")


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
	button.custom_minimum_size = Vector2(280, 430)
	# Éclat de verre dont les fissures prennent la couleur de la rareté (libellé de rareté en doublon), plus vif au survol
	var style := UiTheme.card_style(color)
	var hover := UiTheme.card_style(color, true)
	button.add_theme_stylebox_override("normal", style)
	button.add_theme_stylebox_override("disabled", style)
	button.add_theme_stylebox_override("hover", hover)
	button.add_theme_stylebox_override("pressed", hover)
	button.add_theme_stylebox_override("focus", hover)
	button.action_mode = BaseButton.ACTION_MODE_BUTTON_PRESS  # un clic commencé pendant le verrou ne valide jamais au relâchement
	button.disabled = true
	button.pressed.connect(_pick.bind(index))

	var box := VBoxContainer.new()
	box.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 44)
	box.add_theme_constant_override("separation", 6)
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	button.add_child(box)

	var key_label := _label("[%d]" % (index + 1), 16, Color(1, 1, 1, 0.5))
	box.add_child(key_label)
	box.add_child(_label(str(info.get("label", rarity)).to_upper(), 16, color))
	var item_name := _label(str(item.get("name", "?")), 20, Color.WHITE)
	item_name.add_theme_font_override("font", UiTheme.display_font())
	box.add_child(item_name)
	var description := _label(str(item.get("description", "")), 16, Color(0.85, 0.85, 0.9))
	description.size_flags_vertical = Control.SIZE_EXPAND_FILL
	box.add_child(description)
	var block: Object = _player.get("stat_block")
	if block != null and item.has("stats"):
		for p: Dictionary in HudModel.item_preview(block, item, StatCatalog.apply_item, HudModel.stat_context(_player)):
			var col := Color(0.55, 1.0, 0.6) if p["better"] else Color(1.0, 0.5, 0.45)
			var change := "%s → %s" % [p["before"], p["after"]]
			if p["unchanged"]:
				col = Color(0.76, 0.76, 0.80)
				change = "%s · valeur inchangée" % p["after"]
			box.add_child(_label("%s\n%s" % [p["label"], change], 15, col))
	var owned := int((_player.get("inventory") as Dictionary).get(str(item.get("id", "")), 0))
	if owned > 0:
		box.add_child(_label("Possédé : x%d" % owned, 15, Color(0.6, 0.9, 1.0)))
	var fit_content := func() -> void:
		button.custom_minimum_size.y = maxf(430.0, box.get_combined_minimum_size().y + 88.0)
	box.minimum_size_changed.connect(fit_content, CONNECT_DEFERRED)
	fit_content.call_deferred()
	return button


func _label(text: String, size: int, color: Color) -> Label:
	var label := Label.new()
	label.text = text
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.custom_minimum_size = Vector2(192, 0)
	label.size.x = 192
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", color)
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return label
