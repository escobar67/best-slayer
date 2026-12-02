extends GdUnitTestSuite
## Flèches des portes de vague (R9b, 2026-12-02) : placement « radar » hors des bandes du HUD. Régression vue sur la
## capture du 2026-12-02 : une porte pile derrière le héros donnait une flèche de bord d'écran SOUS la barre de vie.

const HudGates := preload("res://src/ui/hud_gates.gd")

const SIZE := Vector2(1280, 720)


## Caméra à l'origine qui regarde -Z, inclinée vers le bas comme la caméra de jeu.
func _cam() -> Transform3D:
	return Transform3D(Basis(Vector3.RIGHT, deg_to_rad(-20.0)), Vector3(0, 3, 0))


## Pile derrière : coin bas droit, au-dessus de la barre de vie, loin des icônes de compétences du centre.
func test_gate_straight_behind_goes_to_a_bottom_corner_above_the_health_bar() -> void:
	var e := HudGates.radar_arrow(_cam(), Vector3(0, 0, 24), SIZE)
	var pos: Vector2 = e["pos"]
	assert_float(pos.x).is_equal_approx(SIZE.x - HudGates.MARGIN, 0.5)
	assert_float(pos.y).is_equal_approx(SIZE.y - HudGates.BOTTOM_BAND, 0.5)
	assert_float(float(e["angle"])).is_equal_approx(PI / 2.0, 0.01)


## Derrière, un peu à gauche : coin bas gauche (le demi-tour le plus court).
func test_gate_behind_on_the_left_goes_to_the_bottom_left_corner() -> void:
	var e := HudGates.radar_arrow(_cam(), Vector3(-6, 0, 24), SIZE)
	assert_float((e["pos"] as Vector2).x).is_equal_approx(HudGates.MARGIN, 0.5)


func test_gate_on_the_right_points_right_on_the_right_edge() -> void:
	var e := HudGates.radar_arrow(_cam(), Vector3(24, 0, 0), SIZE)
	var pos: Vector2 = e["pos"]
	assert_float(pos.x).is_greater(SIZE.x * 0.85)
	assert_float(absf(float(e["angle"]))).is_less(0.01)


func test_arrows_never_enter_the_top_band() -> void:
	var e := HudGates.radar_arrow(_cam(), Vector3(0, 0, -30), SIZE)
	assert_float((e["pos"] as Vector2).y).is_greater_equal(HudGates.TOP_BAND)
