# Audit AAA 2026-12-09 (impacts) : vibrations de la manette par palier de secousse (haptics_model.gd).
extends GdUnitTestSuite

const HapticsModel := preload("res://src/core/feedback/haptics_model.gd")
const GameData := preload("res://src/core/game_data.gd")

## Réglages de référence (fixture) : mêmes valeurs que feedback.json > haptics au 2026-12-10.
const CFG := {"enabled": true, "min_trauma": 0.12, "weak_k": 0.9, "strong_from": 0.4, "strong_k": 1.0,
	"min_s": 0.06, "max_s": 0.22}


func test_light_hit_uses_weak_motor_only() -> void:
	var p := HapticsModel.pulse(0.25, 1.0, CFG)
	assert_float(float(p["weak"])).is_equal_approx(0.225, 0.001)
	assert_float(float(p["strong"])).is_equal(0.0)
	assert_float(float(p["duration_s"])).is_equal_approx(0.1, 0.001)


func test_heavy_events_add_strong_motor_and_last_longer() -> void:
	var light := HapticsModel.pulse(0.25, 1.0, CFG)
	var finisher := HapticsModel.pulse(0.55, 1.0, CFG)
	var hurt := HapticsModel.pulse(0.7, 1.0, CFG)
	assert_float(float(finisher["strong"])).is_greater(0.0)
	assert_float(float(hurt["strong"])).is_greater(float(finisher["strong"]))
	assert_float(float(hurt["duration_s"])).is_greater(float(light["duration_s"]))
	assert_float(float(HapticsModel.pulse(5.0, 1.0, CFG)["weak"])).is_less_equal(1.0)


func test_below_threshold_or_option_off_gives_nothing() -> void:
	assert_bool(HapticsModel.pulse(0.1, 1.0, CFG).is_empty()).is_true()
	assert_bool(HapticsModel.pulse(0.8, 0.0, CFG).is_empty()).is_true()
	var off := CFG.duplicate()
	off["enabled"] = false
	assert_bool(HapticsModel.pulse(0.8, 1.0, off).is_empty()).is_true()


func test_option_scales_both_motors() -> void:
	var full := HapticsModel.pulse(0.7, 1.0, CFG)
	var half := HapticsModel.pulse(0.7, 0.5, CFG)
	assert_float(float(half["weak"])).is_equal_approx(float(full["weak"]) * 0.5, 0.001)
	assert_float(float(half["strong"])).is_equal_approx(float(full["strong"]) * 0.5, 0.001)


func test_weaker_pulse_during_stronger_one_is_skipped() -> void:
	var m: RefCounted = HapticsModel.new(CFG)
	assert_bool(m.request(1.0, 0.7, 1.0).is_empty()).is_false()
	assert_bool(m.request(1.02, 0.25, 1.0).is_empty()).is_true()


func test_stronger_pulse_replaces_and_keeps_strongest() -> void:
	var m: RefCounted = HapticsModel.new(CFG)
	m.request(1.0, 0.25, 1.0)
	var p: Dictionary = m.request(1.03, 0.7, 1.0)
	assert_float(float(p["strong"])).is_greater(0.0)
	assert_float(float(p["weak"])).is_equal_approx(0.63, 0.001)
	# Après la fin, un petit coup rejoue normalement
	assert_bool(m.request(2.0, 0.25, 1.0).is_empty()).is_false()


func test_data_has_haptics_block() -> void:
	var c: Dictionary = GameData.get_domain("feedback").get("haptics", {})
	assert_bool(c.is_empty()).is_false()
	assert_bool(HapticsModel.pulse(0.55, 1.0, c).is_empty()).is_false()
