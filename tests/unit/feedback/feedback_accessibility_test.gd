# Story feedback-004 : options d'accessibilité du feedback (GDD Feedback & juice CA-07, R8).
extends GdUnitTestSuite

const FlashGate := preload("res://src/core/feedback/flash_gate.gd")
const MAX_PER_S := 3


func test_photosensitive_shows_at_most_three_flashes_per_second() -> void:
	var g: RefCounted = FlashGate.new(true, MAX_PER_S, 0.45)
	var shown := 0
	for i in 10:
		if g.request(5.0 + i * 0.1, false) > 0.0:
			shown += 1
	assert_int(shown).is_equal(MAX_PER_S)


func test_photosensitive_never_fullscreen() -> void:
	var g: RefCounted = FlashGate.new(true, MAX_PER_S, 0.45)
	for i in 10:
		assert_float(g.request(i * 0.1, true)).is_equal(0.0)


func test_photosensitive_flashes_are_softened() -> void:
	var g: RefCounted = FlashGate.new(true, MAX_PER_S, 0.45)
	assert_float(g.request(0.0, false)).is_equal(0.45)


func test_window_slides_after_one_second() -> void:
	var g: RefCounted = FlashGate.new(true, MAX_PER_S, 0.45)
	for i in 3:
		g.request(0.0 + i * 0.1, false)
	assert_float(g.request(0.5, false)).is_equal(0.0)
	assert_float(g.request(1.21, false)).is_greater(0.0)


func test_normal_mode_full_intensity_unlimited() -> void:
	var g: RefCounted = FlashGate.new(false, MAX_PER_S, 0.45)
	for i in 10:
		assert_float(g.request(i * 0.01, i % 2 == 0)).is_equal(1.0)


func test_service_number_size_scales_font() -> void:
	var fb := get_tree().root.get_node("Feedback")
	var before_photo: bool = fb.get("photosensitive")
	var before_size: float = fb.get("number_size")
	fb.call("set_accessibility", true, 1.5)
	assert_float(float(fb.call("number_scale"))).is_equal(1.5)
	assert_float(float(fb.call("flash_strength", true))).is_equal(0.0)
	fb.call("set_accessibility", false, 9.0)
	assert_float(float(fb.call("number_scale"))).is_equal(2.0)  # borné
	fb.call("set_accessibility", before_photo, before_size)
