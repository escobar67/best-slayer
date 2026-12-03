# Story feedback-001 : cumul des arrêts sur image (GDD Feedback & juice CA-02, R6, F3).
extends GdUnitTestSuite

const HitstopModel := preload("res://src/core/feedback/hitstop_model.gd")
const BUDGET := 120


func test_longer_then_shorter_overlap_freezes_longest_only() -> void:
	var m: RefCounted = HitstopModel.new(BUDGET)
	assert_int(m.request(1000, 90)).is_equal(90)
	assert_int(m.request(1020, 45)).is_equal(0)  # déjà couvert jusqu'à 1090
	assert_int(m.end_ms).is_equal(1090)
	assert_bool(m.is_frozen(1089)).is_true()
	assert_bool(m.is_frozen(1090)).is_false()


func test_shorter_then_longer_extends_to_max_without_adding() -> void:
	var m: RefCounted = HitstopModel.new(BUDGET)
	m.request(0, 45)
	assert_int(m.request(20, 90)).is_equal(65)  # fin = max(45, 20 + 90) = 110
	assert_int(m.end_ms).is_equal(110)


func test_ten_finishers_in_one_second_cap_at_budget() -> void:
	var m: RefCounted = HitstopModel.new(BUDGET)
	var total := 0
	for i in 10:
		total += m.request(i * 100, 90)
	assert_int(total).is_equal(BUDGET)
	assert_int(m.used_in_window(999)).is_less_equal(BUDGET)


func test_budget_window_slides() -> void:
	var m: RefCounted = HitstopModel.new(BUDGET)
	m.request(0, 90)
	m.request(100, 90)  # 30 accordées : budget épuisé
	assert_int(m.request(500, 45)).is_equal(0)
	assert_int(m.request(1101, 45)).is_equal(45)  # la fenêtre a glissé


func test_zero_or_negative_duration_ignored() -> void:
	var m: RefCounted = HitstopModel.new(BUDGET)
	assert_int(m.request(0, 0)).is_equal(0)
	assert_int(m.request(0, -5)).is_equal(0)
	assert_bool(m.is_frozen(0)).is_false()


func test_values_come_from_feedback_json() -> void:
	var cfg := (JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json")) as Dictionary)
	assert_int(int(cfg["hitstop_budget_ms_per_s"])).is_equal(160)   # paliers de force de frappe du 2026-12-03
	var ms: Dictionary = cfg["hitstop_ms"]
	assert_int(int(ms["hit"])).is_equal(50)
	assert_int(int(ms["heavy"])).is_equal(80)
	assert_int(int(ms["crit"])).is_equal(90)
	assert_int(int(ms["finisher"])).is_equal(100)
	assert_int(int(ms["hurt"])).is_equal(80)


## Revue AAA (2026-11-25) : la force de frappe suit une hiérarchie nette, projectile < léger < lourd < ultime (avant,
## l'ultime durait 60 ms, moins qu'un coup lourd), et tient dans le budget d'arrêt par seconde.
func test_hitstop_grades_projectile_light_heavy_ultimate_within_budget() -> void:
	var cfg := (JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json")) as Dictionary)
	var ms: Dictionary = cfg["hitstop_ms"]
	assert_int(int(ms["projectile"])).is_less(int(ms["hit"]))
	assert_int(int(ms["hit"])).is_less(int(ms["heavy"]))
	assert_int(int(ms["heavy"])).is_less(int(ms["ultimate"]))
	assert_int(int(ms["ultimate"])).is_less_equal(int(cfg["hitstop_budget_ms_per_s"]))
	var shake: Dictionary = cfg["shake"]
	assert_float(float(shake["hit"])).is_less(float(shake["finisher"]))
	assert_float(float(shake["finisher"])).is_less(float(shake["ultimate"]))
