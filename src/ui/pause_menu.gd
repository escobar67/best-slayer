extends CanvasLayer
## Menu pause (GDD Menus & hub R7, R8) : Échap ouvre/ferme.
## Solo : le jeu est figé. Reprendre · Options (volumes, secousse) · Abandonner (= défaite) · Quitter.
## Les options sont gardées dans user://settings.cfg.

const SETTINGS_PATH := "user://settings.cfg"

var wave_manager: Node
var _root: Control
var _main: VBoxContainer
var _options: VBoxContainer
var _confirm: VBoxContainer
var _open := false
var _paused_by_me := false
var _settings := ConfigFile.new()
var _suspend_button: Button


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 20
	_settings.load(SETTINGS_PATH)
	_build()
	_apply_settings()
	_root.visible = false


func _input(event: InputEvent) -> void:
	if not event.is_action_pressed("ui_cancel"):
		return
	if _open:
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
	_suspend_button.text = "Suspendre et quitter" if can else "Suspendre : possible à la fin de la vague"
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
	add_child(_root)
	_root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var shade := ColorRect.new()
	shade.color = Color(0.03, 0.02, 0.05, 0.7)
	_root.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	_root.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var stack := VBoxContainer.new()
	center.add_child(stack)
	_main = _panel(stack, "PAUSE")
	_button(_main, "Reprendre", close)
	_suspend_button = Button.new()
	_suspend_button.custom_minimum_size = Vector2(420, 52)
	_suspend_button.add_theme_font_size_override("font_size", 22)
	_suspend_button.pressed.connect(_suspend)
	_main.add_child(_suspend_button)
	_button(_main, "Options", func() -> void: _show(_options))
	_button(_main, "Abandonner la partie", func() -> void: _show(_confirm))
	_button(_main, "Menu principal (abandonne)", func() -> void:
		_abandon()
		get_tree().paused = false
		get_tree().change_scene_to_file("res://src/ui/main_menu.tscn"))
	_button(_main, "Quitter le jeu", func() -> void: get_tree().quit())
	_options = _panel(stack, "OPTIONS")
	_slider(_options, "Volume général", "audio", "master", "Master")
	_slider(_options, "Musique", "audio", "music", "Musique")
	_slider(_options, "Effets", "audio", "sfx", "Effets")
	_slider(_options, "Interface", "audio", "ui", "Interface")
	_slider(_options, "Secousse de l'écran", "feedback", "shake", "")
	var hs := CheckButton.new()
	hs.text = "Arrêt sur image à l'impact"
	hs.button_pressed = bool(_settings.get_value("feedback", "hitstop", true))
	hs.toggled.connect(func(on: bool) -> void:
		_settings.set_value("feedback", "hitstop", on)
		_settings.save(SETTINGS_PATH)
		_apply_settings())
	_options.add_child(hs)
	_button(_options, "Retour", func() -> void: _show(_main))
	_confirm = _panel(stack, "ABANDONNER ?")
	var warn := Label.new()
	warn.text = "La partie comptera comme une défaite."
	warn.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_confirm.add_child(warn)
	_button(_confirm, "Oui, abandonner", _abandon)
	_button(_confirm, "Non, continuer", func() -> void: _show(_main))


func _panel(parent: Control, title: String) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(420, 0)
	box.add_theme_constant_override("separation", 12)
	parent.add_child(box)
	var t := Label.new()
	t.text = title
	t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	t.add_theme_font_size_override("font_size", 44)
	t.add_theme_color_override("font_outline_color", Color.BLACK)
	t.add_theme_constant_override("outline_size", 8)
	box.add_child(t)
	return box


func _button(parent: Control, text: String, action: Callable) -> void:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(420, 52)
	b.add_theme_font_size_override("font_size", 22)
	b.pressed.connect(action)
	parent.add_child(b)


func _slider(parent: Control, text: String, section: String, key: String, bus: String) -> void:
	var row := HBoxContainer.new()
	var l := Label.new()
	l.text = text
	l.custom_minimum_size = Vector2(200, 0)
	row.add_child(l)
	var s := HSlider.new()
	s.min_value = 0.0
	s.max_value = 1.0
	s.step = 0.05
	s.custom_minimum_size = Vector2(220, 32)
	s.value = float(_settings.get_value(section, key, 1.0))
	s.value_changed.connect(func(v: float) -> void:
		_settings.set_value(section, key, v)
		_settings.save(SETTINGS_PATH)
		_apply_settings())
	row.add_child(s)
	parent.add_child(row)


func _apply_settings() -> void:
	for pair in [["master", "Master"], ["music", "Musique"], ["sfx", "Effets"], ["ui", "Interface"]]:
		var idx := AudioServer.get_bus_index(pair[1])
		if idx == -1:
			continue
		var v := float(_settings.get_value("audio", pair[0], 1.0))
		AudioServer.set_bus_mute(idx, v <= 0.001)
		AudioServer.set_bus_volume_db(idx, linear_to_db(maxf(v, 0.001)))
	Feedback.enabled = bool(_settings.get_value("feedback", "hitstop", true))
	for hero in get_tree().get_nodes_in_group("player"):
		hero.set("shake_strength", 0.35 * float(_settings.get_value("feedback", "shake", 1.0)))


func _abandon() -> void:
	close()
	if wave_manager and wave_manager.has_method("abandon"):
		wave_manager.call("abandon")


func _suspend() -> void:
	if wave_manager and bool(wave_manager.call("suspend")):
		get_tree().paused = false
		get_tree().change_scene_to_file("res://src/ui/main_menu.tscn")
