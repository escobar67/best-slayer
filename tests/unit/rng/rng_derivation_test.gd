# Story 2-1 : dérivation des flux F1 et registre (CA-01, CA-03, CA-13 du GDD Hasard à graine)
extends GdUnitTestSuite

const Rng := preload("res://src/core/rng.gd")
const GOLDEN := "res://tests/unit/rng/fixtures/golden_f1.json"


func after_test() -> void:
	Rng.end_match()


func test_f1_matches_python_reference_vectors() -> void:  # CA-01
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(GOLDEN))
	assert_array(data["cases"]).is_not_empty()
	for c: Dictionary in data["cases"]:
		var master := (int(c["master_hi"]) << 32) | int(c["master_lo"])
		var expected := (int(c["seed_hi"]) << 32) | int(c["seed_lo"])
		var actual := Rng.derive_stream_seed(master, c["stream"], int(c["slot"]))
		assert_int(actual).is_equal(expected)


func test_creation_order_does_not_change_sequences() -> void:  # CA-03
	Rng.begin_match(12345)
	var base := Rng.stream("arena")
	var expected: Array[int] = []
	for i in 5:
		expected.append(base.int_range(0, 1000))
	Rng.begin_match(12345)
	var waves := Rng.stream("waves")
	for i in 50:
		waves.int_range(0, 1000)
	var arena := Rng.stream("arena")
	for i in 5:
		assert_int(arena.int_range(0, 1000)).is_equal(expected[i])


func test_slots_give_different_streams_with_same_slot_identical() -> void:
	Rng.begin_match(7)
	var a := Rng.stream("loot:3").int_range(0, 1000000)
	var b := Rng.stream("loot:4").int_range(0, 1000000)
	Rng.begin_match(7)
	var a2 := Rng.stream("loot:3").int_range(0, 1000000)
	assert_int(a).is_not_equal(b)
	assert_int(a2).is_equal(a)


func test_unknown_stream_name_is_an_error() -> void:  # CA-13
	Rng.begin_match(1)
	assert_object(Rng.stream("wavs")).is_null()
	assert_object(Rng.stream("loot")).is_null()  # emplacement obligatoire
	assert_object(Rng.stream("loot:11")).is_null()
	assert_object(Rng.stream("arena:2")).is_null()


func test_stream_outside_a_match_is_an_error() -> void:  # CA-13
	Rng.end_match()
	assert_object(Rng.stream("arena")).is_null()


func test_begin_match_zero_is_seeded() -> void:  # CA-13
	Rng.begin_match(0)
	assert_int(Rng.get_state()).is_equal(Rng.State.SEEDED)
	assert_object(Rng.stream("arena")).is_not_null()


func test_snapshot_and_restore_replay_the_same_draws() -> void:
	Rng.begin_match(99)
	var s := Rng.stream("waves")
	for i in 10:
		s.int_range(0, 100)
	var snap := Rng.snapshot()
	var after_a: Array[int] = []
	for i in 5:
		after_a.append(s.int_range(0, 100))
	Rng.restore(snap)
	var s2 := Rng.stream("waves")
	for i in 5:
		assert_int(s2.int_range(0, 100)).is_equal(after_a[i])
