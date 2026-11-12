extends GdUnitTestSuite
## Story mutateurs-de-partie/story-001 — GDD Mutateurs de partie R1, R2, R6, F1, F2. CA-01, CA-02, CA-05.

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const Rng := preload("res://src/core/rng.gd")
const MutatorDraw := preload("res://src/gameplay/mutators/mutator_draw.gd")

const SEEDS := 300


## Catalogue de test : a et b incompatibles, c très menaçant, d neutre.
func _fixture() -> Dictionary:
	return {
		"threat_min": -2, "threat_max": 2, "max_attempts": 8,
		"count_by_mode": {"duo": [2, 2], "trio": [3, 3], "none": [0, 0], "solo": [1, 1]},
		"mutators": {
			"a": {"weight": 10, "threat": 1, "incompatible": ["b"]},
			"b": {"weight": 10, "threat": 1, "incompatible": []},
			"c": {"weight": 10, "threat": 2, "incompatible": []},
			"d": {"weight": 10, "threat": 0, "incompatible": []},
			"e": {"weight": 10, "threat": -1, "incompatible": []},
		},
	}


func _stream(seed_value: int) -> RefCounted:
	return GameRng.new(Rng.derive_stream_seed(seed_value, "mutators"))


func test_same_seed_gives_same_mutators_in_same_order() -> void:  # CA-01
	var data := GameData.get_domain("mutators")
	for s in 40:
		var first := MutatorDraw.draw(data, "complete", _stream(1000 + s))
		var second := MutatorDraw.draw(data, "complete", _stream(1000 + s))
		assert_array(second).is_equal(first)


func test_different_seeds_give_different_draws() -> void:
	var data := GameData.get_domain("mutators")
	var seen := {}
	for s in 60:
		seen[",".join(MutatorDraw.draw(data, "complete", _stream(s + 1)))] = true
	assert_int(seen.size()).is_greater(4)


func test_incompatible_mutators_are_never_drawn_together() -> void:  # CA-02
	var data := _fixture()
	for s in SEEDS:
		var ids := MutatorDraw.draw(data, "trio", _stream(s + 1))
		assert_bool(ids.has("a") and ids.has("b")).is_false()


func test_real_catalog_never_pairs_incompatibles() -> void:  # CA-02 sur les données du jeu
	var data := GameData.get_domain("mutators")
	for s in SEEDS:
		var ids := MutatorDraw.draw(data, "complete", _stream(s + 1))
		for i in ids.size():
			for j in range(i + 1, ids.size()):
				assert_bool(MutatorDraw.incompatible(data, ids[i], ids[j])).is_false()


func test_total_threat_stays_in_bounds() -> void:  # CA-05
	for data: Dictionary in [_fixture(), GameData.get_domain("mutators")]:
		for mode: String in (data["count_by_mode"] as Dictionary):
			for s in SEEDS:
				var total := MutatorDraw.total_threat(data, MutatorDraw.draw(data, mode, _stream(s + 1)))
				assert_int(total).is_between(int(data["threat_min"]), int(data["threat_max"]))


func test_draw_is_without_replacement() -> void:
	var data := _fixture()
	for s in SEEDS:
		var ids := MutatorDraw.draw(data, "trio", _stream(s + 1))
		var unique := {}
		for id in ids:
			unique[id] = true
		assert_int(unique.size()).is_equal(ids.size())


func test_count_follows_mode_bounds() -> void:
	var data := GameData.get_domain("mutators")
	var sizes := {}
	for s in SEEDS:
		var n := MutatorDraw.draw(data, "complete", _stream(s + 1)).size()
		assert_int(n).is_between(1, 2)
		sizes[n] = true
		assert_int(MutatorDraw.draw(data, "tranche", _stream(s + 1)).size()).is_equal(1)
	assert_int(sizes.size()).is_equal(2)


func test_unknown_mode_or_zero_count_draws_nothing() -> void:
	var data := _fixture()
	assert_array(MutatorDraw.draw(data, "none", _stream(5))).is_empty()
	assert_array(MutatorDraw.draw(data, "inconnu", _stream(5))).is_empty()


func test_no_compatible_candidate_gives_fewer_mutators() -> void:  # F2 : au plus max_attempts essais, sinon moins
	var data := {
		"threat_min": -2, "threat_max": 2, "max_attempts": 8, "count_by_mode": {"duo": [2, 2]},
		"mutators": {
			"x": {"weight": 10, "threat": 2, "incompatible": ["y"]},
			"y": {"weight": 10, "threat": 2, "incompatible": []},
		},
	}
	for s in 50:
		assert_int(MutatorDraw.draw(data, "duo", _stream(s + 1)).size()).is_equal(1)


func test_empty_catalog_gives_match_without_mutator() -> void:
	var data := {"count_by_mode": {"duo": [2, 2]}, "mutators": {}}
	assert_array(MutatorDraw.draw(data, "duo", _stream(9))).is_empty()


func test_zero_weight_mutator_is_never_drawn() -> void:
	var data := _fixture()
	(data["mutators"]["d"] as Dictionary)["weight"] = 0
	for s in SEEDS:
		assert_bool(MutatorDraw.draw(data, "trio", _stream(s + 1)).has("d")).is_false()


func test_mutators_stream_is_registered() -> void:
	assert_bool(Rng.FIXED_STREAMS.has("mutators")).is_true()
