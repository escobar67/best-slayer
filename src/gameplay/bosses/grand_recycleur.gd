extends "res://src/gameplay/bosses/boss_base.gd"
## Boss final « Le Grand Recycleur » (GDD Boss scriptés, refonte 2026-11-18) : « l'arène devient sa mâchoire ».
## Phase 1 : Griffes (`claws` : gauche, droite, puis les deux + onde à sauter), Presse (`press` : rectangle frontal,
##           puis mâchoire coincée), Compactage (`cubes` : recrache des cubes de ferraille qui restent comme obstacles).
## Phase 2 : + Scies (`saws` : disques qui roulent et rebondissent, sautables, arrêtés par les cubes), Aimant
##           (`magnet` : rappelle les cubes en ligne droite), et des broyeurs au bord de l'arène.
## Phase 3 : + Fonte (`meltdown` : trois ondes de feu à sauter, puis il évacue la chaleur, exposé) et des renforts.
## Toutes les valeurs viennent de `bosses.json > grand_recycleur`.

const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const PropScript := preload("res://src/gameplay/bosses/boss_egg.gd")
const RED := Color(1.0, 0.15, 0.1, 0.30)
const ORANGE := Color(1.0, 0.54, 0.12, 0.30)

var _marks: Array = []
var _spots: Array[Vector3] = []
var _claw_time := 0.0
var _claw_step := 0
var _cubes: Array = []
var _pulled: Array = []       # cubes rappelés par l'aimant : {"node", "hit": {}}
var _saws: Array = []         # {"node", "dir", "life", "hit": {id: secondes avant de pouvoir retoucher}}
var _melt_time := 0.0
var _exposed_left := 0.0
var _edge_tick := 0.0
var _adds_left := 0.0
var _edges: Array = []


func _attack_data(id: String) -> Dictionary:
	return (boss.get("attacks", {}) as Dictionary).get(id, {})


func _can_use(attack_id: String, _dist: float) -> bool:
	if attack_id == "magnet":
		return cube_count() >= int(_attack_data("magnet").get("min_cubes", 2))
	return true


func _idle_move(to_player: Vector3, dist: float) -> Vector3:
	if dist < float(boss.get("idle_min_dist", 5.0)):
		return Vector3.ZERO
	return to_player / maxf(dist, 0.01) * move_speed


func _on_windup_start(attack_id: String) -> void:
	BossZones.free_marks(_marks)
	_spots.clear()
	var here := global_position
	var fwd := player_offset().normalized() if has_target() else forward()
	var right := fwd.cross(Vector3.UP).normalized()
	var rng := Rng.stream("boss")
	match attack_id:
		"claws":
			var reach := float(_attack_cfg.get("reach", 4.5))
			var side := float(_attack_cfg.get("side", 3.2))
			_spots = [here + fwd * reach - right * side, here + fwd * reach + right * side, here + fwd * reach]
			for i in 2:
				_marks.append(BossZones.mark_sector(get_parent(), _spots[i], 0.0, TAU, 0.0,
						float(_attack_cfg.get("radius", 3.5)), RED))
		"press":
			_spots = [fwd]
			_marks.append(BossZones.mark_corridor(get_parent(), here + fwd * float(_attack_cfg.get("start", 2.5)), fwd,
					float(_attack_cfg.get("length", 9.0)), float(_attack_cfg.get("width", 5.0)), RED))
		"cubes":
			var center := _player.global_position if has_target() else here + fwd * 8.0
			var size := float(_attack_cfg.get("size", 2.0))
			for i in int(_attack_cfg.get("count", 3)):
				var a := rng.range_f(0.0, TAU)
				var d := 0.0 if i == 0 else rng.range_f(float(_attack_cfg.get("spread_min", 5.0)),
						float(_attack_cfg.get("spread", 11.0)))
				# Jamais hors de l'arène ni dans les broyeurs : un cube doit rester atteignable
				var limit := (_grinder_inner_edge() if phase >= 2 else arena_edge) - size
				var spot := Vector3(clampf(center.x + cos(a) * d, -limit, limit), 0.0, clampf(center.z + sin(a) * d, -limit, limit))
				_spots.append(spot)
				_marks.append(BossZones.mark_corridor(get_parent(), spot - Vector3(0.0, 0.0, size * 0.5), Vector3.BACK,
						size, size, ORANGE))
		"saws":
			var angle := deg_to_rad(float(_attack_cfg.get("angle_deg", 35.0)))
			var count := int(_attack_cfg.get("count", 2))
			for i in count:
				var dir := fwd.rotated(Vector3.UP, angle * (float(i) - float(count - 1) * 0.5) * 2.0 / maxf(float(count - 1), 1.0))
				_spots.append(dir)
				_marks.append(BossZones.mark_corridor(get_parent(), here + dir * 3.5, dir,
						float(_attack_cfg.get("mark_length", 5.0)), float(_attack_cfg.get("radius", 1.2)) * 2.0, ORANGE))
		"magnet":
			for cube: Node3D in _valid_cubes():
				var to := here - cube.global_position
				to.y = 0.0
				_marks.append(BossZones.mark_corridor(get_parent(), cube.global_position, to.normalized(), to.length(),
						float(_attack_cfg.get("width", 2.2)), ORANGE))
		"meltdown":
			_marks.append(BossZones.mark_sector(get_parent(), here, 0.0, TAU, float(_attack_cfg.get("ring_start", 3.0)),
					float(_attack_cfg.get("ring_start", 3.0)) + 1.0, ORANGE))


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	if _attack != "press":
		face(to_player, delta)
	for mark: MeshInstance3D in _marks:
		BossZones.set_progress(mark, t)


func _on_release(attack_id: String) -> bool:
	match attack_id:
		"claws":
			_claw_time = 0.0
			_claw_step = 0
			return true
		"press":
			BossZones.free_marks(_marks)
			var fwd: Vector3 = _spots[0]
			var from := global_position + fwd * float(_attack_cfg.get("start", 2.5))
			for hero: Node3D in living_heroes():
				if BossZones.in_corridor(hero.global_position, from, fwd, float(_attack_cfg.get("length", 9.0)),
						float(_attack_cfg.get("width", 5.0)) * 0.5):
					Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 45.0))), global_position,
							float(_attack_cfg.get("knockback", 14.0)), enemy_opts({"area": true, "tag": "press"}))
			# La plaque s'abat sur le rectangle EXACT qui frappe (audit des ondes 2026-12-13 P0-3 : aucun visuel)
			BossImpactFx.rect(get_parent(), from, fwd, float(_attack_cfg.get("length", 9.0)),
					float(_attack_cfg.get("width", 5.0)), boss_id, "press")
			on_attack_performed(from + fwd * 3.0)
		"cubes":
			BossZones.free_marks(_marks)
			for spot: Vector3 in _spots:
				_drop_cube(spot)
		"saws":
			BossZones.free_marks(_marks)
			for dir: Variant in _spots:
				_launch_saw(dir)
		"magnet":
			BossZones.free_marks(_marks)
			for cube: Node3D in _valid_cubes():
				_pulled.append({"node": cube, "hit": {}})
			_cubes.clear()
		"meltdown":
			BossZones.free_marks(_marks)
			_melt_time = 0.0
			for delay: Variant in _attack_cfg.get("waves", [0.0, 0.6, 1.5]):
				# Trois vraies ondes de fonte, chacune avec son souffle, son flash et sa secousse (audit P1-9, P1-19)
				spawn_shockwave(float(_attack_cfg.get("ring_start", 3.0)), float(_attack_cfg.get("ring_end", 16.0)),
						float(_attack_cfg.get("ring_time", 1.3)), float(_attack_cfg.get("ring_width", 1.2)),
						boss_damage(float(_attack_cfg.get("damage", 30.0))), float(_attack_cfg.get("jump_height", 0.6)),
						float(delay), Color(1.0, 0.54, 0.12), "fonte", "meltdown_wave")
			return true
	return false


func _active_tick(delta: float) -> Vector3:
	match _attack:
		"claws":
			_tick_claws(delta)
		"meltdown":
			_melt_time += delta
			var waves: Array = _attack_cfg.get("waves", [0.0, 0.6, 1.5])
			if _melt_time >= float(waves.back()) + float(_attack_cfg.get("settle", 0.5)):
				_exposed_left = float(_attack_cfg.get("exposed", 2.5))
				finish_active(_exposed_left)
	return Vector3.ZERO


func _boss_tick(delta: float) -> void:
	_exposed_left = maxf(_exposed_left - delta, 0.0)
	_tick_saws(delta)
	_tick_pulled(delta)
	if state == State.INTRO or state == State.TRANSITION or is_dead:
		return
	# Broyeurs au bord (phase 2+)
	if phase >= 2:
		_edge_tick -= delta
		if _edge_tick <= 0.0:
			_edge_tick = 0.5
			var limit := _grinder_inner_edge()
			for hero: Node3D in living_heroes():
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
				var pos := global_position + Vector3(8.0 if i == 0 else -8.0, 0.0, 4.0)
				if director.has_method("spawn_boss_add"):
					director.call("spawn_boss_add", "faucheur", pos)


## Après la Fonte il évacue la chaleur : cœur à nu, il encaisse davantage.
func incoming_multiplier(packet: RefCounted) -> float:
	var exposed := float(_attack_data("meltdown").get("exposed_mult", 1.5)) if _exposed_left > 0.0 else 1.0
	return super.incoming_multiplier(packet) * exposed


func _on_phase_changed(new_phase: int) -> void:
	if new_phase == 2:
		_make_edges()


func _cleanup_effects() -> void:
	BossZones.free_marks(_marks)


func _on_death(_killed_by_hero: bool) -> void:
	for node: Variant in _edges + _cubes + _saws.map(func(s: Dictionary) -> Variant: return s["node"]) \
			+ _pulled.map(func(p: Dictionary) -> Variant: return p["node"]):
		if is_instance_valid(node):
			(node as Node).queue_free()
	_edges.clear()
	_cubes.clear()
	_saws.clear()
	_pulled.clear()


# --- Griffes ------------------------------------------------------------------------------------------

func _tick_claws(delta: float) -> void:
	var gap := float(_attack_cfg.get("gap", 0.45))
	var last := maxf(float(_attack_cfg.get("final_delay", 0.6)), float(GameData.get_domain("bosses").get("min_telegraph", 0.5)))
	if _claw_step == 0:
		_claw_hit(_spots[0], float(_attack_cfg.get("radius", 3.5)))
		_claw_step = 1
	_claw_time += delta
	if _claw_step == 1 and _claw_time >= gap:
		_claw_hit(_spots[1], float(_attack_cfg.get("radius", 3.5)))
		BossZones.free_marks(_marks)
		_marks.append(BossZones.mark_sector(get_parent(), _spots[2], 0.0, TAU, 0.0,
				float(_attack_cfg.get("final_radius", 4.5)), Color(RED, 0.55)))
		_claw_step = 2
	if _claw_step == 2 and not _marks.is_empty():
		BossZones.set_progress(_marks[0], (_claw_time - gap) / last)
	if _claw_step == 2 and _claw_time >= gap + last:
		_claw_hit(_spots[2], float(_attack_cfg.get("final_radius", 4.5)))
		BossZones.free_marks(_marks)
		spawn_shockwave(float(_attack_cfg.get("ring_start", 2.5)), float(_attack_cfg.get("ring_end", 12.0)),
				float(_attack_cfg.get("ring_time", 0.9)), float(_attack_cfg.get("ring_width", 1.0)),
				boss_damage(float(_attack_cfg.get("ring_damage", 24.0))), float(_attack_cfg.get("jump_height", 0.6)))
		finish_active()


func _claw_hit(center: Vector3, radius: float) -> void:
	for hero in HitQuery.disc(get_world_3d(), center, radius, HitQuery.LAYER_HERO, [self]):
		Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 30.0))), center,
				float(_attack_cfg.get("knockback", 10.0)), enemy_opts({"area": true, "tag": "claws"}))
	# Impact à la taille EXACTE de la zone qui frappe (audit des ondes 2026-12-13 P0-1)
	BossImpactFx.disc(get_parent(), center, radius, boss_id, "claws_final" if _claw_step >= 2 else "claws")
	on_attack_performed(center)


# --- Compactage : cubes de ferraille ------------------------------------------------------------------

## Nombre de cubes posés dans l'arène (tests, condition de l'Aimant).
func cube_count() -> int:
	return _valid_cubes().size()


func _valid_cubes() -> Array:
	_cubes = _cubes.filter(func(c: Variant) -> bool: return is_instance_valid(c) and not bool(c.get("is_dead")))
	return _cubes


func _drop_cube(at: Vector3) -> void:
	var cfg := _attack_data("cubes")
	var size := float(cfg.get("size", 2.0))
	for hero in HitQuery.disc(get_world_3d(), at, size * 0.75, HitQuery.LAYER_HERO, [self]):
		Combat.hit(hero, boss_damage(float(cfg.get("damage", 25.0))), at, float(cfg.get("knockback", 8.0)),
				enemy_opts({"area": true, "tag": "cube"}))
	while _valid_cubes().size() >= int(cfg.get("max", 5)):
		(_cubes.pop_front() as Node).queue_free()
	var cube := PropScript.new() as Node3D
	cube.call("setup", cfg, BossZones.prop(boss, "cube", func() -> Node3D:
		var box := BoxMesh.new()
		box.size = Vector3.ONE * size
		var node := BossZones.primitive(box, Color(0.36, 0.30, 0.26))
		node.position.y = size * 0.5
		return node))
	get_parent().add_child(cube)
	cube.global_position = Vector3(at.x, 0.0, at.z)
	# Le boss traverse ses propres cubes (retour de Juan David du 2026-12-12 : « le boss flotte ») : un cube posé sur
	# lui, ou rappelé contre lui par l'Aimant, le hissait dessus (Jolt le désincruste vers le haut) et il restait
	# perché à 2 m jusqu'à sa mort. Les héros, les scies et les ennemis butent toujours dessus.
	add_collision_exception_with(cube)
	_cubes.append(cube)
	# Le cube s'écrase sur sa zone exacte (rayon des dégâts : 0,75 × côté ; audit des ondes 2026-12-13 P0-1)
	BossImpactFx.disc(get_parent(), at, size * 0.75, boss_id, "cubes")


# --- Scies --------------------------------------------------------------------------------------------

func _launch_saw(dir: Vector3) -> void:
	var cfg := _attack_data("saws")
	var node := BossZones.prop(boss, "saw", func() -> Node3D:
		var disc := CylinderMesh.new()
		disc.top_radius = float(cfg.get("radius", 1.2))
		disc.bottom_radius = disc.top_radius
		disc.height = 0.16
		var mesh := BossZones.primitive(disc, Color(0.62, 0.62, 0.66))
		mesh.rotation.z = PI * 0.5
		var holder := Node3D.new()
		holder.add_child(mesh)
		return holder)
	get_parent().add_child(node)
	node.global_position = global_position + dir * 4.0 + Vector3(0.0, float(cfg.get("radius", 1.2)), 0.0)
	_saws.append({"node": node, "dir": dir, "life": float(cfg.get("life", 6.0)), "hit": {}})


func _tick_saws(delta: float) -> void:
	if _saws.is_empty():
		return
	var cfg := _attack_data("saws")
	var radius := float(cfg.get("radius", 1.2))
	var half_cube := float(_attack_data("cubes").get("size", 2.0)) * 0.5
	for saw: Dictionary in _saws.duplicate():
		var node := saw["node"] as Node3D
		saw["life"] = float(saw["life"]) - delta
		if not is_instance_valid(node) or float(saw["life"]) <= 0.0:
			if is_instance_valid(node):
				node.queue_free()
			_saws.erase(saw)
			continue
		var dir: Vector3 = saw["dir"]
		var pos := node.global_position + dir * float(cfg.get("speed", 9.0)) * delta
		dir = BossZones.bounce(pos, dir, _grinder_inner_edge() if phase >= 2 else arena_edge - radius)
		for cube: Node3D in _valid_cubes():   # un cube arrête la scie : elle repart en arrière et l'abîme
			var rel := pos - cube.global_position
			if absf(rel.x) < half_cube + radius and absf(rel.z) < half_cube + radius and dir.dot(-rel) > 0.0:
				dir = dir.bounce(Vector3(rel.x, 0.0, rel.z).normalized()) if absf(rel.x) + absf(rel.z) > 0.01 else -dir
				Combat.hit(cube, float(cfg.get("cube_damage", 200.0)), pos, 0.0,
						enemy_opts({"friendly_fire": true, "tag": "saw", "damage_stat": 1.0}))
		saw["dir"] = dir
		node.global_position = pos
		node.rotation.y = atan2(-dir.x, -dir.z)
		node.rotate_object_local(Vector3.RIGHT, -delta * 14.0)
		var hits: Dictionary = saw["hit"]
		for id: int in hits.keys():
			hits[id] = float(hits[id]) - delta
		for hero in HitQuery.disc(get_world_3d(), Vector3(pos.x, 0.0, pos.z), radius, HitQuery.LAYER_HERO, [self]):
			if hero.global_position.y >= float(cfg.get("jump_height", 0.6)) or float(hits.get(hero.get_instance_id(), 0.0)) > 0.0:
				continue
			if Combat.hit(hero, boss_damage(float(cfg.get("damage", 18.0))), pos, float(cfg.get("knockback", 8.0)),
					enemy_opts({"area": true, "tag": "saw"})) > 0:
				hits[hero.get_instance_id()] = float(cfg.get("hit_cooldown", 0.6))


# --- Aimant -------------------------------------------------------------------------------------------

func _tick_pulled(delta: float) -> void:
	if _pulled.is_empty():
		return
	var cfg := _attack_data("magnet")
	for item: Dictionary in _pulled.duplicate():
		# Cube détruit en route (scie, coups du héros) : le tester AVANT le transtypage, qui échoue sur un objet libéré
		# et coupait la boucle à chaque tick (mesure « partie chargée », 2026-12-02).
		if not is_instance_valid(item["node"]):
			_pulled.erase(item)
			continue
		var cube := item["node"] as Node3D
		var to := global_position - cube.global_position
		to.y = 0.0
		if to.length() <= float(cfg.get("arrive", 3.5)):
			BossImpactFx.disc(get_parent(), cube.global_position, float(cfg.get("arrive", 3.5)) * 0.4, boss_id, "magnet")
			cube.queue_free()
			_pulled.erase(item)
			continue
		cube.global_position += to.normalized() * float(cfg.get("speed", 16.0)) * delta
		for hero in HitQuery.disc(get_world_3d(), cube.global_position, float(cfg.get("width", 2.2)) * 0.5 + 0.6,
				HitQuery.LAYER_HERO, [self]):
			if not (item["hit"] as Dictionary).has(hero.get_instance_id()) and Combat.hit(hero,
					boss_damage(float(cfg.get("damage", 30.0))), cube.global_position, float(cfg.get("knockback", 10.0)),
					enemy_opts({"area": true, "tag": "magnet"})) > 0:
				(item["hit"] as Dictionary)[hero.get_instance_id()] = true


# --- Broyeurs au bord (phase 2+) ----------------------------------------------------------------------

func _make_edges() -> void:
	var margin := float(boss.get("edge_margin", 4.0))
	var center := _grinder_inner_edge() + margin * 0.5
	var span := arena_edge * 2.0
	for side: Array in [[Vector3(0, 0.05, center), Vector3(span, 0.03, margin)],
			[Vector3(0, 0.05, -center), Vector3(span, 0.03, margin)],
			[Vector3(center, 0.05, 0), Vector3(margin, 0.03, span)],
			[Vector3(-center, 0.05, 0), Vector3(margin, 0.03, span)]]:
		var box := BoxMesh.new()
		box.size = side[1]
		var m := BossZones.primitive(box, Color(0.9, 0.1, 0.05, 0.4))
		var mat := m.material_override as StandardMaterial3D
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		get_parent().add_child(m)
		m.global_position = side[0]
		_edges.append(m)


func _grinder_inner_edge() -> float:
	return arena_edge - float(boss.get("edge_margin", 4.0))
