extends "res://src/gameplay/bosses/boss_base.gd"
## Boss « Le Contremaître » (GDD Boss scriptés, refonte 2026-11-18) : « le chantier te tombe dessus ».
##  - Grappin (`hook`) : ligne rouge, le crochet part. Touché : le héros est tiré devant lui puis reçoit un coup de
##    pilon dont on sort au dash. Raté : crochet planté, il reste ancré → grosse fenêtre de punition.
##  - Marche du pilon (`pilon`) : cercles rouges successifs devant lui, il avance entre chaque ; le dernier impact
##    lance une onde en anneau à SAUTER.
##  - Moulinet (`chain`) : la chaîne balaie une couronne à ras du sol ; se coller à lui, sortir, ou sauter.
##  - Coulée (`furnace`, phase 2) : couloirs de feu en étoile, puis il est essoufflé, fourneau ouvert (dégâts ×).
## Phase 2 à 50 % : il siffle des Faucheurs, le pilon frappe une fois de plus, un grappin raté peut finir en moulinet.
## Toutes les valeurs viennent de `bosses.json > contremaitre > attacks`.

const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const GrappinChaine := preload("res://src/gameplay/bosses/grappin_chaine.gd")
const CouleeFx := preload("res://src/vfx/coulee_fx.gd")
const RED := Color(1.0, 0.15, 0.1, 0.30)
const ORANGE := Color(1.0, 0.54, 0.12, 0.30)

var _marks: Array = []
# Grappin
var _hook: Node3D
var _link: MeshInstance3D
## Chaîne du modèle qui porte le crochet (grappin_chaine.gd), null sur un modèle sans chaîne : crochet primitif.
var _grappin: Node
var _hook_dir := Vector3.FORWARD
var _hook_from := Vector3.ZERO
var _hook_dist := 0.0
var _hook_step := ""   # fly, pull, slam, anchored
var _step_time := 0.0
var _hooked: Node3D
# Marche du pilon
var _pilon_done := 0
var _pilon_wait := 0.0
## Durée de l'attente de l'impact en cours (jauge du télégraphe)
var _pilon_span := 0.5
var _pilon_center := Vector3.ZERO
# Moulinet
var _chain_time := 0.0
var _chain_angle := 0.0
var _chain_hits := {}
# Coulée
var _lanes: Array[Vector3] = []
var _burn_left := 0.0
var _burn_tick := 0.0
var _spent_left := 0.0
var _coulee: Node3D
var _coulee_t := 0.0
## Clip imposé au modèle (boss_model.gd) : `spent` pendant l'essoufflement qui suit la Coulée, sinon "".
var anim_clip := ""
## Durée (s) sur laquelle le clip imposé est joué.
var anim_clip_time := 1.6


func _attack_data(id: String) -> Dictionary:
	return (boss.get("attacks", {}) as Dictionary).get(id, {})


## Hors de portée de toutes ses attaques, il presse le pas : on ne le promène pas à distance.
func _idle_move(to_player: Vector3, dist: float) -> Vector3:
	var rush := float(boss.get("rush_speed_mult", 2.2)) if dist > float(boss.get("rush_range", 15.0)) else 1.0
	return to_player / maxf(dist, 0.01) * move_speed * rush


func _on_windup_start(attack_id: String) -> void:
	BossZones.free_marks(_marks)
	var here := global_position
	match attack_id:
		"hook":
			_hook_dir = player_offset().normalized() if has_target() else forward()
			_marks.append(BossZones.mark_corridor(get_parent(), here, _hook_dir, float(_attack_cfg.get("range", 14.0)),
					float(_attack_cfg.get("width", 1.4)), RED))
		"pilon":
			_pilon_center = _pilon_target()
			_marks.append(BossZones.mark_sector(get_parent(), _pilon_center, 0.0, TAU, 0.0,
					float(_attack_cfg.get("radius", 3.5)), RED))
		"chain":
			_marks.append(BossZones.mark_sector(get_parent(), here, 0.0, TAU, float(_attack_cfg.get("inner", 4.0)),
					float(_attack_cfg.get("outer", 9.0)), RED))
		"furnace":
			_lanes = BossZones.star_dirs(Rng.stream("boss").range_f(0.0, TAU), int(_attack_cfg.get("lanes", 5)))
			for dir: Vector3 in _lanes:
				_marks.append(BossZones.mark_corridor(get_parent(), here + dir * float(_attack_cfg.get("start", 1.7)),
						dir, float(_attack_cfg.get("length", 12.0)), float(_attack_cfg.get("width", 1.8)), ORANGE))


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	face(_hook_dir if _attack == "hook" else to_player, delta)
	for mark: MeshInstance3D in _marks:
		BossZones.set_progress(mark, t)


func _on_release(attack_id: String) -> bool:
	match attack_id:
		"hook":
			BossZones.free_marks(_marks)
			_hook_from = global_position + Vector3(0.0, float(_attack_cfg.get("height", 1.4)), 0.0)
			_hook_dist = 0.0
			_hook_step = "fly"
			_hooked = null
			_spawn_hook()
		"pilon":
			_pilon_done = 0
			_pilon_strike()
		"chain":
			_chain_time = 0.0
			_chain_angle = atan2(forward().z, forward().x)
			_chain_hits.clear()
			# La vraie chaîne du modèle balaie l'anneau (le coup se décide toujours sur l'angle, au sol)
			_grappin = GrappinChaine.find(self)
			_place_whirl()
		"furnace":
			_burn_left = float(_attack_cfg.get("burn_time", 2.0))
			_burn_tick = 0.0
			# Les couloirs du télégraphe cèdent la place à la fonte elle-même
			BossZones.free_marks(_marks)
			_burn(boss_damage(float(_attack_cfg.get("damage", 30.0))), float(_attack_cfg.get("knockback", 8.0)))
			# Double coup de poings au sol : la fonte jaillit en étoile depuis ses pieds
			var molten := Color(str(_attack_cfg.get("molten_color", "#FF7A1A")))
			_free_coulee()
			_coulee = CouleeFx.make(get_parent(), global_position, _lanes, float(_attack_cfg.get("start", 1.7)),
					float(_attack_cfg.get("length", 12.0)), float(_attack_cfg.get("width", 1.8)), molten)
			_coulee_t = 0.0
			CouleeFx.burst(get_parent(), global_position, _lanes, molten)
			Audio.play("boss_slam", global_position)
			add_shake_to_heroes(0.6)
	# Un pilon à un seul impact a déjà terminé l'attaque dans _pilon_strike
	return attack_id != "pilon" or _pilon_wait >= 0.0


func _active_tick(delta: float) -> Vector3:
	match _attack:
		"hook", "pilon" when _hook_step != "":
			_tick_hook(delta)
		"pilon":
			return _tick_pilon(delta)
		"chain":
			_tick_chain(delta)
		"furnace":
			_burn_left -= delta
			_burn_tick -= delta
			_coulee_t += delta
			CouleeFx.advance(_coulee, _coulee_t, _burn_left / maxf(float(_attack_cfg.get("burn_time", 2.0)), 0.01), delta,
					float(_attack_cfg.get("flow_time", 0.18)))
			if _burn_tick <= 0.0:
				_burn_tick = float(_attack_cfg.get("tick", 0.5))
				_burn(boss_damage(float(_attack_cfg.get("burn_dps", 16.0))) * _burn_tick, 0.0)
			if _burn_left <= 0.0:
				BossZones.free_marks(_marks)
				_spent_left = float(_attack_cfg.get("exhausted", 1.5))
				_free_coulee()
				# Essoufflé : il s'affaisse, poings au sol, le temps de la fenêtre de punition
				anim_clip = "spent"
				anim_clip_time = _spent_left
				finish_active(_spent_left)
	return Vector3.ZERO


func _boss_tick(delta: float) -> void:
	_spent_left = maxf(_spent_left - delta, 0.0)
	if _spent_left <= 0.0 and anim_clip == "spent":
		anim_clip = ""
	_place_link()


## Essoufflé après la Coulée : fourneau ouvert, il encaisse davantage.
func incoming_multiplier(packet: RefCounted) -> float:
	var exposed := float(_attack_data("furnace").get("exposed_mult", 1.5)) if _spent_left > 0.0 else 1.0
	return super.incoming_multiplier(packet) * exposed


func _on_phase_changed(new_phase: int) -> void:
	if new_phase != 2:
		return
	var director := get_parent()
	var count := int(boss.get("phase2_adds", 2))
	for i in count:
		var a := TAU * float(i) / float(maxi(count, 1))
		if director.has_method("spawn_boss_add"):
			director.call("spawn_boss_add", str(boss.get("phase2_add_type", "faucheur")),
					global_position + Vector3(cos(a), 0.0, sin(a)) * float(boss.get("phase2_add_distance", 6.0)))


func _cleanup_effects() -> void:
	BossZones.free_marks(_marks)
	_free_coulee()
	anim_clip = ""
	_clear_hook()
	_hook_step = ""
	_burn_left = 0.0


# --- Grappin ------------------------------------------------------------------------------------------

func _tick_hook(delta: float) -> void:
	var cfg := _attack_data("hook")
	_step_time += delta
	match _hook_step:
		"fly":
			var before := _hook_from + _hook_dir * _hook_dist
			_hook_dist = minf(_hook_dist + float(cfg.get("speed", 30.0)) * delta, float(cfg.get("range", 14.0)))
			var after := _hook_from + _hook_dir * _hook_dist
			_place_hook(after)
			for hero in HitQuery.sweep(get_world_3d(), before, after, float(cfg.get("width", 1.4)) * 0.5,
					HitQuery.LAYER_HERO, [self]):
				if Combat.hit(hero, boss_damage(float(cfg.get("damage", 12.0))), global_position, 0.0,
						enemy_opts({"tag": "hook"})) > 0:
					_hooked = hero
					_set_hook_step("pull")
					return
			if _hook_dist >= float(cfg.get("range", 14.0)):
				Audio.play("boss_slam", after)
				_set_hook_step("anchored")
		"pull":
			if not is_instance_valid(_hooked) or not living_heroes().has(_hooked):
				_end_hook(false)
				return
			var to_boss := global_position - _hooked.global_position
			to_boss.y = 0.0
			if to_boss.length() <= float(cfg.get("pull_to", 3.0)) or _step_time >= float(cfg.get("pull_max_time", 1.0)):
				# Le coup de pilon qui suit : le modèle joue `attack_pilon`, les valeurs restent celles du grappin
				_attack = "pilon"
				_pilon_center = Vector3(_hooked.global_position.x, 0.0, _hooked.global_position.z)
				_marks.append(BossZones.mark_sector(get_parent(), _pilon_center, 0.0, TAU, 0.0,
						float(_attack_data("pilon").get("radius", 3.5)), Color(RED, 0.6)))
				_clear_hook()
				_set_hook_step("slam")
				return
			if _hooked is CharacterBody3D:
				(_hooked as CharacterBody3D).move_and_collide(to_boss.normalized() * float(cfg.get("pull_speed", 22.0)) * delta)
			_place_hook(_hooked.global_position + Vector3(0.0, 1.0, 0.0))
		"slam":
			var wait := maxf(float(cfg.get("slam_windup", 0.5)), float(GameData.get_domain("bosses").get("min_telegraph", 0.5)))
			for mark: MeshInstance3D in _marks:
				BossZones.set_progress(mark, _step_time / wait)
			if _step_time >= wait:
				_impact(_pilon_center, _attack_data("pilon"))
				_end_hook(false)
		"anchored":
			if _step_time >= float(cfg.get("anchor_time", 1.6)):
				_end_hook(phase >= 2 and Rng.stream("boss").chance(float(cfg.get("chain_chance", 0.5))))


func _set_hook_step(step: String) -> void:
	_hook_step = step
	_step_time = 0.0


func _end_hook(chain_next: bool) -> void:
	BossZones.free_marks(_marks)
	_clear_hook()
	_hook_step = ""
	if chain_next and has_target():
		_begin_attack("chain")
	else:
		finish_active()


func _spawn_hook() -> void:
	_clear_hook()
	# Le robot lance le crochet de son modèle : la chaîne part du poing gauche et s'allonge jusqu'au point du crochet
	_grappin = GrappinChaine.find(self)
	if _grappin != null:
		_grappin.call("reach", _hook_from)
		return
	_hook = BossZones.prop(boss, "hook", func() -> Node3D:
		var box := BoxMesh.new()
		box.size = Vector3(0.5, 0.5, 1.2)
		return BossZones.primitive(box, Color(0.55, 0.55, 0.58)))
	get_parent().add_child(_hook)
	var bar := CylinderMesh.new()
	bar.top_radius = 0.07
	bar.bottom_radius = 0.07
	bar.height = 1.0
	_link = BossZones.primitive(bar, Color(0.35, 0.35, 0.38))
	get_parent().add_child(_link)
	_place_hook(_hook_from)


func _place_hook(at: Vector3) -> void:
	if is_instance_valid(_grappin):
		_grappin.call("reach", at)
		return
	if not is_instance_valid(_hook):
		return
	_hook.global_position = at
	_hook.rotation.y = atan2(-_hook_dir.x, -_hook_dir.z)
	_place_link()


## Chaîne du grappin : une barre étirée entre le bras et le crochet (visuel local).
func _place_link() -> void:
	if not is_instance_valid(_link) or not is_instance_valid(_hook):
		return
	var from := global_position + Vector3(0.0, float(_attack_data("hook").get("height", 1.4)) + 1.6, 0.0)
	var to := _hook.global_position
	var span := to - from
	if span.length() < 0.05:
		return
	_link.global_position = (from + to) * 0.5
	# Étirée le long de son propre axe (scaled() étirerait sur l'axe vertical du monde)
	_link.global_basis = Basis(Quaternion(Vector3.UP, span.normalized())) * Basis.from_scale(Vector3(1.0, span.length(), 1.0))


func _clear_hook() -> void:
	for node: Variant in [_hook, _link]:
		if is_instance_valid(node):
			(node as Node).queue_free()
	_hook = null
	_link = null
	if is_instance_valid(_grappin):
		_grappin.call("retract")
	_grappin = null


# --- Marche du pilon ----------------------------------------------------------------------------------

func _pilon_target() -> Vector3:
	var at := global_position + forward() * float(_attack_data("pilon").get("reach", 4.0))
	return Vector3(at.x, 0.0, at.z)


func _pilon_strike() -> void:
	var cfg := _attack_data("pilon")
	BossZones.free_marks(_marks)
	_impact(_pilon_center, cfg)
	_pilon_done += 1
	var hits := int(cfg.get("hits_phase2" if phase >= 2 else "hits", 3))
	if _pilon_done >= hits:
		spawn_shockwave(float(cfg.get("ring_start", 2.0)), float(cfg.get("ring_end", 11.0)), float(cfg.get("ring_time", 0.9)),
				float(cfg.get("ring_width", 1.0)), boss_damage(float(cfg.get("ring_damage", 24.0))),
				float(cfg.get("jump_height", 0.6)))
		_pilon_wait = -1.0
		# Appelé depuis la fin de préparation (pilon à un seul impact), c'est la base qui termine l'attaque
		if state == State.ACTIVE:
			finish_active()
		return
	_pilon_wait = maxf(float(cfg.get("interval", 0.55)), float(GameData.get_domain("bosses").get("min_telegraph", 0.5)))
	_pilon_span = _pilon_wait


func _tick_pilon(delta: float) -> Vector3:
	var cfg := _attack_data("pilon")
	if _marks.is_empty():
		# Il avance d'un pas vers sa cible, puis annonce l'impact suivant là où il regarde
		if has_target():
			face(player_offset(), delta * 3.0)
		_pilon_center = _pilon_target()
		_marks.append(BossZones.mark_sector(get_parent(), _pilon_center, 0.0, TAU, 0.0, float(cfg.get("radius", 3.5)),
				Color(RED, 0.5)))
	_pilon_wait -= delta
	if not _marks.is_empty():
		BossZones.set_progress(_marks[0], 1.0 - _pilon_wait / maxf(_pilon_span, 0.01))
	if _pilon_wait <= 0.0:
		_pilon_strike()
		return Vector3.ZERO
	# La marque suit le pas : l'impact tombe toujours devant lui
	_pilon_center = _pilon_target()
	(_marks[0] as Node3D).global_position = Vector3(_pilon_center.x, BossZones.MARK_HEIGHT, _pilon_center.z)
	return forward() * float(cfg.get("step_speed", 3.5)) if _pilon_wait > float(cfg.get("plant_time", 0.25)) else Vector3.ZERO


func _impact(center: Vector3, cfg: Dictionary) -> void:
	var radius := float(cfg.get("radius", 3.5))
	for hero in HitQuery.disc(get_world_3d(), center, radius, HitQuery.LAYER_HERO, [self]):
		Combat.hit(hero, boss_damage(float(cfg.get("damage", 26.0))), center, float(cfg.get("knockback", 10.0)),
				enemy_opts({"area": true, "tag": "pilon"}))
	Fx.ring(get_parent(), center, radius, Color(1.0, 0.3, 0.15, 0.9))
	Audio.play("boss_slam", center)
	add_shake_to_heroes(0.5)
	on_attack_performed(center)


# --- Moulinet -----------------------------------------------------------------------------------------

func _tick_chain(delta: float) -> void:
	var turn_time := float(_attack_cfg.get("turn_time", 0.9))
	var before := _chain_angle
	_chain_time += delta
	_chain_angle += TAU / turn_time * delta
	var turn := int(_chain_time / turn_time)
	for hero: Node3D in living_heroes():
		if not BossZones.in_annulus(hero.global_position, global_position, float(_attack_cfg.get("inner", 4.0)),
				float(_attack_cfg.get("outer", 9.0))) or hero.global_position.y >= float(_attack_cfg.get("jump_height", 0.6)):
			continue
		var rel := hero.global_position - global_position
		var crossed := fposmod(atan2(rel.z, rel.x) - before, TAU) <= _chain_angle - before
		if crossed and int(_chain_hits.get(hero.get_instance_id(), -1)) < turn:
			_chain_hits[hero.get_instance_id()] = turn
			Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 22.0))), global_position,
					float(_attack_cfg.get("knockback", 12.0)), enemy_opts({"area": true, "tag": "chain"}))
	_place_whirl()
	if _chain_time >= turn_time * float(_attack_cfg.get("turns", 2)):
		BossZones.free_marks(_marks)
		_clear_hook()
		finish_active()


## Bout de la chaîne du modèle sur l'angle du moulinet, au bord extérieur de l'anneau et à ras du sol.
func _place_whirl() -> void:
	if not is_instance_valid(_grappin):
		return
	var dir := Vector3(cos(_chain_angle), 0.0, sin(_chain_angle))
	var reach := float(_attack_cfg.get("outer", 9.0)) * float(_attack_cfg.get("chain_reach", 0.95))
	_grappin.call("reach", global_position + dir * reach + Vector3(0.0, float(_attack_cfg.get("chain_height", 0.35)), 0.0))


# --- Coulée -------------------------------------------------------------------------------------------

func _burn(amount: float, knockback: float) -> void:
	for hero: Node3D in living_heroes():
		for dir: Vector3 in _lanes:
			if BossZones.in_corridor(hero.global_position, global_position + dir * float(_attack_cfg.get("start", 1.7)),
					dir, float(_attack_cfg.get("length", 12.0)), float(_attack_cfg.get("width", 1.8)) * 0.5):
				Combat.hit(hero, amount, global_position, knockback,
						enemy_opts({"type": "feu", "area": true, "soft": knockback <= 0.0, "tag": "furnace"}))
				break


func _free_coulee() -> void:
	if is_instance_valid(_coulee):
		_coulee.queue_free()
	_coulee = null
