extends "res://src/gameplay/enemies/enemy_base.gd"
## « Rouillard » : ennemi de corps à corps.
## Il poursuit, PRÉVIENT avant de frapper (il rougit et gonfle), puis bondit.
## Contre : esquiver au dash, ou l'interrompre avec le 3e coup du combo (sauf Élite).

enum State { CHASE, WINDUP, LUNGE, RECOVER }

var attack_trigger_range := 3.2
var windup_base := 0.55
var lunge_speed := 14.0
var lunge_time := 0.2
var recover_time := 0.7
var hit_radius := 1.3

var state := State.CHASE
var _state_time := 0.0
var _windup := 0.55
var _lunge_dir := Vector3.FORWARD
var _has_hit := false


func _setup() -> void:
	attack_trigger_range = float(data.get("attack_trigger_range", 3.2))
	windup_base = float(data.get("windup", 0.55))
	lunge_speed = float(data.get("lunge_speed", 14.0))
	lunge_time = float(data.get("lunge_time", 0.2))
	recover_time = float(data.get("recover", 0.7))
	hit_radius = float(data.get("hit_radius", 1.3))
	if is_elite:
		windup_base *= 1.4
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
			if not has_target():
				return Vector3.ZERO
			if dist > 1.2 * _visual_scale:
				desired = to_player / dist * move_speed
			face(to_player, delta)
			if dist < attack_trigger_range:
				_windup = prep_time(windup_base)
				Audio.play("telegraph", global_position)
				_enter(State.WINDUP)
		State.WINDUP:
			face(to_player, delta)
			var t := clampf(_state_time / _windup, 0.0, 1.0)
			set_glow(t * 4.0)
			body.scale = Vector3.ONE * _visual_scale * (1.0 + 0.2 * t)
			if _state_time >= _windup:
				_lunge_dir = to_player / dist if dist > 0.1 else forward()
				_has_hit = false
				_enter(State.LUNGE)
		State.LUNGE:
			desired = _lunge_dir * lunge_speed
			if not _has_hit and has_target():
				# Capsule balayée entre l'ancienne et la nouvelle position (ADR-0004)
				if sweep_heroes(prev_pos, global_position, maxf(hit_radius - 0.4, 0.3), damage, 9.0) > 0:
					_has_hit = true
			if _state_time >= lunge_time:
				on_attack_performed(global_position)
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


func _on_hit(effective_knockback: float) -> void:
	# Un coup puissant (finisher) interrompt sa préparation : récompense la maîtrise (Combat F7)
	if state == State.WINDUP and effective_knockback >= 10.0 and not is_elite:
		_enter(State.RECOVER)
