extends Node3D
## Hub 3D (GDD Menus & hub) : atelier fermé d'environ 30 × 20 m, même héros et mêmes contrôles qu'en partie, aucun dégât subi.
## Stations : Porte de l'Arène (mode, graine, lancer), Vestiaire (choix du héros), Tableau des records, mannequin.
## Géométrie construite en code (blocs provisoires — habillage = direction artistique).

const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const PlayerScene := preload("res://src/gameplay/player/player.tscn")
const Station := preload("res://src/levels/hub/hub_station.gd")
const Dummy := preload("res://src/levels/hub/training_dummy.gd")
const HubDecor := preload("res://src/levels/hub/hub_decor.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const LoadingScreen := preload("res://src/ui/loading_screen.gd")
const OptionsMenu := preload("res://src/ui/options_menu.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const Fx := preload("res://src/core/fx.gd")
const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")
const MetaModel := preload("res://src/core/meta_model.gd")
const MetaHubSection := preload("res://src/ui/meta_hub_section.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const ARENA := "res://src/levels/arena/arena.tscn"
const MapCatalog := preload("res://src/core/map_catalog.gd")
const NetSession := preload("res://src/net/net_session.gd")

const SIZE := Vector2(30.0, 20.0)
const COMBO_GOALS := {
	"finisher": "Toucher avec un finisher",
	"dash": "Toucher avec la reprise après une percée",
	"plunge": "Toucher avec le finisher après une plongée",
	"return_cut": "Toucher avec une tranche chargée au rappel",
	"return_dash": "Toucher avec une percée chargée au rappel",
	"lame_montante": "goal.lame_montante",
	"estoc_charge": "goal.estoc_charge",
	"moulinet": "goal.moulinet",
}
const ROSTER_GOALS := {
	"breche": {"finisher": "Toucher avec un finisher", "remparts_charges": "Bloquer l’onde puis toucher au lancer", "citadelle": "Toucher avec la Citadelle de Faille",
		"faille_ligne": "goal.faille_ligne", "poussee": "goal.poussee"},
	"severe": {"braise": "Toucher avec le Sceau de braise", "detonation_braise": "Faire détoner le sceau avec un finisher", "couronne": "Toucher avec la Couronne ardente",
		"eventail": "goal.eventail", "envol_braise": "goal.envol_braise"},
	"demain_9": {"retour_marque": "Revenir en frappant une cible marquée", "appui": "Toucher avec un appui de l’ultime", "echo": "Toucher avec un écho retardé",
		"pique": "goal.pique", "elan": "goal.elan", "talon_echo": "goal.talon_echo"},
}

var player: CharacterBody3D
var _ui: CanvasLayer
var _panels: Dictionary = {}
var _seed_edit: LineEdit
var _seed_error: Label
var _resume_button: Button
var _open_panel := ""
var _options_menu: VBoxContainer
var _combo_cue: Label
var _combo_cue_tween: Tween
var _training_card: PanelContainer
var _training_text: Label
var _completed_combos: Dictionary = {}
var _dummy: Node3D
var _practice_next := 0.0
var _practice_windup := 0.0


func _ready() -> void:
	Rng.begin_match(20261108)   # le Rng de présentation du hub (mannequin : critiques) ; sans effet sur une vraie partie
	get_tree().paused = false
	_build_world()
	_spawn_player()
	_build_stations()
	_build_ui()
	# Échap doit fermer un panneau même quand l'arbre est en pause (un panneau ouvert met le jeu en pause et ce nœud,
	# en traitement hérité, ne reçoit alors plus `_input`) : un capteur toujours actif s'en charge.
	var catcher := EscapeCatcher.new()
	catcher.name = "EscapeCatcher"
	catcher.on_cancel = _on_cancel
	add_child(catcher)


## Parvis des Astres (refonte du 2026-11-15, référence `design/art/PNG/hub_concept.png`) : décor de nuit construit
## par `hub_decor.gd` avec le kit de la Cour des Astres Morts. L'aire de jeu ne change pas (30 × 20 m, murs de
## collision invisibles) : stations, mannequin et héros gardent leurs positions.
func _build_world() -> void:
	var we := WorldEnvironment.new()
	we.environment = HubDecor.night_environment()
	add_child(we)
	var moon := DirectionalLight3D.new()
	moon.name = "Lune"
	# clair de lune froid venu du sud-est, comme dans l'arène : le héros vu de dos est éclairé, ombres vers le portail
	moon.light_color = Color(0.8, 0.83, 0.92)
	moon.light_energy = 1.0
	moon.shadow_enabled = true
	moon.rotation_degrees = Vector3(-60.0, 25.0, 0.0)
	moon.directional_shadow_max_distance = 45.0
	add_child(moon)
	var decor := HubDecor.new()
	decor.name = "Decor"
	decor.build_hub()
	add_child(decor)
	_collider(Vector3(SIZE.x + 10.0, 1.0, SIZE.y + 10.0), Vector3(0, -0.5, 0))
	var h := 4.0
	for side in [-1, 1]:
		_collider(Vector3(SIZE.x + 1.0, h, 1.0), Vector3(0, h * 0.5, side * (SIZE.y * 0.5 + 0.5)))
		_collider(Vector3(1.0, h, SIZE.y), Vector3(side * (SIZE.x * 0.5 + 0.5), h * 0.5, 0))


## Corps de collision sans maillage (sol et murs de l'aire de jeu ; le décor les habille).
func _collider(size: Vector3, pos: Vector3) -> void:
	var body := StaticBody3D.new()
	body.position = pos
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	cs.shape = shape
	body.add_child(cs)
	add_child(body)


func _spawn_player() -> void:
	MatchSettings.hero = MetaModel.allowed_hero(MatchSettings.hero, ProfileService.profile.get("unlocks", []), GameData.get_domain("meta"))
	player = PlayerScene.instantiate()
	player.set("hub_mode", true)
	player.set("use_roster_selection", true)
	player.position = Vector3(0, 0.5, 6.0)
	add_child(player)


func _build_stations() -> void:
	_station("arena_door", "PORTE DE L'ARÈNE", Vector3(0, 0, -8.0), Color(1.0, 0.4, 0.2))
	_station("wardrobe", "VESTIAIRE",Vector3(-11.0, 0, 3.0), Color(0.4, 0.8, 1.0))
	_station("records", "TABLEAU DES RECORDS", Vector3(11.0, 0, 3.0), Color(1.0, 0.85, 0.3))
	_station("options", "ÉTABLI (OPTIONS)", Vector3(11.0, 0, -6.0), Color(0.6, 1.0, 0.6))
	var hero_id := str(player.get("hero_id"))
	_station("combos", "GUIDE DU FANTASSIN" if hero_id == "fantassin" else "GUIDE DE COMBAT",
			Vector3(-11.5, 0, -7.8), Roster.COLORS[hero_id])
	var dummy := Dummy.new()
	dummy.position = Vector3(-9.0, 0.0, -5.0)
	dummy.struck.connect(_record_training_hit)
	add_child(dummy)
	_dummy = dummy


func _station(id: String, title: String, pos: Vector3, color: Color) -> void:
	var s := Station.new()
	s.station_id = id
	s.title = title
	s.color = color
	s.show_post = false   # le décor pose le meuble de la station (portail, armoire, stèle, établi, lutrin)
	s.position = pos
	s.used.connect(_on_station_used)
	add_child(s)


# --- Interface ---------------------------------------------------------------------

func _build_ui() -> void:
	_ui = CanvasLayer.new()
	_ui.process_mode = Node.PROCESS_MODE_ALWAYS
	_ui.layer = 15
	add_child(_ui)
	_panels["arena_door"] = _make_door_panel()
	_panels["wardrobe"] = _make_locker_panel()
	_panels["records"] = _make_records_panel()
	_panels["mastery"] = _make_mastery_panel()
	_panels["options"] = _make_options_panel()
	_panels["combos"] = _make_text_panel(str(_hero_data().get("name", "Guide de combat")), _combo_lines(), _start_combo_training)
	for p: Control in _panels.values():
		p.visible = false
	var hint := Label.new()
	hint.text = "Hub  —  explore, entraîne-toi sur le mannequin, puis franchis la Porte de l'Arène.   [%s] interagir   [Échap] menu" % Settings.binding_label("interact", "kb")
	hint.position = Vector2(20, 12)
	hint.add_theme_color_override("font_outline_color", Color.BLACK)
	hint.add_theme_constant_override("outline_size", 6)
	_ui.add_child(hint)
	_combo_cue = Label.new()
	_combo_cue.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_combo_cue.add_theme_font_size_override("font_size", 22)
	_combo_cue.add_theme_color_override("font_color", Color(0.35, 1.0, 0.9))
	_combo_cue.add_theme_color_override("font_outline_color", Color.BLACK)
	_combo_cue.add_theme_constant_override("outline_size", 7)
	_combo_cue.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ui.add_child(_combo_cue)
	_combo_cue.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE)
	_combo_cue.offset_top = -105.0
	_combo_cue.offset_bottom = -65.0
	_combo_cue.hide()
	player.connect("combo_cue", _show_combo_cue)
	_build_training_card()


func _build_training_card() -> void:
	_training_card = PanelContainer.new()
	_training_card.position = Vector2(20, 53)
	_training_card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_training_card.theme_type_variation = &"PlatePanel"
	_ui.add_child(_training_card)
	_training_text = Label.new()
	_training_text.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_training_text.add_theme_font_size_override("font_size", 16)
	_training_text.add_theme_color_override("font_color", Color(0.87, 1.0, 0.96))
	_training_card.add_child(_training_text)
	_training_card.hide()


func _start_combo_training() -> void:
	_completed_combos.clear()
	_refresh_training_card()
	_training_card.show()
	_practice_next = 1.8
	_practice_windup = 0.0
	if player.get("hero_id") != "fantassin":
		player.call("add_ult_charge", player.call("ult_max"))
	_close_panel()


func _physics_process(delta: float) -> void:
	if player.get("hero_id") != "breche" or not _training_card.visible:
		return
	var near := player.global_position.distance_squared_to(_dummy.global_position) <= 16.0
	if _practice_windup > 0.0:
		_practice_windup -= delta
		if _practice_windup <= 0.0:
			if near and player.call("practice_guard_impact"):
				_show_combo_cue("practice_block")
			_practice_next = 2.6
	elif near:
		_practice_next -= delta
		if _practice_next <= 0.0:
			_practice_windup = 0.85
			TelegraphDecal.spawn_disc(self, _dummy.global_position, 4.0, Color(0.8, 0.28, 0.14), _practice_windup)
			_show_combo_cue("practice_windup")


func _record_training_hit(packet: RefCounted) -> void:
	if not _training_card.visible or packet.source != player:
		return
	var previous_count := _completed_combos.size()
	var goals := _training_goals()
	if player.get("hero_id") != "fantassin":
		if goals.has(packet.tag):
			_completed_combos[packet.tag] = true
			_refresh_training_card()
		return
	if packet.tag == "finisher":
		_completed_combos["finisher"] = true
	if packet.tag in ["lame_montante", "estoc_charge", "moulinet"]:
		_completed_combos[packet.tag] = true
	if packet.combo_link == "dash" or (packet.combo_link == "plunge" and packet.tag == "finisher"):
		_completed_combos[packet.combo_link] = true
	if packet.recall_charged:
		var goal := "return_dash" if packet.tag == "dash_attack" else "return_cut"
		_completed_combos[goal] = true
	if _completed_combos.size() != previous_count:
		_refresh_training_card()


func _refresh_training_card() -> void:
	var goals := _training_goals()
	var complete := _completed_combos.size() == goals.size()
	var title := "ATELIER TERMINÉ" if complete else "ATELIER DE COMBOS"
	var lines := PackedStringArray(["%s  ·  %d/%d" % [title, _completed_combos.size(), goals.size()]])
	for goal: String in goals:
		var mark := "✓" if _completed_combos.has(goal) else "○"
		lines.append("%s  %s" % [mark, tr(goals[goal])])
	_training_text.text = "\n".join(lines)


func _training_goals() -> Dictionary:
	return ROSTER_GOALS.get(str(player.get("hero_id")), COMBO_GOALS)


func _show_combo_cue(kind: String) -> void:
	var attack := Settings.binding_label("attack", "kb")
	match kind:
		"dash_followup":
			_combo_cue.text = "PERCÉE TOUCHÉE  ·  [%s] pour enchaîner" % attack
		"plunge_followup":
			_combo_cue.text = "PLONGÉE TOUCHÉE  ·  [%s] après la réception pour le finisher" % attack
		"return_cut_ready":
			_combo_cue.text = "LAME RÉCEPTIONNÉE  ·  [%s] maintenant" % attack
		"return_cut_spent":
			_combo_cue.text = "CHARGE DE RAPPEL UTILISÉE"
		"charge_ready":
			_combo_cue.text = tr("cue.charge_ready") % attack
		"charge_full":
			_combo_cue.text = tr("cue.charge_full")
		"charge_followup":
			_combo_cue.text = tr("cue.charge_followup") % attack
		"practice_windup":
			_combo_cue.text = "ONDE D’ENTRAÎNEMENT  ·  [%s] pour lever la garde" % Settings.binding_label("skill", "kb")
		"practice_block":
			_combo_cue.text = "ONDE BLOQUÉE  ·  [%s] pour relancer les remparts" % Settings.binding_label("skill", "kb")
		"perfect_guard":
			_combo_cue.text = tr("cue.perfect_guard")
		"esquive_lue":
			_combo_cue.text = tr("cue.read_dodge")
		"second_wind":
			_combo_cue.text = tr("cue.second_wind")
		"second_wind_ready":
			_combo_cue.text = tr("cue.second_wind_ready")
		"tutorial_telegraph_missed":   # tutoriel : touché par la zone rouge d'entraînement
			_combo_cue.text = tr("cue.telegraph_missed") % Settings.binding_label("dash", "kb")
		_:
			return
	if _combo_cue_tween:
		_combo_cue_tween.kill()
	_combo_cue.show()
	_combo_cue.modulate.a = 1.0
	_combo_cue_tween = create_tween()
	var hold := 0.1 if kind == "return_cut_ready" else 0.62
	_combo_cue_tween.tween_interval(hold)
	_combo_cue_tween.tween_property(_combo_cue, "modulate:a", 0.0, 0.2)
	_combo_cue_tween.tween_callback(_combo_cue.hide)


## Bloc `key` des combos avancés du héros courant (vide s'il n'existe pas).
func _combo_cfg(key: String) -> Dictionary:
	return (_hero_data().get("combos", {}) as Dictionary).get(key, {})


func _hero_data() -> Dictionary:
	return Roster.data(str(player.get("hero_id")))


func _combo_lines() -> Array[String]:
	var attack := Settings.binding_label("attack", "kb")
	var skill := Settings.binding_label("skill", "kb")
	var dash := Settings.binding_label("dash", "kb")
	var jump := Settings.binding_label("jump", "kb")
	var ultimate := Settings.binding_label("ultimate", "kb")
	match player.get("hero_id"):
		"breche":
			return [
				"Acier résonant · Chaque point d’armure gagné donne +0,5 %% de dégâts (max. +40 %%). [%s] referme les arches." % skill,
				"Lancer · [%s] à nouveau avant la fin de la garde. Vise la cible pour que les arches la traversent." % skill,
				"Rupture · Trois [%s] lancent droite, gauche, puis les deux arches. Leur rencontre déclenche une onde." % attack,
				"Bélier · [%s] traverse en frappant. [%s] pendant le dash déclenche une onde à l’arrêt." % [dash, attack],
				tr("guide.breche.chute") % [jump, attack],
				tr("guide.breche.bond") % [attack, jump],
				tr("guide.breche.mur") % attack,
				tr("guide.breche.citadelle") % ultimate,
			]
		"severe":
			return [
				"Croissants · chaque [%s] en lance un, à gauche puis à droite. Quand tous sont partis, un clic de plus les écarte." % attack,
				tr("guide.severe.frappe") % [jump, attack],
				tr("guide.severe.envol") % [attack, jump],
				tr("guide.severe.eventail") % [attack, int(_combo_cfg("charge").get("count", [3, 7])[0]), int(_combo_cfg("charge").get("count", [3, 7])[1])],
				"Sceau de braise · [%s] pour placer trois pulsations de feu devant toi." % skill,
				"Détonation · Fais toucher la séparation à une cible dans le sceau.",
				"Couronne ardente · [%s] charge une seconde, puis frappe et repousse en cône devant toi." % ultimate,
			]
		"demain_9":
			return [
				"Aller-retour · [%s] laisse un appui. Rejoue [%s] pour revenir en frappant sur le trajet." % [skill, skill],
				"Contretemps · Trois [%s] enchaînent coup de pied frontal, crochet et talon retourné. Le talon marque la cible pour le retour." % attack,
				tr("guide.demain.talon") % [attack, attack, attack],
				tr("guide.demain.pique") % [jump, attack, int(_combo_cfg("dive").get("max_bounces", 3))],
				tr("guide.demain.elan") % attack,
				"Temps volé · Les dégâts au contact te soignent. Un coup de pied en dash raté te laisse exposée plus longtemps.",
				"Trois secondes d’avance · [%s] déclenche trois appuis puis rejoue leurs coups. Ajuste l’angle pour toucher avec un appui et son écho." % ultimate,
			]
	var skill_data: Dictionary = _hero_data().get("skill", {})
	var window_ms := roundi(float(skill_data.get("return_cut_ticks", 18)) * 1000.0 / Engine.physics_ticks_per_second)
	return [
		"Combo de base · [%s] × 3. Le troisième coup est le finisher." % attack,
		"Percée enchaînée · [%s] → [%s] → [%s]. Si la percée touche, la reprise commence au deuxième coup." % [dash, attack, attack],
		"Plongée · [%s] → [%s] en l’air. Si l’impact touche, attaque après l’atterrissage pour placer le finisher." % [jump, attack],
		tr("guide.fantassin.lame_montante") % [attack, jump, attack],
		tr("guide.fantassin.estoc") % [attack, attack],
		tr("guide.fantassin.moulinet") % [attack, attack, attack],
		"Tranche de rappel · [%s] pour lancer, puis [%s] pour rappeler. À la réception, l’épée pulse. Attaque dans les %d ms." % [skill, skill, window_ms],
		"Percée de rappel · Au même signal, [%s] → [%s] pour dépenser la charge en te déplaçant." % [dash, attack],
	]


## Tableau des records : statistiques puis historique des 20 dernières parties avec « Copier la graine ».
func _make_records_panel() -> Control:
	var s := _shell("TABLEAU DES RECORDS")
	var box: VBoxContainer = s[1]
	box.custom_minimum_size.x = 900.0
	var profile: Dictionary = ProfileService.profile
	# Maîtrise (GDD Méta-progression) : rang résumé ici, détail (objectifs, déblocages, titre) dans le panneau voisin
	var mastery_row := MetaHubSection.summary_row(profile, GameData.get_domain("meta"))
	box.add_child(mastery_row)
	(mastery_row.get_node("Open") as Button).pressed.connect(func() -> void:
		_close_panel()
		_on_station_used("mastery"))
	for ln in LaunchModel.records_lines(profile.get("stats", {})):
		var l := Label.new()
		l.text = ln
		l.add_theme_font_size_override("font_size", 20)
		box.add_child(l)
	# Par héros (GDD Menus & hub R5)
	var names := {}
	for id: String in Roster.IDS:
		names[id] = str(Roster.data(id).get("name", id.capitalize()))
	var hero_stats: Variant = profile.get("hero_stats", {})
	for ln in LaunchModel.hero_records_lines(hero_stats if typeof(hero_stats) == TYPE_DICTIONARY else {}, names):
		var hl := Label.new()
		hl.text = ln
		hl.add_theme_font_size_override("font_size", 17)
		hl.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
		box.add_child(hl)
	var history: Array = profile.get("history", [])
	var lines := LaunchModel.history_lines(history)
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(0, 170)   # 220 avant la ligne Maîtrise : garde la hauteur du panneau
	box.add_child(scroll)
	var list := VBoxContainer.new()
	list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(list)
	for i in lines.size():
		var row := HBoxContainer.new()
		var l := Label.new()
		l.text = lines[i]
		l.add_theme_font_size_override("font_size", 15)
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(l)
		var code := LaunchModel.seed_code_of(history[i])
		var copy := Button.new()
		copy.text = "Copier"
		copy.pressed.connect(func() -> void: DisplayServer.clipboard_set(code))
		row.add_child(copy)
		var replay := Button.new()
		replay.text = "Rejouer"
		replay.pressed.connect(func() -> void:
			_close_panel()
			_on_station_used("arena_door")
			_seed_edit.text = code)
		row.add_child(replay)
		list.add_child(row)
	_button(box, "Fermer", _close_panel)
	return s[0]


## Panneau « Maîtrise » (GDD Méta-progression Core Rule 5) : rang, objectifs actifs, déblocages récents, titre.
## Ouvert depuis le Tableau des records ; le titre équipé est mémorisé dans le profil (affichage seul).
func _make_mastery_panel() -> Control:
	var s := _shell(tr("meta.hub_title"))
	var box: VBoxContainer = s[1]
	box.custom_minimum_size.x = 900.0
	var mastery := MetaHubSection.new()
	box.add_child(mastery)
	mastery.refresh(ProfileService.profile, GameData.get_domain("meta"))
	mastery.title_change_requested.connect(func() -> void:
		var cfg := GameData.get_domain("meta")
		ProfileService.equip_title(MetaModel.next_title(str(MetaModel.block(ProfileService.profile, cfg)["title"]), ProfileService.profile.get("titles", []), cfg))
		mastery.refresh(ProfileService.profile, cfg))
	_button(box, tr("meta.close"), _close_panel)
	return s[0]


func _shell(title: String) -> Array:
	var root := Control.new()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_ui.add_child(root)
	var shade := ColorRect.new()
	shade.color = Color(0.03, 0.02, 0.05, 0.75)
	root.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	root.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	# Plaque du thème « Cour des Astres Morts » (PanelContainer par défaut), comme le menu de pause.
	var plate := PanelContainer.new()
	center.add_child(plate)
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(620, 0)
	box.add_theme_constant_override("separation", 12)
	plate.add_child(box)
	var t := Label.new()
	t.text = title
	t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	t.theme_type_variation = &"HeaderLabel"
	box.add_child(t)
	return [root, box]


func _button(parent: Control, text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(560, 52)
	b.add_theme_font_size_override("font_size", 22)
	b.pressed.connect(action)
	parent.add_child(b)
	return b


func _make_text_panel(title: String, lines: Array, training_action := Callable()) -> Control:
	var s := _shell(title)
	var box: VBoxContainer = s[1]
	for ln in lines:
		var l := Label.new()
		l.text = str(ln)
		l.add_theme_font_size_override("font_size", 20)
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		box.add_child(l)
	if training_action.is_valid():
		_button(box, "Commencer / recommencer l’atelier", training_action)
	_button(box, "Fermer", _close_panel)
	return s[0]


## Entrées du Vestiaire (GDD Menus & hub R4, CA-04) : héros des données, état débloqué lu dans le profil.
func locker_entries() -> Array[Dictionary]:
	var heroes := {}
	for id: String in Roster.IDS:
		# Verrou de la méta-progression (meta.json > unlock_all_heroes = false) : le défi devient la condition affichée
		heroes[id] = MetaModel.with_hero_lock(Roster.data(id), id, ProfileService.profile.get("unlocks", []), GameData.get_domain("meta"))
	return LaunchModel.locker_entries(heroes, func(id: String) -> bool:
		return LaunchModel.hero_available(heroes[id], ProfileService.is_unlocked(id)))


## Vestiaire : un bouton par héros ; un héros verrouillé montre sa condition et ne peut pas être choisi.
func _make_locker_panel() -> Control:
	var s := _shell("VESTIAIRE")
	var box: VBoxContainer = s[1]
	var current := str(player.get("hero_id"))
	for e: Dictionary in locker_entries():
		var id := str(e["id"])
		var text := str(e["name"])
		if id == current:
			text += "   ·   choisi"
		elif not bool(e["unlocked"]):
			text += "   ·   verrouillé : " + str(e["condition"])
		var b := _button(box, text, choose_hero.bind(id))
		b.disabled = not bool(e["unlocked"])
		b.add_theme_color_override("font_color", Roster.COLORS.get(id, Color.WHITE) if id == current else UiTheme.TEXT)
	for ln in LaunchModel.hero_lines(_hero_data()):
		var l := Label.new()
		l.text = str(ln)
		l.add_theme_font_size_override("font_size", 18)
		l.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		box.add_child(l)
	_button(box, "Fermer", _close_panel)
	return s[0]


## Choisit un héros au Vestiaire : refusé s'il est verrouillé ; sinon mémorisé dans le profil, retenu pour la
## prochaine partie, et la scène (hub ou tutoriel) se recharge avec ce héros. Renvoie l'id retenu.
func choose_hero(id: String) -> String:
	var current := str(player.get("hero_id"))
	var picked := LaunchModel.pick_hero(locker_entries(), id, current)
	if picked == current:
		return current
	MatchSettings.hero = picked
	ProfileService.select_hero(picked)
	if is_inside_tree() and get_tree().current_scene == self:
		get_tree().paused = false
		# Recharge la scène courante (le hub, ou le tutoriel qui hérite de ce script)
		get_tree().change_scene_to_file(scene_file_path if not scene_file_path.is_empty() else "res://src/levels/hub/hub.tscn")
	return picked


func _make_door_panel() -> Control:
	var s := _shell("PORTE DE L'ARÈNE")
	var box: VBoxContainer = s[1]
	if ProfileService.has_suspend():
		var info: Dictionary = ProfileService.suspend_info()
		_resume_button = _button(box, LaunchModel.resume_label(info), _resume)
	box.add_child(_difficulty_row())
	for mode: String in LaunchModel.MODES:
		_button(box, LaunchModel.MODES[mode], _launch.bind(mode))
	var row := HBoxContainer.new()
	var l := Label.new()
	l.text = "Graine :"
	row.add_child(l)
	_seed_edit = LineEdit.new()
	_seed_edit.placeholder_text = "vide = au hasard  (code BS-… ou n'importe quel mot)"
	_seed_edit.custom_minimum_size = Vector2(440, 40)
	row.add_child(_seed_edit)
	box.add_child(row)
	_seed_error = Label.new()
	_seed_error.add_theme_color_override("font_color", Color(1, 0.4, 0.35))
	box.add_child(_seed_error)
	_seed_edit.text_changed.connect(func(_text: String) -> void: _seed_error.text = "")
	_button(box, "Retour au hub", _close_panel)
	return s[0]


## Choix de la difficulté avant de franchir la porte (mêmes niveaux que l'écran de lancement du titre).
func _difficulty_row() -> HBoxContainer:
	var waves: Dictionary = GameData.get_domain("arena_waves")
	MatchSettings.difficulty = DifficultyRules.resolve(waves, str(MatchSettings.difficulty))
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	var title := Label.new()
	title.text = tr("hub.difficulty")
	row.add_child(title)
	var group := ButtonGroup.new()
	for id: String in DifficultyRules.ids(waves):
		var level := DifficultyRules.level(waves, id)
		var b := Button.new()
		b.text = str(level.get("label", id))
		b.tooltip_text = str(level.get("sub", ""))
		b.toggle_mode = true
		b.button_group = group
		b.button_pressed = id == MatchSettings.difficulty
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.custom_minimum_size.y = 44
		b.add_theme_font_size_override("font_size", 20)
		b.pressed.connect(func() -> void: MatchSettings.difficulty = id)
		row.add_child(b)
	return row


func _make_options_panel() -> Control:
	var root := Control.new()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_ui.add_child(root)
	var shade := ColorRect.new()
	shade.color = Color(0.03, 0.02, 0.05, 0.85)
	root.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	root.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_options_menu = OptionsMenu.new()
	_options_menu.closed.connect(_close_panel)
	center.add_child(_options_menu)
	return root


func _on_station_used(id: String) -> void:
	if not _panels.has(id):
		return
	_open_panel = id
	(_panels[id] as Control).visible = true
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _close_panel() -> void:
	if _open_panel != "":
		(_panels[_open_panel] as Control).visible = false
	_open_panel = ""
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


## Échap (appelé par `EscapeCatcher`, actif même en pause) : ferme le panneau ouvert, sinon revient au titre.
## Renvoie vrai si la touche a été utilisée.
func _on_cancel() -> bool:
	if _open_panel != "":
		if _open_panel == "options" and _options_menu.is_capturing():
			return false
		_close_panel()
		return true
	get_tree().change_scene_to_file("res://src/ui/main_menu.tscn")
	return true


## Reçoit Échap même quand l'arbre est en pause et le transmet à `on_cancel` (qui dit s'il l'a utilisé).
class EscapeCatcher extends Node:
	var on_cancel: Callable

	func _ready() -> void:
		process_mode = Node.PROCESS_MODE_ALWAYS

	func _input(event: InputEvent) -> void:
		if not event.is_action_pressed("ui_cancel"):
			return
		# fenêtre lue avant l'appel : revenir au titre retire le hub de l'arbre (audit 2026-11-15 : erreur de script
		# « set_input_as_handled on a null value » à chaque retour au titre par Échap)
		var viewport := get_viewport()
		if bool(on_cancel.call()) and viewport != null:
			viewport.set_input_as_handled()


func _launch(mode: String) -> void:
	var parsed := LaunchModel.parse_seed(_seed_edit.text)
	_seed_error.text = str(parsed["error"])
	if not bool(parsed["ok"]):
		return
	if ProfileService.has_suspend():
		# R12 : une nouvelle partie abandonne la partie suspendue — après confirmation
		var d: Control = ConfirmDialog.ask(_ui, "La partie suspendue sera comptée comme une défaite.", "Lancer quand même", "Annuler")
		d.connect("confirmed", func() -> void:
			ProfileService.take_suspend(-1, "")
			_start(mode, int(parsed["seed"])))
		return
	_start(mode, int(parsed["seed"]))


func _start(mode: String, seed: int) -> void:
	MatchSettings.mode = mode
	MatchSettings.seed = seed
	MatchSettings.mutators = "auto"   # mutateurs tirés à la graine (GDD Mutateurs de partie)
	MatchSettings.intro = true   # arrivée des héros sur l'arène
	get_tree().paused = false
	NetSession.use_offline(get_tree())   # solo : pair hors ligne, aucune socket (plan multijoueur E09b)
	# Carte retenue sur l'écran de lancement du menu (Cour par défaut)
	LoadingScreen.launch(get_tree(), MapCatalog.scene(GameData.get_domain("arena_maps"), MatchSettings.map), LoadingScreen.solo_info())


func _resume() -> void:
	var data: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	if data.is_empty():
		_seed_error.text = "Partie suspendue illisible ou d'une autre version : comptée comme abandon."
		if _resume_button != null:
			_resume_button.queue_free()   # la reprise refusée disparaît (story menus-001)
			_resume_button = null
		return
	MatchSettings.mode = str(data.get("mode", "complete"))
	MatchSettings.seed = int(data.get("seed", 0))
	MatchSettings.hero = Roster.valid_id(str(data.get("hero", "fantassin")))
	MatchSettings.resume = data
	MatchSettings.map = MapCatalog.resolve(GameData.get_domain("arena_maps"), str(data.get("map", "cour")))
	get_tree().paused = false
	NetSession.use_offline(get_tree())
	LoadingScreen.launch(get_tree(), MapCatalog.scene(GameData.get_domain("arena_maps"), MatchSettings.map), LoadingScreen.solo_info())
