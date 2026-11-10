extends "res://src/gameplay/enemies/enemy_base.gd"
## « Bastion » : tank à bouclier (GDD IA ennemie).
## Avance lentement face au héros ; son bouclier frontal réduit fortement les coups venant de face.
## Il lève le bouclier puis frappe en cône ; après le coup, il est vulnérable 1 s (bouclier baissé).
## Contre : le contourner, frapper pendant sa récupération, la lame boomerang au retour (dans le dos).

var trigger_range := 2.6
var windup_base := 0.8
var slam_range := 2.2
var slam_half_angle := 45.0
var slam_knockback := 14.0
var recover_time := 1.0
var shield_half_angle := 60.0
var shield_reduction := 0.8
## Durée de la phase Active (le coup de bouclier)
var slam_time := 0.15
## Hauteur du bouclier : levé, baissé (récupération, dos exposé), au repos
var _shield_rest_y := 1.0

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
	slam_time = float(data.get("slam_time", 0.15))
	_shield = get_node_or_null("Body/Shield") as MeshInstance3D
	if _shield:
		_shield_rest_y = _shield.position.y


func _think(delta: float) -> Vector3:
	var to_player := player_offset()
	var dist := to_player.length()
	match ai_phase:
		Phase.MOVE:
			if not has_target():
				return Vector3.ZERO
			face(to_player, delta)
			if dist < trigger_range and is_decision_tick():
				_windup = prep_time(windup_base)
				Audio.play("telegraph", global_position)
				set_phase(Phase.WINDUP)
				return Vector3.ZERO
			return to_player / maxf(dist, 0.01) * move_speed
		Phase.WINDUP:
			face(to_player, delta * 0.5)
			var t := clampf(phase_time / _windup, 0.0, 1.0)
			set_glow(t * 4.0)
			if _shield:
				_shield.position.y = _shield_rest_y + 0.5 * t
			if phase_time >= _windup:
				set_phase(Phase.ACTIVE)
				_slam()
		Phase.ACTIVE:
			if phase_time >= slam_time:
				set_phase(Phase.RECOVER)
		Phase.RECOVER:
			if phase_time >= recover_time:
				set_phase(Phase.MOVE)
	return Vector3.ZERO


func _slam() -> void:
	var fwd := forward()
	fwd.y = 0.0
	fwd = fwd.normalized()
	for hero in HitQuery.wedge(get_world_3d(), global_position, fwd, slam_range + 0.5, slam_half_angle, HitQuery.LAYER_HERO, [self]):
		Combat.hit(hero, damage, global_position, slam_knockback, enemy_opts())
	Fx.ring(get_parent(), global_position + fwd * slam_range * 0.6, slam_range * 0.6, Color(1.0, 0.25, 0.15, 0.8))
	Audio.play("hit", global_position)
	on_attack_performed(global_position + fwd * 1.5)


func _on_phase_entered(p: int) -> void:
	super._on_phase_entered(p)
	if _shield == null:
		return
	if p == Phase.RECOVER:
		_shield.position.y = 0.45  # bouclier baissé : dos et face exposés
	elif p == Phase.MOVE:
		_shield.position.y = _shield_rest_y


## F4 — Bouclier : un coup de face (angle ≤ 60°), hors zone, est réduit de 80 % ; pas pendant la récupération.
func incoming_multiplier(packet: RefCounted) -> float:
	if packet.area or ai_phase == Phase.RECOVER:
		return 1.0
	var to_source: Vector3 = packet.origin - global_position
	to_source.y = 0.0
	if to_source.length() < 0.05:
		return 1.0
	var fwd := forward()
	fwd.y = 0.0
	if rad_to_deg(fwd.normalized().angle_to(to_source.normalized())) <= shield_half_angle:
		Fx.ring(get_parent(), global_position + fwd.normalized() * 0.9 + Vector3(0, 1.0, 0), 0.5, Color(0.7, 0.8, 1.0, 0.8), 0.15)
		Audio.play("shield_block", global_position)
		return 1.0 - shield_reduction
	return 1.0
