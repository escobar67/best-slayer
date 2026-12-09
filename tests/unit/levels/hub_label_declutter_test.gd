extends GdUnitTestSuite
## Audit AAA 2026-12-09 constat 18 : le texte du mannequin ne doit plus écrire par-dessus le nom d'une station
## (hub_station.gd > lift_to_clear, calcul pur).

const Station := preload("res://src/levels/hub/hub_station.gd")
const GAP := 10.0


## Rectangle qui chevauche un nom de station : monté juste au-dessus, avec l'écart demandé.
func test_overlapping_rect_is_lifted_above_station_name() -> void:
	var dummy := Rect2(300, 300, 140, 60)        # bas à y = 360
	var station := Rect2(280, 330, 160, 20)       # haut à y = 330
	var lift: float = Station.lift_to_clear(dummy, [station], GAP)
	assert_float(lift).is_equal(360.0 - 330.0 + GAP)
	var moved := Rect2(dummy.position - Vector2(0, lift), dummy.size)
	assert_bool(moved.intersects(station)).is_false()


## Pas de chevauchement, ou nom masqué (rectangle vide) : rien ne bouge.
func test_no_overlap_or_hidden_name_means_no_lift() -> void:
	var dummy := Rect2(300, 300, 140, 60)
	assert_float(Station.lift_to_clear(dummy, [Rect2(900, 300, 160, 20)], GAP)).is_equal(0.0)
	assert_float(Station.lift_to_clear(dummy, [Rect2()], GAP)).is_equal(0.0)


## Deux noms empilés : le rectangle passe au-dessus des deux, sans en toucher aucun.
func test_lifts_past_stacked_station_names() -> void:
	var dummy := Rect2(300, 300, 140, 60)
	var low := Rect2(280, 340, 160, 20)
	var high := Rect2(280, 270, 160, 20)          # touché seulement après la première montée
	var lift: float = Station.lift_to_clear(dummy, [high, low], GAP)
	var moved := Rect2(dummy.position - Vector2(0, lift), dummy.size)
	assert_bool(moved.intersects(low)).is_false()
	assert_bool(moved.intersects(high)).is_false()
	assert_float(moved.end.y).is_less_equal(high.position.y - GAP + 0.001)
