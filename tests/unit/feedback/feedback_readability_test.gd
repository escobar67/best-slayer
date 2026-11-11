# Story feedback-003 : budget de lisibilité (GDD Feedback & juice CA-06 partie logique, R3, R4, F1).
extends GdUnitTestSuite

const R := preload("res://src/core/feedback/readability_model.gd")


func _cfg() -> Dictionary:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json"))
	return cfg["readability"]


func test_weights_and_thresholds_from_json() -> void:
	var r: RefCounted = R.new(_cfg())
	assert_float(float(r.weights[2])).is_equal(2.0)
	assert_float(float(r.weights[4])).is_equal(0.5)
	assert_float(r.reduce_above).is_equal(60.0)
	assert_float(r.cut_above).is_equal(90.0)
	assert_float(r.recover_below).is_equal(50.0)


func test_p1_never_reduced_even_when_overloaded() -> void:
	var r: RefCounted = R.new(_cfg())
	for i in 60:
		r.register(2, 0.0, 2.0)  # 120 de charge
	assert_int(r.update(0.0)).is_equal(2)
	assert_float(r.register(1, 0.0, 1.0)).is_equal(1.0)
	assert_float(r.scale_for(2)).is_equal(1.0)


func test_heavy_scene_reduces_p4_then_p3() -> void:
	var r: RefCounted = R.new(_cfg())
	for i in 31:
		r.register(2, 0.0, 5.0)  # 62
	assert_int(r.update(0.0)).is_equal(1)
	assert_float(r.register(4, 0.0, 1.0)).is_equal(0.5)
	assert_float(r.register(3, 0.0, 1.0)).is_equal(1.0)
	for i in 15:
		r.register(2, 0.0, 5.0)  # > 90
	assert_int(r.update(0.0)).is_equal(2)
	assert_float(r.register(4, 0.0, 1.0)).is_equal(0.0)
	assert_float(r.register(3, 0.0, 1.0)).is_equal(0.5)
	assert_float(r.merge_window(0.25, 0.5)).is_equal(0.5)


func test_reductions_bring_load_back_under_90() -> void:
	# 40 ennemis, ultime et 3 explosions : un flot continu de coups portés (P3) et d'ambiance (P4)
	var r: RefCounted = R.new(_cfg())
	var peak_after_reduction := 0.0
	for frame in 120:
		var t := frame / 60.0
		for k in 3:
			r.register(3, t, 0.6)  # chiffres, anneaux
		r.register(4, t, 0.5)      # gemmes
		if frame % 40 == 0:
			r.register(2, t, 0.4)  # explosions (danger au sol)
		if frame > 60:
			peak_after_reduction = maxf(peak_after_reduction, r.load_at(t))
	assert_int(r.level).is_equal(2)
	assert_float(peak_after_reduction).is_less(90.0)


func test_hysteresis_returns_to_normal_only_under_50() -> void:
	var r: RefCounted = R.new(_cfg())
	for i in 35:
		r.register(2, 0.0, 1.0)  # 70 jusqu'à t = 1
	for i in 10:
		r.register(3, 0.0, 3.0)  # 10 jusqu'à t = 3
	for i in 25:
		r.register(2, 0.5, 2.0)  # +50 jusqu'à t = 2,5
	assert_int(r.update(0.5)).is_equal(2)
	assert_int(r.update(1.5)).is_equal(2)  # 60 : au-dessus de 50, on garde le niveau
	assert_int(r.update(2.6)).is_equal(0)  # 10 : retour à la normale
