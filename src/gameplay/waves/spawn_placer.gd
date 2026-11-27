extends RefCounted
## Points d'apparition (GDD Vagues & apparitions : F6 anneau, R7 groupes, R9 contraintes).
## Logique pure : le test « sol libre » est un Callable injecté (requête physique dans le jeu, faux sol dans les
## tests) ; positions des héros et des zones dangereuses passées en Vector3. Tous les tirages dans le flux `spawns`.
##
## Exemple :
##   var pos := SpawnPlacer.pick(anchor, hero_positions, hazard_positions, cfg, Rng.stream("spawns"), is_free)

const GameRng := preload("res://src/core/game_rng.gd")


## Distance horizontale (plan XZ).
static func flat_distance(a: Vector3, b: Vector3) -> float:
	return Vector2(a.x - b.x, a.z - b.z).length()


## Plus petite distance horizontale de `p` à un point de `points` (INF si vide).
static func nearest(p: Vector3, points: Array) -> float:
	var best := INF
	for q: Vector3 in points:
		best = minf(best, flat_distance(p, q))
	return best


## Dans l'arène : le carré `arena_half_size`, ou le disque `arena_radius` (> 0) d'une arène ronde comme le Radôme 12
## (réglage de la carte, `arena_maps.json`). Exemple : `in_arena(Vector3(25, 0, 25), {"arena_radius": 28.5})` → false.
static func in_arena(p: Vector3, cfg: Dictionary) -> bool:
	var r := float(cfg.get("arena_radius", 0.0))
	if r > 0.0:
		return Vector2(p.x, p.z).length() <= r
	var h := float(cfg.get("arena_half_size", 27.0))
	return absf(p.x) <= h and absf(p.z) <= h


## Ramène un point dans l'arène (carré, ou disque d'une arène ronde, vers le centre).
static func clamp_to_arena(p: Vector3, cfg: Dictionary) -> Vector3:
	var r := float(cfg.get("arena_radius", 0.0))
	if r > 0.0:
		var flat := Vector2(p.x, p.z)
		if flat.length() > r:
			flat = flat.normalized() * r
		return Vector3(flat.x, p.y, flat.y)
	var h := float(cfg.get("arena_half_size", 27.0))
	return Vector3(clampf(p.x, -h, h), p.y, clampf(p.z, -h, h))


## Filet de sécurité (signalement du 2026-11-27 : un ennemi derrière le muret du Radôme 12 bloquait la vague) : vrai
## si `p` est sorti de l'arène de plus de `escape_margin` m, donc derrière le muret, là où aucun héros ne l'atteint.
## Exemple : `escaped(Vector3(32, 0, 0), {"arena_radius": 28.5, "escape_margin": 2.2})` → true (30,7 m au plus).
static func escaped(p: Vector3, cfg: Dictionary) -> bool:
	var margin := float(cfg.get("escape_margin", 4.0))
	var r := float(cfg.get("arena_radius", 0.0))
	if r > 0.0:
		return Vector2(p.x, p.z).length() > r + margin
	var h := float(cfg.get("arena_half_size", 27.0)) + margin
	return absf(p.x) > h or absf(p.z) > h


## R9 : essai valable = dans l'arène, sol libre, à ≥ `spawn_min_distance` de tout héros et
## ≥ `spawn_hazard_distance` de toute zone dangereuse.
static func is_valid(p: Vector3, heroes: Array, hazards: Array, cfg: Dictionary, is_free: Callable) -> bool:
	return in_arena(p, cfg) and nearest(p, heroes) >= float(cfg.get("spawn_min_distance", 8.0)) \
		and nearest(p, hazards) >= float(cfg.get("spawn_hazard_distance", 4.0)) and bool(is_free.call(p))


## F6 — position d'un groupe autour de `anchor` : jusqu'à `spawn_attempts` essais (angle uniforme, rayon uniforme
## dans l'anneau). Sans essai valable : l'essai dans l'arène, sur sol libre et hors danger le plus éloigné des héros ;
## à défaut, l'essai (ramené dans l'arène) le plus éloigné des héros.
static func pick(anchor: Vector3, heroes: Array, hazards: Array, cfg: Dictionary, spawns: GameRng,
		is_free: Callable) -> Vector3:
	var rmin := float(cfg.get("spawn_ring_min", 9.0))
	var rmax := float(cfg.get("spawn_ring_max", 22.0))
	var hazard_d := float(cfg.get("spawn_hazard_distance", 4.0))
	var best := Vector3.INF
	var best_d := -1.0
	var any_best := clamp_to_arena(anchor, cfg)
	var any_d := -1.0
	for attempt in int(cfg.get("spawn_attempts", 25)):
		var angle := spawns.range_f(0.0, TAU)
		var radius := spawns.range_f(rmin, rmax)
		var pos := Vector3(anchor.x + cos(angle) * radius, 0.0, anchor.z + sin(angle) * radius)
		if is_valid(pos, heroes, hazards, cfg, is_free):
			return pos
		var d := nearest(pos, heroes)
		if in_arena(pos, cfg) and nearest(pos, hazards) >= hazard_d and bool(is_free.call(pos)) and d > best_d:
			best_d = d
			best = pos
		var clamped := clamp_to_arena(pos, cfg)
		var cd := nearest(clamped, heroes)
		if cd > any_d:
			any_d = cd
			any_best = clamped
	return best if best_d >= 0.0 else any_best


## R7 — position d'un membre de groupe (hors chef de groupe) : à moins de `group_radius` du centre, de sorte que
## deux membres soient toujours à moins de 2 × `group_radius` (3 m). Jusqu'à `group_attempts` essais valables (R9) ;
## sinon, le centre lui-même.
static func group_member(center: Vector3, heroes: Array, hazards: Array, cfg: Dictionary, spawns: GameRng,
		is_free: Callable) -> Vector3:
	var radius := float(cfg.get("group_radius", 1.4))
	for attempt in int(cfg.get("group_attempts", 6)):
		var a := spawns.range_f(0.0, TAU)
		var r := spawns.range_f(radius * 0.4, radius)
		var pos := center + Vector3(cos(a), 0.0, sin(a)) * r
		if is_valid(pos, heroes, hazards, cfg, is_free):
			return pos
	return center


## Héros d'ancrage à tour de rôle : `cursor` est l'emplacement de départ (tiré une fois dans `spawns`), puis +1
## à chaque groupe. Renvoie l'index dans la liste des héros vivants.
static func anchor_index(cursor: int, hero_count: int) -> int:
	return posmod(cursor, maxi(hero_count, 1))
