extends "res://src/gameplay/enemies/enemy_base.gd"
## « Bastion » : tank à bouclier (GDD IA ennemie).
## Avance lentement face au héros ; son bouclier frontal réduit fortement les coups venant de face.
## Il lève le bouclier puis frappe en cône ; après le coup, il est vulnérable 1 s (bouclier baissé).
## Contre : le contourner, frapper pendant sa récupération, la lame boomerang au retour (dans le dos).

enum State { ADVANCE, WINDUP, SLAM, RECOVER }

var trigger_range := 2.6
var windup_base := 0.8
var slam_range := 2.2
var slam_half_angle := 45.0
var slam_knockback := 14.0
var recover_time := 1.0
var shield_half_angle := 60.0
var shield_reduction := 0.8

var state := State.ADVANCE
var _state_time := 0.0
var _windup := 0.8
var _shield: MeshInstance3D


func _setup() -> void:
	trigger_range = float(data.get("trigger_range", 2.6)) * _visual_scale
	windup_base = float(data.get("windup", 0.8))
	slam_range = float(data.get("slam_range", 2.2)) * _visual_scale
	slam_half_angle = float(data.get("slam_half_angle", 45.0))
	slam_knockback = float(data.get("slam_knockback", 14.0))
	recover_time = float(data.get("recover", 1.0))
	shield_half_angle = float(data.get("shield_half_angle", 60.0))
	shield_reduction = float(data.get("shield_reduction", 0.8))
	_shield = get_node_or_null("Body/Shield") as MeshInstance3D


func _think(delta: float) -> Vector3:
	_state_time += delta
	var to_player := player_offset()
	var dist := to_player.length()
	match state:
		State.ADVANCE:
			if not has_target():
				return Vector3.ZERO
			face(to_player, delta)
			if dist < trigger_range:
				_windup = prep_time(windup_base)
				Audio.play("telegraph", global_position)
				_enter(State.WINDUP)
				return Vector3.ZERO
			return to_player / maxf(dist, 0.01) * move_speed
		State.WINDUP:
			face(to_player, delta * 0.5)
			var t := clampf(_state_time / _windup, 0.0, 1.0)
			set_glow(t * 4.0)
			if _shield:
				_shield.position.y = 1.0 + 0.5 * t
			if _state_time >= _windup:
				_slam()
				_enter(State.SLAM)
		State.SLAM:
			if _state_time >= 0.15:
				_enter(State.RECOVER)
		State.RECOVER:
			if _shield:
				_shield.position.y = 0.45  # bouclier baissé : vulnérable
			if _state_time >= recover_time:
				_enter(State.ADVANCE)
	return Vector3.ZERO


func _slam() -> void:
	var fwd := forward()
	fwd.y = 0.0
	fwd = fwd.normalized()
	for node in get_tree().get_nodes_in_group("player"):
		var hero := node as Node3D
		var to := hero.global_position - global_position
		to.y = 0.0
		if to.length() > slam_range + 0.5:
			continue
		if to.length() > 0.5 and rad_to_deg(fwd.angle_to(to.normalized())) > slam_half_angle:
			continue
		hero.call("take_hit", damage, global_position, slam_knockback)
	Fx.ring(get_parent(), global_position + fwd * slam_range * 0.6, slam_range * 0.6, Color(1.0, 0.25, 0.15, 0.8))
	Audio.play("hit", global_position)
	on_attack_performed(global_position + fwd * 1.5)


func _enter(new_state: State) -> void:
	state = new_state
	_state_time = 0.0
	if new_state != State.WINDUP:
		set_glow(0.0)
	if _shield and new_state == State.ADVANCE:
		_shield.position.y = 1.0


## F4 — Bouclier : un coup de face (angle ≤ 60°), hors zone, est réduit de 80 % ; pas pendant la récupération.
func _modify_incoming(amount: float, from: Vector3, area: bool) -> float:
	if area or state == State.RECOVER:
		return amount
	var to_source := from - global_position
	to_source.y = 0.0
	if to_source.length() < 0.05:
		return amount
	var fwd := forward()
	fwd.y = 0.0
	if rad_to_deg(fwd.normalized().angle_to(to_source.normalized())) <= shield_half_angle:
		Fx.ring(get_parent(), global_position + fwd.normalized() * 0.9 + Vector3(0, 1.0, 0), 0.5, Color(0.7, 0.8, 1.0, 0.8), 0.15)
		Audio.play("shield_block", global_position)
		return amount * (1.0 - shield_reduction)
	return amount
