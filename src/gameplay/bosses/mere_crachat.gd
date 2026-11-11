extends "res://src/gameplay/bosses/boss_base.gd"
## Boss « La Mère-Crachat » (GDD Boss scriptés) — cuve vivante qui crache de la faille, garde ses distances.
##  - Pluie d'orbes : cercles verts au sol, puis les orbes tombent dedans.
##  - Orbe géant : lent, lourd ; il faut le FRAPPER 3 FOIS (combo ou lame) pour le renvoyer → gros dégâts
##    et gros déséquilibre pour elle.
##  - Spirale : gerbe d'orbes qui tourne, avec des trous réguliers — dashe à travers.
## Phase 2 à 50 % : pluie plus dense, deux orbes géants d'affilée.

const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")

var _spiral_angle := 0.0
var _spiral_timer := 0.0
var _gap_index := 0
var _pending_orb := -1.0


func _idle_move(to_player: Vector3, dist: float) -> Vector3:
	var dir := to_player / maxf(dist, 0.01)
	if dist < float(boss.get("keep_min", 8.0)):
		return -dir * move_speed
	if dist > float(boss.get("keep_max", 14.0)):
		return dir * move_speed
	return dir.cross(Vector3.UP) * move_speed * 0.6


func _on_windup_start(attack_id: String) -> void:
	if attack_id == "rain" and has_target():
		var n := int(_attack_cfg.get("count_phase2" if phase >= 2 else "count", 6))
		var spread := float(_attack_cfg.get("spread", 6.0))
		var center := _player.global_position
		var rng := Rng.stream("boss")
		for i in n:
			var off := Vector3.ZERO
			if i > 0:
				var a := rng.range_f(0.0, TAU)
				off = Vector3(cos(a), 0.0, sin(a)) * rng.range_f(1.0, spread)
			var zone := HazardScript.new() as Node3D
			zone.set("radius", float(_attack_cfg.get("radius", 1.6)))
			zone.set("warn_time", _windup)
			zone.set("burst_damage", boss_damage(float(_attack_cfg.get("damage", 20.0))))
			zone.set("damage_type", "faille")
			zone.set("color", Color(0.45, 1.0, 0.35))
			get_parent().add_child(zone)
			var p := center + off
			zone.global_position = Vector3(p.x, 0.05, p.z)


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	face(to_player, delta)
	match _attack:
		"giant_orb":
			body.scale = Vector3.ONE * (1.0 + 0.25 * t)
		"spiral":
			body.rotation.y += delta * 10.0 * t


func _on_release(attack_id: String) -> bool:
	match attack_id:
		"giant_orb":
			_fire_giant()
			if phase >= 2:
				_pending_orb = _second_orb_windup()
				Audio.play("telegraph", global_position)
		"spiral":
			_spiral_timer = 0.0
			_gap_index = 0
			return true
	return false


func _active_tick(delta: float) -> Vector3:
	# Spirale
	_spiral_timer -= delta
	if _spiral_timer <= 0.0:
		_spiral_timer = float(_attack_cfg.get("interval", 0.12))
		var dirs := int(_attack_cfg.get("directions", 8))
		var gap := int(_attack_cfg.get("gap", 2))
		_spiral_angle += deg_to_rad(float(_attack_cfg.get("turn_deg", 11.0)))
		for i in dirs:
			# Des trous réguliers qui tournent : on peut passer
			if (i - _gap_index + dirs) % dirs < gap:
				continue
			var a := _spiral_angle + TAU * float(i) / float(dirs)
			_shoot(Vector3(cos(a), 0.0, sin(a)), float(_attack_cfg.get("speed", 9.0)),
				boss_damage(float(_attack_cfg.get("damage", 12.0))), 0.28, 1, 0.0, 3.0)
		_gap_index = (_gap_index + 1) % dirs
	body.rotation.y += delta * 6.0
	if _state_time >= float(_attack_cfg.get("duration", 1.6)):
		finish_active()
	return Vector3.ZERO


func _boss_tick(delta: float) -> void:
	if _pending_orb >= 0.0:
		_pending_orb -= delta
		if _pending_orb >= 0.0:
			var progress := 1.0 - _pending_orb / _second_orb_windup()
			body.scale = Vector3.ONE * (1.0 + 0.25 * progress)
		else:
			body.scale = Vector3.ONE
			_fire_giant()


func _second_orb_windup() -> float:
	return maxf(float(_attack_cfg.get("second_delay", 0.6)),
			float(GameData.get_domain("bosses").get("min_telegraph", 0.5)))


func _fire_giant() -> void:
	var giant: Dictionary = (boss.get("attacks", {}) as Dictionary).get("giant_orb", {})
	var dir := player_offset().normalized() if has_target() else forward()
	_shoot(dir, float(giant.get("speed", 7.0)), boss_damage(float(giant.get("damage", 40.0))),
		float(giant.get("size", 0.9)), int(giant.get("hits_to_reflect", 3)), float(giant.get("reflect_damage", 150.0)),
		float(giant.get("lifetime", 7.0)))
	Audio.play("explosion", global_position)
	add_shake_to_heroes(0.3)


func _shoot(dir: Vector3, speed: float, dmg: float, size: float, hits: int, reflect_dmg: float, life: float) -> void:
	var orb := ProjectileScript.new() as Node3D
	orb.set("direction", dir)
	orb.set("speed", speed)
	orb.set("damage", dmg)
	orb.set("damage_type", "faille")
	orb.set("size", size)
	orb.set("hits_to_reflect", hits)
	orb.set("reflect_damage", reflect_dmg)
	if hits > 1:
		orb.set("reflect_target", self)
	orb.set("lifetime", life)
	orb.set("knockback_on_player", 9.0 if size > 0.5 else 4.0)
	get_parent().add_child(orb)
	orb.global_position = global_position + Vector3(0.0, 1.6, 0.0) + dir * 2.4


func _cleanup_effects() -> void:
	_pending_orb = -1.0
	body.scale = Vector3.ONE
