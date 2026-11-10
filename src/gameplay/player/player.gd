extends CharacterBody3D
## Best Slayer — contrôleur du joueur.
## Déplacement, saut, dash invulnérable, combo x3, Lame boomerang (clic droit),
## points de vie, expérience, objets et leurs effets spéciaux.
## Réglages de base : Inspecteur de Godot. Objets et progression : dossier data/.

const BoomerangScript := preload("res://src/gameplay/player/boomerang.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const GameData := preload("res://src/core/game_data.gd")
const Fx := preload("res://src/core/fx.gd")
const HeroMovement := preload("res://src/gameplay/player/hero_movement.gd")
const RustMarksScript := preload("res://src/gameplay/player/rust_marks.gd")
const Rng := preload("res://src/core/rng.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const StatFormulas := preload("res://src/gameplay/stats/stat_formulas.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")

## Fiche du héros (GDD Héros & compétences) : assets/data/heroes/<id>.json
@export var hero_id := "fantassin"

signal dashed(direction: Vector3)
signal jumped
signal landed
signal attacked(combo_step: int)
signal skill_used
signal health_changed(current: float, maximum: float)
signal xp_changed(xp: int, needed: int, level: int)
signal leveled_up(level: int)
signal item_added(item: Dictionary)
signal died
signal respawned
signal ultimate_changed(value: float, maximum: float)
signal ultimate_used

## Couleur d'énergie du Fantassin (bible §5 : fissures turquoise)
const HERO_ENERGY := Color(0.25, 0.95, 0.85)
## Attaques spéciales : "dash" (attaque en dash), "plunge" (attaque sautée plongeante)
signal special_attack(kind: String)
signal plunge_landed(hits: int)

@export_group("Vie")
@export var max_health := 100.0
## GDD Combat F6 : touché ⇒ étourdi 15 ticks, invulnérable 36 ticks depuis l'impact (60 Hz)
@export var hurt_iframes_ticks := 36
@export var hurt_stagger_ticks := 15
## F5 : décélération du recul (m/s²)
const KNOCKBACK_DECEL := 30.0

@export_group("Déplacement")
@export var move_speed := 7.0
@export var acceleration := 60.0
@export var air_control := 0.4
@export var jump_velocity := 8.0
@export var gravity_multiplier := 2.2
@export var turn_speed := 14.0

@export_group("Dash")
@export var dash_speed := 24.0
@export var dash_duration := 0.16
@export var dash_cooldown := 0.7
@export var dash_fov_kick := 12.0

@export_group("Attaque")
@export var combo_damage: Array[float] = [10.0, 10.0, 22.0]
@export var combo_knockback: Array[float] = [4.0, 4.0, 12.0]
@export var attack_range := 2.8
@export var attack_half_angle_deg := 70.0
@export var attack_duration := 0.24
@export var combo_window := 0.4
@export var attack_move_factor := 0.35

@export_group("Compétence : Lame boomerang (clic droit)")
@export var skill_cooldown := 4.0
## Part du temps de recharge restant rendue quand on rattrape la lame
@export var skill_catch_refund := 0.5
@export var skill_damage := 12.0
@export var skill_range := 13.0

@export_group("Caméra")
@export var mouse_sensitivity := 0.0025
@export var start_pitch_deg := -15.0
@export var pitch_min_deg := -60.0
@export var pitch_max_deg := 35.0
@export var shake_strength := 0.35

@onready var body: Node3D = $Body
@onready var pivot: Node3D = $CameraPivot
@onready var spring_arm: SpringArm3D = $CameraPivot/SpringArm3D
@onready var camera: Camera3D = $CameraPivot/SpringArm3D/Camera3D

var gravity: float = ProjectSettings.get_setting("physics/3d/default_gravity")
var health := 0.0
var level := 1
var xp := 0
## Objets possédés : id -> nombre d'exemplaires
var inventory := {}
## Effets spéciaux actifs : nom -> nombre d'exemplaires
var specials := {}
## Bloc de stats (ADR-0008) : seul point d'entrée pour modifier une stat (objets, niveaux, séries, mutateurs…)
var stat_block: RefCounted
## Registre « déjà touché » de l'attaque en cours (ADR-0004)
var _swing_hits: RefCounted = HitRegistry.new()
var is_dashing := false
var is_attacking := false

var _progression: Dictionary
var _dead := false
var _hurt_ticks := 0
var _stagger_ticks := 0
var _dash_ticks_left := 0
## GDD Contrôleur : dash en ticks (9 par défaut), un seul dash aérien rechargé à l'atterrissage, coyote time
@export var dash_ticks := 9
var _air_dash_used := false
var _ticks_since_floor := 0
## Attaque en dash / attaque plongeante (données : fantassin.json « dash_attack », « plunge »)
var _special_kind := ""
var _ticks_since_dash := 999
var _plunging := false
var _plunge_recover := 0
var _dash_attack_cfg := {"damage": 20.0, "knockback": 10.0, "strike_ticks": 10, "strike_speed": 26.0, "hit_radius": 1.3, "recover_ticks": 8, "window_ticks": 6}
var _plunge_cfg := {"damage": 20.0, "knockback": 10.0, "radius": 2.6, "fall_speed": 24.0, "recover_ticks": 14}
var _jumped_since_floor := false
var _dash_cooldown_left := 0.0
var _dash_direction := Vector3.FORWARD
var _attack_dir := Vector3.FORWARD
var _attack_buffered := false
var _combo_step := -1
## Déroulé de l'attaque en ticks (GDD Combat F3/F4)
var _attack_runner: RefCounted = AttackRunner.new()
var _attack_phases: Array = AttackRunner.DEFAULT_PHASES
var _finisher_phases: Array = AttackRunner.DEFAULT_FINISHER_PHASES
var _base_fov := 75.0
var _was_on_floor := true
var _shake := 0.0
var _body_mat: StandardMaterial3D
var _slash_side := 1.0
const SwordArc := preload("res://src/vfx/sword_arc.gd")
## Attaque en dash (« percée ») : le héros garde l'élan du dash et traverse les ennemis
var _strike_ticks_left := 0
var _strike_recover := 0
var _skill_cooldown_left := 0.0
var _boomerangs: Array[Node3D] = []
var _hits_for_chain := 0
var _last_breath_used := false
var hero := {}
## Objets choisis, dans l'ordre (pour la suspension)
var picked_items: Array = []
var ult_charge := 0.0
var _ult_windup_left := -1.0
var _damage_taken_acc := 0.0


func _ready() -> void:
	add_to_group("player")
	_setup_input_map()
	var model := get_node_or_null("Body/Model")
	if model != null:
		_model_mats = Toon.stylize(model, {"outline": 0.012, "brightness": 1.45, "rim": 0.6, "rim_tint": 0.25})
		_tone_sword(model)
		var animator := preload("res://src/gameplay/player/hero_animator.gd").new()
		animator.name = "HeroAnimator"
		add_child(animator)
		animator.setup(self, model)
	Combat.events().killed.connect(_on_combat_killed)
	if is_local:
		_local_input = LocalInputScript.new()
		_local_input.name = "LocalInput"
		_local_input.hero = self
		add_child(_local_input)
	shake_strength = 0.35 * float(_setting_gameplay("screen_shake", 1.0))
	_progression = GameData.get_domain("progression")
	_load_hero()
	_build_stat_block()
	health = max_health
	spring_arm.add_excluded_object(get_rid())
	spring_arm.rotation.x = deg_to_rad(start_pitch_deg)
	_base_fov = camera.fov
	_body_mat = ($Body/Mesh as MeshInstance3D).get_surface_override_material(0) as StandardMaterial3D
	_build_slash()


## Entrées (ADR-0010)
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Toon := preload("res://src/core/toon.gd")
var _model_mats: Array[BaseMaterial3D] = []
const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")
const LocalInputScript := preload("res://src/gameplay/player/local_input.gd")
## false = héros distant ou piloté par des paquets (réseau, rejeu) : aucune lecture du clavier
@export var is_local := true
var last_frame: RefCounted
var _local_input: Node
var _frame_queue: Array = []
var _sim_tick := 0

## Hub : aucun dégât subi (GDD Menus & hub R2)
var hub_mode := false


func is_invulnerable() -> bool:
	return hub_mode or is_dashing or _strike_ticks_left > 0 or _hurt_ticks > 0 or _dead or _ult_windup_left >= 0.0


func stat(key: String) -> float:
	return stat_block.get_stat(StringName(key))


func _build_stat_block() -> void:
	var st: Dictionary = hero.get("stats", {})
	stat_block = StatCatalog.create_block({"max_health": max_health, "armor": float(st.get("armor", 0.0))})
	stat_block.stat_changed.connect(_on_stat_changed)


## F5 (Stats) : les PV actuels suivent le changement de PV max ; un changement de stat ne tue jamais.
func _on_stat_changed(stat_name: StringName, old_value: float, new_value: float) -> void:
	if stat_name != &"max_health":
		return
	var r := StatFormulas.apply_max_health_change(health, old_value, new_value)
	health = float(r["current"])
	max_health = float(r["max"])
	health_changed.emit(health, max_health)


func special_count(special: String) -> int:
	return int(specials.get(special, 0))


func _setting_gameplay(key: String, fallback: Variant) -> Variant:
	var settings := get_node_or_null("/root/Settings")
	if settings == null:
		return fallback
	return settings.gameplay.get(key, fallback)


func _rotate_camera(yaw_delta: float, pitch_delta: float) -> void:
	if bool(_setting_gameplay("invert_y", false)):
		pitch_delta = -pitch_delta
	pivot.rotation.y += yaw_delta
	spring_arm.rotation.x = clampf(spring_arm.rotation.x + pitch_delta,
		deg_to_rad(pitch_min_deg), deg_to_rad(pitch_max_deg))


## Entrées : `LocalInput` pour le héros local ; sinon paquets injectés (réseau, rejeu, tests) via `submit_frame`.
func submit_frame(frame: RefCounted) -> void:
	_frame_queue.append(frame)


func _next_frame() -> RefCounted:
	if not _frame_queue.is_empty():
		return _frame_queue.pop_front()
	if _local_input != null:
		return _local_input.build_frame(_sim_tick, pivot.rotation.y)
	return InputFrame.make(_sim_tick, Vector2.ZERO, pivot.rotation.y, 0)


func _physics_process(delta: float) -> void:
	_sim_tick += 1
	if _local_input != null:
		_local_input.gamepad_look(delta)
	var frame := _next_frame()
	last_frame = frame
	if _dead:
		velocity.x = move_toward(velocity.x, 0.0, 20.0 * delta)
		velocity.z = move_toward(velocity.z, 0.0, 20.0 * delta)
		velocity.y -= gravity * gravity_multiplier * delta
		move_and_slide()
		_update_camera(delta)
		return

	stat_block.tick()
	_dash_cooldown_left = maxf(_dash_cooldown_left - delta, 0.0)
	_hurt_ticks = maxi(_hurt_ticks - 1, 0)
	_stagger_ticks = maxi(_stagger_ticks - 1, 0)
	_plunge_recover = maxi(_plunge_recover - 1, 0)
	if not is_dashing:
		_ticks_since_dash += 1
	_skill_cooldown_left = maxf(_skill_cooldown_left - delta, 0.0)
	if _ult_windup_left >= 0.0:
		_ult_windup_left -= delta
		if _ult_windup_left < 0.0:
			_release_ultimate()
	if frame.has(InputFrame.ATTACK):
		_request_attack()
	if frame.has(InputFrame.SKILL):
		_use_skill()
	if frame.has(InputFrame.ULTIMATE):
		_use_ultimate()
	var input_dir := HeroMovement.camera_relative_direction(frame.move, frame.yaw)

	if _strike_ticks_left > 0:
		_process_dash_strike()
	elif is_dashing:
		if frame.has(InputFrame.JUMP) and _can_jump():
			_end_dash()          # saut pendant le dash : le dash s'arrête, l'élan horizontal est gardé
			_do_jump()
		else:
			_process_dash(delta)
	else:
		_process_attack(delta)
		_process_strike_recover()
		_process_movement(delta, input_dir, frame.has(InputFrame.JUMP))
		if _plunging:
			velocity.y = -float(_plunge_cfg["fall_speed"])
		if frame.has(InputFrame.DASH) and _dash_cooldown_left <= 0.0 and _stagger_ticks <= 0 \
				and (is_on_floor() or not _air_dash_used):
			_cancel_attack()  # dash-cancel : on garde le combo en cours (technique avancée)
			_start_dash(input_dir)

	move_and_slide()

	if _plunging and is_on_floor():
		_plunge_land()
	if is_on_floor():
		_ticks_since_floor = 0
		_jumped_since_floor = false
		_air_dash_used = false
	else:
		_ticks_since_floor += 1
	if is_on_floor() and not _was_on_floor:
		_squash(Vector3(1.2, 0.8, 1.2))
		landed.emit()
	_was_on_floor = is_on_floor()

	# Clignotement pendant l'invulnérabilité après un coup reçu
	body.visible = _hurt_ticks <= 0 or (_hurt_ticks / 3) % 2 == 0

	_update_body_rotation(delta, input_dir)
	_update_camera(delta)


# --- Déplacement --------------------------------------------------------------

## Saut (règle « à la Smash ») : au sol, ou en l'air tant que le saut n'a pas été consommé depuis le dernier
## contact avec le sol — tomber d'une plateforme sans sauter garde le saut, même après un dash.
func _can_jump() -> bool:
	return _stagger_ticks <= 0 and not _plunging and _plunge_recover <= 0 and (is_on_floor() or not _jumped_since_floor)


func _do_jump() -> void:
	_jumped_since_floor = true
	velocity.y = jump_velocity
	_squash(Vector3(0.85, 1.2, 0.85))
	jumped.emit()


func _process_movement(delta: float, input_dir: Vector3, jump_pressed := false) -> void:
	if jump_pressed and _can_jump():
		_do_jump()
	elif not is_on_floor():
		velocity.y -= gravity * gravity_multiplier * delta

	var speed := move_speed * stat("move_speed_mult") * (attack_move_factor if is_attacking else 1.0)
	if _plunge_recover > 0 or _strike_recover > 0:
		speed = 0.0
	var target := input_dir * speed
	var accel := acceleration if is_on_floor() else acceleration * air_control
	if _stagger_ticks > 0:
		target = Vector3.ZERO
		accel = KNOCKBACK_DECEL  # F5 : le recul décélère à 30 m/s²
	var horizontal := Vector3(velocity.x, 0.0, velocity.z).move_toward(target, accel * delta)
	velocity.x = horizontal.x
	velocity.z = horizontal.z


# --- Dash ---------------------------------------------------------------------

func _dash_cooldown_total() -> float:
	return dash_cooldown * stat("dash_cooldown_mult")


func _start_dash(input_dir: Vector3) -> void:
	_dash_direction = input_dir if input_dir.length() > 0.1 else -body.global_basis.z
	_dash_direction.y = 0.0
	_dash_direction = _dash_direction.normalized()
	is_dashing = true
	Audio.play("dash", global_position)
	_plunging = false
	_dash_ticks_left = dash_ticks
	if not is_on_floor():
		_air_dash_used = true
	_dash_cooldown_left = _dash_cooldown_total()
	_squash(Vector3(1.25, 0.8, 1.25))
	# Objet « Dague Phase » : écho qui frappe au point de départ
	var echo := special_count("dash_echo")
	if echo > 0:
		var radius := ItemDB.special_param("dash_echo", "radius", 2.8)
		_damage_area(global_position, radius, ItemDB.special_param("dash_echo", "damage", 10.0) * echo, 4.0, "dash_echo")
		Fx.ring(get_parent(), global_position, radius, Color(0.6, 0.8, 1.0, 0.9))
	dashed.emit(_dash_direction)


func _process_dash(delta: float) -> void:
	_dash_ticks_left -= 1
	velocity = _dash_direction * dash_speed
	if _dash_ticks_left <= 0:
		_end_dash()


func _end_dash() -> void:
	is_dashing = false
	_ticks_since_dash = 0
	velocity.x = _dash_direction.x * move_speed * stat("move_speed_mult")
	velocity.z = _dash_direction.z * move_speed * stat("move_speed_mult")


# --- Attaque ------------------------------------------------------------------

func _request_attack() -> void:
	if _dead or _stagger_ticks > 0 or _plunging or _plunge_recover > 0:
		return
	# Attaque en dash : pendant le dash, ou juste après (fenêtre courte) au sol
	if is_dashing or (_ticks_since_dash <= int(_dash_attack_cfg["window_ticks"]) and not is_attacking):
		_start_dash_attack()
		return
	# Attaque sautée : en l'air, le héros plonge et frappe la zone à l'atterrissage
	if not is_on_floor() and _ticks_since_floor >= 4 and not is_attacking:   # vraiment en l'air (pas une petite marche)
		_start_plunge()
		return
	if is_attacking:
		_attack_buffered = true  # le clic est gardé en mémoire : l'enchaînement reste fluide
		return
	_start_attack()


## Attaque en dash = « percée » : le héros fonce à pleine vitesse sur une courte distance, invulnérable,
## et frappe chaque ennemi traversé (une fois chacun). Petite récupération à la fin : c'est un engagement.
func _start_dash_attack() -> void:
	var dir := _dash_direction if (is_dashing or _ticks_since_dash < 999) and _dash_direction.length() > 0.1 \
			else Vector3.FORWARD.rotated(Vector3.UP, pivot.rotation.y)
	is_dashing = false
	_ticks_since_dash = 999   # une seule attaque en dash par dash
	_attack_buffered = false
	_special_kind = "dash"
	_combo_step = -1
	_attack_runner.close_combo()
	is_attacking = true
	_attack_dir = Vector3(dir.x, 0.0, dir.z).normalized()
	body.rotation.y = atan2(-_attack_dir.x, -_attack_dir.z)
	_strike_ticks_left = int(_dash_attack_cfg.get("strike_ticks", 10))
	_strike_recover = 0
	_swing_hits.reset()
	_show_sword_arc()
	_squash(Vector3(1.3, 0.8, 1.3))
	Audio.play("dash", global_position)
	Combat.events().attack_started.emit(self, -1)
	special_attack.emit("dash")


func _process_dash_strike() -> void:
	_strike_ticks_left -= 1
	var speed := float(_dash_attack_cfg.get("strike_speed", 26.0))
	velocity.x = _attack_dir.x * speed
	velocity.z = _attack_dir.z * speed
	velocity.y = 0.0 if not is_on_floor() else velocity.y   # la percée ne tombe pas
	# Balayage entre la position actuelle et la suivante : rien ne passe entre deux ticks
	var from := global_position + Vector3(0.0, 0.9, 0.0)
	var to := from + velocity / float(Engine.physics_ticks_per_second)
	var hit_count := 0
	var hit_bodies: Array = []
	var any_crit := false
	for node in HitQuery.sweep(get_world_3d(), from, to, float(_dash_attack_cfg.get("hit_radius", 1.3)), HitQuery.LAYER_ENEMY, [self]):
		if not _swing_hits.try_register(node):
			continue
		var crit := Combat.roll_crit(stat("crit_chance"))
		any_crit = any_crit or crit
		var landed := Combat.hit(node, float(_dash_attack_cfg["damage"]), global_position - _attack_dir,
				float(_dash_attack_cfg["knockback"]), _hero_opts({"is_crit": crit, "tag": "dash_attack"}))
		if landed <= 0:
			continue
		_add_rust(node)
		var eb := node.get_node_or_null("Body")
		if eb:
			hit_bodies.append(eb)
		hit_count += 1
	if hit_count > 0:
		add_ult_charge(float(hero.get("ultimate", {}).get("gain_hit", 1.0)) * hit_count)
		Audio.play("hit", global_position)
		_hit_stop(Feedback.ms("heavy") if any_crit else Feedback.ms("hit"), hit_bodies)
		add_shake(0.3)
	if _strike_ticks_left <= 0:
		_strike_recover = int(_dash_attack_cfg.get("recover_ticks", 8))
		velocity.x = _attack_dir.x * move_speed * 0.5
		velocity.z = _attack_dir.z * move_speed * 0.5


func _process_strike_recover() -> void:
	if _strike_recover <= 0:
		return
	_strike_recover -= 1
	if _strike_recover <= 0 and _special_kind == "dash":
		is_attacking = false
		_special_kind = ""
		if _attack_buffered:
			_attack_buffered = false
			_start_attack()


func _start_plunge() -> void:
	_cancel_attack()
	_plunging = true
	velocity.x *= 0.3
	velocity.z *= 0.3
	velocity.y = -float(_plunge_cfg["fall_speed"])
	_squash(Vector3(0.8, 1.25, 0.8))
	special_attack.emit("plunge")


func _plunge_land() -> void:
	_plunging = false
	_plunge_recover = int(_plunge_cfg["recover_ticks"])
	var radius := float(_plunge_cfg["radius"])
	var hits := _damage_area(global_position, radius, float(_plunge_cfg["damage"]), float(_plunge_cfg["knockback"]), "plunge")
	Fx.ring(get_parent(), global_position, radius, Color(0.2, 1.0, 0.85, 0.9))
	add_shake(0.6)
	Audio.play("finisher" if hits > 0 else "boss_slam", global_position)
	if hits > 0:
		add_ult_charge(float(hero.get("ultimate", {}).get("gain_hit", 1.0)) * hits)
		_hit_stop(Feedback.ms("heavy"))
	velocity.x = 0.0
	velocity.z = 0.0
	plunge_landed.emit(hits)


func _start_attack() -> void:
	_attack_buffered = false
	if _attack_runner.combo_window_left > 0:
		_combo_step = (_combo_step + 1) % combo_damage.size()
	else:
		_combo_step = 0
	_attack_runner.close_combo()
	is_attacking = true
	var finisher := _is_finisher()
	_attack_runner.start(AttackRunner.scaled_phases(_finisher_phases if finisher else _attack_phases, stat("attack_speed_mult")))
	# On frappe là où regarde la caméra
	_attack_dir = Vector3.FORWARD.rotated(Vector3.UP, pivot.rotation.y)
	body.rotation.y = pivot.rotation.y
	velocity += _attack_dir * (5.0 if finisher else 2.5)  # petit pas en avant
	_play_slash()
	_swing_hits.reset()
	Combat.events().attack_started.emit(self, _combo_step)
	attacked.emit(_combo_step)


func _attack_duration_now() -> float:
	return float(AttackRunner.scaled_phases(_attack_phases, stat("attack_speed_mult")).reduce(func(acc, t): return acc + t, 0)) / 60.0


func _process_attack(_delta: float) -> void:
	var ev: String = _attack_runner.step()
	if not is_attacking:
		if _attack_buffered:
			_start_attack()
		return
	if ev == "active":
		if _attack_runner.active_index == 1:   # premier tick actif = impact
			_show_sword_arc()
		_deal_attack_hits(_attack_runner.active_index, int(_attack_runner.phases[1]))
	elif ev == "done":
		is_attacking = false
		_special_kind = ""
		if _is_finisher():
			_attack_runner.close_combo()
		if _attack_buffered:
			_start_attack()


func _cancel_attack() -> void:
	_strike_recover = 0
	_attack_runner.cancel(is_attacking and not _is_finisher() and _special_kind == "")
	is_attacking = false
	_special_kind = ""
	_attack_buffered = false


func _is_finisher() -> bool:
	return _special_kind == "" and _combo_step == combo_damage.size() - 1


## [dégâts, recul, étiquette] du coup en cours
func _current_hit() -> Array:
	if _special_kind == "dash":
		return [float(_dash_attack_cfg["damage"]), float(_dash_attack_cfg["knockback"]), "dash_attack"]
	return [combo_damage[_combo_step], combo_knockback[_combo_step], "finisher" if _is_finisher() else "combo"]


## Tick actif k sur n (GDD Combat F4) : secteur balayé de droite à gauche (inversé au coup 2) ;
## une cible très proche est touchée dès le premier tick ; une seule touche par cible et par coup (HitRegistry).
func _deal_attack_hits(k: int, n: int) -> void:
	var finisher := _is_finisher()
	var hit_count := 0
	var hit_bodies: Array = []
	var any_crit := false
	var world := get_world_3d()
	var sec: Vector2 = AttackRunner.sector(k, n, attack_half_angle_deg, _combo_step == 1)
	var sec_dir := _attack_dir.rotated(Vector3.UP, -deg_to_rad((sec.x + sec.y) * 0.5))
	var sec_half := absf(sec.y - sec.x) * 0.5 + 2.0
	var targets: Array = HitQuery.wedge(world, global_position, sec_dir, attack_range, sec_half, HitQuery.LAYER_ENEMY, [self])
	if k == 1:
		targets.append_array(HitQuery.disc(world, global_position, 0.4, HitQuery.LAYER_ENEMY, [self]))
	for node: Node3D in targets:
		if not _swing_hits.try_register(node):
			continue
		var crit := Combat.roll_crit(stat("crit_chance"))
		any_crit = any_crit or crit
		var cur := _current_hit()
		var landed := Combat.hit(node, cur[0], global_position, cur[1], _hero_opts({"is_crit": crit, "tag": cur[2]}))
		if landed <= 0:
			continue
		_add_rust(node)
		var eb := node.get_node_or_null("Body")
		if eb:
			hit_bodies.append(eb)
		hit_count += 1
	# Renvoyer les orbes ennemis d'un coup d'épée (zones de détection « orbe » : calque 8)
	var orb_count := 0
	for area in HitQuery.wedge(world, global_position, _attack_dir, attack_range + 0.5, minf(attack_half_angle_deg + 15.0, 89.0), HitQuery.LAYER_PROJECTILE, [self]):
		var orb := area.get_parent() as Node3D
		if orb != null and orb.is_in_group("enemy_projectile") and _swing_hits.try_register(orb):
			orb.call("reflect", _attack_dir)
			Combat.events().projectile_reflected.emit(orb, self)
			orb_count += 1
	# Objet « Finisher Explosif »
	var blast := special_count("finisher_blast")
	if finisher and blast > 0 and k == 1:
		var center := global_position + _attack_dir * 1.5
		var radius := ItemDB.special_param("finisher_blast", "radius", 3.5)
		hit_count += _damage_area(center, radius, ItemDB.special_param("finisher_blast", "damage", 22.0) * blast, 8.0, "finisher_blast")
		Fx.ring(get_parent(), center, radius, Color(1.0, 0.55, 0.15, 0.9))
		add_shake(0.4)
	# Objet « Gant de Surcharge »
	if hit_count > 0 and special_count("overcharge_chain") > 0:
		_hits_for_chain += hit_count
		if _hits_for_chain >= int(ItemDB.special_param("overcharge_chain", "hits_needed", 5.0)):
			_hits_for_chain = 0
			_trigger_chain()
	if hit_count > 0:
		add_ult_charge(float(hero.get("ultimate", {}).get("gain_hit", 1.0)) * hit_count)
	if hit_count > 0:
		Audio.play("finisher" if finisher else "hit", global_position)
	if orb_count > 0:
		Audio.play("reflect", global_position)
	if hit_count + orb_count > 0:
		_hit_stop(Feedback.ms("heavy") if finisher or any_crit else Feedback.ms("hit"), hit_bodies)
		add_shake(0.5 if finisher else 0.25)


## Options communes des coups du héros (équipe, source, stats d'attaque).
func _hero_opts(extra: Dictionary = {}) -> Dictionary:
	var o := {"source": self, "team": "hero", "damage_stat": stat("damage_mult"), "crit_damage": stat("crit_damage")}
	o.merge(extra, true)
	return o


## Inflige des dégâts de zone à tous les ennemis dans un rayon (requête de forme). Renvoie le nombre touchés.
func _damage_area(center: Vector3, radius: float, base: float, knockback: float, tag := "area") -> int:
	var count := 0
	for node in HitQuery.disc(get_world_3d(), center, radius, HitQuery.LAYER_ENEMY, [self]):
		if Combat.hit(node, base, center, knockback, _hero_opts({"area": true, "tag": tag})) > 0:
			count += 1
	return count


func _trigger_chain() -> void:
	var stacks := special_count("overcharge_chain")
	var max_range := ItemDB.special_param("overcharge_chain", "range", 9.0)
	var targets_count := int(ItemDB.special_param("overcharge_chain", "targets_base", 2.0)) + stacks
	var base := ItemDB.special_param("overcharge_chain", "damage", 15.0)
	var candidates: Array = HitQuery.disc(get_world_3d(), global_position, max_range, HitQuery.LAYER_ENEMY, [self])
	candidates.sort_custom(func(a: Node3D, b: Node3D) -> bool:
		return a.global_position.distance_squared_to(global_position) < b.global_position.distance_squared_to(global_position))
	var from := global_position + Vector3(0.0, 1.2, 0.0)
	for i in mini(targets_count, candidates.size()):
		var enemy := candidates[i] as Node3D
		var to := enemy.global_position + Vector3(0.0, 0.9, 0.0)
		Fx.beam(get_parent(), from, to, Color(0.55, 0.85, 1.0))
		Combat.hit(enemy, base, global_position, 2.0, _hero_opts({"type": "foudre", "tag": "chain"}))
		from = to


# --- Compétence : Lame boomerang ----------------------------------------------

func _skill_cooldown_total() -> float:
	return skill_cooldown * stat("skill_cooldown_mult")


func _use_skill() -> void:
	if _dead or _stagger_ticks > 0:
		return
	if _has_boomerang_out():
		for b in _boomerangs:
			if is_instance_valid(b):
				b.call("recall")  # re-clic droit : rappel immédiat
		return
	if _skill_cooldown_left > 0.0:
		return
	var dir := Vector3.FORWARD.rotated(Vector3.UP, pivot.rotation.y)
	body.rotation.y = pivot.rotation.y
	_boomerangs.clear()
	# Objet « Boomerang Jumeau » : lames supplémentaires en éventail
	var extra := special_count("twin_boomerang")
	var spread := deg_to_rad(ItemDB.special_param("twin_boomerang", "angle_deg", 22.0))
	for i in extra + 1:
		var offset := 0.0
		if i > 0:
			offset = spread * ceilf(i / 2.0) * (1.0 if i % 2 == 1 else -1.0)
		_spawn_boomerang(dir.rotated(Vector3.UP, offset), i == 0)
	_skill_cooldown_left = _skill_cooldown_total()
	Audio.play("blade_throw", global_position)
	_squash(Vector3(1.15, 0.9, 1.15))
	skill_used.emit()


func _spawn_boomerang(dir: Vector3, primary: bool) -> void:
	var boomerang := BoomerangScript.new() as Node3D
	boomerang.set("thrower", self)
	boomerang.set("direction", dir)
	boomerang.set("damage", skill_damage * stat("skill_damage_mult"))
	boomerang.set("max_distance", skill_range)
	get_parent().add_child(boomerang)
	boomerang.global_position = global_position + Vector3(0.0, 1.1, 0.0) + dir * 0.8
	if primary:
		boomerang.connect("caught", _on_boomerang_caught)
		# La croix quitte le dos du Fantassin pendant le vol (bible §5)
		_set_back_blades_visible(false)
		boomerang.tree_exited.connect(func() -> void: _set_back_blades_visible(true))
	_boomerangs.append(boomerang)


func _set_back_blades_visible(on: bool) -> void:
	if not is_inside_tree():
		return
	var blades := get_node_or_null("Body/Model/Fantassin_Rig/Skeleton3D/mixamorig_Spine2/Lames") as Node3D
	if blades:
		blades.visible = on


func _has_boomerang_out() -> bool:
	for b in _boomerangs:
		if is_instance_valid(b):
			return true
	return false


func _on_boomerang_caught() -> void:
	Audio.play("blade_catch", global_position)
	_skill_cooldown_left *= 1.0 - skill_catch_refund
	_flash(HERO_ENERGY)


func get_dash_cooldown_ratio() -> float:
	return _dash_cooldown_left / _dash_cooldown_total()


func get_skill_cooldown_ratio() -> float:
	if _has_boomerang_out():
		return 1.0
	return _skill_cooldown_left / _skill_cooldown_total()


# --- Dégâts reçus -------------------------------------------------------------

## Profil lu par Combat.apply (armure en points, résistances par type, invulnérabilités).
func combat_profile() -> Dictionary:
	return {"armor": stat("armor"), "resist": StatCatalog.resistances(stat_block),
			"invulnerable": is_invulnerable(), "dead": _dead, "team": "hero"}


## Appelé par Combat.apply avec les dégâts finaux (entiers) : PV, recul, réactions.
func on_damage(final: int, packet: RefCounted) -> void:
	var dmg := float(final)
	var from: Vector3 = packet.origin
	var knockback: float = packet.knockback
	var soft: bool = packet.soft
	_damage_taken_acc += dmg
	while _damage_taken_acc >= 5.0:
		_damage_taken_acc -= 5.0
		add_ult_charge(float(hero.get("ultimate", {}).get("gain_per_5_damage_taken", 1.0)))
	# Objet « Cape du Dernier Souffle »
	if health - dmg <= 0.0 and special_count("last_breath") > 0 and not _last_breath_used:
		_last_breath_used = true
		health = 1.0
		health_changed.emit(health, max_health)
		_hurt_ticks = _sec_to_ticks(ItemDB.special_param("last_breath", "invuln", 3.0))
		_flash(Color(1.0, 0.85, 0.3))
		Fx.ring(get_parent(), global_position, 4.0, Color(1.0, 0.85, 0.3, 0.9))
		add_shake(0.8)
		return
	health = maxf(health - dmg, 0.0)
	health_changed.emit(health, max_health)
	if soft:
		_flash(Color(1.0, 0.5, 0.1))
		if health <= 0.0:
			_die()
		return
	var dir := global_position - from
	dir.y = 0.0
	apply_knockback(dir, knockback)
	velocity.y = 3.0
	_hurt_ticks = hurt_iframes_ticks
	apply_stagger(hurt_stagger_ticks)
	_cancel_attack()
	_flash(Color(1.0, 0.15, 0.1))
	Audio.play("hurt", global_position)
	add_shake(0.7)
	_hit_stop(Feedback.ms("hurt"))
	if health <= 0.0:
		_die()


# --- Interface imposée au contrôleur (GDD Combat, story combat-005) ---------------------------------

## Étourdit le héros `ticks` ticks (pas de déplacement voulu, ni attaque, ni dash).
func apply_stagger(ticks: int) -> void:
	_stagger_ticks = maxi(_stagger_ticks, ticks)


## Recul F5 : vitesse horizontale K × (1 − résistance au recul), décélération 30 m/s² pendant l'étourdissement.
func apply_knockback(direction: Vector3, k: float) -> void:
	var flat := Vector3(direction.x, 0.0, direction.z)
	if flat.length() < 0.001 or k <= 0.0:
		return
	var v := k * (1.0 - clampf(stat("knockback_resist"), 0.0, 0.8))
	var h := flat.normalized() * v
	velocity.x = h.x
	velocity.z = h.z


## Ralentissement temporaire (couche mult de la vitesse, source « slow »).
func set_slowed(factor: float, ticks: int) -> void:
	stat_block.remove_source("slow")
	if factor < 1.0 and ticks > 0:
		stat_block.add_modifier(&"move_speed_mult", "mult", clampf(factor, 0.1, 1.0), "slow", ticks)


## Oriente le corps vers une direction (finishers, réapparition…).
func face_direction(direction: Vector3) -> void:
	if Vector3(direction.x, 0.0, direction.z).length() > 0.001:
		body.rotation.y = atan2(-direction.x, -direction.z)


static func _sec_to_ticks(seconds: float) -> int:
	return maxi(0, roundi(seconds * 60.0))


func _die() -> void:
	_dead = true
	_ult_windup_left = -1.0
	for b in _boomerangs:
		if is_instance_valid(b):
			b.queue_free()
	_boomerangs.clear()
	body.visible = true
	died.emit()
	create_tween().tween_property(body, "scale", Vector3(1.5, 0.1, 1.5), 0.3)


## Écouteur Objets/ultime : un ennemi tué par ce héros (ou ses lames) — Combat.events().killed.
func _on_combat_killed(victim: Object, killer: Object) -> void:
	if killer == self and victim != self and is_instance_valid(victim) and victim is Node3D:
		on_enemy_killed(victim as Node3D)


## Réactions du héros à un kill (charge d'ultime, vampirisme, sablier)
func on_enemy_killed(_enemy: Node3D) -> void:
	if _dead:
		return
	add_ult_charge(float(hero.get("ultimate", {}).get("gain_kill", 3.0)))
	var vampire := special_count("vampire_kill")
	if vampire > 0:
		health = minf(health + ItemDB.special_param("vampire_kill", "heal", 2.0) * vampire, max_health)
		health_changed.emit(health, max_health)
	var hourglass := special_count("hourglass")
	if hourglass > 0:
		var cut := ItemDB.special_param("hourglass", "cooldown_cut", 0.5) * hourglass
		_dash_cooldown_left = maxf(_dash_cooldown_left - cut, 0.0)
		_skill_cooldown_left = maxf(_skill_cooldown_left - cut, 0.0)


# --- Expérience et objets -----------------------------------------------------

func get_pickup_radius() -> float:
	return float(_progression.get("pickup_radius", 3.0)) + stat("pickup_radius_add")


func xp_needed() -> int:
	return XpMath.cost(level, _progression)


func add_xp(amount: int) -> void:
	if _dead:
		return
	var r := XpMath.add_xp(level, xp, amount, _progression)
	xp = int(r["xp"])
	for i in int(r["levels_gained"]):
		level += 1
		_apply_level_bonus(level)
		Audio.play("level_up")
		Fx.ring(get_parent(), global_position, 3.0, Color(0.4, 0.9, 1.0, 0.9))
		leveled_up.emit(level)
	xp_changed.emit(xp, xp_needed(), level)


## F3 (XP & niveaux) : bonus fixe par niveau gagné, sous la source « level:<n> ».
func _apply_level_bonus(new_level: int) -> void:
	var bonus := XpMath.level_bonus(_progression)
	var source := "level:%d" % new_level
	stat_block.add_modifier(&"max_health", "flat", float(bonus["max_health_flat"]), source)
	stat_block.add_modifier(&"damage_mult", "add", float(bonus["damage_add"]), source)


func add_item(item: Dictionary) -> void:
	picked_items.append(item.duplicate(true))
	var id := str(item.get("id", ""))
	inventory[id] = int(inventory.get(id, 0)) + 1
	StatCatalog.apply_item(stat_block, item)
	var special := str(item.get("special", ""))
	if special != "":
		specials[special] = special_count(special) + 1
	_flash(Color(0.4, 0.9, 1.0))
	item_added.emit(item)


# --- Feedback ("juice") --------------------------------------------------------

## Épée : métal sombre patiné (bible §5) — le rendu peint l'éclaircissait jusqu'au blanc (effet « sabre laser »).
## Seule la fissure turquoise brille.
func _tone_sword(model: Node) -> void:
	for mi: MeshInstance3D in model.find_children("Epee*", "MeshInstance3D", true, false):
		for i in mi.get_surface_override_material_count():
			var m := mi.get_active_material(i) as StandardMaterial3D
			if m == null:
				continue
			if m.resource_name.begins_with("Lame"):
				m.albedo_color = Color(0.2, 0.21, 0.23)
				m.metallic = 0.45
				m.roughness = 0.5
			elif m.resource_name.begins_with("Fissure"):
				m.emission_energy_multiplier = 1.6


func _build_slash() -> void:
	pass   # ancien trait de débogage retiré : la trace d'épée (SwordArc) apparaît à l'impact


## Mémorise le sens du coup ; l'arc est affiché au premier tick actif (synchro avec l'impact de l'animation).
func _play_slash() -> void:
	_slash_side = 1.0 if _combo_step % 2 == 0 else -1.0


func _show_sword_arc() -> void:
	var origin := global_position + Vector3(0.0, 1.0, 0.0)
	if _special_kind == "dash":
		SwordArc.spawn(get_parent(), origin, _attack_dir, 2.4, 55.0, 1.0, -8.0, 0.7, 0.22)
	elif _is_finisher():
		SwordArc.spawn(get_parent(), origin + Vector3(0, 0.2, 0), _attack_dir, attack_range + 0.6, 75.0, 1.0, 30.0, 1.3, 0.32)
	else:
		SwordArc.spawn(get_parent(), origin, _attack_dir, attack_range, attack_half_angle_deg, _slash_side, 24.0 * _slash_side, 0.9, 0.2)


func _update_body_rotation(delta: float, input_dir: Vector3) -> void:
	var look_dir := input_dir
	if is_dashing:
		look_dir = _dash_direction
	elif is_attacking:
		look_dir = _attack_dir
	if look_dir.length() > 0.1:
		var target_yaw := atan2(-look_dir.x, -look_dir.z)
		body.rotation.y = lerp_angle(body.rotation.y, target_yaw, 1.0 - exp(-turn_speed * delta))


func _update_camera(delta: float) -> void:
	var target_fov := _base_fov + (dash_fov_kick if is_dashing else 0.0)
	camera.fov = lerpf(camera.fov, target_fov, 1.0 - exp(-12.0 * delta))
	_shake = maxf(_shake - delta * 2.5, 0.0)
	var s := _shake * _shake * shake_strength
	var cr := Rng.cosmetic()
	camera.h_offset = cr.randf_range(-1.0, 1.0) * s
	camera.v_offset = cr.randf_range(-1.0, 1.0) * s


func add_shake(amount: float) -> void:
	_shake = minf(_shake + amount, 1.0)


## Arrêt sur image LOCAL (ADR-0005) : fige l'affichage du héros, de la caméra et des cibles touchées ;
## la simulation n'est jamais ralentie.
func _hit_stop(duration_ms: int, extra_nodes: Array = []) -> void:
	var nodes: Array = [body, camera]
	nodes.append_array(extra_nodes)
	Feedback.hitstop(duration_ms, nodes)


func _flash(color: Color) -> void:
	if not _model_mats.is_empty():
		Toon.flash(self, _model_mats, color)
		return
	if _body_mat == null:
		return
	_body_mat.emission_enabled = true
	_body_mat.emission = color
	_body_mat.emission_energy_multiplier = 3.0
	create_tween().tween_property(_body_mat, "emission_energy_multiplier", 0.0, 0.25)


func _squash(amount: Vector3) -> void:
	body.scale = amount
	var tween := create_tween()
	tween.tween_property(body, "scale", Vector3.ONE, 0.25) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


# --- Touches ------------------------------------------------------------------
# Touches "physiques" : W/A/S/D en QWERTY = Z/Q/S/D en AZERTY, automatiquement.

func _setup_input_map() -> void:
	# L'InputMap est possédée par l'autoload Settings (ADR-0010) ; repli si absent (tests unitaires).
	var settings := get_node_or_null("/root/Settings")
	if settings != null:
		settings.apply_input()
		return
	_add_key_action("move_forward", KEY_W)
	_add_key_action("move_back", KEY_S)
	_add_key_action("move_left", KEY_A)
	_add_key_action("move_right", KEY_D)
	_add_key_action("jump", KEY_SPACE)
	_add_key_action("dash", KEY_SHIFT)
	_add_mouse_action("attack", MOUSE_BUTTON_LEFT)
	_add_mouse_action("skill", MOUSE_BUTTON_RIGHT)
	_add_key_action("ultimate", KEY_E)


func _add_key_action(action: StringName, physical_key: Key) -> void:
	if InputMap.has_action(action):
		return
	InputMap.add_action(action)
	var ev := InputEventKey.new()
	ev.physical_keycode = physical_key
	InputMap.action_add_event(action, ev)


func _add_mouse_action(action: StringName, button: MouseButton) -> void:
	if InputMap.has_action(action):
		return
	InputMap.add_action(action)
	var ev := InputEventMouseButton.new()
	ev.button_index = button
	InputMap.action_add_event(action, ev)


# --- Fiche du héros ---------------------------------------------------------------

func _load_hero() -> void:
	hero = GameData.get_domain("hero_%s" % hero_id)
	if hero.is_empty():
		return
	var st: Dictionary = hero.get("stats", {})
	max_health = float(st.get("max_health", max_health))
	move_speed = float(st.get("move_speed", move_speed))
	dash_cooldown = float(st.get("dash_cooldown", dash_cooldown))
	var atk: Dictionary = hero.get("attack", {})
	if atk.has("combo_damage"):
		combo_damage.assign(atk["combo_damage"])
	if atk.has("combo_knockback"):
		combo_knockback.assign(atk["combo_knockback"])
	attack_range = float(atk.get("range", attack_range))
	attack_half_angle_deg = float(atk.get("half_angle_deg", attack_half_angle_deg))
	attack_duration = float(atk.get("duration", attack_duration))
	combo_window = float(atk.get("combo_window", combo_window))
	_attack_phases = atk.get("phases", AttackRunner.DEFAULT_PHASES)
	_dash_attack_cfg.merge(hero.get("dash_attack", {}), true)
	_plunge_cfg.merge(hero.get("plunge", {}), true)
	_finisher_phases = atk.get("finisher_phases", AttackRunner.DEFAULT_FINISHER_PHASES)
	_attack_runner.combo_window_ticks = int(atk.get("combo_window_ticks", roundi(combo_window * 60.0)))
	attack_move_factor = float(atk.get("move_factor", attack_move_factor))
	var sk: Dictionary = hero.get("skill", {})
	skill_cooldown = float(sk.get("cooldown", skill_cooldown))
	skill_catch_refund = float(sk.get("catch_refund", skill_catch_refund))
	skill_damage = float(sk.get("damage", skill_damage))
	skill_range = float(sk.get("range", skill_range))


# --- Passif : Rouille mordante ---------------------------------------------------------

func _rust_label(enemy: Node3D, create: bool) -> Label3D:
	var label := enemy.get_node_or_null("RustMarks") as Label3D
	if label == null and create:
		label = RustMarksScript.new()
		label.name = "RustMarks"
		label.set("duration", float(hero.get("passive", {}).get("mark_duration", 4.0)))
		var bar := enemy.get_node_or_null("HealthBar3D") as Node3D
		label.position = Vector3(0.0, (bar.position.y if bar else 2.0) - 0.35, 0.0)
		enemy.add_child(label)
	return label


func _add_rust(enemy: Node3D) -> void:
	# Marques de rouille : uniquement sur de vrais ennemis (pas le mannequin du hub)
	if not is_instance_valid(enemy) or not enemy.is_in_group("enemy") or enemy.get("is_dead") == true:
		return
	var label := _rust_label(enemy, true)
	label.call("add_mark", int(hero.get("passive", {}).get("max_marks", 3)))


## Appelé par la lame quand elle touche : arrache les marques et renvoie les dégâts bonus.
func rust_rip(enemy: Node3D, reduce_cooldown: bool) -> float:
	var label := _rust_label(enemy, false)
	if label == null:
		return 0.0
	var marks := int(label.call("take_all"))
	if marks <= 0:
		return 0.0
	var p: Dictionary = hero.get("passive", {})
	if reduce_cooldown:
		_skill_cooldown_left = maxf(_skill_cooldown_left - float(p.get("cooldown_cut_per_mark", 0.3)) * marks, 0.0)
	Fx.ring(get_parent(), enemy.global_position + Vector3(0, 0.1, 0), 0.6 + 0.3 * marks, Color(1.0, 0.55, 0.15, 0.9), 0.2)
	if marks >= int(p.get("max_marks", 3)):
		# Éclat de ferraille autour de l'ennemi
		var radius := float(p.get("burst_radius", 2.0))
		var burst := float(p.get("burst_damage", 10.0))
		for other in HitQuery.disc(get_world_3d(), enemy.global_position, radius, HitQuery.LAYER_ENEMY, [self, enemy]):
			Combat.hit(other, burst, enemy.global_position, 4.0, _hero_opts({"area": true, "tag": "rust_burst"}))
		Fx.ring(get_parent(), enemy.global_position, radius, Color(1.0, 0.7, 0.2, 0.95))
		add_shake(0.3)
		add_ult_charge(float(hero.get("ultimate", {}).get("gain_burst", 5.0)))
	return float(p.get("rip_damage_per_mark", 8.0)) * marks * stat("skill_damage_mult")


## La lame (ou l'ultime) a touché un ennemi
func on_blade_hit(from_ult: bool) -> void:
	if not from_ult:
		add_ult_charge(float(hero.get("ultimate", {}).get("gain_hit", 1.0)))


# --- Ultime : Tempête de ferraille ----------------------------------------------------------

func ult_max() -> float:
	return float(hero.get("ultimate", {}).get("charge_max", 100.0))


func add_ult_charge(amount: float) -> void:
	var before := ult_charge
	ult_charge = minf(ult_charge + amount, ult_max())
	if ult_charge != before:
		ultimate_changed.emit(ult_charge, ult_max())
		if ult_charge >= ult_max() and before < ult_max():
			_flash(Color(1.0, 0.6, 0.15))


func _use_ultimate() -> void:
	if _dead or _stagger_ticks > 0 or _ult_windup_left >= 0.0 or ult_charge < ult_max():
		return
	var u: Dictionary = hero.get("ultimate", {})
	ult_charge = 0.0
	ultimate_changed.emit(ult_charge, ult_max())
	_ult_windup_left = float(u.get("windup", 0.3))
	_cancel_attack()
	Audio.play("ultimate", global_position)
	velocity.y = 5.0
	_squash(Vector3(0.8, 1.3, 0.8))
	_flash(HERO_ENERGY)
	# Montée en charge : les fissures turquoise s'embrasent, colonne d'énergie autour du héros
	Fx.ring(get_parent(), global_position, 1.6, Color(HERO_ENERGY, 0.9), float(u.get("windup", 0.3)))


func _release_ultimate() -> void:
	var u: Dictionary = hero.get("ultimate", {})
	_hurt_ticks = maxi(_hurt_ticks, _sec_to_ticks(float(u.get("invulnerability", 0.5)) - float(u.get("windup", 0.3))))
	var count := int(u.get("blades", 8))
	for i in count:
		var dir := Vector3.FORWARD.rotated(Vector3.UP, TAU * float(i) / float(count))
		var blade := BoomerangScript.new() as Node3D
		blade.set("thrower", self)
		blade.set("direction", dir)
		blade.set("damage", float(u.get("damage", 18.0)) * stat("skill_damage_mult"))
		blade.set("max_distance", float(u.get("distance", 9.0)))
		blade.set("knockback", float(u.get("knockback", 5.0)))
		blade.set("from_ult", true)
		get_parent().add_child(blade)
		blade.global_position = global_position + Vector3(0.0, 1.1, 0.0) + dir * 0.8
	Fx.ring(get_parent(), global_position, 4.0, Color(HERO_ENERGY, 0.95))
	Fx.ring(get_parent(), global_position, 7.0, Color(1.0, 0.55, 0.2, 0.6), 0.45)   # onde de rouille arrachée
	add_shake(0.6)
	_hit_stop(Feedback.ms("ultimate"))
	ultimate_used.emit()


func get_ultimate_ratio() -> float:
	return ult_charge / ult_max()


# --- Réapparition (solo) ------------------------------------------------------------------

func respawn(at: Vector3, invulnerability: float) -> void:
	_dead = false
	global_position = at
	velocity = Vector3.ZERO
	health = max_health
	_dash_cooldown_left = 0.0
	_skill_cooldown_left = 0.0
	_stagger_ticks = 0
	_hurt_ticks = _sec_to_ticks(invulnerability)
	body.scale = Vector3.ONE
	body.visible = true
	health_changed.emit(health, max_health)
	Fx.ring(get_parent(), global_position, 3.0, Color(0.6, 0.9, 1.0, 0.9))
	respawned.emit()


# --- Suspension -------------------------------------------------------------------------------------

func save_state() -> Dictionary:
	return {"health": health, "level": level, "xp": xp, "items": picked_items, "ult": ult_charge,
		"skill_cd": _skill_cooldown_left, "last_breath_used": _last_breath_used}


## Rejoue les objets dans l'ordre (les stats se recalculent), puis remet niveau, XP, PV et jauge.
func load_state(state: Dictionary) -> void:
	for item: Dictionary in state.get("items", []):
		add_item(item)
	level = int(state.get("level", 1))
	for l in range(2, level + 1):
		_apply_level_bonus(l)
	xp = int(state.get("xp", 0))
	health = clampf(float(state.get("health", max_health)), 1.0, max_health)
	ult_charge = float(state.get("ult", 0.0))
	_last_breath_used = bool(state.get("last_breath_used", false))
	health_changed.emit(health, max_health)
	xp_changed.emit(xp, xp_needed(), level)
	ultimate_changed.emit(ult_charge, ult_max())
