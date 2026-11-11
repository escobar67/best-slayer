# Story feedback-001 : secousse d'écran (GDD Feedback & juice CA-03, R7, F2).
extends GdUnitTestSuite

const ShakeModel := preload("res://src/core/feedback/shake_model.gd")
const HURT := 0.7


func test_five_hurts_cap_trauma_at_one() -> void:
	var s: RefCounted = ShakeModel.new()
	for i in 5:
		s.add(HURT)
	assert_float(s.trauma).is_equal(1.0)


func test_trauma_returns_to_zero_within_04s() -> void:
	var s: RefCounted = ShakeModel.new()
	s.add(1.0)
	for i in 24:  # 24 × 1/60 s = 0,4 s
		s.step(1.0 / 60.0)
	assert_float(s.trauma).is_equal_approx(0.0, 0.0001)


func test_zero_setting_gives_zero_offset() -> void:
	var s: RefCounted = ShakeModel.new()
	s.add(1.0)
	for i in 30:
		assert_vector(s.offset(i * 0.016, 0.0)).is_equal(Vector3.ZERO)


func test_offset_bounded_by_trauma_squared() -> void:
	var s: RefCounted = ShakeModel.new(0.35, 2.0)
	s.add(0.5)
	var bound := 0.25 * 0.35
	for i in 120:
		var o: Vector3 = s.offset(i * 0.013, 1.0)
		assert_float(absf(o.x)).is_less_equal(bound + 0.0001)
		assert_float(absf(o.y)).is_less_equal(bound + 0.0001)
		assert_float(absf(o.z)).is_less_equal(0.25 * 2.0 + 0.0001)  # roulis ≤ 2° × trauma²


func test_noise_is_smooth_and_deterministic() -> void:
	var a: RefCounted = ShakeModel.new()
	var b: RefCounted = ShakeModel.new()
	a.add(1.0)
	b.add(1.0)
	assert_vector(a.offset(0.42, 1.0)).is_equal(b.offset(0.42, 1.0))
	# lisse : deux instants à 1 ms d'écart restent proches
	assert_float(absf(a.offset(0.420, 1.0).x - a.offset(0.421, 1.0).x)).is_less(0.03)
