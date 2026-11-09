# Epic XP & niveaux : courbe et gain de niveaux (CA-02, CA-03, CA-04 du GDD)
extends GdUnitTestSuite

const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const GameData := preload("res://src/core/game_data.gd")


func before_test() -> void:
	GameData.reset()


func after_test() -> void:
	GameData.reset()


func _params() -> Dictionary:
	return GameData.get_domain("progression").duplicate()


func test_default_curve_matches_gdd_table() -> void:  # CA-02
	var p := _params()
	assert_int(XpMath.cumulative(5, p)).is_equal(40)
	assert_int(XpMath.cumulative(10, p)).is_equal(235)
	assert_int(XpMath.cumulative(15, p)).is_equal(655)
	assert_int(XpMath.cumulative(20, p)).is_equal(1300)
	assert_int(XpMath.cumulative(25, p)).is_equal(2170)
	assert_int(XpMath.cumulative(30, p)).is_equal(3265)


func test_early_levels_keep_current_game_feel() -> void:
	var p := _params()
	# Les 5 premiers niveaux ont le même coût qu'avant (4 + 2 × (niveau − 1)).
	for level in range(1, 6):
		assert_int(XpMath.cost(level, p)).is_equal(4 + 2 * (level - 1))


func test_surplus_is_kept_and_each_level_counted() -> void:  # CA-03
	var p := _params()
	var r := XpMath.add_xp(1, 0, 4 + 6 + 3, p)
	assert_int(r["level"]).is_equal(3)
	assert_int(r["xp"]).is_equal(3)
	assert_int(r["levels_gained"]).is_equal(2)


func test_no_level_beyond_max() -> void:
	var p := _params()
	var r := XpMath.add_xp(29, 0, 999999, p)
	assert_int(r["level"]).is_equal(30)
	assert_int(r["xp"]).is_equal(0)


func test_level_bonus_values() -> void:  # CA-04
	var b := XpMath.level_bonus(_params())
	assert_float(b["max_health_flat"]).is_equal(3.0)
	assert_float(b["damage_add"]).is_equal_approx(0.015, 0.000001)


## Story xp-003 / GDD XP F4 : partage par proximité.
func test_share_recipients() -> void:
	var pos := [Vector3.ZERO, Vector3(10, 5, 0), Vector3(16, 0, 0), Vector3(3, 0, 3)]
	var alive := [true, true, true, false]
	var r := XpMath.share_recipients(0, pos, alive, 15.0)
	assert_array(r).contains_exactly_in_any_order([0, 1])   # la hauteur ne compte pas ; 16 m trop loin ; mort exclu
	assert_array(XpMath.share_recipients(2, pos, alive, 15.0)).contains_exactly_in_any_order([2, 1])
