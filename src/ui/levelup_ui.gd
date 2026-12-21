extends CanvasLayer
## Écran d'amélioration (GDD Écran d'amélioration) : présente l'offre de 3 objets à chaque montée de niveau.
## Affichage seulement (ADR-0006) : le serveur de partie (`MatchServer`) tire l'offre, valide le choix et la relance ;
## l'écran envoie des DEMANDES et attend la confirmation (un seul envoi à la fois). La file, le titre « (1/2) »,
## la sélection et les textes viennent du modèle pur `levelup_model.gd`.
## Solo : ouverture immédiate et pause par `MatchServer.set_paused` (ADR-0011). Touches 1 / 2 / 3 (ou clic) pour
## choisir, R pour relancer (nombre limité par partie).
## Coop / PVP (plan multijoueur E05c ; GDD Multijoueur PVE, Améliorations, règles 1 à 15) : mode « bande ». La file
## est la réserve du serveur (offres tirées à la montée de niveau) ; `open_offer` (C, Souris 4, LB) l'ouvre en bande de
## cartes en bas de l'écran, sans voile ni pause, souris capturée : le héros bouge, attaque et dashe. Molette, ←/→,
## stick droit ou croix changent de carte, `open_offer` de nouveau, clic molette ou 1 / 2 / 3 prennent, R ou croix ↑
## MAINTENUS relancent, Échap / B remet en réserve. Elle s'ouvre seule à la mort du héros.

## L'écran s'affiche (`shown` vrai) ou se ferme : le HUD de combat s'efface en fondu dessous (audit point 42). Émis aux
## changements seulement (un enchaînement d'offres ne le réémet pas). Présentation locale, aucun état de partie.
signal screen_shown(shown: bool)

const UiTheme := preload("res://src/ui/ui_theme.gd")
const Fx := preload("res://src/core/fx.gd")
const GameData := preload("res://src/core/game_data.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const LevelupModel := preload("res://src/ui/levelup_model.gd")
const LevelupCard := preload("res://src/ui/levelup_card.gd")
const SettingsModel := preload("res://src/core/settings_model.gd")
const HudForgeSkin := preload("res://src/ui/hud_forge_skin.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")

## Emplacement du joueur en solo (compatibilité) ; l'écran sert l'emplacement du héros local, voir `_slot()`.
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
		return int(srv.call("rerolls_left", _slot())) if srv else 0

## État de l'écran (file, offre courante, demande en vol, sélection)
var model := LevelupModel.new()
## Faux : la réserve ne s'ouvre jamais seule (ni à la mort, ni à l'arrivée d'une offre). Les Manches de la Faille
## l'ouvrent elles-mêmes à la boutique (`manches_hud.gd`) : jamais de cartes par-dessus un combat en cours.
var auto_open := true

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
## Aide de l'écran solo (clé de assets/i18n/fr.po ; texte inchangé).
const HINT_KEY := "levelup.hint"
var _opened_ms := 0
var _last_press_ms := 0
var _is_unlocked := false
var _hint: Label
var _compare: Label
var _queue_label: Label
## Dernier état de verrou affiché (−1 inconnu, 0 libre, 1 verrouillé)
var _shown_locked := -1

# --- Mode « bande » (coop / PVP) ---
## Vrai quand l'écran est disposé en bande de cartes (multijoueur) ; faux : écran centré du solo.
var _band := false
## Réglages de la bande (progression.json > offer_band : maintien de la relance, stick droit).
var _band_cfg := {}
var _dim: ColorRect
var _center: CenterContainer
var _column: VBoxContainer
var _reroll_gauge: ProgressBar
## Geste du stick droit (LevelupModel.stick_step).
var _stick := {}
## Secondes de maintien de la relance, −1 si elle n'est pas tenue (règle 12 : maintien de `reroll_hold` s).
var _reroll_hold := -1.0
## Offres déjà prises dans la série affichée (titre « (2/3) »).
var _series_done := 0
## Filtres souris de l'écran solo, rendus si la disposition revient en solo.
var _solo_filters := {}
## Rangée de la bande et ses trois colonnes (créées à la première offre en coop).
var _band_row: HBoxContainer
var _band_left: VBoxContainer
var _band_cards_slot: VBoxContainer
var _band_right: VBoxContainer
var _band_detail: VBoxContainer
## Largeur des colonnes de titre et d'aide de part et d'autre des cartes (unités d'interface).
const BAND_SIDE_WIDTH := 250.0
## Bande : marge sous les cartes (au-dessus des icônes de compétence et de la barre de vie) et tailles de texte, en
## unités d'interface (×1,25 à l'échelle par défaut : ≥ 18 px à 1080p, GDD Maquette).
const BAND_BOTTOM := 190.0
const BAND_TITLE_SIZE := 24
const BAND_TEXT_SIZE := 16
## Dernier périphérique utilisé : vrai = manette (aide de la bande, GDD règle 15) ; manette lue pour le stick droit.
var _last_pad := false
var _pad_device := 0
## Aide de la bande recalculée seulement quand ce qu'elle affiche change (pas d'allocation à chaque image).
var _hint_pad := false
var _hint_rerolls := -1
var _hint_locked := -1
var _hint_dirty := true
## Secondes restantes du retour visuel « relance refusée » (jauge et aide), 0 = aucun.
var _denied_left := 0.0
## Serveur de partie résolu une fois (lu à chaque image par le HUD).
var _srv_cache: Node
## Menus modaux de la scène (groupe « ui_modal »), relus quand la bande est fermée.
var _modals: Array[Node] = []
## Dernier état annoncé par `screen_shown`.
var _screen_shown := false


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 10
	var progression := GameData.get_domain("progression")
	LOCK_MIN = float(progression.get("offer_lock_min", LOCK_MIN))
	LOCK_QUIET = float(progression.get("offer_lock_quiet", LOCK_QUIET))
	LOCK_MAX = float(progression.get("offer_lock_max", LOCK_MAX))
	_band_cfg = progression.get("offer_band", {})
	add_to_group(&"offer_screen")   # le menu pause s'ouvre par-dessus en solo (audit point 29)
	_build_ui()
	var settings := get_node_or_null(^"/root/Settings")
	if settings != null and settings.has_signal("bindings_changed"):
		settings.connect("bindings_changed", func() -> void: _hint_dirty = true)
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
	if srv != null and srv.has_signal("offer_reserved") and not srv.is_connected("offer_reserved", _on_offer_reserved):
		srv.connect("offer_reserved", _on_offer_reserved)
	if srv != null and srv.has_signal("offer_request_resolved") \
			and not srv.is_connected("offer_request_resolved", _on_request_resolved):
		srv.connect("offer_request_resolved", _on_request_resolved)


## Invité réseau (plan multijoueur E16a) : réponse de l'hôte à un choix envoyé depuis cet écran. Accepté : la suite
## comme un choix local ; refusé, l'offre reste ouverte (cartes déjà renvoyées par l'hôte si elles ont changé). Sans
## effet hors réseau (la réponse y est donnée tout de suite par `request_offer_choice`).
func _on_request_resolved(slot: int, offer_id: int, kind: String, accepted: bool, _reason: String) -> void:
	var srv := _server()
	if srv == null or srv.get("remote") == null or slot != _slot() or not _open or model.current.is_empty():
		return
	if int(model.current.get("id", -1)) != offer_id:
		return
	if kind == "choice" and accepted:
		_after_pick()


func _on_hero_died(hero: Node3D) -> void:
	if hero != _player:
		return
	if not _solo():
		if auto_open:
			_open_band_if_dead.call_deferred()   # règle 4 : la réserve s'ouvre seule à la mort, même pendant un boss
		return
	_open_if_allowed.call_deferred()


## Coop : une offre vient d'entrer dans la réserve du joueur local. Bande ouverte : le titre suit (« (1/3) ») ;
## héros à terre : la réserve s'ouvre seule (récompense de boss reçue pendant la mort, GDD Cas limites).
func _on_offer_reserved(slot: int, offer_id: int) -> void:
	if slot != _slot() or _solo():
		return
	if _open and not model.current.is_empty() and int(model.current.get("id", -1)) == offer_id:
		# Invité réseau : l'offre affichée revient de l'hôte avec de nouvelles cartes (relance acceptée)
		var info: Dictionary = _server().call("offer_info", offer_id)
		if info.get("items") is Array:
			model.set_items(offer_id, info["items"])
			_show_cards()
	if _open and _band:
		_refresh_header()
		return
	if auto_open:
		_open_band_if_dead.call_deferred()


## Ouvre la réserve en bande si elle n'est pas vide et rien n'est ouvert (Manches de la Faille : début de boutique,
## `manches_hud.gd`). Sans effet en solo.
func open_reserve(title := "") -> void:
	model.title_override = title
	if not _open and not _solo() and _reserve_count() > 0:
		_open_band()


func _open_band_if_dead() -> void:
	if not _open and _hero_dead() and _reserve_count() > 0:
		_open_band()


## Emplacement du héros local (plan multijoueur E05a : plus l'emplacement 1 en dur) ; 1 en solo ou sans héros.
func _slot() -> int:
	var own: Variant = _player.get("slot") if is_instance_valid(_player) else null
	return int(own) if own != null and int(own) >= 1 else SLOT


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
	_dim = dim
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.add_child(center)
	_center = center
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	center.add_child(column)
	_column = column
	_title = Label.new()
	_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_title.theme_type_variation = &"TitleLabel"
	_title.add_theme_font_size_override("font_size", 38)
	_title.add_theme_color_override("font_color", UiTheme.IVORY)
	_title.add_theme_color_override("font_outline_color", Color.BLACK)
	column.add_child(_title)
	if HudForgeSkin.enabled(GameData.get_domain("hud")):
		# v3 (maquette du 2026-12-14) : grand titre Cormorant encre, voile plus dense
		_title.add_theme_font_override("font", UiFonts.celeste_title())
		_title.add_theme_font_size_override("font_size", 56)
		_title.add_theme_color_override("font_color", Color8(237, 230, 214))
		_title.add_theme_constant_override("outline_size", 0)
		_title.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.8))
		_title.add_theme_constant_override("shadow_offset_y", 3)
		dim.color = Color(0.01, 0.012, 0.02, 0.84)
	# File (R7) : compteur des offres qui suivent celle-ci
	_queue_label = Label.new()
	_queue_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_queue_label.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	_queue_label.add_theme_color_override("font_color", UiTheme.GOLD)
	column.add_child(_queue_label)
	_cards = HBoxContainer.new()
	_cards.add_theme_constant_override("separation", 22)
	_cards.alignment = BoxContainer.ALIGNMENT_CENTER
	column.add_child(_cards)
	# Comparaison (R8) : stats du héros qui changent avec la carte survolée / sélectionnée
	_compare = Label.new()
	_compare.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_compare.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	_compare.add_theme_color_override("font_color", UiTheme.TEXT)
	_compare.custom_minimum_size = Vector2(0, 24)
	column.add_child(_compare)
	_hint = Label.new()
	_hint.text = _solo_hint()
	_hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_hint.modulate = Color(1, 1, 1, 0.7)
	column.add_child(_hint)
	_reroll_button = Button.new()
	_reroll_button.custom_minimum_size = Vector2(320, 44)
	_reroll_button.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	_reroll_button.pressed.connect(_reroll)
	column.add_child(_reroll_button)
	# Bande (coop) : jauge du maintien de la relance, sous l'aide
	_reroll_gauge = ProgressBar.new()
	_reroll_gauge.show_percentage = false
	_reroll_gauge.max_value = 1.0
	_reroll_gauge.custom_minimum_size = Vector2(220, 6)
	_reroll_gauge.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	_reroll_gauge.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_reroll_gauge.visible = false
	column.add_child(_reroll_gauge)


## Disposition de l'écran : centré avec voile (solo, inchangé) ou bande de cartes en bas, sans voile et transparente à
## la souris (coop : l'attaque au clic passe toujours, GDD règle 5).
## Bande : une seule rangée en bas de l'écran, [titre et file] [3 cartes] [aide], pour que rien ne monte au-dessus des
## pieds du héros (centre de l'écran libre, GDD règle 5) ; seule la carte choisie grandit (ses détails).
func _apply_layout(band: bool) -> void:
	if band == _band:
		return   # solo : l'écran construit par _build_ui n'est jamais retouché (AM-12)
	_band = band
	if band and _solo_filters.is_empty():
		for c: Control in [_root, _center, _column, _cards]:
			_solo_filters[c] = c.mouse_filter
	if band and _band_row == null:
		_build_band_row()
	_dim.visible = not band
	for c: Control in _solo_filters:
		c.mouse_filter = Control.MOUSE_FILTER_IGNORE if band else int(_solo_filters[c])
	_reroll_button.visible = not band
	_compare.visible = not band
	_title.add_theme_font_size_override("font_size", BAND_TITLE_SIZE if band else 38)
	_queue_label.add_theme_font_size_override("font_size", BAND_TEXT_SIZE if band else UiTheme.TEXT_SECONDARY_MIN)
	_cards.add_theme_constant_override("separation", 14 if band else 22)
	_band_row.visible = band
	_column.visible = not band
	if band:
		_hint.add_theme_font_size_override("font_size", BAND_TEXT_SIZE)
		for pair: Array in [[_title, _band_left], [_queue_label, _band_left], [_hint, _band_left],
				[_reroll_gauge, _band_left], [_cards, _band_cards_slot]]:
			(pair[0] as Control).reparent(pair[1], false)
		for l: Label in [_title, _queue_label, _hint]:
			l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			l.custom_minimum_size.x = BAND_SIDE_WIDTH
		for l: Label in [_title, _queue_label, _hint]:
			l.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
			# Lisible sur un décor chargé (pas de voile en coop) : contour noir, pleine opacité
			l.add_theme_color_override("font_outline_color", Color.BLACK)
			l.add_theme_constant_override("outline_size", 5)
		_hint.modulate = Color.WHITE
		_reroll_gauge.size_flags_horizontal = Control.SIZE_SHRINK_END
		# Bas de l'écran, au-dessus des compétences et de la barre de vie ; grandit vers le haut avec la carte choisie
		_center.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
		_center.offset_left = 0.0
		_center.offset_right = 0.0
		_center.offset_bottom = -BAND_BOTTOM
		_center.offset_top = _center.offset_bottom - 1.0
		_center.grow_vertical = Control.GROW_DIRECTION_BEGIN
	else:
		_hint.remove_theme_font_size_override("font_size")
		var order: Array[Control] = [_title, _queue_label, _cards, _compare, _hint, _reroll_button, _reroll_gauge]
		for i in order.size():
			if order[i].get_parent() != _column:
				order[i].reparent(_column, false)
			_column.move_child(order[i], i)
		for l: Label in [_title, _queue_label, _hint]:
			l.autowrap_mode = TextServer.AUTOWRAP_OFF
			l.custom_minimum_size.x = 0.0
			l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
			l.remove_theme_constant_override("outline_size")
		_hint.modulate = Color(1, 1, 1, 0.7)
		_center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
		_center.grow_vertical = Control.GROW_DIRECTION_BOTH


## Rangée de la bande (créée à la première offre en coop) : colonne gauche (titre, file), cartes, colonne droite (aide,
## jauge de relance), toutes alignées par le bas.
func _build_band_row() -> void:
	_band_row = HBoxContainer.new()
	_band_row.name = "BandRow"
	_band_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_band_row.add_theme_constant_override("separation", 18)
	_center.add_child(_band_row)
	_band_left = VBoxContainer.new()
	_band_cards_slot = VBoxContainer.new()
	_band_right = VBoxContainer.new()
	for box: VBoxContainer in [_band_left, _band_cards_slot, _band_right]:
		box.mouse_filter = Control.MOUSE_FILTER_IGNORE
		box.size_flags_vertical = Control.SIZE_SHRINK_END
		box.alignment = BoxContainer.ALIGNMENT_END
		box.add_theme_constant_override("separation", 4)
		if box == _band_cards_slot:
			_band_row.add_child(box)
			continue
		# Colonnes de texte posées sur un fond discret : lisibles devant le décor et les héros (pas de voile en coop)
		var plate := PanelContainer.new()
		plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
		plate.size_flags_vertical = Control.SIZE_SHRINK_END
		var style := StyleBoxFlat.new()
		style.bg_color = Color(UiTheme.INK, 0.62)
		style.set_corner_radius_all(6)
		style.set_content_margin_all(10.0)
		plate.add_theme_stylebox_override("panel", style)
		plate.add_child(box)
		_band_row.add_child(plate)
	# Texte complet de la carte choisie (à droite des cartes, jamais au-dessus du héros), puis l'aide
	_band_detail = VBoxContainer.new()
	_band_detail.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_band_detail.add_theme_constant_override("separation", 2)
	_band_right.add_child(_band_detail)


## Action qui ouvre la réserve (multijoueur) : `open_offer` (C, Souris 4, LB ; plan multijoueur E05b), déclarée par
## settings_model.gd ; repli sur le tableau de bord (`sheet`) seulement si l'InputMap ne la connaît pas.
static func open_action() -> StringName:
	return &"open_offer" if InputMap.has_action(&"open_offer") else &"sheet"


func _input(event: InputEvent) -> void:
	_note_device(event)
	if not _solo():
		_band_input(event)
		return
	if not _open:
		if model.pending_count() > 0 and InputMap.has_action(open_action()) \
				and event.is_action_pressed(open_action(), false, true):
			_open_next()
			get_viewport().set_input_as_handled()
		return
	# Menu pause (ou options) ouvert par-dessus : il prend toutes les touches, Échap compris (audit point 29)
	if _modal_open():
		return
	# Tant que c'est verrouillé, tout appui (clic, touche, bouton manette) prolonge le verrou et est absorbé
	if not _unlocked():
		if _is_press(event):
			_last_press_ms = Time.get_ticks_msec()
			get_viewport().set_input_as_handled()
		return
	# Relance : action remappable `offer_reroll` (clavier et manette, audit point 30)
	if event.is_action_pressed(&"offer_reroll", false, true):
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
		_:
			return
	get_viewport().set_input_as_handled()


## Coop / PVP : commandes de la bande (GDD Multijoueur PVE, « Touche proposée », règles 6 et 7). Seules les commandes
## de l'écran sont prises (et ignorées pendant le verrou anti-clic) ; Espace / A (saut), Y (Ultime), Maj (dash), clics
## gauche et droit et stick gauche passent toujours au héros (AM-04, AM-05, AM-06).
func _band_input(event: InputEvent) -> void:
	if _modal_open():
		return   # menu pause / options / boutique au premier plan : il reçoit Échap, R, C, 1/2/3… (remappage compris)
	if not _open:
		if event.is_action_pressed(open_action(), false, true) and _reserve_count() > 0:
			_open_band()
			get_viewport().set_input_as_handled()
		return
	if event.is_action_pressed(&"ui_cancel", false, true):
		shelve()   # Échap / B : toute la réserve reste en attente, avec les mêmes cartes (règle 8)
		get_viewport().set_input_as_handled()
		return
	var cmd := _band_command(event)
	if cmd == "":
		return
	get_viewport().set_input_as_handled()
	if cmd == "stick":
		return   # position mémorisée, gestes traités dans _process
	if cmd == "reroll_release":
		_reroll_hold = -1.0
		return
	if not _unlocked():
		_last_press_ms = Time.get_ticks_msec()   # le verrou compte le silence sur les seules commandes de l'écran
		return
	match cmd:
		"prev":
			_band_move(-1)
		"next":
			_band_move(1)
		"pick":
			_pick(model.selected)
		"pick_0", "pick_1", "pick_2":
			_pick(int(cmd.trim_prefix("pick_")))
		"reroll":
			if rerolls_left > 0:
				_reroll_hold = 0.0
			else:
				_deny_reroll()


## Commande de la bande portée par `event` ("" si ce n'est pas une commande de l'écran) : "prev", "next", "pick",
## "pick_0" à "pick_2", "reroll" (début du maintien), "reroll_release", "stick" (mouvement du stick de navigation).
func _band_command(event: InputEvent) -> String:
	var motion := event as InputEventJoypadMotion
	if motion != null:
		# Le stick de navigation est lu à chaque image (_nav_stick) ; l'événement est seulement retiré à la caméra
		return "stick" if motion.is_action(&"offer_next") or motion.is_action(&"offer_prev") else ""
	if event.is_action_pressed(open_action(), false, true):
		return "pick"
	if event.is_action_pressed(&"offer_prev", true, true):
		return "prev"
	if event.is_action_pressed(&"offer_next", true, true):
		return "next"
	if event.is_action_pressed(&"offer_reroll", false, true):
		return "reroll"
	if event.is_action_released(&"offer_reroll", true):
		return "reroll_release"
	var mb := event as InputEventMouseButton
	if mb != null and mb.pressed and mb.button_index == MOUSE_BUTTON_MIDDLE:
		return "pick"
	var key := event as InputEventKey
	if key != null and key.pressed and not key.echo:
		match key.physical_keycode:
			KEY_1, KEY_KP_1:
				return "pick_0"
			KEY_2, KEY_KP_2:
				return "pick_1"
			KEY_3, KEY_KP_3:
				return "pick_2"
	return ""


## Dernier périphérique utilisé (aide de la bande au clavier ou à la manette, GDD règle 15).
func _note_device(event: InputEvent) -> void:
	if event is InputEventJoypadButton or (event is InputEventJoypadMotion \
			and absf((event as InputEventJoypadMotion).axis_value) >= 0.5):
		_last_pad = true
		_pad_device = event.device
	elif event is InputEventKey or event is InputEventMouseButton:
		_last_pad = false


## Vrai si un menu modal (groupe « ui_modal » : menu pause, options, boutiques) est affiché : la bande lui laisse alors
## toutes les entrées.
func _modal_open() -> bool:
	if _modals.is_empty() or not _open:
		_modals = get_tree().get_nodes_in_group(&"ui_modal")   # relu bande fermée ; bande ouverte, liste gardée
	for node in _modals:
		if is_instance_valid(node) and (node as CanvasItem) != null and (node as CanvasItem).is_visible_in_tree():
			return true
	return false


## Position du stick qui sert à changer de carte, lue à chaque image dans l'état de la manette (un retour au centre
## manqué par les événements ne laisse jamais le stick « tenu ») ; 0 si la navigation n'est pas liée à un axe.
func _nav_stick() -> float:
	var settings := get_node_or_null(^"/root/Settings")
	var d: Dictionary = {}
	if settings != null:
		d = ((settings.get("bindings") as Dictionary).get("offer_next", {}) as Dictionary).get(SettingsModel.SLOT_PAD, {})
	else:
		d = SettingsModel.action_info("offer_next").get(SettingsModel.SLOT_PAD, {})
	if str(d.get("t", "")) != "axis":
		return 0.0
	return Input.get_joy_axis(_pad_device, int(d["c"]) as JoyAxis) * signf(float(d.get("v", 1)))


func _band_move(step: int) -> void:
	var before := model.selected
	_select(model.move_selection(step))
	if model.selected != before:
		Audio.play("card_hover")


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
func _process(delta: float) -> void:
	if not _open:
		return
	if _band:
		_band_process(delta)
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
	if _band:
		var rerolls := rerolls_left
		if _hint_dirty or int(locked) != _hint_locked or _last_pad != _hint_pad or rerolls != _hint_rerolls:
			_hint_dirty = false
			_hint_locked = int(locked)
			_hint_pad = _last_pad
			_hint_rerolls = rerolls
			if _denied_left <= 0.0:
				_hint.text = tr("offer.band_locked") if locked else _band_hint().replace("  ·  ", "\n")
		return
	_reroll_button.disabled = locked or rerolls_left <= 0
	_hint.text = tr("levelup.hint_locked") if not _unlocked() else _solo_hint()


## Bande : gestes du stick droit, maintien de la relance (jauge), tableau de bord maintenu (la bande se cache, AM-11).
func _band_process(delta: float) -> void:
	_root.visible = not (InputMap.has_action(&"sheet") and Input.is_action_pressed(&"sheet"))
	if _modal_open():
		_reroll_hold = -1.0   # un menu passe devant : rien ne se déclenche derrière lui
		_reroll_gauge.visible = false
		return
	var step := LevelupModel.stick_step(_stick, _nav_stick(), delta, _band_cfg)
	if step != 0:
		if _unlocked():
			_band_move(step)
		else:
			_last_press_ms = Time.get_ticks_msec()
	var hold := float(_band_cfg.get("reroll_hold", 0.5))
	if _reroll_hold >= 0.0:
		_reroll_hold += delta
		if _reroll_hold >= hold:
			if not _unlocked() or model.pending_request != "":
				_reroll_hold = 0.0   # verrou (offre qui vient d'arriver) ou demande en vol : la jauge repart de zéro
			else:
				_reroll_hold = -1.0
				if not _reroll():
					_deny_reroll()
	if _denied_left > 0.0:
		_denied_left = maxf(_denied_left - delta, 0.0)
		_reroll_gauge.modulate = Color(1, 1, 1, 0.35) if _denied_left > 0.0 else Color.WHITE
		if _denied_left <= 0.0:
			_hint_dirty = true
	_reroll_gauge.visible = _reroll_hold >= 0.0 or _denied_left > 0.0
	_reroll_gauge.value = clampf(_reroll_hold / maxf(hold, 0.01), 0.0, 1.0) if _reroll_hold >= 0.0 else 0.0


## Relance refusée (plus de relance, demande refusée) : jauge vidée et grisée un instant, aide « Plus de relance ».
func _deny_reroll() -> void:
	_denied_left = float(_band_cfg.get("denied_feedback", 0.8))
	_hint.text = tr("offer.reroll_denied")


## Ligne d'aide de l'écran solo, avec les touches liées à `offer_reroll` (clavier puis manette).
func _solo_hint() -> String:
	return tr(HINT_KEY) % [_binding("offer_reroll", SettingsModel.SLOT_KB), _binding("offer_reroll", SettingsModel.SLOT_PAD)]


## Ligne d'aide de la bande, avec les touches réellement liées (clavier ou manette selon le dernier appui).
func _band_hint() -> String:
	var dev := SettingsModel.SLOT_PAD if _last_pad else SettingsModel.SLOT_KB
	var nav := LevelupModel.nav_text(_binding("offer_prev", dev), _binding("offer_next", dev))
	if _last_pad:
		return tr("offer.band_hint_pad") % [nav, _binding("open_offer", dev), _binding("offer_reroll", dev), rerolls_left]
	return tr("offer.band_hint_kb") % [nav, _binding("open_offer", dev), SettingsModel.label_of(
		{"t": "mouse", "c": MOUSE_BUTTON_MIDDLE}), _binding("offer_reroll", dev), rerolls_left]


## Nom de la touche liée à `action` (emplacement « kb » ou « pad »), d'après les réglages du joueur.
func _binding(action: String, dev: String) -> String:
	var settings := get_node_or_null(^"/root/Settings")
	if settings == null:
		return SettingsModel.label_of(SettingsModel.action_info(action).get(dev, {}))
	return str(settings.call("binding_label", action, dev))


var _prof_t := 0

func _prof(label: String) -> void:
	if not PROFILE:
		return
	var now := Time.get_ticks_usec()
	print("[LVLUP] %-24s +%.1f ms" % [label, float(now - _prof_t) / 1000.0])
	_prof_t = now


# --- File d'offres et ouverture ---------------------------------------------------------------

func _on_leveled_up(level: int) -> void:
	if not _solo():
		return   # coop : le serveur tire l'offre et la range dans la réserve (MatchServer.reserve_offer)
	_prof_t = Time.get_ticks_usec()
	model.enqueue(LevelupModel.KIND_LEVEL, level)
	_open_if_allowed()


## Récompense d'un boss de mi-parcours : une offre dont toutes les cartes sont au moins épiques.
## Solo seulement : en coop, le serveur range la récompense de chaque joueur dans sa réserve (wave_manager.gd).
func open_boss_offer() -> void:
	if not _solo():
		return
	model.enqueue(LevelupModel.KIND_BOSS)
	_open_if_allowed()


## Offres en attente (HUD) : celles qui ne sont pas affichées. Coop : la réserve du joueur local sur le serveur.
func pending_count() -> int:
	if _open:
		return 0
	return _reserve_count() if not _solo() else model.pending_count()


## Offres de récompense (boss, Faille, Autel) parmi celles en attente (indicateur « ★ », GDD Maquette).
func pending_boss_count() -> int:
	if _open:
		return 0
	if _solo():
		return model.pending_boss_count()
	var srv := _server()
	return int(srv.call("pending_offers", _slot(), true)) if srv != null else 0


## Coop : taille de la réserve du joueur local, offre affichée comprise.
func _reserve_count() -> int:
	var srv := _server()
	return int(srv.call("pending_offers", _slot())) if srv != null and srv.has_method("pending_offers") else 0


## Vrai si la partie est solo (mode d'équipe du serveur, décidé au démarrage) : écran centré avec pause.
## Vrai si une offre est affichée (lu par le menu pause, qui peut s'ouvrir par-dessus en solo).
func is_offer_open() -> bool:
	return model.is_open()


## Solo avec réserve (option « Niveaux en réserve », questionnaire 2026-12-13) : les offres attendent la touche `open_offer`
## (le HUD affiche « ◆ OFFRE ×N ») ; la partie ne se fige plus à chaque niveau.
func _reserve_mode() -> bool:
	var settings := get_node_or_null(^"/root/Settings")
	if settings == null or not _solo():
		return false
	return bool((settings.get("gameplay") as Dictionary).get("offer_reserve", true))


func _solo() -> bool:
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
	if LevelupModel.should_auto_open(_solo(), _hero_dead(), _reserve_mode()):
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
		var offer: Dictionary = srv.call("open_offer", _slot(), str(entry["kind"]) == LevelupModel.KIND_BOSS)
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
	_notify_shown(true)
	_root.modulate.a = 0.0
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.15)
	Audio.play("offer_open")


## Coop / PVP : affiche la première offre de la réserve du serveur en bande de cartes (règles 4, 5 et 8), sans pause ni
## changement de souris ; rien si la réserve est vide ou la partie finie. `continuing` : enchaînement après un choix.
func _open_band(continuing: bool = false) -> void:
	var srv := _server()
	if srv == null or bool(srv.call("is_over")):
		return
	var queue: Array = srv.call("offer_queue", _slot())
	if queue.is_empty():
		return
	if not continuing and not _open:
		_series_done = 0
	# Cartes devenues invalides depuis le tirage (objet pris au maximum dans une autre offre) : remplacées par le serveur
	srv.call("refresh_offer", _slot(), int(queue[0]))
	var info: Dictionary = srv.call("offer_info", int(queue[0]))
	model.show_reserved(info, _series_done, _series_done + queue.size(), Time.get_ticks_msec())
	_apply_layout(true)
	_set_offer_open(true)
	_set_look_suspended(true)
	_stick = {}
	_reroll_hold = -1.0
	_hint_dirty = true
	_refresh_header()
	_opened_ms = Time.get_ticks_msec()
	_last_press_ms = _opened_ms
	_is_unlocked = false
	_shown_locked = 1
	_show_cards()
	_root.visible = true
	_notify_shown(true)
	if not continuing:
		_root.modulate.a = 0.0
		create_tween().tween_property(_root, "modulate:a", 1.0, 0.15)
		Audio.play("offer_open")


## Caméra au stick droit suspendue pendant la bande, si le stick droit sert à changer de carte (AM-06) ; la caméra souris
## continue. Présentation locale seulement (aucun état de partie).
func _set_look_suspended(on: bool) -> void:
	var reader := _player.get_node_or_null(^"LocalInput") if is_instance_valid(_player) else null
	if reader == null:
		return
	var nav: Dictionary = {}
	var settings := get_node_or_null(^"/root/Settings")
	if settings != null:
		nav = ((settings.get("bindings") as Dictionary).get("offer_next", {}) as Dictionary).get(SettingsModel.SLOT_PAD, {})
	var stick_nav := str(nav.get("t", "")) == "axis" and int(nav.get("c", -1)) in [JOY_AXIS_RIGHT_X, JOY_AXIS_RIGHT_Y]
	reader.set("look_suspended", on and (stick_nav or settings == null))


## Titre « NIVEAU 7 !  (1/2) » et compteur des offres qui suivent (R7) ; rappel « Échap : plus tard » en multijoueur.
func _refresh_header() -> void:
	if _band:
		var srv := _server()
		var left := int(srv.call("pending_offers", _slot())) if srv != null else 0
		model.show_reserved(model.current, _series_done, _series_done + left, Time.get_ticks_msec())
		_title.text = model.title()
		_queue_label.text = tr("offer.band_waiting") % (left - 1) if left > 1 else ""
		return
	_title.text = model.title()
	var waiting := model.pending_count()
	var parts: Array[String] = []
	if waiting > 0:
		parts.append(tr("levelup.waiting") % waiting)
	if not _solo():
		parts.append(tr("levelup.later"))
	_queue_label.text = "   ·   ".join(parts)


## Multijoueur : referme l'écran sans choisir ; l'offre reste en attente avec les mêmes cartes (R6). Coop : toute la
## réserve reste sur le serveur, intacte (règle 8).
func shelve() -> void:
	if not _open or _solo():
		return
	if _band:
		if model.pending_request != "":
			return
		model.close_current(Time.get_ticks_msec(), false)
		_close()
		return
	if not model.shelve_current():
		return
	_close()


## Vrai pendant que l'écran est affiché (ce qu'annonce `screen_shown`), pour un HUD branché après l'ouverture.
func is_screen_shown() -> bool:
	return _screen_shown


func _notify_shown(shown: bool) -> void:
	if shown == _screen_shown:
		return
	_screen_shown = shown
	screen_shown.emit(shown)


func _server() -> Node:
	if is_instance_valid(_srv_cache) and _srv_cache.get_parent() == get_parent():
		return _srv_cache
	_srv_cache = get_parent().get_node_or_null(^"MatchServer") if get_parent() else null
	return _srv_cache


## Le délai de réapparition est gelé tant qu'une offre est ouverte (Gestion de partie F2, solo) : l'écran le DEMANDE au
## serveur pour son emplacement (ADR-0006), qui décide (en coop, rien n'est gelé).
func _set_offer_open(value: bool) -> void:
	var server := _server()
	if server == null:
		return
	if server.has_method("set_offer_open"):
		server.call("set_offer_open", _slot(), value)
	else:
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
	_reroll_button.text = tr("levelup.reroll_many" if rerolls_left > 1 else "levelup.reroll_one") % [
		_binding("offer_reroll", SettingsModel.SLOT_KB), _binding("offer_reroll", SettingsModel.SLOT_PAD), rerolls_left]
	_reroll_button.disabled = rerolls_left <= 0
	# Éclat de rareté : la meilleure carte « sonne » (épique et au-dessus)
	var best := LevelupModel.best_rarity_rank(items)
	if best >= 3:
		Audio.play("rarity_flash_high" if best >= 4 else "rarity_flash")


## Opacité des cartes : grisées tant que le verrou anti-clic ou une demande est en cours.
func _card_alpha() -> float:
	return 0.45 if _shown_locked != 0 else 1.0


## Sélection clavier / manette : met la carte en avant (focus) et affiche sa comparaison. Bande : cadre éclairé et
## détails de la carte choisie, sans focus (Espace / A ne doit jamais valider une carte, AM-05).
func _select(index: int) -> void:
	model.selected = index
	if _band:
		for i in _cards.get_child_count():
			var c := _cards.get_child(i) as Button
			if c != null:
				LevelupCard.set_band_selected(c, i == index)
		_show_band_detail(index)
		return
	if index < _cards.get_child_count():
		var card := _cards.get_child(index) as Control
		if card.is_inside_tree():
			card.grab_focus()
	_show_compare(index)


## Bande : texte complet de la carte `index` dans la colonne de droite (nom, effets, avant → après, transformation).
func _show_band_detail(index: int) -> void:
	for child in _band_detail.get_children():
		_band_detail.remove_child(child)
		child.queue_free()
	var items: Array = _choices
	if index < 0 or index >= items.size():
		return
	var item: Dictionary = items[index]
	var head := LevelupCard.label(str(item.get("name", "")), LevelupCard.BAND_NAME_SIZE, Color.WHITE, BAND_SIDE_WIDTH)
	head.add_theme_font_override("font", UiTheme.title_font())
	_band_detail.add_child(head)
	for line: Dictionary in LevelupCard.detail_lines(item, _player):
		_band_detail.add_child(LevelupCard.label(str(line["text"]), LevelupCard.BAND_BODY, line["color"], BAND_SIDE_WIDTH))
	for l: Label in _band_detail.get_children():
		l.add_theme_color_override("font_outline_color", Color.BLACK)
		l.add_theme_constant_override("outline_size", 4)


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

## Demande de relance ; renvoie vrai si le serveur l'a acceptée.
func _reroll() -> bool:
	if not _open or not _unlocked() or not model.begin_request("reroll", Time.get_ticks_msec()):
		return false
	var answer: Dictionary = _server().call("request_reroll", _slot(), int(model.current["id"]))
	model.end_request(Time.get_ticks_msec())
	if not bool(answer.get("ok", false)):
		return false
	model.set_items(int(model.current["id"]), answer["items"])
	_show_cards()
	return true


func _pick(index: int) -> void:
	if not _open or index >= _choices.size() or not _unlocked():
		return
	if not model.begin_request("choice", Time.get_ticks_msec()):
		return  # une demande attend déjà sa confirmation : le second envoi est bloqué
	var answer: Dictionary = _server().call("request_offer_choice", _slot(), int(model.current["id"]), index)
	model.end_request(Time.get_ticks_msec())
	if not bool(answer.get("ok", false)):
		if str(answer.get("reason", "")) == "maxed":
			# Objet pris au maximum entre-temps (autre offre de la réserve) : le serveur remplace la carte, on réaffiche
			var id := int(model.current["id"])
			model.set_items(id, _server().call("refresh_offer", _slot(), id))
			_show_cards()
		return   # invité réseau (« sent ») : la suite attend la réponse de l'hôte (`_on_request_resolved`)
	_after_pick()


## Choix accepté : la suivante de la réserve s'ouvre (bande) ou l'écran se ferme.
func _after_pick() -> void:
	Audio.play("card_pick")
	if _band:
		# Règle 8 : la suivante de la réserve s'affiche aussitôt, avec son propre verrou
		_series_done += 1
		model.close_current(Time.get_ticks_msec())
		if _reserve_count() > 0:
			_open_band(true)
		else:
			_close()
		return
	var more := model.close_current(Time.get_ticks_msec())
	if more and LevelupModel.should_auto_open(_solo(), _hero_dead()):
		_open_next()
		return
	_close()


func _close() -> void:
	_set_offer_open(false)
	_root.visible = false
	_notify_shown(false)
	if _band:
		# Coop : ni pause ni souris à rendre (elle est restée capturée pour le combat)
		_set_look_suspended(false)
		_reroll_hold = -1.0
		_reroll_gauge.visible = false
		_series_done = 0
		return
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
		_notify_shown(false)
		_paused_by_me = false
		if _band:
			_set_look_suspended(false)
			_reroll_hold = -1.0
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _make_card(item: Dictionary, index: int) -> Button:
	var card := LevelupCard.build(item, index, _player, _pick, _band)
	if _band:
		card.size_flags_vertical = Control.SIZE_SHRINK_END   # cartes alignées par le bas : la carte choisie grandit vers le haut
		return card
	card.focus_entered.connect(_on_card_focused.bind(index))
	card.mouse_entered.connect(_on_card_hovered.bind(index))
	return card
