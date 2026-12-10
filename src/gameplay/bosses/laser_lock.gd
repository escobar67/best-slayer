extends RefCounted
## Laser verrouillé du Crapaud (Mère-Crachat, attaque `jet`) : logique pure, testée. Remplace le balayage (demande de
## Juan David du 2026-12-10) : une cible se pose sur UN héros (en coop, un seul des quatre), le suit pendant
## `lock_time`, puis se fige ; le héros a le reste de la préparation pour sortir de la ligne avant le tir.
## Réglages : `bosses.json > mere_crachat > attacks > jet`.
##
## Exemple :
##   var i := LaserLock.pick_index(heroes.size(), Rng.stream("boss").float01())
##   if LaserLock.is_locked(elapsed, cfg): …   # la cible ne bouge plus
##   if LaserLock.hits(boss_pos, lock_point, hero_pos, cfg): Combat.hit(…)


## Héros visé parmi `count` vivants, tiré par `roll` (0..1, flux `boss`). -1 s'il n'y en a aucun.
static func pick_index(count: int, roll: float) -> int:
	if count <= 0:
		return -1
	return clampi(int(floor(clampf(roll, 0.0, 0.999999) * float(count))), 0, count - 1)


## Vrai une fois la cible figée : `elapsed` secondes de préparation ≥ `lock_time`.
static func is_locked(elapsed: float, cfg: Dictionary) -> bool:
	return elapsed >= float(cfg.get("lock_time", 1.0))


## Temps laissé au héros pour esquiver une fois la cible figée (reste de la préparation), ≥ 0.
static func dodge_window(windup: float, cfg: Dictionary) -> float:
	return maxf(windup - float(cfg.get("lock_time", 1.0)), 0.0)


## Point suivi par la cible : rapproche `current` de `target` (au sol) à `follow_speed` m/s au plus.
static func follow(current: Vector3, target: Vector3, delta: float, cfg: Dictionary) -> Vector3:
	var flat := Vector3(target.x, 0.0, target.z)
	return Vector3(current.x, 0.0, current.z).move_toward(flat, float(cfg.get("follow_speed", 12.0)) * delta)


## Point visé borné à `max_range` m du boss (au sol). Exemple : boss à l'origine, cible à 30 m, portée 20 → 20 m.
static func clamp_range(boss_pos: Vector3, point: Vector3, cfg: Dictionary) -> Vector3:
	var off := Vector3(point.x - boss_pos.x, 0.0, point.z - boss_pos.z)
	var limit := float(cfg.get("max_range", 20.0))
	if off.length() > limit:
		off = off.normalized() * limit
	return Vector3(boss_pos.x, 0.0, boss_pos.z) + off


## Distance au sol (depuis le boss) où le faisceau, droit de la bouche au point visé à `length` m, passe sous
## `beam.hit_height` : avant, il passe au-dessus des têtes. Exemple : bouche 2,4 m devant à 3 m, sol à 16 m → 7,39 m.
static func beam_reach(length: float, beam: Dictionary) -> float:
	var front := float(beam.get("muzzle_forward", 2.4))
	var high := maxf(float(beam.get("muzzle_height", 3.0)), 0.01)
	var hit_h := clampf(float(beam.get("hit_height", 1.9)), 0.0, high)
	return length - (length - front) * hit_h / high


## Vrai si le tir touche un héros en `hero_pos` : sur la ligne au sol du boss au point visé, là où le faisceau est
## assez bas (`beam_reach`), à moins de `width` / 2 ; ou dans l'explosion (`impact_radius`) autour du point visé.
static func hits(boss_pos: Vector3, aim: Vector3, hero_pos: Vector3, cfg: Dictionary) -> bool:
	var a := Vector2(boss_pos.x, boss_pos.z)
	var b := Vector2(aim.x, aim.z)
	var p := Vector2(hero_pos.x, hero_pos.z)
	if p.distance_to(b) <= float(cfg.get("impact_radius", 2.2)):
		return true
	var length := a.distance_to(b)
	if length < 0.01:
		return false
	var dir := (b - a) / length
	var along := (p - a).dot(dir)
	var lateral := absf((p - a).cross(dir))
	var reach := beam_reach(length, cfg.get("beam", {}))
	return along >= reach and along <= length and lateral <= float(cfg.get("width", 2.0)) * 0.5


## Enveloppe d'intensité du tir (0..1) à `t` secondes sur `beam_time` : éclat d'ouverture, plateau, extinction.
## Exemple : `fire_envelope(0.0, 0.8, cfg)` → 1 (le tir part plein), puis s'éteint sur `fade` s à la fin.
static func fire_envelope(t: float, beam_time: float, cfg: Dictionary) -> float:
	if t < 0.0 or t > beam_time:
		return 0.0
	var fade := clampf(float(cfg.get("fade", 0.25)), 0.01, beam_time)
	return clampf((beam_time - t) / fade, 0.0, 1.0)
