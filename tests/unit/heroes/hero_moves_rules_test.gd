extends GdUnitTestSuite
## Règles pures des combos avancés (hero_moves.gd, 2026-11-14) : part de charge, interpolation des réglages,
## fenêtre du finisher « pause », dégâts et trajectoire du piqué, garde frontale du Mur d'acier.

const HeroMoves := preload("res://src/gameplay/player/hero_moves.gd")


func test_charge_ratio_is_negative_below_threshold_then_clamped() -> void:
	assert_float(HeroMoves.charge_ratio(10, 18, 54)).is_equal(-1.0)
	assert_float(HeroMoves.charge_ratio(18, 18, 54)).is_equal(0.0)
	assert_float(HeroMoves.charge_ratio(36, 18, 54)).is_equal_approx(0.5, 0.0001)
	assert_float(HeroMoves.charge_ratio(90, 18, 54)).is_equal(1.0)


func test_scaled_interpolates_pairs_and_keeps_single_values() -> void:
	assert_float(HeroMoves.scaled([22.0, 48.0], 0.5)).is_equal_approx(35.0, 0.0001)
	assert_float(HeroMoves.scaled([22.0, 48.0], 2.0)).is_equal_approx(48.0, 0.0001)
	assert_float(HeroMoves.scaled(10.0, 0.7)).is_equal(10.0)


func test_pause_click_window_includes_its_bounds() -> void:
	assert_bool(HeroMoves.is_pause_click(11, 12, 40)).is_false()
	assert_bool(HeroMoves.is_pause_click(12, 12, 40)).is_true()
	assert_bool(HeroMoves.is_pause_click(40, 12, 40)).is_true()
	assert_bool(HeroMoves.is_pause_click(41, 12, 40)).is_false()


func test_dive_damage_grows_with_each_successful_bounce() -> void:
	assert_float(HeroMoves.dive_damage(18.0, 4.0, 0)).is_equal(18.0)
	assert_float(HeroMoves.dive_damage(18.0, 4.0, 2)).is_equal(26.0)


func test_dive_velocity_goes_forward_and_down_at_given_speeds() -> void:
	var v := HeroMoves.dive_velocity(Vector3(0.0, 0.4, -2.0), 15.0, 15.0)
	assert_vector(v).is_equal_approx(Vector3(0.0, -15.0, -15.0), Vector3(0.001, 0.001, 0.001))


func test_front_block_reduces_only_hits_from_the_front() -> void:
	var facing := Vector3.FORWARD
	assert_float(HeroMoves.front_block_multiplier(Vector3.ZERO, facing, Vector3(0, 0, -3), 70.0, 0.6)).is_equal_approx(0.4, 0.0001)
	assert_float(HeroMoves.front_block_multiplier(Vector3.ZERO, facing, Vector3(2, 0, -2), 70.0, 0.6)).is_equal_approx(0.4, 0.0001)
	assert_float(HeroMoves.front_block_multiplier(Vector3.ZERO, facing, Vector3(3, 0, 0), 70.0, 0.6)).is_equal(1.0)
	assert_float(HeroMoves.front_block_multiplier(Vector3.ZERO, facing, Vector3(0, 0, 3), 70.0, 0.6)).is_equal(1.0)
