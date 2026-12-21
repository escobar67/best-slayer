extends Control
## Menu principal (GDD Menus & hub — première version 2D, le hub 3D viendra ensuite).
## « Lancer une partie » ouvre l'écran de lancement : héros, mode (Partie complète · Tranche rapide), difficulté
## (Normal · Difficile · Cauchemar, `arena_waves.json` → difficulties) et graine facultative (code BS-… ou texte libre),
## puis « Lancer ». Écran d'accueil (2026-11-15) : « Reprendre la partie » en tête s'il y a une partie suspendue
## (ADR-0009, ADR-0011), puis Tutoriel, Lancer une partie, Options, Quitter ; le hub et la Cour des Astres Morts
## restent accessibles par une ligne secondaire plus discrète.

const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const CapeVivante := preload("res://src/gameplay/player/cape_vivante.gd")
const TripoSwap := preload("res://src/gameplay/player/tripo_swap.gd")
const BuildInfo := preload("res://src/core/build_info.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const TUTORIAL := "res://src/levels/tutorial/tutorial.tscn"
const GameData := preload("res://src/core/game_data.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const MetaModel := preload("res://src/core/meta_model.gd")
const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const LoadingScreen := preload("res://src/ui/loading_screen.gd")
const PracticeRules := preload("res://src/gameplay/match/practice_rules.gd")
const ObsidianShard := preload("res://src/vfx/obsidian_shard.gd")
const HeroSheet := preload("res://src/ui/hero_sheet_model.gd")
const HeroWatermark := preload("res://src/ui/hero_watermark.gd")
const HeroLockFx := preload("res://src/ui/hero_lock_fx.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const HeroCard := preload("res://src/ui/hero_card.gd")
const HeroSheetView := preload("res://src/ui/hero_sheet_view.gd")
const HeroPortraits := preload("res://src/ui/hero_portraits.gd")
const CelesteHeader := preload("res://src/ui/celeste_header.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
const NetSession := preload("res://src/net/net_session.gd")
const NetLaunch := preload("res://src/net/net_launch.gd")
const NetLobbyPanel := preload("res://src/ui/net_lobby_panel.gd")
const MapVignette := preload("res://src/ui/map_vignette.gd")
const PvpLobbyScreen := preload("res://src/ui/pvp_lobby_screen.gd")
const PvpLobbyModel := preload("res://src/ui/pvp_lobby_model.gd")
## Arène du mode Débordement (PvP 2v2), lancée depuis le salon.
const PVP_ARENA := "res://src/levels/pvp/debordement_arena.tscn"
## Arène des Manches de la Faille (PvP 2v2 en manches, GDD multijoueur-pvp D7).
const MANCHES_ARENA := "res://src/levels/pvp/manches_arena.tscn"
const SWORD_MODEL := preload("res://assets/models/weapons/wpn_epee_fantassin.glb")

var _resume_button: Button
var _tutorial_button: Button
## Accueil (refonte AAA du 2026-12-10) : marge gauche commune (base 1920×1080), largeur des entrées, des colonnes de la
## grille secondaire et du logo ; voile, aide des touches et apparition en cascade.
const MENU_MARGIN := 132
const MENU_W := 470
const SECONDARY_W := 252
const SECONDARY_GAP := 12
const LOGO_SIZE := Vector2(520, 174)
const IVORY_DIM := Color(0.82, 0.8, 0.76)
var _veil: Control
var _hints: Control
var _hint_cap: Label
var _logo_rect: Control
var _intro: Tween
const OptionsMenu := preload("res://src/ui/options_menu.gd")
const CreditsScreen := preload("res://src/ui/credits_screen.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const ROSTER_CONCEPT := preload("res://assets/ui/roster/roster_eres_faille.png")
const FANTASSIN_CONCEPT := preload("res://assets/ui/roster/fantassin_splash.png")
const CONCEPT_REGIONS := {
	"fantassin": Rect2(0, 0, 1024, 1536),   # splash art du 2026-11-25 (image entière)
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
## Écran de crédits (polices, sons, modèles sous licence, moteur), ouvert depuis la ligne secondaire de l'accueil.
var _credits: VBoxContainer
var _credits_button: Button
var _roster_panel: Control
var _hero_button: Button
var _roster_choices: VBoxContainer
var _preview_stage: Node3D
var _sheet_view: PanelContainer
var _stage_rim: OmniLight3D
var _stage_ring: ShaderMaterial
var _drag_yaw := 0.0
var _dragging := false
var _preview_model: Node3D
var _preview_id := "fantassin"
var _preview_angle := 0.0
var _preview_yaw := 0.0
var _launch_button: Button
var _choose_button: Button
var _back_hero: Button
var _back_settings: Button
var _stage_ctl: Control
var _settings_panel: Control
var _actions_box: Control
var _shade: TextureRect
var _phase := "hero"   # « hero » : choix du héros seul ; « settings » : mode, carte, difficulté, graine
var _phase_tween: Tween
var _header: Control

const HERO_RECT := Rect2(0.27, 0.1, 0.44, 0.78)
const STAGE_SIDE_RECT := Rect2(0.04, 0.1, 0.46, 0.78)
var _launch_mode := "complete"
var _mode_buttons := {}
var _difficulty_buttons := {}
var _difficulty_info: Label
## Choix de la carte (arena_maps.json) : boutons par carte et ligne de description sous eux.
var _map_buttons := {}
var _map_info: Label
## Vignette illustrée de la carte choisie (nom, moment de la journée, description), sous les boutons des cartes.
var _map_vignette: Control
var _preview_frame: SubViewportContainer
var _watermark: Label
## Avertissement « données cassées » déjà montré pendant ce lancement (audit point 63).
static var _data_notice_shown := false
var _preview_art: TextureRect
## Salon réseau provisoire (plan multijoueur E10a) : « Héberger une coop » / « Rejoindre… ».
var _net_panel: VBoxContainer
## Entrée « Débordement (2v2) » et son salon local (plan PvP lot 6).
var _pvp_button: Button
var _manches_button: Button
var _pvp_lobby: Control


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
	# Voile sombre à gauche (refonte AAA du 2026-12-10) : le menu ne flotte plus sur l'architecture ; le héros reste net
	_veil = _menu_veil()
	add_child(_veil)
	# Sous-écrans (options, crédits, salon) centrés dans la moitié gauche ; l'accueil, lui, s'aligne sur une marge fixe
	var center := CenterContainer.new()
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	center.anchor_right = 0.43
	var frame := MarginContainer.new()
	frame.name = "MenuFrame"
	add_child(frame)
	frame.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	frame.anchor_right = 0.46
	frame.add_theme_constant_override("margin_left", MENU_MARGIN)
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var box := VBoxContainer.new()
	box.name = "MainBox"
	box.add_theme_constant_override("separation", 4)
	box.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	box.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	frame.add_child(box)
	_main_box = box
	_options = OptionsMenu.new()
	_options.visible = false
	center.add_child(_options)
	_options.closed.connect(func() -> void:
		_options.visible = false
		_main_box.visible = true)
	_credits = CreditsScreen.new()
	_credits.visible = false
	center.add_child(_credits)
	_credits.connect("closed", _close_credits)
	_build_roster_panel()
	_net_panel = NetLobbyPanel.new()
	_net_panel.name = "NetLobbyPanel"
	center.add_child(_net_panel)
	_net_panel.connect("closed", func() -> void:
		_main_box.visible = true
		_hero_button.grab_focus())
	box.add_child(_logo())
	box.add_child(_spacer(26))
	if ProfileService.has_suspend():
		var info: Dictionary = ProfileService.suspend_info()
		_resume_button = _button(LaunchModel.resume_label(info), _resume)
		box.add_child(_resume_button)
	_tutorial_button = _button(tr("menu.tutorial"), func() -> void:
		Audio.play("menu_mode_pick")
		get_tree().change_scene_to_file(TUTORIAL))
	_tutorial_button.name = "TutorialButton"
	box.add_child(_tutorial_button)
	# « Lancer une partie » : le héros, le mode et la difficulté se choisissent ensuite, sur un seul écran
	_hero_button = _button(tr("menu.new_game"), _open_launch)
	box.add_child(_hero_button)
	# Débordement (PvP 2v2, plan PvP lot 6) : salon local, le joueur et un bot contre deux bots
	_pvp_button = _button(tr("menu.debordement"), _open_pvp_lobby)
	_pvp_button.name = "PvpButton"
	box.add_child(_pvp_button)
	# Manches de la Faille (PvP 2v2 en manches, 2026-12-20) : même salon, autre arène
	_manches_button = _button(tr("menu.manches"), _open_pvp_lobby.bind(true, "manches"))
	_manches_button.name = "ManchesButton"
	box.add_child(_manches_button)
	box.add_child(_button(tr("pause.options"), func() -> void:
			_main_box.visible = false
			_options.visible = true
			_options.focus_first()))
	# Build alpha : « Signaler un bug » ouvre le formulaire (alpha.json) avec la version ; masqué sans URL
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var build_info := BuildInfo.load_info()
	var bug_url := BuildInfo.bug_url(build_info, GameData.data_version)
	if not bug_url.is_empty():
		var bug := _button(tr("menu.report_bug"), func() -> void: OS.shell_open(bug_url))
		bug.name = "BugReportButton"
		box.add_child(bug)
	# Salon en ligne : l'adieu part avant la fermeture (délai borné, audit point 10) ; hors session : immédiat
	var quit := _button(tr("pause.quit"), func() -> void: NetSession.quit_game(get_tree()))
	quit.name = "QuitButton"
	box.add_child(quit)
	# Filet de séparation : les entrées principales d'un côté, les liens secondaires de l'autre
	box.add_child(_spacer(14))
	box.add_child(_separator())
	box.add_child(_spacer(8))
	# Liens secondaires (refonte AAA du 2026-12-10) : une seule grille à deux colonnes de même largeur, alignée sur la
	# marge des entrées principales : hub, Cour des Astres Morts, crédits, Entraînement (outil de test, éditeur seul),
	# puis la coop en ligne. L'ordre validé des entrées principales ne change pas.
	var extra_row := GridContainer.new()
	extra_row.name = "ExtraRow"
	extra_row.columns = 2
	extra_row.add_theme_constant_override("h_separation", SECONDARY_GAP)
	extra_row.add_theme_constant_override("v_separation", 2)
	var extras: Array[Button] = [_button(tr("menu.hub"), func() -> void: get_tree().change_scene_to_file("res://src/levels/hub/hub.tscn")),
			_button(tr("menu.court"), func() -> void:
				get_tree().change_scene_to_file("res://src/levels/astres_morts/cour_des_astres_morts.tscn")),
			_credits_entry()]
	# Mode Entraînement (outil de test, `practice_rules.gd`) : seulement depuis l'éditeur, jamais dans un export ; un
	# petit cartouche « TEST » le distingue des vrais modes de jeu (et rien d'or : l'or est réservé aux récompenses)
	if PracticeRules.available(OS.has_feature("editor")):
		var practice := _button(tr("menu.practice"), _start_practice)
		practice.name = "PracticeButton"
		practice.add_child(_tag(tr("menu.practice_tag")))
		extras.append(practice)
	for b: Button in extras:
		_secondary(b)
		extra_row.add_child(b)
	box.add_child(extra_row)
	# Coop en réseau, PROVISOIRE (plan multijoueur E10a) : même grille. « Héberger » ouvre le salon de l'hôte ;
	# « Rejoindre… » demande l'adresse de l'hôte.
	var net_row := HBoxContainer.new()
	net_row.name = "NetRow"
	net_row.add_theme_constant_override("separation", SECONDARY_GAP)
	for pair in [["NetHostButton", tr("menu.net_host"), "host"], ["NetJoinButton", tr("menu.net_join"), "join"]]:
		var nb := _button(str(pair[1]), _open_net.bind(str(pair[2])))
		nb.name = str(pair[0])
		_secondary(nb)
		net_row.add_child(nb)
	box.add_child(net_row)
	if UiTheme.is_celeste():
		_style_menu_column(box)
	_wire_menu_feedback(box)
	# Statistiques du profil : pied de page discret au-dessus de la version (plus dans la colonne du menu)
	_stats = _label("", 18, Color(IVORY_DIM, 0.62))
	_stats.name = "StatsLabel"
	_stats.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	add_child(_stats)
	_stats.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	_stats.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_stats.offset_left = 16.0
	_stats.offset_right = 1016.0
	_stats.offset_top = -66.0
	_stats.offset_bottom = -42.0
	_main_box.visibility_changed.connect(func() -> void: _stats.visible = _main_box.visible)
	_show_stats()
	# Aide des touches en bas à droite : clavier ou manette selon le dernier appareil utilisé
	_hints = _key_hints()
	add_child(_hints)
	_main_box.visibility_changed.connect(func() -> void: _hints.visible = _main_box.visible)
	# Version du build (testeurs) en bas à gauche : version, build et data_version
	var version := _label(BuildInfo.label(build_info, GameData.data_version, tr("menu.version_label")), 14, Color(IVORY_DIM, 0.5))
	version.name = "VersionLabel"
	version.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	add_child(version)
	version.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	version.grow_vertical = Control.GROW_DIRECTION_BEGIN
	version.offset_left = 16.0
	version.offset_right = 616.0
	version.offset_top = -40.0
	version.offset_bottom = -14.0
	_main_box.visibility_changed.connect(func() -> void: version.visible = _main_box.visible)
	_show_data_notice()
	# Les écrans larges (choix du héros, options) reprennent toute la largeur, avec leur propre fond
	var relayout := func() -> void:
		center.anchor_right = 0.43 if _main_box.visible else 1.0
		var roster_open := _roster_panel != null and _roster_panel.visible
		_backdrop.texture = UiTheme.texture("bg_selection_heros" if roster_open else "bg_accueil")
		_backdrop.modulate = Color(0.55, 0.55, 0.6) if not _main_box.visible else Color.WHITE
		_veil.visible = _main_box.visible
	_main_box.visibility_changed.connect(relayout)
	_roster_panel.visibility_changed.connect(relayout)
	_pvp_lobby = PvpLobbyScreen.new()
	add_child(_pvp_lobby)
	_pvp_lobby.connect("closed", func() -> void:
		MatchSettings.pvp_roster = []   # plus de partie en vue : l'arène lancée seule reprend ses valeurs d'essai
		_main_box.visible = true
		(_manches_button if str(MatchSettings.pvp_mode) == "manches" else _pvp_button).grab_focus())
	# Salon ouvert : plus d'illustration plein écran derrière (ni le héros peint), seulement le fond uni et son voile
	_pvp_lobby.visibility_changed.connect(func() -> void: _backdrop.visible = not _pvp_lobby.visible)
	# Règle du mode en une ligne, en bas à droite, quand l'entrée « Débordement (2v2) » a le focus
	var pvp_hint := _label(tr("menu.debordement_hint"), 18, Color(UiTheme.IVORY, 0.8))
	pvp_hint.name = "PvpHint"
	pvp_hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	add_child(pvp_hint)
	pvp_hint.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	pvp_hint.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	pvp_hint.grow_vertical = Control.GROW_DIRECTION_BEGIN
	pvp_hint.offset_left = -900.0
	pvp_hint.offset_right = -32.0
	pvp_hint.offset_top = -92.0
	pvp_hint.offset_bottom = -62.0
	pvp_hint.visible = false
	_pvp_button.focus_entered.connect(func() -> void: pvp_hint.visible = _main_box.visible)
	_pvp_button.focus_exited.connect(func() -> void: pvp_hint.visible = false)
	_manches_button.focus_entered.connect(func() -> void:
		pvp_hint.text = tr("menu.manches_hint")
		pvp_hint.visible = _main_box.visible)
	_manches_button.focus_exited.connect(func() -> void: pvp_hint.visible = false)
	_pvp_button.focus_entered.connect(func() -> void: pvp_hint.text = tr("menu.debordement_hint"))
	_main_box.visibility_changed.connect(func() -> void:
		pvp_hint.visible = _main_box.visible and (_pvp_button.has_focus() or _manches_button.has_focus()))
	_pvp_lobby.connect("launch_requested", _start_pvp)
	# CA-02 : « Reprendre la partie » (s'il existe) a le focus à l'ouverture (navigation manette)
	(_resume_button if _resume_button != null else _tutorial_button).grab_focus.call_deferred()
	_play_intro()
	# Retour forcé d'une coop en réseau (refus, hôte parti, partie finie) : le message s'affiche à l'arrivée
	var notice := NetSession.take_notice()
	var session := NetSession.find(get_tree())
	if not notice.is_empty():
		_main_box.visible = false
		_net_panel.call("show_notice", notice)
	elif session != null and bool(session.call("is_in_lobby")):
		# « Rejouer ensemble » après une partie en ligne : la session est restée ouverte, son salon s'ouvre ici
		_main_box.visible = false
		_net_panel.call("open_lobby", session)
	# Retour de l'écran de fin PvP par « Salon » : le salon 2v2 se rouvre avec les mêmes choix
	if str(MatchSettings.menu_screen) == "pvp_lobby":
		MatchSettings.menu_screen = ""
		if _main_box.visible:
			_open_pvp_lobby(false, str(MatchSettings.pvp_mode))
	# Lancement par la ligne de commande (`-- --net=host`, `-- --net=join:IP`, `--bot`) : seulement dans le jeu, et pas au
	# retour d'une partie en ligne (session restée ouverte : son salon vient d'être rouvert)
	if get_tree().current_scene == self and (session == null or not bool(session.call("is_online"))):
		_launch_from_command_line.call_deferred()


## Coop en réseau par arguments (`src/net/net_launch.gd`) ; rien sans `--net=…`.
func _launch_from_command_line() -> void:
	var opts := NetLaunch.parse_args(OS.get_cmdline_user_args())
	if str(opts["net"]) == "":
		return
	var session := NetLaunch.start(get_tree(), opts)
	_main_box.visible = false
	_net_panel.set("session", session)
	if str(opts["net"]) == "host":
		_net_panel.call("open_host", str(opts["mode"]))
	else:
		_net_panel.call("open_join")
		(_net_panel.get_node("Address") as LineEdit).text = str(opts["address"])
		_net_panel.call("_bind", session)


## Ouvre le salon réseau : `kind` = "host" (héberger ; tranche rapide par défaut, réglable dans le salon) ou "join"
## (saisir l'adresse).
func _open_net(kind: String) -> void:
	Audio.play("menu_mode_pick")
	_main_box.visible = false
	if kind == "host":
		_net_panel.call("open_host", "tranche")
	else:
		_net_panel.call("open_join")


## Écran de lancement (refait le 2026-11-15, demande de Juan David : « voir en plus grand les persos pour mieux
## apprécier les chara design », « une légère description, quel genre de combattant c'est ») : à gauche les héros puis
## le mode, la difficulté et la graine ; au centre le modèle 3D du héros en pied, en grand (glisser pour le tourner) ;
## à droite sa fiche (rôle, style de combat, prise en main, stats, kit — `hero_sheet_model.gd`) ; en bas « Lancer ».
func _build_roster_panel() -> void:
	_roster_panel = Control.new()
	_roster_panel.name = "RosterPanel"
	add_child(_roster_panel)
	_roster_panel.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_shade = _side_shade(false)
	_roster_panel.add_child(_shade)
	_build_preview(_roster_panel)
	# grande taille d'interface (Options) : la colonne défile au lieu de déborder sur le héros
	var left_scroll := _vertical_scroll()
	_place(left_scroll, Rect2(0.025, 0.12, 0.225, 0.8))
	_roster_panel.add_child(left_scroll)
	var left := VBoxContainer.new()
	left.name = "Choices"
	left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	left.add_theme_constant_override("separation", 8)
	left_scroll.add_child(left)
	var header: Control = CelesteHeader.new()
	header.title_text = tr("menu.game_name")
	header.subtitle_text = tr("menu.select_hero_title")
	_place(header, Rect2(0.25, 0.0, 0.5, 0.11))
	_roster_panel.add_child(header)
	_header = header
	_roster_choices = VBoxContainer.new()
	_roster_choices.add_theme_constant_override("separation", 6)
	left.add_child(_roster_choices)
	var hero_group := ButtonGroup.new()
	for id: String in Roster.IDS:
		var data := Roster.data(id)
		var button: Button = HeroCard.new()
		button.custom_minimum_size = Vector2(0, 96)
		button.button_group = hero_group
		button.pressed.connect(_select_hero.bind(id))
		button.call("setup", id, str(data.get("name", id)), str(data.get("role", "")), HeroPortraits.bust(id), Roster.COLORS[id])
		_roster_choices.add_child(button)
	_build_settings_panel()
	_build_sheet()
	# Étape 1 : « Choisir » sous le héros, « Retour » en haut à gauche. Étape 2 : « Lancer » et « Retour » sous les réglages.
	_choose_button = _button(tr("menu.choose"), _enter_settings)
	_choose_button.name = "ChooseButton"
	_choose_button.add_theme_font_size_override("font_size", 24)
	_choose_button.add_theme_font_override("font", UiFonts.celeste_title())
	for state in ["normal", "hover", "pressed", "focus", "disabled"]:
		_choose_button.add_theme_stylebox_override(state, UiTheme.celeste_primary(state))
	_place(_choose_button, Rect2(0.37, 0.9, 0.26, 0.07))
	_roster_panel.add_child(_choose_button)
	_back_hero = _button(tr("menu.back"), _close_roster)
	_back_hero.custom_minimum_size = Vector2(120, 40)
	_back_hero.add_theme_font_size_override("font_size", 18)
	_place(_back_hero, Rect2(0.025, 0.035, 0.09, 0.055))
	_roster_panel.add_child(_back_hero)
	var actions := HBoxContainer.new()
	actions.name = "Actions"
	actions.add_theme_constant_override("separation", 10)
	_place(actions, Rect2(0.56, 0.9, 0.4, 0.07))
	_roster_panel.add_child(actions)
	_actions_box = actions
	_launch_button = _button("", func() -> void: _play(_launch_mode))
	_launch_button.custom_minimum_size = Vector2(0, 56)
	_launch_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_launch_button.add_theme_font_size_override("font_size", 21)
	actions.add_child(_launch_button)
	_back_settings = _button(tr("menu.back"), _enter_hero)
	_back_settings.custom_minimum_size = Vector2(150, 56)
	actions.add_child(_back_settings)
	_actions_box.hide()
	_roster_panel.hide()


## Panneau des réglages (étape 2) : mode, carte, difficulté et graine, à droite du héros.
func _build_settings_panel() -> void:
	var panel := PanelContainer.new()
	panel.name = "SettingsPanel"
	panel.add_theme_stylebox_override("panel", UiTheme.celeste_panel(true, 22.0, 26))
	_place(panel, Rect2(0.56, 0.1, 0.4, 0.78))
	_roster_panel.add_child(panel)
	var scroll := _vertical_scroll()
	panel.add_child(scroll)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 10)
	scroll.add_child(box)
	var title := _label(tr("menu.settings_title"), UiTheme.heading_size(34), Color(0.92, 0.92, 0.96))
	title.theme_type_variation = &"HeaderLabel"
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	box.add_child(title)
	box.add_child(_build_launch_settings())
	_settings_panel = panel
	panel.hide()


## Étape 1 → 2 : petite impulsion sur le plateau, puis le héros glisse à gauche et les réglages apparaissent.
func _enter_settings() -> void:
	if _hero_locked(_preview_id) or _phase == "settings":
		return
	_seed_error.hide()
	Audio.play("hero_lock")
	HeroLockFx.play(_stage_ctl, Roster.COLORS.get(_preview_id, Color.WHITE))
	_phase = "settings"
	_header.call("set_subtitle", tr("menu.prepare_title"))
	_roster_choices.get_parent().get_parent().mouse_filter = Control.MOUSE_FILTER_IGNORE
	if _phase_tween != null:
		_phase_tween.kill()
	_settings_panel.modulate.a = 0.0
	_settings_panel.show()
	_actions_box.modulate.a = 0.0
	_actions_box.show()
	_phase_tween = create_tween().set_parallel(true).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	var duration := 0.5
	# impulsion du plateau : l'anneau s'illumine puis revient
	if _stage_ring != null:
		var ring := _stage_ring
		_phase_tween.tween_method(func(v: float) -> void: ring.set_shader_parameter("energy", v), 3.2, 1.4, 0.6)
	for node in [_choose_button, _back_hero, _sheet_panel(), _left_scroll()]:
		_phase_tween.tween_property(node, "modulate:a", 0.0, 0.25)
	_phase_tween.tween_property(_stage_ctl, "anchor_left", STAGE_SIDE_RECT.position.x, duration).set_delay(0.12)
	_phase_tween.tween_property(_stage_ctl, "anchor_right", STAGE_SIDE_RECT.end.x, duration).set_delay(0.12)
	_phase_tween.tween_property(_settings_panel, "modulate:a", 1.0, 0.35).set_delay(0.3)
	_phase_tween.tween_property(_actions_box, "modulate:a", 1.0, 0.35).set_delay(0.3)
	_shade.texture = _shade_texture(true)
	_phase_tween.chain().tween_callback(func() -> void:
		for node in [_choose_button, _back_hero, _sheet_panel(), _left_scroll()]:
			node.hide()
		_launch_button.grab_focus())


## Étape 2 → 1 : les réglages se retirent, le héros revient au centre, la liste et la fiche reparaissent.
func _enter_hero() -> void:
	if _phase == "hero":
		return
	_phase = "hero"
	_header.call("set_subtitle", tr("menu.select_hero_title"))
	if _phase_tween != null:
		_phase_tween.kill()
	for node in [_choose_button, _back_hero, _sheet_panel(), _left_scroll()]:
		node.modulate.a = 0.0
		node.show()
	_phase_tween = create_tween().set_parallel(true).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	_phase_tween.tween_property(_settings_panel, "modulate:a", 0.0, 0.2)
	_phase_tween.tween_property(_actions_box, "modulate:a", 0.0, 0.2)
	_phase_tween.tween_property(_stage_ctl, "anchor_left", HERO_RECT.position.x, 0.5)
	_phase_tween.tween_property(_stage_ctl, "anchor_right", HERO_RECT.end.x, 0.5)
	for node in [_choose_button, _back_hero, _sheet_panel(), _left_scroll()]:
		_phase_tween.tween_property(node, "modulate:a", 1.0, 0.35).set_delay(0.25)
	_shade.texture = _shade_texture(false)
	_phase_tween.chain().tween_callback(func() -> void:
		_settings_panel.hide()
		_actions_box.hide()
		_left_scroll().mouse_filter = Control.MOUSE_FILTER_STOP
		_choose_button.grab_focus())


func _sheet_panel() -> Control:
	return _roster_panel.get_node("HeroSheet")


func _left_scroll() -> Control:
	return _roster_choices.get_parent().get_parent()


## Ancre `node` sur une fraction de l'écran (x, y, largeur, hauteur entre 0 et 1) : la mise en page suit la taille
## de l'interface et le format de l'écran.
func _place(node: Control, frac: Rect2) -> void:
	node.anchor_left = frac.position.x
	node.anchor_top = frac.position.y
	node.anchor_right = frac.end.x
	node.anchor_bottom = frac.end.y
	node.offset_left = 0
	node.offset_top = 0
	node.offset_right = 0
	node.offset_bottom = 0


## Défilement vertical seulement (contenu plus haut que sa place, grande taille d'interface).
func _vertical_scroll() -> ScrollContainer:
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.vertical_scroll_mode = ScrollContainer.SCROLL_MODE_AUTO
	return scroll


## Voile sur le fond : sombre sous les colonnes de texte, transparent au centre où se tient le héros.
func _side_shade(settings: bool) -> TextureRect:
	var shade := TextureRect.new()
	shade.name = "Shade"
	shade.texture = _shade_texture(settings)
	shade.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	shade.stretch_mode = TextureRect.STRETCH_SCALE
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	return shade


## Dégradé seul, pour changer l'ombre sans créer de nœud (un TextureRect jetable restait orphelin, 2026-11-27).
func _shade_texture(settings: bool) -> GradientTexture2D:
	var gradient := Gradient.new()
	if settings:
		gradient.offsets = PackedFloat32Array([0.0, 0.45, 0.55, 1.0])
		gradient.colors = PackedColorArray([Color(0, 0, 0, 0.25), Color(0, 0, 0, 0.05), Color(0, 0, 0, 0.7), Color(0, 0, 0, 0.88)])
	else:
		gradient.offsets = PackedFloat32Array([0.0, 0.22, 0.32, 0.66, 0.74, 1.0])
		gradient.colors = PackedColorArray([Color(0, 0, 0, 0.82), Color(0, 0, 0, 0.62), Color(0, 0, 0, 0.0),
				Color(0, 0, 0, 0.0), Color(0, 0, 0, 0.6), Color(0, 0, 0, 0.82)])
	var texture := GradientTexture2D.new()
	texture.gradient = gradient
	texture.width = 256
	texture.height = 4
	return texture


## Réglages de la partie, sous les héros : mode, difficulté (avec sa description) et graine.
func _build_launch_settings() -> VBoxContainer:
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 5)
	column.add_child(_tech(_left(_label(tr("menu.mode"), 18, Color(0.95, 0.85, 0.6)))))
	var mode_group := ButtonGroup.new()
	for mode: String in LaunchModel.MODES:
		var b := _button(LaunchModel.MODES[mode], _pick_mode.bind(mode))
		b.custom_minimum_size = Vector2(0, 40)
		b.add_theme_font_size_override("font_size", 18)
		UiTheme.compact_button(b, 6)
		b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		b.toggle_mode = true
		b.button_group = mode_group
		column.add_child(b)
		_mode_buttons[mode] = b
	_build_map_choice(column)
	column.add_child(_tech(_left(_label(tr("menu.difficulty"), 18, Color(0.95, 0.85, 0.6)))))
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var row := HFlowContainer.new()   # passe à la ligne quand l'interface est grande
	row.add_theme_constant_override("h_separation", 4)
	row.add_theme_constant_override("v_separation", 4)
	column.add_child(row)
	var difficulty_group := ButtonGroup.new()
	for id: String in DifficultyRules.ids(waves):
		var b := _button(str(DifficultyRules.level(waves, id).get("label", id)), _set_difficulty.bind(id))
		b.custom_minimum_size = Vector2(0, 40)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.add_theme_font_size_override("font_size", 18)
		UiTheme.compact_button(b)
		b.toggle_mode = true
		b.button_group = difficulty_group
		row.add_child(b)
		_difficulty_buttons[id] = b
	_difficulty_info = _left(_label("", 18, Color(0.82, 0.84, 0.9)))
	_difficulty_info.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_difficulty_info.custom_minimum_size = Vector2(0, 36)
	column.add_child(_difficulty_info)
	column.add_child(_tech(_left(_label(tr("menu.seed"), 18, Color.WHITE))))
	_seed_edit = LineEdit.new()
	_seed_edit.placeholder_text = tr("menu.seed_hint")
	_seed_edit.custom_minimum_size = Vector2(0, 36)
	_seed_edit.add_theme_font_size_override("font_size", 18)
	column.add_child(_seed_edit)
	_seed_error = _left(_label("", 18, Color(1, 0.4, 0.35)))
	_seed_error.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_seed_error.visible = false
	column.add_child(_seed_error)
	_seed_edit.text_changed.connect(func(_text: String) -> void: _seed_error.hide())
	return column


## Carte de la partie (2026-11-25) : un bouton par carte avec son moment de la journée, description dessous.
func _build_map_choice(column: VBoxContainer) -> void:
	column.add_child(_tech(_left(_label(tr("menu.map"), 18, Color(0.95, 0.85, 0.6)))))
	var maps: Dictionary = GameData.get_domain("arena_maps")
	var row := HFlowContainer.new()
	row.name = "MapChoice"
	row.add_theme_constant_override("h_separation", 4)
	row.add_theme_constant_override("v_separation", 4)
	column.add_child(row)
	var group := ButtonGroup.new()
	for id: String in MapCatalog.ids(maps):
		var m := MapCatalog.entry(maps, id)
		var b := _button(tr("map.button") % [tr(str(m.get("label_key", id))), tr(str(m.get("time_key", "")))], _set_map.bind(id))
		b.name = "Map_" + id
		b.custom_minimum_size = Vector2(0, 40)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.add_theme_font_size_override("font_size", 18)
		UiTheme.compact_button(b)
		b.toggle_mode = true
		b.button_group = group
		row.add_child(b)
		_map_buttons[id] = b
	# l'illustration porte le nom et la description de la carte (audit du 2026-12-03 : panneau à moitié vide) ;
	# la ligne de texte reste pour la lecture d'écran et les tests, masquée
	column.add_child(_spacer(4))
	_map_vignette = MapVignette.new()
	_map_vignette.name = "MapVignette"
	column.add_child(_map_vignette)
	_map_info = _left(_label("", 18, Color(0.82, 0.84, 0.9)))
	_map_info.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_map_info.custom_minimum_size = Vector2(0, 18)
	_map_info.visible = false
	column.add_child(_map_info)


func _set_map(id: String) -> void:
	var maps: Dictionary = GameData.get_domain("arena_maps")
	MatchSettings.map = MapCatalog.resolve(maps, id)
	if _map_buttons.has(MatchSettings.map):
		(_map_buttons[MatchSettings.map] as Button).set_pressed_no_signal(true)
	_mark(_map_buttons, MatchSettings.map)
	var entry := MapCatalog.entry(maps, MatchSettings.map)
	_map_info.text = tr(str(entry.get("sub_key", "")))
	_map_vignette.call("show_map", MatchSettings.map, tr(str(entry.get("label_key", MatchSettings.map))),
			tr(str(entry.get("time_key", ""))), _map_info.text)


## Scène du héros, au centre et en grand : socle, anneau à la couleur du héros, lumière de contour de la même
## couleur, caméra qui cadre le héros en pied. La planche 2D peut remplacer le modèle (case à cocher dessous).
func _build_preview(parent: Control) -> void:
	var stage := Control.new()
	stage.name = "Stage"
	_place(stage, HERO_RECT)
	parent.add_child(stage)
	_stage_ctl = stage
	_watermark = HeroWatermark.new()
	stage.add_child(_watermark)
	_preview_frame = SubViewportContainer.new()
	_preview_frame.stretch = true
	_preview_frame.mouse_filter = Control.MOUSE_FILTER_STOP
	_preview_frame.gui_input.connect(_on_stage_input)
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
	viewport.msaa_3d = Viewport.MSAA_4X
	viewport.render_target_update_mode = SubViewport.UPDATE_WHEN_VISIBLE
	_preview_frame.add_child(viewport)
	_preview_stage = Node3D.new()
	viewport.add_child(_preview_stage)
	var environment := WorldEnvironment.new()
	environment.environment = Environment.new()
	environment.environment.background_mode = Environment.BG_CLEAR_COLOR
	environment.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.environment.ambient_light_color = Color(0.72, 0.76, 0.9)
	environment.environment.ambient_light_energy = 0.55
	_preview_stage.add_child(environment)
	var key := DirectionalLight3D.new()
	key.rotation_degrees = Vector3(-34, 152, 0)
	key.light_energy = 1.3
	_preview_stage.add_child(key)
	var fill := DirectionalLight3D.new()
	fill.rotation_degrees = Vector3(-12, -150, 0)
	fill.light_color = Color(0.6, 0.7, 1.0)
	fill.light_energy = 0.35
	_preview_stage.add_child(fill)
	_stage_rim = OmniLight3D.new()   # contour à la couleur du héros, derrière lui
	_stage_rim.position = Vector3(0, 1.3, 1.8)
	_stage_rim.omni_range = 4.0
	_stage_rim.light_energy = 0.9
	_preview_stage.add_child(_stage_rim)
	var ring := MeshInstance3D.new()   # plateau : flaque de lumière au sol, sans aucun cercle (2026-12-10)
	var quad := QuadMesh.new()
	quad.size = Vector2(2.7, 2.7)
	quad.orientation = PlaneMesh.FACE_Y
	ring.mesh = quad
	ring.position.y = 0.01
	_stage_ring = ShaderMaterial.new()
	_stage_ring.shader = load("res://assets/shaders/fx_light_pool.gdshader")
	ring.material_override = _stage_ring
	_preview_stage.add_child(ring)
	var camera := Camera3D.new()
	camera.position = Vector3(0, 1.12, -5.3)
	camera.fov = 30.0
	_preview_stage.add_child(camera)
	camera.look_at(Vector3(0, 0.95, 0))
	camera.current = true
	var under := HBoxContainer.new()
	under.alignment = BoxContainer.ALIGNMENT_CENTER
	under.add_theme_constant_override("separation", 18)
	under.anchor_left = 0.0
	under.anchor_right = 1.0
	under.anchor_top = 0.0
	under.anchor_bottom = 0.0
	under.offset_top = 6
	under.offset_bottom = 36
	stage.add_child(under)
	var hint := _label(tr("menu.rotate_hint"), 18, Color(0.75, 0.78, 0.86, 0.8))
	under.add_child(hint)
	var concept_toggle := CheckButton.new()
	concept_toggle.text = tr("menu.concept_art")
	concept_toggle.add_theme_font_size_override("font_size", 18)
	concept_toggle.toggled.connect(func(show_art: bool) -> void:
		_preview_frame.visible = not show_art
		_preview_art.visible = show_art
		hint.visible = not show_art)
	under.add_child(concept_toggle)


## Fiche du héros, à droite : nom, rôle, style de combat, prise en main, présentation, stats et kit.
func _build_sheet() -> void:
	_sheet_view = HeroSheetView.new()
	_place(_sheet_view, Rect2(0.715, 0.12, 0.26, 0.78))
	_sheet_view.anchor_bottom = _sheet_view.anchor_top   # la fiche épouse son contenu et grandit vers le bas
	_sheet_view.grow_vertical = Control.GROW_DIRECTION_END
	_roster_panel.add_child(_sheet_view)


## Remplit la fiche du héros affiché (composant partagé avec la coop : `hero_sheet_view.gd`).
func _fill_sheet(id: String) -> void:
	_sheet_view.show_hero(id)


func _preview_hero(id: String) -> void:
	_preview_id = Roster.valid_id(id)
	if is_instance_valid(_preview_model):
		_preview_model.free()
	var scene: PackedScene = Roster.MODELS.get(_preview_id,
		TripoSwap.scene(preload("res://assets/models/characters/chr_fantassin_anim.glb")))
	_preview_model = scene.instantiate() as Node3D
	_preview_model.scale *= Roster.model_scale(_preview_id)
	_preview_stage.add_child(_preview_model)
	if _preview_id == "severe":   # mêmes éclats d'obsidienne qu'en jeu, à la place des cornes du modèle
		var pieces := _preview_model.find_children("Fragment*", "MeshInstance3D", true, false)
		for i in pieces.size():
			(pieces[i] as MeshInstance3D).mesh = ObsidianShard.build(i, Roster.data("severe").get("crescent_shape", {}))
	if _preview_id == "fantassin":
		_fit_preview_sword(_preview_model)
	_preview_yaw = PI if _preview_id == "fantassin" else 0.0
	_preview_angle = 0.0
	_drag_yaw = 0.0
	_preview_model.rotation.y = _preview_yaw
	_play_rest_pose(_preview_model, _preview_id)
	var color: Color = Roster.COLORS.get(_preview_id, Color.WHITE)
	_stage_rim.light_color = color.lerp(Color.WHITE, 0.5)   # liseré à peine teinté : les cheveux gardent leur couleur
	_stage_ring.set_shader_parameter("color", Color(0.93, 0.9, 0.85).lerp(color, 0.25))
	var portrait := AtlasTexture.new()
	portrait.atlas = FANTASSIN_CONCEPT if _preview_id == "fantassin" else ROSTER_CONCEPT
	portrait.region = CONCEPT_REGIONS[_preview_id]
	_preview_art.texture = portrait
	_fill_sheet(_preview_id)
	_watermark.call("show_hero", str(Roster.data(_preview_id).get("name", _preview_id)), color)
	_refresh_launch()


## Pose de repos animée plutôt que la pose en T : la même que le héros au repos en jeu (`roster_animator.gd` >
## PROFILES > idle, ex. Demain-9 bras croisés) ; Fantassin : « posture/idle » (idle ancré du jeu).
func _play_rest_pose(model: Node3D, id: String) -> void:
	var profile: Dictionary = RosterAnimator.PROFILES.get(id, {})
	var playback := model.get_node_or_null("Rig/RosterMotion") as AnimationPlayer
	if playback == null and model.has_node("Rig"):
		playback = model.get_node("Rig").find_child("AnimationPlayer", true, false) as AnimationPlayer
	if playback != null and profile.has("idle") and playback.has_animation(profile["idle"]):
		playback.get_animation(profile["idle"]).loop_mode = Animation.LOOP_LINEAR
		playback.play(profile["idle"])
		return
	if id == "fantassin":   # posture de repos du jeu (idle ancré, `hero_animator.gd > install_posture`)
		var fp := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		var clip := HeroAnimator.install_posture(fp)
		CapeVivante.install(model, Roster.data("fantassin").get("cape", {}))   # cape à ressorts, comme en jeu
		if fp != null and fp.has_animation(clip):
			fp.play(clip)
			return
	for player: AnimationPlayer in model.find_children("*", "AnimationPlayer", true, false):
		for anim_name: StringName in player.get_animation_list():
			if str(anim_name).to_lower().contains("idle"):
				player.get_animation(anim_name).loop_mode = Animation.LOOP_LINEAR
				player.play(anim_name)
				return


## Épée du Fantassin comme en jeu (`player.gd` > `_fit_sword`) : lame d'énergie fine du GLB d'arme, à l'échelle de
## `fantassin.json` > `weapon.scale`, au lieu de la grande épée d'origine du modèle.
func _fit_preview_sword(model: Node) -> void:
	if bool(Roster.data("fantassin").get("weapon", {}).get("model_blade", false)):
		return   # épée du modèle v22 gardée, comme en jeu (`player.gd > _fit_sword`)
	var size: Array = Roster.data("fantassin").get("weapon", {}).get("scale", [1.0, 1.0, 1.0])
	var source := SWORD_MODEL.instantiate()
	var blade := source.find_child("Epee", true, false) as MeshInstance3D
	if blade == null and source is MeshInstance3D:
		blade = source as MeshInstance3D
	if blade != null:
		for mi: MeshInstance3D in model.find_children("Epee*", "MeshInstance3D", true, false):
			mi.mesh = blade.mesh
			mi.scale = Vector3(float(size[0]), float(size[1]), float(size[2]))
			for surface in mi.get_surface_override_material_count():
				mi.set_surface_override_material(surface, null)
	source.free()


## Glisser sur le héros le fait tourner ; relâché, il reprend son léger balancement autour de ce nouvel angle.
func _on_stage_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and (event as InputEventMouseButton).button_index == MOUSE_BUTTON_LEFT:
		_dragging = (event as InputEventMouseButton).pressed
	elif event is InputEventMouseMotion and _dragging:
		_drag_yaw += (event as InputEventMouseMotion).relative.x * 0.012


func _process(delta: float) -> void:
	if _roster_panel.visible and is_instance_valid(_preview_model):
		if not _dragging:
			_preview_angle += delta
		_preview_model.rotation.y = _preview_yaw + _drag_yaw + sin(_preview_angle) * 0.35


func audio_menu_theme() -> String:
	if is_instance_valid(_net_panel) and _net_panel.visible and str(_net_panel.get("view")) == "host":
		return "coop"
	if is_instance_valid(_roster_panel) and _roster_panel.visible:
		return "hero_select"
	if is_instance_valid(_pvp_lobby) and _pvp_lobby.visible:
		return "pvp_lobby"
	return "home"


## Ouvre l'écran de lancement sur le héros, le mode et la difficulté de la dernière partie.
func _open_launch() -> void:
	Audio.play("menu_mode_pick")
	_main_box.hide()
	_roster_panel.show()
	_reset_phase()
	_set_mode(_launch_mode)
	_set_map(MatchSettings.map)
	_set_difficulty(DifficultyRules.resolve(GameData.get_domain("arena_waves"), str(MatchSettings.difficulty)))
	_select_hero(MatchSettings.hero)
	_roster_choices.get_child(Roster.IDS.find(_preview_id)).grab_focus()


## Réouverture : retour à l'étape 1, héros au centre, réglages masqués.
func _reset_phase() -> void:
	_phase = "hero"
	_header.call("set_subtitle", tr("menu.select_hero_title"))
	if _phase_tween != null:
		_phase_tween.kill()
	_stage_ctl.anchor_left = HERO_RECT.position.x
	_stage_ctl.anchor_right = HERO_RECT.end.x
	for node in [_choose_button, _back_hero, _sheet_panel(), _left_scroll()]:
		node.modulate.a = 1.0
		node.show()
	_settings_panel.hide()
	_actions_box.hide()
	_shade.texture = _shade_texture(false)


func _hero_locked(id: String) -> bool:
	return MetaModel.hero_locked(id, ProfileService.profile.get("unlocks", []), GameData.get_domain("meta"))


## Montre le héros et, s'il est débloqué, le retient pour la partie (même mémoire que le Vestiaire du hub).
func _select_hero(id: String) -> void:
	_preview_hero(id)
	(_roster_choices.get_child(Roster.IDS.find(_preview_id)) as Button).set_pressed_no_signal(true)
	if _hero_locked(_preview_id):
		return
	MatchSettings.hero = _preview_id
	ProfileService.select_hero(MatchSettings.hero)
	_refresh_launch()


func _pick_mode(mode: String) -> void:
	Audio.play("menu_mode_pick")
	_set_mode(mode)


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
	if _choose_button != null:
		_choose_button.disabled = _hero_locked(_preview_id)
	if _hero_locked(_preview_id):
		_launch_button.disabled = true
		_launch_button.text = tr("meta.locked") % MetaModel.hero_challenge_label(_preview_id, GameData.get_domain("meta"))
		return
	var waves: Dictionary = GameData.get_domain("arena_waves")
	_launch_button.disabled = false
	_launch_button.text = tr("menu.launch") % [Roster.data(_preview_id).get("name", _preview_id),
			str(DifficultyRules.level(waves, str(MatchSettings.difficulty)).get("label", ""))]


## Sélection lisible sans la couleur seule : barre à gauche du bouton enfoncé (cadre du thème) et texte doré ; plus de
## losange devant le texte depuis la refonte du 2026-12-14.
func _mark(buttons: Dictionary, selected: String) -> void:
	for id: String in buttons:
		var b: Button = buttons[id]
		var base := str(b.get_meta("label", b.text))
		b.set_meta("label", base)
		b.text = base
		for key in ["font_pressed_color", "font_hover_pressed_color"]:
			b.add_theme_color_override(key, Color(1.0, 0.86, 0.5))


## Bouton « Crédits » de la ligne secondaire (à côté du hub et de la Cour) : l'ordre validé de l'accueil ne change pas.
func _credits_entry() -> Button:
	_credits_button = _button(tr("menu.credits"), _open_credits)
	_credits_button.name = "CreditsButton"
	return _credits_button


func _open_credits() -> void:
	_main_box.visible = false
	_credits.visible = true
	_credits.call("focus_first")


func _close_credits() -> void:
	_credits.visible = false
	_main_box.visible = true
	_credits_button.grab_focus()


func _close_roster() -> void:
	_roster_panel.hide()
	_main_box.show()
	_hero_button.grab_focus()


func _unhandled_input(event: InputEvent) -> void:
	if _roster_panel.visible and event.is_action_pressed("ui_cancel"):
		if _phase == "settings":
			_enter_hero()
		else:
			_close_roster()
		get_viewport().set_input_as_handled()


func _resume() -> void:
	var data: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	if data.is_empty():
		_seed_error.text = tr("menu.partie_suspendue_illisible_ou")
		_seed_error.visible = true
		if _resume_button:
			_resume_button.queue_free()
		return
	MatchSettings.mode = str(data.get("mode", "complete"))
	MatchSettings.seed = int(data.get("seed", 0))
	MatchSettings.hero = Roster.valid_id(str(data.get("hero", "fantassin")))
	MatchSettings.resume = data
	MatchSettings.map = MapCatalog.resolve(GameData.get_domain("arena_maps"), str(data.get("map", "cour")))
	NetSession.use_offline(get_tree())   # solo : pair hors ligne, aucune socket (plan multijoueur E09b)
	LoadingScreen.launch(get_tree(), MapCatalog.scene(GameData.get_domain("arena_maps"), MatchSettings.map), LoadingScreen.solo_info())


func _play(mode: String) -> void:
	var parsed := LaunchModel.parse_seed(_seed_edit.text)
	if not bool(parsed["ok"]):
		_seed_error.text = str(parsed["error"])
		_seed_error.show()
		return
	_seed_error.hide()
	var seed := int(parsed["seed"])
	if ProfileService.has_suspend():
		# R12 : lancer une nouvelle partie abandonne la partie suspendue — après confirmation
		var d: Control = ConfirmDialog.ask(self, tr("hub.la_partie_suspendue_sera"), tr("hub.lancer_quand_meme"), tr("confirm.cancel"))
		d.connect("confirmed", func() -> void:
			ProfileService.take_suspend(-1, "")
			_start(mode, seed))
		return
	_start(mode, seed)


func _start(mode: String, seed: int) -> void:
	NetSession.use_offline(get_tree())   # solo : pair hors ligne, aucune socket (plan multijoueur E09b)
	MatchSettings.mode = mode
	MatchSettings.seed = seed
	MatchSettings.mutators = "auto"   # mutateurs tirés à la graine (GDD Mutateurs de partie)
	MatchSettings.intro = true   # arrivée des héros sur l'arène
	LoadingScreen.launch(get_tree(), MapCatalog.scene(GameData.get_domain("arena_maps"), MatchSettings.map), LoadingScreen.solo_info())


## Ouvre le salon 2v2 du Débordement : le héros du joueur en emplacement 1 (parmi ses héros débloqués), trois bots.
func _open_pvp_lobby(with_sound := true, mode := "debordement") -> void:
	MatchSettings.pvp_mode = mode
	if with_sound:
		Audio.play("menu_mode_pick")
	_skip_intro()
	_main_box.visible = false
	var playable: Array = []
	for id: String in Roster.IDS:
		if not _hero_locked(id):
			playable.append(id)
	# Choix du dernier lancement repris tels quels (bots « aléatoires » compris, héros du joueur compris)
	if (_pvp_lobby.get("choices") as Dictionary).is_empty() and not (MatchSettings.pvp_choices as Dictionary).is_empty():
		_pvp_lobby.set("choices", (MatchSettings.pvp_choices as Dictionary).duplicate())
	_pvp_lobby.call("open", str(MatchSettings.hero), playable)


## Lance le Débordement avec les équipes du salon (`players` au format de `MatchSettings.players`) : l'arène les lit
## dans `MatchSettings.pvp_roster`. Partie locale : pair hors ligne, ni reprise ni entraînement.
func _start_pvp(players: Array, choices: Dictionary) -> void:
	NetSession.use_offline(get_tree())
	_apply_pvp_settings(players, choices)
	var arena := MANCHES_ARENA if str(MatchSettings.pvp_mode) == "manches" else PVP_ARENA
	LoadingScreen.launch(get_tree(), arena, PvpLobbyModel.loading_info(players))


## Réglages d'une partie de Débordement lancée du salon (sans changer de scène). `choices` : choix bruts du salon,
## gardés pour le rouvrir tel quel. Graine de partie à 0 (tirée à chaque lancement) : la graine du salon ne sert qu'au
## tirage des héros, « Rejouer » ne rejoue donc pas la même partie.
func _apply_pvp_settings(players: Array, choices: Dictionary) -> void:
	MatchSettings.reset_players()
	MatchSettings.pvp_roster = players
	MatchSettings.pvp_choices = choices.duplicate()
	MatchSettings.seed = 0
	MatchSettings.mutators = "off"
	MatchSettings.intro = false
	MatchSettings.resume = {}
	MatchSettings.practice = false


## Mode Entraînement : arène de la carte choisie, sans vagues ni mutateurs, panneau F1 (`practice_panel.gd`).
func _start_practice() -> void:
	NetSession.use_offline(get_tree())
	MatchSettings.reset_players()
	MatchSettings.mode = "complete"
	MatchSettings.seed = 0
	MatchSettings.mutators = "off"
	MatchSettings.intro = false
	MatchSettings.resume = {}
	MatchSettings.practice = true
	LoadingScreen.launch(get_tree(), MapCatalog.scene(GameData.get_domain("arena_maps"), MatchSettings.map), LoadingScreen.solo_info())


func _show_stats() -> void:
	var st: Dictionary = (ProfileService.profile as Dictionary).get("stats", {})
	if st.is_empty() or int(st.get("played", 0)) <= 0:   # rien à montrer avant la première partie
		return
	var best := float(st.get("best_time", 0.0))
	_stats.text = tr("menu.parties_victoires_eliminations_meilleur") % [
		int(st.get("played", 0)), int(st.get("won", 0)), int(st.get("kills", 0)),
		("%d:%02d" % [int(best) / 60, int(best) % 60]) if best > 0.0 else "—", int(st.get("best_level", 0))]


## Données d'équilibrage cassées (GameData DEGRADED) : avertissement discret, une fois par lancement, au-dessus
## de la version, avec le nom des fichiers en cause (audit point 63). Ne bloque rien.
func _show_data_notice() -> void:
	if _data_notice_shown:
		return
	var text := GameData.degraded_notice(tr("menu.data_degraded"))
	if text.is_empty():
		return
	_data_notice_shown = true
	var notice := _label(text, 18, Color(1.0, 0.72, 0.45, 0.9))
	notice.name = "DataDegradedLabel"
	notice.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	notice.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(notice)
	notice.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	notice.grow_vertical = Control.GROW_DIRECTION_BEGIN
	notice.offset_left = 16.0
	notice.offset_right = 616.0
	notice.offset_top = -90.0
	notice.offset_bottom = -66.0
	_main_box.visibility_changed.connect(func() -> void: notice.visible = _main_box.visible)


func _label(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 4)
	return l


## Libellé aligné à gauche (colonnes de l'écran de lancement).
func _left(l: Label) -> Label:
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	return l


## Libellé court (titre de réglage) en police des libellés courts (Cinzel).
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


## Style d'interface nouveau (refonte AAA du 2026-12-10, analyse critique extérieure) : entrées principales en texte
## seul aligné à gauche (bandeau acier pâle au focus), liens secondaires en grille, sans case autour de chaque bouton.
func _style_menu_column(box: VBoxContainer) -> void:
	for child in box.get_children():
		if child is Button:
			var b := child as Button
			b.theme_type_variation = &"MenuItem"
			b.remove_theme_font_size_override("font_size")
			b.custom_minimum_size = Vector2(MENU_W, 56)
			b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		elif child is HBoxContainer or child is GridContainer:
			for b in child.get_children():
				if b is Button:
					(b as Button).theme_type_variation = &"MenuItemSmall"
					(b as Button).remove_theme_font_size_override("font_size")
					(b as Button).alignment = HORIZONTAL_ALIGNMENT_LEFT
	# « Quitter » plus discret au repos, sans changer sa place
	var quit := box.get_node_or_null("QuitButton") as Button
	if quit != null:
		quit.add_theme_color_override("font_color", Color(UiTheme.IVORY, 0.6))


## Lien secondaire : largeur fixe d'une colonne de la grille (les deux rangées s'alignent), texte plus petit.
func _secondary(b: Button) -> void:
	b.custom_minimum_size = Vector2(SECONDARY_W, 40)
	b.add_theme_font_size_override("font_size", 18)
	b.clip_text = true


## Logo : halo sombre derrière pour le détacher des arches, aligné sur la marge du menu.
func _logo() -> Control:
	var holder := Control.new()
	holder.name = "LogoHolder"
	holder.custom_minimum_size = LOGO_SIZE
	holder.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var halo := TextureRect.new()
	var g := Gradient.new()
	g.set_color(0, Color(0.02, 0.025, 0.035, 0.72))
	g.set_color(1, Color(0.02, 0.025, 0.035, 0.0))
	var tex := GradientTexture2D.new()
	tex.gradient = g
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(1.0, 0.5)
	halo.texture = tex
	halo.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	halo.stretch_mode = TextureRect.STRETCH_SCALE
	halo.mouse_filter = Control.MOUSE_FILTER_IGNORE
	holder.add_child(halo)
	halo.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	halo.offset_left = -80
	halo.offset_right = 80
	halo.offset_top = -50
	halo.offset_bottom = 50
	var title := TextureRect.new()
	title.name = "Logo"
	title.texture = UiTheme.texture("title")
	title.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	title.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT
	title.mouse_filter = Control.MOUSE_FILTER_IGNORE
	holder.add_child(title)
	title.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_logo_rect = holder
	return holder


## Filet entre entrées principales et liens secondaires : petit losange à gauche, trait ivoire qui s'estompe à droite.
func _separator() -> Control:
	var sep := Control.new()
	sep.name = "MenuSeparator"
	sep.custom_minimum_size = Vector2(MENU_W, 12)
	sep.mouse_filter = Control.MOUSE_FILTER_IGNORE
	sep.draw.connect(func() -> void:
		var y := sep.size.y * 0.5
		var r := 3.5
		var c := Color(UiTheme.IVORY, 0.45)
		sep.draw_colored_polygon(PackedVector2Array([Vector2(18, y - r), Vector2(18 + r, y), Vector2(18, y + r),
			Vector2(18 - r, y)]), c)
		var steps := 10
		for i in steps:
			var x0 := 30.0 + (sep.size.x - 30.0) * float(i) / steps
			var x1 := 30.0 + (sep.size.x - 30.0) * float(i + 1) / steps
			sep.draw_line(Vector2(x0, y), Vector2(x1, y), Color(UiTheme.IVORY, 0.4 * (1.0 - float(i) / steps)), 1.5))
	return sep


## Cartouche discret à droite d'un lien (ex. « TEST » sur l'Entraînement) : petites capitales dans un filet fin.
func _tag(text: String) -> Control:
	var tag := PanelContainer.new()
	tag.name = "Tag"
	tag.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var box := StyleBoxFlat.new()
	box.bg_color = Color(0, 0, 0, 0.35)
	box.border_color = Color(UiTheme.IVORY, 0.35)
	box.set_border_width_all(1)
	box.set_corner_radius_all(3)
	box.content_margin_left = 6
	box.content_margin_right = 6
	box.content_margin_top = 1
	box.content_margin_bottom = 1
	tag.add_theme_stylebox_override("panel", box)
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", 18)
	l.add_theme_color_override("font_color", Color(UiTheme.IVORY, 0.6))
	tag.add_child(l)
	# Placé une fois dans l'arbre, à sa taille minimale (thème connu), contre le bord droit du lien
	tag.ready.connect(func() -> void:
		tag.set_anchors_and_offsets_preset(Control.PRESET_CENTER_RIGHT, Control.PRESET_MODE_MINSIZE, 12))
	return tag


## Voile de lisibilité : dégradé horizontal sombre (82 % au bord gauche, nul à 46 % de la largeur) et dégradé bas.
func _menu_veil() -> Control:
	var veil := Control.new()
	veil.name = "MenuVeil"
	veil.mouse_filter = Control.MOUSE_FILTER_IGNORE
	veil.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	for horizontal: bool in [true, false]:
		var g := Gradient.new()
		var ink := Color(0.027, 0.035, 0.047)
		g.set_color(0, Color(ink, 0.82 if horizontal else 0.0))
		g.set_color(1, Color(ink, 0.0 if horizontal else 0.6))
		g.add_point(0.55 if horizontal else 0.45, Color(ink, 0.5 if horizontal else 0.12))
		var tex := GradientTexture2D.new()
		tex.gradient = g
		tex.fill_from = Vector2.ZERO
		tex.fill_to = Vector2(1, 0) if horizontal else Vector2(0, 1)
		var r := TextureRect.new()
		r.texture = tex
		r.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		r.stretch_mode = TextureRect.STRETCH_SCALE
		r.mouse_filter = Control.MOUSE_FILTER_IGNORE
		veil.add_child(r)
		r.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
		if horizontal:
			r.anchor_right = 0.46
		else:
			r.anchor_top = 0.8
	return veil


## Aide des touches (bas droite) : « Entrée  Valider » au clavier, « A  Valider » à la manette.
func _key_hints() -> Control:
	var row := HBoxContainer.new()
	row.name = "KeyHints"
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_theme_constant_override("separation", 8)
	_hint_cap = Label.new()
	_hint_cap.name = "HintKey"
	var cap := StyleBoxFlat.new()
	cap.bg_color = Color(0, 0, 0, 0.45)
	cap.border_color = Color(UiTheme.IVORY, 0.6)
	cap.set_border_width_all(1)
	cap.set_corner_radius_all(5)
	cap.content_margin_left = 8
	cap.content_margin_right = 8
	cap.content_margin_top = 1
	cap.content_margin_bottom = 2
	_hint_cap.add_theme_stylebox_override("normal", cap)
	_hint_cap.add_theme_font_size_override("font_size", 18)
	_hint_cap.add_theme_color_override("font_color", Color(UiTheme.IVORY, 0.9))
	row.add_child(_hint_cap)
	var what := _label(tr("menu.hint_confirm"), 18, Color(UiTheme.IVORY, 0.7))
	row.add_child(what)
	row.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	row.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	row.grow_vertical = Control.GROW_DIRECTION_BEGIN
	row.offset_left = -400.0
	row.offset_top = -52.0
	row.offset_right = -32.0
	row.offset_bottom = -22.0
	row.alignment = BoxContainer.ALIGNMENT_END
	_set_hint_device(false)
	return row


func _set_hint_device(pad: bool) -> void:
	if _hint_cap != null:
		_hint_cap.text = tr("menu.hint_key_pad") if pad else tr("menu.hint_key_keyboard")


## Un seul état actif : le survol de la souris déplace le focus (plus de double surbrillance survol + manette) ;
## appuyé : léger écrasement du bouton (0,97) puis retour, ≤ 0,15 s.
func _wire_menu_feedback(root: Node) -> void:
	for n in root.find_children("*", "Button", true, false):
		var b := n as Button
		b.mouse_entered.connect(func() -> void:
			if b.is_visible_in_tree() and not b.disabled:
				b.grab_focus())
		b.button_down.connect(func() -> void: _squash(b, 0.97))
		b.button_up.connect(func() -> void: _squash(b, 1.0))


func _squash(b: Button, to: float) -> void:
	if not b.is_inside_tree():
		return
	b.pivot_offset = b.size * 0.5
	var tw := b.create_tween()
	tw.tween_property(b, "scale", Vector2.ONE * to, 0.06 if to < 1.0 else 0.09)


## Apparition de l'accueil : logo en fondu puis entrées en cascade (≈ 0,7 s en tout) ; toute touche la termine.
## Rien en mode photosensible ni quand le titre est instancié par un test.
func _play_intro() -> void:
	if get_tree().current_scene != self or bool(Settings.gameplay.get("photosensitive", false)):
		return
	_intro = create_tween().set_parallel(true)
	var i := 0
	for c in _main_box.get_children():
		if not (c is CanvasItem):
			continue
		var item := c as CanvasItem
		item.modulate.a = 0.0
		var first := item == _logo_rect
		_intro.tween_property(item, "modulate:a", 1.0, 0.35 if first else 0.2).set_delay(0.0 if first else 0.12 + 0.045 * i)
		i += 1


func _skip_intro() -> void:
	if _intro != null and _intro.is_valid() and _intro.is_running():
		_intro.custom_step(10.0)


func _input(event: InputEvent) -> void:
	if event is InputEventJoypadButton or (event is InputEventJoypadMotion and absf((event as InputEventJoypadMotion).axis_value) > 0.5):
		_set_hint_device(true)
	elif event is InputEventKey or event is InputEventMouseButton:
		_set_hint_device(false)
	if event.is_pressed() and not event.is_echo():
		_skip_intro()


func _spacer(h: int) -> Control:
	var c := Control.new()
	c.custom_minimum_size = Vector2(0, h)
	return c
