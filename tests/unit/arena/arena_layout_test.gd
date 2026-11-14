extends GdUnitTestSuite
## Relief de l'arène (GDD Arène procédurale CA-01, CA-05 ; chantier « vraie arène » du 2026-11-14) : logique pure.

const ArenaLayout := preload("res://src/levels/arena/arena_layout.gd")
const GameData := preload("res://src/core/game_data.gd")

const SEEDS := 200

var cfg: Dictionary


func before() -> void:
	cfg = GameData.get_domain("arena_layout")


func _layout(seed_value: int) -> Dictionary:
	return ArenaLayout.generate(ArenaLayout.arena_seed(seed_value), cfg)


func test_same_seed_gives_same_layout() -> void:
	for s in [1, 42, 20261114, -987654321]:
		assert_str(ArenaLayout.signature(_layout(s))).is_equal(ArenaLayout.signature(_layout(s)))


func test_different_seeds_change_the_layout() -> void:
	var seen := {}
	for s in 10:
		seen[ArenaLayout.signature(_layout(1000 + s))] = true
	assert_int(seen.size()).is_greater(5)


func test_arena_seed_is_derived_and_stable() -> void:
	assert_int(ArenaLayout.arena_seed(7)).is_equal(ArenaLayout.arena_seed(7))
	assert_int(ArenaLayout.arena_seed(7)).is_not_equal(ArenaLayout.arena_seed(8))


func test_center_stays_clear() -> void:
	var r := float(cfg["center_clear_radius"])
	for s in SEEDS:
		for f: Dictionary in _layout(s)["features"]:
			if f["kind"] == "terrace":
				continue
			var d := (f["pos"] as Vector2).length() - ArenaLayout.footprint(f)
			assert_float(d).override_failure_message("graine %d : %s empiète sur le centre (%.2f m)" % [s, f["kind"], d]) \
				.is_greater_equal(r - 0.001)


func test_features_keep_a_passage_between_them() -> void:
	var gap := float(cfg["min_gap"])
	for s in SEEDS:
		var fs: Array = (_layout(s)["features"] as Array).filter(func(f: Dictionary) -> bool: return f["kind"] != "terrace")
		for i in fs.size():
			for j in range(i + 1, fs.size()):
				var a: Dictionary = fs[i]
				var b: Dictionary = fs[j]
				var d := (a["pos"] as Vector2).distance_to(b["pos"]) - ArenaLayout.footprint(a) - ArenaLayout.footprint(b)
				assert_float(d).is_greater_equal(gap - 0.001)


func test_features_stay_inside_the_court_and_off_the_terraces() -> void:
	var half := float(cfg["half_size"])
	var inner := float((cfg["terraces"] as Dictionary)["inner_edge"])
	for s in SEEDS:
		for f: Dictionary in _layout(s)["features"]:
			if f["kind"] == "terrace":
				continue
			var p: Vector2 = f["pos"]
			var fp := ArenaLayout.footprint(f)
			assert_float(absf(p.x) + fp).is_less_equal(inner)
			assert_float(absf(p.y) + fp).is_less_equal(half)


func test_every_slope_is_walkable() -> void:
	var max_slope := float(cfg["max_slope_deg"])
	for s in SEEDS:
		for f: Dictionary in _layout(s)["features"]:
			assert_float(ArenaLayout.slope_deg(f)).is_less_equal(max_slope + 0.001)


func test_relief_is_present_every_game() -> void:
	for s in SEEDS:
		var kinds := {}
		for f: Dictionary in _layout(s)["features"]:
			kinds[f["kind"]] = int(kinds.get(f["kind"], 0)) + 1
		assert_int(int(kinds.get("dais", 0))).override_failure_message("graine %d sans estrade" % s).is_greater_equal(1)
		assert_int(int(kinds.get("pit", 0))).is_greater_equal(1)
		assert_int(int(kinds.get("plinth", 0))).is_equal(int((cfg["plinths"] as Dictionary)["count"]))
		assert_int(int(kinds.get("terrace", 0))).is_equal(2)


func test_pit_profile_is_shallow_and_flat_outside() -> void:
	var layout := {"features": [{"kind": "pit", "pos": Vector2(15, 0), "radius": 3.0, "depth": 0.4, "rim": 1.4}]}
	assert_float(ArenaLayout.ground_height(layout, Vector2(15, 0))).is_equal_approx(-0.4, 0.001)
	assert_float(ArenaLayout.ground_height(layout, Vector2(15 + 3.7, 0))).is_equal_approx(-0.2, 0.001)
	assert_float(ArenaLayout.ground_height(layout, Vector2(15 + 4.5, 0))).is_equal_approx(0.0, 0.0001)
	assert_float(ArenaLayout.ground_height(layout, Vector2.ZERO)).is_equal(0.0)


## GDD Arène procédurale, règle 4 (d) : au moins 12 points d'apparition valides en anneau 9–22 m du centre.
func test_enough_spawn_points_in_the_ring() -> void:
	for s in 50:
		var layout := _layout(s)
		var free := 0
		for k in 72:
			var a := TAU * k / 72.0
			for r: float in [9.0, 13.0, 17.0, 21.0]:
				var p := Vector2(cos(a), sin(a)) * r
				var blocked := ArenaLayout.ground_height(layout, p) < -0.01
				for f: Dictionary in layout["features"]:
					if f["kind"] != "terrace" and p.distance_to(f["pos"]) < ArenaLayout.footprint(f) + 0.5:
						blocked = true
				if not blocked:
					free += 1
		assert_int(free).is_greater_equal(12)


func test_dais_outline_is_centered_and_grows_with_offset() -> void:
	var f := {"kind": "dais", "pos": Vector2(18, -4), "shape": ArenaLayout.OCTO, "top_half": 2.0, "height": 0.6,
		"run": 1.35, "steps": 3, "rot": 0.3}
	var top := ArenaLayout.dais_outline(f, 0.0)
	var low := ArenaLayout.dais_outline(f, 1.35)
	assert_int(top.size()).is_equal(8)
	var c := Vector2.ZERO
	for p in top:
		c += p
	assert_vector((c / 8.0)).is_equal_approx(Vector2(18, -4), Vector2(0.001, 0.001))
	assert_float(low[0].distance_to(Vector2(18, -4))).is_greater(top[0].distance_to(Vector2(18, -4)))
