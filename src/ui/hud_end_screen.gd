extends Control
## Écran de fin de partie (GDD HUD de combat R7, CA-08) : Victoire / Défaite, cause, bilan (temps, kills, niveau,
## vague atteinte, dégâts), boutons « Rejouer » (Entrée, focus par défaut) et « Hub » (Échap).
## Panneau semi-transparent construit en code ; le texte vient de `combat_hud_model.end_summary()`.
## Il n'agit sur le jeu que par ses deux signaux (le HUD relance la scène ou retourne au hub).
## Exemple : `var s := HudEndScreen.new(); hud.add_child(s); s.show_summary(Model.end_summary(false, "time", 754.0, 120, 9, 7))`
##
## Verrou : les boutons ne répondent qu'après `lock` secondes (le temps du fondu), puis seulement quand le joueur a cessé
## d'appuyer pendant `lock_quiet` secondes, et au plus tard après `lock_max` secondes (`hud.json` > `end_screen_lock*`).
## Saut et « valider » partagent la même touche (Espace, bouton A) : sans ce verrou, un appui lancé en plein combat
## relançait la partie avant qu'on ait vu le bilan.

signal replay_requested
signal hub_requested

const UiThemeScript := preload("res://src/ui/ui_theme.gd")
const Model := preload("res://src/ui/combat_hud_model.gd")
const MetaEndPanel := preload("res://src/ui/meta_end_panel.gd")
const EndRecapPanel := preload("res://src/ui/end_recap_panel.gd")
## Rouge de la cause d'une défaite (art bible : rouge = danger corps à corps / défaite), or d'une victoire.
const DEFEAT_COLOR := Color("#e0331f")

var title_label: Label
var cause_label: Label
var lines_label: Label
## Bloc « Maîtrise » (PM, objectifs, rang, déblocages — GDD Méta-progression) ; caché sans bilan.
var meta_panel: VBoxContainer
## Récapitulatif (dégâts par source, objets décisifs), colonne de droite ; caché sans dégât mesuré.
var recap_panel: VBoxContainer
var replay_button: Button
var hub_button: Button

## Verrou, en secondes : durée minimale, calme exigé après le dernier appui, durée maximale (posés par le HUD).
var lock := 0.8
var lock_quiet := 0.35
var lock_max := 2.5
## Vrai dès que les boutons répondent.
var unlocked := false
## Vrai dès qu'une demande est partie : une seule par écran, les appuis suivants sont ignorés.
var answered := false

var _shown_ms := -1
var _last_press_ms := -1


func _ready() -> void:
	name = "EndScreen"
	process_mode = Node.PROCESS_MODE_ALWAYS
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP
	var center := CenterContainer.new()
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var plate := PanelContainer.new()
	var style := StyleBoxFlat.new()
	style.bg_color = Color(UiThemeScript.INK, 0.78)
	style.border_color = Color(UiThemeScript.TEXT_DIM, 0.6)
	style.set_border_width_all(2)
	style.set_corner_radius_all(8)
	style.content_margin_left = 48
	style.content_margin_right = 48
	style.content_margin_top = 28
	style.content_margin_bottom = 32
	plate.add_theme_stylebox_override("panel", style)
	center.add_child(plate)
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(560, 0)
	box.add_theme_constant_override("separation", 14)
	plate.add_child(box)
	title_label = _label(box, 84, UiThemeScript.TEXT)
	title_label.theme_type_variation = &"TitleLabel"
	cause_label = _label(box, 30, DEFEAT_COLOR)
	# Deux colonnes : bilan et Maîtrise à gauche, récapitulatif à droite (il reste caché sans dégât mesuré, et le
	# panneau retrouve alors sa largeur d'avant)
	var columns := HBoxContainer.new()
	columns.alignment = BoxContainer.ALIGNMENT_CENTER
	columns.add_theme_constant_override("separation", 56)
	box.add_child(columns)
	var left := VBoxContainer.new()
	left.custom_minimum_size = Vector2(560, 0)
	left.add_theme_constant_override("separation", 14)
	columns.add_child(left)
	lines_label = _label(left, 24, UiThemeScript.TEXT)
	meta_panel = MetaEndPanel.new()
	left.add_child(meta_panel)
	recap_panel = EndRecapPanel.new()
	columns.add_child(recap_panel)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 18)
	box.add_child(row)
	replay_button = _button(row, tr("Rejouer  (Entrée)"))
	replay_button.pressed.connect(_request_replay)
	hub_button = _button(row, tr("Hub  (Échap)"))
	hub_button.pressed.connect(_request_hub)
	replay_button.focus_neighbor_right = replay_button.get_path_to(hub_button)
	hub_button.focus_neighbor_left = hub_button.get_path_to(replay_button)
	visible = false


func _label(parent: Control, size: int, color: Color) -> Label:
	var l := Label.new()
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 4)
	parent.add_child(l)
	return l


func _button(parent: Control, text: String) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(260, 56)
	b.add_theme_font_size_override("font_size", 24)
	b.disabled = true   # verrou : activé par `_refresh` une fois l'écran apparu et le joueur calme
	# Focus clavier / manette : liseré clair propre à ces boutons, distinct du survol de la souris (le thème donne
	# le même cadre aux deux) et lisible sans la couleur.
	b.add_theme_stylebox_override("focus", _focus_box())
	parent.add_child(b)
	return b


static func _focus_box() -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.draw_center = false
	sb.border_color = UiThemeScript.TEXT
	sb.set_border_width_all(2)
	sb.set_corner_radius_all(8)
	sb.set_expand_margin_all(4.0)
	return sb


## Affiche le bilan `summary` = {title, cause, lines} et donne le focus à « Rejouer ».
func show_summary(summary: Dictionary) -> void:
	title_label.text = str(summary.get("title", ""))
	var cause := str(summary.get("cause", ""))
	cause_label.text = cause
	cause_label.visible = cause != ""
	if cause == "":
		title_label.add_theme_color_override("font_color", UiThemeScript.GOLD)
	lines_label.text = "\n".join(summary.get("lines", []))
	visible = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_shown_ms = Time.get_ticks_msec()
	_refresh()


## Affiche le bilan de méta-progression de la partie (`ProfileService.last_meta_report`) sous le bilan de combat.
func show_meta(report: Dictionary) -> void:
	meta_panel.call("show_report", report)


## Affiche le récapitulatif de la partie (`EndRecapModel.build`) à droite du bilan ; `accent` = couleur du héros,
## `rarities` = `loot_items.json > rarities`, `layout` = `hud.json > end_recap` (largeurs `bar_width`, `name_width`,
## `percent_width`, `reason_width`).
func show_recap(recap: Dictionary, accent: Color, rarities: Dictionary, layout: Dictionary = {}) -> void:
	for key: String in ["bar_width", "name_width", "percent_width", "reason_width"]:
		if layout.has(key):
			recap_panel.set(key, int(layout[key]))
	recap_panel.call("show_recap", recap, accent, rarities)


## Secondes écoulées depuis l'affichage, en temps réel (insensible à la pause et au ralenti).
func age() -> float:
	return 0.0 if _shown_ms < 0 else float(Time.get_ticks_msec() - _shown_ms) / 1000.0


## Secondes depuis le dernier appui reçu pendant le verrou (INF si aucun).
func since_press() -> float:
	return INF if _last_press_ms < 0 else float(Time.get_ticks_msec() - _last_press_ms) / 1000.0


func _process(_delta: float) -> void:
	if _shown_ms >= 0 and not unlocked:
		_refresh()


## Fondu d'apparition pendant le verrou, puis déverrouillage : boutons actifs, focus sur « Rejouer ».
func _refresh() -> void:
	modulate.a = Model.end_reveal(age(), lock)
	if not Model.end_buttons_unlocked(age(), since_press(), lock, lock_quiet, lock_max):
		return
	unlocked = true
	replay_button.disabled = false
	hub_button.disabled = false
	replay_button.grab_focus()


## Pendant le verrou, chaque appui (touche, bouton de manette, clic) le prolonge, sans être absorbé.
func _input(event: InputEvent) -> void:
	if _shown_ms < 0 or unlocked or not event.is_pressed() or event.is_echo():
		return
	if event is InputEventKey or event is InputEventJoypadButton or event is InputEventMouseButton \
			or event is InputEventAction:
		_last_press_ms = Time.get_ticks_msec()


## Échap = Hub, une fois le verrou levé. Entrée est laissée au bouton qui a le focus.
func _unhandled_input(event: InputEvent) -> void:
	if visible and unlocked and not answered and event.is_action_pressed("ui_cancel"):
		get_viewport().set_input_as_handled()
		_request_hub()


func _request_replay() -> void:
	if not unlocked or answered:
		return
	answered = true
	replay_requested.emit()


func _request_hub() -> void:
	if not unlocked or answered:
		return
	answered = true
	hub_requested.emit()
