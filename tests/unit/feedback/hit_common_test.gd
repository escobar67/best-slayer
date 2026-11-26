extends GdUnitTestSuite
## Impact commun sur coup touché (2026-11-26) : recul visuel borné dans le sens du coup, priorité de la particule,
## et absence de recul sur les boss, les héros et les coups sans dégâts.

const HitRecoilModel := preload("res://src/core/feedback/hit_recoil_model.gd")
const GameData := preload("res://src/core/game_data.gd")

const CFG := {"light": 0.07, "heavy": 0.14, "area": 0.05, "elite_mult": 0.5, "max_m": 0.2}


func test_light_hit_pushes_away_from_the_attacker() -> void:
	var off := HitRecoilModel.offset(CFG, Vector3(0, 0, 2), Vector3.ZERO, false, false)
	assert_vector(off).is_equal_approx(Vector3(0, 0, -0.07), Vector3.ONE * 0.0001)


func test_heavy_hit_pushes_twice_as_far_and_area_less() -> void:
	var heavy := HitRecoilModel.offset(CFG, Vector3(-3, 0, 0), Vector3.ZERO, true, false)
	var area := HitRecoilModel.offset(CFG, Vector3(-3, 0, 0), Vector3.ZERO, true, true)
	assert_float(heavy.length()).is_equal_approx(0.14, 0.0001)
	assert_float(area.length()).is_equal_approx(0.05, 0.0001)   # zone prioritaire sur coup lourd


func test_recoil_has_no_height_without_lift_and_elites_move_less() -> void:
	var off := HitRecoilModel.offset(CFG, Vector3(0, 5, 2), Vector3(0, 0, 0), false, false, true)
	assert_float(off.y).is_equal(0.0)
	assert_float(off.length()).is_equal_approx(0.035, 0.0001)


func test_recoil_is_capped_and_zero_without_direction_or_config() -> void:
	var big := {"light": 3.0, "max_m": 0.2}
	assert_float(HitRecoilModel.offset(big, Vector3(1, 0, 0), Vector3.ZERO, false, false).length()).is_equal_approx(0.2, 0.0001)
	assert_vector(HitRecoilModel.offset(CFG, Vector3.ZERO, Vector3.ZERO, false, false)).is_equal(Vector3.ZERO)
	assert_vector(HitRecoilModel.offset({}, Vector3(1, 0, 0), Vector3.ZERO, false, false)).is_equal(Vector3.ZERO)


func test_lift_adds_a_small_hop_proportional_to_the_recoil() -> void:
	var c := CFG.duplicate()
	c["lift"] = 0.5
	var off := HitRecoilModel.offset(c, Vector3(0, 0, 2), Vector3.ZERO, false, false)
	assert_float(off.y).is_equal_approx(0.035, 0.0001)
	assert_float(Vector2(off.x, off.z).length()).is_equal_approx(0.07, 0.0001)


func test_particle_priority_defaults_to_ambient_without_common_block() -> void:
	assert_int(HitRecoilModel.particle_priority({})).is_equal(4)
	assert_int(HitRecoilModel.particle_priority({"particle_priority": "P3"})).is_equal(3)


func test_shipped_data_has_a_light_recoil_and_p3_particle() -> void:
	var c: Dictionary = GameData.get_domain("feedback").get("hit_common", {})
	var r: Dictionary = c.get("recoil", {})
	assert_float(float(r.get("light", 0.0))).is_between(0.03, 0.12)   # « léger » : quelques centimètres
	assert_float(float(r.get("heavy", 0.0))).is_greater(float(r.get("light", 0.0)))
	assert_float(float(r.get("in_s", 0.0)) + float(r.get("back_s", 0.0))).is_less_equal(0.3)
	assert_int(HitRecoilModel.particle_priority(c)).is_equal(3)
