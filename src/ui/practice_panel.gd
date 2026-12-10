extends CanvasLayer
## Panneau du mode Entraînement (outil de test, `practice_rules.gd`, éditeur seulement), façon « Practice Tool ».
## F1 l'ouvre ou le ferme ; le jeu continue derrière (pas de pause), les commandes du héros sont retenues tant qu'il est
## ouvert. Boutons : invoquer un boss, retirer le boss, invincible, palier de dégâts, recharges rapides, +1 niveau.
## Le panneau n'écrit aucun état de partie lui-même : il appelle le directeur de vagues (boss) et les API du héros
## (bloc de stats, XP, `hub_mode`), comme les objets et le hub le font déjà.

const PracticeRules := preload("res://src/gameplay/match/practice_rules.gd")
const LocalInput := preload("res://src/gameplay/player/local_input.gd")
const GameData := preload("res://src/core/game_data.gd")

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
	_panel.position = Vector2(16, 44)
	add_child(_panel)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 6)
	_panel.add_child(box)
	var title := Label.new()
	title.text = tr("practice.title")
	title.add_theme_font_size_override("font_size", 20)
	box.add_child(title)
	var bosses: Dictionary = GameData.get_domain("bosses")
	for id: String in PracticeRules.BOSS_ORDER:
		var data: Dictionary = bosses.get(id, {})
		var b := _button(box, tr("practice.summon") % str(data.get("name", id)), _summon.bind(id))
		b.name = "Summon_" + id
	_button(box, tr("practice.clear_boss"), _clear_boss).name = "ClearBoss"
	_invincible_button = _button(box, "", _toggle_invincible)
	_invincible_button.name = "Invincible"
	_damage_button = _button(box, "", _cycle_damage)
	_damage_button.name = "Damage"
	_cooldown_button = _button(box, "", _toggle_cooldowns)
	_cooldown_button.name = "Cooldowns"
	_button(box, tr("practice.level_up"), _level_up).name = "LevelUp"
	_button(box, tr("practice.close"), toggle).name = "Close"
	_refresh()


func _unhandled_input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key != null and key.pressed and not key.echo and key.physical_keycode == KEY_F1:
		toggle()
		get_viewport().set_input_as_handled()


## Ouvre ou ferme le panneau (souris libre et commandes du héros retenues tant qu'il est ouvert).
func toggle() -> void:
	_panel.visible = not _panel.visible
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


func _physics_process(_delta: float) -> void:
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


func _clear_boss() -> void:
	wave_manager.call("practice_clear_boss")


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
	_invincible_button.text = tr("practice.invincible") % tr("practice.on" if _invincible else "practice.off")
	_damage_button.text = tr("practice.damage") % int(_damage)
	_cooldown_button.text = tr("practice.cooldowns") % tr("practice.on" if _fast_cooldowns else "practice.off")


func _button(parent: Control, text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(320, 36)
	b.add_theme_font_size_override("font_size", 18)
	b.pressed.connect(action)
	parent.add_child(b)
	return b
