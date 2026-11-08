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

signal dashed
signal jumped
signal landed
signal attacked(combo_step: int)
signal skill_used
signal health_changed(current: float, maximum: float)
signal xp_changed(xp: int, needed: int, level: int)
signal leveled_up(level: int)
signal item_added(item: Dictionary)
signal died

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
## Statistiques modifiées par les objets
var stats := {
	"damage_mult": 1.0,
	"attack_speed_mult": 1.0,
	"move_speed_mult": 1.0,
	"dash_cooldown_mult": 1.0,
	"skill_cooldown_mult": 1.0,
	"skill_damage_mult": 1.0,
	"crit_chance": 0.0,
	"armor": 0.0,
	"pickup_radius_add": 0.0,
}
var is_dashing := false
var is_attacking := false

var _progression: Dictionary
var _dead := false
var _hurt_left := 0.0
var _stagger_left := 0.0
var _dash_time_left := 0.0
var _dash_cooldown_left := 0.0
var _dash_direction := Vector3.FORWARD
var _attack_time_left := 0.0
var _attack_dir := Vector3.FORWARD
var _attack_buffered := false
var _combo_step := -1
var _combo_window_left := 0.0
var _base_fov := 75.0
var _was_on_floor := true
var _shake := 0.0
var _body_mat: StandardMaterial3D
var _slash_pivot: Node3D
var _slash: MeshInstance3D
var _slash_tween: Tween
var _skill_cooldown_left := 0.0
var _boomerangs: Array[Node3D] = []
var _hits_for_chain := 0
var _last_breath_used := false


func _ready() -> void:
	add_to_group("player")
	_setup_input_map()
	_progression = GameData.get_domain("progression")
	health = max_health
	spring_arm.add_excluded_object(get_rid())
	spring_arm.rotation.x = deg_to_rad(start_pitch_deg)
	_base_fov = camera.fov
	_body_mat = ($Body/Mesh as MeshInstance3D).get_surface_override_material(0) as StandardMaterial3D
	_build_slash()
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func is_invulnerable() -> bool:
	return is_dashing or _hurt_left > 0.0 or _dead


func stat(key: String) -> float:
	return float(stats.get(key, 0.0))


func special_count(special: String) -> int:
	return int(specials.get(special, 0))


func _unhandled_input(event: InputEvent) -> void:
	var motion := event as InputEventMouseMotion
	if motion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		pivot.rotation.y -= motion.relative.x * mouse_sensitivity
		spring_arm.rotation.x = clampf(
			spring_arm.rotation.x - motion.relative.y * mouse_sensitivity,
			deg_to_rad(pitch_min_deg), deg_to_rad(pitch_max_deg))
	elif event.is_action_pressed("ui_cancel"):
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	elif event is InputEventMouseButton and event.is_pressed() \
			and Input.mouse_mode != Input.MOUSE_MODE_CAPTURED:
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED  # le clic sert juste à reprendre la souris
	elif event.is_action_pressed("attack"):
		_request_attack()
	elif event.is_action_pressed("skill"):
		_use_skill()


func _physics_process(delta: float) -> void:
	if _dead:
		velocity.x = move_toward(velocity.x, 0.0, 20.0 * delta)
		velocity.z = move_toward(velocity.z, 0.0, 20.0 * delta)
		velocity.y -= gravity * gravity_multiplier * delta
		move_and_slide()
		_update_camera(delta)
		return

	_dash_cooldown_left = maxf(_dash_cooldown_left - delta, 0.0)
	_hurt_left = maxf(_hurt_left - delta, 0.0)
	_stagger_left = maxf(_stagger_left - delta, 0.0)
	_combo_window_left = maxf(_combo_window_left - delta, 0.0)
	_skill_cooldown_left = maxf(_skill_cooldown_left - delta, 0.0)
	var input_dir := _get_move_direction()

	if is_dashing:
		_process_dash(delta)
	else:
		_process_attack(delta)
		_process_movement(delta, input_dir)
		if Input.is_action_just_pressed("dash") and _dash_cooldown_left <= 0.0 and _stagger_left <= 0.0:
			_cancel_attack()  # dash-cancel : on garde le combo en cours (technique avancée)
			_start_dash(input_dir)

	move_and_slide()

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
	var input := Input.get_vector("move_left", "move_right", "move_forward", "move_back")
	return HeroMovement.camera_relative_direction(input, pivot.rotation.y)


func _process_movement(delta: float, input_dir: Vector3) -> void:
	if not is_on_floor():
		velocity.y -= gravity * gravity_multiplier * delta
	elif Input.is_action_just_pressed("jump") and _stagger_left <= 0.0:
		velocity.y = jump_velocity
		_squash(Vector3(0.85, 1.2, 0.85))
		jumped.emit()

	var speed := move_speed * stat("move_speed_mult") * (attack_move_factor if is_attacking else 1.0)
	var target := input_dir * speed
	var accel := acceleration if is_on_floor() else acceleration * air_control
	if _stagger_left > 0.0:
		target = Vector3.ZERO
		accel *= 0.25
	var horizontal := Vector3(velocity.x, 0.0, velocity.z).move_toward(target, accel * delta)
	velocity.x = horizontal.x
	velocity.z = horizontal.z


# --- Dash ---------------------------------------------------------------------

func _dash_cooldown_total() -> float:
	return dash_cooldown * maxf(stat("dash_cooldown_mult"), 0.3)


func _start_dash(input_dir: Vector3) -> void:
	_dash_direction = input_dir if input_dir.length() > 0.1 else -body.global_basis.z
	_dash_direction.y = 0.0
	_dash_direction = _dash_direction.normalized()
	is_dashing = true
	_dash_time_left = dash_duration
	_dash_cooldown_left = _dash_cooldown_total()
	_squash(Vector3(1.25, 0.8, 1.25))
	# Objet « Dague Phase » : écho qui frappe au point de départ
	var echo := special_count("dash_echo")
	if echo > 0:
		var radius := ItemDB.special_param("dash_echo", "radius", 2.8)
		var dmg := ItemDB.special_param("dash_echo", "damage", 10.0) * echo * stat("damage_mult")
		_damage_area(global_position, radius, dmg, 4.0)
		Fx.ring(get_parent(), global_position, radius, Color(0.6, 0.8, 1.0, 0.9))
	dashed.emit()


func _process_dash(delta: float) -> void:
	_dash_time_left -= delta
	velocity = _dash_direction * dash_speed
	if _dash_time_left <= 0.0:
		is_dashing = false
		velocity = _dash_direction * move_speed * stat("move_speed_mult")


# --- Attaque ------------------------------------------------------------------

func _request_attack() -> void:
	if _dead or _stagger_left > 0.0:
		return
	if is_attacking or is_dashing:
		_attack_buffered = true  # le clic est gardé en mémoire : l'enchaînement reste fluide
		return
	_start_attack()


func _start_attack() -> void:
	_attack_buffered = false
	if _combo_window_left > 0.0:
		_combo_step = (_combo_step + 1) % combo_damage.size()
	else:
		_combo_step = 0
	_combo_window_left = 0.0
	is_attacking = true
	var finisher := _is_finisher()
	_attack_time_left = _attack_duration_now() * (1.4 if finisher else 1.0)
	# On frappe là où regarde la caméra
	_attack_dir = Vector3.FORWARD.rotated(Vector3.UP, pivot.rotation.y)
	body.rotation.y = pivot.rotation.y
	velocity += _attack_dir * (5.0 if finisher else 2.5)  # petit pas en avant
	_play_slash()
	_deal_attack_hits()
	attacked.emit(_combo_step)


func _attack_duration_now() -> float:
	return attack_duration / maxf(stat("attack_speed_mult"), 0.3)


func _process_attack(delta: float) -> void:
	if not is_attacking:
		if _attack_buffered:
			_start_attack()
		return
	_attack_time_left -= delta
	if _attack_time_left <= 0.0:
		is_attacking = false
		_combo_window_left = 0.0 if _is_finisher() else combo_window
		if _attack_buffered:
			_start_attack()


func _cancel_attack() -> void:
	if is_attacking and not _is_finisher():
		_combo_window_left = combo_window
	is_attacking = false
	_attack_buffered = false
	if _slash_tween and _slash_tween.is_valid():
		_slash_tween.kill()
	_slash_pivot.visible = false


func _is_finisher() -> bool:
	return _combo_step == combo_damage.size() - 1


func _deal_attack_hits() -> void:
	var finisher := _is_finisher()
	var hit_count := 0
	var any_crit := false
	for node in get_tree().get_nodes_in_group("enemy"):
		var enemy := node as Node3D
		if enemy == null:
			continue
		var to := enemy.global_position - global_position
		to.y = 0.0
		var dist := to.length()
		if dist > attack_range:
			continue
		if dist > 0.4 and rad_to_deg(_attack_dir.angle_to(to / dist)) > attack_half_angle_deg:
			continue
		var crit := randf() < stat("crit_chance")
		any_crit = any_crit or crit
		var dmg := combo_damage[_combo_step] * stat("damage_mult") * (2.0 if crit else 1.0)
		enemy.call("take_hit", dmg, global_position, combo_knockback[_combo_step], crit)
		hit_count += 1
	# Renvoyer les orbes ennemis d'un coup d'épée
	var orb_count := 0
	for node in get_tree().get_nodes_in_group("enemy_projectile"):
		var orb := node as Node3D
		var to_orb := orb.global_position - global_position
		to_orb.y = 0.0
		var orb_dist := to_orb.length()
		if orb_dist > attack_range + 0.5:
			continue
		if orb_dist > 0.4 and rad_to_deg(_attack_dir.angle_to(to_orb / orb_dist)) > attack_half_angle_deg + 15.0:
			continue
		orb.call("reflect", _attack_dir)
		orb_count += 1
	# Objet « Finisher Explosif »
	var blast := special_count("finisher_blast")
	if finisher and blast > 0:
		var center := global_position + _attack_dir * 1.5
		var radius := ItemDB.special_param("finisher_blast", "radius", 3.5)
		var dmg := ItemDB.special_param("finisher_blast", "damage", 22.0) * blast * stat("damage_mult")
		hit_count += _damage_area(center, radius, dmg, 8.0)
		Fx.ring(get_parent(), center, radius, Color(1.0, 0.55, 0.15, 0.9))
		add_shake(0.4)
	# Objet « Gant de Surcharge »
	if hit_count > 0 and special_count("overcharge_chain") > 0:
		_hits_for_chain += hit_count
		if _hits_for_chain >= int(ItemDB.special_param("overcharge_chain", "hits_needed", 5.0)):
			_hits_for_chain = 0
			_trigger_chain()
	if hit_count + orb_count > 0:
		_hit_stop(0.09 if finisher or any_crit else 0.045)
		add_shake(0.5 if finisher else 0.25)


## Inflige des dégâts à tous les ennemis dans un rayon. Renvoie le nombre touchés.
func _damage_area(center: Vector3, radius: float, dmg: float, knockback: float) -> int:
	var count := 0
	for node in get_tree().get_nodes_in_group("enemy"):
		var enemy := node as Node3D
		var offset := enemy.global_position - center
		offset.y = 0.0
		if offset.length() <= radius:
			enemy.call("take_hit", dmg, center, knockback)
			count += 1
	return count


func _trigger_chain() -> void:
	var stacks := special_count("overcharge_chain")
	var max_range := ItemDB.special_param("overcharge_chain", "range", 9.0)
	var targets_count := int(ItemDB.special_param("overcharge_chain", "targets_base", 2.0)) + stacks
	var dmg := ItemDB.special_param("overcharge_chain", "damage", 15.0) * stat("damage_mult")
	var candidates: Array = get_tree().get_nodes_in_group("enemy").filter(
		func(e: Node3D) -> bool: return e.global_position.distance_to(global_position) <= max_range)
	candidates.sort_custom(func(a: Node3D, b: Node3D) -> bool:
		return a.global_position.distance_squared_to(global_position) < b.global_position.distance_squared_to(global_position))
	var from := global_position + Vector3(0.0, 1.2, 0.0)
	for i in mini(targets_count, candidates.size()):
		var enemy := candidates[i] as Node3D
		var to := enemy.global_position + Vector3(0.0, 0.9, 0.0)
		Fx.beam(get_parent(), from, to, Color(0.55, 0.85, 1.0))
		enemy.call("take_hit", dmg, global_position, 2.0)
		from = to


# --- Compétence : Lame boomerang ----------------------------------------------

func _skill_cooldown_total() -> float:
	return skill_cooldown * maxf(stat("skill_cooldown_mult"), 0.3)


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
	_squash(Vector3(1.15, 0.9, 1.15))
	skill_used.emit()


func _spawn_boomerang(dir: Vector3, primary: bool) -> void:
	var boomerang := BoomerangScript.new() as Node3D
	boomerang.set("thrower", self)
	boomerang.set("direction", dir)
	boomerang.set("damage", skill_damage * stat("skill_damage_mult") * stat("damage_mult"))
	boomerang.set("max_distance", skill_range)
	get_parent().add_child(boomerang)
	boomerang.global_position = global_position + Vector3(0.0, 1.1, 0.0) + dir * 0.8
	if primary:
		boomerang.connect("caught", _on_boomerang_caught)
	_boomerangs.append(boomerang)


func _has_boomerang_out() -> bool:
	for b in _boomerangs:
		if is_instance_valid(b):
			return true
	return false


func _on_boomerang_caught() -> void:
	_skill_cooldown_left *= 1.0 - skill_catch_refund
	_flash(Color(1.0, 0.7, 0.2))


func get_dash_cooldown_ratio() -> float:
	return _dash_cooldown_left / _dash_cooldown_total()


func get_skill_cooldown_ratio() -> float:
	if _has_boomerang_out():
		return 1.0
	return _skill_cooldown_left / _skill_cooldown_total()


# --- Dégâts reçus -------------------------------------------------------------

func take_hit(amount: float, from: Vector3, knockback := 8.0) -> void:
	if is_invulnerable():
		return
	var dmg := amount * (1.0 - clampf(stat("armor"), 0.0, 0.6))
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
	var dir := global_position - from
	dir.y = 0.0
	velocity = dir.normalized() * knockback + Vector3.UP * 3.0
	_hurt_left = hurt_iframes
	_stagger_left = 0.25
	_cancel_attack()
	_flash(Color(1.0, 0.15, 0.1))
	add_shake(0.7)
	_hit_stop(0.08)
	if health <= 0.0:
		_die()


func _die() -> void:
	_dead = true
	body.visible = true
	died.emit()
	create_tween().tween_property(body, "scale", Vector3(1.5, 0.1, 1.5), 0.3)


## Appelé par un ennemi au moment de sa mort
func on_enemy_killed(_enemy: Node3D) -> void:
	if _dead:
		return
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
	return int(_progression.get("xp_base", 4)) + int(_progression.get("xp_growth", 2)) * (level - 1)


func add_xp(amount: int) -> void:
	if _dead:
		return
	xp += amount
	while xp >= xp_needed():
		xp -= xp_needed()
		level += 1
		Fx.ring(get_parent(), global_position, 3.0, Color(0.4, 0.9, 1.0, 0.9))
		leveled_up.emit(level)
	xp_changed.emit(xp, xp_needed(), level)


func add_item(item: Dictionary) -> void:
	var id := str(item.get("id", ""))
	inventory[id] = int(inventory.get(id, 0)) + 1
	var item_stats: Dictionary = item.get("stats", {})
	for key: String in item_stats:
		var value := float(item_stats[key])
		if key == "max_health_add":
			_change_max_health(value)
		else:
			stats[key] = stat(key) + value
	var special := str(item.get("special", ""))
	if special != "":
		specials[special] = special_count(special) + 1
	_flash(Color(0.4, 0.9, 1.0))
	item_added.emit(item)


func _change_max_health(amount: float) -> void:
	max_health = maxf(max_health + amount, 10.0)
	health = clampf(health + maxf(amount, 0.0), 1.0, max_health)
	health_changed.emit(health, max_health)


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
	var side := 1.0 if _combo_step % 2 == 0 else -1.0
	var arc := deg_to_rad(attack_half_angle_deg)
	_slash.scale = Vector3(3.0, 3.0, 1.0) if _is_finisher() else Vector3.ONE
	_slash_pivot.rotation = Vector3(0.0, arc * side, 0.0)
	_slash_pivot.visible = true
	_slash_tween = create_tween()
	_slash_tween.tween_property(_slash_pivot, "rotation:y", -arc * side, _attack_duration_now() * 0.6) \
		.set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_OUT)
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
	camera.fov = lerpf(camera.fov, target_fov, 1.0 - exp(-12.0 * delta))
	_shake = maxf(_shake - delta * 2.5, 0.0)
	var s := _shake * _shake * shake_strength
	camera.h_offset = randf_range(-1.0, 1.0) * s
	camera.v_offset = randf_range(-1.0, 1.0) * s


func add_shake(amount: float) -> void:
	_shake = minf(_shake + amount, 1.0)


func _hit_stop(duration: float) -> void:
	# Micro-pause du jeu à l'impact : c'est ce qui rend un coup "lourd"
	Engine.time_scale = 0.05
	await get_tree().create_timer(duration, true, false, true).timeout
	Engine.time_scale = 1.0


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
	_add_key_action("move_forward", KEY_W)
	_add_key_action("move_back", KEY_S)
	_add_key_action("move_left", KEY_A)
	_add_key_action("move_right", KEY_D)
	_add_key_action("jump", KEY_SPACE)
	_add_key_action("dash", KEY_SHIFT)
	_add_mouse_action("attack", MOUSE_BUTTON_LEFT)
	_add_mouse_action("skill", MOUSE_BUTTON_RIGHT)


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
