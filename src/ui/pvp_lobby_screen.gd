extends Control
## Salon 2v2 local du Débordement (plan PvP lot 6), ouvert depuis l'accueil : deux équipes de deux emplacements, un
## héros par emplacement (le joueur, son allié bot, deux adversaires bots ; un bot peut rester « aléatoire »),
## « Lancer » et « Retour ».
## Clavier et manette : haut / bas passent d'un emplacement au suivant puis aux boutons, gauche / droite changent le
## héros de l'emplacement (ce que dessinent les chevrons), « valider » sur une carte descend sur « Lancer », Start
## lance, Échap / B revient. Souris : chevrons, ou clic sur la carte (héros suivant). Le focus s'ouvre sur « Lancer » :
## les choix par défaut sont jouables tels quels.
## Le salon n'écrit rien dans la partie : il émet `launch_requested(players, choices)` (`players` au format de
## `MatchSettings.players`, bots « aléatoires » déjà tirés d'après `roll_seed` ; `choices` = choix bruts, « random »
## compris, pour rouvrir le salon tel quel) ; l'accueil lance l'arène.
## Règles pures : `pvp_lobby_model.gd`. Tailles : `hud.json > pvp_menus > lobby`. Cartes : `hero_card.gd`, variante
## « fer forgé ».
## Exemple : `var lobby := PvpLobbyScreen.new(); add_child(lobby); lobby.open("fantassin", ["fantassin", "breche"])`

signal launch_requested(players: Array, choices: Dictionary)
signal closed

const Model := preload("res://src/ui/pvp_lobby_model.gd")
const Parts := preload("res://src/ui/pvp_menu_parts.gd")
const HeroCard := preload("res://src/ui/hero_card.gd")
const HeroPortraits := preload("res://src/ui/hero_portraits.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

## Choix courants : {emplacement: id de héros ou `Model.RANDOM`}. Posés avant `open` pour rouvrir le salon tel quel.
var choices: Dictionary = {}
## Héros que le joueur local peut prendre (débloqués) ; vide = tous.
var playable: Array = []
## Graine du tirage des bots « aléatoires » (héros seulement, pas la partie) ; 0 = tirée à l'ouverture du salon.
var roll_seed := 0
## Cartes par emplacement et boutons (lus par les tests).
var cards := {}
var launch_button: Button
var back_button: Button

var _cfg: Dictionary = {}
var _content: Control
var _order: Array = []


func _ready() -> void:
	name = "PvpLobby"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP
	_cfg = Parts.settings("lobby")
	_build()
	resized.connect(_fit)
	visible = false


## Ouvre le salon. Sans choix déjà posés : `local_hero` pour le joueur, bots « aléatoires ». Le héros du joueur n'est
## remplacé que s'il n'est plus jouable (`p_playable` = héros débloqués).
func open(local_hero: String, p_playable: Array = []) -> void:
	playable = p_playable.duplicate() if not p_playable.is_empty() else Roster.IDS.duplicate()
	if choices.is_empty():
		choices = Model.defaults(local_hero)
	for slot: int in Model.SLOTS:
		if not choices.has(slot):
			choices[slot] = Model.RANDOM if slot != Model.LOCAL_SLOT else local_hero
	if not playable.has(str(choices[Model.LOCAL_SLOT])):
		choices[Model.LOCAL_SLOT] = local_hero if playable.has(local_hero) else str(playable[0])
	if roll_seed == 0:
		roll_seed = int(Time.get_unix_time_from_system()) & 0x7fffffff
	launch_button.disabled = false
	_refresh()
	visible = true
	_fit.call_deferred()
	launch_button.grab_focus.call_deferred()


## Change le héros de l'emplacement `slot` (suivant : 1, précédent : −1).
func cycle(slot: int, step: int) -> void:
	choices = Model.cycle(choices, slot, step, Roster.IDS, playable)
	Audio.play("menu_mode_pick")
	_refresh()


## Liste des joueurs que « Lancer » enverrait maintenant.
func players() -> Array:
	return Model.resolve(choices, roll_seed, Roster.IDS)


## Une seule demande : le bouton se désactive (un double appui ne lance pas deux fois) ; `open` le réarme.
func _launch() -> void:
	if launch_button.disabled:
		return
	launch_button.disabled = true
	launch_requested.emit(players(), choices.duplicate())


func _close() -> void:
	visible = false
	closed.emit()


## Emplacement dont la carte a le focus, 0 sinon.
func focused_slot() -> int:
	for slot: int in cards:
		if (cards[slot] as Control).has_focus():
			return slot
	return 0


## Sur une carte : gauche / droite = héros précédent / suivant, « valider » = aller sur « Lancer ». Start = lancer.
func _input(event: InputEvent) -> void:
	if not visible:
		return
	var device: Variant = Parts.device_of(event)
	if device != null:
		Parts.set_device(self, bool(device))
	if event is InputEventJoypadButton and event.is_pressed() \
			and (event as InputEventJoypadButton).button_index == JOY_BUTTON_START:
		get_viewport().set_input_as_handled()
		_launch()
		return
	var slot := focused_slot()
	if slot == 0:
		return
	if event.is_action_pressed("ui_left", true):
		get_viewport().set_input_as_handled()
		cycle(slot, -1)
	elif event.is_action_pressed("ui_right", true):
		get_viewport().set_input_as_handled()
		cycle(slot, 1)
	elif event.is_action_pressed("ui_accept"):
		get_viewport().set_input_as_handled()
		launch_button.grab_focus()


func _unhandled_input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		get_viewport().set_input_as_handled()
		_close()


func _num(key: String, fallback: float) -> float:
	return float(_cfg.get(key, fallback))


func _fit() -> void:
	if _content != null and visible:
		Parts.fit(_content, size)


func _build() -> void:
	var veil := ColorRect.new()
	veil.color = Color(Parts.IRON_DARK, _num("veil_alpha", 0.86))
	veil.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(veil)
	veil.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", int(_num("gap_px", 22)))
	center.add_child(col)
	_content = col
	var title := Parts.label(col, tr("pvp.lobby.title"), int(_num("title_px", 52)), Parts.INK, true)
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	var sub := Parts.label(col, tr("pvp.lobby.subtitle"), int(_num("rule_px", 22)), Parts.INK)
	sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	Parts.rule(col)
	var teams := HBoxContainer.new()
	teams.add_theme_constant_override("separation", int(_num("team_gap_px", 40)))
	col.add_child(teams)
	teams.add_child(_team_panel("rouge", tr("pvp.team.mine")))
	teams.add_child(_team_panel("bleu", tr("pvp.team.theirs")))
	var actions := HBoxContainer.new()
	actions.alignment = BoxContainer.ALIGNMENT_CENTER
	actions.add_theme_constant_override("separation", int(_num("gap_px", 22)))
	col.add_child(actions)
	var size_b := Vector2(_num("button_w", 300), _num("button_h", 58))
	launch_button = Parts.button(tr("pvp.lobby.launch"), true, size_b)
	launch_button.name = "LaunchButton"
	launch_button.pressed.connect(_launch)
	actions.add_child(launch_button)
	back_button = Parts.button(tr("menu.back"), false, size_b)
	back_button.name = "BackButton"
	back_button.pressed.connect(_close)
	actions.add_child(back_button)
	var hints := HBoxContainer.new()
	hints.name = "Hints"
	hints.alignment = BoxContainer.ALIGNMENT_CENTER
	hints.add_theme_constant_override("separation", int(_num("hint_gap_px", 36)))
	col.add_child(hints)
	var px := int(_num("label_px", 18))
	Parts.key_hint(hints, tr("pvp.hint.pad_sides"), tr("pvp.hint.key_sides"), tr("pvp.lobby.hint_hero"), px)
	Parts.key_hint(hints, tr("pvp.hint.pad_start"), tr("end.key_replay"), tr("pvp.lobby.launch"), px)
	Parts.key_hint(hints, tr("end.pad_hub"), tr("end.key_hub"), tr("menu.back"), px)
	_wire_focus()


func _team_panel(team: String, title: String) -> Control:
	var panel := PanelContainer.new()
	panel.name = "Team_" + team
	panel.add_theme_stylebox_override("panel", Parts.plate(Color(Parts.IRON, 0.92), Color(Parts.GOLD, 0.55), 1, 20))
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 10)
	panel.add_child(box)
	Parts.label(box, title.to_upper(), int(_num("team_px", 26)), Parts.GOLD_LIGHT, true)
	Parts.rule(box, 0.35)
	for slot: int in Model.team_slots(team):
		var who := Parts.label(box, tr(Model.slot_label_key(slot)), int(_num("label_px", 18)), Parts.INK_DIM)
		who.name = "Who%d" % slot
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		box.add_child(row)
		row.add_child(_chevron("‹", slot, -1))
		var card: Button = HeroCard.new()
		card.name = "Slot%d" % slot
		card.set("forged", true)
		card.toggle_mode = false
		card.custom_minimum_size = Vector2(_num("card_w", 440), _num("card_h", 100))
		card.pressed.connect(cycle.bind(slot, 1))
		row.add_child(card)
		cards[slot] = card
		row.add_child(_chevron("›", slot, 1))
	return panel


## Chevron de souris (hors du parcours clavier / manette : gauche / droite sur la carte font la même chose).
func _chevron(text: String, slot: int, step: int) -> Button:
	var b := Parts.button(text, false, Vector2(_num("chevron_w", 40), _num("card_h", 100)), 26)
	b.focus_mode = Control.FOCUS_NONE
	b.pressed.connect(cycle.bind(slot, step))
	return b


## Parcours du focus, de haut en bas : mes deux emplacements, les deux adverses, puis « Lancer » et « Retour » côte à
## côte. Gauche / droite ne changent jamais d'emplacement (ils changent le héros).
func _wire_focus() -> void:
	_order = [cards[1], cards[3], cards[2], cards[4]]
	for i in _order.size():
		var card: Button = _order[i]
		var up: Control = _order[i - 1] if i > 0 else launch_button
		var down: Control = _order[i + 1] if i < _order.size() - 1 else launch_button
		card.focus_neighbor_top = card.get_path_to(up)
		card.focus_neighbor_bottom = card.get_path_to(down)
		card.focus_neighbor_left = card.get_path_to(card)
		card.focus_neighbor_right = card.get_path_to(card)
		card.focus_previous = card.get_path_to(up)
		card.focus_next = card.get_path_to(down)
	for b: Button in [launch_button, back_button]:
		var other: Button = back_button if b == launch_button else launch_button
		b.focus_neighbor_top = b.get_path_to(_order[_order.size() - 1])
		b.focus_neighbor_bottom = b.get_path_to(_order[0])
		b.focus_neighbor_left = b.get_path_to(other)
		b.focus_neighbor_right = b.get_path_to(other)


func _refresh() -> void:
	var busts: Array = []
	for id: String in Roster.IDS:
		busts.append(HeroPortraits.bust(id))
	for slot: int in cards:
		var id := str(choices.get(slot, Model.RANDOM))
		var card: Button = cards[slot]
		if id == Model.RANDOM:
			card.set("minis", busts)
			card.call("setup", id, tr("pvp.lobby.random"), tr("pvp.lobby.random_role"), null, Parts.INK_DIM)
		else:
			var data := Roster.data(id)
			card.set("minis", [])
			card.call("setup", id, str(data.get("name", id)), str(data.get("role", "")), HeroPortraits.bust(id), Roster.COLORS[id])
