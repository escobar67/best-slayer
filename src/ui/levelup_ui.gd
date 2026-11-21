extends CanvasLayer
## Écran d'amélioration (GDD Écran d'amélioration) : présente l'offre de 3 objets à chaque montée de niveau.
## Affichage seulement (ADR-0006) : le serveur de partie (`MatchServer`) tire l'offre, valide le choix et la relance ;
## l'écran envoie des DEMANDES et attend la confirmation (un seul envoi à la fois). La file, le titre « (1/2) »,
## la sélection et les textes viennent du modèle pur `levelup_model.gd`.
## Solo : ouverture immédiate et pause par `MatchServer.set_paused` (ADR-0011). Touches 1 / 2 / 3 (ou clic) pour
## choisir, R pour relancer (nombre limité par partie).

const UiTheme := preload("res://src/ui/ui_theme.gd")
const Fx := preload("res://src/core/fx.gd")
const GameData := preload("res://src/core/game_data.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const LevelupModel := preload("res://src/ui/levelup_model.gd")
const LevelupCard := preload("res://src/ui/levelup_card.gd")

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

## Héros local de CETTE arène (plan multijoueur E03a : en coop, le nœud `Player` n'est pas le seul héros), résolu
## à la préparation de l'écran ; repli sur le nœud `Player` voisin.
@onready var _player: Node = _resolve_local_player()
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
var _compare: Label
var _queue_label: Label
## Tests / préparation du multijoueur : force le comportement « offres en attente, sans pause »
var force_multiplayer := false
## Dernier état de verrou affiché (−1 inconnu, 0 libre, 1 verrouillé)
var _shown_locked := -1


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


func _resolve_local_player() -> Node:
	var hero := Feedback.local_hero_near(self)
	if is_instance_valid(hero):
		return hero
	return get_node_or_null("../Player")


func _connect_server() -> void:
	var srv := _server()
	if srv != null and not srv.is_connected("match_ended", _on_match_ended):
		srv.connect("match_ended", _on_match_ended)
	# Multijoueur : à la mort du héros, l'offre en attente s'ouvre d'elle-même (R1)
	if srv != null and not srv.is_connected("hero_died", _on_hero_died):
		srv.connect("hero_died", _on_hero_died)


func _on_hero_died(hero: Node3D) -> void:
	if hero == _player:
		_open_if_allowed.call_deferred()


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
	dim.color = Color(0.0, 0.0, 0.0, 0.72)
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
	_title.add_theme_font_size_override("font_size", 38)
	_title.add_theme_color_override("font_color", UiTheme.ACCENT)
	_title.add_theme_color_override("font_outline_color", Color.BLACK)
	column.add_child(_title)
	# File (R7) : compteur des offres qui suivent celle-ci
	_queue_label = Label.new()
	_queue_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_queue_label.add_theme_font_size_override("font_size", 14)
	_queue_label.add_theme_color_override("font_color", UiTheme.GOLD)
	column.add_child(_queue_label)
	_cards = HBoxContainer.new()
	_cards.add_theme_constant_override("separation", 22)
	_cards.alignment = BoxContainer.ALIGNMENT_CENTER
	column.add_child(_cards)
	# Comparaison (R8) : stats du héros qui changent avec la carte survolée / sélectionnée
	_compare = Label.new()
	_compare.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_compare.add_theme_font_size_override("font_size", 14)
	_compare.add_theme_color_override("font_color", UiTheme.TEXT)
	_compare.custom_minimum_size = Vector2(0, 24)
	column.add_child(_compare)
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


## Action qui ouvre une offre en attente (multijoueur) : `open_offer` si elle existe dans l'InputMap, sinon la touche du
## tableau de bord (`sheet`, Tab / Retour) — GDD Open Question 1 : Tab ouvre l'offre s'il y en a une, sinon le tableau.
static func open_action() -> StringName:
	return &"open_offer" if InputMap.has_action(&"open_offer") else &"sheet"


func _input(event: InputEvent) -> void:
	if not _open:
		if model.pending_count() > 0 and InputMap.has_action(open_action()) \
				and event.is_action_pressed(open_action(), false, true):
			_open_next()
			get_viewport().set_input_as_handled()
		return
	# Multijoueur : Échap remet l'offre en attente (pas de refus : elle reste due, R6)
	if not _solo() and event.is_action_pressed("ui_cancel", false, true):
		shelve()
		get_viewport().set_input_as_handled()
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
	# Navigation clavier / manette (R9) : gauche/droite déplace la sélection, valider choisit la carte sélectionnée
	if event.is_action_pressed("ui_left", false, true) or event.is_action_pressed("ui_right", false, true):
		_select(model.move_selection(-1 if event.is_action_pressed("ui_left", false, true) else 1))
		get_viewport().set_input_as_handled()
		return
	if event.is_action_pressed("ui_accept", false, true):
		_pick(model.selected)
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
	var changed := int(locked) != _shown_locked
	_shown_locked = int(locked)
	for c in _cards.get_children():
		var b := c as Button
		if b != null:
			b.disabled = locked
			if changed:  # seulement au changement ; l'animation d'apparition en cours est relancée vers la nouvelle opacité
				var tw: Tween = b.get_meta("fade") if b.has_meta("fade") else null
				if tw != null and tw.is_valid() and tw.is_running():
					tw.kill()
					b.create_tween().tween_property(b, "modulate:a", _card_alpha(), 0.1)
				else:
					b.modulate.a = _card_alpha()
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
	if force_multiplayer:
		return false
	var srv := _server()
	return srv == null or bool(srv.call("is_solo"))


func _hero_dead() -> bool:
	return _player != null and bool(_player.get("_dead"))


func _open_if_allowed() -> void:
	if _open:
		_refresh_header()  # « (1/2) » dès qu'une seconde offre arrive pendant la première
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
	if bool(srv.call("is_over")):
		# Partie finie : une offre mettrait le jeu en pause, recouvrirait l'écran de fin et reprendrait la souris.
		model.clear()
		return
	var entry := model.open_next(Time.get_ticks_msec())
	if entry.is_empty():
		return
	if not model.has_items():  # une offre remise en attente garde ses cartes ; sinon le serveur la tire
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
	_refresh_header()
	_opened_ms = Time.get_ticks_msec()
	_last_press_ms = _opened_ms
	_is_unlocked = false
	_shown_locked = 1
	_show_cards()
	_prof("cartes")
	_root.visible = true
	_root.modulate.a = 0.0
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.15)
	Audio.play("offer_open")


## Titre « NIVEAU 7 !  (1/2) » et compteur des offres qui suivent (R7) ; rappel « Échap : plus tard » en multijoueur.
func _refresh_header() -> void:
	_title.text = model.title()
	var waiting := model.pending_count()
	var parts: Array[String] = []
	if waiting > 0:
		parts.append("Offres en attente : %d" % waiting)
	if not _solo():
		parts.append("Échap : plus tard")
	_queue_label.text = "   ·   ".join(parts)


## Multijoueur : referme l'écran sans choisir ; l'offre reste en attente avec les mêmes cartes (R6).
func shelve() -> void:
	if not _open or _solo() or not model.shelve_current():
		return
	_close()


func _server() -> Node:
	return get_parent().get_node_or_null("MatchServer") if get_parent() else null


## Le délai de réapparition est gelé tant qu'une offre est ouverte (Gestion de partie F2).
func _set_offer_open(value: bool) -> void:
	var server := _server()
	if server:
		server.set("offer_open", value)


func _show_cards() -> void:
	for child in _cards.get_children():
		_cards.remove_child(child)
		child.queue_free()
	var items: Array = _choices
	for i in items.size():
		var card := _make_card(items[i], i)
		_cards.add_child(card)
		# Apparition : les cartes arrivent l'une après l'autre (0,15 s chacune, GDD Tuning Knobs)
		card.modulate.a = 0.0
		var tw := card.create_tween()
		tw.tween_interval(0.05 * float(i))
		tw.tween_property(card, "modulate:a", _card_alpha(), 0.15)
		card.set_meta("fade", tw)
	_select(clampi(model.selected, 0, maxi(items.size() - 1, 0)))
	_reroll_button.text = "Relancer [R / Y]  —  %d restante%s" % [rerolls_left, "s" if rerolls_left > 1 else ""]
	_reroll_button.disabled = rerolls_left <= 0
	# Éclat de rareté : la meilleure carte « sonne » (épique et au-dessus)
	var best := LevelupModel.best_rarity_rank(items)
	if best >= 3:
		Audio.play("rarity_flash_high" if best >= 4 else "rarity_flash")


## Opacité des cartes : grisées tant que le verrou anti-clic ou une demande est en cours.
func _card_alpha() -> float:
	return 0.45 if _shown_locked != 0 else 1.0


## Sélection clavier / manette : met la carte en avant (focus) et affiche sa comparaison.
func _select(index: int) -> void:
	model.selected = index
	if index < _cards.get_child_count():
		var card := _cards.get_child(index) as Control
		if card.is_inside_tree():
			card.grab_focus()
	_show_compare(index)


func _on_card_focused(index: int) -> void:
	if model.selected != index:
		model.selected = index
		Audio.play("card_hover")
	_show_compare(index)


func _on_card_hovered(index: int) -> void:
	if _cards.get_child_count() > index and model.selected != index:
		(_cards.get_child(index) as Control).grab_focus()


## Comparaison (R8) : les stats du héros qui changent si l'on prend la carte `index`.
func _show_compare(index: int) -> void:
	var items: Array = _choices
	if index >= items.size():
		_compare.text = ""
		return
	var lines: Array[String] = []
	for p: Dictionary in LevelupCard.preview_lines(_player, items[index]):
		lines.append(str(p["text"]))
	var name_text := str((items[index] as Dictionary).get("name", ""))
	_compare.text = "%s — %s" % [name_text, "   ·   ".join(lines)] if not lines.is_empty() else name_text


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
	var card := LevelupCard.build(item, index, _player, _pick)
	card.focus_entered.connect(_on_card_focused.bind(index))
	card.mouse_entered.connect(_on_card_hovered.bind(index))
	return card
