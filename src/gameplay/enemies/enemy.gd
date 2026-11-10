extends "res://src/gameplay/enemies/enemy_base.gd"
## « Rouillard » : ennemi de corps à corps (GDD IA ennemie, les 4 types).
## Déplacement : poursuit et s'arrête à `stop_distance`. Préparation : rougit et gonfle. Active : bond.
## Contre : esquiver au dash pendant le bond, ou l'interrompre au finisher pendant la préparation (sauf Élite) :
## l'interruption est commune à tous les types (enemy_base, R7).

var attack_trigger_range := 3.2
var windup_base := 0.55
var lunge_speed := 14.0
var lunge_time := 0.2
var recover_time := 0.7
var hit_radius := 1.3
var stop_distance := 1.2
var lunge_knockback := 9.0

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
	stop_distance = float(data.get("stop_distance", 1.2))
	lunge_knockback = float(data.get("knockback", 9.0))
	# Rouillard Élite (F3) : modificateurs propres au type, dans enemies.json → elite_mods
	windup_base *= elite_mod("windup_mult")
	attack_trigger_range *= elite_mod("trigger_range_mult")
	hit_radius *= elite_mod("hit_radius_mult")
	lunge_speed *= elite_mod("lunge_speed_mult")
	move_speed *= elite_mod("speed_mult")


func _think(delta: float) -> Vector3:
	var to_player := player_offset()
	var dist := to_player.length()
	var desired := Vector3.ZERO
	match ai_phase:
		Phase.MOVE:
			if not has_target():
				return Vector3.ZERO
			if dist > stop_distance * _visual_scale:
				desired = to_player / dist * move_speed
			face(to_player, delta)
			if dist < attack_trigger_range and is_decision_tick():
				_windup = prep_time(windup_base)
				Audio.play("telegraph", global_position)
				set_phase(Phase.WINDUP)
		Phase.WINDUP:
			face(to_player, delta)
			var t := clampf(phase_time / _windup, 0.0, 1.0)
			set_glow(t * 4.0)
			body.scale = Vector3.ONE * _visual_scale * (1.0 + 0.2 * t)
			if phase_time >= _windup:
				_lunge_dir = to_player / dist if dist > 0.1 else forward()
				_has_hit = false
				set_phase(Phase.ACTIVE)
		Phase.ACTIVE:
			desired = _lunge_dir * lunge_speed
			if not _has_hit and has_target():
				# Capsule balayée entre l'ancienne et la nouvelle position (ADR-0004) ; un seul coup par bond
				if sweep_heroes(prev_pos, global_position, maxf(hit_radius - 0.4, 0.3), damage, lunge_knockback) > 0:
					_has_hit = true
			if phase_time >= lunge_time:
				on_attack_performed(global_position)
				set_phase(Phase.RECOVER)
		Phase.RECOVER:
			if phase_time >= recover_time:
				set_phase(Phase.MOVE)
	return desired

