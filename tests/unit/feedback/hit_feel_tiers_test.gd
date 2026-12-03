# Force de frappe des coups du héros LOCAL (2026-12-03, GDD Feedback & juice R6, R7, F2, F3 ; ADR-0005) :
# paliers d'arrêt sur image et de secousse lus dans feedback.json, budget par seconde, kick directionnel borné.
extends GdUnitTestSuite

const HitstopModel := preload("res://src/core/feedback/hitstop_model.gd")
const ShakeModel := preload("res://src/core/feedback/shake_model.gd")
const CameraKickModel := preload("res://src/core/feedback/camera_kick_model.gd")


func _cfg() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json")) as Dictionary


func _kick_cfg() -> Dictionary:
	return (_cfg()["shake"] as Dictionary)["kick"] as Dictionary


func test_hitstop_tiers_hit_crit_finisher_ordered() -> void:
	var ms: Dictionary = _cfg()["hitstop_ms"]
	assert_int(int(ms["hit"])).is_less(int(ms["heavy"]))
	assert_int(int(ms["hit"])).is_less(int(ms["crit"]))
	assert_int(int(ms["crit"])).is_less(int(ms["finisher"]))
	assert_int(int(ms["finisher"])).is_less_equal(int(ms["ultimate"]))


func test_shake_tiers_projectile_hit_crit_finisher_ordered() -> void:
	var sh: Dictionary = _cfg()["shake"]
	assert_float(float(sh["projectile"])).is_greater(0.0)
	assert_float(float(sh["projectile"])).is_less(float(sh["hit"]))
	assert_float(float(sh["hit"])).is_less(float(sh["crit"]))
	assert_float(float(sh["crit"])).is_less(float(sh["finisher"]))
	assert_float(float(sh["finisher"])).is_less_equal(1.0)


func test_finisher_fits_budget_and_budget_caps_a_burst() -> void:
	var cfg := _cfg()
	var budget := int(cfg["hitstop_budget_ms_per_s"])
	var fin := int((cfg["hitstop_ms"] as Dictionary)["finisher"])
	assert_int(fin).is_less_equal(budget)
	var m: RefCounted = HitstopModel.new(budget)
	var total := 0
	for i in 8:   # 8 finishers en 0,7 s
		total += m.request(i * 100, fin)
	assert_int(total).is_equal(budget)


func test_shake_decays_to_zero_with_json_rate() -> void:
	var cfg := _cfg()
	var decay := float(cfg["shake_decay_per_s"])
	var s: RefCounted = ShakeModel.new(float(cfg["shake_max_offset"]), float(cfg["shake_max_roll_deg"]), decay)
	s.add(float((cfg["shake"] as Dictionary)["finisher"]))
	var before: float = s.trauma
	s.step(0.1)
	assert_float(s.trauma).is_equal_approx(before - decay * 0.1, 0.0001)
	for i in 60:
		s.step(1.0 / 60.0)
	assert_float(s.trauma).is_equal(0.0)


func test_kick_amounts_ordered_and_small() -> void:
	var k := _kick_cfg()
	assert_float(float(k["light_m"])).is_less(float(k["crit_m"]))
	assert_float(float(k["crit_m"])).is_less(float(k["finisher_m"]))
	assert_float(float(k["finisher_m"])).is_less_equal(float(_cfg()["shake_max_offset"]))


func test_kick_bounded_peaks_then_returns_to_zero() -> void:
	var k := _kick_cfg()
	var m: RefCounted = CameraKickModel.new(float(k["in_s"]), float(k["out_s"]))
	var amp := float(k["finisher_m"])
	m.kick(10.0, amp, Vector2(1.0, 0.0))
	for i in 40:
		assert_float(m.offset(10.0 + i * 0.005, 1.0).length()).is_less_equal(amp + 0.00001)
	assert_float(m.offset(10.0 + float(k["in_s"]), 1.0).x).is_equal_approx(amp, 0.00001)
	assert_vector(m.offset(10.0 + float(k["in_s"]) + float(k["out_s"]), 1.0)).is_equal(Vector2.ZERO)
	assert_bool(m.active(10.0 + float(k["in_s"]) + float(k["out_s"]) + 0.01)).is_false()


func test_kick_scaled_by_shake_setting_and_cut_at_zero() -> void:
	var m: RefCounted = CameraKickModel.new(0.03, 0.12)
	m.kick(0.0, 0.06, Vector2(0.0, -1.0))
	assert_vector(m.offset(0.03, 0.0)).is_equal(Vector2.ZERO)
	assert_float(m.offset(0.03, 0.5).length()).is_equal_approx(0.03, 0.00001)


func test_weaker_kick_does_not_cut_a_stronger_one() -> void:
	var m: RefCounted = CameraKickModel.new(0.03, 0.12)
	m.kick(0.0, 0.09, Vector2.RIGHT)
	m.kick(0.03, 0.03, Vector2.LEFT)
	assert_float(m.offset(0.03, 1.0).x).is_equal_approx(0.09, 0.00001)


func test_screen_dir_follows_strike_side() -> void:
	var b := Basis.IDENTITY   # caméra regardant -Z, droite = +X
	assert_vector(CameraKickModel.screen_dir(Vector3(1, 0, 0), b)).is_equal_approx(Vector2(1, 0), Vector2(0.0001, 0.0001))
	assert_vector(CameraKickModel.screen_dir(Vector3(-1, 0, 0), b)).is_equal_approx(Vector2(-1, 0), Vector2(0.0001, 0.0001))
	assert_vector(CameraKickModel.screen_dir(Vector3(0, 0, -1), b)).is_equal_approx(Vector2(0, -1), Vector2(0.0001, 0.0001))
	assert_vector(CameraKickModel.screen_dir(Vector3.UP, b)).is_equal(Vector2.ZERO)
