# Gestionnaire de voix (GDD Sons & musique R2, R3, R4 ; CA-02, CA-04 ; story sons-et-musique-002).
extends GdUnitTestSuite

const Voices := preload("res://src/core/audio_voice_model.gd")
const Rng := preload("res://src/core/rng.gd")


func test_twenty_explosions_same_tick_keep_four_and_boss_telegraph_still_plays() -> void:
	var v := Voices.new(48, 4)
	for i in 30:
		v.request("ambiance_%d" % i, 4, 0)
	for i in 20:
		v.request("explosion", 2, 100)
	assert_int(v.count_of("explosion")).is_less_equal(4)
	assert_int(v.count()).is_less_equal(48)
	var tele := v.request("telegraph", 1, 100)
	assert_bool(tele["ok"]).is_true()


func test_full_mixer_steals_least_important_then_oldest() -> void:
	var v := Voices.new(3, 4)
	var a: int = v.request("gem", 4, 0)["id"]
	var b: int = v.request("gem2", 4, 10)["id"]
	v.request("hit", 3, 20)
	var r := v.request("hurt", 2, 30)
	assert_bool(r["ok"]).is_true()
	assert_array(r["stop"]).is_equal([a])
	assert_bool(v.has_voice(b)).is_true()
	assert_int(v.count()).is_equal(3)


func test_less_important_sound_is_refused_when_mixer_is_full_of_more_important_ones() -> void:
	var v := Voices.new(2, 4)
	v.request("hurt", 2, 0)
	v.request("hurt_b", 2, 0)
	assert_bool(v.request("gem", 4, 5)["ok"]).is_false()
	assert_int(v.count()).is_equal(2)


func test_p1_voices_are_never_stolen_and_p1_always_plays() -> void:
	var v := Voices.new(2, 4)
	var t1: int = v.request("telegraph_a", 1, 0)["id"]
	var t2: int = v.request("telegraph_b", 1, 0)["id"]
	var gem := v.request("gem", 4, 5)
	assert_bool(gem["ok"]).is_false()
	var t3 := v.request("telegraph_c", 1, 6)
	assert_bool(t3["ok"]).is_true()
	assert_array(t3["stop"]).is_empty()
	assert_bool(v.has_voice(t1) and v.has_voice(t2)).is_true()


func test_per_sound_limit_replaces_oldest_instance() -> void:
	var v := Voices.new(48, 2)
	var first: int = v.request("hit", 3, 0)["id"]
	v.request("hit", 3, 10)
	var third := v.request("hit", 3, 20)
	assert_array(third["stop"]).is_equal([first])
	assert_int(v.count_of("hit")).is_equal(2)


func test_release_frees_a_voice() -> void:
	var v := Voices.new(1, 1)
	var id: int = v.request("hit", 3, 0)["id"]
	v.release(id)
	assert_int(v.count()).is_equal(0)
	assert_bool(v.request("gem", 4, 1)["ok"]).is_true()


func test_ten_combo_hits_use_three_variants_and_different_pitches_without_touching_gameplay_rng() -> void:
	Rng.begin_match(1234)
	var before: Dictionary = Rng.snapshot()
	var rng := RandomNumberGenerator.new()  # même type que Rng.cosmetic(), graine fixe : test déterministe
	rng.seed = 42
	var last := -1
	var used := {}
	var pitches := {}
	for i in 10:
		last = Voices.pick_variant(4, last, rng.randf())
		used[last] = true
		var var_ := Voices.variation(rng.randf_range(-1.0, 1.0), rng.randf_range(-1.0, 1.0), 0.05, 2.0)
		pitches[snappedf(float(var_["pitch"]), 0.0001)] = true
		assert_float(float(var_["pitch"])).is_between(0.95, 1.05)
		assert_float(float(var_["volume_db"])).is_between(-1.0, 1.0)
	assert_int(used.size()).is_greater_equal(3)
	assert_int(pitches.size()).is_greater(1)
	assert_dict(Rng.snapshot()).is_equal(before)
	Rng.end_match()


func test_variant_never_repeats_twice_in_a_row() -> void:
	var last := -1
	for i in 50:
		var next := Voices.pick_variant(3, last, float(i % 7) / 7.0)
		assert_int(next).is_not_equal(last)
		last = next
	assert_int(Voices.pick_variant(1, 0, 0.5)).is_equal(0)
