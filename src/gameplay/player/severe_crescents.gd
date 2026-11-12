extends RefCounted
## Les fragments visibles suivent les mêmes trajectoires que les requêtes de collision.

const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")
const Fx := preload("res://src/core/fx.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const ULTIMATE_HIT := 3
const FINISHER_DAMAGE_PER_EXTRA := 8.0

enum Phase { ORBIT, OUTBOUND, PARKED, SPLIT, CHARGING, ULTIMATE, RETURNING, SLAM }

class Fragment:
	var mesh: Node3D
	var side: float
	var orbit_offset: float
	var phase := Phase.ORBIT
	var elapsed := 0.0
	var hold := 0.0
	var start := Vector3.ZERO
	var control := Vector3.ZERO
	var end := Vector3.ZERO
	var direction := Vector3.FORWARD
	var hits := HitRegistry.new()
	var trail_time := 0.0
	var trail_start := Vector3.ZERO

var _player: CharacterBody3D
var _body: Node3D
var _attack: Dictionary
var _clip_path: Callable
var _on_hit: Callable
var _on_split: Callable
var _fragments: Array[Fragment] = []
var _pieces: Array[Node]
var _split_hits := HitRegistry.new()
var _clock := 0.0
var _split_pending := false
var _cone: MeshInstance3D
var _cone_origin := Vector3.ZERO
var _cone_direction := Vector3.FORWARD
var _cone_config: Dictionary
var _cone_elapsed := 0.0
var _cone_hits := HitRegistry.new()
var _slam_time := 0.2


func setup(player: CharacterBody3D, model: Node3D, attack: Dictionary,
		clip_path: Callable, on_hit: Callable, on_split: Callable) -> void:
	_player = player
	_body = model
	_attack = attack
	_clip_path = clip_path
	_on_hit = on_hit
	_on_split = on_split
	var original := model.find_child("Croissant", true, false) as Node3D
	_pieces = original.find_children("Fragment*", "MeshInstance3D", false, false)
	set_extra_fragments(0)
	original.hide()


func set_extra_fragments(extra: int) -> void:
	var count := 2 + clampi(extra, 0, 2)
	if count != _fragments.size():
		reset()
	while _fragments.size() > count:
		var removed: Fragment = _fragments.pop_back()
		removed.mesh.queue_free()
	while _fragments.size() < count:
		var i := _fragments.size()
		var fragment := Fragment.new()
		fragment.side = -1.0 if i % 2 == 0 else 1.0
		fragment.orbit_offset = 0.0 if i < 2 else 1.0
		fragment.mesh = _pieces[i % 2].duplicate() as Node3D
		_player.add_child(fragment.mesh)
		fragment.mesh.top_level = true
		fragment.mesh.scale = Vector3.ONE * (1.65 if i < 2 else 1.25)
		fragment.mesh.global_position = _orbit_position(fragment)
		_fragments.append(fragment)


func finisher_bonus() -> float:
	return maxi(0, _fragments.size() - 2) * FINISHER_DAMAGE_PER_EXTRA


func next_step() -> int:
	if _split_pending:
		return -1
	for i in _fragments.size():
		var phase := _fragments[i].phase
		if phase == Phase.ORBIT:
			if i == 0 and not _fragments.all(func(f: Fragment) -> bool: return f.phase == Phase.ORBIT):
				return -1
			return mini(i, 1)
		if phase not in [Phase.OUTBOUND, Phase.PARKED]:
			return -1
	return 2


func attack_hint() -> String:
	var ready := _fragments.filter(func(f: Fragment) -> bool: return f.phase == Phase.ORBIT).size()
	match next_step():
		-1: return "Croissants en retour"
		2: return "Croissants déployés · Finisher prêt"
		_: return "Croissants à lancer  %d / %d" % [ready, _fragments.size()]


func reserve(duration: float) -> void:
	for fragment in _fragments:
		if fragment.phase in [Phase.OUTBOUND, Phase.PARKED]:
			fragment.hold = maxf(fragment.hold, duration + 0.10)


func cast(step: int, direction: Vector3) -> void:
	if step != next_step():
		return
	if step == 2:
		_split_pending = true
		return
	var fragment: Fragment = _fragments.filter(func(f: Fragment) -> bool: return f.phase == Phase.ORBIT)[0]
	var start := fragment.mesh.global_position
	var lateral := direction.cross(Vector3.UP) * fragment.side
	var aim_origin := _player.global_position + Vector3.UP * 1.05
	var finish := aim_origin + direction * float(_attack["range"]) + lateral * (0.55 + 0.45 * fragment.orbit_offset)
	_trajectory(fragment, Phase.OUTBOUND, start,
		aim_origin + direction * 2.0 + lateral * 3.05, finish)
	fragment.direction = direction
	fragment.hold = float(_attack["hold_time"])
	fragment.hits.reset()
	reserve(fragment.hold - 0.10)


## Attaque aérienne : les croissants disponibles (en orbite) piquent vers `ground` en `duration` secondes,
## puis reviennent. Purement visuel : les dégâts de l'onde sont appliqués par le kit.
func slam(ground: Vector3, duration: float) -> void:
	_slam_time = maxf(duration, 0.05)
	var right := _body.global_basis.x.normalized()
	for fragment in _fragments:
		if fragment.phase != Phase.ORBIT:
			continue
		var start := fragment.mesh.global_position
		var finish := ground + right * fragment.side * (0.55 + 0.35 * fragment.orbit_offset) + Vector3.UP * 0.12
		_trajectory(fragment, Phase.SLAM, start, start + Vector3.UP * 1.1 + right * fragment.side * 0.5, finish)


func tick(delta: float) -> void:
	_clock += delta
	if is_instance_valid(_cone):
		_tick_cone(delta)
	if _split_pending and _fragments.all(func(f: Fragment) -> bool: return f.phase == Phase.PARKED):
		_start_split()
	for i in _fragments.size():
		var fragment := _fragments[i]
		var moving := fragment.phase in [Phase.OUTBOUND, Phase.SPLIT, Phase.CHARGING, Phase.ULTIMATE, Phase.SLAM]
		fragment.mesh.show()
		fragment.mesh.rotate_object_local(Vector3.FORWARD, delta * (4.0 if fragment.phase == Phase.PARKED else 11.0))
		fragment.elapsed += delta
		match fragment.phase:
			Phase.ORBIT:
				fragment.mesh.global_position = _orbit_position(fragment)
			Phase.OUTBOUND:
				if _advance(fragment, float(_attack["outbound_time"]), mini(i, 1), fragment.hits):
					fragment.phase = Phase.PARKED
			Phase.PARKED:
				if not _split_pending:
					fragment.hold -= delta
					if fragment.hold <= 0.0:
						_begin_return(fragment)
			Phase.SPLIT:
				if _advance(fragment, float(_attack["split_time"]), 2, _split_hits):
					_begin_return(fragment)
			Phase.CHARGING:
				var spin := fragment.elapsed * (9.0 + fragment.elapsed * 4.0)
				var offset := Vector3.RIGHT * cos(spin) + Vector3.UP * sin(spin)
				var destination := _body.to_global(Vector3(0, 1.20, -1.45) + offset * fragment.side * 0.64)
				fragment.mesh.global_position = fragment.start.lerp(destination, minf(fragment.elapsed / 0.15, 1.0))
			Phase.ULTIMATE:
				var progress := clampf(fragment.elapsed / float(_cone_config["travel_time"]), 0.0, 1.0)
				fragment.mesh.global_position = _curve(fragment.start, fragment.control, fragment.end, progress)
				if progress >= 1.0:
					_begin_return(fragment)
			Phase.SLAM:
				var progress := clampf(fragment.elapsed / _slam_time, 0.0, 1.0)
				# départ retenu puis piqué : les outils s'arment au-dessus d'elle avant de frapper le sol
				fragment.mesh.global_position = _curve(fragment.start, fragment.control, fragment.end, progress * progress)
				if progress >= 1.0:
					_begin_return(fragment)
			Phase.RETURNING:
				var progress := clampf(fragment.elapsed / float(_attack["return_time"]), 0.0, 1.0)
				fragment.mesh.global_position = _curve(fragment.start, fragment.control, _orbit_position(fragment), progress)
				if progress >= 1.0:
					fragment.phase = Phase.ORBIT
		if moving:
			_draw_trail(fragment, delta)


func reset() -> void:
	_split_pending = false
	if is_instance_valid(_cone):
		_cone.queue_free()
		_cone = null
	for fragment in _fragments:
		fragment.phase = Phase.ORBIT
		fragment.mesh.hide()


func charge_ultimate() -> void:
	_split_pending = false
	for fragment in _fragments:
		fragment.phase = Phase.CHARGING
		fragment.elapsed = 0.0
		fragment.start = fragment.mesh.global_position
		fragment.trail_time = 0.0
		fragment.trail_start = fragment.start


func release_ultimate(direction: Vector3, config: Dictionary, origin: Vector3) -> void:
	release_cone(direction, config, origin)
	for fragment in _fragments:
		var start := fragment.mesh.global_position
		var spread := direction.rotated(Vector3.UP, -fragment.side * deg_to_rad(float(config["half_angle_deg"]) * 0.78))
		var finish: Vector3 = _clip_path.call(start, origin + Vector3.UP * 1.1 + spread * float(config["distance"]))
		_trajectory(fragment, Phase.ULTIMATE, start, start.lerp(finish, 0.5) + Vector3.UP * 0.30, finish)


## Lance une vague en cône seule (sans les croissants) : même zone et mêmes touches que l'ultime.
## Sert à la seconde vague de l'augment « Double couronne ».
func release_cone(direction: Vector3, config: Dictionary, origin: Vector3) -> void:
	_cone_config = config
	_cone_origin = origin
	_cone_direction = direction
	_cone_elapsed = 0.0
	_cone_hits.reset()
	_show_cone()


func _tick_cone(delta: float) -> void:
	_cone_elapsed += delta
	var progress := clampf(_cone_elapsed / float(_cone_config["travel_time"]), 0.0, 1.0)
	var reach := float(_cone_config["distance"]) * progress
	_cone.scale = Vector3(maxf(progress, 0.01), 1.0, maxf(progress, 0.01))
	for enemy in HitQuery.wedge(_player.get_world_3d(), _cone_origin, _cone_direction, reach,
			float(_cone_config["half_angle_deg"]), HitQuery.LAYER_ENEMY, [_player]):
		var target := enemy.global_position + Vector3.UP * 0.65
		var clear: Vector3 = _clip_path.call(_cone_origin + Vector3.UP * 0.65, target)
		if clear.is_equal_approx(target) and _cone_hits.try_register(enemy):
			_on_hit.call(enemy, ULTIMATE_HIT, _cone_origin - _cone_direction * 0.25)
	if progress >= 1.0:
		var visual := _cone
		_cone = null
		var tween := visual.create_tween()
		tween.tween_property(visual.material_override, "albedo_color:a", 0.0, 0.24)
		tween.tween_callback(visual.queue_free)


func _show_cone() -> void:
	if is_instance_valid(_cone):
		_cone.queue_free()
	var surface := SurfaceTool.new()
	surface.begin(Mesh.PRIMITIVE_TRIANGLES)
	var angle := deg_to_rad(float(_cone_config["half_angle_deg"]))
	var reach := float(_cone_config["distance"])
	var edge: Array[Vector3] = []
	for i in 15:
		var direction := Vector3.FORWARD.rotated(Vector3.UP, lerpf(-angle, angle, float(i) / 14.0))
		edge.append(direction * reach)
	for i in edge.size() - 1:
		surface.set_color(Color(1.0, 0.18, 0.04, 0.06))
		surface.add_vertex(Vector3.ZERO)
		for point in [edge[i], edge[i + 1]]:
			surface.set_color(Color(1.0, 0.48, 0.13, 0.60))
			surface.add_vertex(point)
	_cone = MeshInstance3D.new()
	_cone.mesh = surface.commit()
	_cone.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var material := Fx.glow_material(Color.WHITE)
	material.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	material.cull_mode = BaseMaterial3D.CULL_DISABLED
	material.vertex_color_use_as_albedo = true
	_cone.material_override = material
	_player.get_parent().add_child(_cone)
	_cone.global_position = _cone_origin + Vector3.UP * 0.065
	_cone.global_basis = Basis.looking_at(_cone_direction)
	_cone.scale = Vector3(0.01, 1.0, 0.01)


func _start_split() -> void:
	_split_pending = false
	_split_hits.reset()
	var center := Vector3.ZERO
	for fragment in _fragments:
		var start := fragment.mesh.global_position
		center += start / float(_fragments.size())
		var lateral := fragment.direction.cross(Vector3.UP) * fragment.side
		var finish := start + lateral * float(_attack["split_width"]) + fragment.direction * 0.8
		_trajectory(fragment, Phase.SPLIT, start, start + fragment.direction * 1.25 + lateral * 0.65, finish)
		Fx.ring(_player.get_parent(), start - Vector3.UP * 0.8, 1.1, Color(1.0, 0.34, 0.15, 0.9), 0.23)
	_on_split.call(center)


func _advance(fragment: Fragment, duration: float, step: int, hits: RefCounted) -> bool:
	var progress := clampf(fragment.elapsed / duration, 0.0, 1.0)
	var previous := fragment.mesh.global_position
	var desired := _curve(fragment.start, fragment.control, fragment.end, progress)
	var next: Vector3 = _clip_path.call(previous, desired)
	fragment.mesh.global_position = next
	for enemy in HitQuery.sweep(_player.get_world_3d(), previous, next, 0.72, HitQuery.LAYER_ENEMY, [_player]):
		var target := enemy.global_position + Vector3.UP * 0.65
		var clear: Vector3 = _clip_path.call(previous, target)
		if clear.is_equal_approx(target) and hits.try_register(enemy):
			_on_hit.call(enemy, step, previous)
	if previous.distance_squared_to(next) > 0.001:
		for area in HitQuery.sweep(_player.get_world_3d(), previous, next, 0.72, HitQuery.LAYER_PROJECTILE, [_player]):
			var orb := area.get_parent() as Node3D
			if orb != null and orb.is_in_group("enemy_projectile") and hits.try_register(orb):
				orb.call("reflect", (next - previous).normalized())
				Combat.events().projectile_reflected.emit(orb, _player)
	return progress >= 1.0 or not next.is_equal_approx(desired)


func _begin_return(fragment: Fragment) -> void:
	var start := fragment.mesh.global_position
	var finish := _orbit_position(fragment)
	_trajectory(fragment, Phase.RETURNING, start, start.lerp(finish, 0.5) + Vector3.UP * 0.7, finish)


func _trajectory(fragment: Fragment, phase: Phase, start: Vector3, control: Vector3, finish: Vector3) -> void:
	fragment.phase = phase
	fragment.elapsed = 0.0
	fragment.start = start
	fragment.control = control
	fragment.end = finish
	fragment.trail_time = 0.0
	fragment.trail_start = start


func _draw_trail(fragment: Fragment, delta: float) -> void:
	fragment.trail_time += delta
	if fragment.trail_time < 0.045:
		return
	var tip := fragment.mesh.global_position
	Fx.beam(_player.get_parent(), fragment.trail_start, tip, Color(1.0, 0.31, 0.075, 0.75), 0.12, 0.1)
	Fx.flame(_player.get_parent(), tip, Color(1.0, 0.48, 0.12, 0.85), 0.55, 0.34)
	Fx.flame(_player.get_parent(), fragment.trail_start.lerp(tip, 0.5), Color(1.0, 0.75, 0.3, 0.6), 0.3, 0.24)
	fragment.trail_time = 0.0
	fragment.trail_start = tip


func _orbit_position(fragment: Fragment) -> Vector3:
	var phase := _clock * 3.1 + (PI if fragment.side < 0.0 else 0.0)
	return _body.to_global(Vector3(fragment.side * (0.80 + 0.32 * fragment.orbit_offset) + cos(phase) * 0.24,
		1.22 + sin(phase) * 0.17 + 0.27 * fragment.orbit_offset, sin(phase) * 0.36 - 0.18))


func _curve(start: Vector3, control: Vector3, finish: Vector3, t: float) -> Vector3:
	return start.lerp(control, t).lerp(control.lerp(finish, t), t)
