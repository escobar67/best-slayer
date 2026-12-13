extends RefCounted
## Fiche du héros et touches : réglages communs du contrôleur (`hero_controller.json`), fiche du héros
## (`heroes/<id>.json` : stats, attaque, compétence, ultime) et touches de secours quand l'autoload Settings est
## absent (tests).
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 2) : les réglages
## restent des propriétés du héros (`move_speed`, `dash_speed`, `skill_cooldown`…), écrites ici par `_h`. Le héros
## garde des relais (`_setup_input_map`, `load_controller_settings`, `_load_hero`), appelés dans le même ordre.
##
## Exemple (fait par `player.gd` dans `_ready`) :
##   var sheet := HeroSheet.new(hero)
##   sheet.setup_input_map(); sheet.load_controller_settings(); sheet.load_hero()

const BoomerangScript := preload("res://src/gameplay/player/boomerang.gd")
const GameData := preload("res://src/core/game_data.gd")
const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Touches : l'InputMap appartient à l'autoload Settings (ADR-0010) ; repli sans lui (tests).
func setup_input_map() -> void:
	# L'InputMap est possédée par l'autoload Settings (ADR-0010) ; repli si absent (tests unitaires).
	var settings := _h.get_node_or_null("/root/Settings")
	if settings != null:
		settings.apply_input()
		return
	add_key_action("move_forward", KEY_W)
	add_key_action("move_back", KEY_S)
	add_key_action("move_left", KEY_A)
	add_key_action("move_right", KEY_D)
	add_key_action("jump", KEY_SPACE)
	add_key_action("dash", KEY_SHIFT)
	add_mouse_action("attack", MOUSE_BUTTON_LEFT)
	add_mouse_action("skill", MOUSE_BUTTON_RIGHT)
	add_key_action("ultimate", KEY_E)


## Action `action` sur la touche physique `physical_key`, si elle n'existe pas encore.
func add_key_action(action: StringName, physical_key: Key) -> void:
	if InputMap.has_action(action):
		return
	InputMap.add_action(action)
	var ev := InputEventKey.new()
	ev.physical_keycode = physical_key
	InputMap.action_add_event(action, ev)


## Action `action` sur le bouton de souris `button`, si elle n'existe pas encore.
func add_mouse_action(action: StringName, button: MouseButton) -> void:
	if InputMap.has_action(action):
		return
	InputMap.add_action(action)
	var ev := InputEventMouseButton.new()
	ev.button_index = button
	InputMap.action_add_event(action, ev)


## Réglages communs du contrôleur (audit, point 52) : `hero_controller.json > movement, jump, dash`. Les valeurs
## `@export` ne sont que des valeurs de secours. Appelé au début de `_ready()`, avant `_load_hero()` : la fiche du
## héros (`dash.speed`, `dash.ticks`) garde le dernier mot.
func load_controller_settings() -> void:
	var cfg: Dictionary = GameData.get_domain("hero_controller")
	var mv: Dictionary = cfg.get("movement", {})
	_h.acceleration = float(mv.get("acceleration", _h.acceleration))
	_h.air_control = float(mv.get("air_control", _h.air_control))
	_h.turn_speed = float(mv.get("turn_speed", _h.turn_speed))
	var jp: Dictionary = cfg.get("jump", {})
	_h.jump_velocity = float(jp.get("velocity", _h.jump_velocity))
	_h.gravity_multiplier = float(jp.get("gravity_multiplier", _h.gravity_multiplier))
	var ds: Dictionary = cfg.get("dash", {})
	_h.dash_speed = float(ds.get("speed", _h.dash_speed))
	_h.dash_ticks = int(ds.get("duration_ticks", _h.dash_ticks))
	_h.dash_fov_kick = float(ds.get("fov_kick_deg", _h.dash_fov_kick))
	_h.fov_lerp_k = float(ds.get("fov_lerp_k", _h.fov_lerp_k))


## Fiche du héros (`heroes/<id>.json`) : stats, attaque, dash, plongée, compétence, ultime.
func load_hero() -> void:
	_h.hero = GameData.get_domain("hero_%s" % _h.hero_id)
	if _h.hero.is_empty():
		return
	if _h.hero_id == "fantassin":
		BoomerangScript.prewarm()   # audit 2026-11-13 : le premier lancer lisait le modèle des lames (≈ 29 ms)
	var st: Dictionary = _h.hero.get("stats", {})
	_h.max_health = float(st.get("max_health", _h.max_health))
	_h.move_speed = float(st.get("move_speed", _h.move_speed))
	_h.dash_cooldown = float(st.get("dash_cooldown", _h.dash_cooldown))
	var atk: Dictionary = _h.hero.get("attack", {})
	if atk.has("combo_damage"):
		_h.combo_damage.assign(atk["combo_damage"])
	if atk.has("combo_knockback"):
		_h.combo_knockback.assign(atk["combo_knockback"])
	_h.attack_range = float(atk.get("range", _h.attack_range))
	_h.attack_half_angle_deg = float(atk.get("half_angle_deg", _h.attack_half_angle_deg))
	_h.attack_duration = float(atk.get("duration", _h.attack_duration))
	_h.combo_window = float(atk.get("combo_window", _h.combo_window))
	_h._attack_phases = atk.get("phases", AttackRunner.DEFAULT_PHASES)
	_h._dash_attack_cfg.merge(_h.hero.get("dash_attack", {}), true)
	_h._plunge_cfg.merge(_h.hero.get("plunge", {}), true)
	_h._levitation = _h.hero.get("levitation", {})
	_h._finisher_phases = atk.get("finisher_phases", AttackRunner.DEFAULT_FINISHER_PHASES)
	_h._attack_runner.combo_window_ticks = int(atk.get("combo_window_ticks", roundi(_h.combo_window * 60.0)))
	_h.attack_move_factor = float(atk.get("move_factor", _h.attack_move_factor))
	_h._ult.configure(_h.hero.get("ultimate", {}))
	var sk: Dictionary = _h.hero.get("skill", {})
	_h.skill_cooldown = float(sk.get("cooldown", _h.skill_cooldown))
	_h.skill_catch_refund = float(sk.get("catch_refund", _h.skill_catch_refund))
	_h.skill_damage = float(sk.get("damage", _h.skill_damage))
	_h.skill_range = float(sk.get("range", _h.skill_range))
