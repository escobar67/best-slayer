# Story 2-2 : primitives de tirage F3 (CA-10, CA-11, CA-12 du GDD Hasard à graine)
# Le vecteur golden_f3.json (CA-02) reste à enregistrer depuis Godot : voir README.md de ce dossier.
extends GdUnitTestSuite

const GameRng := preload("res://src/core/game_rng.gd")

const RARITIES := [
	{"id": "commun", "weight": 550}, {"id": "rare", "weight": 280}, {"id": "super_rare", "weight": 100},
	{"id": "epique", "weight": 50}, {"id": "legendaire", "weight": 20}, {"id": "unique", "weight": 15},
]


func test_same_seed_same_sequence() -> void:
	var a := GameRng.new(42)
	var b := GameRng.new(42)
	for i in 100:
		assert_int(a.int_range(-5, 5)).is_equal(b.int_range(-5, 5))


func test_int_range_stays_within_bounds_and_hits_both_ends() -> void:
	var r := GameRng.new(1)
	var seen := {}
	for i in 2000:
		var v := r.int_range(3, 7)
		assert_bool(v >= 3 and v <= 7).is_true()
		seen[v] = true
	assert_int(seen.size()).is_equal(5)


func test_float01_in_half_open_interval() -> void:
	var r := GameRng.new(2)
	for i in 1000:
		var f := r.float01()
		assert_bool(f >= 0.0 and f < 1.0).is_true()


func test_weighted_pick_ignores_input_order() -> void:  # CA-10
	var reference: Dictionary = GameRng.new(77).pick_weighted(RARITIES)
	for k in 5:
		var shuffled := RARITIES.duplicate()
		GameRng.new(1000 + k).shuffle(shuffled)
		var picked: Dictionary = GameRng.new(77).pick_weighted(shuffled)
		assert_str(picked["id"]).is_equal(reference["id"])


func test_zero_weight_is_never_picked() -> void:  # CA-10
	var pool := [{"id": "a", "weight": 0}, {"id": "b", "weight": 5}, {"id": "c", "weight": 0}]
	var r := GameRng.new(3)
	for i in 100:
		assert_str(r.pick_weighted(pool)["id"]).is_equal("b")


func test_weighted_distribution_is_roughly_correct() -> void:
	var r := GameRng.new(123)
	var counts := {}
	for i in 20000:
		var id: String = r.pick_weighted(RARITIES)["id"]
		counts[id] = counts.get(id, 0) + 1
	# commun : 550/1015 ≈ 54 %
	assert_float(counts["commun"] / 20000.0).is_between(0.50, 0.58)


func test_edge_cases_do_not_consume_draws() -> void:  # CA-11
	var r := GameRng.new(5)
	var before := r.get_state()
	assert_object(r.pick([])).is_null()
	assert_object(r.pick_weighted([{"id": "x", "weight": 0}])).is_null()
	assert_array(r.shuffle([])).is_empty()
	assert_array(r.shuffle([1])).contains_exactly([1])
	assert_int(r.int_range(4, 4)).is_equal(4)
	assert_int(r.get_state()).is_equal(before)


func test_shuffle_is_a_permutation() -> void:
	var items := [1, 2, 3, 4, 5, 6, 7, 8]
	GameRng.new(9).shuffle(items)
	items.sort()
	assert_array(items).contains_exactly([1, 2, 3, 4, 5, 6, 7, 8])


func test_state_save_and_restore_replays_the_same_series() -> void:  # CA-12
	var r := GameRng.new(11)
	for i in 37:
		r.int_range(0, 99)
	var state := r.get_state()
	var first: Array[int] = []
	for i in 20:
		first.append(r.int_range(0, 99))
	r.set_state(state)
	for i in 20:
		assert_int(r.int_range(0, 99)).is_equal(first[i])


func test_golden_f3_vector_locks_the_generator() -> void:  # CA-02
	var g: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://tests/unit/rng/fixtures/golden_f3.json"))
	var seed_value := int(g["seed"])
	var raw := RandomNumberGenerator.new()
	raw.seed = seed_value
	for expected: float in g["randi"]:
		assert_int(raw.randi()).is_equal(int(expected))
	var r := GameRng.new(seed_value)
	for expected: float in g["int_range_-3_12"]:
		assert_int(r.int_range(-3, 12)).is_equal(int(expected))
	for expected: float in g["float01"]:
		assert_float(r.float01()).is_equal_approx(expected, 0.000001)
	for expected: String in g["pick"]:
		assert_str(r.pick(["a", "b", "c", "d", "e"])).is_equal(expected)
	var pool := RARITIES
	for expected: String in g["pick_weighted"]:
		assert_str(r.pick_weighted(pool)["id"]).is_equal(expected)
	var arr := [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]
	r.shuffle(arr)
	var want: Array = []
	for v: float in g["shuffle_1_10"]:
		want.append(int(v))
	assert_array(arr).is_equal(want)
