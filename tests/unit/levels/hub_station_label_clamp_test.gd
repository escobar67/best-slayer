extends GdUnitTestSuite
## Audit point 61 : calcul pur du bornage du nom d'une station du hub (hub_station.gd > clamp_label_center).

const Station := preload("res://src/levels/hub/hub_station.gd")
const VIEW := Rect2(Vector2.ZERO, Vector2(1280, 720))
const MARGIN := 24.0


## Calcul pur : un rectangle qui déborde à droite / en haut est ramené à la marge, un rectangle intérieur ne bouge pas.
func test_clamp_moves_overflowing_rect_inside_with_margin() -> void:
	var half := Vector2(150, 20)
	var right: Vector2 = Station.clamp_label_center(Vector2(1250, 360), half, VIEW, MARGIN)
	assert_vector(right).is_equal(Vector2(1280 - 150 - MARGIN, 360))
	var top_left: Vector2 = Station.clamp_label_center(Vector2(10, 5), half, VIEW, MARGIN)
	assert_vector(top_left).is_equal(Vector2(150 + MARGIN, 20 + MARGIN))
	var inside := Vector2(640, 300)
	assert_vector(Station.clamp_label_center(inside, half, VIEW, MARGIN)).is_equal(inside)


## Plus large que la zone utile : centré sur cet axe plutôt que coupé d'un seul côté.
func test_clamp_centers_rect_wider_than_view() -> void:
	var c: Vector2 = Station.clamp_label_center(Vector2(100, 360), Vector2(700, 20), VIEW, MARGIN)
	assert_float(c.x).is_equal(640.0)
