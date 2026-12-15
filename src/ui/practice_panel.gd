extends CanvasLayer
## Panneau du mode Entraînement (outil de test, `practice_rules.gd`, éditeur seulement), façon « Practice Tool ».
## F1 l'ouvre ou le ferme ; le jeu continue derrière (pas de pause), les commandes du héros sont retenues tant qu'il est
## ouvert. Boutons : invoquer un boss, retirer le boss, invincible, palier de dégâts, recharges rapides, +1 niveau.
## Le panneau n'écrit aucun état de partie lui-même : il appelle le directeur de vagues (boss) et les API du héros
## (bloc de stats, XP, `hub_mode`), comme les objets et le hub le font déjà.

const PracticeRules := preload("res://src/gameplay/match/practice_rules.gd")
const LocalInput := preload("res://src/gameplay/player/local_input.gd")
const GameData := preload("res://src/core/game_data.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")

const PANEL_WIDTH := 350.0
const INK := Color8(237, 230, 214)
const INK_DIM := Color8(181, 173, 158)
const GOLD := Color8(184, 151, 90)
const GOLD_LIGHT := Color8(226, 204, 151)
const TEAL := Color8(120, 200, 190)
## Fenêtre glissante du compteur de dégâts par seconde (secondes).
const DPS_WINDOW := 5

## Directeur de vagues de l'arène (posé par `wave_manager.gd > _open_practice_panel`).
var wave_manager: Node
var _panel: PanelContainer
var _hint: Label
var _held: Node
var _invincible := false
var _damage := 1.0
var _fast_cooldowns := false
var _invincible_button: Button
var _damage_button: Button
var _cooldown_button: Button
var _notice: Label
var _dps: Label
var _dps_clock := 0.0
var _dps_samples: Array[int] = []


func _ready() -> void:
	layer = 20
	process_mode = Node.PROCESS_MODE_ALWAYS
	_hint = Label.new()
	_hint.name = "Hint"
	_hint.text = tr("practice.hint")
	_hint.add_theme_font_size_override("font_size", 18)
	_hint.add_theme_color_override("font_color", Color(1.0, 0.86, 0.5, 0.9))
	add_child(_hint)
	# En bas à gauche, au-dessus des relances : le coin haut gauche porte le compteur d'éliminations du HUD
	_hint.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	_hint.offset_left = 16.0
	_hint.offset_top = -72.0
	_hint.offset_bottom = -48.0
	_panel = PanelContainer.new()
	_panel.name = "Panel"
	_panel.visible = false
	add_child(_panel)
	# v3 (maquette F1 Entraînement, 2026-12-14) : plaque sombre à droite, sous la bourse ; le combat reste visible
	_panel.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	_panel.offset_left = -PANEL_WIDTH - 46.0
	_panel.offset_right = -46.0
	_panel.offset_top = 64.0
	_panel.add_theme_stylebox_override("panel", _plate())
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 2)
	_panel.add_child(box)
	_build_head(box)
	_notice = _label(box, "", 18, TEAL)
	_notice.name = "Notice"
	_notice.visible = false
	_caption(box, tr("practice.sheet.bosses"))
	var bosses: Dictionary = GameData.get_domain("bosses")
	for i in PracticeRules.BOSS_ORDER.size():
		var id: String = PracticeRules.BOSS_ORDER[i]
		var data: Dictionary = bosses.get(id, {})
		var b := _button(box, str(data.get("name", id)), _summon.bind(id))
		b.name = "Summon_" + id
		_side(b, "Ctrl" + String.chr(0xA0) + String.chr(0xA0) + str(i + 1), true)
	var clear := _button(box, tr("practice.clear_boss"), _clear_boss)
	clear.name = "ClearBoss"
	clear.add_theme_color_override("font_color", Color8(214, 92, 72))
	_caption(box, tr("practice.sheet.hero"))
	_invincible_button = _button(box, tr("practice.sheet.invincible"), _toggle_invincible)
	_invincible_button.name = "Invincible"
	_cooldown_button = _button(box, tr("practice.sheet.cooldowns"), _toggle_cooldowns)
	_cooldown_button.name = "Cooldowns"
	_damage_button = _button(box, tr("practice.sheet.damage"), _cycle_damage)
	_damage_button.name = "Damage"
	_caption(box, tr("practice.sheet.progress"))
	_button(box, tr("practice.sheet.level_up"), _level_up).name = "LevelUp"
	var close := _button(box, tr("practice.close"), toggle)
	close.name = "Close"
	close.visible = false   # v3 : « F1 · Fermer » est écrit sous le titre
	_refresh()


func _build_head(box: VBoxContainer) -> void:
	var head := HBoxContainer.new()
	box.add_child(head)
	var left := VBoxContainer.new()
	left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	left.add_theme_constant_override("separation", -4)
	head.add_child(left)
	var title := _label(left, tr("practice.title").to_upper(), 26, INK)
	title.add_theme_font_override("font", UiFonts.celeste_title())
	var sub := _label(left, tr("practice.sheet.close").to_upper(), 18, INK_DIM)
	sub.add_theme_font_override("font", UiFonts.celeste_tech())
	var right := VBoxContainer.new()
	right.add_theme_constant_override("separation", -4)
	head.add_child(right)
	_dps = _label(right, "0", 34, INK)
	_dps.name = "Dps"
	_dps.add_theme_font_override("font", UiFonts.celeste_title())
	_dps.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	var unit := _label(right, tr("practice.sheet.dps").to_upper(), 18, GOLD)
	unit.add_theme_font_override("font", UiFonts.celeste_tech())
	unit.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	var rule := ColorRect.new()
	rule.color = Color(INK, 0.14)
	rule.custom_minimum_size.y = 1
	box.add_child(rule)


func _unhandled_input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key != null and key.pressed and not key.echo and key.physical_keycode == KEY_F1:
		toggle()
		get_viewport().set_input_as_handled()
	elif key != null and key.pressed and not key.echo and key.ctrl_pressed \
			and key.physical_keycode >= KEY_1 and key.physical_keycode < KEY_1 + PracticeRules.BOSS_ORDER.size():
		_summon(PracticeRules.BOSS_ORDER[key.physical_keycode - KEY_1])
		get_viewport().set_input_as_handled()


## Ouvre ou ferme le panneau (souris libre et commandes du héros retenues tant qu'il est ouvert).
func toggle() -> void:
	_panel.visible = not _panel.visible
	_hint.visible = not _panel.visible   # le titre du panneau dit déjà « F1 · Fermer »
	if _panel.visible:
		_held = LocalInput.hold(_hero())
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
		(_panel.find_child("Summon_" + PracticeRules.BOSS_ORDER[0], true, false) as Button).grab_focus()
	else:
		LocalInput.release(_held)
		_held = null
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func is_open() -> bool:
	return _panel.visible


func _physics_process(delta: float) -> void:
	_sample_dps(delta)
	var h := _hero()
	if _invincible and h != null and not bool(h.get("hub_mode")):
		h.set("hub_mode", true)   # réapparition : un nouveau héros peut avoir remplacé le précédent


func _hero() -> Node:
	if wave_manager == null or not is_instance_valid(wave_manager):
		return null
	var h: Variant = wave_manager.get("_player")
	return h as Node if h != null and is_instance_valid(h) else null


func _summon(boss_id: String) -> void:
	wave_manager.call("practice_spawn_boss", boss_id)
	var data: Dictionary = GameData.get_domain("bosses").get(boss_id, {})
	_notice.text = tr("practice.sheet.summoned") % str(data.get("name", boss_id))
	_notice.visible = true


func _clear_boss() -> void:
	wave_manager.call("practice_clear_boss")
	_notice.visible = false


func _toggle_invincible() -> void:
	_invincible = not _invincible
	var h := _hero()
	if h != null:
		# `hub_mode` : héros invulnérable et ultime rechargé après chaque usage (mêmes règles que le hub)
		h.set("hub_mode", _invincible)
		if _invincible and h.has_method("add_ult_charge") and h.has_method("ult_max"):
			h.call("add_ult_charge", h.call("ult_max"))
	_refresh()


func _cycle_damage() -> void:
	_damage = PracticeRules.next_damage_step(_damage)
	_apply_stats()


func _toggle_cooldowns() -> void:
	_fast_cooldowns = not _fast_cooldowns
	_apply_stats()


func _apply_stats() -> void:
	var h := _hero()
	if h != null and h.get("stat_block") != null:
		PracticeRules.apply(h.get("stat_block"), _damage, _fast_cooldowns)
	_refresh()


func _level_up() -> void:
	var h := _hero()
	if h != null and h.has_method("add_xp"):
		h.call("add_xp", PracticeRules.xp_to_next_level(int(h.get("xp")), int(h.call("xp_needed"))))


func _refresh() -> void:
	_set_side(_invincible_button, tr("practice.on" if _invincible else "practice.off").to_upper(), _invincible)
	_set_side(_cooldown_button, tr("practice.on" if _fast_cooldowns else "practice.off").to_upper(), _fast_cooldowns)
	_set_side(_damage_button, "‹  " + String.chr(0xD7) + str(int(_damage)) + "  ›", true)


## Dégâts par seconde du joueur local sur les `DPS_WINDOW` dernières secondes (relevé une fois par seconde).
func _sample_dps(delta: float) -> void:
	_dps_clock += delta
	if _dps_clock < 1.0:
		return
	_dps_clock = 0.0
	var server: Node = wave_manager.get_parent().get_node_or_null("MatchServer") if wave_manager != null \
		and is_instance_valid(wave_manager) else null
	if server == null or not server.has_method("player_stats"):
		return
	_dps_samples.append(int(server.call("player_stats", 1).get("damage", 0)))
	while _dps_samples.size() > DPS_WINDOW + 1:
		_dps_samples.pop_front()
	if _dps_samples.size() > 1:
		_dps.text = str(roundi(float(_dps_samples[-1] - _dps_samples[0]) / float(_dps_samples.size() - 1)))


func _button(parent: Control, text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.custom_minimum_size = Vector2(PANEL_WIDTH - 36.0, 31)
	b.add_theme_font_override("font", UiFonts.body())
	b.add_theme_font_size_override("font_size", 18)
	b.add_theme_color_override("font_color", INK)
	b.add_theme_color_override("font_hover_color", INK)
	b.add_theme_color_override("font_focus_color", INK)
	var flat := StyleBoxFlat.new()
	flat.bg_color = Color(0, 0, 0, 0)
	flat.content_margin_left = 10
	var lit := flat.duplicate() as StyleBoxFlat
	lit.bg_color = Color(GOLD, 0.08)
	lit.border_color = Color(GOLD, 0.85)
	lit.set_border_width_all(1)
	b.add_theme_stylebox_override("normal", flat)
	b.add_theme_stylebox_override("pressed", lit)
	b.add_theme_stylebox_override("hover", lit)
	b.add_theme_stylebox_override("focus", lit)
	b.pressed.connect(action)
	parent.add_child(b)
	return b


## Repère à droite d'une ligne : touche (`keycap`) ou valeur (OUI / NON, ×1).
func _side(b: Button, text: String, keycap: bool) -> Label:
	var l := Label.new()
	l.name = "Side"
	l.text = text
	l.add_theme_font_override("font", UiFonts.celeste_tech())
	l.add_theme_font_size_override("font_size", 18)
	l.add_theme_color_override("font_color", INK)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	if keycap:
		var cap := StyleBoxFlat.new()
		cap.bg_color = Color(0.05, 0.045, 0.04, 0.92)
		cap.border_color = Color8(120, 98, 60)
		cap.set_border_width_all(1)
		cap.set_corner_radius_all(3)
		cap.content_margin_left = 7
		cap.content_margin_right = 7
		l.add_theme_stylebox_override("normal", cap)
	b.add_child(l)
	l.set_anchors_and_offsets_preset(Control.PRESET_CENTER_RIGHT, Control.PRESET_MODE_MINSIZE, 10)
	l.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	return l


func _set_side(b: Button, text: String, on: bool) -> void:
	var l := b.get_node_or_null("Side") as Label
	if l == null:
		l = _side(b, text, false)
	l.text = text
	l.add_theme_color_override("font_color", GOLD_LIGHT if on else INK_DIM)
	l.set_anchors_and_offsets_preset(Control.PRESET_CENTER_RIGHT, Control.PRESET_MODE_MINSIZE, 10)


func _caption(box: VBoxContainer, text: String) -> void:
	var gap := Control.new()
	gap.custom_minimum_size.y = 2
	box.add_child(gap)
	var l := _label(box, text.to_upper(), 18, INK_DIM)
	l.add_theme_font_override("font", UiFonts.celeste_tech())


func _label(parent: Control, text: String, px: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_override("font", UiFonts.body())
	l.add_theme_font_size_override("font_size", px)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(l)
	return l


func _plate() -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.055, 0.05, 0.045, 0.93)
	sb.border_color = Color(GOLD, 0.35)
	sb.set_border_width_all(1)
	sb.border_width_top = 2
	sb.content_margin_left = 18
	sb.content_margin_right = 18
	sb.content_margin_top = 16
	sb.content_margin_bottom = 16
	return sb
