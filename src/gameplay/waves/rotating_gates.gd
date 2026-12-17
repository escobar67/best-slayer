extends RefCounted
## Portails tournants (PROTOTYPE, 2026-12-17, idée validée par Juan David : « portails multiples qui apparaissent et
## disparaissent sur l'arène, pour éviter les patterns »). Testé seulement sur la carte cachée `proto_portails`
## (`arena_maps.json`, scène `src/levels/proto_portails/proto_portails_arena.tscn`) ; les vraies arènes gardent les
## portes par vague de `wave_gates.gd`.
##
## Règles (réglages `rotating_gates` de la carte) :
## - 14 points sur l'anneau de l'arène (`gate_points`). À chaque vague, `active_min` à `active_max` (2 à 3)
##   portails ouverts en même temps, tirés dans le flux de hasard partagé (graine de la partie, jamais de hasard local).
## - Jamais plus de `max_visible` (3) portails à l'écran, ceux qui se referment compris ; plafond `rotating_gates.max_count` (7, demande de Juan David du 2026-12-17),
##   sinon `gates.max_count` (4).
## - Plus de portails au fil de la partie : paliers `by_wave` (nombre visé et plafond visible par vague, `step_for`).
## - Un portail s'ouvre à au moins `hero_min_distance` m (7) de tout héros et à `min_separation` m des autres.
## - Lueur visible `warn_time` s (1) avant la première sortie.
## - Un portail se referme après `groups_per_gate` groupes ou `max_life` s (raccourci au hasard jusqu'à
##   `max_life_jitter`, pour que les portails ne changent pas tous en même temps) ; un autre s'ouvre ailleurs.
## - Porte qui attend : si un héros est à moins de `hero_wait_distance` m (7) d'un portail ouvert, aucun groupe n'en
##   sort ; s'il y reste `blocked_close_time` s, le portail se referme et s'ouvre ailleurs.
##   Filet de sécurité (WaveManager) : après `stall_fallback_time` s sans portail libre, le groupe sort sur l'anneau F6.
## - Un point ne revient pas dans la même vague et pas à la vague suivante. Si plus aucun point ne respecte ces deux
##   règles, on lève d'abord « pas deux vagues de suite », puis « pas deux fois dans la vague » (moins récent d'abord).
##
## Logique pure : temps, positions des héros, flux de hasard et test « sol libre » injectés. Aucun nœud.
##
## Exemple :
##   var rot := RotatingGates.new(cfg)
##   rot.begin_wave(heroes, Rng.stream("spawns"), is_free)
##   var ev := rot.tick(delta, heroes, Rng.stream("spawns"), is_free)   # {"warn": [...], "open": [...], "close": [...]}
##   var gate := rot.ready_gate(heroes)   # -1 : le groupe attend

const GameRng := preload("res://src/core/game_rng.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")

enum State { WARN, OPEN, CLOSING }

## Portails à l'écran : {"id": int, "state": State, "t": temps dans l'état, "life": temps ouvert, "groups": int,
## "max_life": durée d'ouverture maximale tirée à l'ouverture, "blocked": temps bloqué par un héros}.
var portals: Array[Dictionary] = []
## Points déjà ouverts pendant la vague en cours, dans l'ordre d'ouverture.
var used_wave: Array[int] = []
## Points ouverts pendant la vague précédente.
var prev_wave: Array[int] = []
## Nombre de portails visés pendant la vague (tiré à `begin_wave`).
var target := 0
## Vrai entre `begin_wave` et `stop` : des portails se rouvrent quand d'autres se ferment.
var running := false

var _cfg := {}
var _points: Array[Vector3] = []
var _cursor := 0
## Dernière vague où chaque point a été utilisé (rang d'ouverture global), pour lever les règles du moins récent.
var _last_used := {}
var _opened_count := 0
## Palier de la vague en cours (`step_for`).
var _step := {}
var _endless := false


## `endless` vrai : mode infini (Juan David, 2026-12-17 : « jusqu'à 15 dans les vagues à très grand nombre, pour que
## le joueur puisse perdre ») : points `endless_gate_points`, paliers `endless_by_wave`, plafond `endless_max_count`.
func _init(cfg: Dictionary = {}, endless := false) -> void:
	_cfg = cfg
	_endless = endless
	var key := "gate_points"
	if endless and settings(cfg).get("endless_gate_points") is Array:
		key = ""
	for p: Variant in (cfg.get(key, []) if key != "" else settings(cfg)["endless_gate_points"]):
		if p is Array and (p as Array).size() >= 2:
			_points.append(Vector3(float(p[0]), 0.0, float(p[1])))


## Réglages `rotating_gates` ; vide si absents.
static func settings(cfg: Dictionary) -> Dictionary:
	var r: Variant = cfg.get("rotating_gates", {})
	return r if r is Dictionary else {}


## Vrai si la carte utilise les portails tournants (réglage actif et au moins deux points).
static func enabled(cfg: Dictionary) -> bool:
	var pts: Variant = cfg.get("gate_points", [])
	return bool(settings(cfg).get("enabled", false)) and pts is Array and (pts as Array).size() >= 2


func _s(key: String, fallback: Variant) -> Variant:
	return settings(_cfg).get(key, fallback)


func points() -> Array[Vector3]:
	return _points


## Plafond de portails visibles : `max_visible` (3), jamais plus que `gates.max_count` (4, décision du 2026-12-05).
func max_visible() -> int:
	var gates: Variant = _cfg.get("gates", {})
	var cap := int((gates as Dictionary).get("max_count", 4)) if gates is Dictionary else 4
	cap = int(_s("max_count", cap))   # Juan David, 2026-12-17 : jusqu'à 7 portails sur les dernières vagues
	if _endless:
		cap = int(_s("endless_max_count", cap))   # … et jusqu'à 15 en mode infini
	return clampi(int(_step.get("max_visible", _s("max_visible", 3))), 1, maxi(cap, 1))


## Palier de difficulté de la vague `w` (demande de Juan David du 2026-12-17 : plus de portails au fil de la partie) :
## le dernier élément de `by_wave` dont `from_wave` ≤ w ({"from_wave", "active_min", "active_max", "max_visible"}) ;
## {} sans palier (réglages de base). Exemple (1 → 2/2/3, 4 → 2/3/3, 12 → 3/4/4) : step_for(5)["active_max"] → 3.
func step_for(w: int) -> Dictionary:
	var best := {}
	var best_from := -1
	for st: Variant in _s("endless_by_wave" if _endless and settings(_cfg).has("endless_by_wave") else "by_wave", []):
		if st is Dictionary and int((st as Dictionary).get("from_wave", 1)) <= w \
				and int((st as Dictionary).get("from_wave", 1)) > best_from:
			best = st
			best_from = int((st as Dictionary).get("from_wave", 1))
	return best


## Début de vague : la vague précédente devient `prev_wave`, on tire le nombre de portails visés et on ouvre les premiers
## (en lueur, `warn_time` s avant la première sortie).
func begin_wave(heroes: Array, rng: GameRng, usable: Callable = Callable(), wave := 1) -> Array[int]:
	prev_wave = used_wave.duplicate()
	used_wave.clear()
	running = true
	_step = step_for(wave)
	var lo := int(_step.get("active_min", _s("active_min", 2)))
	var hi := maxi(int(_step.get("active_max", _s("active_max", 3))), lo)
	target = clampi(rng.int_range(lo, hi), 1, max_visible())
	return _fill(heroes, rng, usable)


## Fin des sorties (file vide ou fin de vague) : tous les portails se referment, aucun ne se rouvre.
func stop() -> Array[int]:
	running = false
	var out: Array[int] = []
	for p in portals:
		if int(p["state"]) != State.CLOSING:
			p["state"] = State.CLOSING
			p["t"] = 0.0
			out.append(int(p["id"]))
	return out


## Avance le temps de `delta` s. Renvoie les changements à afficher : {"warn": ids qui s'allument, "open": ids qui
## passent ouverts, "close": ids qui commencent à se refermer}.
func tick(delta: float, heroes: Array, rng: GameRng, usable: Callable = Callable()) -> Dictionary:
	var ev := {"warn": [] as Array[int], "open": [] as Array[int], "close": [] as Array[int]}
	var warn_time := float(_s("warn_time", 1.0))
	var close_time := float(_s("close_time", 0.5))
	var blocked_close := float(_s("blocked_close_time", 4.0))
	for p in portals:
		p["t"] = float(p["t"]) + delta
		match int(p["state"]):
			State.WARN:
				if float(p["t"]) >= warn_time:
					p["state"] = State.OPEN
					p["t"] = 0.0
					(ev["open"] as Array).append(int(p["id"]))
			State.OPEN:
				p["life"] = float(p["life"]) + delta
				if _hero_near(_points[int(p["id"])], heroes, float(_s("hero_wait_distance", 7.0))):
					p["blocked"] = float(p["blocked"]) + delta
				else:
					p["blocked"] = 0.0
				if running and (float(p["life"]) >= float(p["max_life"]) or float(p["blocked"]) >= blocked_close):
					p["state"] = State.CLOSING
					p["t"] = 0.0
					(ev["close"] as Array).append(int(p["id"]))
	portals = portals.filter(func(p: Dictionary) -> bool:
		return not (int(p["state"]) == State.CLOSING and float(p["t"]) >= close_time))
	if running:
		(ev["warn"] as Array).append_array(_fill(heroes, rng, usable))
	return ev


## Portail d'où peut sortir le prochain groupe : un portail ouvert (lueur terminée) sans héros à moins de
## `hero_wait_distance` m, à tour de rôle. -1 si aucun : le groupe attend (« porte qui attend »).
func ready_gate(heroes: Array) -> int:
	var open: Array[Dictionary] = []
	for p in portals:
		if int(p["state"]) == State.OPEN:
			open.append(p)
	if open.is_empty():
		return -1
	var wait := float(_s("hero_wait_distance", 7.0))
	for k in open.size():
		var p: Dictionary = open[(_cursor + k) % open.size()]
		if not _hero_near(_points[int(p["id"])], heroes, wait):
			_cursor += k + 1
			return int(p["id"])
	return -1


## Un groupe vient de sortir du portail `id` : il se referme après `groups_per_gate` groupes. Renvoie vrai s'il se
## referme (l'appelant lance le fondu).
func note_group(id: int) -> bool:
	for p in portals:
		if int(p["id"]) == id and int(p["state"]) == State.OPEN:
			p["groups"] = int(p["groups"]) + 1
			if int(p["groups"]) >= int(_s("groups_per_gate", 3)):
				p["state"] = State.CLOSING
				p["t"] = 0.0
				return true
	return false


## Portails à l'écran (lueur, ouverts ou en train de se refermer).
func visible_count() -> int:
	return portals.size()


func active_ids() -> Array[int]:
	var out: Array[int] = []
	for p in portals:
		out.append(int(p["id"]))
	return out


func state_of(id: int) -> int:
	for p in portals:
		if int(p["id"]) == id:
			return int(p["state"])
	return -1


## Ouvre des portails (en lueur) jusqu'à `target` portails vivants, sans dépasser `max_visible` à l'écran.
func _fill(heroes: Array, rng: GameRng, usable: Callable) -> Array[int]:
	var out: Array[int] = []
	while _alive() < target and visible_count() < max_visible():
		var id := _choose(heroes, rng, usable)
		if id < 0:
			break
		var life := float(_s("max_life", 14.0)) * (1.0 - clampf(float(_s("max_life_jitter", 0.0)), 0.0, 0.9) * rng.float01())
		portals.append({"id": id, "state": State.WARN, "t": 0.0, "life": 0.0, "max_life": life, "groups": 0,
			"blocked": 0.0})
		used_wave.append(id)
		_opened_count += 1
		_last_used[id] = _opened_count
		out.append(id)
	return out


func _alive() -> int:
	var n := 0
	for p in portals:
		if int(p["state"]) != State.CLOSING:
			n += 1
	return n


## Choix d'un point : utilisable, pas déjà à l'écran, à ≥ `hero_min_distance` m de tout héros et, si possible, à
## ≥ `min_separation` m des portails à l'écran. Paliers : ni dans la vague ni dans la précédente, puis pas dans la vague,
## puis les moins récents. -1 si aucun point n'est assez loin des héros (on réessaie à la prochaine image).
func _choose(heroes: Array, rng: GameRng, usable: Callable) -> int:
	var on_screen := active_ids()
	var base: Array[int] = []
	var min_d := float(_s("hero_min_distance", 7.0))
	for i in _points.size():
		if on_screen.has(i) or _hero_near(_points[i], heroes, min_d):
			continue
		if usable.is_valid() and not bool(usable.call(_points[i])):
			continue
		base.append(i)
	if base.is_empty():
		return -1
	var fresh := base.filter(func(i: int) -> bool: return not used_wave.has(i) and not prev_wave.has(i))
	if fresh.is_empty():
		fresh = base.filter(func(i: int) -> bool: return not used_wave.has(i))
	if fresh.is_empty():
		# tout a servi dans la vague : les moins récemment ouverts seulement
		var oldest := INF
		for i in base:
			oldest = minf(oldest, float(_last_used.get(i, 0)))
		fresh = base.filter(func(i: int) -> bool: return float(_last_used.get(i, 0)) == oldest)
	var sep := float(_s("min_separation", 0.0))
	var far := fresh.filter(func(i: int) -> bool:
		for j in on_screen:
			if SpawnPlacer.flat_distance(_points[i], _points[j]) < sep:
				return false
		return true)
	return int(rng.pick(far if not far.is_empty() else fresh))


static func _hero_near(pos: Vector3, heroes: Array, dist: float) -> bool:
	for h: Variant in heroes:
		if h is Vector3 and SpawnPlacer.flat_distance(pos, h) < dist:
			return true
	return false
