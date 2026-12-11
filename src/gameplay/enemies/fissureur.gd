extends "res://src/gameplay/enemies/enemy_base.gd"
## « Fissureur » : contrôleur de zone (feu), bête de roche et de lave, basse et large (demande de Juan David du
## 2026-12-11 ; GDD IA ennemie, § Les types). Il garde une distance moyenne et ne frappe jamais au contact : il se
## cabre, poings levés, puis les écrase au sol et une fissure de lave s'ouvre devant lui, en ligne droite vers le
## héros, sur toute sa longueur. Le front de la fissure court du Fissureur vers le bout (`fissure_rush` s) : chaque
## héros touché par le front prend l'éruption une seule fois ; la fissure brûle ensuite un instant (dégâts doux).
## Contre : se décaler sur le côté pendant la préparation (la ligne se fige après `turn_lock_fraction`), traverser
## au dash, ou le frapper pendant sa longue récupération (il reste accroupi tant que la fissure brûle).
##
## Lisibilité (règle « aucun cercle plat au sol », 2026-12-10) : pendant la préparation, couloir orange au sol à bord
## organique et rideau de lumière (BossZones.mark_corridor), qui suit son orientation puis se fige ; à l'éruption,
## rivière de lave qui court (CouleeFx : flammes, braises, fumée, lueur) et croûte projetée en volume le long du front.
## Toutes les valeurs viennent de `enemies.json > types > fissureur`.

const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const CouleeFx := preload("res://src/vfx/coulee_fx.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")

var preferred_min_distance := 4.5
var preferred_max_distance := 8.0
var trigger_range := 9.0
var attack_cooldown := 3.2
var windup_base := 0.9
var windup_time := 0.9
var turn_lock_fraction := 0.6
var recover_time := 1.4
## Fissure : départ devant ses poings (m), longueur, largeur, durée de course du front (s), recul de l'éruption
var fissure_start := 1.2
var fissure_length := 9.0
var fissure_width := 1.5
var fissure_rush := 0.3
var erupt_knockback := 6.0
## Brûlure après l'éruption : durée (s), dégâts par seconde (avant montée par vague), intervalle (s)
var burn_time := 1.4
var burn_dps := 6.0
var burn_tick := 0.5
var molten := Color("#FF7A1A")

var _cooldown := 1.5
var _strafe_sign := 1.0
## Direction de la fissure en cours (figée à l'éruption), héros déjà touchés par le front, brûlure restante
var _dir := Vector3.FORWARD
var _hit: Array[Node3D] = []
var _burn_left := 0.0
var _burn_next := 0.0
## Présentation locale (ADR-0005 : chez l'invité aussi, à la réception des phases) : marque, coulée, âges (s)
var _mark: MeshInstance3D
var _mark_age := 0.0
var _coulee: Node3D
var _coulee_t := 0.0
var _crust_left := 0.0


func _setup() -> void:
	preferred_min_distance = float(data.get("min_distance", 4.5))
	preferred_max_distance = float(data.get("max_distance", 8.0))
	trigger_range = float(data.get("trigger_range", 9.0))
	attack_cooldown = float(data.get("attack_cooldown", 3.2))
	windup_base = float(data.get("windup", 0.9))
	windup_time = windup_base
	turn_lock_fraction = clampf(float(data.get("turn_lock_fraction", 0.6)), 0.0, 1.0)
	recover_time = float(data.get("recover", 1.4))
	fissure_start = float(data.get("fissure_start", 1.2)) * _visual_scale
	fissure_length = float(data.get("fissure_length", 9.0)) * elite_mod("length_mult")
	fissure_width = float(data.get("fissure_width", 1.5)) * elite_mod("width_mult")
	fissure_rush = maxf(float(data.get("fissure_rush", 0.3)), 0.05)
	erupt_knockback = float(data.get("knockback", 6.0))
	burn_time = float(data.get("burn_time", 1.4))
	burn_dps = float(data.get("burn_dps", 6.0))
	burn_tick = maxf(float(data.get("burn_tick", 0.5)), 0.1)
	molten = Color(str(data.get("molten_color", "#FF7A1A")))
	if not Rng.is_authority():
		return   # invité réseau : une réplique ne tire aucun hasard ; l'hôte décide
	var ai := Rng.stream("enemy_ai")
	_strafe_sign = 1.0 if ai.chance(0.5) else -1.0
	var first: Array = data.get("first_attack_delay", [1.0, 2.0])
	_cooldown = ai.range_f(float(first[0]), float(first[1]))


func _think(delta: float) -> Vector3:
	var to_player := player_offset()
	var dist := to_player.length()
	match ai_phase:
		Phase.MOVE:
			if not has_target() or dist < 0.1:
				return Vector3.ZERO
			face(to_player, delta)
			_cooldown -= delta
			if _cooldown <= 0.0 and dist < trigger_range and is_decision_tick():
				windup_time = prep_time(windup_base)
				Audio.play_telegraph(enemy_id, global_position)
				set_phase(Phase.WINDUP)
				return Vector3.ZERO
			var dir := to_player / dist
			if dist > preferred_max_distance:
				return dir * move_speed
			if dist < preferred_min_distance:
				return -dir * move_speed * 0.8
			return dir.cross(Vector3.UP) * _strafe_sign * move_speed * 0.4
		Phase.WINDUP:
			if phase_time < windup_time * turn_lock_fraction:
				face(to_player, delta * 0.6)
			set_glow(clampf(phase_time / windup_time, 0.0, 1.0) * 4.0)
			if phase_time >= windup_time:
				set_phase(Phase.ACTIVE)
		Phase.ACTIVE:
			_sweep_front(fissure_reach(phase_time, fissure_rush, fissure_length))
			if phase_time >= fissure_rush:
				_sweep_front(fissure_length)
				set_phase(Phase.RECOVER)
		Phase.RECOVER:
			_burn(delta)
			if phase_time >= recover_time:
				_cooldown = attack_cooldown * Rng.stream("enemy_ai").range_f(0.85, 1.15)
				if Rng.stream("enemy_ai").chance(0.3):
					_strafe_sign *= -1.0
				set_phase(Phase.MOVE)
	return Vector3.ZERO


## Longueur ouverte de la fissure `t` s après l'éruption : le front court de 0 à `length` en `rush` s. Pure.
static func fissure_reach(t: float, rush: float, length: float) -> float:
	return length * clampf(t / maxf(rush, 0.001), 0.0, 1.0)


## Vrai si `p` est dans la partie ouverte (`reach` m) de la fissure qui part de `origin` vers `dir`. Pure.
static func in_fissure(p: Vector3, origin: Vector3, dir: Vector3, reach: float, half_width: float) -> bool:
	return reach > 0.0 and BossZones.in_corridor(p, origin, dir, reach, half_width)


## Point de départ de la fissure (au sol, devant ses poings).
func fissure_origin() -> Vector3:
	return Vector3(global_position.x, 0.0, global_position.z) + _dir * fissure_start


## Éruption : chaque héros que le front atteint est touché une seule fois (GDD IA ennemie, règle 3).
func _sweep_front(reach: float) -> void:
	for hero: Node3D in living_heroes():
		if hero in _hit:
			continue
		if in_fissure(hero.global_position, fissure_origin(), _dir, reach, fissure_width * 0.5):
			_hit.append(hero)
			Combat.hit(hero, damage, fissure_origin() + _dir * maxf(reach - 1.0, 0.0), erupt_knockback,
					enemy_opts({"area": true, "tag": "fissure"}))


## Brûlure de la fissure ouverte : dégâts doux par intervalle sur toute sa longueur, tant qu'elle brûle.
func _burn(delta: float) -> void:
	if _burn_left <= 0.0:
		return
	_burn_left -= delta
	_burn_next -= delta
	if _burn_next > 0.0:
		return
	_burn_next = burn_tick
	for hero: Node3D in living_heroes():
		if in_fissure(hero.global_position, fissure_origin(), _dir, fissure_length, fissure_width * 0.5):
			Combat.hit(hero, burn_dps * burn_tick, hero.global_position, 0.0,
					enemy_opts({"area": true, "soft": true, "tag": "fissure_burn"}))


## Le Fissureur ne frappe jamais au contact : interrompu, il garde son cycle (pas de fissure).
func _on_phase_entered(p: int) -> void:
	super._on_phase_entered(p)
	match p:
		Phase.WINDUP:
			_burn_left = 0.0
			_show_mark()
		Phase.ACTIVE:
			_erupt()
		Phase.RECOVER:
			_hide_mark()
		_:
			_burn_left = 0.0
			_hide_mark()
			_end_coulee()


func _on_death(_killed_by_hero: bool) -> void:
	_hide_mark()
	_end_coulee()


func _exit_tree() -> void:
	_hide_mark()
	_end_coulee()


## Coup au sol : la direction se fige, le couloir de la préparation cède la place à la lave qui court.
func _erupt() -> void:
	var f := forward()
	f.y = 0.0
	_dir = f.normalized() if f.length() > 0.01 else Vector3.FORWARD
	_hit.clear()
	_burn_left = burn_time
	_burn_next = 0.0
	_hide_mark()
	_end_coulee()
	if get_parent() == null:
		return
	var lanes: Array[Vector3] = [_dir]
	_coulee = CouleeFx.make(get_parent(), global_position, lanes, fissure_start, fissure_length, fissure_width, molten)
	_coulee_t = 0.0
	_crust_left = 0.0
	CouleeFx.burst(get_parent(), global_position, lanes, molten)
	Audio.play("fissureur_eruption", fissure_origin())
	Feedback.shake_near("fissureur_eruption", fissure_origin() + _dir * fissure_length * 0.3)
	on_attack_performed(fissure_origin())


func _show_mark() -> void:
	_hide_mark()
	if get_parent() == null:
		return
	var c := _telegraph_color()
	_mark = BossZones.mark_corridor(get_parent(), global_position, forward(), fissure_length, fissure_width,
			Color(c.r, c.g, c.b, 0.3))
	_mark.add_to_group(&"fx")
	_mark_age = 0.0
	_sync_mark()


func _hide_mark() -> void:
	if is_instance_valid(_mark):
		_mark.queue_free()
	_mark = null


## La marque suit l'orientation du corps (donc se fige avec lui) ; la jauge suit la préparation.
func _sync_mark() -> void:
	if not is_instance_valid(_mark) or not is_instance_valid(body):
		return
	var f := forward()
	f.y = 0.0
	f = f.normalized() if f.length() > 0.01 else Vector3.FORWARD
	var center := Vector3(global_position.x, 0.0, global_position.z) + f * (fissure_start + fissure_length * 0.5)
	_mark.global_position = Vector3(center.x, BossZones.MARK_HEIGHT, center.z)
	_mark.rotation.y = atan2(-f.x, -f.z)
	BossZones.set_progress(_mark, clampf(_mark_age / maxf(windup_time, 0.01), 0.0, 1.0))


func _end_coulee() -> void:
	if is_instance_valid(_coulee):
		_coulee.queue_free()
	_coulee = null


func _process(delta: float) -> void:
	_mark_age += delta
	_sync_mark()
	if not is_instance_valid(_coulee):
		return
	_coulee_t += delta
	var heat := 1.0 - clampf((_coulee_t - fissure_rush) / maxf(burn_time, 0.01), 0.0, 1.0)
	CouleeFx.advance(_coulee, _coulee_t, heat, delta, fissure_rush)
	# Croûte projetée en volume au passage du front (la terre se fend, pas un trait plat au sol)
	_crust_left -= delta
	if _coulee_t <= fissure_rush and _crust_left <= 0.0:
		_crust_left = 0.05
		var at := Vector3(global_position.x, 0.15, global_position.z) + _dir * (fissure_start
				+ fissure_reach(_coulee_t, fissure_rush, fissure_length))
		FxBursts.emit(get_parent(), FxBursts.DEBRIS, at, Vector3.UP, Color(0.18, 0.15, 0.14), 6, 0.9, 1.3, 0.9, 35.0)
		FxBursts.emit(get_parent(), FxBursts.SPARKS, at, Vector3.UP, molten.lightened(0.3), 8, 0.7, 1.0, 0.8, 30.0)
	if heat <= 0.0:
		_end_coulee()
