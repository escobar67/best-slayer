extends "res://src/gameplay/bosses/boss_base.gd"
## Boss « La Mère-Crachat » (GDD Boss scriptés, refonte 2026-11-18) : « elle noie l'arène ».
##  - Mortier (`mortar`) : cercles verts, les crachats retombent en cloche et laissent des flaques d'acide.
##  - Laser verrouillé (`jet`, refait le 2026-12-10 à la demande de Juan David) : une cible se pose sur UN héros
##    (en coop, un seul des quatre) et le suit, puis se fige ; la gueule chauffe et aspire l'énergie pendant une
##    longue charge, puis un énorme laser horizontal traverse toute l'arène dans cette direction (jusqu'au mur)
##    pendant 2 s : TOUS les héros dans le faisceau sont touchés et éjectés sur le côté (`laser_lock.gd`).
##  - Couvée (`brood`) : pond des œufs qui éclosent en Tireurs s'ils ne sont pas cassés ; un œuf brisé la déséquilibre.
##  - Gorgée (`gulp`, phase 2) : aspire les héros, ravale toutes les flaques et les recrache en gros orbes ; gueule
##    ouverte, les coups venus de face font plus mal.
## Phase 2 à 50 % : mortier plus dense, bond entre trois positions après chaque attaque.
## Toutes les valeurs viennent de `bosses.json > mere_crachat`.

const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")
const EggScript := preload("res://src/gameplay/bosses/boss_egg.gd")
const LaserBeamFx := preload("res://src/vfx/laser_beam_fx.gd")
const LaserLock := preload("res://src/gameplay/bosses/laser_lock.gd")
const FxFollow := preload("res://src/vfx/fx_follow.gd")
const GREEN := Color(0.45, 1.0, 0.35, 0.30)
const PUDDLE_COLOR := Color(0.12, 0.42, 0.12)

var _marks: Array = []
var _spots: Array[Vector3] = []
var _pending: Array = []      # crachats en vol : {"t": secondes restantes, "at": position}
var _bursts: Array = []       # zones d'impact annoncées du mortier en cours
var _puddles: Array = []
var _eggs: Array = []
# Jet
var _lock_hero: Node3D        # héros visé (un seul, même en coop)
var _lock_point := Vector3.ZERO   # point visé au sol : suit le héros, puis figé
var _locked := false
var _jet_time := 0.0
var _jet_hit := {}             # héros touchés : id -> instant du dernier coup (s depuis le tir)
var _jet_dir := Vector3.FORWARD   # direction du tir au sol, figée au verrou
var _jet_len := 0.0               # longueur du faisceau (jusqu'au mur), figée au verrou
var _jet_shake_t := 0.0
var _beam: Node3D
var _reticle: MeshInstance3D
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
			# Un seul héros visé (en coop, l'un des quatre), tiré dans le flux `boss` (déterministe)
			var heroes := living_heroes()
			var idx := LaserLock.pick_index(heroes.size(), rng.float01())
			_lock_hero = heroes[idx] as Node3D if idx >= 0 else null
			var aim := _lock_hero.global_position if _lock_hero != null else global_position + forward() * 8.0
			_lock_point = Vector3(aim.x, 0.0, aim.z)
			_jet_dir = LaserLock.aim_dir(global_position, _lock_point, forward())
			_jet_len = LaserLock.beam_length(_wall_distance(_jet_dir), _attack_cfg)
			_jet_shake_t = 0.0
			_locked = false
			_jet_hit.clear()
			_free_laser()
			var beam_cfg: Dictionary = _attack_cfg.get("beam", {})
			_beam = LaserBeamFx.make(get_parent(), beam_cfg)
			_reticle = LaserBeamFx.make_reticle(get_parent(), _attack_cfg.get("reticle", {}),
					Color(str(beam_cfg.get("color", "#9BFF3C"))))
			var follow := FxFollow.new()
			follow.update = _laser_frame
			_beam.add_child(follow)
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
	if _attack == "jet":
		_lock_tick(t * _windup, delta)
		return
	face(to_player, delta)
	for mark: MeshInstance3D in _marks:
		if _attack == "gulp":   # l'anneau se resserre sur elle
			mark.scale = Vector3.ONE * lerpf(1.0, 0.25, t)
		elif mark != _marks[0] or _attack != "jet":
			BossZones.set_progress(mark, t)


func _on_release(attack_id: String) -> bool:
	match attack_id:
		"mortar":
			for i in _spots.size():
				var spot: Vector3 = _spots[i]
				_pending.append({"t": float(_attack_cfg.get("flight", 0.5)), "at": spot, "first": i == 0})
				_lob(spot, float(_attack_cfg.get("flight", 0.5)), i)
			Audio.play("explosion", global_position)
		"jet":
			_jet_time = 0.0
			BossZones.free_marks(_marks)
			if is_instance_valid(_reticle):
				_reticle.queue_free()
			_reticle = null
			_laser_frame(0.0)
			LaserBeamFx.fire(_beam)
			add_shake_to_heroes(float(_attack_cfg.get("shake", 0.6)))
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
			# Éclaboussure à la taille exacte de la zone (audit des ondes 2026-12-13, P1-17) ; secousse une seule fois
			BossImpactFx.disc(get_parent(), shot["at"], float(_attack_data("mortar").get("radius", 2.2)), boss_id,
					"mortar" if bool(shot.get("first", false)) else "mortar_quiet")
	# Bond entre trois positions (phase 2), une fois par attaque, pendant la récupération
	if _hop_left > 0.0:
		_hop_left = maxf(_hop_left - delta, 0.0)
		var k := 1.0 - _hop_left / float(boss.get("hop_time", 0.8))
		global_position = _hop_from.lerp(_hop_to, k) + Vector3(0.0, sin(k * PI) * float(boss.get("hop_height", 2.5)), 0.0)
		if _hop_left <= 0.0:
			anim_clip = ""
			# Atterrissage d'un crapaud géant (audit des ondes 2026-12-13 P1-16) : bile, poussière humide, son de chair
			# lourde ; aucun dégât (la zone ne change pas)
			BossImpactFx.disc(get_parent(), global_position, float((BossImpactFx.attack_cfg(boss_id, "hop")).get("dust_m",
					3.0)), boss_id, "hop")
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
	_free_laser()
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


## Crachat qui retombe en cloche sur `at` (visuel local). `order` : rang du crachat dans la salve ; les sons d'impact
## s'égrènent (`sound_stagger_s`) au lieu de tomber tous sur la même image (audit des ondes 2026-12-13, P1-17).
func _lob(at: Vector3, flight: float, order := 0) -> void:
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
	tween.tween_callback(glob.queue_free)
	var sound := create_tween()   # pas sur le crachat : il est libéré à l'impact
	sound.tween_interval(flight + float(order) * float(_attack_data("mortar").get("sound_stagger_s", 0.045)))
	sound.tween_callback(func() -> void: Audio.play("boss_impact_mere_crachat", at))


# --- Jet sous pression --------------------------------------------------------------------------------

func _tick_jet(delta: float) -> void:
	_jet_time += delta
	var beam_time := float(_attack_cfg.get("beam_time", 2.0))
	# Tous les héros dans le faisceau, un coup toutes les `tick` s, éjectés sur le côté ; le dash latéral l'évite
	for hero: Node3D in living_heroes():
		if not LaserLock.hits(global_position, _jet_dir, _jet_len, hero.global_position, _attack_cfg):
			continue
		var id := hero.get_instance_id()
		if not LaserLock.can_hit(float(_jet_hit.get(id, -1.0)), _jet_time, _attack_cfg):
			continue
		_jet_hit[id] = _jet_time
		LaserBeamFx.hit_fx(_beam, hero.global_position + Vector3.UP * 1.1)
		var from := hero.global_position - LaserLock.push_dir(global_position, _jet_dir, hero.global_position)
		Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 18.0))), from,
				float(_attack_cfg.get("knockback", 9.0)), enemy_opts({"type": "faille", "area": true, "tag": "jet"}))
	# Le sol tremble tant que le rayon brûle (léger, par à-coups)
	_jet_shake_t -= delta
	if _jet_shake_t <= 0.0:
		_jet_shake_t = 0.1
		add_shake_to_heroes(float(_attack_cfg.get("hold_shake", 0.12)) * LaserLock.fire_envelope(_jet_time, beam_time,
				_attack_cfg.get("beam", {})))
	if _jet_time >= beam_time:
		_free_laser()
		finish_active()


## Distance jusqu'au premier mur dans `dir`, à `beam.wall_ray_height` m du sol (au-dessus des obstacles bas),
## -1 si aucun (couche 1 = décor). Le faisceau s'arrête là.
func _wall_distance(dir: Vector3) -> float:
	if not is_inside_tree():
		return -1.0
	var limit := float(_attack_cfg.get("max_length", 70.0))
	var h := float((_attack_cfg.get("beam", {}) as Dictionary).get("wall_ray_height", 2.2))
	var from := Vector3(global_position.x, h, global_position.z)
	var q := PhysicsRayQueryParameters3D.create(from, from + dir * limit, 1, [get_rid()])
	q.collide_with_areas = false
	var hit := get_world_3d().direct_space_state.intersect_ray(q)
	if hit.is_empty():
		return -1.0
	return Vector2(from.x, from.z).distance_to(Vector2((hit["position"] as Vector3).x, (hit["position"] as Vector3).z))


## Visée (tick physique) : la cible suit le héros visé pendant `lock_time`, puis se fige ; le boss se tourne vers elle.
func _lock_tick(elapsed: float, delta: float) -> void:
	if not _locked:
		if is_instance_valid(_lock_hero) and not bool(_lock_hero.get("_dead")):
			_lock_point = LaserLock.follow(_lock_point, _lock_hero.global_position, delta, _attack_cfg)
		_jet_dir = LaserLock.aim_dir(global_position, _lock_point, _jet_dir)
		if LaserLock.is_locked(elapsed, _attack_cfg):
			_locked = true
			_jet_len = LaserLock.beam_length(_wall_distance(_jet_dir), _attack_cfg)
			Audio.play("bos_mere_crachat_lock", _lock_point)
			# Couloir de tir figé au sol, sur toute la longueur du faisceau : TOUS les héros doivent en sortir
			var front := float(_attack_cfg.get("front", 1.0))
			_marks.append(BossZones.mark_corridor(get_parent(), global_position + _jet_dir * front, _jet_dir,
					maxf(_jet_len - front, 0.5), float(_attack_cfg.get("width", 4.5)), GREEN))
	elif not _marks.is_empty():
		var hold := maxf(LaserLock.dodge_window(_windup, _attack_cfg), 0.01)
		BossZones.set_progress(_marks[-1], (elapsed - float(_attack_cfg.get("lock_time", 1.0))) / hold)
	# La charge fait trembler le sol de plus en plus fort sur la fin
	_jet_shake_t -= delta
	if _jet_shake_t <= 0.0:
		_jet_shake_t = 0.1
		var k := clampf(elapsed / maxf(_windup, 0.01), 0.0, 1.0)
		add_shake_to_heroes(float(_attack_cfg.get("charge_shake", 0.06)) * k * k)
	face(_jet_dir, delta * float(_attack_cfg.get("turn_rate", 6.0)))


## Image affichée (après l'animation, `FxFollow`) : faisceau de la bouche du canon au point visé, charge de la
## gueule pendant la visée, enveloppe du tir, cible au sol. Purement visuel.
func _laser_frame(delta: float) -> void:
	if not is_instance_valid(_beam):
		return
	var beam_cfg: Dictionary = _attack_cfg.get("beam", {})
	# Avant le verrou, le trait de visée passe par le héros visé et file jusqu'au mur
	var length := _jet_len if _locked or state == State.ACTIVE else LaserLock.beam_length(_wall_distance(_jet_dir), _attack_cfg)
	var far := global_position + _jet_dir * length
	far.y = float(beam_cfg.get("far_height", 1.4))
	LaserBeamFx.aim(_beam, _muzzle(_jet_dir, beam_cfg), far, delta)
	if state == State.WINDUP:
		var elapsed := _state_time
		LaserBeamFx.set_charge(_beam, clampf(elapsed / maxf(_windup, 0.01), 0.0, 1.0))
		var rc: Dictionary = _attack_cfg.get("reticle", {})
		var k := clampf(elapsed / maxf(float(_attack_cfg.get("lock_time", 1.0)), 0.01), 0.0, 1.0)
		var radius := lerpf(float(rc.get("radius_start", 3.4)), float(rc.get("radius_lock", 1.5)), k * k * (3.0 - 2.0 * k))
		# Cible verticale au niveau du buste du héros visé (pas au sol : on comprend qu'il tire droit)
		var at := Vector3(_lock_point.x, float(rc.get("height", 1.3)), _lock_point.z)
		LaserBeamFx.set_reticle(_reticle, at, radius, 1.0 if _locked else 0.0, minf(elapsed * 6.0, 1.0))
	elif state == State.ACTIVE:
		LaserBeamFx.set_fire(_beam, LaserLock.fire_envelope(_jet_time, float(_attack_cfg.get("beam_time", 2.0)),
				beam_cfg))


func _free_laser() -> void:
	if is_instance_valid(_beam):
		_beam.queue_free()
	_beam = null
	if is_instance_valid(_reticle):
		_reticle.queue_free()
	_reticle = null


## Bouche du canon telle que le modèle l'affiche (os `beam.muzzle_bone`), sinon la bouche des données.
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
