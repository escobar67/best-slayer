extends CanvasLayer
## Menu pause (GDD Menus & hub R7, R8) : Échap ouvre/ferme.
## Solo : le jeu est figé. Reprendre · Suspendre · Retour à l'accueil (= défaite) · Options · Signaler un bug (si
## alpha.json a une URL) · Abandonner (= défaite) · Retour au hub · Quitter.
## Les options sont gardées dans user://settings.cfg.
## Tutoriel (`tutorial_mode`, 2026-11-15) : Reprendre · Retour à l'accueil (avec confirmation) · Options ; ni
## suspension, ni abandon, ni retour au hub.

const BuildInfo := preload("res://src/core/build_info.gd")
const GameData := preload("res://src/core/game_data.gd")
const OptionsMenu := preload("res://src/ui/options_menu.gd")

const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")

var wave_manager: Node
var _root: Control
var _main: VBoxContainer
var _options: VBoxContainer  # OptionsMenu
var _confirm: VBoxContainer
var _open := false
var _paused_by_me := false
var _suspend_button: Button
## Vrai dans le tutoriel : le menu n'offre que Reprendre, Retour à l'accueil et Options.
var tutorial_mode := false
## Boutons propres à une partie (masqués dans le tutoriel) et bouton « Retour à l'accueil » (tutoriel seulement).
var _match_buttons: Array[Button] = []
var _home_button: Button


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
		if _options.visible or _confirm.visible:
			_show(_main)
		else:
			close()
		get_viewport().set_input_as_handled()
		return
	# Pas pendant l'écran d'amélioration (il a déjà mis le jeu en pause) ni après la fin
	if get_tree().paused or (wave_manager and bool(wave_manager.get("game_over"))):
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
	for b in _match_buttons:
		b.visible = not tutorial_mode
	_paused_by_me = true
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func close() -> void:
	_open = false
	_root.visible = false
	if _paused_by_me:
		get_tree().paused = false
	_paused_by_me = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _show(panel: Control) -> void:
	for p in [_main, _options, _confirm]:
		p.visible = p == panel


func _build() -> void:
	_root = Control.new()
	_root.add_to_group(&"ui_modal")   # visible = menu au premier plan : l'écran d'amélioration en bande lui laisse les touches
	add_child(_root)
	_root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var shade := ColorRect.new()
	shade.color = Color(0.03, 0.02, 0.05, 0.7)
	_root.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	_root.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var plate := PanelContainer.new()
	center.add_child(plate)
	var stack := VBoxContainer.new()
	plate.add_child(stack)
	_main = _panel(stack, tr("pause.title"))
	_button(_main, tr("pause.resume"), close)
	_suspend_button = Button.new()
	_suspend_button.custom_minimum_size = Vector2(420, 52)
	_suspend_button.add_theme_font_size_override("font_size", 28)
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
			get_tree().paused = false
			get_tree().change_scene_to_file("res://src/ui/main_menu.tscn")))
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
			get_tree().paused = false
			get_tree().change_scene_to_file("res://src/levels/hub/hub.tscn"))))
	_match_buttons.append(_button(_main, tr("pause.quit"), func() -> void: get_tree().quit()))
	_options = OptionsMenu.new()
	stack.add_child(_options)
	_options.closed.connect(func() -> void: _show(_main))
	_confirm = _panel(stack, tr("pause.abandon_title"))
	var warn := Label.new()
	warn.text = tr("pause.abandon_warning")
	warn.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_confirm.add_child(warn)
	_button(_confirm, tr("pause.abandon_yes"), _abandon)
	_button(_confirm, tr("pause.abandon_no"), func() -> void: _show(_main))


func _panel(parent: Control, title: String) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(420, 0)
	box.add_theme_constant_override("separation", 12)
	parent.add_child(box)
	var t := Label.new()
	t.text = title
	t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	t.theme_type_variation = &"HeaderLabel"
	t.add_theme_font_size_override("font_size", 60)
	box.add_child(t)
	return box


func _button(parent: Control, text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(420, 52)
	b.add_theme_font_size_override("font_size", 28)
	b.pressed.connect(action)
	parent.add_child(b)
	return b


func _abandon() -> void:
	close()
	if wave_manager and wave_manager.has_method("abandon"):
		wave_manager.call("abandon")


func _suspend() -> void:
	if wave_manager and bool(wave_manager.call("suspend")):
		get_tree().paused = false
		get_tree().change_scene_to_file("res://src/levels/hub/hub.tscn")
