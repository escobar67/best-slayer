extends GdUnitTestSuite
## Lisibilité du dash (feuille de route M1, 2026-12-02) : une image rémanente proche du héros s'efface pour ne pas
## le recouvrir (mesure avant : 77 % du Fantassin couvert pendant son dash).

const DashTrail := preload("res://src/vfx/dash_trail.gd")


func test_ghost_on_the_hero_is_invisible() -> void:
	assert_float(DashTrail.near_fade(Vector3(0.3, 1.0, 0.0), Vector3.ZERO, 0.6, 1.4)).is_equal(0.0)


func test_ghost_far_behind_keeps_full_opacity() -> void:
	assert_float(DashTrail.near_fade(Vector3(0.0, 0.0, 2.0), Vector3.ZERO, 0.6, 1.4)).is_equal(1.0)


func test_ghost_between_fades_partly_and_ignores_height() -> void:
	# Arrange : 1 m au sol, 3 m de hauteur d'écart (la hauteur ne compte pas)
	var f := DashTrail.near_fade(Vector3(1.0, 3.0, 0.0), Vector3.ZERO, 0.6, 1.4)
	# Assert
	assert_float(f).is_between(0.2, 0.8)
