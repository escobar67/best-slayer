extends GdUnitTestSuite
## Chute de la presse du Contremaître (audit des ondes 2026-12-13, P1-15) : montée, sommet tenu, chute qui accélère,
## arrivée au-dessus de la zone avant la chute. Même durée de vol (l'instant d'impact ne change pas).

const Contremaitre := preload("res://src/gameplay/bosses/contremaitre.gd")
const HEIGHT := 7.0


func test_leap_starts_and_ends_on_the_ground_and_holds_the_apex() -> void:
	assert_float(Contremaitre.leap_height(0.0, HEIGHT)).is_equal_approx(0.0, 0.001)
	assert_float(Contremaitre.leap_height(1.0, HEIGHT)).is_equal_approx(0.0, 0.001)
	assert_float(Contremaitre.leap_height(0.45, HEIGHT)).is_equal_approx(HEIGHT, 0.001)
	assert_float(Contremaitre.leap_height(0.55, HEIGHT)).is_equal_approx(HEIGHT, 0.001)


func test_fall_speeds_up_until_contact() -> void:
	var dk := 0.02
	var early := Contremaitre.leap_height(0.62, HEIGHT) - Contremaitre.leap_height(0.62 + dk, HEIGHT)
	var late := Contremaitre.leap_height(1.0 - dk, HEIGHT) - Contremaitre.leap_height(1.0, HEIGHT)
	assert_float(late).is_greater(early * 4.0)


func test_boss_is_above_the_zone_before_falling() -> void:
	assert_float(Contremaitre.leap_glide(0.0)).is_equal_approx(0.0, 0.001)
	assert_float(Contremaitre.leap_glide(0.5)).is_equal_approx(1.0, 0.001)
	assert_float(Contremaitre.leap_glide(0.8)).is_equal_approx(1.0, 0.001)
