extends "res://src/gameplay/bosses/boss_base.gd"
## Boss « Le Contremaître » (GDD Boss scriptés) — chef de chantier rouillé, énorme marteau.
##  - Charge sur rail : ligne rouge au sol, puis il fonce ; s'il percute un mur, il est sonné.
##  - Coup de marteau : onde de choc en anneau qui s'étend — SAUTE par-dessus ou dashe au travers.
##  - Appel au turbin : fait venir des Rouillards.
## Phase 2 à 50 % : double onde, charge suivie d'un coup de marteau, plus de renforts.

var _charge_dir := Vector3.FORWARD
var _charge_hit := false
var _telegraph: MeshInstance3D
var _hammer: Node3D


func _boss_setup() -> void:
	_hammer = get_node_or_null("Body/Hammer") as Node3D


func _can_use(attack_id: String, dist: float) -> bool:
	return not (attack_id == "hammer" and dist > 9.0)


func _on_windup_start(attack_id: String) -> void:
	if attack_id == "charge" and has_target():
		_charge_dir = player_offset().normalized()
		_show_telegraph_line(_charge_dir)


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	match _attack:
		"hammer":
			face(to_player, delta)
			if _hammer:
				_hammer.rotation.x = lerpf(0.0, -2.2, t)
		"call":
			body.scale = Vector3.ONE * (1.0 + 0.08 * sin(_state_time * 30.0))


func _on_release(attack_id: String) -> bool:
	_clear_telegraph()
	match attack_id:
		"charge":
			_charge_hit = false
			return true
		"hammer":
			if _hammer:
				_hammer.rotation.x = 0.4
			Audio.play("boss_slam", global_position)
			_spawn_ring(0.0)
			if phase >= 2:
				_spawn_ring(0.5)
			add_shake_to_heroes(0.6)
			on_attack_performed(global_position + forward() * 2.0)
		"call":
			var n := int(_attack_cfg.get("adds_phase2" if phase >= 2 else "adds", 4))
			var director := get_parent()
			for i in n:
				var a := TAU * float(i) / float(n)
				var pos := global_position + Vector3(cos(a), 0.0, sin(a)) * 5.0
				if director.has_method("_spawn_with_marker"):
					director.call("_spawn_with_marker", {"type": "rouillard", "elite": false, "affix": ""}, director.call("_clamp_to_arena", pos))
	return false


## Charge sur rail
func _active_tick(_delta: float) -> Vector3:
	if not _charge_hit and has_target():
		if sweep_heroes(prev_pos, global_position, 1.6, boss_damage(float(_attack_cfg.get("damage", 30.0))),
				float(_attack_cfg.get("knockback", 14.0))) > 0:
			_charge_hit = true
	for i in get_slide_collision_count():
		var col := get_slide_collision(i)
		if col.get_collider() is StaticBody3D and absf(col.get_normal().y) < 0.5:
			# Percute un mur : sonné (fenêtre de punition)
			add_shake_to_heroes(0.5)
			Audio.play("boss_slam", global_position)
			finish_active(float(_attack_cfg.get("wall_stun", 1.0)) + 0.6)
			return Vector3.ZERO
	if _state_time >= float(_attack_cfg.get("duration", 1.2)):
		if phase >= 2 and has_target():
			_begin_attack("hammer")
		else:
			finish_active()
		return Vector3.ZERO
	body.rotation.y = atan2(-_charge_dir.x, -_charge_dir.z)
	return _charge_dir * float(_attack_cfg.get("speed", 16.0))


func _cleanup_effects() -> void:
	_clear_telegraph()


# --- Onde de choc du marteau ------------------------------------------------------------------------

func _spawn_ring(delay: float) -> void:
	var h: Dictionary = (boss.get("attacks", {}) as Dictionary).get("hammer", {})
	spawn_shockwave(float(h.get("ring_start", 2.0)), float(h.get("ring_end", 10.0)), float(h.get("ring_time", 0.8)),
		float(h.get("ring_width", 1.0)), boss_damage(float(h.get("damage", 25.0))), float(h.get("jump_height", 0.6)), delay)


# --- Télégraphe au sol de la charge -------------------------------------------------------------------

func _show_telegraph_line(dir: Vector3) -> void:
	_clear_telegraph()
	_telegraph = MeshInstance3D.new()
	var box := BoxMesh.new()
	var length := float(_attack_cfg.get("speed", 16.0)) * float(_attack_cfg.get("duration", 1.2))
	box.size = Vector3(2.0, 0.03, length)
	_telegraph.mesh = box
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_color = Color(1.0, 0.15, 0.1, 0.45)
	_telegraph.material_override = mat
	_telegraph.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	get_parent().add_child(_telegraph)
	_telegraph.global_position = Vector3(global_position.x, 0.05, global_position.z) + dir * length * 0.5
	_telegraph.rotation.y = atan2(-dir.x, -dir.z)


func _clear_telegraph() -> void:
	if is_instance_valid(_telegraph):
		_telegraph.queue_free()
	_telegraph = null
