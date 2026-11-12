extends Control
## Écran de fin de partie (GDD HUD de combat R7, CA-08) : illustration, titre, cause, bilan en colonnes
## (temps, kills, niveau, vague atteinte) et boutons « Rejouer » / « Retour au hub ».
## Affichage seul : il n'écrit rien dans la partie. Il émet `replay_requested` ou `hub_requested` et c'est le HUD
## qui change de scène (ADR-0002). Construit en code (ADR-0014), thème « Cour des Astres Morts ».
##
## Verrou : les boutons ne répondent qu'après `lock` secondes (le temps que l'écran apparaisse en fondu), puis
## seulement quand le joueur a cessé d'appuyer pendant `lock_quiet` secondes, et au plus tard après `lock_max`
## secondes (`hud.json` > `end_screen_lock*`). Saut et « valider » partagent la même touche (Espace, bouton A) :
## sans ce verrou, un appui lancé en plein combat relançait la partie avant qu'on ait vu le bilan.

## Le joueur demande une nouvelle partie (bouton Rejouer, Entrée).
signal replay_requested
## Le joueur demande le retour au hub (bouton Retour au hub, Échap).
signal hub_requested

const UiTheme := preload("res://src/ui/ui_theme.gd")
const Model := preload("res://src/ui/combat_hud_model.gd")

## Bande horizontale de l'écran (début, fin, en fraction de la largeur) où le contenu est centré, selon l'illustration :
## à la victoire le héros est debout à droite, le contenu se cale donc à gauche ; à la défaite il est à genoux en bas
## à gauche et le centre de l'image est libre.
const CONTENT_SPAN_WON := Vector2(0.0, 0.72)
const CONTENT_SPAN_LOST := Vector2(0.0, 1.0)

## Verrou, en secondes : durée minimale, calme exigé après le dernier appui, durée maximale. À poser avant
## `show_result` (le HUD les lit dans `hud.json`).
var lock := 0.8
var lock_quiet := 0.35
var lock_max := 2.5
## Vrai dès que les boutons répondent.
var unlocked := false
## Vrai dès qu'une demande est partie : une seule demande par écran, les appuis suivants sont ignorés.
var answered := false

var title_label: Label
var cause_label: Label
var replay_button: Button
var hub_button: Button

var _shown_ms := -1
var _last_press_ms := -1


func _init() -> void:
	# Actif même si la partie est en pause (ADR-0014) et dessiné au-dessus de tout le HUD, tableau de bord compris.
	process_mode = Node.PROCESS_MODE_ALWAYS
	z_index = 100
	# Les clics hors des boutons s'arrêtent ici : ils ne doivent pas « reprendre la souris » du héros.
	mouse_filter = Control.MOUSE_FILTER_STOP


## Construit et affiche l'écran. `summary` vient de `CombatHudModel.end_summary` ({title, cause, stats}).
func show_result(summary: Dictionary, won: bool) -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var backdrop := UiTheme.backdrop("bg_victoire" if won else "bg_defaite")
	backdrop.name = "Backdrop"
	add_child(backdrop)
	# Voile sombre : le texte reste lisible sur les zones claires de l'illustration (ciel de la victoire).
	var shade := ColorRect.new()
	shade.name = "Shade"
	shade.color = Color(UiTheme.INK, 0.42)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var span := CONTENT_SPAN_WON if won else CONTENT_SPAN_LOST
	center.set_anchor_and_offset(SIDE_LEFT, span.x, 0.0)
	center.set_anchor_and_offset(SIDE_RIGHT, span.y, 0.0)
	var column := VBoxContainer.new()
	column.name = "Content"
	column.mouse_filter = Control.MOUSE_FILTER_IGNORE
	column.add_theme_constant_override("separation", 14)
	center.add_child(column)
	_build_title(column, str(summary.get("title", "")), str(summary.get("cause", "")), won)
	_build_stats(column, summary.get("stats", []))
	_build_buttons(column)
	_shown_ms = Time.get_ticks_msec()
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_refresh()


## Secondes écoulées depuis l'affichage, en temps réel (insensible à la pause et au ralenti).
func age() -> float:
	if _shown_ms < 0:
		return 0.0
	return float(Time.get_ticks_msec() - _shown_ms) / 1000.0


## Secondes depuis le dernier appui reçu pendant le verrou (INF si le joueur n'a rien pressé).
func since_press() -> float:
	if _last_press_ms < 0:
		return INF
	return float(Time.get_ticks_msec() - _last_press_ms) / 1000.0


func _process(_delta: float) -> void:
	if _shown_ms >= 0 and not unlocked:
		_refresh()


## Pendant le verrou, chaque appui (touche, bouton de manette, clic) le prolonge. L'appui n'est pas absorbé :
## le héros encore debout après une victoire continue de répondre.
func _input(event: InputEvent) -> void:
	if _shown_ms < 0 or unlocked or not event.is_pressed() or event.is_echo():
		return
	if event is InputEventKey or event is InputEventJoypadButton or event is InputEventMouseButton \
			or event is InputEventAction:
		_last_press_ms = Time.get_ticks_msec()


## Fondu d'apparition de tout l'écran pendant le verrou, puis déverrouillage : boutons actifs, focus sur Rejouer.
func _refresh() -> void:
	modulate.a = Model.end_reveal(age(), lock)
	if not Model.end_buttons_unlocked(age(), since_press(), lock, lock_quiet, lock_max):
		return
	unlocked = true
	replay_button.disabled = false
	hub_button.disabled = false
	replay_button.grab_focus()


func _build_title(parent: Control, title: String, cause: String, won: bool) -> void:
	title_label = Label.new()
	title_label.name = "Title"
	title_label.text = title
	title_label.theme_type_variation = &"TitleLabel"
	title_label.add_theme_font_size_override("font_size", 84)
	# L'or est la couleur des récompenses (art bible §4) ; la défaite garde le texte pâle. Le mot fait foi, pas la couleur.
	title_label.add_theme_color_override("font_color", UiTheme.GOLD if won else UiTheme.TEXT)
	title_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	title_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(title_label)
	cause_label = Label.new()
	cause_label.name = "Cause"
	cause_label.text = cause
	cause_label.visible = cause != ""
	cause_label.theme_type_variation = &"HeaderLabel"
	cause_label.add_theme_font_size_override("font_size", 26)
	cause_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	cause_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(cause_label)


## Bilan : une colonne par chiffre (valeur en grand, libellé dessous), dans un panneau de verre sombre.
func _build_stats(parent: Control, stats: Array) -> void:
	var plate := PanelContainer.new()
	plate.name = "Stats"
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	parent.add_child(plate)
	var row := HBoxContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_theme_constant_override("separation", 12)
	plate.add_child(row)
	for stat: Dictionary in stats:
		var cell := VBoxContainer.new()
		cell.custom_minimum_size = Vector2(124, 0)
		cell.mouse_filter = Control.MOUSE_FILTER_IGNORE
		cell.add_theme_constant_override("separation", 0)
		row.add_child(cell)
		var value := Label.new()
		value.text = str(stat.get("value", ""))
		value.add_theme_font_override("font", UiTheme.display_font())
		value.add_theme_font_size_override("font_size", 40)
		value.add_theme_color_override("font_outline_color", Color.BLACK)
		value.add_theme_constant_override("outline_size", 5)
		value.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		value.mouse_filter = Control.MOUSE_FILTER_IGNORE
		cell.add_child(value)
		var caption := Label.new()
		caption.text = str(stat.get("label", "")).to_upper()
		caption.add_theme_font_size_override("font_size", 14)
		caption.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
		caption.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		caption.mouse_filter = Control.MOUSE_FILTER_IGNORE
		cell.add_child(caption)


func _build_buttons(parent: Control) -> void:
	var row := HBoxContainer.new()
	row.name = "Buttons"
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 24)
	parent.add_child(row)
	replay_button = _button(row, tr("Rejouer"), _request_replay)
	hub_button = _button(row, tr("Retour au hub"), _request_hub)
	# Navigation clavier / manette : gauche et droite passent d'un bouton à l'autre, haut et bas ne sortent pas de l'écran.
	for pair: Array in [[replay_button, hub_button], [hub_button, replay_button]]:
		var b: Button = pair[0]
		var other: Button = pair[1]
		b.focus_neighbor_left = b.get_path_to(other)
		b.focus_neighbor_right = b.get_path_to(other)
		b.focus_next = b.get_path_to(other)
		b.focus_previous = b.get_path_to(other)
		b.focus_neighbor_top = b.get_path_to(b)
		b.focus_neighbor_bottom = b.get_path_to(b)
	var hint := Label.new()
	hint.name = "Hint"
	hint.text = tr("Entrée : rejouer   ·   Échap : retour au hub")
	hint.add_theme_font_size_override("font_size", 14)
	hint.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	hint.add_theme_color_override("font_outline_color", Color.BLACK)
	hint.add_theme_constant_override("outline_size", 4)
	hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	hint.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(hint)


func _button(parent: Control, text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(250, 56)
	b.add_theme_font_size_override("font_size", 24)
	b.disabled = true   # verrou : activé par `_refresh` une fois l'écran apparu
	# Focus clavier / manette : un liseré clair autour du bouton, distinct du simple survol de la souris
	# (le thème donne le même cadre aux deux) et lisible sans la couleur.
	b.add_theme_stylebox_override("focus", _focus_box())
	b.pressed.connect(action)
	parent.add_child(b)
	return b


static func _focus_box() -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.draw_center = false
	sb.border_color = UiTheme.TEXT
	sb.set_border_width_all(2)
	sb.set_corner_radius_all(8)
	sb.set_expand_margin_all(4.0)
	return sb


## Raccourcis : Échap = retour au hub ; Entrée = rejouer quand aucun des deux boutons n'a le focus (focus perdu
## après un clic dans le vide). Un bouton qui a le focus valide lui-même au relâchement : cet appui lui est laissé,
## sinon « valider » sur Retour au hub relancerait une partie.
func _unhandled_input(event: InputEvent) -> void:
	if not unlocked or answered:
		return
	if event.is_action_pressed("ui_cancel"):
		get_viewport().set_input_as_handled()
		_request_hub()
	elif event.is_action_pressed("ui_accept") and not (replay_button.has_focus() or hub_button.has_focus()):
		get_viewport().set_input_as_handled()
		_request_replay()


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
