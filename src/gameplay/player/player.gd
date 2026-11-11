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
const HeroDash := preload("res://src/gameplay/player/hero_dash.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const LocalInputScript := preload("res://src/gameplay/player/local_input.gd")
const RustMarksScript := preload("res://src/gameplay/player/rust_marks.gd")
const Rng := preload("res://src/core/rng.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const StatFormulas := preload("res://src/gameplay/stats/stat_formulas.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")
const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")
const CombatMath := preload("res://src/gameplay/combat/combat_math.gd")

## Fiche du héros (GDD Héros & compétences) : assets/data/heroes/<id>.json
@export var hero_id := "fantassin"

## Télémétrie (GDD Contrôleur R9) : direction horizontale normalisée du dash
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

@export_group("Vie")
@export var max_health := 100.0
@export var hurt_iframes := 0.6

@export_group("Déplacement")
@export var move_speed := 7.0
@export var acceleration := 60.0
@export var air_control := 0.4
@export var jump_velocity := 8.0
@export var gravity_multiplier := 2.2
@export var turn_speed := 14.0

@export_group("Dash")
## Repli si hero_controller.json est absent ; la durée du dash est en ticks dans les données (dash.duration_ticks)
@export var dash_speed := 24.0
@export var dash_cooldown := 0.7
@export var dash_fov_kick := 12.0

@export_group("Attaque")
@export var combo_damage: Array[float] = [10.0, 10.0, 22.0]
@export var combo_knockback: Array[float] = [4.0, 4.0, 12.0]
@export var attack_range := 2.8
@export var attack_half_angle_deg := 70.0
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
## Coup du combo en cours : phases en ticks et balayage (GDD Combat R4, F3, F4 ; ADR-0004)
var attack_runner: RefCounted = AttackRunner.new()
## Orbes déjà renvoyés par le coup en cours
var _swing_orbs: RefCounted = HitRegistry.new()
## Phases de base [préparation, active, récupération] (ticks), mises à l'échelle par attack_speed
var _attack_phases: Array[int] = [3, 3, 8]
var _finisher_phases: Array[int] = [6, 4, 10]
var _combo_window_ticks := 24
var _close_range := 0.4
var _step_forward := 2.5
var _finisher_step_forward := 5.0
## Le retour (son, micro-pause, tremblement) d'un coup n'est joué qu'une fois, au premier tick qui touche
var _swing_feedback_done := false
var is_dashing := false
var is_attacking := false

var _progression: Dictionary
var _dead := false
var _hurt_left := 0.0
var _stagger_left := 0.0
## Dash en ticks (GDD Contrôleur F4) : durée, recharge, dash aérien unique
var dash := HeroDash.new()
var _dash_direction := Vector3.FORWARD
var _attack_dir := Vector3.FORWARD
var _attack_buffered := false
var _combo_step := -1
## Ticks restants de la fenêtre de combo (ouverte au début de la récupération, F3)
var _combo_window_left := 0
var _base_fov := 75.0
var _was_on_floor := true
## Coyote time (GDD Contrôleur F7) : ticks depuis la sortie du sol, saut déjà utilisé depuis le dernier contact
var _air_ticks := 0
var _jump_spent := false
var _coyote_ticks := HeroMovement.COYOTE_TICKS
var _speed_mult_min := HeroMovement.SPEED_MULT_MIN
var _speed_mult_max := HeroMovement.SPEED_MULT_MAX
var _stagger_accel_factor := 0.25
var _fov_lerp_k := 20.0
var _dash_cfg := {}
## Entrées (ADR-0010) : la simulation ne lit que des InputFrame. `local_input` n'existe que pour le héros local ;
## un serveur ou un test pousse des paquets par `push_input_frame`.
var local_input: Node
var _input_queue: Array = []
var _frame: RefCounted = InputFrame.make(0)
var _tick := 0
## Mémoire d'entrée (GDD F7) en ticks : un saut ou un dash pressé un peu trop tôt n'est pas perdu
var _input_buffer_ticks := 7
var _jump_buffer := 0
var _dash_buffer := 0
var _shake := 0.0
var _body_mat: StandardMaterial3D
var _slash_pivot: Node3D
var _slash: MeshInstance3D
var _slash_tween: Tween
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
	process_physics_priority = -10  # GDD Contrôleur : le héros est traité avant les zones de coup ennemies
	_setup_input_map()
	local_input = LocalInputScript.new()
	local_input.name = "LocalInput"
	add_child(local_input)
	shake_strength = 0.35 * float(_setting_gameplay("screen_shake", 1.0))
	_progression = GameData.get_domain("progression")
	_load_controller()
	_load_hero()
	_build_stat_block()
	health = max_health
	spring_arm.add_excluded_object(get_rid())
	spring_arm.rotation.x = deg_to_rad(start_pitch_deg)
	_base_fov = camera.fov
	_body_mat = ($Body/Mesh as MeshInstance3D).get_surface_override_material(0) as StandardMaterial3D
	_build_slash()
	local_input.call("capture_mouse")


## Hub : aucun dégât subi (GDD Menus & hub R2)
var hub_mode := false


func is_invulnerable() -> bool:
	return hub_mode or is_dashing or _hurt_left > 0.0 or _dead or _ult_windup_left >= 0.0


func stat(key: String) -> float:
	return stat_block.get_stat(StringName(key))


func _build_stat_block() -> void:
	var st: Dictionary = hero.get("stats", {})
	stat_block = StatCatalog.create_block({"max_health": max_health, "armor": float(st.get("armor", 0.0))})
	stat_block.stat_changed.connect(_on_stat_changed)


## F5 (Stats) : les PV actuels suivent le changement de PV max ; un changement de stat ne tue jamais.
func _on_stat_changed(stat_name: StringName, old_value: float, new_value: float) -> void:
	if stat_name == &"dash_cooldown_mult":
		dash.rescale_cooldown(new_value)  # GDD Contrôleur : restant ajusté proportionnellement
		return
	if stat_name != &"max_health":
		return
	var r := StatFormulas.apply_max_health_change(health, old_value, new_value)
	health = float(r["current"])
	max_health = float(r["max"])
	health_changed.emit(health, max_health)


func special_count(special: String) -> int:
	return int(specials.get(special, 0))


## Pousse un paquet d'entrées (serveur, rejeu, test). Prioritaire sur `local_input` pour le tick suivant.
func push_input_frame(frame: RefCounted) -> void:
	_input_queue.append(frame)


## Paquet du tick : file injectée d'abord, sinon le héros local.
func _next_frame() -> RefCounted:
	if not _input_queue.is_empty():
		return _input_queue.pop_front()
	if local_input != null:
		return local_input.call("build_frame", _tick, pivot.rotation.y)
	return InputFrame.make(_tick, Vector2.ZERO, pivot.rotation.y)


## Applique les boutons du paquet : mémoire d'entrée pour saut et dash, actions de combat.
func _consume_frame_buttons(frame: RefCounted) -> void:
	if frame.jump:
		_jump_buffer = _input_buffer_ticks
	if frame.dash:
		_dash_buffer = _input_buffer_ticks
	if frame.attack:
		_request_attack()
	if frame.skill:
		_use_skill()
	if frame.ultimate:
		_use_ultimate()


## Appelé par LocalInput (souris) : rotation de la caméra, locale.
func rotate_camera(yaw_delta: float, pitch_delta: float) -> void:
	_rotate_camera(yaw_delta, pitch_delta)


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


## Caméra à la manette (stick droit).
func _gamepad_look(delta: float) -> void:
	if local_input == null:
		return
	var v: Vector2 = local_input.call("look_vector")
	if v.length_squared() < 0.0001:
		return
	var sens := float(_setting_gameplay("gamepad_sensitivity", 2.6))
	_rotate_camera(-v.x * sens * delta, -v.y * sens * delta)


func _physics_process(delta: float) -> void:
	_gamepad_look(delta)
	_tick += 1
	_frame = _next_frame()
	_jump_buffer = maxi(_jump_buffer - 1, 0)
	_dash_buffer = maxi(_dash_buffer - 1, 0)
	if _dead:
		velocity.x = move_toward(velocity.x, 0.0, 20.0 * delta)
		velocity.z = move_toward(velocity.z, 0.0, 20.0 * delta)
		velocity.y -= gravity * gravity_multiplier * delta
		move_and_slide()
		_update_camera(delta)
		return

	stat_block.tick()
	var dash_ended: bool = dash.tick()
	_hurt_left = maxf(_hurt_left - delta, 0.0)
	_stagger_left = maxf(_stagger_left - delta, 0.0)
	_combo_window_left = maxi(_combo_window_left - 1, 0)
	_skill_cooldown_left = maxf(_skill_cooldown_left - delta, 0.0)
	if _ult_windup_left >= 0.0:
		_ult_windup_left -= delta
		if _ult_windup_left < 0.0:
			_release_ultimate()
	_consume_frame_buttons(_frame)
	var input_dir := _get_move_direction()

	if dash_ended:
		_end_dash()
	if is_dashing:
		_process_dash()
	else:
		_process_attack(delta)
		_process_movement(delta, input_dir)
		if _dash_buffer > 0 and dash.can_start(is_on_floor(), _stagger_left > 0.0):
			_dash_buffer = 0
			_cancel_attack()  # dash-cancel : on garde le combo en cours (technique avancée)
			_start_dash(input_dir)

	move_and_slide()

	if is_on_floor():
		_air_ticks = 0
		_jump_spent = false
		dash.on_floor_contact()
	else:
		_air_ticks += 1
	if is_on_floor() and not _was_on_floor:
		_squash(Vector3(1.2, 0.8, 1.2))
		landed.emit()
	_was_on_floor = is_on_floor()

	# Clignotement pendant l'invulnérabilité après un coup reçu
	body.visible = _hurt_left <= 0.0 or int(_hurt_left * 20.0) % 2 == 0

	_update_body_rotation(delta, input_dir)
	_update_camera(delta)


# --- Déplacement --------------------------------------------------------------

func _get_move_direction() -> Vector3:
	return HeroMovement.camera_relative_direction(_frame.move, _frame.camera_yaw)


func _process_movement(delta: float, input_dir: Vector3) -> void:
	var grounded := is_on_floor()
	if not grounded:
		velocity.y -= gravity * gravity_multiplier * delta
	# F7 : saut au sol ou dans le coyote time (une seule fois par séquence en l'air)
	if _jump_buffer > 0 and _stagger_left <= 0.0 \
			and HeroMovement.can_jump(grounded, _air_ticks, _coyote_ticks, _jump_spent):
		velocity.y = jump_velocity
		_jump_spent = true
		_jump_buffer = 0
		_squash(Vector3(0.85, 1.2, 0.85))
		jumped.emit()

	var speed := HeroMovement.target_speed(move_speed, stat("move_speed_mult"),
			attack_move_factor if is_attacking else 1.0, _speed_mult_min, _speed_mult_max)
	var target := input_dir * speed
	var accel := acceleration if grounded else acceleration * air_control
	if _stagger_left > 0.0:
		target = Vector3.ZERO
		accel *= _stagger_accel_factor
	var horizontal := Vector3(velocity.x, 0.0, velocity.z).move_toward(target, accel * delta)
	velocity.x = horizontal.x
	velocity.z = horizontal.z


# --- Dash ---------------------------------------------------------------------

## F4 : démarre le dash (le tick de départ compte : 9 ticks à vitesse de dash en tout).
func _start_dash(input_dir: Vector3) -> void:
	var dir := input_dir if input_dir.length() > 0.1 else -body.global_basis.z
	if not dash.try_start(dir, is_on_floor(), _stagger_left > 0.0, stat("dash_cooldown_mult")):
		return
	_dash_direction = dash.direction
	is_dashing = true
	velocity = dash.dash_velocity()
	Audio.play("dash", global_position)
	_squash(Vector3(1.25, 0.8, 1.25))
	# Objet « Dague Phase » : écho qui frappe au point de départ
	var echo := special_count("dash_echo")
	if echo > 0:
		var radius := ItemDB.special_param("dash_echo", "radius", 2.8)
		_damage_area(global_position, radius, ItemDB.special_param("dash_echo", "damage", 10.0) * echo, 4.0, "dash_echo")
		Fx.ring(get_parent(), global_position, radius, Color(0.6, 0.8, 1.0, 0.9))
	dashed.emit(_dash_direction)


## Pendant le dash : vitesse fixe, horizontale, sans gravité ni contrôle.
func _process_dash() -> void:
	velocity = dash.dash_velocity()


## Fin du dash : la vitesse retombe à la vitesse de course dans la direction du dash (pas d'arrêt sec).
func _end_dash() -> void:
	is_dashing = false
	velocity = _dash_direction * HeroMovement.target_speed(move_speed, stat("move_speed_mult"), 1.0,
			_speed_mult_min, _speed_mult_max)


# --- Attaque (combo par phases : GDD Combat R4/R5, F3, F4) ----------------------

func _request_attack() -> void:
	if _dead or _stagger_left > 0.0:
		return
	# Préparation et phase active : le clic est mémorisé ; en récupération, le coup suivant part tout de suite.
	if is_dashing or attack_runner.phase == AttackRunner.Phase.WINDUP or attack_runner.phase == AttackRunner.Phase.ACTIVE:
		_attack_buffered = true
		return
	_start_attack()


func _start_attack() -> void:
	_attack_buffered = false
	if _combo_window_left > 0:
		_combo_step = (_combo_step + 1) % combo_damage.size()
	else:
		_combo_step = 0
	_combo_window_left = 0
	var finisher := _is_finisher()
	# Valeurs figées au début de l'attaque (GDD Combat R6) : durées mises à l'échelle par attack_speed
	var asp := stat("attack_speed_mult")
	var phases: Array[int] = []
	for t in (_finisher_phases if finisher else _attack_phases):
		phases.append(CombatMath.phase_ticks(t, asp))
	attack_runner.start(phases, attack_half_angle_deg * 2.0, _combo_step % 2 == 1)
	_swing_orbs.reset()
	_swing_feedback_done = false
	is_attacking = true
	# On frappe là où regarde la caméra
	_attack_dir = Vector3.FORWARD.rotated(Vector3.UP, pivot.rotation.y)
	body.rotation.y = pivot.rotation.y
	velocity += _attack_dir * (_finisher_step_forward if finisher else _step_forward)  # petit pas en avant
	_play_slash()
	attacked.emit(_combo_step)


## Durée totale du coup en cours (secondes), pour l'affichage.
func _attack_duration_now() -> float:
	return attack_runner.total_ticks() / 60.0


func _process_attack(_delta: float) -> void:
	if not attack_runner.is_busy():
		is_attacking = false
		if _attack_buffered:
			_start_attack()
		else:
			return
	var before: int = attack_runner.phase
	var ph: int = attack_runner.step()
	if ph == AttackRunner.Phase.ACTIVE:
		_deal_attack_hits()
	elif ph == AttackRunner.Phase.RECOVERY and before != AttackRunner.Phase.RECOVERY:
		# Début de la récupération : la fenêtre de combo s'ouvre (fermée après le finisher)
		_combo_window_left = 0 if _is_finisher() else _combo_window_ticks
		if _attack_buffered:
			_start_attack()
	elif ph == AttackRunner.Phase.IDLE:
		is_attacking = false
		if _attack_buffered:
			_start_attack()


func _cancel_attack() -> void:
	if attack_runner.is_busy() and not _is_finisher():
		_combo_window_left = _combo_window_ticks
	attack_runner.cancel()
	is_attacking = false
	_attack_buffered = false
	if _slash_tween and _slash_tween.is_valid():
		_slash_tween.kill()
	_slash_pivot.visible = false


func _is_finisher() -> bool:
	return _combo_step == combo_damage.size() - 1


## Un tick de la phase active : le secteur F4 de ce tick est interrogé (requête de forme), une touche par cible.
func _deal_attack_hits() -> void:
	var finisher := _is_finisher()
	var hit_count := 0
	var hit_bodies: Array = []
	var any_crit := false
	var world := get_world_3d()
	var sector: Vector2 = attack_runner.current_sector()
	var half := absf(sector.y - sector.x) * 0.5
	var sweep_dir := _attack_dir.rotated(Vector3.UP, deg_to_rad((sector.x + sector.y) * 0.5))
	var candidates: Array = HitQuery.wedge(world, global_position, sweep_dir, attack_range, half, HitQuery.LAYER_ENEMY, [self])
	if attack_runner.is_first_active_tick():
		# F4 : une cible collée au héros est touchée dès le premier tick actif
		candidates.append_array(HitQuery.wedge(world, global_position, _attack_dir, _close_range + 0.4,
				attack_half_angle_deg, HitQuery.LAYER_ENEMY, [self]))
	var registry: RefCounted = attack_runner.registry
	for node: Node3D in candidates:
		if not registry.try_register(node):
			continue
		var crit := Combat.roll_crit(stat("crit_chance"))
		any_crit = any_crit or crit
		var landed := Combat.hit(node, combo_damage[_combo_step], global_position, combo_knockback[_combo_step], _hero_opts({
				"is_crit": crit, "tag": "finisher" if finisher else "combo"}))
		if landed <= 0:
			continue
		_add_rust(node)
		var eb := node.get_node_or_null("Body")
		if eb:
			hit_bodies.append(eb)
		hit_count += 1
	# Renvoyer les orbes ennemis d'un coup d'épée (zones de détection « orbe » : calque 8)
	var orb_count := 0
	for area in HitQuery.wedge(world, global_position, sweep_dir, attack_range + 0.5, minf(half + 10.0, 89.0), HitQuery.LAYER_PROJECTILE, [self]):
		var orb := area.get_parent() as Node3D
		if orb != null and orb.is_in_group("enemy_projectile") and _swing_orbs.try_register(orb):
			orb.call("reflect", _attack_dir)
			orb_count += 1
	# Objet « Finisher Explosif »
	var blast := special_count("finisher_blast")
	if finisher and blast > 0 and attack_runner.is_first_active_tick():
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
	if orb_count > 0:
		Audio.play("reflect", global_position)
	if hit_count > 0 and not _swing_feedback_done:
		Audio.play("finisher" if finisher else "hit", global_position)
	if hit_count + orb_count > 0:
		# Micro-pause à chaque tick qui touche : Feedback prolonge au plus long (F9), sans cumul
		_hit_stop(Feedback.ms("heavy") if finisher or any_crit else Feedback.ms("hit"), hit_bodies)
		if not _swing_feedback_done:
			add_shake(0.5 if finisher else 0.25)
		_swing_feedback_done = true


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
	if _dead or _stagger_left > 0.0:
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
	_boomerangs.append(boomerang)


## Lecture seule pour le HUD (GDD HUD F2) : vrai tant qu'une lame lancée n'est pas revenue.
func is_skill_in_flight() -> bool:
	return _has_boomerang_out()


func _has_boomerang_out() -> bool:
	for b in _boomerangs:
		if is_instance_valid(b):
			return true
	return false


func _on_boomerang_caught() -> void:
	Audio.play("blade_catch", global_position)
	_skill_cooldown_left *= 1.0 - skill_catch_refund
	_flash(Color(1.0, 0.7, 0.2))


func get_dash_cooldown_ratio() -> float:
	return dash.cooldown_ratio()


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
		_hurt_left = ItemDB.special_param("last_breath", "invuln", 3.0)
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
	velocity = dir.normalized() * knockback * (1.0 - stat("knockback_resist")) + Vector3.UP * 3.0
	_hurt_left = hurt_iframes
	_stagger_left = 0.25
	_cancel_attack()
	_flash(Color(1.0, 0.15, 0.1))
	Audio.play("hurt", global_position)
	add_shake(0.7)
	_hit_stop(Feedback.ms("hurt"))
	if health <= 0.0:
		_die()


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


## Appelé par un ennemi au moment de sa mort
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
		dash.reduce_cooldown(cut)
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

func _build_slash() -> void:
	_slash_pivot = Node3D.new()
	body.add_child(_slash_pivot)
	_slash_pivot.position = Vector3(0.0, 1.0, 0.0)
	_slash = MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = Vector3(0.1, 0.05, attack_range)
	_slash.mesh = mesh
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(1.0, 0.92, 0.6)
	_slash.material_override = mat
	_slash.position = Vector3(0.0, 0.0, -attack_range * 0.5)
	_slash_pivot.add_child(_slash)
	_slash_pivot.visible = false


func _play_slash() -> void:
	if _slash_tween and _slash_tween.is_valid():
		_slash_tween.kill()
	# Le trait suit le balayage F4 : de droite à gauche (coup 2 inversé), pendant la phase active.
	var side := -1.0 if _combo_step % 2 == 0 else 1.0
	var arc := deg_to_rad(attack_half_angle_deg)
	var ph: Array[int] = attack_runner.phases
	_slash.scale = Vector3(3.0, 3.0, 1.0) if _is_finisher() else Vector3.ONE
	_slash_pivot.rotation = Vector3(0.0, arc * side, 0.0)
	_slash_pivot.visible = true
	_slash_tween = create_tween()
	_slash_tween.tween_interval(ph[0] / 60.0)
	_slash_tween.tween_property(_slash_pivot, "rotation:y", -arc * side, maxf(ph[1], 2) / 60.0) \
		.set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_OUT)
	_slash_tween.tween_interval(0.05)
	_slash_tween.tween_callback(func() -> void: _slash_pivot.visible = false)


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
	camera.fov = lerpf(camera.fov, target_fov, 1.0 - exp(-_fov_lerp_k * delta))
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


# --- Réglages communs du contrôleur (assets/data/hero_controller.json) -------------

func _load_controller() -> void:
	var c := GameData.get_domain("hero_controller")
	if c.is_empty():
		return
	var mv: Dictionary = c.get("movement", {})
	acceleration = float(mv.get("acceleration", acceleration))
	air_control = float(mv.get("air_control", air_control))
	turn_speed = float(mv.get("turn_speed", turn_speed))
	_speed_mult_min = float(mv.get("speed_mult_min", _speed_mult_min))
	_speed_mult_max = float(mv.get("speed_mult_max", _speed_mult_max))
	_stagger_accel_factor = float(mv.get("stagger_accel_factor", _stagger_accel_factor))
	_input_buffer_ticks = roundi(float((c.get("input", {}) as Dictionary).get("buffer_seconds", 0.12)) * 60.0)
	var jp: Dictionary = c.get("jump", {})
	jump_velocity = float(jp.get("velocity", jump_velocity))
	gravity_multiplier = float(jp.get("gravity_multiplier", gravity_multiplier))
	_coyote_ticks = int(jp.get("coyote_ticks", _coyote_ticks))
	var ds: Dictionary = c.get("dash", {})
	_dash_cfg = ds
	dash_speed = float(ds.get("speed", dash_speed))
	dash_fov_kick = float(ds.get("fov_kick_deg", dash_fov_kick))
	_fov_lerp_k = float(ds.get("fov_lerp_k", _fov_lerp_k))


# --- Fiche du héros ---------------------------------------------------------------

func _load_hero() -> void:
	hero = GameData.get_domain("hero_%s" % hero_id)
	if hero.is_empty():
		return
	var st: Dictionary = hero.get("stats", {})
	max_health = float(st.get("max_health", max_health))
	move_speed = float(st.get("move_speed", move_speed))
	dash_cooldown = float(st.get("dash_cooldown", dash_cooldown))
	dash.configure(_dash_cfg, dash_cooldown)
	var atk: Dictionary = hero.get("attack", {})
	if atk.has("combo_damage"):
		combo_damage.assign(atk["combo_damage"])
	if atk.has("combo_knockback"):
		combo_knockback.assign(atk["combo_knockback"])
	attack_range = float(atk.get("range", attack_range))
	attack_half_angle_deg = float(atk.get("half_angle_deg", attack_half_angle_deg))
	attack_move_factor = float(atk.get("move_factor", attack_move_factor))
	if atk.has("phases"):
		_attack_phases = _ticks_array(atk["phases"])
	if atk.has("finisher_phases"):
		_finisher_phases = _ticks_array(atk["finisher_phases"])
	_combo_window_ticks = int(atk.get("combo_window_ticks", _combo_window_ticks))
	_close_range = float(atk.get("close_range", _close_range))
	_step_forward = float(atk.get("step_forward", _step_forward))
	_finisher_step_forward = float(atk.get("finisher_step_forward", _finisher_step_forward))
	var sk: Dictionary = hero.get("skill", {})
	skill_cooldown = float(sk.get("cooldown", skill_cooldown))
	skill_catch_refund = float(sk.get("catch_refund", skill_catch_refund))
	skill_damage = float(sk.get("damage", skill_damage))
	skill_range = float(sk.get("range", skill_range))


## Tableau JSON (nombres flottants) → durées en ticks entiers.
static func _ticks_array(values: Array) -> Array[int]:
	var out: Array[int] = []
	for v: Variant in values:
		out.append(int(v))
	return out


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
	if not is_instance_valid(enemy) or bool(enemy.get("is_dead")):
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
	if _dead or _stagger_left > 0.0 or _ult_windup_left >= 0.0 or ult_charge < ult_max():
		return
	var u: Dictionary = hero.get("ultimate", {})
	ult_charge = 0.0
	ultimate_changed.emit(ult_charge, ult_max())
	_ult_windup_left = float(u.get("windup", 0.3))
	_cancel_attack()
	Audio.play("ultimate", global_position)
	velocity.y = 5.0
	_squash(Vector3(0.8, 1.3, 0.8))
	_flash(Color(1.0, 0.6, 0.15))


func _release_ultimate() -> void:
	var u: Dictionary = hero.get("ultimate", {})
	_hurt_left = maxf(_hurt_left, float(u.get("invulnerability", 0.5)) - float(u.get("windup", 0.3)))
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
	Fx.ring(get_parent(), global_position, 4.0, Color(1.0, 0.6, 0.15, 0.95))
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
	dash.reset()
	is_dashing = false
	_skill_cooldown_left = 0.0
	_stagger_left = 0.0
	_hurt_left = invulnerability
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
