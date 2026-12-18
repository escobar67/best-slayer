extends GdUnitTestSuite
## Travées des remparts de La Fonderie : la clé des ogives reste sous le haut du mur, quelle que soit la taille de la cour
## (2026-12-18 : à 80 m et 6 travées, les ogives dépassaient le mur et dessinaient des triangles clairs sur le ciel).

const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")


func _arch_top(half: float) -> float:
	var nb := FonderieDecor.bay_count(half, 6)
	var span := half * 2.0 / nb - FonderieDecor.PIER
	return FonderieDecor.SPRING + span * sqrt(0.85 * 0.85 - 0.35 * 0.35)


func test_the_fonderie_keeps_its_six_bays() -> void:
	assert_int(FonderieDecor.bay_count(24.0, 6)).is_equal(6)


func test_arches_stay_under_the_wall_top_on_a_wide_courtyard() -> void:
	# Arrange / Act / Assert : cour de la Fonderie (48 m) et du Débordement (80 m)
	for half: float in [24.0, 40.0, 60.0]:
		assert_float(_arch_top(half)).override_failure_message("half %s" % half) \
			.is_less_equal(FonderieDecor.WALL_TOP - 1.0)
