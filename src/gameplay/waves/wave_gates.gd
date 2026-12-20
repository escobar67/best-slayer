extends RefCounted
## Portes des vagues (GDD Vagues & apparitions, R9b et F6b ; idée retenue le 2026-12-02 « Vagues qui arrivent par des
## portes annoncées, différentes à chaque vague »). Chaque vague arrive par une ou deux entrées au bord de l'arène,
## tirées parmi les portes de la carte (`gate_points` de `arena_waves.json`, remplacées par celles de la carte dans
## `arena_maps.json`). Aucune porte de la vague précédente n'est reprise quand il en reste assez, et deux portes de
## la même vague sont séparées d'au moins `gates.min_separation` m. Les groupes sortent ensuite à tour de rôle d'un
## cercle de `gates.spread` m autour de leur porte.
##
## Logique pure : configuration, flux de hasard `spawns` et test « sol libre » injectés (même schéma que SpawnPlacer).
##
## Exemple :
##   var ids := WaveGates.pick(WaveGates.points(cfg), WaveGates.count(w, n, cfg), previous, cfg, Rng.stream("spawns"), is_free)

const GameRng := preload("res://src/core/game_rng.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")


## Réglages des portes (`gates` de la configuration des vagues) ; vide si absents.
static func settings(cfg: Dictionary) -> Dictionary:
	var g: Variant = cfg.get("gates", {})
	return g if g is Dictionary else {}


## Vrai si les vagues de cette carte arrivent par des portes (réglage actif et au moins une porte).
static func enabled(cfg: Dictionary) -> bool:
	return bool(settings(cfg).get("enabled", false)) and not points(cfg).is_empty()


## Centres des portes de la carte, au sol (y = 0), dans l'ordre des données : `gate_points` = [[x, z], …].
static func points(cfg: Dictionary) -> Array[Vector3]:
	var out: Array[Vector3] = []
	for p: Variant in cfg.get("gate_points", []):
		if p is Array and (p as Array).size() >= 2:
			out.append(Vector3(float(p[0]), 0.0, float(p[1])))
	return out


## Nombre de portes ouvertes à la vague `w` avec `heroes` héros : `gates.count` (1), puis `gates.count_late` (2) à
## partir de la vague `gates.late_from_wave`, et au moins `gates.coop_count` (2) à plusieurs.
## Exemple (1 / 2 dès la vague 4 / 2 en coop) : count(1, 1) → 1 ; count(4, 1) → 2 ; count(1, 2) → 2.
## Vague de Faille (`rift` vrai, avis extérieur du 2026-12-05 retenu par Juan David) : au moins `gates.rift_count` (2), puis
## `gates.rift_count_late` (3) à partir de la vague `gates.rift_late_from_wave` (12). Toujours plafonné à `gates.max_count`
## (4 : le plafond du mode infini, au-delà les portes ne se lisent plus et l'arène devient un anneau d'apparition).
## Exemple : count(5, 1, cfg, true) → 2 ; count(12, 1, cfg, true) → 3.
static func count(w: int, heroes: int, cfg: Dictionary, rift := false) -> int:
	var g := settings(cfg)
	var n := int(g.get("count", 1))
	if w >= int(g.get("late_from_wave", 999)):
		n = int(g.get("count_late", n))
	if heroes > 1:
		n = maxi(n, int(g.get("coop_count", n)))
	if rift:
		var r := int(g.get("rift_count", n))
		if w >= int(g.get("rift_late_from_wave", 999)):
			r = int(g.get("rift_count_late", r))
		n = maxi(n, r)
	return clampi(n, 1, maxi(int(g.get("max_count", 4)), 1))


## Complète les portes `chosen` jusqu'à `n` (vague de Faille qui ouvre une porte de plus au début de la vague) : mêmes
## règles que `pick` (porte utilisable, pas une porte de la vague précédente s'il en reste, `min_separation` si possible),
## sans jamais reprendre une porte déjà choisie. Résultat trié.
static func pick_more(gate_points: Array[Vector3], chosen: Array, n: int, previous: Array, cfg: Dictionary,
		rng: GameRng, usable: Callable = Callable()) -> Array[int]:
	var out: Array[int] = []
	out.assign(chosen)
	if out.size() >= n or gate_points.is_empty():
		return out
	var all_ids: Array[int] = []
	for i in gate_points.size():
		if not out.has(i) and (not usable.is_valid() or bool(usable.call(gate_points[i]))):
			all_ids.append(i)
	var candidates: Array[int] = []
	candidates.assign(all_ids.filter(func(i: int) -> bool: return not previous.has(i)))
	if candidates.size() < mini(n - out.size(), all_ids.size()):
		candidates = all_ids.duplicate()
	var min_sep := float(settings(cfg).get("min_separation", 0.0))
	while out.size() < n and not candidates.is_empty():
		var far: Array = candidates.filter(func(i: int) -> bool:
			for j in out:
				if SpawnPlacer.flat_distance(gate_points[i], gate_points[j]) < min_sep:
					return false
			return true)
		var choice := int(rng.pick(far if not far.is_empty() else candidates))
		out.append(choice)
		candidates.erase(choice)
	out.sort()
	return out


## Tire `n` portes (indices dans `gate_points`) pour la vague qui vient.
## 1. Candidates : les portes utilisables (`usable(centre)`, ex. sol libre) qui n'étaient PAS ouvertes à la vague
##    précédente (`previous`) ; s'il en reste moins de `n`, toutes les portes utilisables ; sans porte utilisable,
##    toutes les portes.
## 2. La première porte est tirée uniformément ; chaque porte suivante est tirée parmi les candidates restantes à au
##    moins `gates.min_separation` m de toutes celles déjà prises, ou, s'il n'y en a pas, parmi toutes les restantes.
## 3. À 3 portes ou plus, tirage refait (même flux) tant qu'elles sont toutes d'un même côté (`widest_gap_deg`).
## Le résultat est trié (ordre des données) pour que la suite de la vague ne dépende pas de l'ordre du tirage.
static func pick(gate_points: Array[Vector3], n: int, previous: Array, cfg: Dictionary, rng: GameRng,
		usable: Callable = Callable()) -> Array[int]:
	var out: Array[int] = []
	if gate_points.is_empty() or n <= 0:
		return out
	var all_ids: Array[int] = []
	for i in gate_points.size():
		if not usable.is_valid() or bool(usable.call(gate_points[i])):
			all_ids.append(i)
	if all_ids.is_empty():
		for i in gate_points.size():
			all_ids.append(i)
	var pool: Array[int] = []
	pool.assign(all_ids.filter(func(i: int) -> bool: return not previous.has(i)))
	if pool.size() < mini(n, all_ids.size()):
		pool = all_ids.duplicate()
	var g := settings(cfg)
	var min_sep := float(g.get("min_separation", 0.0))
	# portes « un peu partout » (2026-12-20) : à 3 portes ou plus, on retire jusqu'à `pick_attempts` fois tant qu'un
	# demi-plan vu du centre les contient toutes (plus grand écart d'angle > `max_gap_deg`) ; sinon le moins mauvais
	var max_gap := float(g.get("max_gap_deg", 360.0))
	var tries := maxi(int(g.get("pick_attempts", 1)), 1) if n >= 3 else 1
	var best: Array[int] = []
	var best_gap := INF
	for attempt in tries:
		out = []
		var candidates := pool.duplicate()
		while out.size() < n and not candidates.is_empty():
			var far: Array = candidates.filter(func(i: int) -> bool:
				for j in out:
					if SpawnPlacer.flat_distance(gate_points[i], gate_points[j]) < min_sep:
						return false
				return true)
			var choice := int(rng.pick(far if not far.is_empty() else candidates))
			out.append(choice)
			candidates.erase(choice)
		var gap := widest_gap_deg(gate_points, out)
		if gap < best_gap:
			best_gap = gap
			best = out.duplicate()
		if gap <= max_gap:
			break
	best.sort()
	return best


## Plus grand écart d'angle (degrés, vu du centre de l'arène) entre deux portes voisines de `ids` ; 360 pour une seule.
## ≤ 180 : aucun demi-plan ne contient toutes les portes, elles encerclent le centre.
static func widest_gap_deg(gate_points: Array[Vector3], ids: Array) -> float:
	if ids.size() < 2:
		return 360.0
	var angles: Array[float] = []
	for i in ids:
		angles.append(fposmod(atan2(gate_points[int(i)].z, gate_points[int(i)].x), TAU))
	angles.sort()
	var widest := TAU - angles[-1] + angles[0]
	for k in range(1, angles.size()):
		widest = maxf(widest, angles[k] - angles[k - 1])
	return rad_to_deg(widest)


## Vrai si la porte `p` est à au moins `gates.pick_hero_clearance` m de chaque héros (`heroes` : positions) : une porte
## de l'intérieur de l'arène ne s'annonce pas sous les pieds d'un héros (2026-12-20).
static func clear_of_heroes(p: Vector3, heroes: Array, cfg: Dictionary) -> bool:
	var clearance := float(settings(cfg).get("pick_hero_clearance", 0.0))
	for h: Vector3 in heroes:
		if SpawnPlacer.flat_distance(p, h) < clearance:
			return false
	return true


## Point d'arrivée d'un groupe à la porte `gate` : jusqu'à `gates.attempts` essais (angle uniforme, rayon uniforme dans
## [0 ; `gates.spread`]) qui respectent R9 (dans l'arène, sol libre, à ≥ `spawn_min_distance` de tout héros, hors
## danger, `SpawnPlacer.is_valid`). Renvoie Vector3.INF si aucun essai n'est valable (un héros campe sur la porte) :
## l'appelant essaie alors l'autre porte, puis l'anneau habituel (F6).
static func spawn_at(gate: Vector3, heroes: Array, hazards: Array, cfg: Dictionary, rng: GameRng,
		is_free: Callable) -> Vector3:
	var g := settings(cfg)
	var spread := float(g.get("spread", 3.0))
	for attempt in int(g.get("attempts", 10)):
		var a := rng.range_f(0.0, TAU)
		var r := rng.range_f(0.0, spread)
		var pos := Vector3(gate.x + cos(a) * r, 0.0, gate.z + sin(a) * r)
		if SpawnPlacer.is_valid(pos, heroes, hazards, cfg, is_free):
			return pos
	return Vector3.INF
