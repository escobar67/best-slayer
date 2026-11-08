# GdUnit generated
extends GdUnitTestSuite
## Couvre : GDD Hasard à graine F3 — aides de tirage ajoutées pour le gameplay
## (range_f, chance, pick_weighted_values) et reproductibilité par graine.

const Rng := preload("res://src/core/rng.gd")


func after_test() -> void:
	Rng.end_match()


func test_range_f_stays_in_bounds() -> void:
	Rng.begin_match(11)
	var s := Rng.stream("enemy_ai")
	for i in 500:
		var v: float = s.range_f(-0.15, 0.15)
		assert_float(v).is_greater_equal(-0.15)
		assert_float(v).is_less(0.15)


func test_chance_extremes() -> void:
	Rng.begin_match(12)
	var s := Rng.stream("spawns")
	for i in 100:
		assert_bool(s.chance(0.0)).is_false()
		assert_bool(s.chance(1.0)).is_true()


func test_pick_weighted_values_ignores_zero_weight() -> void:
	Rng.begin_match(3)
	var s := Rng.stream("waves")
	for i in 200:
		assert_str(str(s.pick_weighted_values(["a", "b"], [1.0, 0.0]))).is_equal("a")


func test_same_seed_same_wave_draws() -> void:
	Rng.begin_match(42)
	var a := [Rng.stream("waves").range_f(0, 1), Rng.stream("waves").pick_weighted_values(["x", "y", "z"], [1, 2, 3])]
	Rng.begin_match(42)
	var b := [Rng.stream("waves").range_f(0, 1), Rng.stream("waves").pick_weighted_values(["x", "y", "z"], [1, 2, 3])]
	assert_array(a).is_equal(b)
