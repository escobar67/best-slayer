extends "res://src/gameplay/enemies/enemy_base.gd"
## « Fissureur » : contrôleur de zone (feu), bête de roche et de lave, basse et large (demande de Juan David du
## 2026-12-11 ; GDD IA ennemie, § Les types). Rôle validé : il S'ENFONCE dans le sol et attaque en ouvrant des zones.
## Il garde une distance moyenne et ne frappe jamais au contact. Cycle d'attaque :
## 1. Plongée (WINDUP, `burrow` s) : il s'immobilise et s'enfonce dans le sol, terre et braises autour de lui.
## 2. Sous terre (ACTIVE) : invisible et intouchable, il file vers le héros (`tunnel_speed`), une traînée de
##    terre qui se soulève trahit sa course. Toutes les `zone_interval` s il annonce une fissure là où il va frapper
##    (`zone_lead` m devant lui, dans l'axe de sa course) : couloir orange qui se remplit pendant `zone_telegraph` s,
##    puis la fissure s'ouvre (le front court en `fissure_rush` s, éruption une fois par héros) et brûle `burn_time` s.
##    `zone_count` fissures par plongée (+ `zones_bonus` pour un Élite).
## 3. Sortie (RECOVER, `recover` s) : il jaillit du sol là où il est, puis reste vulnérable.
## Contre : sortir de la zone annoncée (ou la traverser au dash), le frapper à sa sortie.
##
## Lisibilité (règle « aucun cercle plat au sol », 2026-12-10) : couloirs à bord organique et rideau de lumière
## (BossZones.mark_corridor) ; la fissure est une vraie crevasse (FissureFx, 2026-12-13 : fêlures qui avancent pendant
## l'annonce, puis terre brûlée, parois sombres, lave au fond, dalles de roche soulevées, éclats chauds), terre projetée.
## Dégâts décidés par l'hôte seul ; les zones affichées chez l'invité suivent la position reçue (ADR-0005).
## Toutes les valeurs viennent de `enemies.json > types > fissureur`.

const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const FissureFx := preload("res://src/vfx/fissure_fx.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")

const DIRT := Color(0.2, 0.16, 0.13)

var preferred_min_distance := 4.5
var preferred_max_distance := 8.0
var trigger_range := 9.0
var attack_cooldown := 3.2
var burrow_base := 0.8
var burrow_time := 0.8
var dig_depth := 1.6
var tunnel_speed := 5.5
var tunnel_stop_distance := 0.8
var recover_time := 1.3
var emerge_rise := 0.45
## Zones : nombre par plongée, intervalle (s), avance devant lui (m), télégraphe (s), taille (m), course du front (s)
var zone_count := 3
var zone_interval := 0.85
var zone_lead := 1.2
var zone_telegraph := 0.75
var zone_length := 4.0
var zone_width := 1.6
var fissure_rush := 0.2
var erupt_knockback := 6.0
## Brûlure après l'éruption : durée (s), dégâts par seconde (avant montée par vague), intervalle (s)
var burn_time := 1.4
var burn_dps := 6.0
var burn_tick := 0.5
var molten := Color("#D8400A")
## Lave de la fissure : teinte chaude du fond de la crevasse et intensité de sa lueur (FissureFx)
var lava_hot := Color("#FF8A2A")
var lava_energy := 0.7
## Réglages de la crevasse (FissureFx), lus dans `fissure_look`
var fissure_look := {}
## Opacité du couloir annoncé (référence des télégraphes : 0,3)
var mark_alpha := 0.08

var _cooldown := 1.5
var _strafe_sign := 1.0
## Hôte : zones ouvertes (centre, direction, âge, héros touchés, prochaine brûlure) et zones lancées cette plongée
var zones: Array[Dictionary] = []
var _spawned := 0
## Présentation locale (hôte et invité) : zones affichées, temps local de la phase, traînée, profondeur du corps
var _fx_zones: Array[Dictionary] = []
var _fx_spawned := 0
var _fx_t := 0.0
var _trail_left := 0.0
var _body_y0 := 0.0
var _layer0 := 0


func _setup() -> void:
	preferred_min_distance = float(data.get("min_distance", 4.5))
	preferred_max_distance = float(data.get("max_distance", 8.0))
	trigger_range = float(data.get("trigger_range", 9.0))
	attack_cooldown = float(data.get("attack_cooldown", 3.2))
	burrow_base = float(data.get("burrow", 0.8))
	burrow_time = burrow_base
	dig_depth = float(data.get("dig_depth", 1.6)) * _visual_scale
	tunnel_speed = float(data.get("tunnel_speed", 5.5))
	tunnel_stop_distance = float(data.get("tunnel_stop_distance", 0.8))
	recover_time = float(data.get("recover", 1.3))
	emerge_rise = maxf(float(data.get("emerge_rise", 0.45)), 0.05)
	zone_count = int(data.get("zone_count", 3)) + (int(elite_mod("zones_bonus")) if is_elite else 0)
	zone_interval = maxf(float(data.get("zone_interval", 0.85)), 0.1)
	zone_lead = float(data.get("zone_lead", 1.2))
	zone_telegraph = float(data.get("zone_telegraph", 0.75))
	zone_length = float(data.get("zone_length", 4.0)) * elite_mod("length_mult")
	zone_width = float(data.get("zone_width", 1.6)) * elite_mod("width_mult")
	fissure_rush = maxf(float(data.get("fissure_rush", 0.2)), 0.05)
	erupt_knockback = float(data.get("knockback", 6.0))
	burn_time = float(data.get("burn_time", 1.4))
	burn_dps = float(data.get("burn_dps", 6.0))
	burn_tick = maxf(float(data.get("burn_tick", 0.5)), 0.1)
	molten = Color(str(data.get("molten_color", "#D8400A")))
	lava_hot = Color(str(data.get("lava_hot_color", "#FF8A2A")))
	lava_energy = float(data.get("lava_energy", 0.7))
	mark_alpha = float(data.get("mark_alpha", 0.08))
	fissure_look = (data.get("fissure_look", {}) as Dictionary).duplicate(true)
	fissure_look["molten"] = molten
	fissure_look["hot"] = lava_hot
	fissure_look["energy"] = lava_energy
	_layer0 = collision_layer
	if is_instance_valid(body):
		_body_y0 = body.position.y
	if not Rng.is_authority():
		return   # invité réseau : une réplique ne tire aucun hasard ; l'hôte décide
	var ai := Rng.stream("enemy_ai")
	_strafe_sign = 1.0 if ai.chance(0.5) else -1.0
	var first: Array = data.get("first_attack_delay", [1.0, 2.0])
	_cooldown = ai.range_f(float(first[0]), float(first[1]))


## Durée sous terre : la dernière zone a fini son télégraphe et sa course.
func underground_time() -> float:
	return float(maxi(zone_count - 1, 0)) * zone_interval + zone_telegraph + fissure_rush


func _physics_process(delta: float) -> void:
	super(delta)
	if Rng.is_authority() and not is_dead:
		_tick_zones(delta)


func _think(delta: float) -> Vector3:
	var to_player := player_offset()
	to_player.y = 0.0
	var dist := to_player.length()
	match ai_phase:
		Phase.MOVE:
			if not has_target() or dist < 0.1:
				return Vector3.ZERO
			face(to_player, delta)
			_cooldown -= delta
			if _cooldown <= 0.0 and dist < trigger_range and is_decision_tick():
				burrow_time = prep_time(burrow_base)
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
			if has_target() and dist > 0.1:
				face(to_player, delta * 0.6)
			set_glow(clampf(phase_time / burrow_time, 0.0, 1.0) * 4.0)
			if phase_time >= burrow_time:
				set_phase(Phase.ACTIVE)
		Phase.ACTIVE:
			# Une zone toutes les zone_interval s, là où il va frapper (devant lui, dans l'axe de sa course)
			while _spawned < zone_count and phase_time >= float(_spawned) * zone_interval:
				_spawned += 1
				zones.append({"center": zone_center(global_position, _flat_forward(), zone_lead), "dir": _flat_forward(),
						"age": 0.0, "hit": [], "burn_next": 0.0})
			if phase_time >= underground_time():
				set_phase(Phase.RECOVER)
				return Vector3.ZERO
			if not has_target() or dist < tunnel_stop_distance:
				return Vector3.ZERO
			face(to_player, delta * 2.0)
			return to_player / dist * tunnel_speed
		Phase.RECOVER:
			if phase_time >= recover_time:
				_cooldown = attack_cooldown * Rng.stream("enemy_ai").range_f(0.85, 1.15)
				if Rng.stream("enemy_ai").chance(0.3):
					_strafe_sign *= -1.0
				set_phase(Phase.MOVE)
	return Vector3.ZERO


## Sous terre, il est hors d'atteinte.
func is_invulnerable_now() -> bool:
	return ai_phase == Phase.ACTIVE


## Centre d'une zone lancée depuis `at` vers `dir` : `lead` m devant lui, au sol. Pure.
static func zone_center(at: Vector3, dir: Vector3, lead: float) -> Vector3:
	return Vector3(at.x, 0.0, at.z) + Vector3(dir.x, 0.0, dir.z).normalized() * lead


## Longueur ouverte de la fissure `t` s après l'éruption : le front court de 0 à `length` en `rush` s. Pure.
static func fissure_reach(t: float, rush: float, length: float) -> float:
	return length * clampf(t / maxf(rush, 0.001), 0.0, 1.0)


## Vrai si `p` est dans la partie ouverte (`reach` m) de la fissure qui part de `origin` vers `dir`. Pure.
static func in_fissure(p: Vector3, origin: Vector3, dir: Vector3, reach: float, half_width: float) -> bool:
	return reach > 0.0 and BossZones.in_corridor(p, origin, dir, reach, half_width)


## Bout arrière d'une zone (le front part de là) : la zone est centrée sur `center`, longue de `length`. Pure.
static func zone_origin(center: Vector3, dir: Vector3, length: float) -> Vector3:
	return center - Vector3(dir.x, 0.0, dir.z).normalized() * length * 0.5


## Hôte : télégraphe, éruption (une fois par héros et par zone), brûlure douce, puis la zone se referme. Les zones
## vivent au-delà de la plongée (elles brûlent encore quand il ressort).
func _tick_zones(delta: float) -> void:
	for i in range(zones.size() - 1, -1, -1):
		var z: Dictionary = zones[i]
		z["age"] = float(z["age"]) + delta
		var t := float(z["age"]) - zone_telegraph
		if t < 0.0:
			continue
		var origin := zone_origin(z["center"], z["dir"], zone_length)
		if t <= fissure_rush + delta:
			var reach := fissure_reach(t, fissure_rush, zone_length)
			for hero: Node3D in living_heroes():
				if hero in (z["hit"] as Array):
					continue
				if in_fissure(hero.global_position, origin, z["dir"], reach, zone_width * 0.5):
					(z["hit"] as Array).append(hero)
					Combat.hit(hero, damage, hero.global_position - (z["dir"] as Vector3), erupt_knockback,
							enemy_opts({"area": true, "tag": "fissure"}))
			if t <= fissure_rush:
				continue
		if t >= fissure_rush + burn_time:
			zones.remove_at(i)
			continue
		z["burn_next"] = float(z["burn_next"]) - delta
		if float(z["burn_next"]) > 0.0:
			continue
		z["burn_next"] = burn_tick
		for hero: Node3D in living_heroes():
			if in_fissure(hero.global_position, origin, z["dir"], zone_length, zone_width * 0.5):
				Combat.hit(hero, burn_dps * burn_tick, hero.global_position, 0.0,
						enemy_opts({"area": true, "soft": true, "tag": "fissure_burn"}))


func _flat_forward() -> Vector3:
	var f := forward()
	f.y = 0.0
	return f.normalized() if f.length() > 0.01 else Vector3.FORWARD


func _on_phase_entered(p: int) -> void:
	super._on_phase_entered(p)
	_fx_t = 0.0
	match p:
		Phase.WINDUP:
			_set_buried(false)
			_dig_burst(0.6)
		Phase.ACTIVE:
			_spawned = 0
			_fx_spawned = 0
			_set_buried(true)
			_dig_burst(1.0)
		Phase.RECOVER:
			_set_buried(false)
			_dig_burst(1.4)
			Audio.play("fissureur_eruption", global_position)
			Feedback.shake_near("fissureur_eruption", global_position)
			on_attack_performed(global_position)
		_:
			if not is_dead:
				_set_buried(false)
			_set_depth(0.0)


## Sous terre : corps et barre de vie cachés, plus de collision avec les héros ni les coups.
func _set_buried(buried: bool) -> void:
	if is_instance_valid(body):
		body.visible = not buried
	if is_instance_valid(health_bar):
		health_bar.visible = not buried and not is_dead
	if not is_dead:
		collision_layer = 0 if buried else _layer0


func _set_depth(k: float) -> void:
	if is_instance_valid(body):
		body.position.y = _body_y0 - dig_depth * clampf(k, 0.0, 1.0)


## Terre et braises projetées en volume autour de lui (pas de disque au sol).
func _dig_burst(strength: float) -> void:
	if get_parent() == null:
		return
	var at := Vector3(global_position.x, 0.25, global_position.z)
	FxBursts.emit(get_parent(), FxBursts.DEBRIS, at, Vector3.UP, DIRT, int(10 * strength), 1.0, 1.2 * strength, 1.0, 50.0)
	FxBursts.emit(get_parent(), FxBursts.SMOKE, at + Vector3(0.0, 0.3, 0.0), Vector3.UP, Color(0.14, 0.12, 0.1, 0.6),
			int(4 * strength), 1.0, 1.2, 1.2)
	FxBursts.emit(get_parent(), FxBursts.EMBERS, at, Vector3.UP, molten.lightened(0.2), int(8 * strength), 1.0, 1.0, 0.9)


func _on_death(_killed_by_hero: bool) -> void:
	_clear_fx()


func _exit_tree() -> void:
	_clear_fx()


func _clear_fx() -> void:
	for z: Dictionary in _fx_zones:
		_free(z.get("mark"))
		_free(z.get("fissure"))
	_fx_zones.clear()


static func _free(n: Variant) -> void:
	if n is Node and is_instance_valid(n):
		(n as Node).queue_free()


## Présentation locale (ADR-0005, chez l'invité aussi) : plongée, traînée sous terre, zones annoncées puis ouvertes.
func _process(delta: float) -> void:
	_fx_t += delta
	match ai_phase:
		Phase.WINDUP:
			_set_depth(_fx_t / maxf(burrow_time, 0.01))
		Phase.ACTIVE:
			_set_depth(1.0)
			while _fx_spawned < zone_count and _fx_t >= float(_fx_spawned) * zone_interval:
				_fx_spawned += 1
				_spawn_fx_zone(zone_center(global_position, _flat_forward(), zone_lead), _flat_forward())
			_trail_left -= delta
			if _trail_left <= 0.0 and get_parent() != null:
				_trail_left = 0.12
				var at := Vector3(global_position.x, 0.12, global_position.z)
				FxBursts.emit(get_parent(), FxBursts.DEBRIS, at, Vector3.UP, DIRT, 4, 0.7, 0.9, 0.8, 40.0)
				FxBursts.emit(get_parent(), FxBursts.EMBERS, at, Vector3.UP, molten, 3, 0.6, 0.8, 0.7)
		Phase.RECOVER:
			_set_depth(1.0 - _fx_t / emerge_rise)
	_advance_fx_zones(delta)


func _spawn_fx_zone(center: Vector3, dir: Vector3) -> void:
	if get_parent() == null:
		return
	var c := _telegraph_color()
	var origin := zone_origin(center, dir, zone_length)
	# Couloir annoncé très discret (référence 0,3) : la bande qui s'assombrit et se fêle (FissureFx) porte l'annonce ;
	# rempli à fond, l'aplat orange du couloir se lisait comme un tapis (audit du 2026-12-12)
	var mark := BossZones.mark_corridor(get_parent(), origin, dir, zone_length, zone_width,
			Color(c.r, c.g, c.b, mark_alpha))
	mark.add_to_group(&"fx")
	# Forme de la crevasse : hachage de la position (même forme chez l'hôte et l'invité, sans tirage de jeu)
	var fissure := FissureFx.make(get_parent(), origin, dir, zone_length, zone_width, fissure_look,
			fissure_seed(center, _fx_spawned))
	fissure.add_to_group(&"fx")
	Audio.play_telegraph(enemy_id, center)
	_fx_zones.append({"center": center, "dir": dir, "age": 0.0, "mark": mark, "fissure": fissure, "erupted": false,
			"crust": 0.0})


## Graine de forme d'une fissure : hachage de son centre (arrondi au décimètre) et de son rang. Pure.
static func fissure_seed(center: Vector3, index: int) -> float:
	return fposmod(roundf(center.x * 10.0) * 0.731 + roundf(center.z * 10.0) * 1.137 + float(index) * 3.71, 97.0)


func _advance_fx_zones(delta: float) -> void:
	for i in range(_fx_zones.size() - 1, -1, -1):
		var z: Dictionary = _fx_zones[i]
		z["age"] = float(z["age"]) + delta
		var t := float(z["age"]) - zone_telegraph
		var origin := zone_origin(z["center"], z["dir"], zone_length)
		if t < 0.0:
			var k := float(z["age"]) / maxf(zone_telegraph, 0.01)
			BossZones.set_progress(z["mark"], k)
			FissureFx.telegraph(z["fissure"], k)
			# La terre se soulève le long de la future fissure (annonce en volume)
			z["crust"] = float(z["crust"]) - delta
			if float(z["crust"]) <= 0.0 and get_parent() != null:
				z["crust"] = 0.15
				var along := fposmod(float(z["age"]) * 3.1, 1.0) * zone_length * k
				FxBursts.emit(get_parent(), FxBursts.DEBRIS, origin + (z["dir"] as Vector3) * along + Vector3(0, 0.1, 0),
						Vector3.UP, DIRT, 3, 0.5, 0.6, 0.7, 30.0)
			continue
		if not bool(z["erupted"]):
			z["erupted"] = true
			_free(z["mark"])
			z["mark"] = null
			FissureFx.erupt(z["fissure"])
			Audio.play("fissureur_eruption", z["center"])
			Feedback.shake_near("fissureur_eruption", z["center"])
		var heat := 1.0 - clampf((t - fissure_rush) / maxf(burn_time, 0.01), 0.0, 1.0)
		FissureFx.advance(z["fissure"], t, heat, delta, fissure_rush)
		if t <= fissure_rush and get_parent() != null:
			var at := origin + (z["dir"] as Vector3) * fissure_reach(t, fissure_rush, zone_length) + Vector3(0, 0.15, 0)
			FxBursts.emit(get_parent(), FxBursts.SMOKE, at + Vector3(0, 0.2, 0), Vector3.UP, Color(0.16, 0.13, 0.11, 0.6),
					2, 1.0, 0.9, 0.8)
			FxBursts.emit(get_parent(), FxBursts.SPARKS, at, Vector3.UP, molten.lightened(0.3), 6, 0.7, 1.0, 0.8, 30.0)
		if heat <= 0.0:
			_free(z["fissure"])
			_fx_zones.remove_at(i)
