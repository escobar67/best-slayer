extends "res://src/gameplay/enemies/enemy_base.gd"
## « Rouillard » : ennemi de corps à corps.
## Il poursuit, PRÉVIENT avant de frapper (il rougit et gonfle), puis bondit.
## Contre : esquiver au dash, ou l'interrompre avec le 3e coup du combo (sauf Élite).

enum State { CHASE, WINDUP, LUNGE, RECOVER }

@export var attack_trigger_range := 3.2
@export var windup_time := 0.55
@export var lunge_speed := 14.0
@export var lunge_time := 0.2
@export var recover_time := 0.7
@export var hit_radius := 1.3

var state := State.CHASE
var _state_time := 0.0
var _lunge_dir := Vector3.FORWARD
var _has_hit := false


func _setup() -> void:
	if is_elite:
		windup_time *= 1.4
		attack_trigger_range *= 1.4
		hit_radius *= 1.6
		lunge_speed *= 1.1
		move_speed *= 0.85


func _think(delta: float) -> Vector3:
	_state_time += delta
	var to_player := player_offset()
	var dist := to_player.length()
	var desired := Vector3.ZERO
	match state:
		State.CHASE:
			if dist > 1.2 * _visual_scale:
				desired = to_player / dist * move_speed
			face(to_player, delta)
			if dist < attack_trigger_range and is_instance_valid(_player):
				_enter(State.WINDUP)
		State.WINDUP:
			face(to_player, delta)
			var t := clampf(_state_time / windup_time, 0.0, 1.0)
			set_glow(t * 4.0)
			body.scale = Vector3.ONE * _visual_scale * (1.0 + 0.2 * t)
			if _state_time >= windup_time:
				_lunge_dir = to_player / dist if dist > 0.1 else -body.global_basis.z
				_has_hit = false
				_enter(State.LUNGE)
		State.LUNGE:
			desired = _lunge_dir * lunge_speed
			if not _has_hit and dist < hit_radius:
				hit_player(damage, 9.0)
				_has_hit = true
			if _state_time >= lunge_time:
				_enter(State.RECOVER)
		State.RECOVER:
			if _state_time >= recover_time:
				_enter(State.CHASE)
	return desired


func _enter(new_state: State) -> void:
	state = new_state
	_state_time = 0.0
	if new_state != State.WINDUP:
		set_glow(0.0)
		body.scale = Vector3.ONE * _visual_scale


func _on_hit(knockback_force: float) -> void:
	# Un coup puissant (finisher) interrompt sa préparation : récompense la maîtrise
	if state == State.WINDUP and knockback_force >= 10.0 and not is_elite:
		_enter(State.RECOVER)
