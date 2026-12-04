# Variation de hauteur par événement et couches élémentaires (audit point 28, 2026-12-04 ; GDD Sons & musique R4, R6).
extends GdUnitTestSuite

const AudioServiceScript := preload("res://src/core/audio_service.gd")
const IMPACT_OR_STEP := "(impact|^imp_|_hit$|^hit$|_step$|_pose$)"


func _cfg() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))


func test_event_pitch_var_is_read_per_event_with_global_default() -> void:
	var cfg := {"pitch_variation": 0.04, "events": {"a": {"pitch_var": 0.09}, "b": {}}}
	assert_float(AudioServiceScript.event_pitch_var(cfg, "a")).is_equal_approx(0.09, 0.0001)
	assert_float(AudioServiceScript.event_pitch_var(cfg, "b")).is_equal_approx(0.04, 0.0001)
	assert_float(AudioServiceScript.event_pitch_var(cfg, "absent")).is_equal_approx(0.04, 0.0001)


func test_impacts_and_steps_vary_at_least_eight_percent() -> void:
	var cfg := _cfg()
	var re := RegEx.create_from_string(IMPACT_OR_STEP)
	var low: Array[String] = []
	var seen := 0
	for id: String in cfg["events"]:
		if re.search(id) == null:
			continue
		seen += 1
		if AudioServiceScript.event_pitch_var(cfg, id) < 0.08:
			low.append(id)
	assert_int(seen).is_greater(10)
	assert_array(low).is_empty()


func test_fire_and_rift_hits_have_an_elemental_layer() -> void:
	var types: Dictionary = _cfg()["damage_types"]
	assert_str(str(types["feu"])).is_not_empty()
	assert_str(str(types["faille"])).is_not_empty()
