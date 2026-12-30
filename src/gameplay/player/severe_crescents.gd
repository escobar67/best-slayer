extends RefCounted
## Croissants de Sévère. Les fragments visibles suivent les mêmes trajectoires que les requêtes de collision.
##
## Nombre sans limite (2 + `crescent_count_add`). Au repos, ils tournent autour d'elle en chaîne, les uns derrière
## les autres, sur des motifs qui s'enchaînent (au-dessus des épaules, autour de la taille, en huit) : bloc
## `orbit` de `assets/data/heroes/severe.json`. Un clic gauche lance UN croissant (décision du créateur, 2026-11-12),
## à gauche puis à droite en alternance, en s'écartant ; quand tous sont partis, le clic suivant les écarte (finisher).

const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const AimRules := preload("res://src/gameplay/player/aim_rules.gd")
const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")
const Fx := preload("res://src/core/fx.gd")
const GroundScars := preload("res://src/vfx/ground_scars.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const ULTIMATE_HIT := 3
## Valeurs de repli si `severe.json` ne les fournit pas (les données font foi).
const DEFAULT_FINISHER_PER_EXTRA := 8.0
const DEFAULT_TRAIL_INTERVAL := 0.045

enum Phase { ORBIT, OUTBOUND, PARKED, SPLIT, CHARGING, ULTIMATE, RETURNING, SLAM }

class Fragment:
	var mesh: Node3D
	## Rang dans la chaîne (0 = tête) = ordre de lancer ; côté du lancer (0 = gauche, 1 = droite) = coup du combo.
	var slot := 0
	var volley := 0
	## Rang de son côté (0 = le plus proche de l'axe) : place dans l'éventail du lancer.
	var rank := 0
	var side: float
	var step := 0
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
	## Retour brûlant (combo de l'audit des héros 2026-12-05) : il a pris une pulsation du Sceau pendant ce retour
	var burning := false
	var burn_hits := HitRegistry.new()
	## Position au tick précédent (lue par le kit pour balayer le trajet du retour)
	var last_pos := Vector3.ZERO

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
var _cone_front_last := 0.0
var _cone_elapsed := 0.0
var _cone_hits := HitRegistry.new()
var _slam_time := 0.2
var _orbit: Dictionary = {}


func setup(player: CharacterBody3D, model: Node3D, attack: Dictionary,
		clip_path: Callable, on_hit: Callable, on_split: Callable, orbit: Dictionary = {}) -> void:
	_player = player
	_body = model
	_attack = attack
	_orbit = orbit
	_clip_path = clip_path
	_on_hit = on_hit
	_on_split = on_split
	var original := model.find_child("Croissant", true, false) as Node3D
	_pieces = original.find_children("Fragment*", "MeshInstance3D", false, false)
	set_extra_fragments(0)
	original.hide()


## Nombre de croissants = 2 + `extra` (aucune limite haute). Un changement de nombre les rappelle tous en orbite.
func set_extra_fragments(extra: int) -> void:
	var count := 2 + maxi(extra, 0)
	if count != _fragments.size():
		reset()
	while _fragments.size() > count:
		var removed: Fragment = _fragments.pop_back()
		removed.mesh.queue_free()
	while _fragments.size() < count:
		var i := _fragments.size()
		var fragment := Fragment.new()
		fragment.slot = i
		fragment.mesh = _pieces[i % 2].duplicate() as Node3D
		_player.add_child(fragment.mesh)
		fragment.mesh.top_level = true
		fragment.mesh.scale = Vector3.ONE * float(_orbit.get("size_first" if i < 2 else "size_extra", 1.65 if i < 2 else 1.25))
		# Effets refaits le 2026-11-22 : traînée de braises accrochée à chaque croissant (rendu « Peint »)
		if SevereFx.enabled(_player):
			# Attaques AAA (2026-11-24) : traîne de feu EN TUBE qui suit le croissant (au repos elle s'efface) ; elle
			# remplace les braises carrées du 2026-11-22 (gardées en rendu « peint »)
			var fire_trail := SevereFx.crescent_trail()
			if fire_trail != null:
				fragment.mesh.add_child(fire_trail)
				fragment.mesh.add_child(SevereFx.crescent_sheath())
				var blade := SevereFx.crescent_blade()
				if blade != null:
					fragment.mesh.add_child(blade)
			else:
				fragment.mesh.add_child(SevereFx.ember_trail(fragment.mesh.scale.x))
		_fragments.append(fragment)
	_assign_volleys()
	for fragment in _fragments:
		fragment.mesh.global_position = _orbit_position(fragment)


## Côté et rang de chaque croissant : ils partent un par un dans l'ordre de la chaîne, à gauche puis à droite.
## Exemple : 5 croissants → côtés [G, D, G, D, G], rangs [0, 0, 1, 1, 2].
static func throw_side(slot: int) -> int:
	return slot % 2


func _assign_volleys() -> void:
	for fragment in _fragments:
		fragment.volley = throw_side(fragment.slot)
		fragment.rank = fragment.slot / 2
		fragment.side = -1.0 if fragment.volley == 0 else 1.0


## Nombre de croissants de Sévère.
func count() -> int:
	return _fragments.size()


func finisher_bonus() -> float:
	return maxi(0, _fragments.size() - 2) * float(_attack.get("finisher_bonus_per_extra", DEFAULT_FINISHER_PER_EXTRA))


## Prochain coup du combo : 0 ou 1 (lance le prochain croissant, à gauche ou à droite), 2 (finisher : tous sont
## partis) ou −1 (un croissant revient ou s'écarte encore).
func next_step() -> int:
	if _split_pending:
		return -1
	for fragment in _fragments:
		if not fragment.phase in [Phase.ORBIT, Phase.OUTBOUND, Phase.PARKED]:
			return -1
	var next := _next_to_throw()
	return next.volley if next != null else 2


## Premier croissant encore en orbite dans l'ordre de la chaîne, ou null si tous sont partis.
func _next_to_throw() -> Fragment:
	for fragment in _fragments:
		if fragment.phase == Phase.ORBIT:
			return fragment
	return null


func attack_hint() -> String:
	var ready := _fragments.filter(func(f: Fragment) -> bool: return f.phase == Phase.ORBIT).size()
	match next_step():
		-1: return TranslationServer.translate("Croissants en retour")
		2: return TranslationServer.translate("Croissants déployés · Finisher prêt")
		_: return TranslationServer.translate("Croissants à lancer  %d / %d") % [ready, _fragments.size()]


func reserve(duration: float) -> void:
	for fragment in _fragments:
		if fragment.phase in [Phase.OUTBOUND, Phase.PARKED]:
			fragment.hold = maxf(fragment.hold, duration + 0.10)


## Lance le prochain croissant (`step` 0 ou 1, son côté) vers `direction`, ou arme le finisher (2). Il s'ouvre
## de son côté, d'autant plus large que son rang est élevé.
## Renvoie vrai si un croissant part ou si la séparation est armée (faux : rien ne se passe, pas d'effet à jouer).
func cast(step: int, direction: Vector3) -> bool:
	if step != next_step():
		return false
	if step == 2:
		_split_pending = true
		return true
	var fragment := _next_to_throw()
	var aim_origin := _player.global_position + Vector3.UP * 1.05
	var reach := float(_attack["range"])
	# `direction` suit le viseur en hauteur (2026-12-02) : écart latéral à plat, arrivée jamais sous le sol
	var lateral := direction.cross(Vector3.UP).normalized() * fragment.side
	var spread := 0.55 + 0.45 * float(fragment.rank)
	var finish := AimRules.clamp_above_floor(aim_origin, direction, reach - 0.25 * float(fragment.rank),
		_player.global_position.y, float(_attack.get("floor_clearance", 0.35))) + lateral * spread
	_trajectory(fragment, Phase.OUTBOUND, fragment.mesh.global_position,
		aim_origin + direction * 2.0 + lateral * (3.05 + 0.3 * float(fragment.rank)), finish)
	fragment.step = step
	fragment.direction = direction
	fragment.hold = float(_attack["hold_time"])
	fragment.hits.reset()
	reserve(fragment.hold - 0.10)
	return true


## Attaque aérienne : les croissants disponibles (en orbite) piquent vers `ground` en `duration` secondes,
## puis reviennent. Purement visuel : les dégâts de l'onde sont appliqués par le kit.
func slam(ground: Vector3, duration: float) -> void:
	_slam_time = maxf(duration, 0.05)
	var right := _body.global_basis.x.normalized()
	for fragment in _fragments:
		if fragment.phase != Phase.ORBIT:
			continue
		var start := fragment.mesh.global_position
		var finish := ground + right * fragment.side * (0.55 + 0.35 * float(fragment.rank)) + Vector3.UP * 0.12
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
		# Pendant la charge de l'ultime, les croissants tournent vite sur place : leur traîne dessinerait un anneau
		var fire_trail := fragment.mesh.get_node_or_null("TraineFeu")
		if fire_trail != null:
			# Seulement en vol : en orbite, posé ou en charge, la traîne se replie (R-A7)
			fire_trail.set("active", not fragment.phase in [Phase.ORBIT, Phase.CHARGING, Phase.PARKED])
		var sheath := fragment.mesh.get_node_or_null("GaineFeu") as Node3D
		if sheath != null:
			sheath.visible = fragment.phase != Phase.ORBIT
		_spin_blade(fragment, delta)
		if fragment.phase != Phase.ORBIT:
			fragment.mesh.rotate_object_local(Vector3.FORWARD, delta * (4.0 if fragment.phase == Phase.PARKED else 11.0))
		fragment.elapsed += delta
		match fragment.phase:
			Phase.ORBIT:
				_glide(fragment, delta)
			Phase.OUTBOUND:
				if fragment.elapsed < 0.0:
					# en file : il suit encore la chaîne jusqu'à son tour de départ
					fragment.start = _orbit_position(fragment)
					fragment.mesh.global_position = fragment.start
				elif _advance(fragment, float(_attack["outbound_time"]), fragment.step, fragment.hits):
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
			_draw_trail(fragment, delta, _trail_interval())
		elif fragment.phase == Phase.ORBIT and float(_orbit.get("trail_interval", 0.0)) > 0.0:
			_draw_orbit_trail(fragment)


## Croissants (lecture seule pour les combos du kit : Retour brûlant, Éclats enflammés).
func fragments() -> Array[Fragment]:
	return _fragments


## Vrai pour un croissant qui revient vers Sévère ; `parked` pour un croissant posé au bout de son lancer.
static func is_returning(fragment: Fragment) -> bool:
	return fragment.phase == Phase.RETURNING


static func is_parked(fragment: Fragment) -> bool:
	return fragment.phase == Phase.PARKED


## Vague de l'ultime en cours : {origin, direction, reach, half_angle_deg}, vide sans vague.
func cone_state() -> Dictionary:
	if not is_instance_valid(_cone) or _cone_config.is_empty():
		return {}
	var progress := clampf(_cone_elapsed / float(_cone_config["travel_time"]), 0.0, 1.0)
	return {"origin": _cone_origin, "direction": _cone_direction, "reach": float(_cone_config["distance"]) * progress,
		"half_angle_deg": float(_cone_config["half_angle_deg"])}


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
	var last := maxf(float(_fragments.size() - 1), 1.0)
	for fragment in _fragments:
		var start := fragment.mesh.global_position
		var fan := lerpf(-0.78, 0.78, float(fragment.slot) / last)
		var spread := direction.rotated(Vector3.UP, -fan * deg_to_rad(float(config["half_angle_deg"])))
		var finish: Vector3 = _clip_path.call(start, origin + Vector3.UP * 1.1 + spread * float(config["distance"]))
		_trajectory(fragment, Phase.ULTIMATE, start, start.lerp(finish, 0.5) + Vector3.UP * 0.30, finish)


## Lance une vague en cône seule (sans les croissants) : même zone et mêmes touches que l'ultime.
## Sert à la seconde vague de l'augment « Double couronne ».
func release_cone(direction: Vector3, config: Dictionary, origin: Vector3) -> void:
	_cone_config = config
	_cone_origin = origin
	_cone_direction = direction
	_cone_elapsed = 0.0
	_cone_front_last = 0.0
	_cone_hits.reset()
	_show_cone()


func _tick_cone(delta: float) -> void:
	_cone_elapsed += delta
	var progress := clampf(_cone_elapsed / float(_cone_config["travel_time"]), 0.0, 1.0)
	var reach := float(_cone_config["distance"]) * progress
	_cone.scale = Vector3(maxf(progress, 0.01), 1.0, maxf(progress, 0.01))
	# Front de flammes qui avance avec la vague (rendu « Peint »), une rangée tous les `front_step` m
	if SevereFx.enabled(_player):
		var step := float(SevereFx.cfg().get("ultimate", {}).get("front_step", 1.6))
		if reach - _cone_front_last >= step:
			_cone_front_last = reach
			SevereFx.crown_front(_player.get_parent(), _cone_origin, _cone_direction, reach, float(_cone_config["half_angle_deg"]))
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
	# Attaques AAA (2026-11-24) : plus d'éventail coloré au sol (réservé aux télégraphes des ennemis) ; la vague se lit
	# par son front de flammes en volume. Le nœud reste : il porte l'avancée de la vague (`_tick_cone`).
	_cone.visible = not _aaa_look()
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
		# Chaque croissant qui s'écarte brûle un trait dans la dalle, sous lui (traces de combat, 2026-12-30)
		GroundScars.cut(_player.get_parent(), Vector3(start.x, _player.global_position.y, start.z), finish - start, "severe_finisher")
		_trajectory(fragment, Phase.SPLIT, start, start + fragment.direction * 1.25 + lateral * 0.65, finish)
		if SevereFx.enabled(_player):
			SevereFx.split_burst(_player.get_parent(), start, lateral)
		else:
			Fx.ground_hit(_player.get_parent(), start - Vector3.UP * 0.8, 1.1, Color(1.0, 0.34, 0.15, 0.9), 0.23)
	if _aaa_look():
		SevereFx.split_cast(_player.get_parent(), _body)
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
				orb.call("reflect", (next - previous).normalized(), _player)
				Combat.events().projectile_reflected.emit(orb, _player)
				# Contre-sort (audit des héros 2026-12-05, §3.2 n° 5) : un renvoi rend de la recharge au Sceau
				var counter: Dictionary = (_player.get("hero") as Dictionary).get("combos", {}).get("counter_spell", {})
				if not counter.is_empty():
					_player.call("cut_skill_cooldown", float(counter.get("refund_s", 0.5)))
					_player.emit_signal("combo_cue", "counter_spell")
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


## Intervalle entre deux traces de flammes : il s'allonge avec le nombre de croissants pour garder un coût
## d'affichage borné (4 croissants ou moins : `trail_interval` ; 8 : le double…).
func _trail_interval() -> float:
	return float(_attack.get("trail_interval", DEFAULT_TRAIL_INTERVAL)) * maxf(1.0, _fragments.size() / 4.0)


func _draw_trail(fragment: Fragment, delta: float, interval: float = DEFAULT_TRAIL_INTERVAL) -> void:
	if _aaa_look():
		return   # la traîne en tube (SevereFx.crescent_trail) suit déjà le croissant
	fragment.trail_time += delta
	if fragment.trail_time < interval:
		return
	var tip := fragment.mesh.global_position
	# traîne fine de braise, sans fumée : l'éclat reste lisible devant
	Fx.streak(_player.get_parent(), fragment.trail_start, tip, Color(1.0, 0.45, 0.14, 0.8),
		float(_attack.get("trail_width", 0.028)), float(_attack.get("trail_fade", 0.16)))
	if SevereFx.enabled(_player):
		# Gaine de flamme autour du filet : plus large, plus douce, plus brève
		Fx.streak(_player.get_parent(), fragment.trail_start, tip, Color(1.0, 0.3, 0.06, 0.5),
			float(_attack.get("trail_width", 0.028)) * 3.5, float(_attack.get("trail_fade", 0.16)) * 0.8)
	fragment.trail_time = 0.0
	fragment.trail_start = tip


## Au repos, le croissant glisse sur la chaîne et pointe dans son sens de déplacement (lames d'Irelia).
func _glide(fragment: Fragment, delta: float) -> void:
	var here := _orbit_position(fragment)
	var ahead := _orbit_position(fragment, 0.06)
	fragment.mesh.global_position = here
	var tangent := ahead - here
	if tangent.length_squared() > 0.000001:
		var size := fragment.mesh.global_basis.get_scale()
		var up := Vector3.UP if absf(tangent.normalized().dot(Vector3.UP)) < 0.95 else Vector3.RIGHT
		var roll := _clock * float(_orbit.get("roll_speed", 1.5)) + float(fragment.slot)
		fragment.mesh.global_basis = (Basis.looking_at(tangent, up) * Basis(Vector3.FORWARD, roll)) * Basis.from_scale(size)
	fragment.trail_time += delta


## Traînée légère au repos : un filet de braise qui dessine la chaîne que suivent les éclats (pas de fumée).
func _draw_orbit_trail(fragment: Fragment) -> void:
	if _aaa_look():
		return
	if fragment.trail_time < float(_orbit["trail_interval"]) * maxf(1.0, _fragments.size() / 4.0):
		return
	fragment.trail_time = 0.0
	var tip := fragment.mesh.global_position
	if fragment.trail_start.distance_squared_to(tip) < 0.36:  # au retour en orbite, pas de trait depuis l'ancien point
		Fx.streak(_player.get_parent(), fragment.trail_start, tip, Color(1.0, 0.5, 0.18, 0.45),
			float(_orbit.get("trail_width", 0.014)), float(_orbit.get("trail_fade", 0.22)))
	fragment.trail_start = tip


## Position du croissant dans la chaîne, `ahead` secondes plus tard (pour l'orienter).
func _orbit_position(fragment: Fragment, ahead := 0.0) -> Vector3:
	return _body.to_global(orbit_point(_orbit, _clock + ahead, fragment.slot, _fragments.size()))


## Point de la chaîne (repère du modèle, origine aux pieds, −Z devant) au temps `time` pour le croissant `slot`
## sur `total`. Les croissants se suivent à `gap` radians (resserré si la boucle est pleine) sur un motif qui
## change toutes les `pattern_time` s, avec un fondu de `blend_time` s ; l'ensemble tourne à `spin` rad/s.
## Sans données : anneau aux épaules.
## Exemple : `orbit_point({}, 0.0, 0, 2)` → (0,9 ; 1,3 ; 0) : sur le côté, à hauteur d'épaule.
static func orbit_point(orbit: Dictionary, time: float, slot: int, total: int) -> Vector3:
	var patterns: Array = orbit.get("patterns", [{}])
	if patterns.is_empty():
		patterns = [{}]
	var speed := float(orbit.get("speed", 2.4))
	var gap := minf(float(orbit.get("gap", 0.55)), TAU / float(maxi(total, 1)))
	var angle := time * speed - float(slot) * gap
	var period := maxf(float(orbit.get("pattern_time", 3.0)), 0.01)
	var index := int(floor(time / period))
	var current: Dictionary = patterns[posmod(index, patterns.size())]
	var previous: Dictionary = patterns[posmod(index - 1, patterns.size())]
	var blend := smoothstep(0.0, maxf(float(orbit.get("blend_time", 0.8)), 0.001), fposmod(time, period))
	var point := _pattern_point(previous, angle).lerp(_pattern_point(current, angle), blend)
	# Rotation lente commune à tous les motifs : le fondu ne croise jamais le corps
	return point.rotated(Vector3.UP, float(orbit.get("spin", 0.0)) * time)


## Un motif : ellipse `radius` [x, z] à `height`, ondulation verticale `wave` [amplitude, fréquence], `lobes`
## (2 = huit), inclinée de `tilt_deg` autour de l'axe gauche-droite.
static func _pattern_point(pattern: Dictionary, angle: float) -> Vector3:
	var radius: Array = pattern.get("radius", [0.9, 0.8])
	var wave: Array = pattern.get("wave", [0.0, 1.0])
	var height := float(pattern.get("height", 1.3))
	var lobes := float(pattern.get("lobes", 1.0))
	var offset := Vector3(float(radius[0]) * cos(angle), float(wave[0]) * sin(float(wave[1]) * angle),
		float(radius[1]) * sin(lobes * angle))
	offset = offset.rotated(Vector3.RIGHT, deg_to_rad(float(pattern.get("tilt_deg", 0.0))))
	return Vector3(0.0, height, 0.0) + offset


## Lame de feu du croissant (AAA) : posée sur l'éclat, tourne à plat comme une scie ; visible en vol seulement,
## plus grande pendant la séparation (finisher). Présentation seulement.
func _spin_blade(fragment: Fragment, delta: float) -> void:
	var blade := fragment.mesh.get_node_or_null("LameFeu") as Node3D
	if blade == null:
		return
	var flying := fragment.phase in [Phase.OUTBOUND, Phase.SPLIT, Phase.SLAM, Phase.ULTIMATE, Phase.RETURNING]
	blade.visible = flying
	if not flying:
		return
	var k: Dictionary = SevereFx.cfg().get("aaa", {}).get("blade", {})
	var grow := float(k.get("split_scale", 1.6)) if fragment.phase == Phase.SPLIT else 1.0
	var size := lerpf(float(blade.get_meta(&"size", 1.0)), grow, minf(delta * 12.0, 1.0))
	var angle := float(blade.get_meta(&"angle", 0.0)) - delta * float(k.get("spin", 14.0))
	blade.set_meta(&"size", size)
	blade.set_meta(&"angle", angle)
	# La lame tourne dans un plan dressé, perpendiculaire à sa course : vue de derrière (caméra de jeu), on voit la
	# scie de feu de face au lieu d'un trait d'un pixel (relecture DA du 2026-11-24)
	var travel := fragment.end - fragment.start
	travel.y = 0.0
	var axis := travel.normalized() if travel.length() > 0.05 else -_body.global_basis.z
	var tilt := deg_to_rad(float(k.get("tilt_deg", 70.0)))
	var normal := (Vector3.UP * cos(tilt) + axis * sin(tilt)).normalized()
	var x := normal.cross(Vector3.UP if absf(normal.y) < 0.95 else Vector3.RIGHT).normalized()
	var frame := Basis(x, normal, x.cross(normal).normalized()) * Basis(Vector3.UP, angle)
	blade.global_transform = Transform3D(frame.scaled(Vector3.ONE * size), fragment.mesh.global_position)


## Vrai quand les effets AAA de Sévère sont actifs (rendu « Peint » et `vfx > style` = "aaa").
func _aaa_look() -> bool:
	return SevereFx.enabled(_player) and SevereFx.aaa()


func _curve(start: Vector3, control: Vector3, finish: Vector3, t: float) -> Vector3:
	return start.lerp(control, t).lerp(control.lerp(finish, t), t)
