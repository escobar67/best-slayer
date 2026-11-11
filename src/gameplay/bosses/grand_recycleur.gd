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
var _cone_warning: MeshInstance3D

@onready var _jaw: MeshInstance3D = $Body/Jaw
@onready var _arm_left: MeshInstance3D = $Body/ArmL
@onready var _arm_right: MeshInstance3D = $Body/ArmR
@onready var _jaw_rest_height := _jaw.position.y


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
		"sweep", "bite":
			_show_cone_warning(_cone_dimensions(attack_id))
		"conveyor":
			_make_bands()
		"laser":
			_laser_angle = atan2(-forward().x, -forward().z)
			_make_laser(Color(1.0, 0.2, 0.1, 0.35))


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	if _attack in ["sweep", "bite"]:
		face(to_player, delta)
		_place_cone_warning()
	match _attack:
		"bite":
			_jaw.position.y = _jaw_rest_height - 0.55 * t
		"sweep":
			_arm_left.rotation.y = t * 0.65
			_arm_right.rotation.y = -t * 0.65
	body.scale = Vector3.ONE * (1.0 + 0.06 * t)


func _on_release(attack_id: String) -> bool:
	_clear_cone_warning()
	var fwd := forward()
	fwd.y = 0.0
	fwd = fwd.normalized()
	match attack_id:
		"sweep":
			_arm_left.rotation.y = -0.4
			_arm_right.rotation.y = 0.4
			_cone_hit(_cone_dimensions(attack_id), fwd)
			Audio.play("boss_slam", global_position)
			add_shake_to_heroes(0.5)
		"bite":
			_jaw.position.y = _jaw_rest_height + 0.38
			_cone_hit(_cone_dimensions(attack_id), fwd)
			Audio.play("hit", global_position)
		"reject":
			var director := get_parent()
			var n := int(_attack_cfg.get("count", 3))
			for i in n:
				var a := TAU * float(i) / float(n) + _state_time
				var pos := global_position + Vector3(cos(a), 0.0, sin(a)) * 5.0
				if director.has_method("spawn_boss_add"):
					director.call("spawn_boss_add", "petard", pos)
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
	if state != State.WINDUP:
		_jaw.position.y = move_toward(_jaw.position.y, _jaw_rest_height, delta * 2.0)
		_arm_left.rotation.y = move_toward(_arm_left.rotation.y, 0.0, delta * 3.0)
		_arm_right.rotation.y = move_toward(_arm_right.rotation.y, 0.0, delta * 3.0)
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
			var limit := _grinder_inner_edge()
			for hero_node in get_tree().get_nodes_in_group("player"):
				var hero := hero_node as Node3D
				if absf(hero.global_position.x) > limit or absf(hero.global_position.z) > limit:
					Combat.hit(hero, float(boss.get("edge_damage_per_s", 10.0)) * 0.5, Vector3.ZERO, 0.0,
							enemy_opts({"type": "feu", "soft": true, "area": true, "tag": "grinder"}))
	# Renforts (phase 3)
	if phase >= 3:
		_adds_left -= delta
		if _adds_left <= 0.0:
			_adds_left = float(boss.get("adds_interval", 10.0))
			var director := get_parent()
			for i in int(boss.get("adds_count", 2)):
				var pos := global_position + Vector3(6.0 if i == 0 else -6.0, 0.0, 3.0)
				if director.has_method("spawn_boss_add"):
					director.call("spawn_boss_add", "rouillard", pos)


func _on_phase_changed(new_phase: int) -> void:
	if new_phase == 2:
		_make_edges()


func _cleanup_effects() -> void:
	_clear_cone_warning()
	_clear_bands()
	_clear_laser()
	_pull_left = -1.0
	body.scale = Vector3.ONE
	_jaw.position.y = _jaw_rest_height
	_arm_left.rotation.y = 0.0
	_arm_right.rotation.y = 0.0


func _on_death(_killed_by_hero: bool) -> void:
	for edge in _edges:
		if is_instance_valid(edge):
			(edge as Node).queue_free()
	_edges.clear()


# --- Outils ---------------------------------------------------------------------------------------------

func _cone_dimensions(attack_id: String) -> Vector2:
	if attack_id == "bite":
		return Vector2(float(_attack_cfg.get("range", 4.5)) + 1.0, float(_attack_cfg.get("half_angle", 35)))
	return Vector2(float(_attack_cfg.get("radius", 6.5)) + 1.0, float(_attack_cfg.get("half_angle", 90)))


func _cone_hit(dimensions: Vector2, fwd: Vector3) -> void:
	for hero in HitQuery.wedge(get_world_3d(), global_position, fwd, dimensions.x, dimensions.y, HitQuery.LAYER_HERO, [self]):
		Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 30.0))), global_position,
				float(_attack_cfg.get("knockback", 10.0)), enemy_opts({"tag": "cone"}))
	var radius := dimensions.x - 1.0
	Fx.ring(get_parent(), global_position + fwd * radius * 0.5, radius * 0.6, Color(1.0, 0.3, 0.15, 0.8))
	on_attack_performed(global_position + fwd * 2.0)


func _show_cone_warning(dimensions: Vector2) -> void:
	_clear_cone_warning()
	var shape := HitQuery.wedge_shape(dimensions.x, minf(dimensions.y, 89.0), 2.6)
	var points := shape.points
	var floor_count := points.size() / 2
	var fan := ImmediateMesh.new()
	fan.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in range(1, floor_count - 1):
		fan.surface_add_vertex(points[0])
		fan.surface_add_vertex(points[i])
		fan.surface_add_vertex(points[i + 1])
	fan.surface_end()
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.albedo_color = Color(1.0, 0.2, 0.1, 0.35)
	_cone_warning = MeshInstance3D.new()
	_cone_warning.mesh = fan
	_cone_warning.material_override = mat
	_cone_warning.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_cone_warning)
	_place_cone_warning()


func _place_cone_warning() -> void:
	if is_instance_valid(_cone_warning):
		var direction := forward()
		var basis := Basis.looking_at(Vector3(direction.x, 0.0, direction.z), Vector3.UP)
		_cone_warning.global_transform = Transform3D(basis, Vector3(global_position.x, 0.05, global_position.z))


func _clear_cone_warning() -> void:
	if is_instance_valid(_cone_warning):
		_cone_warning.hide()
		_cone_warning.queue_free()
	_cone_warning = null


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
	var half_w := float(_attack_cfg.get("width", 0.9)) * 0.5 + 0.4
	var length := float(_attack_cfg.get("length", 15.0))
	for hero_node in get_tree().get_nodes_in_group("player"):
		var id := hero_node.get_instance_id()
		_laser_hit_left[id] = maxf(float(_laser_hit_left.get(id, 0.0)) - delta, 0.0)
	for hero in HitQuery.box(get_world_3d(), global_position, dir, length, half_w, HitQuery.LAYER_HERO, [self]):
		var id := hero.get_instance_id()
		if float(_laser_hit_left.get(id, 0.0)) > 0.0 or hero.global_position.y >= float(_attack_cfg.get("jump_height", 0.6)):
			continue
		if Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 15.0))), global_position, 6.0, enemy_opts({"tag": "laser"})) > 0:
			_laser_hit_left[id] = float(_attack_cfg.get("hit_interval", 0.5))


func _clear_laser() -> void:
	if is_instance_valid(_laser):
		_laser.queue_free()
	_laser = null


## Bandes rouges le long des murs : la zone des broyeurs (phase 2+)
func _make_edges() -> void:
	var margin := float(boss.get("edge_margin", 4.0))
	var center := _grinder_inner_edge() + margin * 0.5
	var span := arena_edge * 2.0
	for side in [[Vector3(0, 0.05, center), Vector3(span, 0.03, margin)],
			[Vector3(0, 0.05, -center), Vector3(span, 0.03, margin)],
			[Vector3(center, 0.05, 0), Vector3(margin, 0.03, span)],
			[Vector3(-center, 0.05, 0), Vector3(margin, 0.03, span)]]:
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


func _grinder_inner_edge() -> float:
	return arena_edge - float(boss.get("edge_margin", 4.0))
