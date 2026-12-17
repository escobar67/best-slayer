extends "res://src/gameplay/enemies/enemy_base.gd"
## « Volant » : créature ailée de la Fonderie qui plane au-dessus de la mêlée et pique sur le héros (demande de Juan
## David, questionnaire du 2026-12-13 : « ennemis = soigneur/volant » ; GDD IA ennemie, § Les types et § Volant).
## Cycle (phases communes, table de `enemy_phases.gd`) — l'étape visible se déduit de la phase (`stage_of`) :
## - ORBITE (MOVE) : vole à `fly_height` m au-dessus du sol (il survole les obstacles bas et la horde : ni collision
##   avec les autres ennemis, ni séparation avec eux, seulement avec les autres volants) et tourne autour du héros à
##   `orbit_radius` m, sans quitter le disque de `leash_radius` m autour du centre de l'arène. Les murs (collision
##   haute de l'arène) l'arrêtent comme tout le monde.
## - PRÉPARATION (WINDUP, `windup` s, interruptible) : il s'arrête, se cabre en montant de `windup_rise` m, ailes
##   dressées, corps et yeux rouges ; une ligne rouge EN L'AIR relie son corps au buste du héros visé. La visée suit
##   le héros puis se fige `aim_lock` s avant le piqué (une esquive tardive reste possible).
## - PIQUÉ (ACTIVE) : ligne droite vers le point figé (au plus `dive_max_distance` m à l'horizontale), à
##   `dive_speed` m/s ; touche chaque héros croisé une fois (`damage`, recul `knockback`). Seule phase qui blesse.
## - AU SOL (RECOVER, `ground_time` s) : il reste posé là où il a piqué, ailes étalées : fenêtre de punition, il y
##   subit × `grounded_damage_mult`. Un coup puissant pendant la préparation l'abat aussi au sol (même fenêtre).
## - REMONTÉE (fin de RECOVER, `climb_time` s) : il remonte à son altitude, puis reprend l'orbite.
## Touchable : partout (décision du 2026-12-17) — en vol, sa forme de collision couvre 1,4 à 2,3 m au-dessus du sol,
## à hauteur de lame : les secteurs de mêlée, les zones et les capsules des 4 kits l'atteignent sans changer la
## caméra ; ce qui le protège est la distance de l'orbite, pas l'altitude.
## Lisibilité au sol : la vraie ombre portée de ses ailes (la tache d'ombre dessinée a été refusée le 2026-12-14) et
## ses serres pendantes ; aucun cercle ni éclair au sol : télégraphe en volume (ligne, corps, ailes, traînée).
## Autorité : position (Y comprise, instantané réseau) et dégâts décidés par l'hôte ; effets locaux (ADR-0005).
## Hasard : flux `enemy_ai` seulement (sens de l'orbite, premier délai, gigue de recharge).
## Toutes les valeurs viennent de `enemies.json > types > volant`.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")

## Étapes visibles du cycle, déduites de la phase commune (voir `stage_of`).
enum Stage { ORBIT, PREP, DIVE, GROUND, CLIMB }

const FLYING_GROUP := &"flying"

var fly_height := 1.4
var windup_rise := 0.5
var climb_gain := 4.0
var max_climb_speed := 5.0
var max_fall_speed := 9.0
var attack_cooldown := 3.6
var dive_min_distance := 3.0
var dive_max_trigger := 10.0
var windup_base := 0.85
var windup_time := 0.85
var aim_lock := 0.25
var dive_speed := 17.0
var dive_max_distance := 10.0
var dive_min_time := 0.2
var hit_radius := 0.75
var knockback := 7.0
var ground_time := 1.3
var climb_time := 0.6
var grounded_damage_mult := 1.25
## Hauteur du centre du corps au-dessus de la racine (m), échelle d'Élite comprise
var center_offset := 0.45
## Réglages de l'orbite (lus aussi par les fonctions pures, voir `orbit_velocity`)
var orbit_cfg := {}
var look_cfg := {}
var line_color := Color("#E0331F")

var _cooldown := 2.5
var _orbit_sign := 1.0
var _ground_y := 0.0
var _has_ground := false
## Hôte : point visé (pieds du héros), début et fin du piqué, vitesse du piqué, héros déjà touchés
var aim_point := Vector3.ZERO
var dive_from := Vector3.ZERO
var dive_to := Vector3.ZERO
var dive_time := 0.3
var _dive_velocity := Vector3.ZERO
var _dive_hit: Array = []
## Hôte : dégâts infligés par les piqués (journal, tests)
var dive_damage_dealt := 0

## Présentation locale : pièces animées, matières, ligne et traînée
var _fx_t := 0.0
var _frame: Node3D
var _torso: Node3D
var _torso_rest := Transform3D.IDENTITY
var _wings: Array = []
var _tail: Node3D
var _eye_mat: StandardMaterial3D
var _membrane_mat: StandardMaterial3D
var _line: MeshInstance3D
var _streak: MeshInstance3D
var _streak_from := Vector3.ZERO
var _streak_fade := 0.0
var _flap_phase := 0.0
var _pitch := 0.0
## Vrai entre l'entrée dans le piqué et l'atterrissage (présentation : l'impact suit un piqué, pas une interruption)
var _diving := false


func _setup() -> void:
	add_to_group(FLYING_GROUP)
	gravity_multiplier = 0.0   # il vole : l'altitude est pilotée par `_vertical_speed_now`
	fly_height = float(data.get("fly_height", 1.4))
	windup_rise = float(data.get("windup_rise", 0.5))
	climb_gain = float(data.get("climb_gain", 4.0))
	max_climb_speed = float(data.get("max_climb_speed", 5.0))
	max_fall_speed = float(data.get("max_fall_speed", 9.0))
	attack_cooldown = float(data.get("attack_cooldown", 3.6))
	dive_min_distance = float(data.get("dive_min_distance", 3.0))
	dive_max_trigger = float(data.get("dive_trigger_range", 10.0))
	windup_base = float(data.get("windup", 0.85)) * elite_mod("windup_mult")
	windup_time = windup_base
	aim_lock = float(data.get("aim_lock", 0.25))
	dive_speed = maxf(float(data.get("dive_speed", 17.0)), 1.0)
	dive_max_distance = float(data.get("dive_max_distance", 10.0))
	dive_min_time = float(data.get("dive_min_time", 0.2))
	hit_radius = float(data.get("hit_radius", 0.75)) * elite_mod("hit_radius_mult")
	knockback = float(data.get("knockback", 7.0))
	ground_time = float(data.get("ground_time", 1.3)) * elite_mod("ground_time_mult")
	climb_time = maxf(float(data.get("climb_time", 0.6)), 0.05)
	grounded_damage_mult = float(data.get("grounded_damage_mult", 1.25))
	center_offset = float(data.get("center_offset", 0.45)) * _visual_scale
	_sep_dist = float(data.get("separation_distance", 2.2))
	var c: Array = ai_cfg.get("arena_center", [0.0, 0.0])
	orbit_cfg = {
		"radius": float(data.get("orbit_radius", 6.5)),
		"lead_rad": deg_to_rad(float(data.get("orbit_lead_deg", 25.0))),
		"arrive": float(data.get("orbit_arrive", 0.3)),
		"leash_radius": float(data.get("leash_radius", 21.0)),
		"center": Vector3(float(c[0]), 0.0, float(c[1])),
	}
	look_cfg = data.get("look", {})
	line_color = _telegraph_color()
	_ground_y = global_position.y
	_has_ground = false
	_ignore_ground_enemies()
	_bind_visuals()
	if not Rng.is_authority():
		return   # invité réseau : aucune décision, aucun tirage
	var ai := Rng.stream("enemy_ai")
	_orbit_sign = 1.0 if ai.chance(0.5) else -1.0
	var first: Array = data.get("first_attack_delay", [2.0, 3.0])
	_cooldown = ai.range_f(float(first[0]), float(first[1]))


## Les ennemis au sol ne butent pas contre lui (il les survole) : exception de collision posée de leur côté ; son
## propre masque ne voit que le décor (calque 1). Les ennemis apparus après lui font de même (`enemy_base._ready`).
func _ignore_ground_enemies() -> void:
	if not is_inside_tree():
		return
	for n: Node in get_tree().get_nodes_in_group("enemy"):
		if n != self and n is PhysicsBody3D and not n.is_in_group(FLYING_GROUP):
			(n as PhysicsBody3D).add_collision_exception_with(self)


# --- Règles pures --------------------------------------------------------------

## Étape visible d'après la phase commune et le temps passé dans cette phase. Pure.
##   stage_of(Phase.RECOVER, 0.5, 1.3) == Stage.GROUND ; stage_of(Phase.RECOVER, 1.5, 1.3) == Stage.CLIMB
static func stage_of(phase: int, t: float, ground_s: float) -> int:
	match phase:
		Phase.WINDUP:
			return Stage.PREP
		Phase.ACTIVE:
			return Stage.DIVE
		Phase.RECOVER:
			return Stage.GROUND if t < ground_s else Stage.CLIMB
		Phase.STUNNED, Phase.DEAD:
			return Stage.GROUND
	return Stage.ORBIT


## Altitude voulue de la racine au-dessus du sol pour une étape (le piqué suit sa propre ligne : 0). Pure.
static func target_altitude(stage: int, height: float, rise: float) -> float:
	match stage:
		Stage.ORBIT, Stage.CLIMB:
			return height
		Stage.PREP:
			return height + rise
	return 0.0


## Vitesse verticale qui ramène `y` vers `target_y` : proportionnelle à l'écart (`gain` /s), bornée à `max_up` en
## montée et `max_down` en descente. Pure.
static func vertical_speed(y: float, target_y: float, gain: float, max_up: float, max_down: float) -> float:
	return clampf((target_y - y) * gain, -absf(max_down), absf(max_up))


## Vrai si l'étape blesse les héros (le piqué seulement). Pure.
static func is_damaging(stage: int) -> bool:
	return stage == Stage.DIVE


## Point d'orbite voulu : sur le cercle de rayon `radius` autour du héros, `lead_rad` plus loin dans le sens `sign`
## que l'angle actuel ; ramené dans le disque de `leash_radius` m autour de `center`. Pure (plan horizontal).
static func orbit_point(at: Vector3, hero: Vector3, sign: float, cfg: Dictionary) -> Vector3:
	var rel := Vector3(at.x - hero.x, 0.0, at.z - hero.z)
	var angle := atan2(rel.z, rel.x) if rel.length() > 0.01 else 0.0
	angle += signf(sign if sign != 0.0 else 1.0) * float(cfg.get("lead_rad", deg_to_rad(25.0)))
	var r := float(cfg.get("radius", 6.5))
	var p := Vector3(hero.x + cos(angle) * r, 0.0, hero.z + sin(angle) * r)
	var center: Vector3 = cfg.get("center", Vector3.ZERO)
	var out := Vector3(p.x - center.x, 0.0, p.z - center.z)
	var leash := float(cfg.get("leash_radius", 21.0))
	if out.length() > leash:
		p = center + out.normalized() * leash
	return p


## Vitesse horizontale voulue en orbite : vers `orbit_point`, à `speed`, nulle à `arrive` m du point. Pure.
static func orbit_velocity(at: Vector3, hero: Vector3, sign: float, speed: float, cfg: Dictionary) -> Vector3:
	var to := orbit_point(at, hero, sign, cfg) - Vector3(at.x, 0.0, at.z)
	if to.length() <= float(cfg.get("arrive", 0.3)):
		return Vector3.ZERO
	return to.normalized() * speed


## Fin du piqué : le point visé, rapproché pour rester à `max_dist` m au plus de `from` à l'horizontale. Pure.
static func dive_end(from: Vector3, aim: Vector3, max_dist: float) -> Vector3:
	var flat := Vector3(aim.x - from.x, 0.0, aim.z - from.z)
	if flat.length() <= max_dist or flat.length() < 0.001:
		return aim
	var k := max_dist / flat.length()
	return Vector3(from.x + flat.x * k, aim.y, from.z + flat.z * k)


## Durée du piqué de `from` à `to` à `speed` m/s, jamais sous `min_time`. Pure.
static func dive_duration(from: Vector3, to: Vector3, speed: float, min_time: float) -> float:
	return maxf(from.distance_to(to) / maxf(speed, 0.01), min_time)


## Vrai si le piqué peut partir : recharge finie et héros entre `min_d` et `max_d` m à l'horizontale. Pure.
static func can_dive(cooldown: float, dist: float, min_d: float, max_d: float) -> bool:
	return cooldown <= 0.0 and dist >= min_d and dist <= max_d


# --- Décisions (hôte) ------------------------------------------------------------

func _physics_process(delta: float) -> void:
	if not is_dead and Rng.is_authority():
		if is_decision_tick() or not _has_ground:
			_probe_ground()
		velocity.y = _vertical_speed_now()
		# La forme de collision (capsule couchée dans l'axe des ailes) suit le cap du corps
		var shape_node := get_node_or_null("CollisionShape3D") as Node3D
		if shape_node != null and is_instance_valid(body):
			shape_node.basis = Basis(Vector3.UP, body.rotation.y) * Basis(Vector3.BACK, PI * 0.5)
	super(delta)


## Hauteur du sol sous lui (calque 1 : sol et décor) ; au-dessus du vide, la dernière connue est gardée.
func _probe_ground() -> void:
	if not is_inside_tree():
		return
	var from := global_position + Vector3.UP * 0.1
	var ray := PhysicsRayQueryParameters3D.create(from, from + Vector3.DOWN * 40.0, 1, [get_rid()])
	var hit := get_world_3d().direct_space_state.intersect_ray(ray)
	if not hit.is_empty():
		_ground_y = (hit["position"] as Vector3).y
		_has_ground = true


func _vertical_speed_now() -> float:
	var stage := stage_of(ai_phase, phase_time, ground_time)
	if stage == Stage.DIVE:
		return _dive_velocity.y
	var target := _ground_y + target_altitude(stage, fly_height, windup_rise)
	return vertical_speed(global_position.y, target, climb_gain, max_climb_speed, max_fall_speed)


## Hauteur actuelle de la racine au-dessus du sol mesuré (tests, présentation).
func altitude() -> float:
	return global_position.y - _ground_y


func _think(delta: float) -> Vector3:
	var to_player := player_offset()
	var dist := to_player.length()
	match ai_phase:
		Phase.MOVE:
			if not has_target():
				return Vector3.ZERO
			_cooldown -= delta
			if is_decision_tick() and can_dive(_cooldown, dist, dive_min_distance, dive_max_trigger):
				windup_time = prep_time(windup_base)
				aim_point = _player.global_position
				Audio.play_telegraph(enemy_id, global_position)
				set_phase(Phase.WINDUP)
				return Vector3.ZERO
			var v := orbit_velocity(global_position, _player.global_position, _orbit_sign, move_speed, orbit_cfg)
			face(to_player, delta)   # il tourne en fixant sa proie : ailes et yeux face au héros
			return v
		Phase.WINDUP:
			# La visée suit le héros, puis se fige `aim_lock` s avant le piqué
			if has_target() and phase_time < windup_time - aim_lock:
				aim_point = _player.global_position
			var to_aim := aim_point - global_position
			to_aim.y = 0.0
			face(to_aim, delta)
			set_glow(clampf(phase_time / maxf(windup_time, 0.01), 0.0, 1.0) * float(look_cfg.get("windup_glow", 1.2)))
			if phase_time >= windup_time:
				set_phase(Phase.ACTIVE)
		Phase.ACTIVE:
			_sweep_dive()
			var landed := phase_time > dive_time * 0.5 and (is_on_floor() or is_on_wall())
			if phase_time >= dive_time or landed:
				set_phase(Phase.RECOVER)
				return Vector3.ZERO
			return Vector3(_dive_velocity.x, 0.0, _dive_velocity.z)
		Phase.RECOVER:
			if phase_time >= ground_time + climb_time:
				_cooldown = attack_cooldown * Rng.stream("enemy_ai").range_f(0.85, 1.15)
				set_phase(Phase.MOVE)
	return Vector3.ZERO


## Sans héros : la préparation s'annule (il tombe au sol, comme interrompu), le piqué et le sol suivent leur cours,
## l'orbite rentre vers le centre (comportement commun).
func _no_target(delta: float) -> Vector3:
	match ai_phase:
		Phase.WINDUP:
			set_phase(Phase.RECOVER)
			return Vector3.ZERO
		Phase.MOVE:
			return super(delta)
	return _think(delta)


## Le piqué suit l'axe annoncé : pas de séparation pendant qu'il pique.
func _separate(desired: Vector3) -> Vector3:
	if ai_phase == Phase.ACTIVE:
		return desired
	return super(desired)


## Voisins pour la séparation : les autres volants seulement (il survole la horde).
func _neighbor_positions() -> PackedVector3Array:
	var out := PackedVector3Array()
	if not is_inside_tree():
		return out
	for n: Node in get_tree().get_nodes_in_group(FLYING_GROUP):
		if n != self and n is Node3D and n.is_in_group("enemy"):
			out.append((n as Node3D).global_position)
	return out


## Capsule balayée entre la position du tick précédent et l'actuelle, au centre du corps : chaque héros une fois.
func _sweep_dive() -> void:
	if not is_inside_tree():
		return
	var lift := Vector3(0.0, center_offset, 0.0)
	for hero in HitQuery.sweep(get_world_3d(), prev_pos + lift, global_position + lift, hit_radius, HitQuery.LAYER_HERO,
			[self]):
		var key := hero.get_instance_id()
		if _dive_hit.has(key):
			continue
		_dive_hit.append(key)
		dive_damage_dealt += Combat.hit(hero, damage, global_position, knockback, enemy_opts())


## Au sol (et pendant la remontée, tant qu'il est encore bas), il subit davantage : la fenêtre de punition.
func incoming_multiplier(_packet: RefCounted) -> float:
	return grounded_damage_mult if stage_of(ai_phase, phase_time, ground_time) == Stage.GROUND else 1.0


func _on_phase_entered(p: int) -> void:
	var previous_dive := _diving
	_diving = p == Phase.ACTIVE
	super._on_phase_entered(p)
	_fx_t = 0.0
	match p:
		Phase.WINDUP:
			_open_line()
		Phase.ACTIVE:
			_close_line()
			if Rng.is_authority():
				dive_from = global_position
				dive_to = dive_end(dive_from, aim_point, dive_max_distance)
				dive_time = dive_duration(dive_from, dive_to, dive_speed, dive_min_time)
				_dive_velocity = (dive_to - dive_from) / dive_time
				_dive_hit.clear()
			_open_streak()
			Audio.play("volant_pique", global_position)
		Phase.RECOVER:
			_close_line()
			if previous_dive:
				_land_fx()
				if Rng.is_authority():
					on_attack_performed(global_position)
		_:
			_close_line()


# --- Présentation locale (ADR-0005) ---------------------------------------------

func _bind_visuals() -> void:
	if not is_instance_valid(body):
		return
	_frame = body.get_node_or_null("Frame") as Node3D
	_torso = body.get_node_or_null("Mesh") as Node3D
	if _torso != null:
		_torso_rest = _torso.transform
	_wings.clear()
	for side: String in ["WingL", "WingR"]:
		var w := body.find_child(side, true, false) as Node3D
		if w != null:
			_wings.append({"node": w, "side": -1.0 if side == "WingL" else 1.0})
	_tail = body.find_child("Tail", true, false) as Node3D
	var eye := body.find_child("EyeL", true, false) as MeshInstance3D
	if eye != null:
		_eye_mat = eye.material_override as StandardMaterial3D
	var wing_node := body.find_child("Membrane", true, false) as MeshInstance3D
	if wing_node != null:
		_membrane_mat = wing_node.material_override as StandardMaterial3D


func _line_mat() -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.albedo_color = Color(line_color.r, line_color.g, line_color.b, 0.0)
	return m


func _beam_mesh(top_r: float, bottom_r: float) -> CylinderMesh:
	var cyl := CylinderMesh.new()
	cyl.top_radius = top_r
	cyl.bottom_radius = bottom_r
	cyl.height = 1.0
	cyl.radial_segments = 8
	cyl.cap_top = false
	cyl.cap_bottom = false
	return cyl


## Ligne de piqué : un fuseau rouge en l'air, du corps au buste du héros visé (jamais posé au sol).
func _open_line() -> void:
	_close_line()
	if get_parent() == null:
		return
	_line = MeshInstance3D.new()
	_line.mesh = _beam_mesh(float(look_cfg.get("line_tip_radius", 0.03)), float(look_cfg.get("line_radius", 0.11)))
	_line.material_override = _line_mat()
	_line.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_line.add_to_group(&"fx")
	get_parent().add_child(_line)
	_line.visible = false


func _close_line() -> void:
	if _line != null and is_instance_valid(_line):
		_line.queue_free()
	_line = null


## Traînée du piqué : un fuseau sombre et rouge du point de départ au corps, qui s'éteint après l'impact.
func _open_streak() -> void:
	_close_streak()
	if get_parent() == null:
		return
	_streak_from = global_position + Vector3(0.0, center_offset, 0.0)
	_streak = MeshInstance3D.new()
	_streak.mesh = _beam_mesh(float(look_cfg.get("streak_radius", 0.28)), 0.02)
	_streak.material_override = _line_mat()
	_streak.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_streak.add_to_group(&"fx")
	get_parent().add_child(_streak)
	_streak.visible = false
	_streak_fade = 0.0


func _close_streak() -> void:
	if _streak != null and is_instance_valid(_streak):
		_streak.queue_free()
	_streak = null
	_streak_fade = 0.0


## Impact du piqué : poussière et éclats qui jaillissent (en volume), son ; la traînée s'éteint.
func _land_fx() -> void:
	_streak_fade = float(look_cfg.get("streak_fade", 0.35))
	if get_parent() == null:
		return
	var at := Vector3(global_position.x, global_position.y + 0.15, global_position.z)
	FxBursts.emit(get_parent(), FxBursts.SMOKE, at, Vector3.UP, Color(0.16, 0.13, 0.12), 6, 1.2, 0.8, 0.8)
	FxBursts.emit(get_parent(), FxBursts.DEBRIS, at, Vector3.UP, Color(0.3, 0.26, 0.22), 10, 0.9, 1.0, 1.0, 50.0)
	FxBursts.emit(get_parent(), FxBursts.SPARKS, at + Vector3.UP * 0.3, forward(), line_color, 10, 0.8, 1.0, 0.8)
	Audio.play("volant_impact", global_position)


## Pose un fuseau de `from` à `to` (axe Y du cylindre le long du segment), largeur ×`w`.
static func _place_beam(m: MeshInstance3D, from: Vector3, to: Vector3, w: float) -> void:
	var seg := to - from
	var length := seg.length()
	if length < 0.05:
		m.visible = false
		return
	m.visible = true
	var y := seg / length
	var x := y.cross(Vector3.UP)
	if x.length() < 0.01:
		x = Vector3.RIGHT
	x = x.normalized()
	var z := x.cross(y).normalized()
	m.global_transform = Transform3D(Basis(x * w, y * length, z * w), from + seg * 0.5)


## Cible affichée de la ligne : le point visé chez l'hôte, le héros vivant le plus proche chez l'invité.
func _line_target() -> Vector3:
	if Rng.is_authority():
		return aim_point
	var best := global_position + forward() * 4.0
	var best_d := INF
	for h: Variant in living_heroes():
		if is_instance_valid(h):
			var d := (h as Node3D).global_position.distance_to(global_position)
			if d < best_d:
				best_d = d
				best = (h as Node3D).global_position
	return best


func _process(delta: float) -> void:
	_fx_t += delta
	if is_dead:
		return
	var stage := stage_of(ai_phase, _fx_t, ground_time)
	var k_prep := clampf(_fx_t / maxf(windup_time, 0.01), 0.0, 1.0)
	_animate(stage, delta, k_prep)
	var center := global_position + Vector3(0.0, center_offset, 0.0)
	if _line != null and is_instance_valid(_line):
		var tip := _line_target() + Vector3(0.0, float(look_cfg.get("line_target_height", 1.0)), 0.0)
		var from := center + (tip - center).normalized() * 0.5
		_place_beam(_line, from, tip, 0.6 + 0.8 * k_prep)
		var pulse := 0.85 + 0.15 * sin(_fx_t * 22.0)
		(_line.material_override as StandardMaterial3D).albedo_color.a = (0.12 + float(look_cfg.get("line_alpha", 0.6)) * k_prep) * pulse
	if _streak != null and is_instance_valid(_streak):
		var a := 0.9
		if _streak_fade > 0.0:
			_streak_fade -= delta
			a = 0.9 * clampf(_streak_fade / float(look_cfg.get("streak_fade", 0.35)), 0.0, 1.0)
			if _streak_fade <= 0.0:
				_close_streak()
				return
		_place_beam(_streak, _streak_from, center, 1.0)
		(_streak.material_override as StandardMaterial3D).albedo_color.a = a * 0.55


## Battements d'ailes, cabrage, piqué ailes repliées, ailes étalées au sol ; yeux et veines des ailes rouges à la
## préparation. Présentation seulement (horloge locale, jamais de hasard).
func _animate(stage: int, delta: float, k_prep: float) -> void:
	var hz := float(look_cfg.get("wing_beat_hz", 2.2))
	var amp := deg_to_rad(float(look_cfg.get("wing_amp_deg", 34.0)))
	var flap := 0.0
	var sweep := 0.0
	var pitch := 0.0
	var eye := 1.0
	var vein := 0.0
	match stage:
		Stage.ORBIT:
			_flap_phase += delta * hz * TAU
			flap = sin(_flap_phase) * amp + deg_to_rad(6.0)
			pitch = -0.08
		Stage.PREP:
			_flap_phase += delta * hz * 2.6 * TAU
			flap = deg_to_rad(48.0) + sin(_flap_phase) * deg_to_rad(6.0) * k_prep
			sweep = deg_to_rad(-12.0)
			pitch = 0.4 * k_prep
			eye = 1.0 + 5.0 * k_prep
			vein = float(look_cfg.get("vein_glow", 2.5)) * k_prep
		Stage.DIVE:
			flap = deg_to_rad(8.0)
			sweep = deg_to_rad(42.0)
			pitch = -0.75
			eye = 6.0
			vein = float(look_cfg.get("vein_glow", 2.5))
		Stage.GROUND:
			_flap_phase += delta * hz * 0.35 * TAU
			flap = deg_to_rad(-22.0) + sin(_flap_phase) * deg_to_rad(3.0)
			sweep = deg_to_rad(-6.0)
			pitch = 0.12
			eye = 0.6
		Stage.CLIMB:
			_flap_phase += delta * hz * 1.8 * TAU
			flap = sin(_flap_phase) * amp * 1.3 + deg_to_rad(10.0)
			pitch = 0.2
	_pitch = lerpf(_pitch, pitch, 1.0 - exp(-10.0 * delta))
	for w: Dictionary in _wings:
		var n := w["node"] as Node3D
		var s := float(w["side"])
		if is_instance_valid(n):
			n.rotation = Vector3(0.0, -s * sweep, s * flap)
	var bob := -sin(_flap_phase) * 0.05 if stage == Stage.ORBIT or stage == Stage.CLIMB else 0.0
	var size := float(look_cfg.get("visual_scale", 1.0))
	var pose := Transform3D(Basis(Vector3.RIGHT, _pitch).scaled(Vector3.ONE * size), Vector3(0.0, bob, 0.0))
	if _frame != null and is_instance_valid(_frame):
		var pivot := Vector3(0.0, center_offset / maxf(_visual_scale, 0.01), 0.0)
		_frame.transform = Transform3D(pose.basis, pivot + pose.origin - pose.basis * pivot)
		if _torso != null and is_instance_valid(_torso):
			_torso.transform = _frame.transform * _torso_rest
	if _tail != null and is_instance_valid(_tail):
		_tail.rotation.y = sin(_flap_phase * 0.5) * 0.18
	if _eye_mat != null:
		_eye_mat.emission_energy_multiplier = eye
	if _membrane_mat != null:
		_membrane_mat.emission_energy_multiplier = vein


func _on_death(_killed_by_hero: bool) -> void:
	_close_line()
	_close_streak()


func _exit_tree() -> void:
	_close_line()
	_close_streak()
