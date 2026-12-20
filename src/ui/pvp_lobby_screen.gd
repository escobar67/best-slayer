extends Control
## Salon 2v2 local du Débordement, ouvert depuis l'accueil : « Veillée d'armes » (refonte AAA du 2026-12-18, choix A de
## Juan David, `design/ux/salon-pvp.md`). Le salon se passe dans la cour du Débordement, de nuit, devant une Brèche
## fermée (`pvp/pvp_lobby_stage.gd`) : mes deux héros d'un côté de la herse, les deux adversaires de l'autre, dans la
## lueur de leur Fanal. Un bot « aléatoire » reste une silhouette jusqu'au lancement.
##
## Règles inchangées depuis le lot 6 : deux équipes de deux emplacements, un héros par emplacement (le joueur, son allié
## bot, deux adversaires bots ; un bot peut rester « aléatoire »).
## Clavier et manette : haut / bas passent d'un emplacement au suivant puis à « Lancer », gauche / droite changent le
## héros de l'emplacement, « valider » sur un emplacement descend sur « Lancer ». Sur « Lancer », on MAINTIENT la touche
## (Entrée, A ou Start ; `hold_s`) : la mèche court de mon Fanal au leur, puis la herse s'enfonce, le cor sonne et la
## caméra s'engouffre dans la Brèche. Relâcher avant la fin annule. Échap / B revient. Souris : clic sur un emplacement
## (héros suivant), maintien du clic sur la mèche. Le focus s'ouvre sur « Lancer » : les choix par défaut sont jouables.
## Le salon n'écrit rien dans la partie : il émet `launch_requested(players, choices)` (`players` au format de
## `MatchSettings.players`, bots « aléatoires » déjà tirés d'après `roll_seed` ; `choices` = choix bruts, « random »
## compris, pour rouvrir le salon tel quel) ; l'accueil lance l'arène.
## Règles pures : `pvp_lobby_model.gd`. Tailles et réglages : `hud.json > pvp_menus > lobby`.
## Exemple : `var lobby := PvpLobbyScreen.new(); add_child(lobby); lobby.open("fantassin", ["fantassin", "breche"])`

signal launch_requested(players: Array, choices: Dictionary)
signal closed

const Model := preload("res://src/ui/pvp_lobby_model.gd")
const Parts := preload("res://src/ui/pvp_menu_parts.gd")
const HeroPortraits := preload("res://src/ui/hero_portraits.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const Keycap := preload("res://src/ui/pvp/pvp_keycap.gd")
const Fuse := preload("res://src/ui/pvp/pvp_fuse.gd")
const Stage := preload("res://src/ui/pvp/pvp_lobby_stage.gd")
const GameData := preload("res://src/core/game_data.gd")

## Choix courants : {emplacement: id de héros ou `Model.RANDOM`}. Posés avant `open` pour rouvrir le salon tel quel.
var choices: Dictionary = {}
## Héros que le joueur local peut prendre (débloqués) ; vide = tous.
var playable: Array = []
## Graine du tirage des bots « aléatoires » (héros seulement, pas la partie) ; 0 = tirée à l'ouverture du salon.
var roll_seed := 0
## Plaques par emplacement (boutons : focus, clic = héros suivant) et boutons (lus par les tests).
var cards := {}
var launch_button: Button
var back_button: Button
## Avancée du maintien de « Lancer », 0..1.
var hold := 0.0
## Décor 3D (absent sans affichage : tests sans écran).
var stage: Node3D

var _cfg: Dictionary = {}
var _hud: Control
var _view: SubViewportContainer
var _fuse: Control
var _fuse_cap: Control
var _order: Array = []
var _plates := {}
var _holding := false
var _igniting := false
var _fuse_tick := 0.0
var _flash: ColorRect
var _ally := Color8(188, 208, 230)
var _enemy := Color("#E8A25A")


func _ready() -> void:
	name = "PvpLobby"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP
	_cfg = Parts.settings("lobby")
	var colors: Dictionary = ((GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {}) as Dictionary).get("colors", {})
	_ally = Color(str(colors.get("ally", _ally.to_html(false))))
	_enemy = Color(str(colors.get("enemy", "#E8A25A")))
	# Salon : mon équipe en bleu, l'équipe adverse en rouge (choix de Juan David, 2026-12-19 ; `lobby.team_colors`)
	var team_colors: Dictionary = _cfg.get("team_colors", {})
	_ally = Color(str(team_colors.get("mine", _ally.to_html(false))))
	_enemy = Color(str(team_colors.get("theirs", _enemy.to_html(false))))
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
	_holding = false
	_igniting = false
	hold = 0.0
	_flash.modulate.a = 0.0
	_ensure_stage()
	if stage != null:
		stage.call("reset")
	_refresh()
	visible = true
	_fit.call_deferred()
	launch_button.grab_focus.call_deferred()


## Change le héros de l'emplacement `slot` (suivant : 1, précédent : −1).
func cycle(slot: int, step: int) -> void:
	if _igniting:
		return
	choices = Model.cycle(choices, slot, step, Roster.IDS, playable)
	Audio.play("pvp_lobby_swap")
	_refresh()


## Liste des joueurs que « Lancer » enverrait maintenant.
func players() -> Array:
	return Model.resolve(choices, roll_seed, Roster.IDS)


## Pose l'avancée du maintien (captures, essais).
func set_hold(k: float) -> void:
	hold = clampf(k, 0.0, 1.0)
	_apply_hold()


## Une seule demande : le bouton se désactive (un double appui ne lance pas deux fois) ; `open` le réarme.
func _launch() -> void:
	if launch_button.disabled:
		return
	launch_button.disabled = true
	launch_requested.emit(players(), choices.duplicate())


## Fin du maintien : silhouettes révélées, herse, cor, plongée de la caméra ; la demande part à la fin du plan.
func _ignite() -> void:
	if _igniting or launch_button.disabled:
		return
	_igniting = true
	_holding = false
	hold = 1.0
	_apply_hold()
	Audio.play("pvp_lobby_horn")
	var motion := _motion_allowed()
	var d := 0.25
	if stage != null:
		d = float(stage.call("ignite", motion))
	var photo := _photosensitive()
	var tw := create_tween()
	tw.tween_property(_flash, "modulate:a", 0.18 if photo else 0.55, 0.08)
	tw.tween_property(_flash, "modulate:a", 0.0, 0.3)
	tw.tween_interval(maxf(0.0, d - 0.38))
	tw.tween_callback(_launch)


func _close() -> void:
	if _igniting:
		return
	_holding = false
	hold = 0.0
	visible = false
	closed.emit()


## Emplacement dont la plaque a le focus, 0 sinon.
func focused_slot() -> int:
	for slot: int in cards:
		if (cards[slot] as Control).has_focus():
			return slot
	return 0


## Sur une plaque : gauche / droite = héros précédent / suivant, « valider » = aller sur « Lancer ». Sur « Lancer » :
## maintenir « valider » (ou Start) allume la mèche.
func _input(event: InputEvent) -> void:
	if not visible:
		return
	var device: Variant = Parts.device_of(event)
	if device != null:
		_set_pad(bool(device))
	if _igniting:
		if event.is_action("ui_accept") or event.is_action("ui_cancel"):
			get_viewport().set_input_as_handled()
		return
	var start := event is InputEventJoypadButton and (event as InputEventJoypadButton).button_index == JOY_BUTTON_START
	if start or (launch_button.has_focus() and event.is_action("ui_accept") and not event.is_echo()):
		get_viewport().set_input_as_handled()
		if event.is_pressed():
			if start:
				launch_button.grab_focus()
			_holding = true
		else:
			_holding = false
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


func _process(delta: float) -> void:
	if not visible or _igniting:
		return
	var hold_s := maxf(0.1, _num("hold_s", 0.8))
	if _holding and not launch_button.disabled:
		hold = minf(1.0, hold + delta / hold_s)
		_fuse_tick -= delta
		if _fuse_tick <= 0.0:
			_fuse_tick = 0.42
			Audio.play("pvp_lobby_fuse")
		if hold >= 1.0:
			_ignite()
			return
	else:
		_fuse_tick = 0.0
		hold = move_toward(hold, 0.0, delta * 2.5)
	_apply_hold()


func _apply_hold() -> void:
	if _fuse != null:
		_fuse.set("progress", hold)
		_fuse.set("active", launch_button.has_focus())
	if _fuse_cap != null:
		_fuse_cap.call("set_held", _holding or _igniting)
	if stage != null:
		stage.call("set_charge", hold)


func _num(key: String, fallback: float) -> float:
	return float(_cfg.get(key, fallback))


## Échelle de l'interface : 1 à 1080 px de haut.
func _k() -> float:
	return maxf(0.5, size.y / 1080.0) if size.y > 0.0 else 1.0


func _fit() -> void:
	if _hud == null:
		return
	var k := _k()
	_hud.scale = Vector2(k, k)
	_hud.size = size / k


func _motion_allowed() -> bool:
	var g := _gameplay_settings()
	return str(g.get("cinematic_camera", "full")) != "off"


func _photosensitive() -> bool:
	return bool(_gameplay_settings().get("photosensitive", false))


func _gameplay_settings() -> Dictionary:
	var settings := get_node_or_null("/root/Settings")
	return settings.get("gameplay") if settings != null and settings.get("gameplay") is Dictionary else {}


func _set_pad(pad: bool) -> void:
	for cap: Node in get_tree().get_nodes_in_group(Keycap.GROUP):
		if is_ancestor_of(cap):
			cap.call("set_pad", pad)


## Décor 3D, construit à la première ouverture (pas à l'accueil) ; jamais sans affichage (tests sans écran).
func _ensure_stage() -> void:
	if stage != null or DisplayServer.get_name() == "headless":
		return
	var vp := SubViewport.new()
	vp.own_world_3d = true
	vp.msaa_3d = Viewport.MSAA_4X
	vp.render_target_update_mode = SubViewport.UPDATE_WHEN_VISIBLE
	vp.audio_listener_enable_3d = false
	_view.add_child(vp)
	stage = Stage.new()
	vp.add_child(stage)


func _build() -> void:
	# Décor 3D plein écran, puis voiles de lecture (bas et côtés), puis l'interface à l'échelle 1080p
	_view = SubViewportContainer.new()
	_view.name = "Stage"
	_view.stretch = true
	_view.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_view)
	_view.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var backing := ColorRect.new()   # sans décor (tests) ou pendant sa construction : la nuit, pas un trou
	backing.color = Color("#07080b")
	backing.mouse_filter = Control.MOUSE_FILTER_IGNORE
	backing.show_behind_parent = true
	_view.add_child(backing)
	backing.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	for shade: Array in [[Vector2(0.5, 1.0), Vector2(0.5, 0.55), 0.82], [Vector2(0.0, 0.5), Vector2(0.34, 0.5), 0.55],
			[Vector2(1.0, 0.5), Vector2(0.7, 0.5), 0.5], [Vector2(0.5, 0.0), Vector2(0.5, 0.2), 0.45]]:
		add_child(_shade(shade[0], shade[1], float(shade[2])))
	_hud = Control.new()
	_hud.name = "Hud"
	_hud.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_hud)
	var m := _num("margin_px", 64)
	# En-tête : « 2 contre 2 », titre, règle du mode
	var head := VBoxContainer.new()
	head.add_theme_constant_override("separation", 2)
	head.position = Vector2(m, 48)
	_hud.add_child(head)
	var kicker := Parts.label(head, tr("pvp.lobby.kicker").to_upper(), int(_num("kicker_px", 16)), Color(Parts.INK, 0.62))
	kicker.add_theme_font_override("font", UiFonts.celeste_tech())
	kicker.add_theme_constant_override("outline_size", 0)
	_spaced(kicker, 5)
	var title := Parts.label(head, tr("pvp.lobby.title").to_upper(), int(_num("title_px", 60)), Parts.INK, true)
	_spaced(title, 9)
	_shadow(title)
	var sub := Parts.label(head, tr("pvp.lobby.subtitle"), int(_num("rule_px", 21)), Color(Parts.INK, 0.78))
	_shadow(sub)
	# Deux colonnes (`lobby.columns`, px à 1080p, retour de Juan David du 2026-12-19 : « où je suis, qui est qui, où
	# sont les bots ») : « Ton équipe » à gauche en bleu (ma plaque en tête, puis mon allié), « Adversaires » à droite en
	# rouge, alignés à droite. Chaque colonne : voile de sa couleur depuis le bord, titre et filet.
	var mine: Array = Model.team_slots("rouge")
	var theirs: Array = Model.team_slots("bleu")
	var cols: Dictionary = _cfg.get("columns", {})
	var top := float(cols.get("top", 262))
	var gap := float(cols.get("gap", 196))
	var head_h := float(cols.get("head_h", 44))
	for right: bool in [false, true]:
		_column(right, m, top, head_h + gap * 2.0, float(cols.get("veil_alpha", 0.3)))
	_plate(mine[0], Vector2(m, top + head_h), false, true)
	_plate(mine[1], Vector2(m, top + head_h + gap), false, false)
	_plate(theirs[0], Vector2(1920.0 - m, top + head_h), true, false)
	_plate(theirs[1], Vector2(1920.0 - m, top + head_h + gap), true, false)
	# Mèche (« Lancer ») en bas au centre
	launch_button = Button.new()
	launch_button.name = "LaunchButton"
	launch_button.text = ""
	launch_button.button_mask = 0   # clic de souris géré à part (maintien), voir _on_fuse_gui
	launch_button.focus_mode = Control.FOCUS_ALL
	_flat(launch_button)
	var fw := _num("fuse_w", 720)
	launch_button.custom_minimum_size = Vector2(fw, 104)
	launch_button.size = launch_button.custom_minimum_size
	launch_button.position = Vector2((1920.0 - fw) * 0.5, 1080.0 - 150.0)
	launch_button.pressed.connect(_launch)
	launch_button.gui_input.connect(_on_fuse_gui)
	launch_button.focus_entered.connect(func() -> void: _focus_stage(Model.LOCAL_SLOT))
	_hud.add_child(launch_button)
	var col := VBoxContainer.new()
	col.mouse_filter = Control.MOUSE_FILTER_IGNORE
	col.add_theme_constant_override("separation", 10)
	launch_button.add_child(col)
	col.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_fuse = Fuse.new()
	_fuse.set("ally", _ally)
	_fuse.set("enemy", _enemy)
	col.add_child(_fuse)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 14)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	col.add_child(row)
	var px := int(_num("label_px", 18)) + 3
	_caps_label(row, tr("pvp.lobby.hold"), px)
	_fuse_cap = Keycap.make(tr("end.key_replay"), tr("end.pad_replay"), 15)
	_fuse_cap.set("glow", _ally)
	row.add_child(_fuse_cap)
	_caps_label(row, tr("pvp.lobby.light_fuse"), px)
	# Aides en bas à droite : changer de héros, retour (vrai bouton, focus après « Lancer »)
	var hints := HBoxContainer.new()
	hints.name = "Hints"
	hints.alignment = BoxContainer.ALIGNMENT_END
	hints.add_theme_constant_override("separation", 30)
	hints.mouse_filter = Control.MOUSE_FILTER_IGNORE
	hints.position = Vector2(1920.0 - m - 520.0, 1080.0 - 92.0)
	hints.custom_minimum_size = Vector2(520, 40)
	hints.size = hints.custom_minimum_size
	_hud.add_child(hints)
	var hero_hint := HBoxContainer.new()
	hero_hint.add_theme_constant_override("separation", 10)
	hero_hint.mouse_filter = Control.MOUSE_FILTER_IGNORE
	hints.add_child(hero_hint)
	hero_hint.add_child(Keycap.make(tr("pvp.hint.key_sides"), tr("pvp.hint.pad_sides"), 15))
	Parts.label(hero_hint, tr("pvp.lobby.hint_hero"), int(_num("label_px", 18)), Color(Parts.INK, 0.82))
	back_button = Button.new()
	back_button.name = "BackButton"
	back_button.text = ""
	_flat(back_button)
	back_button.pressed.connect(_close)
	hints.add_child(back_button)
	var back_row := HBoxContainer.new()
	back_row.add_theme_constant_override("separation", 10)
	back_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	back_button.add_child(back_row)
	back_row.add_child(Keycap.make(tr("end.key_hub"), tr("end.pad_hub"), 15))
	var back_l := Parts.label(back_row, tr("menu.back"), int(_num("label_px", 18)), Color(Parts.INK, 0.82))
	back_button.custom_minimum_size = Vector2(120, 40)
	back_button.focus_entered.connect(func() -> void: back_l.add_theme_color_override("font_color", Parts.INK))
	back_button.focus_exited.connect(func() -> void: back_l.add_theme_color_override("font_color", Color(Parts.INK, 0.82)))
	back_button.resized.connect(func() -> void: back_row.position = Vector2(0, (back_button.size.y - back_row.size.y) * 0.5))
	# Éclair du lancement (léger en mode photosensibilité)
	_flash = ColorRect.new()
	_flash.color = _ally.lerp(Color.WHITE, 0.6)
	_flash.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_flash.modulate.a = 0.0
	add_child(_flash)
	_flash.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_wire_focus()


## Colonne d'une équipe (`right` : l'adverse) : voile de la couleur de l'équipe qui part du bord de l'écran, titre en
## capitales espacées et filet de couleur, à partir de `top` sur `height` px.
func _column(right: bool, m: float, top: float, height: float, veil_alpha: float) -> void:
	var accent := _enemy if right else _ally
	var g := Gradient.new()
	g.colors = PackedColorArray([Color(accent.darkened(0.55), veil_alpha), Color(accent.darkened(0.55), 0.0)])
	var tex := GradientTexture2D.new()
	tex.gradient = g
	tex.fill_from = Vector2(1.0 if right else 0.0, 0.5)
	tex.fill_to = Vector2(0.0 if right else 1.0, 0.5)
	tex.width = 64
	tex.height = 8
	var veil := TextureRect.new()
	veil.name = "Veil%s" % ("Theirs" if right else "Mine")
	veil.texture = tex
	veil.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	veil.stretch_mode = TextureRect.STRETCH_SCALE
	veil.mouse_filter = Control.MOUSE_FILTER_IGNORE
	veil.size = Vector2(m + 640.0, height + 40.0)
	veil.position = Vector2(1920.0 - veil.size.x if right else 0.0, top - 20.0)
	_hud.add_child(veil)
	var head := Parts.label(_hud, tr("pvp.lobby.team_theirs" if right else "pvp.lobby.team_mine").to_upper(),
		int(_num("team_px", 20)), accent.lightened(0.25))
	head.name = "Team%s" % ("Theirs" if right else "Mine")
	head.add_theme_font_override("font", UiFonts.celeste_tech())
	_spaced(head, 5)
	_shadow(head)
	head.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT if right else HORIZONTAL_ALIGNMENT_LEFT
	head.size = Vector2(560, 30)
	head.position = Vector2(1920.0 - m - 560.0 if right else m, top)
	var rule := ColorRect.new()
	rule.color = accent
	rule.mouse_filter = Control.MOUSE_FILTER_IGNORE
	rule.size = Vector2(560, 2)
	rule.position = Vector2(head.position.x, top + 32.0)
	_hud.add_child(rule)


## Plaque d'un emplacement à `at` (coin haut gauche, ou haut droit si `right`) : qui (« Vous », « Allié (bot) »…),
## nom du héros en Cormorant entre chevrons au focus, rôle, filet à la couleur de l'équipe, et au focus la bande des
## héros possibles (l'actuel éclairé, « ? » pour aléatoire).
func _plate(slot: int, at: Vector2, right: bool, big: bool) -> void:
	var card := Button.new()
	card.name = "Slot%d" % slot
	card.text = ""
	card.focus_mode = Control.FOCUS_ALL
	_flat(card)
	card.custom_minimum_size = Vector2(560, 180)
	card.size = card.custom_minimum_size
	card.position = at - Vector2(560 if right else 0, 0)
	card.pressed.connect(cycle.bind(slot, 1))
	card.mouse_entered.connect(card.grab_focus)
	_hud.add_child(card)
	cards[slot] = card
	var mine := Model.team(slot) == "rouge"
	var accent := _ally if mine else _enemy
	var box := VBoxContainer.new()
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_theme_constant_override("separation", 2)
	box.alignment = BoxContainer.ALIGNMENT_BEGIN
	card.add_child(box)
	box.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var align := HORIZONTAL_ALIGNMENT_RIGHT if right else HORIZONTAL_ALIGNMENT_LEFT
	var local := slot == Model.LOCAL_SLOT
	var who_text := tr(Model.slot_label_key(slot))
	var who := Parts.label(box, who_text.to_upper() if local else who_text,
		int(_num("who_px", 15)) + (4 if local else 0), accent.lightened(0.3) if local else Color(Parts.INK, 0.66))
	who.name = "Who%d" % slot
	who.horizontal_alignment = align
	who.add_theme_font_override("font", UiFonts.celeste_tech())
	_shadow(who)
	var name_row := HBoxContainer.new()
	name_row.alignment = BoxContainer.ALIGNMENT_END if right else BoxContainer.ALIGNMENT_BEGIN
	name_row.add_theme_constant_override("separation", 12)
	name_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_child(name_row)
	var npx := int(_num("name_px", 56) if big else _num("name_small_px", 42))
	var left := Parts.label(name_row, "‹", int(npx * 0.7), Color(accent, 0.9), true)
	var name_l := Parts.label(name_row, "", npx, Parts.INK, true)
	_spaced(name_l, 3)
	_shadow(name_l)
	var right_c := Parts.label(name_row, "›", int(npx * 0.7), Color(accent, 0.9), true)
	var role := Parts.label(box, "", int(_num("role_px", 19)), Color(Parts.INK, 0.78))
	role.horizontal_alignment = align
	_shadow(role)
	var bar_row := HBoxContainer.new()
	bar_row.alignment = name_row.alignment
	bar_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_child(bar_row)
	var bar := ColorRect.new()
	bar.color = accent
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bar.custom_minimum_size = Vector2(64, 2)
	bar_row.add_child(bar)
	var strip := HBoxContainer.new()
	strip.alignment = name_row.alignment
	strip.add_theme_constant_override("separation", 6)
	strip.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_child(strip)
	_plates[slot] = {"name": name_l, "role": role, "left": left, "right": right_c, "bar": bar, "strip": strip,
		"accent": accent, "big": big}
	card.focus_entered.connect(func() -> void:
		_focus_stage(slot)
		_style_plate(slot))
	card.focus_exited.connect(_style_plate.bind(slot))


func _style_plate(slot: int) -> void:
	var p: Dictionary = _plates[slot]
	var on: bool = (cards[slot] as Control).has_focus()
	(p["left"] as Control).modulate.a = 1.0 if on else 0.0
	(p["right"] as Control).modulate.a = 1.0 if on else 0.0
	(p["strip"] as Control).visible = on
	(p["bar"] as Control).custom_minimum_size = Vector2(140 if on else 64, 3 if on else 2)
	(p["name"] as Label).add_theme_color_override("font_color", Parts.INK if on else Color(Parts.INK, 0.86))


func _focus_stage(slot: int) -> void:
	if stage != null:
		stage.call("focus_slot", slot)


## Bande des héros possibles de `slot` : un buste par héros, « ? » pour aléatoire (bots), l'actuel éclairé.
func _fill_strip(slot: int) -> void:
	var p: Dictionary = _plates[slot]
	var strip: HBoxContainer = p["strip"]
	for c: Node in strip.get_children():
		c.queue_free()
	var opts := Model.options(slot, Roster.IDS, playable)
	var current := str(choices.get(slot, Model.RANDOM))
	var bpx := _num("bust_px", 48)
	for id: String in opts:
		var cell := PanelContainer.new()
		cell.mouse_filter = Control.MOUSE_FILTER_IGNORE
		cell.custom_minimum_size = Vector2(bpx, bpx)
		var sb := StyleBoxFlat.new()
		sb.bg_color = Color("#0d0f14")
		sb.set_border_width_all(1)
		sb.border_color = Color(p["accent"], 0.95) if id == current else Color(Parts.INK, 0.18)
		if id == current:
			sb.border_width_bottom = 3
		cell.add_theme_stylebox_override("panel", sb)
		strip.add_child(cell)
		if id == Model.RANDOM:
			var q := Parts.label(cell, "?", int(bpx * 0.55), Color(Parts.INK, 0.9 if id == current else 0.55), true)
			q.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
			q.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
		else:
			var tex := TextureRect.new()
			tex.texture = HeroPortraits.bust(id)
			tex.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
			tex.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
			tex.mouse_filter = Control.MOUSE_FILTER_IGNORE
			tex.modulate = Color.WHITE if id == current else Color(0.55, 0.55, 0.58)
			cell.add_child(tex)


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
	var drawn := {}
	for e: Dictionary in players():
		drawn[int(e.get("slot", 0))] = str(e.get("hero_id", ""))
	for slot: int in cards:
		var id := str(choices.get(slot, Model.RANDOM))
		var p: Dictionary = _plates[slot]
		if id == Model.RANDOM:
			(p["name"] as Label).text = tr("pvp.lobby.random").to_upper()
			(p["role"] as Label).text = tr("pvp.lobby.random_role")
		else:
			var data := Roster.data(id)
			(p["name"] as Label).text = str(data.get("name", id)).to_upper()
			(p["role"] as Label).text = str(data.get("role", ""))
		_fill_strip(slot)
		_style_plate(slot)
		if stage != null:
			stage.call("show_slot", slot, str(drawn.get(slot, id)) if id == Model.RANDOM else id, id == Model.RANDOM)
	_focus_stage(focused_slot() if focused_slot() != 0 else Model.LOCAL_SLOT)


## Souris sur la mèche : maintenir le clic allume, relâcher annule.
func _on_fuse_gui(event: InputEvent) -> void:
	if event is InputEventMouseButton and (event as InputEventMouseButton).button_index == MOUSE_BUTTON_LEFT:
		launch_button.grab_focus()
		_holding = (event as InputEventMouseButton).pressed and not _igniting
		accept_event()


func _flat(b: Button) -> void:
	for state: String in ["normal", "hover", "pressed", "focus", "disabled", "hover_pressed"]:
		b.add_theme_stylebox_override(state, StyleBoxEmpty.new())


func _caps_label(parent: Node, text: String, px: int) -> void:
	var l := Parts.label(parent, text.to_upper(), px, Color(Parts.INK, 0.92))
	l.add_theme_font_override("font", UiFonts.celeste_tech())
	_spaced(l, 3)
	_shadow(l)


## Espace entre les lettres (px), comme une gravure.
func _spaced(l: Label, px: int) -> void:
	var f := FontVariation.new()
	var base: Font = l.get_theme_font("font")
	f.base_font = base
	f.spacing_glyph = px
	l.add_theme_font_override("font", f)


func _shadow(l: Label) -> void:
	l.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.85))
	l.add_theme_constant_override("shadow_offset_x", 0)
	l.add_theme_constant_override("shadow_offset_y", 2)
	l.add_theme_constant_override("shadow_outline_size", 8)


## Voile dégradé (noir vers transparent) de `from` à `to` (coordonnées 0..1 de l'écran), opacité `alpha`.
func _shade(from: Vector2, to: Vector2, alpha: float) -> TextureRect:
	var g := Gradient.new()
	g.colors = PackedColorArray([Color(0.02, 0.025, 0.035, alpha), Color(0.02, 0.025, 0.035, 0.0)])
	var tex := GradientTexture2D.new()
	tex.gradient = g
	tex.fill_from = from
	tex.fill_to = to
	tex.width = 64
	tex.height = 64
	var r := TextureRect.new()
	r.texture = tex
	r.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	r.stretch_mode = TextureRect.STRETCH_SCALE
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	r.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	return r
