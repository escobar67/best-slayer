extends CanvasLayer
## Écran d'amélioration (GDD Écran d'amélioration) : présente l'offre de 3 objets à chaque montée de niveau.
## Affichage seulement (ADR-0006) : le serveur de partie (`MatchServer`) tire l'offre, valide le choix et la relance ;
## l'écran envoie des DEMANDES et attend la confirmation (un seul envoi à la fois). La file, le titre « (1/2) »,
## la sélection et les textes viennent du modèle pur `levelup_model.gd`.
## Solo : ouverture immédiate et pause par `MatchServer.set_paused` (ADR-0011). Touches 1 / 2 / 3 (ou clic) pour
## choisir, R pour relancer (nombre limité par partie).

const UiTheme := preload("res://src/ui/ui_theme.gd")
const Fx := preload("res://src/core/fx.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const GameData := preload("res://src/core/game_data.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const LevelupModel := preload("res://src/ui/levelup_model.gd")

## Emplacement du joueur local (solo : 1)
const SLOT := 1
## Mesures de temps de l'écran dans la console (diagnostic du gel à l'ouverture, désactivé par défaut)
const PROFILE := false

## Verrou anti-clic (GDD Écran d'amélioration R4) : au moins LOCK_MIN s, puis tant que le joueur clique encore
## (il faut LOCK_QUIET s sans appui), au plus LOCK_MAX s. Valeurs dans progression.json (offer_lock_*).
var LOCK_MIN := 0.5
var LOCK_QUIET := 0.35
var LOCK_MAX := 1.5

## Relances restantes : lues dans le MatchServer (autorité), jamais décomptées ici
var rerolls_left: int:
	get:
		var srv := _server()
		return srv.rerolls_left() if srv else 0

## État de l'écran (file, offre courante, demande en vol, sélection)
var model := LevelupModel.new()

## Compatibilité (tests, autres écrans) : offre de boss affichée et objets de l'offre courante
var _boss_offer: bool:
	get:
		return model.is_open() and str(model.current.get("kind", "")) == LevelupModel.KIND_BOSS
var _choices: Array:
	get:
		return model.current.get("items", []) if model.is_open() else []
var _open: bool:
	get:
		return model.is_open()

@onready var _player: Node = $"../Player"
var _paused_by_me := false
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
	LOCK_MIN = float(progression.get("offer_lock_min", LOCK_MIN))
	LOCK_QUIET = float(progression.get("offer_lock_quiet", LOCK_QUIET))
	LOCK_MAX = float(progression.get("offer_lock_max", LOCK_MAX))
	_build_ui()
	_root.visible = false
	if _player:
		_player.connect("leveled_up", _on_leveled_up)
		_prewarm.call_deferred()
	_connect_server.call_deferred()


func _connect_server() -> void:
	var srv := _server()
	if srv != null and not srv.is_connected("match_ended", _on_match_ended):
		srv.connect("match_ended", _on_match_ended)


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
		_reroll()
		get_viewport().set_input_as_handled()
		return
	var key := event as InputEventKey
	if key == null or not key.pressed or key.echo:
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


## Affichage du verrou et de la demande en vol : cartes grisées et non cliquables tant que c'est verrouillé.
func _process(_delta: float) -> void:
	if not _open:
		return
	var locked := not _unlocked() or model.pending_request != ""
	for c in _cards.get_children():
		var b := c as Button
		if b != null:
			b.disabled = locked
			b.modulate.a = 0.45 if locked else 1.0
	_reroll_button.disabled = locked or rerolls_left <= 0
	_hint.text = "Arrête de cliquer pour choisir…" if not _unlocked() else HINT_TEXT


var _prof_t := 0

func _prof(label: String) -> void:
	if not PROFILE:
		return
	var now := Time.get_ticks_usec()
	print("[LVLUP] %-24s +%.1f ms" % [label, float(now - _prof_t) / 1000.0])
	_prof_t = now


# --- File d'offres et ouverture ---------------------------------------------------------------

func _on_leveled_up(level: int) -> void:
	_prof_t = Time.get_ticks_usec()
	model.enqueue(LevelupModel.KIND_LEVEL, level)
	_open_if_allowed()


## Récompense d'un boss de mi-parcours : une offre dont toutes les cartes sont au moins épiques.
func open_boss_offer() -> void:
	model.enqueue(LevelupModel.KIND_BOSS)
	_open_if_allowed()


## Offres en attente (HUD) : celles qui ne sont pas affichées.
func pending_count() -> int:
	return 0 if _open else model.pending_count()


func _solo() -> bool:
	var srv := _server()
	return srv == null or bool(srv.call("is_solo"))


func _hero_dead() -> bool:
	return _player != null and bool(_player.get("_dead"))


func _open_if_allowed() -> void:
	if _open:
		_title.text = model.title()  # « (1/2) » dès qu'une seconde offre arrive pendant la première
		return
	if model.pending_count() <= 0:
		return
	if LevelupModel.should_auto_open(_solo(), _hero_dead()):
		_open_next()


func _open_next() -> void:
	var srv := _server()
	if srv == null:
		push_warning("Écran d'amélioration : aucun MatchServer, offre ignorée")
		model.clear()
		return
	var entry := model.open_next(Time.get_ticks_msec())
	if entry.is_empty():
		return
	var offer: Dictionary = srv.call("open_offer", SLOT, str(entry["kind"]) == LevelupModel.KIND_BOSS)
	if int(offer.get("id", -1)) < 0:
		model.clear()
		return
	model.set_items(int(offer["id"]), offer["items"])
	_prof("open_offer (serveur)")
	_set_offer_open(true)
	if LevelupModel.should_pause(_solo()) and not get_tree().paused:
		srv.call("set_paused", true)
		_paused_by_me = get_tree().paused
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_title.text = model.title()
	_opened_ms = Time.get_ticks_msec()
	_last_press_ms = _opened_ms
	_is_unlocked = false
	_show_cards()
	_prof("cartes")
	_root.visible = true
	_root.modulate.a = 0.0
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.15)


func _server() -> Node:
	return get_parent().get_node_or_null("MatchServer") if get_parent() else null


## Le délai de réapparition est gelé tant qu'une offre est ouverte (Gestion de partie F2).
func _set_offer_open(value: bool) -> void:
	var server := _server()
	if server:
		server.set("offer_open", value)


func _show_cards() -> void:
	for child in _cards.get_children():
		child.queue_free()
	var items: Array = _choices
	for i in items.size():
		_cards.add_child(_make_card(items[i], i))
	if _cards.get_child_count() > 0:
		(_cards.get_child(0) as Control).call_deferred("grab_focus")  # navigation manette
	_reroll_button.text = "Relancer [R]  —  %d restante%s" % [rerolls_left, "s" if rerolls_left > 1 else ""]
	_reroll_button.disabled = rerolls_left <= 0


# --- Demandes au serveur (R10) ----------------------------------------------------------------

func _reroll() -> void:
	if not _open or not _unlocked() or not model.begin_request("reroll", Time.get_ticks_msec()):
		return
	var answer: Dictionary = _server().call("request_reroll", SLOT, int(model.current["id"]))
	model.end_request(Time.get_ticks_msec())
	if not bool(answer.get("ok", false)):
		return
	model.set_items(int(model.current["id"]), answer["items"])
	_show_cards()


func _pick(index: int) -> void:
	if not _open or index >= _choices.size() or not _unlocked():
		return
	if not model.begin_request("choice", Time.get_ticks_msec()):
		return  # une demande attend déjà sa confirmation : le second envoi est bloqué
	var answer: Dictionary = _server().call("request_offer_choice", SLOT, int(model.current["id"]), index)
	model.end_request(Time.get_ticks_msec())
	if not bool(answer.get("ok", false)):
		return
	Audio.play("card_pick")
	var more := model.close_current(Time.get_ticks_msec())
	if more and LevelupModel.should_auto_open(_solo(), _hero_dead()):
		_open_next()
		return
	_close()


func _close() -> void:
	_set_offer_open(false)
	_root.visible = false
	if _paused_by_me:
		var srv := _server()
		if srv != null:
			srv.call("set_paused", false)
		else:
			get_tree().paused = false
	_paused_by_me = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


## Fin de partie pendant une offre : l'écran se ferme sans appliquer de choix (Edge Cases).
func _on_match_ended(_outcome: int, _result: String, _reason: String) -> void:
	var was_open := _open
	model.clear()
	if was_open:
		_set_offer_open(false)
		_root.visible = false
		_paused_by_me = false
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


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
