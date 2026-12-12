# Bus de mixage (GDD Sons & musique R1, CA-01 ; story sons-et-musique-001).
extends GdUnitTestSuite

const BUSES := ["Musique", "Effets", "Voix", "Interface"]


func test_layout_routes_every_bus_to_general() -> void:
	assert_str(AudioServer.get_bus_name(0)).is_equal("Master")
	for bus_name: String in BUSES:
		var idx := AudioServer.get_bus_index(bus_name)
		assert_int(idx).is_greater(0)
		assert_str(str(AudioServer.get_bus_send(idx))).is_equal("Master")


func test_general_has_a_limiter_and_music_a_disabled_lowpass() -> void:
	var found := false
	for i in AudioServer.get_bus_effect_count(0):
		if AudioServer.get_bus_effect(0, i) is AudioEffectHardLimiter:
			found = true
	assert_bool(found).is_true()
	var music := AudioServer.get_bus_index("Musique")
	assert_object(AudioServer.get_bus_effect(music, 0)).is_instanceof(AudioEffectLowPassFilter)
	assert_bool(AudioServer.is_bus_effect_enabled(music, 0)).is_false()


func test_music_volume_zero_mutes_music_but_not_effects() -> void:
	var saved: Dictionary = Settings.audio.duplicate()
	Settings.audio["music"] = 0.0
	Settings.audio["sfx"] = 1.0
	Settings.apply_audio()
	assert_bool(AudioServer.is_bus_mute(AudioServer.get_bus_index("Musique"))).is_true()
	assert_bool(AudioServer.is_bus_mute(AudioServer.get_bus_index("Effets"))).is_false()
	Settings.audio = saved
	Settings.apply_audio()


func test_bus_trims_come_from_data_and_are_not_written_on_buses() -> void:
	assert_float(Audio.bus_trim_db("Musique")).is_equal(-3.0)   # 2026-12-12 : -6 → -3, musique couverte par le combat
	assert_float(Audio.bus_trim_db("Inconnu")).is_equal(0.0)
