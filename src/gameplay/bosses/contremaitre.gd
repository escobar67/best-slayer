extends "res://src/gameplay/bosses/boss_base.gd"
## Boss « Le Contremaître » (GDD Boss scriptés, refonte 2026-11-18) : « le chantier te tombe dessus ».
##  - Grappin (`hook`) : ligne rouge, le crochet part. Touché : le héros est tiré devant lui puis reçoit un coup de
##    pilon dont on sort au dash. Raté : crochet planté, il reste ancré → grosse fenêtre de punition.
##  - Marche du pilon (`pilon`) : cercles rouges successifs devant lui, il avance entre chaque ; le dernier impact
##    lance une onde en anneau à SAUTER.
##  - Moulinet (`chain`) : la chaîne balaie une couronne à ras du sol ; se coller à lui, sortir, ou sauter.
##  - Coulée (`furnace`, phase 2) : couloirs de feu en étoile, puis il est essoufflé, fourneau ouvert (dégâts ×).
##  - Bélier (`ram`, audit AAA point 14) : couloir rouge jusqu'au mur, il traverse l'arène ; au mur, onde à sauter puis
##    il reste coincé (punition). Phase 2 : il repart une seconde fois vers le héros.
##  - Chute de la presse (`leap`, phase 2) : il saute très haut et retombe sur la zone qui suivait le héros.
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
# Bélier
var _ram_dir := Vector3.FORWARD
var _ram_from := Vector3.ZERO
var _ram_len := 0.0
var _ram_step := ""   # run, retarget
var _ram_left := 0
var _ram_hits := {}
var _ram_stall := 0
var _stuck_left := 0.0
## Masque de collision d'avant la charge (-1 : pas de charge) : il fonce à travers ses propres sbires, pas à travers le décor.
var _ram_mask := -1
# Chute de la presse
var _leap_from := Vector3.ZERO
var _leap_to := Vector3.ZERO
var _leap_t := -1.0
var _leap_whistled := false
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
		"ram":
			_ram_left = int(_attack_cfg.get("charges_phase2" if phase >= 2 else "charges", 1))
			_aim_ram()
		"leap":
			_leap_to = _leap_target()
			_marks.append(BossZones.mark_sector(get_parent(), _leap_to, 0.0, TAU, 0.0,
					float(_attack_cfg.get("radius", 4.5)), RED))
		"furnace":
			_lanes = BossZones.star_dirs(Rng.stream("boss").range_f(0.0, TAU), int(_attack_cfg.get("lanes", 5)))
			for dir: Vector3 in _lanes:
				_marks.append(BossZones.mark_corridor(get_parent(), here + dir * float(_attack_cfg.get("start", 1.7)),
						dir, float(_attack_cfg.get("length", 12.0)), float(_attack_cfg.get("width", 1.8)), ORANGE))


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	match _attack:
		"hook":
			face(_hook_dir, delta)
		"ram":
			face(_ram_dir, delta)
		"leap":
			# La zone d'atterrissage suit le héros, puis se fige : le reste de la préparation sert à en sortir
			if t <= float(_attack_cfg.get("follow_share", 0.6)) and has_target():
				_leap_to = _leap_target()
				if not _marks.is_empty() and is_instance_valid(_marks[0]):
					(_marks[0] as Node3D).global_position = Vector3(_leap_to.x, BossZones.MARK_HEIGHT, _leap_to.z)
			face(_leap_to - global_position, delta)
		_:
			face(to_player, delta)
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
		"ram":
			_start_ram_run()
		"leap":
			BossZones.free_marks(_marks)
			_marks.append(BossZones.mark_sector(get_parent(), _leap_to, 0.0, TAU, 0.0,
					float(_attack_cfg.get("radius", 4.5)), Color(RED, 0.6)))
			BossZones.set_progress(_marks[0], 1.0)
			_leap_from = global_position
			_leap_t = 0.0
			_leap_whistled = false
			add_shake_to_heroes(0.3)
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
			BossImpactFx.disc(get_parent(), global_position, float(_attack_cfg.get("start", 1.7)), boss_id, "furnace")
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
		"ram":
			return _tick_ram(delta)
		"leap":
			_tick_leap(delta)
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
	_stuck_left = maxf(_stuck_left - delta, 0.0)
	if _spent_left <= 0.0 and _stuck_left <= 0.0 and anim_clip == "spent":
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
	_ram_step = ""
	_stuck_left = 0.0
	_restore_mask()
	if _leap_t >= 0.0:
		# Étourdi en plein saut : il retombe là où il est, au sol
		global_position = Vector3(global_position.x, _leap_from.y, global_position.z)
	_leap_t = -1.0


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
				Audio.play("boss_grappin_plante", after)   # clang sec du crochet (audit des ondes 2026-12-13 P0-6)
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
	var hits := int(cfg.get("hits_phase2" if phase >= 2 else "hits", 3))
	_impact(_pilon_center, cfg, "pilon_final" if _pilon_done + 1 >= hits else "pilon")
	_pilon_done += 1
	if _pilon_done >= hits:
		# L'onde naît sous le boss (zone inchangée, audit 2026-12-13 P1-20) : un coup de talon visible à son pied la fait partir
		BossImpactFx.disc(get_parent(), Vector3(global_position.x, 0.0, global_position.z),
				float(cfg.get("ring_start", 2.0)), boss_id, "pilon_stomp")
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


## Coup au sol en disque (pilon, chute) ; `feel` = attaque dont l'impact, le son et la secousse sont joués
## (`feedback.json > boss_impacts > attacks > contremaitre.<feel>`).
func _impact(center: Vector3, cfg: Dictionary, feel := "pilon") -> void:
	var radius := float(cfg.get("radius", 3.5))
	for hero in HitQuery.disc(get_world_3d(), center, radius, HitQuery.LAYER_HERO, [self]):
		Combat.hit(hero, boss_damage(float(cfg.get("damage", 26.0))), center, float(cfg.get("knockback", 10.0)),
				enemy_opts({"area": true, "tag": "pilon"}))
	# Impact à la taille EXACTE de la zone qui frappe (audit des ondes 2026-12-13 P0-1 : la flaque Fx.ring débordait
	# de 2,5 fois le rayon)
	BossImpactFx.disc(get_parent(), center, radius, boss_id, feel)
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


# --- Bélier -------------------------------------------------------------------------------------------

## Vise le héros (ou devant lui) et pose le couloir jusqu'au mur : la charge suit exactement ce couloir.
func _aim_ram() -> void:
	BossZones.free_marks(_marks)
	var to := player_offset() if has_target() else forward()
	to.y = 0.0
	_ram_dir = to.normalized() if to.length() > 0.01 else forward()
	_ram_from = Vector3(global_position.x, 0.0, global_position.z)
	_ram_len = ram_length(_ram_from, _ram_dir, _wall_distance(_ram_dir), arena_edge, _attack_cfg)
	_marks.append(BossZones.mark_corridor(get_parent(), global_position, _ram_dir, _ram_len,
			float(_attack_cfg.get("width", 4.0)), RED))


## Longueur de la charge (m) depuis `from` dans `dir` : jusqu'au mur (`wall` m, -1 = aucun) ou au bord du carré de
## demi-côté `edge`, moins `wall_margin`, bornée à [min_length, max_length]. Pure.
## Exemple : depuis le centre vers +x, edge 30, sans mur, marge 2,5 → 27,5.
static func ram_length(from: Vector3, dir: Vector3, wall: float, edge: float, cfg: Dictionary) -> float:
	var reach := float(cfg.get("max_length", 40.0))
	if wall >= 0.0:
		reach = minf(reach, wall)
	for axis: int in [0, 2]:
		var d := dir[axis]
		if absf(d) > 0.001:
			reach = minf(reach, (edge * signf(d) - from[axis]) / d)
	return clampf(reach - float(cfg.get("wall_margin", 2.5)), float(cfg.get("min_length", 10.0)),
			float(cfg.get("max_length", 40.0)))


## Distance jusqu'au premier décor (couche 1) dans `dir`, à `wall_ray_height` m du sol ; -1 si aucun.
func _wall_distance(dir: Vector3) -> float:
	if not is_inside_tree():
		return -1.0
	var from := Vector3(global_position.x, float(_attack_cfg.get("wall_ray_height", 1.0)), global_position.z)
	var q := PhysicsRayQueryParameters3D.create(from, from + dir * float(_attack_cfg.get("max_length", 40.0)), 1, [get_rid()])
	q.collide_with_areas = false
	var hit := get_world_3d().direct_space_state.intersect_ray(q)
	if hit.is_empty():
		return -1.0
	var at: Vector3 = hit["position"]
	return Vector2(from.x, from.z).distance_to(Vector2(at.x, at.z))


func _start_ram_run() -> void:
	_ram_step = "run"
	_ram_hits.clear()
	_ram_stall = 0
	_ram_from = Vector3(global_position.x, 0.0, global_position.z)
	if _ram_mask < 0:
		_ram_mask = collision_mask
	# Charge : seulement le décor (et, en Débordement, les barrières de la fosse, couche 32 : il ne sort pas par les Brèches)
	collision_mask = 1 | (_ram_mask & 32)
	for mark: MeshInstance3D in _marks:
		BossZones.set_progress(mark, 1.0)
	Audio.play("boss_charge_depart", global_position)   # jet de vapeur, plus l'impact générique (audit P0-6)


func _tick_ram(delta: float) -> Vector3:
	var cfg := _attack_data("ram")
	if _ram_step == "retarget":
		_step_time += delta
		for mark: MeshInstance3D in _marks:
			BossZones.set_progress(mark, _step_time / maxf(float(cfg.get("retarget_windup", 0.6)), 0.01))
		face(_ram_dir, delta * 2.0)
		if _step_time >= maxf(float(cfg.get("retarget_windup", 0.6)), float(GameData.get_domain("bosses").get("min_telegraph", 0.5))):
			_start_ram_run()
		return Vector3.ZERO
	if _ram_step != "run":
		return Vector3.ZERO
	face(_ram_dir, delta * 4.0)
	var here := Vector3(global_position.x, 0.0, global_position.z)
	var along := (here - _ram_from).dot(_ram_dir)
	# Son corps percute tout héros sur son passage, une fois par charge, et l'éjecte sur le côté
	var half := float(cfg.get("width", 4.0)) * 0.5
	for hero in HitQuery.disc(get_world_3d(), here, half, HitQuery.LAYER_HERO, [self]):
		if _ram_hits.has(hero.get_instance_id()):
			continue
		var rel := hero.global_position - here
		var side := rel - _ram_dir * rel.dot(_ram_dir)
		side.y = 0.0
		var push_from := hero.global_position - (side.normalized() if side.length() > 0.05 else _ram_dir.cross(Vector3.UP)) * 1.0
		if Combat.hit(hero, boss_damage(float(cfg.get("damage", 34.0))), push_from, float(cfg.get("knockback", 14.0)),
				enemy_opts({"tag": "ram"})) > 0:
			_ram_hits[hero.get_instance_id()] = true
			add_shake_to_heroes(0.35)
	# Bloqué par un obstacle bas : il s'y écrase aussi (on peut l'arrêter avec le décor)
	var moved := Vector2(velocity.x, velocity.z).length()
	_ram_stall = _ram_stall + 1 if is_on_wall() and moved < float(cfg.get("speed", 19.0)) * 0.3 else 0
	if along >= _ram_len - 0.2 or _ram_stall >= 3:
		_ram_crash(cfg)
		return Vector3.ZERO
	return _ram_dir * float(cfg.get("speed", 19.0))


func _ram_crash(cfg: Dictionary) -> void:
	BossZones.free_marks(_marks)
	_restore_mask()
	# Le mur encaisse (audit P1-18) : éclats de pierre, poussière qui retombe, étincelles sur l'avant du robot
	BossImpactFx.wall(get_parent(), global_position + _ram_dir * float(cfg.get("width", 4.0)) * 0.5, -_ram_dir, boss_id)
	BossImpactFx.disc(get_parent(), global_position, 1.5, boss_id, "ram_crash")
	spawn_shockwave(1.5, float(cfg.get("crash_ring_end", 8.0)), float(cfg.get("crash_ring_time", 0.6)),
			float(cfg.get("crash_ring_width", 1.0)), boss_damage(float(cfg.get("crash_ring_damage", 18.0))),
			float(cfg.get("jump_height", 0.6)))
	on_attack_performed(global_position)
	_ram_left -= 1
	if _ram_left > 0 and has_target():
		_aim_ram()
		_ram_step = "retarget"
		_step_time = 0.0
		Audio.play_boss_telegraph(boss_id, global_position)
		return
	_ram_step = ""
	# Coincé contre le mur, sonné : la fenêtre de punition
	_stuck_left = float(cfg.get("stuck", 1.4))
	anim_clip = "spent"
	anim_clip_time = _stuck_left
	finish_active(_stuck_left)


# --- Chute de la presse -------------------------------------------------------------------------------

## Point d'atterrissage : sous le héros visé, gardé dans l'arène (carré de demi-côté arena_edge, moins le rayon).
func _leap_target() -> Vector3:
	var at := _player.global_position if has_target() else global_position + forward() * 8.0
	var limit := arena_edge - float(_attack_data("leap").get("radius", 4.5))
	return Vector3(clampf(at.x, -limit, limit), 0.0, clampf(at.z, -limit, limit))


## Hauteur (m) du saut à la part `k` (0..1) de son vol, pour un sommet `height`. Pure.
## Grammaire de chute (audit ondes 2026-12-13, P1-15) : montée qui ralentit jusqu'au sommet (`rise` du vol), sommet tenu
## (`hold`), puis chute qui accélère (parabole : vitesse maximale au contact). Même durée de vol, donc même instant d'impact.
static func leap_height(k: float, height: float, rise := 0.4, hold := 0.2) -> float:
	k = clampf(k, 0.0, 1.0)
	rise = clampf(rise, 0.05, 0.9)
	hold = clampf(hold, 0.0, 0.9 - rise)
	if k <= rise:
		return sin(k / rise * PI * 0.5) * height
	if k <= rise + hold:
		return height
	var f := (k - rise - hold) / maxf(1.0 - rise - hold, 0.01)
	return (1.0 - f * f) * height


## Part horizontale du trajet à la part `k` du vol : le boss arrive au-dessus de la zone au sommet, puis tombe droit. Pure.
static func leap_glide(k: float, rise := 0.4, hold := 0.2) -> float:
	return smoothstep(0.0, 1.0, clampf(k / maxf(rise + hold * 0.5, 0.05), 0.0, 1.0))


func _tick_leap(delta: float) -> void:
	if _leap_t < 0.0:
		return
	var cfg := _attack_data("leap")
	var air := maxf(float(cfg.get("air_time", 1.0)), 0.1)
	_leap_t += delta
	var k := clampf(_leap_t / air, 0.0, 1.0)
	var ground := Vector3(_leap_to.x, _leap_from.y, _leap_to.z)
	var rise := float(cfg.get("rise_share", 0.4))
	var hold := float(cfg.get("hold_share", 0.2))
	global_position = _leap_from.lerp(ground, leap_glide(k, rise, hold)) \
			+ Vector3.UP * leap_height(k, float(cfg.get("height", 7.0)), rise, hold)
	# Sifflement de la masse qui tombe, avant le contact (comme à son arrivée)
	if not _leap_whistled and _leap_t >= air - float(cfg.get("whistle_lead_s", 0.6)):
		_leap_whistled = true
		Audio.play("crachat_chute", ground + Vector3.UP * 6.0)
	velocity = Vector3.ZERO
	for mark: MeshInstance3D in _marks:
		BossZones.set_progress(mark, 1.0)
	if k < 1.0:
		return
	_leap_t = -1.0
	global_position = ground
	BossZones.free_marks(_marks)
	_impact(_leap_to, cfg, "leap")
	spawn_shockwave(float(cfg.get("ring_start", 4.0)), float(cfg.get("ring_end", 14.0)), float(cfg.get("ring_time", 0.9)),
			float(cfg.get("ring_width", 1.0)), boss_damage(float(cfg.get("ring_damage", 22.0))),
			float(cfg.get("jump_height", 0.6)))
	finish_active()


func _restore_mask() -> void:
	if _ram_mask >= 0:
		collision_mask = _ram_mask
	_ram_mask = -1
