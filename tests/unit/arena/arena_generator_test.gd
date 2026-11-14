extends GdUnitTestSuite
## Générateur d'arène (design/gdd/arene-procedurale.md) : critères CA-01 à CA-05.

const ArenaGenerator := preload("res://src/gameplay/arena/arena_generator.gd")
const ArenaLayout := preload("res://src/gameplay/arena/arena_layout.gd")
const GameData := preload("res://src/core/game_data.gd")

const SEED := 20261113
const BATCH := 1000
const BUDGET_MS := 200.0

var cfg: Dictionary


func before() -> void:
	cfg = GameData.load_json("res://assets/data/arena_gen.json")


func test_same_seed_gives_same_layout() -> void:
	var a := ArenaGenerator.generate(SEED, cfg)
	var b := ArenaGenerator.generate(SEED, cfg)
	assert_str(a.digest()).is_equal(b.digest())
	assert_str(ArenaGenerator.generate(SEED + 1, cfg).digest()).is_not_equal(a.digest())


func test_thousand_seeds_are_all_playable() -> void:
	var seen_templates := {}
	var seen_shapes := {}
	var seen_biomes := {}
	var fallbacks := 0
	var slowest := 0.0
	for k in BATCH:
		var t0 := Time.get_ticks_usec()
		var layout := ArenaGenerator.generate(SEED + k * 7919, cfg)
		slowest = maxf(slowest, (Time.get_ticks_usec() - t0) / 1000.0)
		var errors := ArenaGenerator.validate(layout, cfg)
		assert_array(errors).override_failure_message("graine %d : %s" % [SEED + k * 7919, ", ".join(errors)]).is_empty()
		seen_templates[layout.template] = true
		seen_shapes[layout.shape] = true
		seen_biomes[layout.biome] = true
		fallbacks += 1 if layout.fallback else 0
	# toutes les familles sortent, le plan de secours reste l'exception
	assert_int(seen_templates.size()).is_greater_equal((cfg["templates"] as Array).size())
	assert_int(seen_shapes.size()).is_equal((cfg["shapes"] as Array).size())
	assert_int(seen_biomes.size()).is_equal((cfg["biomes"] as Array).size())
	assert_int(fallbacks).is_less(BATCH / 50)
	assert_float(slowest).is_less(BUDGET_MS)


func test_hero_start_and_spawn_ring_are_clear() -> void:
	var rules: Dictionary = cfg["rules"]
	for k in 60:
		var layout := ArenaGenerator.generate(SEED + k, cfg)
		for p: Vector2 in layout.markers["hero"]:
			assert_bool(layout.is_floor_at(Vector3(p.x, 0.0, p.y))).is_true()
		assert_int((layout.markers["spawn_ring"] as Array).size()).is_greater_equal(int(rules["spawn_points_min"]))
		for o in layout.obstacles:
			var c := layout.obstacle_center(o)
			assert_float(Vector2(c.x, c.z).length()).is_greater(float(rules["hero_clear_radius"]) - layout.cell_size)
		for key: String in ["chests", "poi"]:
			for p: Vector2 in layout.markers[key]:
				assert_bool(layout.is_floor_at(Vector3(p.x, 0.0, p.y))).is_true()


func test_forced_choices_are_respected() -> void:
	var layout := ArenaGenerator.generate(SEED, cfg, {"biome": "terminus", "shape": "rond", "template": "anneau"})
	assert_str(layout.biome).is_equal("terminus")
	if not layout.fallback:
		assert_str(layout.shape).is_equal("rond")
		assert_str(layout.template).is_equal("anneau")


func test_gen_version_is_part_of_the_digest() -> void:
	var other := cfg.duplicate(true)
	other["gen_version"] = int(cfg["gen_version"]) + 1
	assert_str(ArenaGenerator.generate(SEED, other).digest()).is_not_equal(ArenaGenerator.generate(SEED, cfg).digest())


func test_wall_rects_and_wedges_cover_exactly_the_wall_cells() -> void:
	var layout := ArenaGenerator.generate(SEED, cfg, {"shape": "octogone"})
	var covered := 0
	for r: Rect2i in layout.wall_rects():
		covered += r.size.x * r.size.y
		for j in range(r.position.y, r.end.y):
			for i in range(r.position.x, r.end.x):
				assert_int(layout.at(i, j)).is_equal(ArenaLayout.WALL)
	var wedges := layout.wall_wedges()
	# un contour en octogone a ses quatre pans coupés biseautés
	assert_int(wedges.size()).is_greater(8)
	for wedge in wedges:
		assert_int(layout.at(int(wedge["i"]), int(wedge["j"]))).is_equal(ArenaLayout.WALL)
		# le côté ouvert du biseau donne sur du sol
		assert_int(layout.at(int(wedge["i"]) + int(wedge["sx"]), int(wedge["j"]))).is_not_equal(ArenaLayout.WALL)
		assert_int(layout.at(int(wedge["i"]), int(wedge["j"]) + int(wedge["sz"]))).is_not_equal(ArenaLayout.WALL)
	assert_int(covered + wedges.size()).is_equal(layout.grid.count(ArenaLayout.WALL))
