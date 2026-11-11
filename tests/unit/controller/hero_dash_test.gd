# Story controleur-du-heros/002 : dash en ticks (GDD Contrôleur F4, CA-04, CA-05)
extends GdUnitTestSuite

const HeroDash := preload("res://src/gameplay/player/hero_dash.gd")
const GameData := preload("res://src/core/game_data.gd")


func _dash() -> RefCounted:
	var d := HeroDash.new()
	d.configure(GameData.get_domain("hero_controller").get("dash", {}), 0.7)
	return d


## Compte les ticks passés à vitesse de dash : tick de départ + ticks suivants tant que le dash dure.
func _count_dash_ticks(d: RefCounted) -> int:
	var n := 1  # le tick de départ
	while true:
		if d.tick():
			break
		n += 1
		if n > 100:
			break
	return n


func test_default_dash_lasts_nine_ticks_at_24() -> void:  # CA-04
	var d := _dash()
	assert_bool(d.try_start(Vector3(1, 0, 0), true, false, 1.0)).is_true()
	assert_float(d.dash_velocity().length()).is_equal_approx(24.0, 0.0001)
	assert_int(_count_dash_ticks(d)).is_equal(9)
	assert_float(d.distance()).is_equal_approx(3.6, 0.001)


func test_dash_is_invulnerable_window_for_whole_duration() -> void:  # CA-04 : is_dashing exposé au Combat
	var d := _dash()
	d.try_start(Vector3.FORWARD, true, false, 1.0)
	for i in 8:
		assert_bool(d.is_dashing()).is_true()
		d.tick()
	assert_bool(d.is_dashing()).is_true()
	d.tick()
	assert_bool(d.is_dashing()).is_false()


func test_cooldown_starts_at_dash_start() -> void:  # CA-04
	var d := _dash()
	d.try_start(Vector3.FORWARD, true, false, 1.0)
	assert_int(d.cooldown_ticks_left).is_equal(42)  # 0,7 s
	for i in 9:
		d.tick()
	assert_int(d.cooldown_ticks_left).is_equal(33)
	assert_bool(d.can_start(true, false)).is_false()
	for i in 33:
		d.tick()
	assert_bool(d.can_start(true, false)).is_true()


func test_cooldown_mult_has_floor() -> void:  # F4 : max(mult, 0,3)
	var d := _dash()
	assert_int(d.cooldown_ticks_for(0.1)).is_equal(d.cooldown_ticks_for(0.3))
	assert_int(d.cooldown_ticks_for(0.3)).is_equal(13)  # 0,21 s → 12,6 → 13 ticks


func test_second_air_dash_refused_until_landing() -> void:  # CA-05
	var d := _dash()
	assert_bool(d.try_start(Vector3.FORWARD, false, false, 0.0)).is_true()
	while d.is_dashing() or d.cooldown_ticks_left > 0:
		d.tick()
	assert_bool(d.can_start(false, false)).is_false()
	assert_bool(d.try_start(Vector3.FORWARD, false, false, 0.0)).is_false()
	d.on_floor_contact()
	assert_bool(d.try_start(Vector3.FORWARD, false, false, 0.0)).is_true()


func test_ground_dash_does_not_spend_air_dash() -> void:  # dash depuis le sol puis sortie d'un rebord
	var d := _dash()
	d.try_start(Vector3.FORWARD, true, false, 0.0)
	while d.is_dashing() or d.cooldown_ticks_left > 0:
		d.tick()
	assert_bool(d.can_start(false, false)).is_true()


func test_stagger_blocks_dash() -> void:
	var d := _dash()
	assert_bool(d.try_start(Vector3.FORWARD, true, true, 1.0)).is_false()


func test_direction_is_flat_and_normalized() -> void:
	var d := _dash()
	d.try_start(Vector3(3, 5, 4), true, false, 1.0)
	assert_vector(d.direction).is_equal_approx(Vector3(0.6, 0, 0.8), Vector3(0.0001, 0.0001, 0.0001))


func test_rescale_cooldown_keeps_proportion() -> void:  # edge case : recharge modifiée en cours
	var d := _dash()
	d.try_start(Vector3.FORWARD, true, false, 1.0)  # 42 ticks
	for i in 21:
		d.tick()
	d.rescale_cooldown(0.5)  # nouveau total 21
	assert_int(d.cooldown_ticks_left).is_equal(11)  # 21 × 21 / 42 = 10,5 → 11
	assert_float(d.cooldown_ratio()).is_between(0.0, 1.0)


func test_reduce_cooldown_never_negative() -> void:
	var d := _dash()
	d.try_start(Vector3.FORWARD, true, false, 1.0)
	d.reduce_cooldown(5.0)
	assert_int(d.cooldown_ticks_left).is_equal(0)
