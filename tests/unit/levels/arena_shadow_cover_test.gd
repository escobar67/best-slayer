extends GdUnitTestSuite
## Ombre réaliste de la lune ou du soleil (Juan David, 2026-12-14 : « comme dans la vraie vie », « par ciel nuageux
## légèrement diffuse ») : `ArenaLook.moon_shadow_for_cover` règle pénombre, flou et opacité selon la couverture.

const ArenaLook := preload("res://src/levels/arena/arena_look.gd")


func test_clear_sky_gives_a_tight_dense_shadow() -> void:
	# Act
	var s := ArenaLook.moon_shadow_for_cover(0.0)
	# Assert : astre réel de 0,5°, ombre dense
	assert_float(float(s["moon_soft_deg"])).is_equal_approx(0.5, 0.001)
	assert_float(float(s["moon_shadow_opacity"])).is_greater(0.9)


func test_overcast_sky_widens_the_penumbra_and_lightens_the_shadow() -> void:
	# Arrange
	var clear := ArenaLook.moon_shadow_for_cover(0.3)
	# Act
	var cloudy := ArenaLook.moon_shadow_for_cover(0.8)
	# Assert : plus diffuse, mais jamais au point de disparaître
	assert_float(float(cloudy["moon_soft_deg"])).is_greater(float(clear["moon_soft_deg"]))
	assert_float(float(cloudy["moon_soft_deg"])).is_less_equal(2.0)
	assert_float(float(cloudy["moon_shadow_opacity"])).is_less(float(clear["moon_shadow_opacity"]))
	assert_float(float(cloudy["moon_shadow_opacity"])).is_greater_equal(0.7)


func test_cover_outside_zero_one_is_clamped() -> void:
	# Act / Assert
	assert_float(float(ArenaLook.moon_shadow_for_cover(-2.0)["moon_soft_deg"])).is_equal_approx(0.5, 0.001)
	assert_float(float(ArenaLook.moon_shadow_for_cover(5.0)["moon_soft_deg"])).is_equal_approx(2.0, 0.001)
