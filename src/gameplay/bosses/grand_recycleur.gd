extends "res://src/gameplay/bosses/boss_base.gd"
## Boss final « Le Grand Recycleur » (GDD Boss scriptés) — machine-broyeuse, 3 phases (66 % / 33 %).
## Phase 1 : Balayage de bras (arc 180°, dos exposé après), Mâchoire (morsure frontale), Rejet (Pétards).
## Phase 2 : + Tapis roulants (bandes au sol qui poussent vers lui), Laser de tri (ligne qui tourne, à sauter),
##           et des broyeurs au bord de l'arène (rester au centre).
## Phase 3 : + Grand broyage (aspiration puis onde à sauter) et des Rouillards toutes les 10 s.

var _bands: Array = []
var _band_left := 0.0
var _laser: MeshInstance3D
var _laser_angle := 0.0
var _laser_hit_left := {}
var _pull_left := -1.0
var _edge_tick := 0.0
var _adds_left := 0.0
var _edges: Array = []


func _can_use(attack_id: String, dist: float) -> bool:
	match attack_id:
		"bite":
			return dist <= float((boss["attacks"] as Dictionary)["bite"].get("range", 4.5)) + 2.0
		"sweep":
			return dist <= float((boss["attacks"] as Dictionary)["sweep"].get("radius", 6.5)) + 2.0
	return true


func _idle_move(to_player: Vector3, dist: float) -> Vector3:
	if dist < 3.0:
		return Vector3.ZERO
	return to_player / maxf(dist, 0.01) * move_speed


func _on_windup_start(attack_id: String) -> void:
	match attack_id:
		"sweep":
			_ground_marker(float(_attack_cfg.get("radius", 6.5)), Color(1.0, 0.2, 0.1, 0.35), _windup)
		"conveyor":
			_make_bands()
		"laser":
			_laser_angle = atan2(-forward().x, -forward().z)
			_make_laser(Color(1.0, 0.2, 0.1, 0.35))


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	if _attack in ["sweep", "bite"]:
		face(to_player, delta)
	body.scale = Vector3.ONE * (1.0 + 0.06 * t)


func _on_release(attack_id: String) -> bool:
	var fwd := forward()
	fwd.y = 0.0
	fwd = fwd.normalized()
	match attack_id:
		"sweep":
			_cone_hit(float(_attack_cfg.get("radius", 6.5)), float(_attack_cfg.get("half_angle", 90)), fwd)
			Audio.play("boss_slam", global_position)
			add_shake_to_heroes(0.5)
		"bite":
			_cone_hit(float(_attack_cfg.get("range", 4.5)), float(_attack_cfg.get("half_angle", 35)), fwd)
			Audio.play("hit", global_position)
		"reject":
			var director := get_parent()
			var n := int(_attack_cfg.get("count", 3))
			for i in n:
				var a := TAU * float(i) / float(n) + _state_time
				var pos := global_position + Vector3(cos(a), 0.0, sin(a)) * 5.0
				if director.has_method("_spawn_with_marker"):
					director.call("_spawn_with_marker", {"type": "petard", "elite": false, "affix": ""}, director.call("_clamp_to_arena", pos))
		"conveyor":
			_band_left = float(_attack_cfg.get("duration", 3.0))
			for b: Dictionary in _bands:
				((b["node"] as MeshInstance3D).material_override as StandardMaterial3D).albedo_color = Color(1.0, 0.55, 0.1, 0.55)
		"laser":
			_laser_hit_left.clear()
			if is_instance_valid(_laser):
				(_laser.material_override as StandardMaterial3D).albedo_color = Color(1.0, 0.15, 0.1, 0.9)
			return true
		"crush":
			_pull_left = float(_attack_cfg.get("pull_time", 2.0))
			return true
	return false


func _active_tick(delta: float) -> Vector3:
	match _attack:
		"laser":
			_laser_angle += deg_to_rad(float(_attack_cfg.get("turn_deg_per_s", 100.0))) * delta
			_place_laser()
			_laser_damage(delta)
			if _state_time >= float(_attack_cfg.get("duration", 2.2)):
				_clear_laser()
				finish_active()
		"crush":
			_pull_left -= delta
			# Aspiration : les héros glissent vers lui
			for hero_node in get_tree().get_nodes_in_group("player"):
				var hero := hero_node as Node3D
				var to := global_position - hero.global_position
				to.y = 0.0
				if to.length() > 2.5:
					hero.global_position += to.normalized() * float(_attack_cfg.get("pull_speed", 3.0)) * delta
			body.rotation.y += delta * 4.0
			if _pull_left <= 0.0:
				Audio.play("boss_slam", global_position)
				add_shake_to_heroes(0.8)
				spawn_shockwave(2.5, float(_attack_cfg.get("ring_end", 14.0)), float(_attack_cfg.get("ring_time", 1.0)),
					1.2, boss_damage(float(_attack_cfg.get("damage", 35.0))), float(_attack_cfg.get("jump_height", 0.6)))
				finish_active()
		_:
			finish_active()
	return Vector3.ZERO


func _boss_tick(delta: float) -> void:
	# Tapis roulants
	if _band_left > 0.0:
		_band_left -= delta
		for b: Dictionary in _bands:
			for hero_node in get_tree().get_nodes_in_group("player"):
				var hero := hero_node as Node3D
				if _in_band(hero.global_position, b):
					var to := global_position - hero.global_position
					to.y = 0.0
					if to.length() > 2.0:
						hero.global_position += to.normalized() * float((boss["attacks"] as Dictionary)["conveyor"].get("push_speed", 5.0)) * delta
		if _band_left <= 0.0:
			_clear_bands()
	if state == State.INTRO or state == State.TRANSITION or is_dead:
		return
	# Broyeurs au bord (phase 2+)
	if phase >= 2:
		_edge_tick -= delta
		if _edge_tick <= 0.0:
			_edge_tick = 0.5
			var h := float(get_parent().get("cfg").get("arena_half_size", 27.0)) if get_parent().get("cfg") != null else 27.0
			var limit := h + 3.0 - float(boss.get("edge_margin", 4.0))
			for hero_node in get_tree().get_nodes_in_group("player"):
				var hero := hero_node as Node3D
				if absf(hero.global_position.x) > limit or absf(hero.global_position.z) > limit:
					hero.call("take_hit", float(boss.get("edge_damage_per_s", 10.0)) * 0.5, Vector3.ZERO, 0.0, true)
	# Renforts (phase 3)
	if phase >= 3:
		_adds_left -= delta
		if _adds_left <= 0.0:
			_adds_left = float(boss.get("adds_interval", 10.0))
			var director := get_parent()
			for i in int(boss.get("adds_count", 2)):
				var pos := global_position + Vector3(6.0 if i == 0 else -6.0, 0.0, 3.0)
				if director.has_method("_spawn_with_marker"):
					director.call("_spawn_with_marker", {"type": "rouillard", "elite": false, "affix": ""}, director.call("_clamp_to_arena", pos))


func _on_phase_changed(new_phase: int) -> void:
	if new_phase == 2:
		_make_edges()


func _cleanup_effects() -> void:
	_clear_bands()
	_clear_laser()
	_pull_left = -1.0
	body.scale = Vector3.ONE
	if is_dead:
		for e in _edges:
			if is_instance_valid(e):
				(e as Node).queue_free()
		_edges.clear()


# --- Outils ---------------------------------------------------------------------------------------------

func _cone_hit(radius: float, half_angle: float, fwd: Vector3) -> void:
	for hero_node in get_tree().get_nodes_in_group("player"):
		var hero := hero_node as Node3D
		var to := hero.global_position - global_position
		to.y = 0.0
		if to.length() > radius + 1.0:
			continue
		if to.length() > 1.0 and rad_to_deg(fwd.angle_to(to.normalized())) > half_angle:
			continue
		hero.call("take_hit", boss_damage(float(_attack_cfg.get("damage", 30.0))), global_position, float(_attack_cfg.get("knockback", 10.0)))
	Fx.ring(get_parent(), global_position + fwd * radius * 0.5, radius * 0.6, Color(1.0, 0.3, 0.15, 0.8))
	on_attack_performed(global_position + fwd * 2.0)


func _ground_marker(radius: float, color: Color, life: float) -> void:
	var m := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = radius
	cyl.bottom_radius = radius
	cyl.height = 0.03
	m.mesh = cyl
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_color = color
	m.material_override = mat
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	get_parent().add_child(m)
	m.global_position = Vector3(global_position.x, 0.05, global_position.z)
	get_tree().create_timer(life).timeout.connect(m.queue_free)


func _make_bands() -> void:
	_clear_bands()
	var c: Dictionary = (boss["attacks"] as Dictionary)["conveyor"]
	var n := int(c.get("bands", 3))
	var rng := Rng.stream("boss")
	for i in n:
		var angle := rng.range_f(0.0, TAU)
		var dir := Vector3(cos(angle), 0.0, sin(angle))
		var m := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(float(c.get("band_width", 3.0)), 0.03, float(c.get("band_length", 26.0)))
		m.mesh = box
		var mat := StandardMaterial3D.new()
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mat.albedo_color = Color(1.0, 0.55, 0.1, 0.25)
		m.material_override = mat
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		get_parent().add_child(m)
		var center := global_position + dir * float(c.get("band_length", 26.0)) * 0.5
		m.global_position = Vector3(center.x, 0.06, center.z)
		m.rotation.y = atan2(-dir.x, -dir.z)
		_bands.append({"node": m, "dir": dir, "half_w": float(c.get("band_width", 3.0)) * 0.5,
			"len": float(c.get("band_length", 26.0)), "origin": global_position})


func _in_band(p: Vector3, b: Dictionary) -> bool:
	var rel := p - (b["origin"] as Vector3)
	rel.y = 0.0
	var dir := b["dir"] as Vector3
	var along := rel.dot(dir)
	var across := (rel - dir * along).length()
	return along >= 0.0 and along <= float(b["len"]) and across <= float(b["half_w"])


func _clear_bands() -> void:
	for b: Dictionary in _bands:
		if is_instance_valid(b["node"]):
			(b["node"] as Node).queue_free()
	_bands.clear()
	_band_left = 0.0


func _make_laser(color: Color) -> void:
	_clear_laser()
	_laser = MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = Vector3(float(_attack_cfg.get("width", 0.9)), 0.4, float(_attack_cfg.get("length", 15.0)))
	_laser.mesh = box
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_color = color
	_laser.material_override = mat
	_laser.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	get_parent().add_child(_laser)
	_place_laser()


func _place_laser() -> void:
	if not is_instance_valid(_laser):
		return
	var dir := Vector3(-sin(_laser_angle), 0.0, -cos(_laser_angle))
	var len := float(_attack_cfg.get("length", 15.0))
	var c := global_position + dir * len * 0.5
	_laser.global_position = Vector3(c.x, 0.25, c.z)
	_laser.rotation.y = _laser_angle


func _laser_damage(delta: float) -> void:
	var dir := Vector3(-sin(_laser_angle), 0.0, -cos(_laser_angle))
	for hero_node in get_tree().get_nodes_in_group("player"):
		var hero := hero_node as Node3D
		var id := hero.get_instance_id()
		_laser_hit_left[id] = maxf(float(_laser_hit_left.get(id, 0.0)) - delta, 0.0)
		if float(_laser_hit_left[id]) > 0.0 or hero.global_position.y >= float(_attack_cfg.get("jump_height", 0.6)):
			continue
		var b := {"origin": global_position, "dir": dir, "half_w": float(_attack_cfg.get("width", 0.9)) * 0.5 + 0.4,
			"len": float(_attack_cfg.get("length", 15.0))}
		if _in_band(hero.global_position, b):
			_laser_hit_left[id] = float(_attack_cfg.get("hit_interval", 0.5))
			hero.call("take_hit", boss_damage(float(_attack_cfg.get("damage", 15.0))), global_position, 6.0)


func _clear_laser() -> void:
	if is_instance_valid(_laser):
		_laser.queue_free()
	_laser = null


## Bandes rouges le long des murs : la zone des broyeurs (phase 2+)
func _make_edges() -> void:
	var h := 27.0
	var margin := float(boss.get("edge_margin", 4.0))
	var inner := h + 3.0 - margin
	for side in [[Vector3(0, 0.05, inner + margin * 0.5), Vector3(60, 0.03, margin)],
			[Vector3(0, 0.05, -inner - margin * 0.5), Vector3(60, 0.03, margin)],
			[Vector3(inner + margin * 0.5, 0.05, 0), Vector3(margin, 0.03, 60)],
			[Vector3(-inner - margin * 0.5, 0.05, 0), Vector3(margin, 0.03, 60)]]:
		var m := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = side[1]
		m.mesh = box
		var mat := StandardMaterial3D.new()
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mat.albedo_color = Color(0.9, 0.1, 0.05, 0.4)
		m.material_override = mat
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		get_parent().add_child(m)
		m.global_position = side[0]
		_edges.append(m)
