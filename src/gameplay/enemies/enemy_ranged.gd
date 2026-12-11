extends "res://src/gameplay/enemies/enemy_base.gd"
## « Tireur » : ennemi à distance.
## Garde ses distances, s'illumine en vert, puis crache un orbe lent.
## Contre : se décaler, traverser l'orbe en dash, ou le RENVOYER d'un coup d'épée
## (il fait alors double dégâts aux ennemis).

const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")


var preferred_min_distance := 7.0
var preferred_max_distance := 12.0
var fire_interval := 2.4
var windup_base := 0.6
var windup_time := 0.6
var projectile_speed := 11.0
var windup_swell := 0.15

var _fire_cooldown := 1.5
var _strafe_sign := 1.0


var recover_time := 0.4
var los_reposition_after := 3.0
var _has_los := true
var _los_blocked_time := 0.0


func _setup() -> void:
	preferred_min_distance = float(data.get("min_distance", 7.0))
	preferred_max_distance = float(data.get("max_distance", 12.0))
	fire_interval = float(data.get("fire_interval", 2.4))
	windup_base = float(data.get("windup", 0.6))
	projectile_speed = float(data.get("projectile_speed", 11.0))
	recover_time = float(data.get("recover", 0.4))
	windup_swell = float(data.get("windup_swell", 0.15))
	los_reposition_after = float(data.get("los_reposition_after", 3.0))
	if not Rng.is_authority():
		return   # invité réseau (plan multijoueur E13a) : une réplique ne tire aucun hasard ; l'hôte décide
	var ai := Rng.stream("enemy_ai")
	_strafe_sign = 1.0 if ai.chance(0.5) else -1.0
	var first: Array = data.get("first_shot_delay", [1.0, 2.0])
	_fire_cooldown = ai.range_f(float(first[0]), float(first[1]))


func _think(delta: float) -> Vector3:
	var to_player := player_offset()
	var dist := to_player.length()
	face(to_player, delta)
	if dist < 0.1 or not has_target():
		return Vector3.ZERO
	var dir := to_player / dist
	match ai_phase:
		Phase.MOVE:
			_fire_cooldown -= delta
			var deciding := is_decision_tick()
			if deciding:
				_has_los = _has_line_of_sight()  # R5 : rayon à 20 Hz seulement
			_los_blocked_time = 0.0 if _has_los else _los_blocked_time + delta
			if _fire_cooldown <= 0.0 and dist < preferred_max_distance + 4.0 and deciding and _has_los:
				windup_time = prep_time(windup_base)
				Audio.play_telegraph(enemy_id, global_position)
				set_phase(Phase.WINDUP)
				return Vector3.ZERO
			if not _has_los:
				# Pas de ligne de vue : il contourne (orbite pleine vitesse), puis se rapproche franchement
				if _los_blocked_time >= los_reposition_after:
					return dir * move_speed
				return dir.cross(Vector3.UP) * _strafe_sign * move_speed
			if dist > preferred_max_distance:
				return dir * move_speed
			if dist < preferred_min_distance:
				return -dir * move_speed
			return dir.cross(Vector3.UP) * _strafe_sign * move_speed * 0.5
		Phase.WINDUP:
			var t := clampf(phase_time / windup_time, 0.0, 1.0)
			set_glow(t * 5.0)
			# Gonflement (enemies.json > tireur > windup_swell ; 0 depuis 2026-12-10 : fer rigide, la préparation se lit
			# à l'animation mécanique et à la lueur)
			body.scale = Vector3.ONE * _visual_scale * (1.0 + windup_swell * t)
			if phase_time >= windup_time:
				set_phase(Phase.ACTIVE)
				_fire(dir)
				on_attack_performed(global_position + dir * 2.0)
				set_phase(Phase.RECOVER)
		Phase.RECOVER:
			if phase_time >= recover_time:
				var jitter := float(data.get("fire_jitter", 0.2))
				_fire_cooldown = fire_interval * Rng.stream("enemy_ai").range_f(1.0 - jitter, 1.0 + jitter)
				if Rng.stream("enemy_ai").chance(float(data.get("strafe_flip_chance", 0.3))):
					_strafe_sign *= -1.0
				set_phase(Phase.MOVE)
	return Vector3.ZERO




func _fire(dir: Vector3) -> void:
	var projectile := ProjectileScript.new() as Node3D
	projectile.set("direction", dir)
	projectile.set("speed", projectile_speed)
	projectile.set("damage", damage * wave_damage_scale)
	projectile.set("damage_type", damage_type)
	projectile.set("lifetime", float(data.get("projectile_lifetime", 4.0)))
	projectile.set("reflect_speed_mult", float(data.get("reflect_speed_mult", 1.8)))
	projectile.set("reflect_damage_mult", float(data.get("reflect_damage_mult", 2.0)))
	get_parent().add_child(projectile)
	projectile.global_position = global_position + Vector3(0.0, 1.0 * _visual_scale, 0.0) + dir * 0.7
	# Coup de canon métallique (audio.json > enemy_shots ; 2026-12-10, « une petite machine de métal »)
	Audio.play_enemy_shot(enemy_id, projectile.global_position)


func _has_line_of_sight() -> bool:
	var from := global_position + Vector3(0.0, 1.0, 0.0)
	var to := _player.global_position + Vector3(0.0, 1.0, 0.0)
	var query := PhysicsRayQueryParameters3D.create(from, to, 1)
	return get_world_3d().direct_space_state.intersect_ray(query).is_empty()
