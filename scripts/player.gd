extends CharacterBody3D
## Best Slayer — contrôleur du joueur (étape 1)
## Déplacement relatif à la caméra, saut, dash avec invulnérabilité, caméra 3e personne.
## Les valeurs @export sont réglables dans l'Inspecteur de Godot sans toucher au code.

signal dashed
signal jumped
signal landed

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

@export_group("Caméra")
@export var mouse_sensitivity := 0.0025
@export var start_pitch_deg := -15.0
@export var pitch_min_deg := -60.0
@export var pitch_max_deg := 35.0

@onready var body: Node3D = $Body
@onready var pivot: Node3D = $CameraPivot
@onready var spring_arm: SpringArm3D = $CameraPivot/SpringArm3D
@onready var camera: Camera3D = $CameraPivot/SpringArm3D/Camera3D

var gravity: float = ProjectSettings.get_setting("physics/3d/default_gravity")
var is_dashing := false
var is_invulnerable := false  # servira quand les ennemis frapperont

var _dash_time_left := 0.0
var _dash_cooldown_left := 0.0
var _dash_direction := Vector3.FORWARD
var _base_fov := 75.0
var _was_on_floor := true


func _ready() -> void:
	_setup_input_map()
	spring_arm.add_excluded_object(get_rid())
	spring_arm.rotation.x = deg_to_rad(start_pitch_deg)
	_base_fov = camera.fov
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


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
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _physics_process(delta: float) -> void:
	_dash_cooldown_left = maxf(_dash_cooldown_left - delta, 0.0)
	var input_dir := _get_move_direction()

	if is_dashing:
		_process_dash(delta)
	else:
		_process_movement(delta, input_dir)
		if Input.is_action_just_pressed("dash") and _dash_cooldown_left <= 0.0:
			_start_dash(input_dir)

	move_and_slide()

	if is_on_floor() and not _was_on_floor:
		_squash(Vector3(1.2, 0.8, 1.2))
		landed.emit()
	_was_on_floor = is_on_floor()

	_update_body_rotation(delta, input_dir)
	_update_camera_fov(delta)


# --- Déplacement --------------------------------------------------------------

func _get_move_direction() -> Vector3:
	var input := Input.get_vector("move_left", "move_right", "move_forward", "move_back")
	return Vector3(input.x, 0.0, input.y).rotated(Vector3.UP, pivot.rotation.y)


func _process_movement(delta: float, input_dir: Vector3) -> void:
	if not is_on_floor():
		velocity.y -= gravity * gravity_multiplier * delta
	elif Input.is_action_just_pressed("jump"):
		velocity.y = jump_velocity
		_squash(Vector3(0.85, 1.2, 0.85))
		jumped.emit()

	var target := input_dir * move_speed
	var accel := acceleration if is_on_floor() else acceleration * air_control
	var horizontal := Vector3(velocity.x, 0.0, velocity.z).move_toward(target, accel * delta)
	velocity.x = horizontal.x
	velocity.z = horizontal.z


# --- Dash ---------------------------------------------------------------------

func _start_dash(input_dir: Vector3) -> void:
	# Dash dans la direction des touches, sinon droit devant le personnage.
	_dash_direction = input_dir if input_dir.length() > 0.1 else -body.global_basis.z
	_dash_direction.y = 0.0
	_dash_direction = _dash_direction.normalized()
	is_dashing = true
	is_invulnerable = true
	_dash_time_left = dash_duration
	_dash_cooldown_left = dash_cooldown
	_squash(Vector3(1.25, 0.8, 1.25))
	dashed.emit()


func _process_dash(delta: float) -> void:
	_dash_time_left -= delta
	velocity = _dash_direction * dash_speed
	if _dash_time_left <= 0.0:
		is_dashing = false
		is_invulnerable = false
		velocity = _dash_direction * move_speed


# --- Feedback visuel ("juice") -------------------------------------------------

func _update_body_rotation(delta: float, input_dir: Vector3) -> void:
	var look_dir := _dash_direction if is_dashing else input_dir
	if look_dir.length() > 0.1:
		var target_yaw := atan2(-look_dir.x, -look_dir.z)
		body.rotation.y = lerp_angle(body.rotation.y, target_yaw, 1.0 - exp(-turn_speed * delta))


func _update_camera_fov(delta: float) -> void:
	var target_fov := _base_fov + (dash_fov_kick if is_dashing else 0.0)
	camera.fov = lerpf(camera.fov, target_fov, 1.0 - exp(-12.0 * delta))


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


func _add_key_action(action: StringName, physical_key: Key) -> void:
	if InputMap.has_action(action):
		return
	InputMap.add_action(action)
	var ev := InputEventKey.new()
	ev.physical_keycode = physical_key
	InputMap.action_add_event(action, ev)
