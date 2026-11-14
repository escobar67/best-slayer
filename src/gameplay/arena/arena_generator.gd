extends RefCounted
## Générateur d'arène (GDD Arène procédurale) : même graine et même `gen_version` ⇒ même plan.
## Logique pure : `generate(arena_seed, cfg)` renvoie un ArenaLayout validé ; aucune scène, aucun hasard global.
## Exemple : `ArenaGenerator.generate(Rng.derive_stream_seed(master, "arena"), GameData.get_domain("arena_gen"))`.

const ArenaLayout := preload("res://src/gameplay/arena/arena_layout.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const Rng := preload("res://src/core/rng.gd")

const RETRY_STREAM := "retry"
const FALLBACK_SHAPE := "carre"
const FALLBACK_TEMPLATE := "ouverte"


## `forced` impose l'univers, le contour ou le gabarit (essais, captures) : {"biome": "terminus", "shape": "rond"}.
static func generate(arena_seed: int, cfg: Dictionary, forced: Dictionary = {}) -> ArenaLayout:
	var retries := int(cfg.get("retries", 8))
	# L'univers ne dépend pas des retirages : une graine garde son décor même si son premier plan est refusé
	var biome := str(forced.get("biome", ""))
	if biome == "":
		var picked: Variant = GameRng.new(Rng.derive_stream_seed(arena_seed, "biome")).pick_weighted(cfg.get("biomes", []))
		biome = str((picked as Dictionary).get("id", "")) if picked != null else ""
	for k in retries + 1:
		var rng := GameRng.new(arena_seed if k == 0 else Rng.derive_stream_seed(arena_seed, RETRY_STREAM, k))
		var layout := _attempt(rng, cfg, forced)
		layout.biome = biome
		layout.arena_seed = arena_seed
		layout.attempt = k
		if validate(layout, cfg).is_empty():
			return layout
	var safe := _blank(cfg)
	safe.biome = biome
	safe.shape = FALLBACK_SHAPE
	safe.template = FALLBACK_TEMPLATE
	safe.arena_seed = arena_seed
	safe.attempt = retries + 1
	safe.fallback = true
	_place_markers(safe, GameRng.new(Rng.derive_stream_seed(arena_seed, "fallback")), cfg)
	return safe


## Motifs de refus du plan (vide = plan jouable). Règles du GDD : connexité, largeur de passage, surface,
## anneau d'apparition, départ du héros dégagé, emplacements.
static func validate(layout: ArenaLayout, cfg: Dictionary) -> Array[String]:
	var errors: Array[String] = []
	var rules: Dictionary = cfg.get("rules", {})
	var n := layout.cells
	var area := layout.floor_area()
	if area < float(rules.get("floor_area_min", 0.0)) or area > float(rules.get("floor_area_max", 1.0e9)):
		errors.append("surface %.0f m² hors bornes" % area)
	# (a) un seul composant connexe, depuis le départ du héros
	var start := Vector2i(n / 2, n / 2)
	if layout.at(start.x, start.y) != ArenaLayout.FLOOR:
		errors.append("départ du héros sur une case pleine")
		return errors
	var seen := PackedByteArray()
	seen.resize(n * n)
	var queue: Array[Vector2i] = [start]
	seen[start.y * n + start.x] = 1
	var reached := 0
	while not queue.is_empty():
		var c: Vector2i = queue.pop_back()
		reached += 1
		for d: Vector2i in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
			var q := c + d
			if layout.at(q.x, q.y) == ArenaLayout.FLOOR and seen[q.y * n + q.x] == 0:
				seen[q.y * n + q.x] = 1
				queue.append(q)
	if reached != layout.floor_cells():
		errors.append("sol non connexe (%d cases sur %d)" % [reached, layout.floor_cells()])
	# (b) largeur de passage : toute case de sol appartient à un carré 2 × 2 de sol (4 m ≥ 3 m demandés)
	for j in n:
		for i in n:
			if layout.at(i, j) == ArenaLayout.FLOOR and not _in_open_square(layout, i, j):
				errors.append("passage trop étroit en (%d, %d)" % [i, j])
				return errors
	# (d) anneau d'apparition des ennemis
	var ring: Array = layout.markers.get("spawn_ring", [])
	if ring.size() < int(rules.get("spawn_points_min", 12)):
		errors.append("%d points d'apparition seulement" % ring.size())
	# (e) départ du héros dégagé
	var clear := float(rules.get("hero_clear_radius", 7.0))
	for o in layout.obstacles:
		var centre := layout.obstacle_center(o)
		var reach := Vector2(int(o["w"]), int(o["h"])).length() * layout.cell_size * 0.5
		if Vector2(centre.x, centre.z).length() - reach < clear - layout.cell_size:
			errors.append("obstacle %s trop près du départ" % o["kind"])
	var tall := layout.obstacles.filter(func(o: Dictionary) -> bool: return bool(o["tall"])).size()
	if tall > int(rules.get("tall_obstacles_max", 12)):
		errors.append("%d obstacles hauts" % tall)
	var m: Dictionary = cfg.get("markers", {})
	if (layout.markers.get("chests", []) as Array).size() < int(m.get("chests_min", 2)):
		errors.append("pas assez d'emplacements de coffre")
	if (layout.markers.get("poi", []) as Array).size() < int(m.get("poi_min", 2)):
		errors.append("pas assez de points d'intérêt")
	return errors


static func _in_open_square(layout: ArenaLayout, i: int, j: int) -> bool:
	for dj in [-1, 0]:
		for di in [-1, 0]:
			var all_floor := true
			for b in 2:
				for a in 2:
					if layout.at(i + di + a, j + dj + b) != ArenaLayout.FLOOR:
						all_floor = false
			if all_floor:
				return true
	return false


static func _blank(cfg: Dictionary) -> ArenaLayout:
	var layout := ArenaLayout.new()
	layout.setup(int(cfg.get("grid_cells", 30)), float(cfg.get("cell_size", 2.0)))
	layout.gen_version = int(cfg.get("gen_version", 0))
	return layout


static func _attempt(rng: GameRng, cfg: Dictionary, forced: Dictionary) -> ArenaLayout:
	var layout := _blank(cfg)
	var shape := _choose(rng, cfg.get("shapes", []), str(forced.get("shape", "")))
	layout.shape = str(shape.get("id", FALLBACK_SHAPE))
	_carve_shape(layout, rng, shape)
	var template := _choose(rng, cfg.get("templates", []), str(forced.get("template", "")))
	layout.template = str(template.get("id", FALLBACK_TEMPLATE))
	match layout.template:
		"cour": _template_cour(layout, rng, cfg, template)
		"anneau": _template_anneau(layout, rng, cfg, template)
		"croix": _template_croix(layout, rng, cfg, template)
		"quinconce": _template_quinconce(layout, rng, cfg, template)
		"nef": _template_nef(layout, rng, cfg, template)
	_place_markers(layout, rng, cfg)
	return layout


static func _choose(rng: GameRng, items: Array, forced_id: String) -> Dictionary:
	if forced_id != "":
		for item: Dictionary in items:
			if str(item.get("id", "")) == forced_id:
				return item
		return {"id": forced_id}
	var picked: Variant = rng.pick_weighted(items)
	return picked as Dictionary if picked != null else {}


# --- Contour ----------------------------------------------------------------------------------------------------

static func _carve_shape(layout: ArenaLayout, rng: GameRng, shape: Dictionary) -> void:
	var n := layout.cells
	var mid := (n - 1) * 0.5
	match layout.shape:
		"octogone":
			var cut := rng.int_range(int(shape.get("cut_min", 5)), int(shape.get("cut_max", 8)))
			for j in n:
				for i in n:
					var di := mini(i, n - 1 - i)
					var dj := mini(j, n - 1 - j)
					if di + dj < cut:
						layout.put(i, j, ArenaLayout.WALL)
		"rond":
			var radius := rng.range_f(float(shape.get("radius_min", 13.6)), float(shape.get("radius_max", 15.0)))
			for j in n:
				for i in n:
					if Vector2(i - mid, j - mid).length() > radius:
						layout.put(i, j, ArenaLayout.WALL)
		"bastions":
			var a := rng.int_range(int(shape.get("size_min", 4)), int(shape.get("size_max", 6)))
			var b := rng.int_range(int(shape.get("size_min", 4)), int(shape.get("size_max", 6)))
			for j in n:
				for i in n:
					if mini(i, n - 1 - i) < a and mini(j, n - 1 - j) < b:
						layout.put(i, j, ArenaLayout.WALL)


# --- Obstacles --------------------------------------------------------------------------------------------------

## Pose un obstacle d'angle (i, j) ; `turned` échange largeur et profondeur. Refusé si l'emprise ou sa marge
## touche le contour, un autre obstacle ou le départ du héros.
static func _can_place(layout: ArenaLayout, cfg: Dictionary, kind: String, i: int, j: int, turned: bool) -> bool:
	var spec: Dictionary = (cfg.get("obstacles", {}) as Dictionary).get(kind, {})
	if spec.is_empty():
		return false
	var size: Array = spec["cells"]
	var w := int(size[1] if turned else size[0])
	var h := int(size[0] if turned else size[1])
	var rules: Dictionary = cfg.get("rules", {})
	var gap := int(rules.get("gap_cells", 2))
	for b in range(j - gap, j + h + gap):
		for a in range(i - gap, i + w + gap):
			if layout.at(a, b) != ArenaLayout.FLOOR:
				return false
	var clear := float(rules.get("hero_clear_radius", 7.0))
	for b in range(j, j + h):
		for a in range(i, i + w):
			if layout.center(a, b).length() < clear:
				return false
	if bool(spec.get("tall", false)):
		var tall := layout.obstacles.filter(func(o: Dictionary) -> bool: return bool(o["tall"])).size()
		if tall >= int(rules.get("tall_obstacles_max", 12)):
			return false
	return true


static func _put_obstacle(layout: ArenaLayout, cfg: Dictionary, kind: String, i: int, j: int, turned: bool) -> void:
	var spec: Dictionary = (cfg["obstacles"] as Dictionary)[kind]
	var size: Array = spec["cells"]
	var w := int(size[1] if turned else size[0])
	var h := int(size[0] if turned else size[1])
	for b in range(j, j + h):
		for a in range(i, i + w):
			layout.put(a, b, ArenaLayout.OBSTACLE)
	layout.obstacles.append({"kind": kind, "i": i, "j": j, "w": w, "h": h, "height": float(spec["height"]),
		"tall": bool(spec.get("tall", false)), "round": bool(spec.get("round", false)), "inset": float(spec.get("inset", 0.0))})


## Pose un groupe symétrique : tout le groupe ou rien. `symmetry` : "none", "x" (miroir gauche-droite),
## "xz" (quatre quarts) ou "rot4" (quatre quarts de tour).
static func _place_group(layout: ArenaLayout, cfg: Dictionary, kind: String, i: int, j: int, turned: bool, symmetry: String) -> bool:
	var spec: Dictionary = (cfg.get("obstacles", {}) as Dictionary).get(kind, {})
	if spec.is_empty():
		return false
	var size: Array = spec["cells"]
	var w := int(size[1] if turned else size[0])
	var h := int(size[0] if turned else size[1])
	var n := layout.cells
	var spots: Array = [[i, j, turned]]
	match symmetry:
		"x":
			spots.append([n - i - w, j, turned])
		"xz":
			spots.append([n - i - w, j, turned])
			spots.append([i, n - j - h, turned])
			spots.append([n - i - w, n - j - h, turned])
		"rot4":
			spots.append([n - j - h, i, not turned])
			spots.append([n - i - w, n - j - h, turned])
			spots.append([j, n - i - w, not turned])
	var unique: Array = []
	for s: Array in spots:
		if not unique.has(s):
			unique.append(s)
	# deux copies qui se chevauchent ou se touchent (sur l'axe de symétrie) : groupe refusé
	var marks := {}
	var gap := int((cfg.get("rules", {}) as Dictionary).get("gap_cells", 2))
	for s: Array in unique:
		if not _can_place(layout, cfg, kind, int(s[0]), int(s[1]), bool(s[2])):
			return false
		var sw := h if bool(s[2]) != turned else w
		var sh := w if bool(s[2]) != turned else h
		for b in range(int(s[1]) - gap, int(s[1]) + sh + gap):
			for a in range(int(s[0]) - gap, int(s[0]) + sw + gap):
				var inner := a >= int(s[0]) and a < int(s[0]) + sw and b >= int(s[1]) and b < int(s[1]) + sh
				var key := Vector2i(a, b)
				if marks.has(key) and (inner or bool(marks[key])):
					return false
				marks[key] = inner or bool(marks.get(key, false))
	for s: Array in unique:
		_put_obstacle(layout, cfg, kind, int(s[0]), int(s[1]), bool(s[2]))
	return true


## Cour ouverte : une ou deux paires de grands socles bas face à face (planches de référence), quelques blocs.
static func _template_cour(layout: ArenaLayout, rng: GameRng, cfg: Dictionary, t: Dictionary) -> void:
	var n := layout.cells
	var pairs := rng.int_range(int(t.get("pairs_min", 1)), int(t.get("pairs_max", 2)))
	for p in pairs:
		for attempt in 12:
			var kind := str(rng.pick(["socle", "socle", "estrade"]))
			var turned := rng.chance(0.5)
			var i := rng.int_range(3, n / 2 - 6)
			var j := rng.int_range(4, n - 8)
			if _place_group(layout, cfg, kind, i, j, turned, "x"):
				break
	for e in rng.int_range(0, int(t.get("extras_max", 2))):
		for attempt in 8:
			var kind := str(rng.pick(["bloc", "pilier", "muret"]))
			if _place_group(layout, cfg, kind, rng.int_range(3, n / 2 - 4), rng.int_range(3, n / 2 - 4), rng.chance(0.5), "xz"):
				break


## Anneau : couronne de piliers autour du centre, deux socles au-dehors.
static func _template_anneau(layout: ArenaLayout, rng: GameRng, cfg: Dictionary, t: Dictionary) -> void:
	var n := layout.cells
	var count := int(rng.pick(t.get("counts", [8])))
	var radius := rng.range_f(float(t.get("radius_min", 5.5)), float(t.get("radius_max", 8.0)))
	var phase := 0.5 if rng.chance(0.5) else 0.0
	var alternate := rng.chance(0.4)
	for k in count:
		var angle := TAU * (k + phase) / count
		var i := int(round(n * 0.5 + cos(angle) * radius - 0.5))
		var j := int(round(n * 0.5 + sin(angle) * radius - 0.5))
		var kind := "bloc" if alternate and k % 2 == 1 else "pilier"
		if _can_place(layout, cfg, kind, i, j, false):
			_put_obstacle(layout, cfg, kind, i, j, false)
	for attempt in 10:
		var turned := rng.chance(0.5)
		if _place_group(layout, cfg, str(rng.pick(["socle", "estrade"])), rng.int_range(2, 5), rng.int_range(6, n - 9), turned, "x"):
			break


## Croix : quatre murets bas en quart de tour autour du centre, quatre repères sur les diagonales.
static func _template_croix(layout: ArenaLayout, rng: GameRng, cfg: Dictionary, t: Dictionary) -> void:
	var n := layout.cells
	var d := rng.int_range(int(t.get("distance_min", 4)), int(t.get("distance_max", 6)))
	var across := rng.chance(0.5)
	var kind := str(rng.pick(["muret", "muret", "socle"]))
	# muret posé sur l'axe +X : en travers (tourné) ou dans l'axe
	if across:
		_place_group(layout, cfg, kind, n / 2 + d, n / 2 - 2 + 1 - 1, true, "rot4")
	else:
		_place_group(layout, cfg, kind, n / 2 + d, n / 2, false, "rot4")
	var diag := rng.int_range(int(t.get("diagonal_min", 6)), int(t.get("diagonal_max", 8)))
	for attempt in 6:
		var corner := str(rng.pick(["pilier", "estrade", "bloc"]))
		if _place_group(layout, cfg, corner, n / 2 + diag, n / 2 + diag, false, "rot4"):
			break
		diag = maxi(diag - 1, 5)


## Quinconce : semis régulier décalé d'une rangée sur l'autre, symétrique gauche-droite.
static func _template_quinconce(layout: ArenaLayout, rng: GameRng, cfg: Dictionary, t: Dictionary) -> void:
	var n := layout.cells
	var step := int(rng.pick(t.get("steps", [5])))
	var fill := rng.range_f(float(t.get("fill_min", 0.5)), float(t.get("fill_max", 0.8)))
	var kinds := ["pilier", "bloc", "bloc", "socle", "estrade", "muret"]
	var row := 0
	for j in range(3, n - 3, step):
		var shift := (step / 2) if row % 2 == 1 else 0
		for i in range(2 + shift, n / 2 - 1, step):
			if rng.chance(fill):
				_place_group(layout, cfg, str(rng.pick(kinds)), i, j, rng.chance(0.5), "x")
		row += 1


## Nef : deux rangées de piliers de part et d'autre d'une allée centrale, dans un sens ou dans l'autre.
static func _template_nef(layout: ArenaLayout, rng: GameRng, cfg: Dictionary, t: Dictionary) -> void:
	var n := layout.cells
	var half_width := rng.int_range(int(t.get("half_width_min", 4)), int(t.get("half_width_max", 6)))
	var spacing := rng.int_range(int(t.get("spacing_min", 3)), int(t.get("spacing_max", 4)))
	var along_x := rng.chance(0.5)
	var start := 3 + rng.int_range(0, 1)
	for k in range(start, n / 2, spacing):
		var i := n / 2 - half_width - 1
		if along_x:
			_place_group(layout, cfg, "pilier", k, i, false, "xz")
		else:
			_place_group(layout, cfg, "pilier", i, k, false, "xz")
	for attempt in 8:
		var kind := str(rng.pick(["socle", "estrade"]))
		var a := rng.int_range(2, n / 2 - half_width - 6)
		var b := rng.int_range(5, n / 2 - 2)
		if a < 2:
			break
		if along_x:
			if _place_group(layout, cfg, kind, b, a, false, "xz"):
				break
		elif _place_group(layout, cfg, kind, a, b, true, "xz"):
			break


# --- Emplacements -----------------------------------------------------------------------------------------------

static func _place_markers(layout: ArenaLayout, rng: GameRng, cfg: Dictionary) -> void:
	var rules: Dictionary = cfg.get("rules", {})
	var m: Dictionary = cfg.get("markers", {})
	var n := layout.cells
	layout.markers = {"hero": [Vector2.ZERO, Vector2(2, 0), Vector2(-2, 0), Vector2(0, 2)], "spawn_ring": [], "chests": [], "poi": []}
	var ring_min := float(rules.get("spawn_ring_min", 9.0))
	var ring_max := float(rules.get("spawn_ring_max", 22.0))
	var open: Array = []
	for j in n:
		for i in n:
			if not _clear_around(layout, i, j):
				continue
			var p := layout.center(i, j)
			var d := p.length()
			if d >= ring_min and d <= ring_max:
				(layout.markers["spawn_ring"] as Array).append(p)
			if d >= float(m.get("min_center_distance", 8.0)):
				open.append(p)
	rng.shuffle(open)
	var spacing := float(m.get("min_spacing", 8.0))
	var taken: Array = []
	for key: String in ["chests", "poi"]:
		var wanted := rng.int_range(int(m.get(key + "_min", 2)), int(m.get(key + "_max", 4)))
		for p: Vector2 in open:
			if (layout.markers[key] as Array).size() >= wanted:
				break
			var free := true
			for q: Vector2 in taken:
				if p.distance_to(q) < spacing:
					free = false
					break
			if free:
				(layout.markers[key] as Array).append(p)
				taken.append(p)


## Case de sol dont les huit voisines sont du sol : on peut y poser un coffre ou y faire apparaître un ennemi.
static func _clear_around(layout: ArenaLayout, i: int, j: int) -> bool:
	for dj in [-1, 0, 1]:
		for di in [-1, 0, 1]:
			if layout.at(i + di, j + dj) != ArenaLayout.FLOOR:
				return false
	return true
