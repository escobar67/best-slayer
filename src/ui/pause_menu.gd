extends CanvasLayer
## Menu pause (GDD Menus & hub R7, R8) : Échap ouvre/ferme.
## Solo : le jeu est figé. Reprendre · Suspendre · Retour à l'accueil (= défaite) · Options · Signaler un bug (si
## alpha.json a une URL) · Abandonner (= défaite) · Retour au hub · Quitter.
## Les options sont gardées dans user://settings.cfg.
## Tutoriel (`tutorial_mode`, 2026-11-15) : Reprendre · Retour à l'accueil (avec confirmation) · Options ; ni
## suspension, ni abandon, ni retour au hub.
## Coop (plan multijoueur E06a ; GDD Multijoueur PVE, règle commune 2) : le menu s'affiche PAR-DESSUS le jeu, qui
## continue (la pause passe par `MatchServer.set_paused`, refusé hors solo) ; seule la souris est libérée. Abandonner
## fait quitter la partie au seul joueur local (`MatchServer.abandon(slot)`), qui retourne au hub ; les autres
## continuent (défaite seulement s'il était le dernier joueur connecté).

const BuildInfo := preload("res://src/core/build_info.gd")
const GameData := preload("res://src/core/game_data.gd")
const OptionsMenu := preload("res://src/ui/options_menu.gd")

const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")
const LocalInput := preload("res://src/gameplay/player/local_input.gd")
const NetSession := preload("res://src/net/net_session.gd")
const HUB_SCENE := "res://src/levels/hub/hub.tscn"
const HOME_SCENE := "res://src/ui/main_menu.tscn"
const HudForgeSkin := preload("res://src/ui/hud_forge_skin.gd")
const PauseSheet := preload("res://src/ui/pause_sheet.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")

var wave_manager: Node
## Écran de pause v3 (pause_sheet.gd, `hud.json > forged_hud.enabled`) : fiche du héros et bilan ; null sinon.
var sheet: Control
## Plaque du centre (sous-écrans : options, combos, confirmation) ; cachée sur l'écran principal de la fiche v3.
var _centre_plate: Control
var _shade: ColorRect
var _root: Control
var _main: VBoxContainer
var _options: VBoxContainer  # OptionsMenu
var _confirm: VBoxContainer
## Liste des combos du héros local (bouton « Combos »), reconstruite à chaque ouverture.
var _combos: VBoxContainer
var _combo_list: VBoxContainer
var _open := false
var _paused_by_me := false
## Vrai si le menu a été ouvert alors que l'écran d'amélioration tenait déjà le jeu en pause (solo).
var _over_offer := false
var _suspend_button: Button
## Vrai dans le tutoriel : le menu n'offre que Reprendre, Retour à l'accueil et Options.
var tutorial_mode := false
## Boutons propres à une partie (masqués dans le tutoriel) et bouton « Retour à l'accueil » (tutoriel seulement).
var _match_buttons: Array[Button] = []
var _home_button: Button
## Rappel « la partie continue » sous le titre (coop seulement).
var _coop_note: Label
## Avertissement de la confirmation d'abandon (défaite en solo, départ du seul joueur local en coop).
var _abandon_warning: Label
## Lecteur d'entrées du héros local retenu tant que le menu est ouvert (coop : le jeu continue derrière, le héros ne
## doit recevoir aucune commande ; relecture G1).
var _held_input: Node
## Changement de scène (retour au hub, à l'accueil). Les tests le remplacent pour ne jamais quitter la scène de test ;
## invalide = `change_scene_to_file`.
var change_scene: Callable = Callable()
## Fermeture du jeu (« Quitter » confirmé). Les tests la remplacent pour ne jamais fermer le jeu de test ;
## invalide = `NetSession.quit_game` (l'adieu réseau part d'abord en coop).
var quit_fn: Callable = Callable()
var _quit_button: Button


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 20
	_build()
	_root.visible = false


func _input(event: InputEvent) -> void:
	if not event.is_action_pressed("ui_cancel"):
		return
	if _open:
		if _options.visible and _options.is_capturing():
			return  # Échap annule la capture (géré par le menu d'options)
		if _options.visible or _confirm.visible or _combos.visible:
			_show(_main)
		else:
			close()
		get_viewport().set_input_as_handled()
		return
	# Pas après la fin, ni par-dessus une autre pause que celle de l'écran d'amélioration (solo : audit point 29)
	if wave_manager and bool(wave_manager.get("game_over")):
		return
	if get_tree().paused and not _offer_screen_open():
		return
	open()
	get_viewport().set_input_as_handled()


func open() -> void:
	_open = true
	_root.visible = true
	_show(_main)
	var can := wave_manager != null and bool(wave_manager.call("can_suspend"))
	_suspend_button.disabled = not can
	_suspend_button.text = tr("pause.suspend") if can else tr("pause.suspend_later")
	if not can and not _is_solo():
		_suspend_button.text = tr("pause.suspend_coop")
	for b in _match_buttons:
		b.visible = not tutorial_mode
	_coop_note.visible = not _is_solo()
	if sheet != null:
		var hud := get_parent()
		sheet.call("refresh", Feedback.local_hero_near(self), _server(), wave_manager,
			str(hud.call("_map_name")) if hud != null and hud.has_method("_map_name") else "")
	_abandon_warning.text = tr(abandon_warning_key(_is_solo(), _is_online_host()))
	# Mémorise qui a mis le jeu en pause : ouvert par-dessus l'écran d'amélioration (déjà en pause), fermer le menu
	# ne doit pas relancer le jeu tant que l'écran reste ouvert (audit point 29)
	_over_offer = get_tree().paused
	_set_paused(true)
	_paused_by_me = get_tree().paused and not _over_offer
	if _held_input == null:
		_held_input = LocalInput.hold(Feedback.local_hero_near(self))
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func close() -> void:
	_open = false
	_root.visible = false
	if _paused_by_me:
		_set_paused(false)
	_paused_by_me = false
	LocalInput.release(_held_input)
	_held_input = null
	# Retour à l'écran d'amélioration : il garde la souris visible
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE if _over_offer and _offer_screen_open() else Input.MOUSE_MODE_CAPTURED
	_over_offer = false


## Vrai si un écran d'amélioration (groupe « offer_screen ») est ouvert : en solo, il a mis le jeu en pause.
func _offer_screen_open() -> bool:
	for node in get_tree().get_nodes_in_group(&"offer_screen"):
		if node.has_method("is_offer_open") and bool(node.call("is_offer_open")):
			return true
	return false


## Quitte la partie vers `path` (hub ou accueil), par `change_scene` s'il est fourni.
func _go(path: String) -> void:
	if change_scene.is_valid():
		change_scene.call(path)
	else:
		get_tree().change_scene_to_file(path)


## Serveur de la partie (null hors arène : tutoriel, scènes de test).
func _server() -> Node:
	var server: Variant = wave_manager.get("server") if wave_manager != null else null
	return server as Node if is_instance_valid(server) else null


## Vrai hors coop / PVP (sans serveur : tutoriel, scènes de test → solo).
## Clé du texte d'avertissement d'« Abandonner » (audit du 2026-12-04, point 12) : solo = défaite ; coop = les alliés
## continuent ; hôte d'une coop en ligne = la partie se termine pour tous (pas de migration d'hôte, ADR-0015).
static func abandon_warning_key(solo: bool, online_host: bool) -> String:
	if solo:
		return "pause.abandon_warning"
	return "pause.abandon_warning_host" if online_host else "pause.abandon_warning_coop"


## Clé du texte de confirmation de « Quitter » (audit du 2026-12-04, point 54). Solo : fermer le jeu n'enregistre ni
## abandon ni suspension, la partie en cours est perdue. Invité en ligne : les alliés continuent sans lui. Hôte en
## ligne ou coop locale (`ends_for_all`) : fermer le jeu termine la partie de tous.
static func quit_warning_key(solo: bool, ends_for_all: bool) -> String:
	if solo:
		return "pause.quit_warning"
	return "pause.quit_warning_host" if ends_for_all else "pause.quit_warning_coop"


## Vrai sur l'hôte d'une partie en ligne : son départ ferme la session des invités.
func _is_online_host() -> bool:
	var session := get_tree().get_first_node_in_group(&"net_session")
	return session != null and session.has_method("is_host") and bool(session.call("is_host"))


func _is_solo() -> bool:
	var server := _server()
	return server == null or not server.has_method("is_solo") or bool(server.call("is_solo"))


## Pause de la simulation : par le serveur (ADR-0011 ; ignorée hors solo), directe sans serveur (tutoriel).
func _set_paused(on: bool) -> void:
	var server := _server()
	if server != null and server.has_method("set_paused"):
		server.call("set_paused", on)
	else:
		get_tree().paused = on


func _show(panel: Control) -> void:
	for p in [_main, _options, _confirm, _combos]:
		p.visible = p == panel
	if sheet != null:
		sheet.visible = panel == _main
		# Fiche v3 : la plaque du centre n'a plus de contenu sur l'écran principal (le menu est dans la fiche) ; visible,
		# elle dessinait un vieux rond au milieu de l'écran (retour de Juan David du 2026-12-15)
		_centre_plate.visible = panel != _main


func _build() -> void:
	_root = Control.new()
	_root.add_to_group(&"ui_modal")   # visible = menu au premier plan : l'écran d'amélioration en bande lui laisse les touches
	add_child(_root)
	_root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var shade := ColorRect.new()
	shade.color = Color(0.03, 0.02, 0.05, 0.7)
	_root.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_shade = shade
	var center := CenterContainer.new()
	_root.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var plate := PanelContainer.new()
	center.add_child(plate)
	var stack := VBoxContainer.new()
	plate.add_child(stack)
	_main = _panel(stack, tr("pause.title"))
	_coop_note = Label.new()
	_coop_note.name = "CoopNote"
	_coop_note.text = tr("pause.coop_running")
	_coop_note.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_coop_note.add_theme_font_size_override("font_size", 22)
	_coop_note.visible = false
	_main.add_child(_coop_note)
	_button(_main, tr("pause.resume"), close)
	_suspend_button = Button.new()
	_style_entry(_suspend_button)
	_suspend_button.pressed.connect(_suspend)
	_main.add_child(_suspend_button)
	_match_buttons.append(_suspend_button)
	# Retour à l'écran d'accueil, après confirmation. Tutoriel : rien n'est perdu. Partie (build alpha testeurs,
	# 2026-11-16) : la partie est abandonnée (défaite), comme pour le retour au hub.
	_home_button = _button(_main, tr("pause.back_home"), func() -> void:
		var question := tr("pause.home_confirm") if tutorial_mode else tr("pause.home_confirm_match")
		var d: Control = ConfirmDialog.ask(_root, question, tr("pause.home_yes"), tr("pause.abandon_no"))
		d.connect("confirmed", func() -> void:
			if tutorial_mode:
				close()
			else:
				_abandon()
			_set_paused(false)
			_go(HOME_SCENE)))
	_button(_main, tr("pause.combos"), _open_combos).name = "CombosButton"
	_button(_main, tr("pause.options"), func() -> void: _show(_options))
	# Build alpha : « Signaler un bug » (alpha.json, version en paramètre) ; absent si l'URL est vide
	var bug_url := BuildInfo.bug_url(BuildInfo.load_info(), GameData.data_version)
	if not bug_url.is_empty():
		_button(_main, tr("menu.report_bug"), func() -> void: OS.shell_open(bug_url)).name = "BugReportButton"
	_match_buttons.append(_button(_main, tr("pause.abandon"), func() -> void: _show(_confirm)))
	# CA-06 : tout abandon demande confirmation, y compris le retour au hub
	_match_buttons.append(_button(_main, tr("pause.back_to_hub"), func() -> void:
		var d: Control = ConfirmDialog.ask(_root, tr("pause.hub_confirm"),
				tr("pause.hub_yes"), tr("pause.abandon_no"))
		d.connect("confirmed", func() -> void:
			_abandon()
			_set_paused(false)
			_go(HUB_SCENE))))
	# Coop : l'adieu part avant la fermeture (délai borné, audit point 10) ; solo : immédiat
	# Audit point 54 : en partie, « Quitter » demande confirmation (en pleine vague, un clic perdait la partie)
	_quit_button = _button(_main, tr("pause.quit"), _ask_quit)
	_match_buttons.append(_quit_button)
	_options = OptionsMenu.new()
	stack.add_child(_options)
	_options.closed.connect(func() -> void: _show(_main))
	_combos = _panel(stack, tr("pause.combos"))
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(900, 520)
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_combos.add_child(scroll)
	_combo_list = VBoxContainer.new()
	_combo_list.name = "ComboList"
	_combo_list.custom_minimum_size = Vector2(880, 0)
	_combo_list.add_theme_constant_override("separation", 10)
	scroll.add_child(_combo_list)
	_button(_combos, tr("pause.combos_back"), func() -> void: _show(_main))
	_confirm = _panel(stack, tr("pause.abandon_title"))
	var warn := Label.new()
	warn.text = tr("pause.abandon_warning")
	warn.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_confirm.add_child(warn)
	_abandon_warning = warn
	_button(_confirm, tr("pause.abandon_yes"), _abandon_and_leave)
	_button(_confirm, tr("pause.abandon_no"), func() -> void: _show(_main))
	if HudForgeSkin.enabled(GameData.get_domain("hud")):
		_build_sheet()


## Pause v3 (maquette validée le 2026-12-14) : le menu passe dans la colonne de gauche de la fiche, en entrées de texte
## sans cadre (Cormorant) ; les sous-écrans (options, combos, confirmation) restent au centre.
func _build_sheet() -> void:
	_shade.color = Color(0.015, 0.015, 0.025, 0.93)
	sheet = PauseSheet.new()
	sheet.name = "PauseSheet"
	_root.add_child(sheet)
	_root.move_child(sheet, 1)
	# Le CenterContainer plein écran (sous-écrans au centre) et sa plaque sont dessinés au-dessus de la fiche : en
	# MOUSE_FILTER_PASS (défaut des Container), ils gardaient tous les clics et le menu de gauche ne répondait plus
	# (bug du 2026-12-15). Ils laissent passer la souris ; les boutons des sous-écrans la reçoivent toujours.
	var plate := _main.get_parent().get_parent() as Control
	_centre_plate = plate
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	(plate.get_parent() as Control).mouse_filter = Control.MOUSE_FILTER_IGNORE
	_main.get_parent().remove_child(_main)
	sheet.get("menu_host").add_child(_main)
	(_main.get_child(0) as CanvasItem).visible = false   # titre : porté par la fiche
	_main.add_theme_constant_override("separation", 2)
	var gold := Color8(184, 151, 90)
	var normal := StyleBoxEmpty.new()
	normal.content_margin_left = 40
	var lit := StyleBoxFlat.new()
	lit.bg_color = Color(gold, 0.12)
	lit.border_color = gold
	lit.border_width_left = 2
	lit.content_margin_left = 40
	for c in _main.get_children():
		var b := c as Button
		if b == null:
			continue
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.custom_minimum_size = Vector2(540, 50)
		b.add_theme_font_override("font", UiFonts.celeste_title())
		b.add_theme_font_size_override("font_size", 32)
		b.add_theme_color_override("font_color", Color8(237, 230, 214))
		b.add_theme_color_override("font_hover_color", Color8(255, 248, 232))
		b.add_theme_color_override("font_focus_color", Color8(255, 248, 232))
		b.add_theme_color_override("font_disabled_color", Color(Color8(237, 230, 214), 0.4))
		b.add_theme_stylebox_override("normal", normal)
		b.add_theme_stylebox_override("disabled", normal)
		b.add_theme_stylebox_override("pressed", lit)
		b.add_theme_stylebox_override("hover", lit)
		b.add_theme_stylebox_override("focus", lit)


## Lignes de la liste des combos d'une fiche héros (`combo_help` : name, input, effect) ; vide si la fiche n'en a pas.
static func combo_lines(hero: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	var raw: Variant = hero.get("combo_help", [])
	if raw is Array:
		for e in raw:
			if e is Dictionary and not str(e.get("name", "")).is_empty():
				out.append(e)
	return out


## Affiche les combos du héros du joueur local (celui dont le menu est ouvert).
func _open_combos() -> void:
	for c in _combo_list.get_children():
		_combo_list.remove_child(c)
		c.queue_free()
	var node := Feedback.local_hero_near(self)
	var hero: Variant = node.get("hero") if node != null else null
	var lines := combo_lines(hero as Dictionary) if hero is Dictionary else ([] as Array[Dictionary])
	if lines.is_empty():
		var none := Label.new()
		none.text = tr("pause.combos_none")
		_combo_list.add_child(none)
	for e in lines:
		var title := Label.new()
		title.text = str(e.get("name", "")) + "  ·  " + str(e.get("input", ""))
		title.add_theme_font_size_override("font_size", 26)
		title.add_theme_color_override("font_color", Color(1.0, 0.82, 0.35))
		_combo_list.add_child(title)
		var effect := Label.new()
		effect.text = str(e.get("effect", ""))
		effect.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		effect.add_theme_font_size_override("font_size", 22)
		_combo_list.add_child(effect)
	_show(_combos)


func _panel(parent: Control, title: String) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(460, 0)
	box.add_theme_constant_override("separation", 2)
	parent.add_child(box)
	# Titre aligné à gauche sur la marge des entrées, trait fin dessous (refonte du 2026-12-14 : plus de titre centré
	# géant dans un cadre orné ; même langage que l'accueil).
	var t := Label.new()
	t.text = title.to_upper()
	t.theme_type_variation = &"HeaderLabel"
	t.add_theme_font_size_override("font_size", 44)
	t.add_theme_constant_override("outline_size", 0)
	box.add_child(t)
	var rule := ColorRect.new()
	rule.color = Color(UiTheme.LINE, 0.22)
	rule.custom_minimum_size.y = 1
	rule.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_child(rule)
	var gap := Control.new()
	gap.custom_minimum_size.y = 4
	box.add_child(gap)
	return box


func _button(parent: Control, text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	_style_entry(b)
	b.pressed.connect(action)
	parent.add_child(b)
	return b


## Entrée du menu pause : texte seul aligné à gauche, bandeau acier pâle au focus (variation `MenuItem` de l'accueil,
## en plus petit : la liste compte jusqu'à neuf entrées).
func _style_entry(b: Button) -> void:
	b.theme_type_variation = &"MenuItem"
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.custom_minimum_size = Vector2(460, 46)
	b.add_theme_font_size_override("font_size", 24)
	# Un seul état actif : le survol de la souris déplace le focus (comme à l'accueil)
	b.mouse_entered.connect(func() -> void:
		if not b.disabled and b.is_visible_in_tree():
			b.grab_focus())


func _abandon() -> void:
	close()
	if wave_manager and wave_manager.has_method("abandon"):
		wave_manager.call("abandon")


## « Abandonner » confirmé. Solo : défaite (l'écran de fin s'affiche). Coop : le joueur local a quitté la partie, qui
## continue sans lui ; il retourne au hub (sauf s'il était le dernier : défaite et écran de fin, comme en solo).
func _abandon_and_leave() -> void:
	# Débordement en local (plan PvP lot 6) : l'abandon termine la partie, l'écran de fin PvP dit « Partie abandonnée »
	# et ramène à l'accueil ou au salon (les bots ne continuent pas sans joueur, pas de détour par le hub)
	var versus: Variant = wave_manager.get("versus") if wave_manager != null else null
	var server: Variant = wave_manager.get("server") if wave_manager != null else null
	if versus is Node and is_instance_valid(versus) and (versus as Node).has_method("abandon_local") \
			and not (server is Node and (server as Node).has_meta(&"online_match")):
		close()
		(versus as Node).call("abandon_local")
		return
	var solo := _is_solo()
	_abandon()
	if solo or (wave_manager != null and bool(wave_manager.get("game_over"))):
		return
	_set_paused(false)
	_go(HUB_SCENE)


## « Quitter » : boîte de confirmation ; confirmer ferme le jeu, annuler rend le focus au bouton.
func _ask_quit() -> void:
	var session := get_tree().get_first_node_in_group(&"net_session")
	var online := session != null and session.has_method("is_online") and bool(session.call("is_online"))
	var key := quit_warning_key(_is_solo(), _is_online_host() or not online)
	var d: Control = ConfirmDialog.ask(_root, key, "pause.quit_yes", "pause.abandon_no")
	d.connect("confirmed", func() -> void:
		if quit_fn.is_valid():
			quit_fn.call()
		else:
			NetSession.quit_game(get_tree()))
	d.connect("cancelled", func() -> void:
		if is_instance_valid(_quit_button) and _quit_button.is_visible_in_tree():
			_quit_button.grab_focus())


func _suspend() -> void:
	if wave_manager and bool(wave_manager.call("suspend")):
		_set_paused(false)
		_go(HUB_SCENE)
