extends "res://src/gameplay/bosses/boss_base.gd"
## Boss « La Mère-Crachat » (GDD Boss scriptés, refonte 2026-11-18) : « elle noie l'arène ».
##  - Mortier (`mortar`) : cercles verts, les crachats retombent en cloche et laissent des flaques d'acide.
##  - Jet sous pression (`jet`) : un laser part du canon de sa gueule et frappe le sol au bout de l'arc qu'il balaie ;
##    il passe au-dessus des têtes près d'elle (coup seulement là où le faisceau descend sous `beam.hit_height`).
##  - Couvée (`brood`) : pond des œufs qui éclosent en Tireurs s'ils ne sont pas cassés ; un œuf brisé la déséquilibre.
##  - Gorgée (`gulp`, phase 2) : aspire les héros, ravale toutes les flaques et les recrache en gros orbes ; gueule
##    ouverte, les coups venus de face font plus mal.
## Phase 2 à 50 % : mortier plus dense, bond entre trois positions après chaque attaque.
## Toutes les valeurs viennent de `bosses.json > mere_crachat`.

const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")
const EggScript := preload("res://src/gameplay/bosses/boss_egg.gd")
const LaserBeamFx := preload("res://src/vfx/laser_beam_fx.gd")
const GREEN := Color(0.45, 1.0, 0.35, 0.30)
const PUDDLE_COLOR := Color(0.12, 0.42, 0.12)

var _marks: Array = []
var _spots: Array[Vector3] = []
var _pending: Array = []      # crachats en vol : {"t": secondes restantes, "at": position}
var _bursts: Array = []       # zones d'impact annoncées du mortier en cours
var _puddles: Array = []
var _eggs: Array = []
# Jet
var _jet_dir := Vector3.FORWARD
var _jet_side := 1.0
var _jet_time := 0.0
var _jet_tick := 0.0
var _beam: Node3D
# Gorgée
var _gulp_time := 0.0
var _gulp_orbs := 0
# Bond de phase 2
var _hop_left := 0.0
var _hop_from := Vector3.ZERO
var _hop_to := Vector3.ZERO
var _hop_ready := false
## Clip imposé au modèle pendant le bond (boss_model.gd) : "hop", joué sur `hop_time`.
var anim_clip := ""
var anim_clip_time := 0.8


func _attack_data(id: String) -> Dictionary:
	return (boss.get("attacks", {}) as Dictionary).get(id, {})


func _idle_move(to_player: Vector3, dist: float) -> Vector3:
	var dir := to_player / maxf(dist, 0.01)
	if dist < float(boss.get("keep_min", 9.0)):
		return -dir * move_speed
	if dist > float(boss.get("keep_max", 16.0)):
		return dir * move_speed
	return dir.cross(Vector3.UP) * move_speed * 0.6


func _on_windup_start(attack_id: String) -> void:
	BossZones.free_marks(_marks)
	_spots.clear()
	_bursts.clear()
	_hop_ready = true
	var rng := Rng.stream("boss")
	match attack_id:
		"mortar":
			var count := int(_attack_cfg.get("count_phase2" if phase >= 2 else "count", 5))
			var center := _player.global_position if has_target() else global_position + forward() * 8.0
			for i in count:
				var off := Vector3.ZERO
				if i > 0:
					var a := rng.range_f(0.0, TAU)
					off = Vector3(cos(a), 0.0, sin(a)) * rng.range_f(float(_attack_cfg.get("spread_min", 2.0)),
							float(_attack_cfg.get("spread", 7.0)))
				var limit := arena_edge - float(_attack_cfg.get("radius", 2.2))
				var spot := Vector3(clampf(center.x + off.x, -limit, limit), 0.0, clampf(center.z + off.z, -limit, limit))
				_spots.append(spot)
				_bursts.append(_zone(spot, {"warn_time": _windup + float(_attack_cfg.get("flight", 0.5)),
						"burst_damage": boss_damage(float(_attack_cfg.get("damage", 22.0)))}))
		"jet":
			var to_target := player_offset().normalized() if has_target() else forward()
			_jet_side = BossZones.sweep_side(forward(), to_target)
			# Le balayage part de l'autre côté de la cible et la traverse à mi-course
			_jet_dir = to_target.rotated(Vector3.UP, -deg_to_rad(float(_attack_cfg.get("arc_deg", 100.0))) * 0.5 * _jet_side)
			var a0 := atan2(_jet_dir.z, _jet_dir.x)
			var arc := deg_to_rad(float(_attack_cfg.get("arc_deg", 100.0)))
			# L'arc annoncé commence là où le faisceau descend assez bas pour toucher (beam_reach)
			var reach := maxf(float(_attack_cfg.get("start", 2.4)), beam_reach(_attack_cfg))
			_marks.append(BossZones.mark_sector(get_parent(), global_position, a0 - arc if _jet_side > 0.0 else a0, arc,
					reach, float(_attack_cfg.get("length", 16.0)), Color(GREEN, 0.16)))
			_marks.append(BossZones.mark_corridor(get_parent(), global_position, _jet_dir,
					float(_attack_cfg.get("length", 16.0)), float(_attack_cfg.get("width", 1.6)), GREEN))
		"brood":
			var count := int(_attack_cfg.get("eggs", 3))
			var start := rng.range_f(0.0, TAU)
			for dir: Vector3 in BossZones.star_dirs(start, count):
				var spot := global_position + dir * float(_attack_cfg.get("ring", 4.5))
				spot.y = 0.0
				_spots.append(spot)
				_marks.append(BossZones.mark_sector(get_parent(), spot, 0.0, TAU, 0.0,
						float(_attack_cfg.get("egg_radius", 0.6)) * 2.0, GREEN))
		"gulp":
			var reach := float(_attack_cfg.get("pull_radius", 16.0))
			_marks.append(BossZones.mark_sector(get_parent(), global_position, 0.0, TAU, reach - 0.7, reach, GREEN))


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	face(_jet_dir if _attack == "jet" else to_player, delta * (3.0 if _attack == "jet" else 1.0))
	for mark: MeshInstance3D in _marks:
		if _attack == "gulp":   # l'anneau se resserre sur elle
			mark.scale = Vector3.ONE * lerpf(1.0, 0.25, t)
		elif mark != _marks[0] or _attack != "jet":
			BossZones.set_progress(mark, t)


func _on_release(attack_id: String) -> bool:
	match attack_id:
		"mortar":
			for spot: Vector3 in _spots:
				_pending.append({"t": float(_attack_cfg.get("flight", 0.5)), "at": spot})
				_lob(spot, float(_attack_cfg.get("flight", 0.5)))
			Audio.play("explosion", global_position)
		"jet":
			_jet_time = 0.0
			_jet_tick = 0.0
			BossZones.free_marks(_marks)
			_beam = LaserBeamFx.make(get_parent(), _attack_cfg.get("beam", {}))
			_aim_beam(_jet_dir, 0.0)
			return true
		"brood":
			BossZones.free_marks(_marks)
			for spot: Vector3 in _spots:
				_lay_egg(spot)
		"gulp":
			BossZones.free_marks(_marks)
			_gulp_time = 0.0
			var swallowed := 0
			for puddle: Variant in _puddles:
				if is_instance_valid(puddle):
					swallowed += 1
					(puddle as Node).queue_free()
			_puddles.clear()
			_pending.clear()
			_gulp_orbs = BossZones.gulp_orbs(swallowed, int(_attack_cfg.get("puddles_per_orb", 3)),
					int(_attack_cfg.get("orbs_min", 1)), int(_attack_cfg.get("orbs_max", 4)))
			return true
	return false


func _active_tick(delta: float) -> Vector3:
	match _attack:
		"jet":
			_tick_jet(delta)
		"gulp":
			_tick_gulp(delta)
	return Vector3.ZERO


func _boss_tick(delta: float) -> void:
	# Crachats en vol → flaques (elles survivent à l'Étourdi, le plafond retire les plus vieilles)
	for shot: Dictionary in _pending.duplicate():
		shot["t"] = float(shot["t"]) - delta
		if float(shot["t"]) <= 0.0:
			_pending.erase(shot)
			_add_puddle(shot["at"])
	# Bond entre trois positions (phase 2), une fois par attaque, pendant la récupération
	if _hop_left > 0.0:
		_hop_left = maxf(_hop_left - delta, 0.0)
		var k := 1.0 - _hop_left / float(boss.get("hop_time", 0.8))
		global_position = _hop_from.lerp(_hop_to, k) + Vector3(0.0, sin(k * PI) * float(boss.get("hop_height", 2.5)), 0.0)
		if _hop_left <= 0.0:
			anim_clip = ""
	elif phase >= 2 and state == State.RECOVER and _hop_ready and has_target():
		_hop_ready = false
		_hop_from = global_position
		_hop_to = _far_point()
		_hop_left = float(boss.get("hop_time", 0.8))
		anim_clip = "hop"
		anim_clip_time = _hop_left


## Gueule ouverte pendant la Gorgée : les coups venus de face font plus mal.
func incoming_multiplier(packet: RefCounted) -> float:
	var mult := super.incoming_multiplier(packet)
	if _attack == "gulp" and state == State.ACTIVE:
		var from: Vector3 = packet.origin - global_position
		from.y = 0.0
		if from.length() > 0.01 and forward().dot(from.normalized()) > 0.0:
			mult *= float(_attack_data("gulp").get("front_mult", 2.0))
	return mult


func _cleanup_effects() -> void:
	BossZones.free_marks(_marks)
	if is_instance_valid(_beam):
		_beam.queue_free()
	_beam = null
	# Interrompue avant d'avoir craché (étourdie, changement de phase) : les impacts annoncés n'ont pas lieu
	if state == State.WINDUP:
		_free_bursts()
	# Bond interrompu : elle retombe à l'arrivée, jamais figée en l'air
	if _hop_left > 0.0:
		global_position = Vector3(_hop_to.x, _hop_from.y, _hop_to.z)
	_hop_left = 0.0
	anim_clip = ""


func _free_bursts() -> void:
	for zone: Variant in _bursts:
		if is_instance_valid(zone):
			(zone as Node).queue_free()
	_bursts.clear()


func _on_death(_killed_by_hero: bool) -> void:
	for node: Variant in _puddles + _eggs:
		if is_instance_valid(node):
			(node as Node).queue_free()
	_puddles.clear()
	_eggs.clear()
	_pending.clear()
	_free_bursts()


# --- Mortier et flaques -------------------------------------------------------------------------------

func _zone(at: Vector3, values: Dictionary) -> Node3D:
	var zone := HazardScript.new() as Node3D
	zone.set("radius", float(_attack_data("mortar").get("radius", 2.2)))
	zone.set("damage_type", "faille")
	zone.set("color", Color(0.45, 1.0, 0.35))
	for key: String in values:
		zone.set(key, values[key])
	get_parent().add_child(zone)
	zone.global_position = Vector3(at.x, 0.05, at.z)
	return zone


func _add_puddle(at: Vector3) -> void:
	var cfg := _attack_data("mortar")
	_puddles = _puddles.filter(func(p: Variant) -> bool: return is_instance_valid(p))
	while _puddles.size() >= int(cfg.get("puddles_max", 10)):
		(_puddles.pop_front() as Node).queue_free()
	# Flaque plus sombre que l'annonce d'impact : dix flaques ne doivent pas masquer le sol ni les télégraphes
	_puddles.append(_zone(at, {"color": PUDDLE_COLOR, "active_alpha": float(cfg.get("puddle_alpha", 0.4)),
			"radius": float(cfg.get("puddle_radius", cfg.get("radius", 2.2))), "warn_time": 0.0, "burst_damage": 0.0,
			"duration": float(cfg.get("puddle_time", 6.0)),
			"dps": boss_damage(float(cfg.get("puddle_dps", 10.0))), "tick_interval": float(cfg.get("puddle_tick", 0.5))}))


## Nombre de flaques au sol (tests, Gorgée).
func puddle_count() -> int:
	return _puddles.filter(func(p: Variant) -> bool: return is_instance_valid(p)).size()


## Crachat qui retombe en cloche sur `at` (visuel local).
func _lob(at: Vector3, flight: float) -> void:
	var ball := SphereMesh.new()
	ball.radius = 0.45
	ball.height = 0.9
	var glob := BossZones.primitive(ball, Color(0.45, 1.0, 0.35), 2.0)
	get_parent().add_child(glob)
	var from := global_position + Vector3(0.0, 2.6, 0.0) + forward() * 2.4
	glob.global_position = from
	var tween := glob.create_tween()
	tween.tween_method(func(k: float) -> void:
		glob.global_position = from.lerp(at, k) + Vector3(0.0, sin(k * PI) * 6.0, 0.0), 0.0, 1.0, flight)
	tween.tween_callback(func() -> void:
		Audio.play("boss_projectile_impact", at)
		glob.queue_free())


# --- Jet sous pression --------------------------------------------------------------------------------

func _tick_jet(delta: float) -> void:
	var sweep := float(_attack_cfg.get("sweep_time", 2.2))
	_jet_time += delta
	var dir := BossZones.sweep_dir(_jet_dir, float(_attack_cfg.get("arc_deg", 100.0)), _jet_side, _jet_time / sweep)
	body.rotation.y = atan2(-dir.x, -dir.z)
	var length := float(_attack_cfg.get("length", 16.0))
	_aim_beam(dir, delta)
	_jet_tick -= delta
	if _jet_tick <= 0.0:
		_jet_tick = float(_attack_cfg.get("tick", 0.25))
		var reach := beam_reach(_attack_cfg)
		for hero: Node3D in living_heroes():
			if not BossZones.in_corridor(hero.global_position, global_position, dir, length, float(_attack_cfg.get("width", 1.6)) * 0.5):
				continue
			var off := hero.global_position - global_position
			if Vector2(off.x, off.z).length() < reach:
				continue   # sous le faisceau, trop près d'elle : il passe au-dessus
			Combat.hit(hero, boss_damage(float(_attack_cfg.get("dps", 56.0))) * _jet_tick, global_position, 0.0,
					enemy_opts({"type": "faille", "area": true, "soft": true, "tag": "jet"}))
	if _jet_time >= sweep:
		if is_instance_valid(_beam):
			_beam.queue_free()
		_beam = null
		finish_active()


## Distance au sol (m, depuis le centre du boss) à partir de laquelle le laser est assez bas pour toucher un héros :
## faisceau droit de la bouche (`beam.muzzle_forward`, `beam.muzzle_height`) au sol au bout de `length`, qui touche
## sous `beam.hit_height`. Exemple : bouche à 2,4 m devant et 3 m de haut, sol à 16 m, 1,9 m → 7,4 m.
static func beam_reach(cfg: Dictionary) -> float:
	var beam: Dictionary = cfg.get("beam", {})
	var length := float(cfg.get("length", 16.0))
	var front := float(beam.get("muzzle_forward", 2.4))
	var high := maxf(float(beam.get("muzzle_height", 3.0)), 0.01)
	var hit_h := clampf(float(beam.get("hit_height", 1.9)), 0.0, high)
	return length - (length - front) * hit_h / high


## Laser visuel : de la bouche du canon (os `beam.muzzle_bone` du modèle, sinon la bouche des données) au sol.
func _aim_beam(dir: Vector3, delta: float) -> void:
	if not is_instance_valid(_beam):
		return
	var beam: Dictionary = _attack_cfg.get("beam", {})
	var ground := global_position + dir * float(_attack_cfg.get("length", 16.0))
	ground.y = 0.05
	LaserBeamFx.aim(_beam, _muzzle(dir, beam), ground, delta)


func _muzzle(dir: Vector3, beam: Dictionary) -> Vector3:
	var skel := body.find_child("Skeleton3D", true, false) as Skeleton3D if is_instance_valid(body) else null
	if skel != null:
		var bone := skel.find_bone(str(beam.get("muzzle_bone", "canon")))
		if bone >= 0:
			var pose := skel.get_bone_global_pose(bone)
			# L'os du canon court le long du tube : sa bouche est à `muzzle_bone_length` (unités du modèle) de sa tête
			var tip := pose.origin + pose.basis.y.normalized() * float(beam.get("muzzle_bone_length", 1.0))
			return skel.global_transform * tip
	return global_position + dir * float(beam.get("muzzle_forward", 2.4)) + Vector3.UP * float(beam.get("muzzle_height", 3.0))


# --- Couvée -------------------------------------------------------------------------------------------

func _lay_egg(at: Vector3) -> void:
	var egg := EggScript.new() as Node3D
	egg.call("setup", _attack_cfg, BossZones.prop(boss, "egg", func() -> Node3D:
		var ball := SphereMesh.new()
		ball.radius = 0.6
		ball.height = 1.3
		var node := BossZones.primitive(ball, Color(0.55, 0.32, 0.20))
		node.position.y = 0.65
		return node))
	get_parent().add_child(egg)
	egg.global_position = at
	egg.connect("broken", _on_egg_broken)
	egg.connect("hatched", _on_egg_hatched)
	_eggs.append(egg)


func _on_egg_broken(egg: Node3D) -> void:
	_eggs.erase(egg)
	Fx.ring(get_parent(), egg.global_position, 1.6, Color(0.45, 1.0, 0.35, 0.9))
	add_stagger(float(_attack_data("brood").get("egg_stagger", 20.0)))


func _on_egg_hatched(egg: Node3D) -> void:
	_eggs.erase(egg)
	if not is_dead and get_parent().has_method("spawn_boss_add"):
		get_parent().call("spawn_boss_add", str(_attack_data("brood").get("hatch_type", "tireur")), egg.global_position)


# --- Gorgée -------------------------------------------------------------------------------------------

func _tick_gulp(delta: float) -> void:
	_gulp_time += delta
	var keep := float(_attack_cfg.get("pull_stop", 4.0))
	for hero: Node3D in living_heroes():
		var to := global_position - hero.global_position
		to.y = 0.0
		if to.length() > keep and to.length() <= float(_attack_cfg.get("pull_radius", 16.0)) and hero is CharacterBody3D:
			(hero as CharacterBody3D).move_and_collide(to.normalized() * float(_attack_cfg.get("pull_speed", 6.0)) * delta)
	if _gulp_time >= float(_attack_cfg.get("pull_time", 2.0)):
		var aim := player_offset().normalized() if has_target() else forward()
		var spread := deg_to_rad(float(_attack_cfg.get("fan_deg", 24.0)))
		for i in _gulp_orbs:
			var dir := aim.rotated(Vector3.UP, spread * (float(i) - float(_gulp_orbs - 1) * 0.5))
			_shoot(dir, float(_attack_cfg.get("orb_speed", 7.0)), boss_damage(float(_attack_cfg.get("orb_damage", 36.0))),
					float(_attack_cfg.get("orb_size", 0.9)), float(_attack_cfg.get("orb_life", 6.0)))
		Audio.play("explosion", global_position)
		add_shake_to_heroes(0.4)
		finish_active()


func _shoot(dir: Vector3, speed: float, dmg: float, size: float, life: float) -> void:
	var orb := ProjectileScript.new() as Node3D
	orb.set("direction", dir)
	orb.set("speed", speed)
	orb.set("damage", dmg)
	orb.set("damage_type", "faille")
	orb.set("size", size)
	orb.set("lifetime", life)
	orb.set("knockback_on_player", float(_attack_data("gulp").get("knockback", 9.0)))
	get_parent().add_child(orb)
	orb.global_position = global_position + Vector3(0.0, 1.8, 0.0) + dir * 3.2


## Point de repli le plus loin de la cible parmi les positions de bond (cercle autour du centre de l'arène).
func _far_point() -> Vector3:
	var best := global_position
	var best_dist := -1.0
	for dir: Vector3 in BossZones.star_dirs(deg_to_rad(float(boss.get("hop_start_deg", 90.0))), int(boss.get("hop_points", 3))):
		var point := dir * float(boss.get("hop_radius", 12.0))
		var d := point.distance_to(_player.global_position) if has_target() else 0.0
		if d > best_dist:
			best_dist = d
			best = point
	return Vector3(best.x, global_position.y, best.z)
