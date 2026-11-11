extends Control
## Menu principal (GDD Menus & hub — première version 2D, le hub 3D viendra ensuite).
## Partie complète (20 vagues, boss à 10 et 20 min, boss final) · Tranche rapide (8 vagues + boss) ·
## graine facultative (code BS-… ou texte libre) · statistiques du profil · options (remapping, vidéo, audio) · quitter.

const SeedCode := preload("res://src/core/seed_code.gd")
const ARENA := "res://src/levels/arena/arena.tscn"
const GameData := preload("res://src/core/game_data.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")

var _resume_button: Button
const OptionsMenu := preload("res://src/ui/options_menu.gd")

var _seed_edit: LineEdit
var _seed_error: Label
var _stats: Label
var _main_box: VBoxContainer
var _options: VBoxContainer


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	get_tree().paused = false
	var bg := ColorRect.new()
	bg.color = Color(0.07, 0.06, 0.09)
	add_child(bg)
	bg.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 14)
	center.add_child(box)
	_main_box = box
	_options = OptionsMenu.new()
	_options.visible = false
	center.add_child(_options)
	_options.closed.connect(func() -> void:
		_options.visible = false
		_main_box.visible = true)
	var title := _label("BEST SLAYER", 84, Color(1.0, 0.62, 0.2))
	box.add_child(title)
	box.add_child(_label("Ferraille, rouille et mauvaises décisions.", 20, Color(0.8, 0.78, 0.85)))
	box.add_child(_spacer(18))
	if ProfileService.has_suspend():
		var info: Dictionary = ProfileService.suspend_info()
		_resume_button = _button(LaunchModel.resume_label(info), _resume)
		box.add_child(_resume_button)
	box.add_child(_button("Entrer dans le hub", func() -> void: get_tree().change_scene_to_file("res://src/levels/hub/hub.tscn")))
	box.add_child(_button("Partie complète  —  20 vagues, 3 boss (~27 min)", func() -> void: _play("complete")))
	box.add_child(_button("Tranche rapide  —  8 vagues + 1 boss (~5 min)", func() -> void: _play("tranche")))
	var seed_row := HBoxContainer.new()
	seed_row.add_child(_label("Graine :", 18, Color.WHITE))
	_seed_edit = LineEdit.new()
	_seed_edit.placeholder_text = "vide = au hasard  (code BS-… ou n'importe quel mot)"
	_seed_edit.custom_minimum_size = Vector2(440, 40)
	seed_row.add_child(_seed_edit)
	box.add_child(seed_row)
	_seed_error = _label("", 16, Color(1, 0.4, 0.35))
	box.add_child(_seed_error)
	box.add_child(_button("Options", func() -> void:
		_main_box.visible = false
		_options.visible = true
		_options.focus_first()))
	box.add_child(_button("Quitter", func() -> void: get_tree().quit()))
	box.add_child(_spacer(10))
	_stats = _label("", 16, Color(0.75, 0.75, 0.8))
	box.add_child(_stats)
	_show_stats()


func _resume() -> void:
	var data: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	if data.is_empty():
		_seed_error.text = "Partie suspendue illisible ou d'une autre version : comptée comme une défaite."
		if _resume_button:
			_resume_button.queue_free()
		return
	MatchSettings.mode = str(data.get("mode", "complete"))
	MatchSettings.seed = int(data.get("seed", 0))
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
	l.add_theme_constant_override("outline_size", 8)
	return l


func _button(text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(560, 56)
	b.add_theme_font_size_override("font_size", 22)
	b.pressed.connect(action)
	return b


func _spacer(h: int) -> Control:
	var c := Control.new()
	c.custom_minimum_size = Vector2(0, h)
	return c
