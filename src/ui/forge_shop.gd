extends CanvasLayer
## Écran du Forgeron (Vulcain 2.0) : forge de l'arme du héros (voies propres à chaque héros, `forge.json`) et mutations.
## Refonte du 2026-11-13 : présentation du Forgeron en une phrase, mode d'emploi en trois étapes, une carte par voie
## (rang en pastilles, effet « avant → après » en grand, bouton « Forger » avec son coût), monnaies en icônes
## (`WalletBar`), mutations en section secondaire (une phrase tant qu'elles sont verrouillées).
## Les achats sont validés par le serveur de partie ; l'écran ne fait que lire l'état et envoyer des requêtes.
## Coop (plan multijoueur E06a-b) : l'écran sert la forge du joueur LOCAL (son emplacement, son portefeuille, son héros)
## et ne met jamais le jeu en pause (`MatchServer.set_paused`, refusé hors solo) : le héros reste vulnérable.
## Logique d'affichage testable : `forge_shop_model.gd`. GDD : design/gdd/artisanat-d-objets.md.

const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const WalletBar := preload("res://src/ui/wallet_bar.gd")
const CelestePlate := preload("res://src/ui/celeste_plate.gd")
const Model := preload("res://src/ui/forge_shop_model.gd")
const LocalInput := preload("res://src/gameplay/player/local_input.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Enchantments := preload("res://src/gameplay/items/enchantments.gd")
const HudForgeSkin := preload("res://src/ui/hud_forge_skin.gd")
const ForgeSheet := preload("res://src/ui/forge_sheet.gd")
const GameData := preload("res://src/core/game_data.gd")

## Valeur « après » d'une amélioration (même vert que les aperçus des cartes d'objet).
const BETTER := Color(0.55, 0.95, 0.6)
## Motif d'un refus (« Il manque 20 or ») : rose pâle discret (l'orange est réservé au feu, le rouge au corps à corps).
const WARN := Color(0.91, 0.81, 0.85)
## Fond intérieur des cartes : verre assombri pour que le texte se lise sur la plaque claire.
const CARD_INK := Color(0.02, 0.04, 0.07, 0.62)
## Marge intérieure des cartes (de part et d'autre) et marge du thème `PlatePanel`.
const CARD_PAD := 24
const PLATE_PAD := 26
## Tailles en pixels de la base 1920×1080 (ADR-0014). Aucun texte sous 20 px.
const SIZE_TITLE := 42
const SIZE_INTRO := 22
const SIZE_WEAPON := 24
const SIZE_STEP := 21
const SIZE_TRACK_NAME := 26
const SIZE_EFFECT := 26
const SIZE_SMALL := 20
const SIZE_BUTTON := 22
const SIZE_SECTION := 26
## Largeur de la plaque (l'espace logique vaut 1536 × 864 à l'échelle d'interface 1,25).
const PLATE_WIDTH := 1440.0
## Au-delà de ce nombre de caractères (avant + après), la ligne d'effet passe en 22 px.
const LONG_VALUE := 24

var server: Node
## Bandeau « Forge ouverte entre les vagues » sous la bourse (2026-11-15 : l'ancien rappel gris clair de 15 px
## passait inaperçu). Visible seulement quand le Forgeron peut être utilisé.
var _wallet: PanelContainer
var _notice_key: Label
var _was_available := false
var _purse: PanelContainer
var _bar: WalletBar
var _panel: ColorRect
## Bourse de l'écran ouvert (icônes + nombres), distincte de celle du HUD.
var _screen_bar: WalletBar
var _weapon: Label
var _materials: Label
var _status: Label
## Par voie (id → nœud) : bouton « Forger », boîte des effets « avant → après », pastilles, carte, mention « Maîtrisée ».
var _track_buttons: Dictionary = {}
var _track_previews: Dictionary = {}
var _track_pips: Dictionary = {}
var _track_rank_labels: Dictionary = {}
var _track_cards: Dictionary = {}
var _track_mastered: Dictionary = {}
var _track_descs: Dictionary = {}
var _edge: Button
var _echo: Button
## Par mutation (id → nœud) : boîte des effets, carte, mention « Active ».
var _mutation_previews: Dictionary = {}
var _mutation_cards: Dictionary = {}
var _mutation_active: Dictionary = {}
var _mutation_lock: Label
var _mutation_row: HBoxContainer
## Enchantements (GDD Artisanat d'objets, R3) : sélecteur d'objet (◀ objet ▶) puis trois propositions.
var _enchant_section: VBoxContainer
var _enchant_hint: Label
var _enchant_picker: HBoxContainer
var _enchant_prev: Button
var _enchant_next: Button
var _enchant_item: Label
var _enchant_row: HBoxContainer
var _enchant_done: CenterContainer
var _enchant_done_label: Label
## Par emplacement de proposition (0 à 2) : bouton, boîte d'effets, nom, carte.
var _enchant_buttons: Array[Button] = []
var _enchant_previews: Array[VBoxContainer] = []
var _enchant_names: Array[Label] = []
var _enchant_cards: Array[PanelContainer] = []
## Onglets « Arme » / « Objets » : l'écran ne tient pas les deux à la fois en 1080p (capture du 2026-12-03).
var _tab_weapon: Button
var _tab_items: Button
var _tab := "weapon"
var _steps: Control
var _mutations: Control
## Description de chaque proposition (sous l'effet).
var _enchant_descs: Array[Label] = []
## Objet montré (index dans `MatchServer.enchant_items`, −1 : premier objet pas encore enchanté).
var _enchant_index := -1
## Propositions affichées : id de l'objet et ids des enchantements, dans l'ordre des cartes.
var _enchant_item_id := ""
var _enchant_ids: Array[String] = []
var _close_button: Button
var _resume_hint: Label
var _reasons: Dictionary = {}
var _strong_font: FontVariation
## Rangée des cartes de voies et héros pour lequel elles ont été construites (coop : le héros local peut être inscrit
## après la construction de l'écran ; les cartes sont alors refaites à l'ouverture).
var _tracks_row: HBoxContainer
var _tracks_for := ""
## Vrai si CET écran a mis la partie en pause (solo) : lui seul la reprend.
var _paused_by_me := false
## Lecteur d'entrées du héros local retenu pendant que l'écran est ouvert (coop : aucune commande ne passe derrière).
var _held_input: Node
## Onglet Arme v3 (maquette forge v5) quand `hud.json > forged_hud` est actif ; null sinon (ancienne plaque).
var sheet: Control
var _plate_center: Control


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 12
	# Haut droite (maquette design/art/PNG) : éclat sombre, une icône et un nombre par ressource, rappel du Forgeron dessous
	_purse = PanelContainer.new()
	_purse.theme_type_variation = &"PlatePanel"
	_purse.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_purse)
	_purse.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_purse.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE, 6)
	if UiTheme.is_celeste():
		var purse_sb := CelestePlate.make(CelestePlate.Variant.RIGHT, 26, 8)
		_purse.add_theme_stylebox_override("panel", purse_sb)
		# Filets au froid de l'arène (DA 2026-12-14, choix D) : lu après l'ouverture du HUD de la même image
		(func() -> void:
			purse_sb.set("accent", UiTheme.hud_line)
			_purse.queue_redraw()).call_deferred()
	# Une icône et un nombre par ressource détenue (GDD Monnaies & matériaux) : voir wallet_bar.gd
	_bar = WalletBar.new()
	_bar.name = "WalletBar"
	_bar.server = server
	_purse.add_child(_bar)
	_wallet = _build_notice()
	add_child(_wallet)
	_wallet.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_wallet.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	_wallet.offset_left = -24
	_wallet.offset_right = -24
	_wallet.offset_top = 66
	_build()
	server.forge_changed.connect(_refresh)
	server.phase_changed.connect(func(_phase: int) -> void: _refresh())
	server.hero_died.connect(func(_hero: Node3D) -> void: _refresh())
	server.hero_respawned.connect(func(_hero: Node3D) -> void: _refresh())
	Settings.bindings_changed.connect(_refresh)
	_refresh()


func _input(event: InputEvent) -> void:
	var toggle := event.is_action_pressed("interact")
	if _panel.visible and (toggle or event.is_action_pressed("ui_cancel")):
		get_viewport().set_input_as_handled()
		_close()
	elif toggle and not get_tree().paused and server.can_use_forge(_slot()) and not _hero_at_event() \
			and not _other_modal_open():
		get_viewport().set_input_as_handled()
		open()


## Vrai si un autre écran au premier plan est ouvert (coop : menu pause, étal, sans pause du jeu) : Interagir ne doit
## pas ouvrir le Forgeron par-dessus.
func _other_modal_open() -> bool:
	for n in get_tree().get_nodes_in_group(&"ui_modal"):
		if n != _panel and n is CanvasItem and (n as CanvasItem).is_visible_in_tree():
			return true
	return false


## Emplacement servi par cet écran : celui du héros local (1 en solo).
func _slot() -> int:
	return Feedback.local_slot(self)


## Vrai si le héros local se tient dans un point d'intérêt d'événement (autel, marchand, Faille) : Interagir lui
## revient (bit INTERACT de sa trame), le Forgeron ne doit pas intercepter la touche. Un allié à l'autel ne compte pas.
func _hero_at_event() -> bool:
	var local := Feedback.local_hero_near(self)
	for poi in get_tree().get_nodes_in_group("event_poi"):
		if local != null and poi.has_method("has_hero"):
			if bool(poi.call("has_hero", local)):
				return true
		elif poi.has_method("hero_inside") and poi.call("hero_inside") != null:
			return true
	return false


## Ouvre l'écran si le Forgeron est disponible pour le joueur local. Solo : met le jeu en pause ; coop : jamais
## (`MatchServer.set_paused` ignore la demande).
func open() -> void:
	if get_tree().paused or _slot() < 1 or not server.can_use_forge(_slot()):
		return
	if server.forge_hero_id(_slot()) != _tracks_for:
		_build_tracks()
	server.set_paused(true)
	_paused_by_me = get_tree().paused
	if server.has_method("set_forge_open"):
		server.call("set_forge_open", _slot(), true)   # à plusieurs, la pause entre les vagues attend ce joueur
	if _held_input == null:
		_held_input = LocalInput.hold(Feedback.local_hero_near(self))
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_status.text = ""
	_panel.show()
	_fade_hud(true)
	_refresh()
	_focus_available()


func _close() -> void:
	if not _panel.visible:
		return
	_panel.hide()
	_fade_hud(false)
	if _paused_by_me:
		server.set_paused(false)
	_paused_by_me = false
	if server.has_method("set_forge_open"):
		server.call("set_forge_open", _slot(), false)
	LocalInput.release(_held_input)
	_held_input = null
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_refresh()


# --- Construction ---------------------------------------------------------------------------------------------------

func _build() -> void:
	# Boutons, badges et valeurs « avant → après » : chiffres Inter de même largeur (typographie du 2026-12-02)
	_strong_font = UiTheme.number_font() as FontVariation
	_panel = ColorRect.new()
	_panel.add_to_group(&"ui_modal")   # visible = forge au premier plan (bande d'offre en coop : elle lui laisse les touches)
	_panel.color = Color(0.04, 0.03, 0.05, 0.92)
	add_child(_panel)
	_panel.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var forged := HudForgeSkin.enabled(GameData.get_domain("hud"))
	if forged:
		_panel.color = Color(0, 0, 0, 0)   # v3 : pas d'image de fond, le jeu reste visible sous le voile
	else:
		_panel.add_child(UiTheme.backdrop("bg_forge", 0.95))
	# Voile sombre : le fond reste une ambiance, la plaque porte la lecture
	var veil := ColorRect.new()
	veil.color = Color(0.0, 0.0, 0.0, 0.0 if forged else 0.35)
	veil.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_panel.add_child(veil)
	veil.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	_panel.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_plate_center = center
	var plate := PanelContainer.new()
	plate.name = "Plate"
	plate.custom_minimum_size.x = PLATE_WIDTH
	center.add_child(plate)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 10)
	plate.add_child(box)
	_build_header(box)
	_build_tabs(box)
	_tracks_row = HBoxContainer.new()
	_tracks_row.name = "Tracks"
	_tracks_row.add_theme_constant_override("separation", 24)
	box.add_child(_tracks_row)
	_build_tracks()
	_build_mutations(box)
	_build_enchants(box)
	_build_footer(box)
	if HudForgeSkin.enabled(GameData.get_domain("hud")):
		_build_sheet()
	_panel.hide()


## v3 : le jeu reste visible derrière la forge, mais le HUD de combat s'efface (il chevauchait la fiche).
func _fade_hud(hidden: bool) -> void:
	if sheet == null or get_parent() == null:
		return
	for n in get_parent().get_children():
		if n is CanvasItem:
			(n as CanvasItem).modulate.a = 0.0 if hidden else 1.0


## Onglet Arme v3 : la fiche couvre l'écran ; l'ancienne plaque ne sert plus qu'à l'onglet Enchanter.
func _build_sheet() -> void:
	sheet = ForgeSheet.new()
	sheet.name = "ForgeSheet"
	_panel.add_child(sheet)
	sheet.buy_requested.connect(_buy)
	sheet.item_step.connect(_step_item)
	sheet.enchant_requested.connect(_enchant_from_sheet)
	sheet.tab_requested.connect(func(tab: String) -> void:
		_tab = tab
		_refresh()
		_focus_available())


## Onglet Objets v3 : objet précédent (−1) ou suivant (+1).
func _step_item(step: int) -> void:
	var items: Array = server.enchant_items(_slot())
	if items.is_empty():
		return
	_enchant_index = posmod(Model.enchant_cursor(items, _enchant_index) + step, items.size())
	_refresh()


## Onglet Objets v3 : paie l'enchantement choisi ; l'écran reste sur l'objet enchanté.
func _enchant_from_sheet(item_id: String, enchant_id: String) -> void:
	_enchant_index = Model.enchant_cursor(server.enchant_items(_slot()), _enchant_index)
	var reason: String = server.buy_enchant(_slot(), item_id, enchant_id)
	var text: String = tr("forge.enchanted") if reason == "" else server.enchant_text(reason, _slot())
	_status.text = text
	sheet.call("set_status", text, BETTER if reason == "" else WARN)
	_refresh()
	sheet.call("focus_first")


## En-tête : titre et présentation de Vulcain 2.0 à gauche, arme à droite (la bourse est sur la ligne des onglets).
func _build_header(box: VBoxContainer) -> void:
	var header := HBoxContainer.new()
	header.add_theme_constant_override("separation", 32)
	box.add_child(header)
	var left := VBoxContainer.new()
	left.add_theme_constant_override("separation", 2)
	left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	header.add_child(left)
	var title := _label(tr("forge.screen_title"), SIZE_TITLE, UiTheme.TEXT)
	title.name = "Title"
	title.theme_type_variation = &"HeaderLabel"
	left.add_child(title)
	var intro := _label(tr("forge.intro"), SIZE_INTRO, UiTheme.TEXT_DIM)
	intro.name = "Intro"
	left.add_child(intro)
	_build_steps(left)
	var right := VBoxContainer.new()
	right.add_theme_constant_override("separation", 6)
	right.alignment = BoxContainer.ALIGNMENT_CENTER
	header.add_child(right)
	_weapon = _label("", SIZE_WEAPON, UiTheme.COPPER.lightened(0.25))
	_weapon.name = "Weapon"
	_weapon.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	right.add_child(_weapon)
	box.add_child(_rule())


## Onglets sous l'en-tête : « Arme » (voies et mutations) et « Objets » (enchantements). Trois clics au plus par action.
func _build_tabs(box: VBoxContainer) -> void:
	var tabs := HBoxContainer.new()
	tabs.name = "Tabs"
	tabs.add_theme_constant_override("separation", 16)
	box.add_child(tabs)
	var group := ButtonGroup.new()
	_tab_weapon = _tab_button(tabs, group, "weapon")
	_tab_items = _tab_button(tabs, group, "items")
	_tab_weapon.button_pressed = true
	# Bourse à droite des onglets, sur une seule ligne (audit p60) : dans l'en-tête, à côté du texte de Vulcain,
	# elle passait à la ligne dès la quatrième ressource, et sur une ligne elle élargissait le plateau hors de l'écran.
	var gap := Control.new()
	gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	gap.mouse_filter = Control.MOUSE_FILTER_IGNORE
	tabs.add_child(gap)
	_screen_bar = WalletBar.new()
	_screen_bar.name = "ForgeWalletBar"
	_screen_bar.server = server
	_screen_bar.count_font_size = 28
	_screen_bar.icon_size = Vector2(40, 44)
	_screen_bar.per_row = 0
	_screen_bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	tabs.add_child(_screen_bar)


func _tab_button(parent: HBoxContainer, group: ButtonGroup, tab: String) -> Button:
	var button := Button.new()
	button.name = "Tab_" + tab
	button.toggle_mode = true
	button.button_group = group
	button.custom_minimum_size = Vector2(0, 46)
	button.add_theme_font_size_override("font_size", SIZE_BUTTON)
	button.add_theme_font_override("font", UiTheme.tech_font())
	# Onglet sans cadre, trait ivoire sous l'onglet choisi (refonte du 2026-12-14 : plus de pilules)
	if UiTheme.is_celeste():
		button.add_theme_stylebox_override("normal", UiTheme.tab_style(false))
		button.add_theme_stylebox_override("hover", UiTheme.tab_style(false, true))
		button.add_theme_stylebox_override("pressed", UiTheme.tab_style(true))
		button.add_theme_stylebox_override("hover_pressed", UiTheme.tab_style(true))
		button.add_theme_stylebox_override("focus", UiTheme.celeste_button("focus", 22))
		button.add_theme_color_override("font_color", Color(UiTheme.IVORY, 0.55))
		button.add_theme_color_override("font_pressed_color", UiTheme.IVORY)
		button.add_theme_color_override("font_hover_pressed_color", UiTheme.IVORY)
	button.pressed.connect(func() -> void:
		_tab = tab
		_refresh()
		_focus_available())
	parent.add_child(button)
	return button


## Mode d'emploi en une ligne : trois étapes numérotées.
func _build_steps(box: VBoxContainer) -> void:
	var gap := Control.new()
	gap.custom_minimum_size.y = 4
	box.add_child(gap)
	var steps := HBoxContainer.new()
	_steps = steps
	steps.name = "Steps"
	steps.add_theme_constant_override("separation", 40)
	box.add_child(steps)
	var keys := ["forge.step_choose", "forge.step_pay", "forge.step_apply"]
	for i in keys.size():
		var step := HBoxContainer.new()
		step.add_theme_constant_override("separation", 10)
		steps.add_child(step)
		var number := _label(str(i + 1), SIZE_STEP + 4, UiTheme.COPPER.lightened(0.25))
		number.add_theme_font_override("font", UiTheme.number_font())
		step.add_child(number)
		step.add_child(_label(tr(keys[i]), SIZE_STEP, UiTheme.TEXT))


## (Re)construit une carte par voie de l'arme du héros servi (joueur local).
func _build_tracks() -> void:
	for id: String in _track_buttons:
		_reasons.erase(_track_buttons[id])
	for child in _tracks_row.get_children():
		_tracks_row.remove_child(child)
		child.queue_free()
	for dict: Dictionary in [_track_buttons, _track_previews, _track_pips, _track_rank_labels, _track_cards,
			_track_mastered, _track_descs]:
		dict.clear()
	_tracks_for = server.forge_hero_id(_slot())
	var names: Array[Label] = []
	for track: Dictionary in server.forge_offer(_slot()).get("tracks", []):
		names.append(_build_track_card(_tracks_row, track))
	# Largeur utile d'une carte : plaque − marges de la plaque (2 × 40) − écarts (2 × 24), moins les marges de carte
	_align_names(names, (PLATE_WIDTH - 80.0 - 48.0) / maxf(names.size(), 1.0) - 2.0 * (PLATE_PAD + CARD_PAD))


## Carte d'une voie : nom, pastilles de rang, effet « avant → après », description, motif de refus, bouton « Forger ».
func _build_track_card(row: HBoxContainer, track: Dictionary) -> Label:
	var id := str(track["id"])
	var card := _card(row, "Track_" + id, 14)
	card.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	card.size_flags_stretch_ratio = 1.0
	card.custom_minimum_size.x = 0
	var content := card.get_child(0).get_child(0) as VBoxContainer
	content.add_theme_constant_override("separation", 6)
	var name_label := _label(str(track.get("label", id)), SIZE_TRACK_NAME, UiTheme.TEXT)
	name_label.add_theme_font_override("font", UiTheme.tech_font())
	name_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	name_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	content.add_child(name_label)
	var rank_row := HBoxContainer.new()
	rank_row.alignment = BoxContainer.ALIGNMENT_CENTER
	rank_row.add_theme_constant_override("separation", 14)
	content.add_child(rank_row)
	var pips := HBoxContainer.new()
	pips.add_theme_constant_override("separation", 4)
	rank_row.add_child(pips)
	var rank_label := _label("", SIZE_SMALL, UiTheme.TEXT_DIM)
	rank_row.add_child(rank_label)
	var effects := VBoxContainer.new()
	effects.name = "Effects"
	effects.add_theme_constant_override("separation", 8)
	content.add_child(effects)
	var desc := _label(str(track.get("desc", "")), SIZE_SMALL, UiTheme.TEXT_DIM)
	desc.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	desc.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	desc.custom_minimum_size.y = _lines_height(SIZE_SMALL, 2)
	content.add_child(desc)
	var spacer := Control.new()
	spacer.size_flags_vertical = Control.SIZE_EXPAND_FILL
	content.add_child(spacer)
	var reason := _label("", SIZE_SMALL, WARN)
	reason.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	reason.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	content.add_child(reason)
	var button := _action_button(content, _buy.bind(RunForge.TRACK_PREFIX + id))
	_reasons[button] = reason
	var mastered := CenterContainer.new()
	mastered.name = "Mastered"
	mastered.custom_minimum_size.y = button.custom_minimum_size.y
	mastered.add_child(_badge(tr("forge.mastered")))
	mastered.visible = false
	content.add_child(mastered)
	_highlight_on_focus(button, card)
	_track_buttons[id] = button
	_track_previews[id] = effects
	_track_pips[id] = pips
	_track_rank_labels[id] = rank_label
	_track_cards[id] = card
	_track_mastered[id] = mastered
	_track_descs[id] = desc
	return name_label


## Noms de voie sur une ligne quand c'est possible : taille commune réduite au besoin (26 → 22 px), sinon deux
## lignes pour les trois cartes. Les effets restent ainsi alignés d'une carte à l'autre.
func _align_names(names: Array[Label], width: float) -> void:
	var font := UiTheme.tech_font()
	var size := SIZE_TRACK_NAME
	var lines := 1
	while true:
		var widest := 0.0
		for label in names:
			widest = maxf(widest, font.get_string_size(label.text, HORIZONTAL_ALIGNMENT_LEFT, -1, size).x)
		if widest <= width * 0.88:
			break
		if size <= SIZE_SMALL + 2:
			size = SIZE_TRACK_NAME
			lines = 2
			break
		size -= 1
	for label in names:
		label.add_theme_font_size_override("font_size", size)
		label.custom_minimum_size.y = font.get_height(size) * lines
		label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER


## Section secondaire des mutations : une phrase tant qu'elles sont verrouillées, sinon deux cartes compactes.
func _build_mutations(box: VBoxContainer) -> void:
	var section := VBoxContainer.new()
	_mutations = section
	section.name = "Mutations"
	section.add_theme_constant_override("separation", 10)
	box.add_child(section)
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 18)
	section.add_child(head)
	var title := _label(tr("forge.mutations_header"), SIZE_SECTION, UiTheme.TEXT)
	title.add_theme_font_override("font", UiTheme.title_font())
	head.add_child(title)
	_mutation_lock = _label("", SIZE_SMALL + 1, UiTheme.TEXT_DIM)
	_mutation_lock.name = "MutationLock"
	_mutation_lock.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_mutation_lock.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	head.add_child(_mutation_lock)
	_mutation_row = HBoxContainer.new()
	_mutation_row.name = "MutationCards"
	_mutation_row.add_theme_constant_override("separation", 24)
	section.add_child(_mutation_row)
	_edge = _mutation_card("tranchant")
	_echo = _mutation_card("resonance")


func _mutation_card(branch: String) -> Button:
	var card := _card(_mutation_row, "Mutation_" + branch, 8)
	card.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var content := card.get_child(0).get_child(0) as VBoxContainer
	var line := HBoxContainer.new()
	line.add_theme_constant_override("separation", 20)
	content.add_child(line)
	var text := VBoxContainer.new()
	text.add_theme_constant_override("separation", 2)
	text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	line.add_child(text)
	var entry: Dictionary = ((RunForge.config().get("mutations", {}) as Dictionary).get("list", {}) as Dictionary) \
		.get(branch, {})
	var name_label := _label(str(entry.get("label", branch)), SIZE_SECTION - 2, UiTheme.TEXT)
	name_label.add_theme_font_override("font", UiTheme.tech_font())
	text.add_child(name_label)
	var effects := VBoxContainer.new()
	effects.name = "Effects"
	effects.add_theme_constant_override("separation", 0)
	text.add_child(effects)
	var actions := VBoxContainer.new()
	actions.alignment = BoxContainer.ALIGNMENT_CENTER
	actions.add_theme_constant_override("separation", 4)
	actions.custom_minimum_size.x = 250
	line.add_child(actions)
	var button := _action_button(actions, _buy.bind(branch))
	var reason := _label("", SIZE_SMALL, WARN)
	reason.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	actions.add_child(reason)
	_reasons[button] = reason
	var active := CenterContainer.new()
	active.name = "Active"
	active.add_child(_badge(tr("forge.mutation_on")))
	active.visible = false
	actions.add_child(active)
	_highlight_on_focus(button, card)
	_mutation_previews[branch] = effects
	_mutation_cards[branch] = card
	_mutation_active[branch] = active
	return button


## Section des enchantements : titre et phrase, sélecteur « ◀ objet ▶ », puis trois cartes compactes (nom, effet
## « avant → après » déjà multiplié par la rareté de l'objet, bouton « Enchanter » avec son prix). Trois clics au plus.
func _build_enchants(box: VBoxContainer) -> void:
	_enchant_section = VBoxContainer.new()
	_enchant_section.name = "Enchants"
	_enchant_section.add_theme_constant_override("separation", 8)
	# Hauteur de la section avec ses cartes : la plaque ne saute pas d'un objet enchanté à un autre
	_enchant_section.custom_minimum_size.y = 450
	box.add_child(_enchant_section)
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 18)
	_enchant_section.add_child(head)
	var title := _label(tr("forge.enchants_header"), SIZE_SECTION, UiTheme.TEXT)
	title.add_theme_font_override("font", UiTheme.title_font())
	head.add_child(title)
	_enchant_hint = _label("", SIZE_SMALL + 1, UiTheme.TEXT_DIM)
	_enchant_hint.name = "EnchantHint"
	_enchant_hint.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_enchant_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	head.add_child(_enchant_hint)
	_enchant_picker = HBoxContainer.new()
	_enchant_picker.name = "EnchantPicker"
	_enchant_picker.add_theme_constant_override("separation", 12)
	head.add_child(_enchant_picker)
	_enchant_prev = _picker_button("◀", -1)
	_enchant_item = _label("", SIZE_BUTTON, UiTheme.TEXT)
	_enchant_item.name = "EnchantItem"
	_enchant_item.custom_minimum_size.x = 380
	_enchant_item.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_enchant_item.add_theme_font_override("font", UiTheme.tech_font())
	_enchant_picker.add_child(_enchant_item)
	_enchant_next = _picker_button("▶", 1)
	_enchant_row = HBoxContainer.new()
	_enchant_row.name = "EnchantCards"
	_enchant_row.add_theme_constant_override("separation", 24)
	_enchant_section.add_child(_enchant_row)
	for i in 3:
		var card := _card(_enchant_row, "Enchant_%d" % i, 14)
		card.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var content := card.get_child(0).get_child(0) as VBoxContainer
		content.add_theme_constant_override("separation", 4)
		var name_label := _label("", SIZE_SECTION - 2, UiTheme.TEXT)
		name_label.add_theme_font_override("font", UiTheme.tech_font())
		name_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		content.add_child(name_label)
		var effects := VBoxContainer.new()
		effects.name = "Effects"
		effects.add_theme_constant_override("separation", 0)
		content.add_child(effects)
		var desc := _label("", SIZE_SMALL, UiTheme.TEXT_DIM)
		desc.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		desc.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		content.add_child(desc)
		_enchant_descs.append(desc)
		var spacer := Control.new()
		spacer.size_flags_vertical = Control.SIZE_EXPAND_FILL
		content.add_child(spacer)   # boutons alignés d'une carte à l'autre
		var reason := _label("", SIZE_SMALL, WARN)
		reason.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		content.add_child(reason)
		var button := _action_button(content, _enchant.bind(i))
		_reasons[button] = reason
		_highlight_on_focus(button, card)
		_enchant_buttons.append(button)
		_enchant_previews.append(effects)
		_enchant_names.append(name_label)
		_enchant_cards.append(card)
	_enchant_done = CenterContainer.new()
	_enchant_done.name = "EnchantDone"
	var badge := _badge("")
	_enchant_done_label = badge.get_child(0) as Label
	_enchant_done.add_child(badge)
	_enchant_section.add_child(_enchant_done)


func _picker_button(text: String, step: int) -> Button:
	var button := Button.new()
	button.text = text
	button.custom_minimum_size = Vector2(50, 44)
	button.add_theme_font_size_override("font_size", SIZE_BUTTON)
	button.pressed.connect(func() -> void:
		var items: Array = server.enchant_items(_slot())
		if items.is_empty():
			return
		_enchant_index = posmod(Model.enchant_cursor(items, _enchant_index) + step, items.size())
		_refresh())
	_enchant_picker.add_child(button)
	return button


## Pied : retour d'achat et provenance des matériaux à gauche, « Reprendre la partie » à droite.
func _build_footer(box: VBoxContainer) -> void:
	box.add_child(_rule())
	var footer := HBoxContainer.new()
	footer.add_theme_constant_override("separation", 32)
	box.add_child(footer)
	var notes := VBoxContainer.new()
	notes.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	notes.alignment = BoxContainer.ALIGNMENT_CENTER
	notes.add_theme_constant_override("separation", 2)
	footer.add_child(notes)
	_status = _label("", SIZE_SMALL + 2, BETTER)
	_status.name = "Status"
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	notes.add_child(_status)
	_materials = _label("", SIZE_SMALL, UiTheme.TEXT_DIM)
	_materials.name = "Help"
	_materials.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	notes.add_child(_materials)
	_resume_hint = _label("", SIZE_SMALL, UiTheme.TEXT_DIM)
	_resume_hint.name = "ResumeHint"
	_resume_hint.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	footer.add_child(_resume_hint)
	_close_button = Button.new()
	_close_button.name = "Resume"
	_close_button.custom_minimum_size = Vector2(320, 52)
	_close_button.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_close_button.add_theme_font_size_override("font_size", SIZE_BUTTON)
	_close_button.pressed.connect(_close)
	footer.add_child(_close_button)


## Bandeau compact et contrasté : plaque sombre liserée d'or, titre en chiffres Inter dorés, touche en blanc.
func _build_notice() -> PanelContainer:
	var plate := PanelContainer.new()
	plate.name = "ForgeNotice"
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(UiTheme.INK, 0.88)
	sb.border_color = Color(UiTheme.GOLD, 0.9)
	sb.set_border_width_all(2)
	sb.border_width_left = 5
	sb.set_corner_radius_all(4)
	sb.content_margin_left = 16
	sb.content_margin_right = 16
	sb.content_margin_top = 6
	sb.content_margin_bottom = 8
	plate.add_theme_stylebox_override("panel", sb)
	if UiTheme.is_celeste():
		# Style nouveau : même éclat que les plaques du HUD, liseré et filet dorés (récompense à dépenser)
		var shard := UiTheme.faille_plate(53, 18, 8)
		shard.set("border", Color(UiTheme.GOLD, 0.7))
		shard.set("crack_color", Color(UiTheme.GOLD, 0.9))
		plate.add_theme_stylebox_override("panel", shard)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 0)
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_child(box)
	var title := _label(tr("forge.available"), 20, UiTheme.GOLD)
	title.name = "NoticeTitle"
	title.add_theme_font_override("font", UiTheme.tech_font())
	title.add_theme_constant_override("outline_size", 3)
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	box.add_child(title)
	_notice_key = _label("", 20, Color.WHITE)
	_notice_key.name = "NoticeKey"
	_notice_key.add_theme_font_override("font", UiTheme.number_font())
	_notice_key.add_theme_constant_override("outline_size", 3)
	_notice_key.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	box.add_child(_notice_key)
	return plate


## Le bandeau s'allume (bref éclat) quand la forge ouvre : on le remarque sans qu'il clignote ensuite.
func _pulse_notice() -> void:
	if not is_inside_tree():
		return
	_wallet.modulate = Color(1.8, 1.6, 1.1)
	var t := create_tween()
	t.tween_property(_wallet, "modulate", Color.WHITE, 0.6)


# --- Mise à jour ----------------------------------------------------------------------------------------------------

func _refresh() -> void:
	var state: Dictionary = server.forge_state(_slot())
	var available: bool = server.can_use_forge(_slot())
	_wallet.visible = not server.is_over() and not _panel.visible
	var kb := Settings.binding_label("interact", "kb")
	var pad := _pad_label(Settings.binding_label("interact", "pad"))
	_purse.visible = _wallet.visible
	_bar.refresh()
	_wallet.offset_top = _purse.get_combined_minimum_size().y + 6.0   # sous la bourse, même à deux lignes
	_notice_key.text = tr("forge.available_key") % [kb, pad]
	_wallet.visible = _wallet.visible and available
	# Éclat seulement à l'ouverture de la forge (pas à chaque fermeture de l'écran pendant la même pause)
	if available and not _was_available:
		_pulse_notice()
	_was_available = available
	if not _panel.visible:
		return
	if not available and not server.is_solo():
		# Coop : la vague démarre ou le héros local tombe pendant que l'écran est ouvert (le jeu n'est pas en pause)
		_close()
		return
	_screen_bar.refresh()
	var offer: Dictionary = server.forge_offer(_slot())
	var weapon_rank := int(state["rank"])
	_weapon.text = tr("forge.weapon_rank") % [str(offer.get("weapon", "")), weapon_rank, RunForge.max_rank()]
	var bones_source := tr("forge.bones_tranche") if server.mode == "tranche" else tr("forge.bones_complete")
	_materials.text = tr("forge.materials") % bones_source
	_close_button.text = tr("forge.resume")
	_resume_hint.text = tr("forge.resume_hint") % pad
	var cost_text := _cost_text(server.forge_cost(_slot()))
	for track: Dictionary in offer.get("tracks", []):
		var id := str(track["id"])
		if not _track_buttons.has(id):
			continue
		var status := Model.track_status(track, weapon_rank, RunForge.max_rank())
		var button: Button = _track_buttons[id]
		var max_rank := int(track.get("max", 3))
		_fill_pips(_track_pips[id], Model.pips(int(track["rank"]), max_rank))
		(_track_rank_labels[id] as Label).text = tr("forge.track_rank") % [int(track["rank"]), max_rank]
		var mastered := status == Model.TRACK_MASTERED
		var shown := _fill_effects(_track_previews[id], {} if mastered else track.get("stats", {}), true)
		# Deux effets ou plus (ex. armure de Brèche) : ils suffisent, la description cède sa place
		(_track_descs[id] as Label).visible = shown < 2
		button.text = tr("forge.forge_button") % cost_text
		button.visible = not mastered
		(_track_mastered[id] as Control).visible = mastered
		_set_availability(button, RunForge.TRACK_PREFIX + id)
	_refresh_mutations(state)
	_refresh_tabs()
	_refresh_enchants()


func _refresh_mutations(state: Dictionary) -> void:
	var mutation_cfg: Dictionary = RunForge.config().get("mutations", {})
	var listed: Dictionary = mutation_cfg.get("list", {})
	var gate := Model.mutation_gate(state, mutation_cfg)
	var rank := int(state["rank"])
	_mutation_row.visible = not bool(gate["collapsed"])
	if bool(gate["collapsed"]):
		_mutation_lock.text = tr("forge.mutations_locked") % [int(gate["required"]), rank]
	elif bool(gate["complete"]):
		_mutation_lock.text = tr("forge.mutations_done")
	elif bool(gate["locked"]):
		_mutation_lock.text = tr("forge.mutations_next") % [int(gate["required"]), rank]
	else:
		_mutation_lock.text = tr("forge.mutations_open")
	var cost := _cost_text({"gold": int(mutation_cfg.get("gold", 75)), "bones": int(mutation_cfg.get("bones", 1))})
	for pair in [[_edge, "tranchant"], [_echo, "resonance"]]:
		var button: Button = pair[0]
		var branch: String = pair[1]
		var active: bool = (state["mutations"] as Array).has(branch)
		var entry: Dictionary = listed.get(branch, {})
		_fill_effects(_mutation_previews[branch], entry.get("stats", {}), false, active)
		button.text = tr("forge.mutate_button") % cost
		button.visible = not active
		(_mutation_active[branch] as Control).visible = active
		_set_availability(button, branch)
		# Verrou de rang : une phrase claire plutôt que le code du serveur (« Arme +2 requise »)
		if not active and bool(gate["locked"]):
			var note: Label = _reasons[button]
			note.text = tr("forge.mutation_requires") % int(gate["required"])
			note.visible = true


## Un seul onglet visible ; « Objets » rappelle s'il reste des objets à enchanter et la sève en poche.
func _refresh_tabs() -> void:
	var host := server.get("remote") == null
	if not host:
		_tab = "weapon"
	_tab_weapon.text = tr("forge.tab_weapon")
	_tab_items.text = tr("forge.tab_items") % server.wallet(_slot()).amount("sap")
	_tab_items.visible = host
	var weapon := _tab == "weapon"
	_tab_weapon.set_pressed_no_signal(weapon)
	_tab_items.set_pressed_no_signal(not weapon)
	_steps.visible = weapon
	_tracks_row.visible = weapon
	_mutations.visible = weapon
	_enchant_section.visible = not weapon and host
	if sheet != null:
		_plate_center.visible = false
		sheet.visible = true
		sheet.set("tab", _tab)
		sheet.set("enchant_index", _enchant_index)
		sheet.call("refresh", server, _slot())


func _refresh_enchants() -> void:
	# Invité réseau : l'enchantement n'est pas encore répliqué (MatchServer.ENCHANT_HOST_ONLY) ; section cachée.
	# Rien n'est tiré tant que l'onglet « Objets » n'est pas affiché : les propositions suivent ce que le joueur regarde
	if server.get("remote") != null or _tab != "items":
		return
	var items: Array = server.enchant_items(_slot())
	_enchant_hint.text = tr(Model.enchant_hint(items))
	_enchant_picker.visible = not items.is_empty()
	var cursor := Model.enchant_cursor(items, _enchant_index)
	_enchant_ids.clear()
	_enchant_item_id = ""
	var item: Dictionary = items[cursor] if cursor >= 0 else {}
	if not item.is_empty():
		_enchant_item_id = str(item["id"])
		var info := ItemDB.rarity_info(str(item["rarity"]))
		_enchant_item.text = tr("forge.enchant_item") % [str(item["name"]), str(info.get("label", "")),
			cursor + 1, items.size()]
		_enchant_item.add_theme_color_override("font_color", Color(str(info.get("color", "#ffffff"))))
		_enchant_prev.disabled = items.size() < 2
		_enchant_next.disabled = items.size() < 2
	var enchanted := str(item.get("enchant", "")) != ""
	_enchant_done.visible = enchanted
	if enchanted:
		_enchant_done_label.text = tr("forge.enchant_on") % str(item.get("enchant_label", ""))
	var choices: Array = [] if item.is_empty() or enchanted else server.enchant_choices(_slot(), _enchant_item_id)
	if enchanted:
		# Objet déjà enchanté : une seule carte, l'effet acquis (valeur actuelle), sans bouton
		var e := str(item["enchant"])
		var entry: Dictionary = Enchantments.catalog().get(e, {})
		choices = [{"id": e, "label": str(entry.get("label", e)), "desc": str(entry.get("desc", "")),
			"stats": Enchantments.scaled_stats(e, str(item["rarity"])), "owned": true}]
	_enchant_row.visible = not choices.is_empty()
	var cost := _cost_text(server.enchant_cost())
	for i in _enchant_buttons.size():
		var shown := i < choices.size()
		_enchant_cards[i].visible = shown
		if not shown:
			continue
		var choice: Dictionary = choices[i]
		var owned := bool(choice.get("owned", false))
		if not owned:
			_enchant_ids.append(str(choice["id"]))
		_enchant_names[i].text = str(choice["label"])
		_enchant_descs[i].text = str(choice.get("desc", ""))
		_fill_effects(_enchant_previews[i], choice.get("stats", {}), true, owned)
		var button := _enchant_buttons[i]
		button.visible = not owned
		if owned:
			(_reasons[button] as Label).visible = false
			continue
		button.text = tr("forge.enchant_button") % cost
		var reason: String = server.enchant_refusal(_slot(), _enchant_item_id, str(choice["id"]))
		button.disabled = reason != ""
		var note: Label = _reasons[button]
		note.text = server.enchant_text(reason, _slot())
		note.visible = button.disabled and not reason.is_empty()


func _enchant(index: int) -> void:
	if index >= _enchant_ids.size() or _enchant_item_id == "":
		return
	# L'écran reste sur l'objet enchanté (sinon il sauterait au suivant et le tirerait)
	_enchant_index = Model.enchant_cursor(server.enchant_items(_slot()), _enchant_index)
	var reason: String = server.buy_enchant(_slot(), _enchant_item_id, _enchant_ids[index])
	_status.text = tr("forge.enchanted")
	_status.add_theme_color_override("font_color", BETTER if reason == "" else WARN)
	if reason != "":
		_status.text = server.enchant_text(reason, _slot())
	_refresh()
	var focused := get_viewport().gui_get_focus_owner() as Button
	if focused == null or focused.disabled or not focused.is_visible_in_tree():
		_focus_available()


## Pastilles de rang : losanges pleins (acquis) ou creux (à forger), doublés du texte « Rang 1 / 3 ».
func _fill_pips(box: HBoxContainer, filled: Array[bool]) -> void:
	if box.get_child_count() != filled.size():
		for child in box.get_children():
			box.remove_child(child)
			child.queue_free()
		for i in filled.size():
			var holder := Control.new()
			# Rang en segments droits (refonte du 2026-12-14 : plus de losanges)
			holder.custom_minimum_size = Vector2(22, 26)
			holder.mouse_filter = Control.MOUSE_FILTER_IGNORE
			var gem := Panel.new()
			gem.size = Vector2(18, 4)
			gem.position = Vector2(2, 11)
			gem.mouse_filter = Control.MOUSE_FILTER_IGNORE
			holder.add_child(gem)
			box.add_child(holder)
	for i in filled.size():
		var gem := box.get_child(i).get_child(0) as Panel
		var sb := StyleBoxFlat.new()
		sb.bg_color = UiTheme.IVORY if filled[i] else Color(UiTheme.LINE, 0.16)
		gem.add_theme_stylebox_override("panel", sb)


## Une ligne par stat touchée : libellé discret, puis « avant → après » en grand (après en vert), sur une seule ligne ;
## le détail entre parenthèses (« −34 % → −38 % dégâts physiques ») passe en petit dessous. Calculé sur une copie des
## stats du héros (`HudModel.item_preview`). `current_only` (mutation active) : seulement la valeur actuelle.
## Renvoie le nombre de stats affichées.
func _fill_effects(box: VBoxContainer, item_stats: Dictionary, centered: bool, current_only := false) -> int:
	for child in box.get_children():
		box.remove_child(child)
		child.queue_free()
	var hero: Node = server.forge_hero(_slot())
	if hero == null or item_stats.is_empty():
		return 0
	var shown := 0
	for p: Dictionary in HudModel.item_preview(hero.get("stat_block"), {"id": "forge", "stats": item_stats},
			StatCatalog.apply_item, HudModel.stat_context(hero)):
		var parts := Model.split_detail(str(p["before"]), str(p["after"]))
		var stat := _label(str(p["label"]), SIZE_SMALL, UiTheme.TEXT_DIM)
		stat.name = "Stat"
		stat.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		if centered:
			stat.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
			if shown == 0:
				# Deux lignes réservées : les lignes « avant → après » s'alignent d'une carte à l'autre
				stat.custom_minimum_size.y = _lines_height(SIZE_SMALL, 2)
				stat.vertical_alignment = VERTICAL_ALIGNMENT_BOTTOM
		box.add_child(stat)
		var values := RichTextLabel.new()
		values.name = "Values"
		values.bbcode_enabled = true
		values.fit_content = true
		values.scroll_active = false
		values.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		values.mouse_filter = Control.MOUSE_FILTER_IGNORE
		values.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var size := SIZE_EFFECT if centered else SIZE_EFFECT - 2
		if (str(parts["before"]) + str(parts["after"])).length() > LONG_VALUE:
			size = SIZE_SMALL + 2
		values.add_theme_font_size_override("normal_font_size", size)
		values.add_theme_font_size_override("bold_font_size", size)
		values.add_theme_font_override("normal_font", UiTheme.number_font())   # « avant » et « après » dans la même police
		values.add_theme_font_override("bold_font", _strong_font)
		values.add_theme_color_override("default_color", UiTheme.TEXT)
		values.add_theme_color_override("font_outline_color", Color.BLACK)
		values.add_theme_constant_override("outline_size", 3)
		var gap := "  "
		var after := "[b][color=#" + BETTER.to_html(false) + "]" + _bb(str(parts["after"])) + "[/color][/b]"
		var line := _bb(str(parts["before"])) + gap + "[color=#" + UiTheme.TEXT_DIM.to_html(false) + "]→[/color]" \
			+ gap + after
		if current_only:
			line = "[b][color=#" + BETTER.to_html(false) + "]" + _bb(str(parts["before"])) + "[/color][/b]"
		values.text = "[center]" + line + "[/center]" if centered else line
		box.add_child(values)
		var detail_text := str(parts["detail"])
		if current_only:
			detail_text = str(parts["detail_before"])
		if detail_text != "":
			var detail := _label(detail_text, SIZE_SMALL, UiTheme.TEXT_DIM)
			detail.name = "Detail"
			detail.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			if centered:
				detail.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
			box.add_child(detail)
		shown += 1
	return shown


## Hauteur de `lines` lignes de texte du corps à la taille `size`.
func _lines_height(size: int, lines: int) -> float:
	return UiTheme.build().default_font.get_height(size) * lines


## Pastille dorée en casse normale (« Active », « Maîtrisée ») : or = récompense acquise (art bible).
func _badge(text: String) -> PanelContainer:
	var badge := PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(UiTheme.GOLD, 0.12)
	sb.border_color = Color(UiTheme.GOLD, 0.8)
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(4)
	sb.content_margin_left = 14
	sb.content_margin_right = 14
	sb.content_margin_top = 4
	sb.content_margin_bottom = 4
	badge.add_theme_stylebox_override("panel", sb)
	var label := _label(text, SIZE_BUTTON, UiTheme.GOLD)
	label.add_theme_font_override("font", _strong_font)
	badge.add_child(label)
	return badge


## Échappe les crochets d'une valeur affichée en BBCode.
static func _bb(text: String) -> String:
	return text.replace("[", "[lb]")


## Coût lisible : « 56 or · 2 ferrite ».
func _cost_text(cost: Dictionary) -> String:
	var keys := {"gold": "forge.cost_gold", "ferrite": "forge.cost_ferrite", "bones": "forge.cost_bones",
		"sap": "forge.cost_sap"}
	var parts: PackedStringArray = []
	for part: Array in Model.cost_parts(cost):
		parts.append(tr(keys[part[1]]) % int(part[0]))
	return tr("forge.cost_separator").join(parts)


func _pad_label(pad: String) -> String:
	return "X" if pad == tr("input.pad.n") % JOY_BUTTON_X else pad


func _set_availability(button: Button, action: String) -> void:
	var reason: String = server.forge_refusal(action, _slot())
	button.disabled = reason != ""
	var note: Label = _reasons[button]
	note.text = server.forge_text(reason, action, _slot())   # clé traduite ici (aussi chez un invité réseau)
	note.visible = button.visible and button.disabled and not reason.is_empty()


func _buy(action: String) -> void:
	var reason: String = server.buy_at_forge(action, _slot())
	_status.text = tr("forge.bought") if action.begins_with(RunForge.TRACK_PREFIX) else tr("forge.mutated")
	_status.add_theme_color_override("font_color", BETTER if reason == "" else WARN)
	if reason != "":
		_status.text = server.forge_text(reason, action, _slot())
	if sheet != null:
		sheet.call("set_status", _status.text, BETTER if reason == "" else WARN)
		if _tab == "weapon":
			sheet.call("focus_first")
			return
	var focused := get_viewport().gui_get_focus_owner() as Button
	if focused == null or focused.disabled or not focused.is_visible_in_tree():
		_focus_available()


func _focus_available() -> void:
	var order: Array = []
	if sheet != null:
		sheet.call("focus_first")
		return
	if _tab == "items":
		order.append_array(_enchant_buttons)
		order.append_array([_enchant_next, _tab_weapon])
	elif sheet != null:
		sheet.call("focus_first")
		return
	else:
		order.append_array(_track_buttons.values())
		order.append_array([_edge, _echo])
	order.append(_close_button)
	for button: Button in order:
		if button and not button.disabled and button.is_visible_in_tree():
			button.grab_focus()
			return


# --- Briques ---------------------------------------------------------------------------------------------------------

## Carte en éclat de verre (`PlatePanel`, PNG conservé) avec un fond intérieur sombre pour la lecture ;
## contenu = VBox (enfant 0 → 0).
func _card(parent: Control, card_name: String, pad_y := 14) -> PanelContainer:
	var card := PanelContainer.new()
	card.name = card_name
	card.theme_type_variation = &"PlatePanel"
	parent.add_child(card)
	var inner := PanelContainer.new()
	inner.name = "Inner"
	var ink := StyleBoxFlat.new()
	ink.bg_color = CARD_INK
	ink.set_corner_radius_all(2)
	ink.content_margin_left = CARD_PAD
	ink.content_margin_right = CARD_PAD
	ink.content_margin_top = pad_y
	ink.content_margin_bottom = pad_y
	inner.add_theme_stylebox_override("panel", ink)
	card.add_child(inner)
	inner.add_child(VBoxContainer.new())
	return card


## Bouton d'achat : chiffres Inter (chiffres du prix stables), assez haut pour la manette.
func _action_button(parent: VBoxContainer, action: Callable) -> Button:
	var button := Button.new()
	button.custom_minimum_size.y = 50
	button.add_theme_font_override("font", _strong_font)
	button.add_theme_font_size_override("font_size", SIZE_BUTTON)
	button.add_theme_color_override("font_disabled_color", Color(UiTheme.TEXT_DIM, 0.85))
	button.pressed.connect(action)
	parent.add_child(button)
	return button


## La carte s'éclaire quand son bouton a le focus clavier / manette.
func _highlight_on_focus(button: Button, card: Control) -> void:
	button.focus_entered.connect(func() -> void: card.self_modulate = Color(1.25, 1.25, 1.25))
	button.focus_exited.connect(func() -> void: card.self_modulate = Color.WHITE)


func _rule() -> ColorRect:
	var line := ColorRect.new()
	line.color = Color(UiTheme.LINE, 0.16)
	line.custom_minimum_size.y = 1
	line.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return line


func _label(content: String, size: int, color := Color.WHITE) -> Label:
	var label := Label.new()
	label.text = content
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", color)
	label.add_theme_color_override("font_outline_color", Color.BLACK)
	label.add_theme_constant_override("outline_size", 5)
	return label
