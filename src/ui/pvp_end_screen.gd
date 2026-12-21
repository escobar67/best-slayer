extends Control
## Écran de fin PvP du Débordement (plan PvP lot 6 ; juge : « résultat par équipe », « écran de fin PvP ») : résultat
## du poste, raison (Fanal détruit, temps écoulé, égalité, mort subite, abandon), durée, puis les deux équipes côte à
## côte (la sienne d'abord). Par équipe : son Fanal en grand (libellé et jauge), Rancune dépensée, envois, boss
## communs. Par joueur : dégâts aux héros, héros mis à terre, K.O. subis, dégâts au Fanal, monstres tués ; la
## meilleure valeur de chaque colonne est en or clair (le chiffre reste lisible sans la couleur).
## Boutons « Rejouer » (focus par défaut), « Changer d'équipes », « Retour à l'accueil » (Échap / B), avec leurs
## pastilles de touches. Après un abandon, « Rejouer » n'est pas proposé.
## Affichage seulement : le texte vient de `pvp_end_model.gd`, la partie n'est touchée que par les trois signaux (le
## HUD relance l'arène, rouvre le salon ou retourne à l'accueil). Style v3 « fer forgé » (`pvp_menu_parts.gd`) : un
## voile sombre sur l'arène, pas d'illustration. Entrée : le son du résultat part, le titre monte en fondu, les
## panneaux suivent. Tailles, délais et sons : `hud.json > pvp_menus > end`.
## Même verrou que l'écran de fin solo (`hud.json > end_screen_lock*`) : un appui lancé en plein combat ne relance rien.
## Exemple : `var s := PvpEndScreen.new(); hud.add_child(s); s.show_result(PvpEndScreen.gather(director, server, roster))`

signal replay_requested
signal lobby_requested
signal menu_requested

const Model := preload("res://src/ui/pvp_end_model.gd")
const Parts := preload("res://src/ui/pvp_menu_parts.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
## Colonnes chiffrées d'un joueur et clé de leur en-tête (sur deux lignes).
const HEADERS := {"hero_damage": "pvp.end.col_hero_damage", "kos": "pvp.end.col_kos", "deaths": "pvp.end.col_deaths",
	"fanal_damage": "pvp.end.col_fanal_damage", "kills": "pvp.end.col_kills"}

var title_label: Label
var reason_label: Label
var time_label: Label
var replay_button: Button
var lobby_button: Button
var menu_button: Button
## Colonnes d'équipe, dans l'ordre affiché (lues par les tests).
var team_panels: Array = []

## Verrou (secondes) : durée minimale, calme exigé après le dernier appui, durée maximale (posés par le HUD).
var lock := 0.8
var lock_quiet := 0.35
var lock_max := 2.5
## Attente avant l'apparition (secondes réelles) : la chute du Fanal se voit d'abord.
var start_delay := 0.0
var unlocked := false
var answered := false

var _cfg: Dictionary = {}
var _shown_ms := -1
var _last_press_ms := -1
var _teams_box: HBoxContainer
var _actions: HBoxContainer
var _hints: HBoxContainer
var _content: Control
var _title_box: Control
var _result := "draw"
var _sound_played := false


## Relève le bilan sur la partie : `director` (debordement_director.gd), `server` (MatchServer), `roster` (liste de
## `MatchSettings.players`). Lecture seule. Si le mode n'a rien décidé (le serveur a clos la partie sans passer par
## le directeur), `server_result` (« won », « lost ») et `server_reason` donnent le titre et la raison : jamais
## « ÉGALITÉ » par défaut.
static func gather(director: Node, server: Node, roster: Array, server_result := "", server_reason := "") -> Dictionary:
	var stats: RefCounted = director.get("stats")
	var players: Array = []
	for e: Dictionary in roster:
		var slot := int(e.get("slot", 0))
		var id := str(e.get("hero_id", ""))
		var row := {"slot": slot, "hero_id": id, "name": str(Roster.data(id).get("name", id)),
			"is_local": bool(e.get("is_local", false)), "bot": bool(e.get("bot", false)),
			"kills": int((server.call("player_stats", slot) as Dictionary).get("kills", 0)) if is_instance_valid(server) else 0}
		if stats != null:
			row.merge(stats.call("player", slot))
		players.append(row)
	var teams := {}
	for team: String in Model.TEAMS:
		var t: Dictionary = stats.call("team", team) if stats != null else {}
		var f: Node = director.call("fanal", team)
		t["fanal"] = float(f.call("ratio")) if is_instance_valid(f) else 0.0
		if director.has_method("rounds_won"):
			# Manches de la Faille : manches gagnées, et comment (élimination, Braise, fin de prolongation)
			t["rounds"] = int(director.call("rounds_won", team))
			t["need"] = int((director.get("cfg") as Dictionary).get("rounds_to_win", 4))
			t.merge((director.get("round_wins") as Dictionary).get(team, {}), true)
		teams[team] = t
	var decided := bool(director.get("finished"))
	return Model.build(str(director.get("winner")), str(director.get("end_reason")) if decided else server_reason,
		bool(director.get("sudden")), str(director.call("local_team_now")), float(director.call("clock")), players, teams,
		"" if decided else (server_result if server_result != "" else "lost"))


func _ready() -> void:
	name = "PvpEndScreen"
	process_mode = Node.PROCESS_MODE_ALWAYS
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP
	_cfg = Parts.settings("end")
	_build()
	resized.connect(_fit)
	visible = false


func _num(key: String, fallback: float) -> float:
	return float(_cfg.get(key, fallback))


func _fit() -> void:
	if _content != null and visible:
		Parts.fit(_content, size)


func _build() -> void:
	var veil := ColorRect.new()
	veil.color = Color(Parts.IRON_DARK, _num("veil_alpha", 0.9))
	veil.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(veil)
	veil.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", int(_num("gap_px", 18)))
	center.add_child(col)
	_content = col
	# Le titre monte de quelques pixels pendant son fondu : posé dans une boîte de taille fixe
	_title_box = Control.new()
	_title_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	col.add_child(_title_box)
	title_label = Parts.label(_title_box, "", int(_num("title_px", 96)), Parts.INK, true)
	title_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	title_label.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	reason_label = Parts.label(col, "", int(_num("reason_px", 26)), Parts.INK)
	reason_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	time_label = Parts.label(col, "", int(_num("label_px", 18)), Parts.INK_DIM)
	time_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	Parts.rule(col)
	_teams_box = HBoxContainer.new()
	_teams_box.alignment = BoxContainer.ALIGNMENT_CENTER
	_teams_box.add_theme_constant_override("separation", int(_num("team_gap_px", 32)))
	col.add_child(_teams_box)
	_actions = HBoxContainer.new()
	_actions.alignment = BoxContainer.ALIGNMENT_CENTER
	_actions.add_theme_constant_override("separation", int(_num("gap_px", 18)))
	col.add_child(_actions)
	var size_b := Vector2(_num("button_w", 300), _num("button_h", 58))
	replay_button = Parts.button(tr("end.replay"), true, size_b)
	replay_button.pressed.connect(_request.bind("replay"))
	lobby_button = Parts.button(tr("pvp.end.lobby"), false, size_b)
	lobby_button.pressed.connect(_request.bind("lobby"))
	menu_button = Parts.button(tr("pvp.end.menu"), false, size_b)
	menu_button.pressed.connect(_request.bind("menu"))
	for b: Button in [replay_button, lobby_button, menu_button]:
		b.disabled = true   # verrou : levé par `_refresh`
		_actions.add_child(b)
	_hints = HBoxContainer.new()
	_hints.alignment = BoxContainer.ALIGNMENT_CENTER
	_hints.add_theme_constant_override("separation", int(_num("hint_gap_px", 36)))
	col.add_child(_hints)
	var px := int(_num("label_px", 18))
	Parts.key_hint(_hints, tr("end.pad_replay"), tr("end.key_replay"), tr("menu.hint_confirm"), px)
	Parts.key_hint(_hints, tr("end.pad_hub"), tr("end.key_hub"), tr("pvp.end.menu"), px)


## Boutons proposés, dans l'ordre ; le focus tourne de l'un à l'autre.
func _shown_buttons() -> Array[Button]:
	var out: Array[Button] = []
	for b: Button in [replay_button, lobby_button, menu_button]:
		if b.visible:
			out.append(b)
	return out


## Affiche le bilan `data` (`PvpEndModel.build`) ; les boutons répondent une fois le verrou levé.
func show_result(data: Dictionary) -> void:
	_result = str(data.get("result", "draw"))
	title_label.text = str(data.get("title", ""))
	title_label.add_theme_color_override("font_color",
		Parts.GOLD_LIGHT if _result == "won" else (Parts.RUST.lightened(0.25) if _result == "lost" else Parts.INK))
	_title_box.custom_minimum_size = title_label.get_combined_minimum_size()
	reason_label.text = str(data.get("reason", ""))
	time_label.text = str(data.get("time", ""))
	# Après un abandon, la partie n'est pas rejouable d'ici : salon ou accueil
	replay_button.visible = not (str(data.get("reason_id", "")) in ["abandon", "abandoned"])
	var row := _shown_buttons()
	for i in row.size():
		row[i].focus_neighbor_left = row[i].get_path_to(row[posmod(i - 1, row.size())])
		row[i].focus_neighbor_right = row[i].get_path_to(row[(i + 1) % row.size()])
	for c in _teams_box.get_children():
		c.queue_free()
	team_panels.clear()
	for team: Dictionary in data.get("teams", []):
		var panel := _team_panel(team)
		_teams_box.add_child(panel)
		team_panels.append(panel)
	visible = true
	modulate.a = 0.0
	_shown_ms = Time.get_ticks_msec()
	_sound_played = false
	unlocked = false
	answered = false
	_fit.call_deferred()


func _team_panel(team: Dictionary) -> Control:
	var won := bool(team.get("won", false))
	var panel := PanelContainer.new()
	panel.custom_minimum_size = Vector2(_num("panel_w", 720), 0)
	panel.add_theme_stylebox_override("panel", Parts.plate(Color(Parts.IRON, 0.94),
		Color(Parts.GOLD, 0.95 if won else 0.4), 2 if won else 1, 20))
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 8)
	panel.add_child(box)
	var head := HBoxContainer.new()
	box.add_child(head)
	var name_l := Parts.label(head, str(team.get("name", "")).to_upper(), int(_num("team_px", 26)),
		Parts.GOLD_LIGHT if won else Parts.INK, true)
	name_l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	if won:
		Parts.label(head, tr("pvp.end.winner_tag"), int(_num("label_px", 18)), Parts.GOLD_LIGHT)
	# Le Fanal décide du match : libellé en grand et jauge sur toute la largeur
	var ratio := float(team.get("fanal", 0.0))
	var fanal := Parts.label(box, Model.fanal_line(team), int(_num("fanal_px", 22)), Parts.INK)
	fanal.name = "FanalLabel"
	var gauge := Panel.new()
	gauge.name = "FanalGauge"
	gauge.custom_minimum_size = Vector2(0, _num("gauge_h", 8))
	gauge.mouse_filter = Control.MOUSE_FILTER_IGNORE
	# vide (0 %) : la jauge entière passe au rouille, lisible aussi par le libellé « 0 % »
	gauge.add_theme_stylebox_override("panel", Parts.plate(Color(Parts.RUST, 0.55) if ratio <= 0.0 else Parts.IRON_DARK,
		Color(Parts.GOLD, 0.3), 1))
	box.add_child(gauge)
	var fill := ColorRect.new()
	fill.name = "Fill"
	fill.color = Parts.GOLD
	fill.mouse_filter = Control.MOUSE_FILTER_IGNORE
	gauge.add_child(fill)
	fill.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	fill.anchor_right = clampf(ratio, 0.0, 1.0)
	fill.visible = ratio > 0.0
	Parts.label(box, Model.team_line(team), int(_num("label_px", 18)), Parts.INK_DIM)
	Parts.rule(box, 0.35)
	var grid := GridContainer.new()
	grid.name = "Players"
	var columns: Array = team.get("columns", Model.COLUMNS)
	grid.columns = 1 + columns.size()
	grid.add_theme_constant_override("h_separation", int(_num("col_gap_px", 10)))
	grid.add_theme_constant_override("v_separation", 8)
	box.add_child(grid)
	var small := int(_num("label_px", 18))
	var px := int(_num("row_px", 20))
	var head_player := Parts.label(grid, tr("pvp.end.col_player"), small, Parts.INK_DIM)
	head_player.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head_player.size_flags_vertical = Control.SIZE_SHRINK_END
	for col: String in columns:
		_right(Parts.label(grid, tr(str(HEADERS[col])), small, Parts.INK_DIM))
	for p: Dictionary in team.get("players", []):
		var color := Parts.INK if bool(p.get("is_local", false)) else Color(Parts.INK, 0.82)
		var cell := VBoxContainer.new()
		cell.add_theme_constant_override("separation", 0)
		cell.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		grid.add_child(cell)
		Parts.label(cell, str(p.get("name", "")), px, color)
		if str(p.get("who", "")) != "":
			Parts.label(cell, str(p.get("who", "")), small, Parts.INK_DIM)
		for col: String in columns:
			var best := (p.get("best", []) as Array).has(col)
			var value := Parts.label(grid, str(int(p.get(col, 0))), px, Parts.GOLD_LIGHT if best else color)
			value.name = "%s_%d" % [col, int(p.get("slot", 0))]
			value.set_meta("best", best)
			_right(value)
	return panel


func _right(l: Label) -> void:
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	l.vertical_alignment = VERTICAL_ALIGNMENT_BOTTOM
	l.custom_minimum_size = Vector2(_num("col_w", 84), 0)


## Secondes réelles depuis l'apparition (après `start_delay`) ; négatif pendant l'attente.
func age() -> float:
	return -INF if _shown_ms < 0 else float(Time.get_ticks_msec() - _shown_ms) / 1000.0 - start_delay


func since_press() -> float:
	return INF if _last_press_ms < 0 else float(Time.get_ticks_msec() - _last_press_ms) / 1000.0


func _process(_delta: float) -> void:
	if _shown_ms < 0:
		return
	_animate(age())
	if not unlocked:
		_refresh()


## Entrée au temps `t` (s) : son du résultat, titre qui monte en fondu, puis les panneaux et les boutons.
func _animate(t: float) -> void:
	modulate.a = 0.0 if t < 0.0 else 1.0
	if t < 0.0:
		return
	if not _sound_played:
		_sound_played = true
		var sound := str((_cfg.get("sounds", {}) as Dictionary).get(_result, ""))
		if sound != "":
			Audio.play(sound)
	var fade := _num("fade_s", 0.4)
	var k := 1.0 if fade <= 0.0 else clampf(t / fade, 0.0, 1.0)
	for c: CanvasItem in [title_label, reason_label, time_label]:
		c.modulate.a = k
	title_label.position.y = _num("title_rise_px", 12) * (1.0 - k)
	var late := 1.0 if fade <= 0.0 else clampf((t - _num("panels_delay_s", 0.25)) / fade, 0.0, 1.0)
	for c: CanvasItem in [_teams_box, _actions, _hints]:
		c.modulate.a = late


## Déverrouillage : boutons actifs, focus sur « Rejouer » (ou le premier bouton proposé).
func _refresh() -> void:
	if age() < 0.0 or not HudModel.end_buttons_unlocked(age(), since_press(), lock, lock_quiet, lock_max):
		return
	unlocked = true
	for b: Button in [replay_button, lobby_button, menu_button]:
		b.disabled = false
	_shown_buttons()[0].grab_focus()


## Pendant le verrou, chaque appui le prolonge (sans être absorbé).
func _input(event: InputEvent) -> void:
	var device: Variant = Parts.device_of(event)
	if device != null and visible:
		Parts.set_device(self, bool(device))
	if _shown_ms < 0 or unlocked or not event.is_pressed() or event.is_echo():
		return
	if event is InputEventKey or event is InputEventJoypadButton or event is InputEventMouseButton:
		_last_press_ms = Time.get_ticks_msec()


## Échap / B = Menu, une fois le verrou levé.
func _unhandled_input(event: InputEvent) -> void:
	if visible and unlocked and not answered and event.is_action_pressed("ui_cancel"):
		get_viewport().set_input_as_handled()
		_request("menu")


## Une seule demande par écran : « replay », « lobby » ou « menu ».
func _request(what: String) -> void:
	if not unlocked or answered:
		return
	answered = true
	match what:
		"replay": replay_requested.emit()
		"lobby": lobby_requested.emit()
		_: menu_requested.emit()
