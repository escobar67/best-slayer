extends Control
## Menu principal (GDD Menus & hub — première version 2D, le hub 3D viendra ensuite).
## « Lancer une partie » ouvre l'écran de lancement : héros, mode (Partie complète · Tranche rapide), difficulté
## (Normal · Difficile · Cauchemar, `arena_waves.json` → difficulties) et graine facultative (code BS-… ou texte libre),
## puis « Lancer ». Écran d'accueil (2026-11-15) : « Reprendre la partie » en tête s'il y a une partie suspendue
## (ADR-0009, ADR-0011), puis Tutoriel, Lancer une partie, Options, Quitter ; le hub et la Cour des Astres Morts
## restent accessibles par une ligne secondaire plus discrète.

const UiTheme := preload("res://src/ui/ui_theme.gd")
const SeedCode := preload("res://src/core/seed_code.gd")
const ARENA := "res://src/levels/arena/arena.tscn"
const TUTORIAL := "res://src/levels/tutorial/tutorial.tscn"
const GameData := preload("res://src/core/game_data.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const MetaModel := preload("res://src/core/meta_model.gd")
const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const ObsidianShard := preload("res://src/vfx/obsidian_shard.gd")

var _resume_button: Button
var _tutorial_button: Button
const OptionsMenu := preload("res://src/ui/options_menu.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const ROSTER_CONCEPT := preload("res://assets/ui/roster/roster_eres_faille.png")
const FANTASSIN_CONCEPT := preload("res://assets/ui/roster/fantassin_turnaround.png")
const CONCEPT_REGIONS := {
	"fantassin": Rect2(36, 6, 777, 790),
	"breche": Rect2(0, 65, 506, 903),
	"severe": Rect2(507, 10, 544, 965),
	"demain_9": Rect2(1010, 103, 525, 872),
}

var _seed_edit: LineEdit
var _backdrop: TextureRect
var _seed_error: Label
var _stats: Label
var _main_box: VBoxContainer
var _options: VBoxContainer
var _roster_panel: VBoxContainer
var _hero_button: Button
var _roster_choices: VBoxContainer
var _preview_stage: Node3D
var _preview_info: Label
var _preview_model: Node3D
var _preview_id := "fantassin"
var _preview_angle := 0.0
var _preview_yaw := 0.0
var _launch_button: Button
var _launch_mode := "complete"
var _mode_buttons := {}
var _difficulty_buttons := {}
var _difficulty_info: Label
var _preview_frame: SubViewportContainer
var _preview_art: TextureRect


func _ready() -> void:
	# Héros choisi au Vestiaire / à l'écran titre lors d'une session précédente (GDD Menus & hub R4, profil).
	# Seulement quand le titre est la scène courante (le jeu), jamais quand un test l'instancie.
	if get_tree().current_scene == self:
		MatchSettings.hero = Roster.valid_id(ProfileService.selected_hero(MatchSettings.hero))
		MatchSettings.hero = MetaModel.allowed_hero(MatchSettings.hero, ProfileService.profile.get("unlocks", []), GameData.get_domain("meta"))
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	get_tree().paused = false
	var bg := ColorRect.new()
	bg.color = Color(0.07, 0.06, 0.09)
	add_child(bg)
	bg.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_backdrop = UiTheme.backdrop("bg_accueil")
	add_child(_backdrop)
	# Menu dans la moitié gauche, sombre sur l'illustration ; le héros et l'orage restent visibles à droite
	var center := CenterContainer.new()
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	center.anchor_right = 0.43
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 6)
	center.add_child(box)
	_main_box = box
	_options = OptionsMenu.new()
	_options.visible = false
	center.add_child(_options)
	_options.closed.connect(func() -> void:
		_options.visible = false
		_main_box.visible = true)
	_build_roster_panel(center)
	var title := TextureRect.new()
	title.name = "Logo"
	title.texture = UiTheme.texture("title")
	title.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	title.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	title.custom_minimum_size = Vector2(440, 147)
	box.add_child(title)
	box.add_child(_spacer(2))
	if ProfileService.has_suspend():
		var info: Dictionary = ProfileService.suspend_info()
		_resume_button = _button(LaunchModel.resume_label(info), _resume)
		box.add_child(_resume_button)
	_tutorial_button = _button(tr("menu.tutorial"), func() -> void: get_tree().change_scene_to_file(TUTORIAL))
	_tutorial_button.name = "TutorialButton"
	box.add_child(_tutorial_button)
	# « Lancer une partie » : le héros, le mode et la difficulté se choisissent ensuite, sur un seul écran
	_hero_button = _button(tr("menu.new_game"), _open_launch)
	box.add_child(_hero_button)
	box.add_child(_button(tr("pause.options"), func() -> void:
			_main_box.visible = false
			_options.visible = true
			_options.focus_first()))
	box.add_child(_button(tr("pause.quit"), func() -> void: get_tree().quit()))
	# Ligne secondaire : le hub (records, vestiaire, maîtrise) et la Cour des Astres Morts, plus discrets
	var extra_row := HBoxContainer.new()
	extra_row.name = "ExtraRow"
	extra_row.add_theme_constant_override("separation", 8)
	for b: Button in [_button(tr("menu.hub"), func() -> void: get_tree().change_scene_to_file("res://src/levels/hub/hub.tscn")),
			_button(tr("menu.court"), func() -> void:
				get_tree().change_scene_to_file("res://src/levels/astres_morts/cour_des_astres_morts.tscn"))]:
		b.custom_minimum_size = Vector2(0, 38)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.add_theme_font_size_override("font_size", 15)
		b.modulate = Color(1, 1, 1, 0.8)
		extra_row.add_child(b)
	box.add_child(extra_row)
	box.add_child(_spacer(4))
	_stats = _label("", 14, Color(0.75, 0.78, 0.84))
	_stats.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_stats.custom_minimum_size = Vector2(440, 0)
	box.add_child(_stats)
	_show_stats()
	# Les écrans larges (choix du héros, options) reprennent toute la largeur, avec leur propre fond
	var relayout := func() -> void:
		center.anchor_right = 0.43 if _main_box.visible else 1.0
		var roster_open := _roster_panel != null and _roster_panel.visible
		_backdrop.texture = UiTheme.texture("bg_selection_heros" if roster_open else "bg_accueil")
		_backdrop.modulate = Color(0.55, 0.55, 0.6) if not _main_box.visible else Color.WHITE
	_main_box.visibility_changed.connect(relayout)
	_roster_panel.visibility_changed.connect(relayout)
	# CA-02 : « Reprendre la partie » (s'il existe) a le focus à l'ouverture (navigation manette)
	(_resume_button if _resume_button != null else _tutorial_button).grab_focus.call_deferred()


func _build_roster_panel(center: CenterContainer) -> void:
	_roster_panel = VBoxContainer.new()
	_roster_panel.add_theme_constant_override("separation", 8)
	center.add_child(_roster_panel)
	var roster_title := _label(tr("menu.launch_title"), 56, Color(0.92, 0.92, 0.96))
	roster_title.theme_type_variation = &"HeaderLabel"
	_roster_panel.add_child(roster_title)
	var content := HBoxContainer.new()
	content.add_theme_constant_override("separation", 18)
	_roster_panel.add_child(content)
	_roster_choices = VBoxContainer.new()
	_roster_choices.add_theme_constant_override("separation", 8)
	content.add_child(_roster_choices)
	var hero_group := ButtonGroup.new()
	for id: String in Roster.IDS:
		var data := Roster.data(id)
		var title := "%s\n%s" % [data.get("name", id), data.get("role", "")]
		var button := _button(title, _select_hero.bind(id))
		button.custom_minimum_size = Vector2(240, 63)
		button.toggle_mode = true
		button.button_group = hero_group
		button.add_theme_color_override("font_color", Roster.COLORS[id])
		_roster_choices.add_child(button)
	var middle := VBoxContainer.new()
	content.add_child(middle)
	_build_preview(middle)
	_preview_info = _label("", 15, Color(0.85, 0.88, 0.94))
	middle.add_child(_preview_info)
	var concept_toggle := CheckButton.new()
	concept_toggle.text = "Voir la planche 2D"
	concept_toggle.toggled.connect(func(show_art: bool) -> void:
		_preview_frame.visible = not show_art
		_preview_art.visible = show_art)
	middle.add_child(concept_toggle)
	content.add_child(_build_launch_settings())
	var actions := HBoxContainer.new()
	actions.alignment = BoxContainer.ALIGNMENT_CENTER
	actions.add_theme_constant_override("separation", 10)
	_roster_panel.add_child(actions)
	_launch_button = _button("", func() -> void: _play(_launch_mode))
	_launch_button.custom_minimum_size.x = 520
	actions.add_child(_launch_button)
	var back := _button(tr("menu.back"), _close_roster)
	back.custom_minimum_size.x = 130
	actions.add_child(back)
	_roster_panel.hide()


## Colonne de droite de l'écran de lancement : mode, difficulté (avec sa description) et graine.
func _build_launch_settings() -> VBoxContainer:
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 6)
	column.custom_minimum_size.x = 340
	column.add_child(_tech(_label(tr("menu.mode"), 19, Color(0.95, 0.85, 0.6))))
	var mode_group := ButtonGroup.new()
	for mode: String in LaunchModel.MODES:
		var b := _button(LaunchModel.MODES[mode], _set_mode.bind(mode))
		b.custom_minimum_size = Vector2(340, 40)
		b.add_theme_font_size_override("font_size", 16)
		b.toggle_mode = true
		b.button_group = mode_group
		column.add_child(b)
		_mode_buttons[mode] = b
	column.add_child(_tech(_label(tr("menu.difficulty"), 19, Color(0.95, 0.85, 0.6))))
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	column.add_child(row)
	var difficulty_group := ButtonGroup.new()
	for id: String in DifficultyRules.ids(waves):
		var b := _button(str(DifficultyRules.level(waves, id).get("label", id)), _set_difficulty.bind(id))
		b.custom_minimum_size = Vector2(0, 40)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.add_theme_font_size_override("font_size", 16)
		b.toggle_mode = true
		b.button_group = difficulty_group
		row.add_child(b)
		_difficulty_buttons[id] = b
	_difficulty_info = _label("", 14, Color(0.82, 0.84, 0.9))
	_difficulty_info.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_difficulty_info.custom_minimum_size = Vector2(340, 40)
	column.add_child(_difficulty_info)
	column.add_child(_tech(_label(tr("menu.seed"), 17, Color.WHITE)))
	_seed_edit = LineEdit.new()
	_seed_edit.placeholder_text = tr("menu.seed_hint")
	_seed_edit.custom_minimum_size = Vector2(340, 36)
	_seed_edit.add_theme_font_size_override("font_size", 14)
	column.add_child(_seed_edit)
	_seed_error = _label("", 15, Color(1, 0.4, 0.35))
	_seed_error.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_seed_error.custom_minimum_size.x = 340
	_seed_error.visible = false
	column.add_child(_seed_error)
	return column


func _build_preview(parent: BoxContainer) -> void:
	var stage := Control.new()
	stage.custom_minimum_size = Vector2(300, 270)
	parent.add_child(stage)
	_preview_frame = SubViewportContainer.new()
	_preview_frame.stretch = true
	_preview_frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	stage.add_child(_preview_frame)
	_preview_frame.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_preview_art = TextureRect.new()
	_preview_art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_preview_art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_preview_art.mouse_filter = Control.MOUSE_FILTER_IGNORE
	stage.add_child(_preview_art)
	_preview_art.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_preview_art.hide()
	var viewport := SubViewport.new()
	viewport.own_world_3d = true
	viewport.transparent_bg = true   # le héros se détache sur l'illustration, sans cadre opaque
	viewport.render_target_update_mode = SubViewport.UPDATE_WHEN_VISIBLE
	_preview_frame.add_child(viewport)
	_preview_stage = Node3D.new()
	viewport.add_child(_preview_stage)
	var environment := WorldEnvironment.new()
	environment.environment = Environment.new()
	environment.environment.background_mode = Environment.BG_CLEAR_COLOR
	environment.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.environment.ambient_light_color = Color(0.76, 0.80, 0.93)
	environment.environment.ambient_light_energy = 0.65
	_preview_stage.add_child(environment)
	var key := DirectionalLight3D.new()
	key.rotation_degrees = Vector3(-37, 146, 0)
	key.light_energy = 1.25
	_preview_stage.add_child(key)
	var pedestal := MeshInstance3D.new()
	var base_mesh := CylinderMesh.new()
	base_mesh.top_radius = 0.81
	base_mesh.bottom_radius = 0.87
	base_mesh.height = 0.16
	pedestal.mesh = base_mesh
	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(0.20, 0.22, 0.27)
	pedestal.material_override = stone
	pedestal.position.y = -0.08
	_preview_stage.add_child(pedestal)
	var camera := Camera3D.new()
	camera.position = Vector3(0, 1.18, -4.1)
	camera.fov = 36.0
	_preview_stage.add_child(camera)
	camera.look_at(Vector3(0, 1.01, 0))
	camera.current = true


func _preview_hero(id: String) -> void:
	_preview_id = Roster.valid_id(id)
	if is_instance_valid(_preview_model):
		_preview_model.free()
	var scene: PackedScene = Roster.MODELS.get(_preview_id, preload("res://assets/models/characters/chr_fantassin_anim.glb"))
	_preview_model = scene.instantiate() as Node3D
	_preview_stage.add_child(_preview_model)
	# Modèle livré avec ses propres animations (Sévère) : pose de repos animée dans l'aperçu
	var motion := _preview_model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if motion != null and motion.has_animation("Idle") and not motion.is_playing():
		motion.play("Idle")
	if _preview_id == "severe":   # mêmes éclats d'obsidienne qu'en jeu, à la place des cornes du modèle
		var pieces := _preview_model.find_children("Fragment*", "MeshInstance3D", true, false)
		for i in pieces.size():
			(pieces[i] as MeshInstance3D).mesh = ObsidianShard.build(i, Roster.data("severe").get("crescent_shape", {}))
	_preview_yaw = PI if _preview_id == "fantassin" else 0.0
	_preview_angle = 0.0
	_preview_model.rotation.y = _preview_yaw
	# Pose de repos animée plutôt que la pose en T du modèle
	for player: AnimationPlayer in _preview_model.find_children("*", "AnimationPlayer", true, false):
		for anim_name: StringName in player.get_animation_list():
			if str(anim_name).to_lower().contains("idle"):
				player.get_animation(anim_name).loop_mode = Animation.LOOP_LINEAR
				player.play(anim_name)
				break
	var portrait := AtlasTexture.new()
	portrait.atlas = FANTASSIN_CONCEPT if _preview_id == "fantassin" else ROSTER_CONCEPT
	portrait.region = CONCEPT_REGIONS[_preview_id]
	_preview_art.texture = portrait
	var data := Roster.data(_preview_id)
	var stats: Dictionary = data.get("stats", {})
	var skill: Dictionary = data.get("skill", {})
	_preview_info.text = "%s  ·  %d PV  ·  %.1f m/s\n%s" % [data.get("name", id),
			int(stats.get("max_health", 0)), float(stats.get("move_speed", 0)), skill.get("name", "Lame boomerang")]
	_refresh_launch()


func _process(delta: float) -> void:
	if _roster_panel.visible and is_instance_valid(_preview_model):
		_preview_angle += delta
		_preview_model.rotation.y = _preview_yaw + sin(_preview_angle) * 0.52


## Ouvre l'écran de lancement sur le héros, le mode et la difficulté de la dernière partie.
func _open_launch() -> void:
	_main_box.hide()
	_roster_panel.show()
	_set_mode(_launch_mode)
	_set_difficulty(DifficultyRules.resolve(GameData.get_domain("arena_waves"), str(MatchSettings.difficulty)))
	_select_hero(MatchSettings.hero)
	_roster_choices.get_child(Roster.IDS.find(_preview_id)).grab_focus()


func _hero_locked(id: String) -> bool:
	return MetaModel.hero_locked(id, ProfileService.profile.get("unlocks", []), GameData.get_domain("meta"))


## Montre le héros et, s'il est débloqué, le retient pour la partie (même mémoire que le Vestiaire du hub).
func _select_hero(id: String) -> void:
	_preview_hero(id)
	(_roster_choices.get_child(Roster.IDS.find(_preview_id)) as Button).set_pressed_no_signal(true)
	var hero_buttons := {}
	for i in Roster.IDS.size():
		hero_buttons[Roster.IDS[i]] = _roster_choices.get_child(i)
	_mark(hero_buttons, _preview_id)
	if _hero_locked(_preview_id):
		return
	MatchSettings.hero = _preview_id
	ProfileService.select_hero(MatchSettings.hero)
	_refresh_launch()


func _set_mode(mode: String) -> void:
	_launch_mode = mode if LaunchModel.MODES.has(mode) else "complete"
	(_mode_buttons[_launch_mode] as Button).set_pressed_no_signal(true)
	_mark(_mode_buttons, _launch_mode)
	_refresh_launch()


func _set_difficulty(id: String) -> void:
	var waves: Dictionary = GameData.get_domain("arena_waves")
	MatchSettings.difficulty = DifficultyRules.resolve(waves, id)
	if _difficulty_buttons.has(MatchSettings.difficulty):
		(_difficulty_buttons[MatchSettings.difficulty] as Button).set_pressed_no_signal(true)
	_mark(_difficulty_buttons, MatchSettings.difficulty)
	_difficulty_info.text = str(DifficultyRules.level(waves, MatchSettings.difficulty).get("sub", ""))
	_refresh_launch()


## Bouton « Lancer » : héros, mode et difficulté retenus ; désactivé (avec le défi) pour un héros verrouillé.
func _refresh_launch() -> void:
	if _launch_button == null:
		return
	if _hero_locked(_preview_id):
		_launch_button.disabled = true
		_launch_button.text = tr("meta.locked") % MetaModel.hero_challenge_label(_preview_id, GameData.get_domain("meta"))
		return
	var waves: Dictionary = GameData.get_domain("arena_waves")
	_launch_button.disabled = false
	_launch_button.text = tr("menu.launch") % [Roster.data(_preview_id).get("name", _preview_id),
			str(DifficultyRules.level(waves, str(MatchSettings.difficulty)).get("label", ""))]


## Sélection lisible sans la couleur seule : losange devant le choix retenu, texte doré.
func _mark(buttons: Dictionary, selected: String) -> void:
	for id: String in buttons:
		var b: Button = buttons[id]
		var base := str(b.get_meta("label", b.text))
		b.set_meta("label", base)
		b.text = ("◆  " + base) if id == selected else base
		for key in ["font_pressed_color", "font_hover_pressed_color"]:
			b.add_theme_color_override(key, Color(1.0, 0.86, 0.5))


func _close_roster() -> void:
	_roster_panel.hide()
	_main_box.show()
	_hero_button.grab_focus()


func _unhandled_input(event: InputEvent) -> void:
	if _roster_panel.visible and event.is_action_pressed("ui_cancel"):
		_close_roster()
		get_viewport().set_input_as_handled()


func _resume() -> void:
	var data: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	if data.is_empty():
		_seed_error.text = "Partie suspendue illisible ou d'une autre version : comptée comme une défaite."
		_seed_error.visible = true
		if _resume_button:
			_resume_button.queue_free()
		return
	MatchSettings.mode = str(data.get("mode", "complete"))
	MatchSettings.seed = int(data.get("seed", 0))
	MatchSettings.hero = Roster.valid_id(str(data.get("hero", "fantassin")))
	MatchSettings.resume = data
	get_tree().change_scene_to_file(ARENA)


func _play(mode: String) -> void:
	var text := _seed_edit.text.strip_edges()
	var seed := 0
	if text != "":
		if text.to_upper().begins_with("BS"):
			var parsed := SeedCode.parse(text)
			if not bool(parsed["ok"]):
				_seed_error.text = "Code incomplet ou mal recopié."
				_seed_error.visible = true
				return
			seed = int(parsed["master"])
		else:
			# Texte libre : même texte → même partie
			seed = text.hash()
			if seed == 0:
				seed = 1
	if ProfileService.has_suspend():
		# R12 : lancer une nouvelle partie abandonne la partie suspendue — après confirmation
		var d: Control = ConfirmDialog.ask(self, "La partie suspendue sera comptée comme une défaite.", "Lancer quand même", "Annuler")
		d.connect("confirmed", func() -> void:
			ProfileService.take_suspend(-1, "")
			_start(mode, seed))
		return
	_start(mode, seed)


func _start(mode: String, seed: int) -> void:
	MatchSettings.mode = mode
	MatchSettings.seed = seed
	MatchSettings.mutators = "auto"   # mutateurs tirés à la graine (GDD Mutateurs de partie)
	get_tree().change_scene_to_file(ARENA)


func _show_stats() -> void:
	var st: Dictionary = (ProfileService.profile as Dictionary).get("stats", {})
	if st.is_empty():
		return
	var best := float(st.get("best_time", 0.0))
	_stats.text = "Parties : %d   ·   Victoires : %d   ·   Kills : %d   ·   Meilleur temps : %s   ·   Meilleur niveau : %d" % [
		int(st.get("played", 0)), int(st.get("won", 0)), int(st.get("kills", 0)),
		("%d:%02d" % [int(best) / 60, int(best) % 60]) if best > 0.0 else "—", int(st.get("best_level", 0))]


func _label(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 4)
	return l


## Libellé court (titre de réglage) en police technique Oxanium.
func _tech(l: Label) -> Label:
	l.theme_type_variation = &"TechLabel"
	return l


func _button(text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(440, 46)
	b.add_theme_font_size_override("font_size", 19)
	b.pressed.connect(action)
	return b


func _spacer(h: int) -> Control:
	var c := Control.new()
	c.custom_minimum_size = Vector2(0, h)
	return c
