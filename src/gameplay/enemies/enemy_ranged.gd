extends "res://src/gameplay/enemies/enemy_base.gd"
## « Cracheur » : ennemi à distance.
## Garde ses distances, s'illumine en vert, puis crache un orbe lent.
## Contre : se décaler, traverser l'orbe en dash, ou le RENVOYER d'un coup d'épée
## (il fait alors double dégâts aux ennemis).

const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")

enum State { POSITION, WINDUP, RECOVER }

@export var preferred_min_distance := 7.0
@export var preferred_max_distance := 12.0
@export var fire_interval := 2.4
@export var windup_time := 0.6
@export var projectile_speed := 11.0

var state := State.POSITION
var _state_time := 0.0
var _fire_cooldown := 1.5
var _strafe_sign := 1.0


func _setup() -> void:
	_strafe_sign = 1.0 if randf() < 0.5 else -1.0
	_fire_cooldown = randf_range(1.0, 2.0)


func _think(delta: float) -> Vector3:
	_state_time += delta
	var to_player := player_offset()
	var dist := to_player.length()
	face(to_player, delta)
	if dist < 0.1:
		return Vector3.ZERO
	var dir := to_player / dist
	match state:
		State.POSITION:
			_fire_cooldown -= delta
			if _fire_cooldown <= 0.0 and dist < preferred_max_distance + 4.0:
				_enter(State.WINDUP)
				return Vector3.ZERO
			if dist > preferred_max_distance:
				return dir * move_speed
			if dist < preferred_min_distance:
				return -dir * move_speed
			return dir.cross(Vector3.UP) * _strafe_sign * move_speed * 0.5
		State.WINDUP:
			var t := clampf(_state_time / windup_time, 0.0, 1.0)
			set_glow(t * 5.0)
			body.scale = Vector3.ONE * _visual_scale * (1.0 + 0.15 * t)
			if _state_time >= windup_time:
				_fire(dir)
				_enter(State.RECOVER)
		State.RECOVER:
			if _state_time >= 0.4:
				_fire_cooldown = fire_interval * randf_range(0.8, 1.2)
				if randf() < 0.3:
					_strafe_sign *= -1.0
				_enter(State.POSITION)
	return Vector3.ZERO


func _enter(new_state: State) -> void:
	state = new_state
	_state_time = 0.0
	if new_state != State.WINDUP:
		set_glow(0.0)
		body.scale = Vector3.ONE * _visual_scale


func _fire(dir: Vector3) -> void:
	var projectile := ProjectileScript.new() as Node3D
	projectile.set("direction", dir)
	projectile.set("speed", projectile_speed)
	projectile.set("damage", damage)
	get_parent().add_child(projectile)
	projectile.global_position = global_position + Vector3(0.0, 1.0 * _visual_scale, 0.0) + dir * 0.7
