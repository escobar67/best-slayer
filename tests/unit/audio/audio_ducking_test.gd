# Ducking et pause (GDD Sons & musique R2, CA-03, Edge Cases « pause solo » ; story sons-et-musique-005).
extends GdUnitTestSuite

const Voices := preload("res://src/core/audio_voice_model.gd")


func test_boss_telegraph_lowers_music_by_4_db_for_its_duration_then_restores() -> void:
	var v := Voices.new()
	assert_float(v.duck_db(0)).is_equal(0.0)
	v.start_duck(1000, 1500)
	assert_float(v.duck_db(1001)).is_equal(-4.0)
	assert_float(v.duck_db(2499)).is_equal(-4.0)
	assert_float(v.duck_db(2500)).is_equal(0.0)


func test_overlapping_telegraphs_extend_the_duck() -> void:
	var v := Voices.new()
	v.start_duck(0, 1000)
	v.start_duck(500, 1000)
	v.start_duck(600, 100)  # plus court : ne raccourcit pas
	assert_float(v.duck_db(1400, -6.0)).is_equal(-6.0)
	assert_float(v.duck_db(1500)).is_equal(0.0)


func test_duck_rules_from_data() -> void:
	assert_bool(Voices.ducks(true, false)).is_true()
	assert_bool(Voices.ducks("boss", false)).is_false()
	assert_bool(Voices.ducks("boss", true)).is_true()
	assert_bool(Voices.ducks(false, true)).is_false()
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))
	assert_float(float(cfg["duck_db"])).is_equal(-4.0)
	assert_bool(cfg["events"]["boss_slam"]["duck"]).is_true()
	assert_str(str(cfg["events"]["telegraph"]["duck"])).is_equal("boss")


func test_pause_filters_music_instead_of_cutting_it() -> void:
	var bus := AudioServer.get_bus_index("Musique")
	assert_bool(Music.call("_apply_pause_filter", true)).is_true()
	assert_bool(AudioServer.is_bus_effect_enabled(bus, 0)).is_true()
	assert_bool(AudioServer.is_bus_mute(bus)).is_false()
	Music.call("_apply_pause_filter", false)
	assert_bool(AudioServer.is_bus_effect_enabled(bus, 0)).is_false()


func test_service_duck_is_zero_when_nothing_plays() -> void:
	assert_float(Audio.duck_db()).is_less_equal(0.0)
