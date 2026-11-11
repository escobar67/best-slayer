extends Control
## Compléments du HUD (GDD HUD de combat) : jauge d'ultime [E], vies restantes, compte à rebours de
## réapparition, bannières des vagues spéciales, barre du boss avec jauge de déséquilibre.
## Construit en code pour ne pas toucher à la scène de l'arène.

const Rng := preload("res://src/core/rng.gd")
const HudModel := preload("res://src/ui/hud_model.gd")

var hud: Node
var wave_manager: Node
var _player: Node

var _ult_bar: ProgressBar
var _ult_label: Label
var _lives_label: Label
var _respawn_label: Label
var _boss_box: VBoxContainer
var _boss_name: Label
var _boss_bar: ProgressBar
var _stagger_bar: ProgressBar
var _seed_label: Label
var _respawn_left := -1.0
var _clock: Label
var _streak_label: Label


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_build()
	add_child(preload("res://src/ui/hud_danger.gd").new())
	add_child(preload("res://src/ui/hud_sheet.gd").new())
	_player = get_tree().get_first_node_in_group("player")
	if _player:
		_player.connect("ultimate_changed", _on_ult_changed)
		_player.connect("respawned", func() -> void: _respawn_left = -1.0; _respawn_label.visible = false)
		_on_ult_changed(0.0, float(_player.call("ult_max")))
	if wave_manager:
		wave_manager.connect("lives_changed", _on_lives)
		wave_manager.connect("hero_respawning", _on_respawning)
		wave_manager.connect("special_wave", _on_special)
		wave_manager.connect("boss_spawned", _on_boss)
		_on_lives(int(wave_manager.get("lives_left")))
		var srv: Node = wave_manager.get("server")
		if srv != null:
			srv.connect("streak_changed", _on_streak)
		_seed_label.text = "Graine : %d" % int(Rng.master_seed())


func _build() -> void:
	_streak_label = _label("", 24, Color(1.0, 0.82, 0.3))
	_streak_label.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_streak_label.offset_left = -200.0
	_streak_label.offset_right = 200.0
	_streak_label.offset_top = 74.0
	_streak_label.offset_bottom = 104.0
	_streak_label.visible = false
	add_child(_streak_label)
	# Jauge d'ultime, en bas au centre à droite des barres existantes
	_ult_bar = _bar(Color(1.0, 0.55, 0.12))
	_ult_bar.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	_ult_bar.offset_left = 190.0
	_ult_bar.offset_right = 330.0
	_ult_bar.offset_top = -64.0
	_ult_bar.offset_bottom = -44.0
	add_child(_ult_bar)
	_ult_label = _label("ULTIME [E]", 16, Color(1, 0.8, 0.5))
	_ult_label.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	_ult_label.offset_left = 190.0
	_ult_label.offset_right = 330.0
	_ult_label.offset_top = -90.0
	_ult_label.offset_bottom = -66.0
	add_child(_ult_label)
	# Vies (réapparitions restantes), en bas à droite
	_lives_label = _label("", 26, Color(1, 0.45, 0.45))
	_lives_label.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	_lives_label.offset_left = -260.0
	_lives_label.offset_right = -20.0
	_lives_label.offset_top = -56.0
	_lives_label.offset_bottom = -16.0
	_lives_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	add_child(_lives_label)
	# Graine de la partie, en haut à droite
	_seed_label = _label("", 14, Color(0.8, 0.8, 0.85, 0.7))
	_seed_label.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	_seed_label.offset_left = -420.0
	_seed_label.offset_right = -20.0
	_seed_label.offset_top = -80.0
	_seed_label.offset_bottom = -58.0
	_seed_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	add_child(_seed_label)
	# Compte à rebours de réapparition, au centre
	_respawn_label = _label("", 40, Color(1, 1, 1))
	_respawn_label.set_anchors_preset(Control.PRESET_CENTER)
	_respawn_label.offset_left = -400.0
	_respawn_label.offset_right = 400.0
	_respawn_label.offset_top = 40.0
	_respawn_label.offset_bottom = 100.0
	_respawn_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_respawn_label.visible = false
	add_child(_respawn_label)
	# Chrono de partie, sous le numéro de vague
	_clock = _label("0:00", 20, Color(0.9, 0.9, 0.95))
	_clock.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_clock.offset_left = -100.0
	_clock.offset_right = 100.0
	_clock.offset_top = 84.0
	_clock.offset_bottom = 108.0
	_clock.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	add_child(_clock)
	# Barre du boss, en haut au centre
	_boss_box = VBoxContainer.new()
	_boss_box.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_boss_box.offset_left = -300.0
	_boss_box.offset_right = 300.0
	_boss_box.offset_top = 116.0
	_boss_box.offset_bottom = 186.0
	_boss_box.visible = false
	add_child(_boss_box)
	_boss_name = _label("", 24, Color(1, 0.85, 0.6))
	_boss_name.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_boss_box.add_child(_boss_name)
	_boss_bar = _bar(Color(0.85, 0.15, 0.12))
	_boss_bar.custom_minimum_size = Vector2(600, 20)
	_boss_box.add_child(_boss_bar)
	_stagger_bar = _bar(Color(1.0, 0.85, 0.3))
	_stagger_bar.custom_minimum_size = Vector2(600, 8)
	_boss_box.add_child(_stagger_bar)


func _bar(color: Color) -> ProgressBar:
	var bar := ProgressBar.new()
	bar.show_percentage = false
	bar.max_value = 1.0
	var bg := StyleBoxFlat.new()
	bg.bg_color = Color(0.1, 0.08, 0.1, 0.8)
	var fill := StyleBoxFlat.new()
	fill.bg_color = color
	bar.add_theme_stylebox_override("background", bg)
	bar.add_theme_stylebox_override("fill", fill)
	return bar


func _label(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 6)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


func _process(delta: float) -> void:
	if wave_manager:
		var e := float(wave_manager.get("elapsed"))
		_clock.text = "%d:%02d" % [int(e) / 60, int(e) % 60]
	if _respawn_left >= 0.0 and not get_tree().paused:
		_respawn_left = maxf(_respawn_left - delta, 0.0)
		_respawn_label.text = "Réapparition dans %.1f s" % _respawn_left


func _on_streak(streak: int, bonus: float) -> void:
	_streak_label.text = HudModel.streak_text(streak, bonus)
	_streak_label.visible = streak > 0


func _on_ult_changed(value: float, maximum: float) -> void:
	_ult_bar.max_value = maximum
	_ult_bar.value = value
	var ready := value >= maximum
	_ult_label.text = "ULTIME PRÊT [E] !" if ready else "ULTIME [E]  %d %%" % roundi(100.0 * value / maxf(maximum, 1.0))
	_ult_label.add_theme_color_override("font_color", Color(1, 0.6, 0.1) if ready else Color(1, 0.8, 0.5))


func _on_lives(lives: int) -> void:
	_lives_label.text = "Vies : %d" % lives


func _on_respawning(seconds: float, lives: int) -> void:
	_respawn_left = seconds
	_respawn_label.visible = true
	_on_lives(lives)
	if hud and hud.has_method("_show_banner"):
		hud.call("_show_banner", "K.O. !", "Encore %d réapparition%s" % [lives, "s" if lives > 1 else ""], false)


func _on_special(label: String, sub: String) -> void:
	var wave: int = wave_manager.current_wave
	await get_tree().create_timer(1.6, false).timeout
	if hud and wave_manager.phase == wave_manager.Phase.WAVE and wave_manager.current_wave == wave:
		hud.call("_show_banner", label, sub, false)


func _on_boss(boss: Node) -> void:
	var data: Dictionary = boss.get("boss")
	_boss_name.text = str(data.get("name", "BOSS"))
	_boss_box.visible = true
	boss.connect("boss_health_changed", func(c: float, m: float) -> void:
		_boss_bar.max_value = m
		_boss_bar.value = c)
	boss.connect("stagger_changed", func(v: float, m: float) -> void:
		_stagger_bar.max_value = m
		_stagger_bar.value = v)
	boss.connect("phase_changed", func(p: int) -> void:
		if hud: hud.call("_show_banner", "PHASE %d" % p, "Il s'énerve." if p == 2 else "Dernière ligne droite.", false))
	boss.connect("died", func(_b: Node) -> void: _boss_box.visible = false)
	_boss_bar.max_value = float(boss.get("max_health"))
	_boss_bar.value = float(boss.get("health"))
	var stagger_config: Dictionary = boss.get("stagger_cfg")
	_stagger_bar.max_value = float(stagger_config.get("threshold", 100.0))
	_stagger_bar.value = float(boss.get("stagger"))
	if hud:
		hud.call("_show_banner", str(data.get("name", "BOSS")), str(data.get("sub", "")), false)
