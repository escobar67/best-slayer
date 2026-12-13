extends RefCounted
## Laser verrouillé du Crapaud (Mère-Crachat, attaque `jet`) : logique pure, testée. Remplace le balayage (demande de
## Juan David du 2026-12-10) : une cible se pose sur UN héros (en coop, un seul des quatre), le suit pendant
## `lock_time`, puis se fige ; le reste de la préparation laisse le temps de sortir de la ligne. Puis un gros laser
## horizontal traverse toute l'arène dans cette direction pendant `beam_time` (2e retour du même jour) : TOUS les héros
## dans le faisceau sont touchés, un coup toutes les `tick` s.
## Réglages : `bosses.json > mere_crachat > attacks > jet`.
##
## Exemple :
##   var i := LaserLock.pick_index(heroes.size(), Rng.stream("boss").float01())
##   if LaserLock.is_locked(elapsed, cfg): …   # la cible ne bouge plus
##   if LaserLock.hits(boss_pos, dir, length, hero_pos, cfg) and LaserLock.can_hit(last, now, cfg): Combat.hit(…)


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


## Direction du tir au sol, du boss vers le point visé (normalisée). Point confondu avec le boss → `fallback`.
static func aim_dir(boss_pos: Vector3, point: Vector3, fallback := Vector3.FORWARD) -> Vector3:
	var off := Vector3(point.x - boss_pos.x, 0.0, point.z - boss_pos.z)
	return off.normalized() if off.length() > 0.01 else fallback


## Longueur du faisceau : il traverse l'arène jusqu'au premier mur (`wall` m, < 0 si aucun) sans dépasser
## `max_length`. Exemple : mur à 34 m, portée 70 → 34 m ; aucun mur → 70 m.
static func beam_length(wall: float, cfg: Dictionary) -> float:
	var limit := float(cfg.get("max_length", 70.0))
	return minf(wall, limit) if wall >= 0.0 else limit


## Vrai si un héros en `hero_pos` est dans le faisceau : ligne au sol partant du boss selon `dir` (normalisée),
## de `front` m (devant la gueule) à `length` m, à moins de `width` / 2 de l'axe. Tous les héros sont concernés.
static func hits(boss_pos: Vector3, dir: Vector3, length: float, hero_pos: Vector3, cfg: Dictionary) -> bool:
	var d := Vector2(dir.x, dir.z)
	if d.length() < 0.01:
		return false
	d = d.normalized()
	var rel := Vector2(hero_pos.x - boss_pos.x, hero_pos.z - boss_pos.z)
	var along := rel.dot(d)
	var lateral := absf(rel.cross(d))
	return along >= float(cfg.get("front", 1.0)) and along <= length and lateral <= float(cfg.get("width", 4.5)) * 0.5


## Vrai si un héros touché pour la dernière fois à `last_t` (s depuis le tir, < 0 = jamais) peut l'être à nouveau
## à `now` : un coup toutes les `tick` s tant qu'il reste dans le faisceau.
static func can_hit(last_t: float, now: float, cfg: Dictionary) -> bool:
	return last_t < 0.0 or now - last_t >= float(cfg.get("tick", 0.25)) - 0.0001


## Côté vers lequel pousser un héros touché, pour l'éjecter du faisceau (perpendiculaire à `dir`, au sol).
static func push_dir(boss_pos: Vector3, dir: Vector3, hero_pos: Vector3) -> Vector3:
	var side := Vector3(-dir.z, 0.0, dir.x).normalized()
	var rel := Vector3(hero_pos.x - boss_pos.x, 0.0, hero_pos.z - boss_pos.z)
	return side if rel.dot(side) >= 0.0 else -side


## Enveloppe d'intensité du tir (0..1) à `t` secondes sur `beam_time` : éclat d'ouverture, plateau, extinction.
## Exemple : `fire_envelope(0.0, 0.8, cfg)` → 1 (le tir part plein), puis s'éteint sur `fade` s à la fin.
static func fire_envelope(t: float, beam_time: float, cfg: Dictionary) -> float:
	if t < 0.0 or t > beam_time:
		return 0.0
	var fade := clampf(float(cfg.get("fade", 0.25)), 0.01, beam_time)
	return clampf((beam_time - t) / fade, 0.0, 1.0)
