# Stories 3-1 et 3-2 : calculs du contrôleur (CA-01 à CA-06 du GDD Contrôleur du héros)
extends GdUnitTestSuite

const HeroMovement := preload("res://src/gameplay/player/hero_movement.gd")
const PlayerScript := preload("res://src/gameplay/player/player.gd")


func test_input_is_rotated_by_camera_yaw() -> void:  # CA-01
	var d := HeroMovement.camera_relative_direction(Vector2(1, 0), deg_to_rad(90.0))
	assert_vector(d).is_equal_approx(Vector3(0, 0, -1), Vector3(0.0001, 0.0001, 0.0001))


func test_no_rotation_keeps_input() -> void:
	var d := HeroMovement.camera_relative_direction(Vector2(0, -1), 0.0)
	assert_vector(d).is_equal_approx(Vector3(0, 0, -1), Vector3(0.0001, 0.0001, 0.0001))


func test_speed_mult_is_clamped() -> void:  # CA-02
	assert_float(HeroMovement.clamp_speed_mult(0.1)).is_equal(0.5)
	assert_float(HeroMovement.clamp_speed_mult(9.0)).is_equal(2.5)
	assert_float(HeroMovement.clamp_speed_mult(1.3)).is_equal(1.3)


func test_jump_height_and_air_time_match_gdd() -> void:  # CA-03
	var g := 9.8 * 2.2
	assert_float(HeroMovement.jump_height(8.0, g)).is_equal_approx(1.48, 0.01)
	assert_float(HeroMovement.air_time(8.0, g)).is_equal_approx(0.74, 0.01)


func test_current_player_tuning_reproduces_gdd_jump() -> void:  # CA-03, valeurs réelles du héros
	var p = PlayerScript.new()
	var g: float = ProjectSettings.get_setting("physics/3d/default_gravity") * p.gravity_multiplier
	assert_float(HeroMovement.jump_height(p.jump_velocity, g)).is_equal_approx(1.48, 0.05)
	p.free()


func test_dash_nine_ticks_is_a_short_dash() -> void:  # CA-04
	var seconds := HeroMovement.ticks_to_seconds(9)
	assert_float(seconds).is_equal_approx(0.15, 0.0001)
	assert_float(HeroMovement.dash_distance(24.0, seconds)).is_equal_approx(3.6, 0.01)


func test_coyote_window() -> void:  # CA-06
	assert_bool(HeroMovement.coyote_allows_jump(0.05)).is_true()
	assert_bool(HeroMovement.coyote_allows_jump(0.10)).is_true()
	assert_bool(HeroMovement.coyote_allows_jump(0.11)).is_false()
	assert_bool(HeroMovement.coyote_allows_jump(-1.0)).is_false()
