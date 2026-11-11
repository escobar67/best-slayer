# Étincelles d'impact (GDD Feedback & juice R1, R3) : logique pure du plan de gerbe.
extends GdUnitTestSuite

const M := preload("res://src/core/feedback/spark_model.gd")


func _cfg() -> Dictionary:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json"))
	return cfg["sparks"]


func test_normal_hit_uses_base_count_and_type_color() -> void:
	var p := M.plan(_cfg(), "feu", false, "", false)
	assert_int(int(p["count"])).is_equal(int(_cfg()["count"]))
	assert_bool((p["color"] as Color).is_equal_approx(Color(str(_cfg()["colors"]["feu"])))).is_true()


func test_crit_and_finisher_throw_more_sparks() -> void:
	var base := int(M.plan(_cfg(), "physique", false, "", false)["count"])
	var crit := int(M.plan(_cfg(), "physique", true, "", false)["count"])
	var both := int(M.plan(_cfg(), "physique", true, "finisher", false)["count"])
	assert_bool(crit > base).is_true()
	assert_bool(both > crit).is_true()


func test_hit_on_hero_is_red_whatever_the_type() -> void:
	var p := M.plan(_cfg(), "foudre", false, "", true)
	assert_bool((p["color"] as Color).is_equal_approx(Color(str(_cfg()["colors"]["hero_hurt"])))).is_true()


func test_readability_budget_halves_then_cuts() -> void:
	var full := int(M.plan(_cfg(), "physique", false, "", false, 1.0)["count"])
	var half := int(M.plan(_cfg(), "physique", false, "", false, 0.5)["count"])
	assert_bool(half < full and half >= 1).is_true()
	assert_int(int(M.plan(_cfg(), "physique", false, "", false, 0.0)["count"])).is_equal(0)


func test_missing_config_shows_nothing() -> void:
	assert_int(int(M.plan({}, "physique", false, "", false)["count"])).is_equal(0)


func test_direction_follows_the_blow_and_stays_flat() -> void:
	var d := M.direction(Vector3(0, 1, 0), Vector3(3, 0, 0))
	assert_bool(d.is_equal_approx(Vector3(1, 0, 0))).is_true()
	assert_bool(M.direction(Vector3(1, 0, 1), Vector3(1, 2, 1)).is_equal_approx(Vector3.UP)).is_true()


func test_impact_point_faces_the_attacker() -> void:
	var at := M.impact_point(Vector3(3, 0, 0), Vector3(3, 2, 0), Vector3(1, 0, 0))
	assert_bool(at.x < 3.0).is_true()
	assert_bool(at.y > 0.5 and at.y < 1.5).is_true()
