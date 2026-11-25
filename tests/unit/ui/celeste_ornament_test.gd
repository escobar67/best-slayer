extends GdUnitTestSuite
## Géométrie pure des ornements Céleste (étoiles, courbes, capsules, lentille) et fabrique des plaques du HUD.
## Le dessin lui-même n'est pas testé (rendu : captures dans production/qa/evidence/aaa-*).

const Orn := preload("res://src/ui/celeste_ornament.gd")
const Plate := preload("res://src/ui/celeste_plate.gd")


func test_bezier_goes_from_start_to_end() -> void:
	var a := Vector2(0, 0)
	var b := Vector2(100, 0)
	var pts := Orn.bezier(a, Vector2(50, 40), b, 8)
	assert_int(pts.size()).is_equal(9)
	assert_vector(pts[0]).is_equal_approx(a, Vector2(0.001, 0.001))
	assert_vector(pts[pts.size() - 1]).is_equal_approx(b, Vector2(0.001, 0.001))


func test_cubic_goes_from_start_to_end() -> void:
	var pts := Orn.cubic(Vector2.ZERO, Vector2(10, 30), Vector2(60, 30), Vector2(80, 0), 10)
	assert_vector(pts[0]).is_equal_approx(Vector2.ZERO, Vector2(0.001, 0.001))
	assert_vector(pts[pts.size() - 1]).is_equal_approx(Vector2(80, 0), Vector2(0.001, 0.001))


func test_curves_are_deterministic() -> void:
	var one := Orn.bezier(Vector2(1, 2), Vector2(30, 50), Vector2(90, 4))
	var two := Orn.bezier(Vector2(1, 2), Vector2(30, 50), Vector2(90, 4))
	assert_array(one).is_equal(two)


func test_lens_outline_stays_inside_rect() -> void:
	var rect := Rect2(10, 20, 300, 60)
	for p in Orn.lens_outline(rect):
		assert_bool(rect.grow(0.5).has_point(p)).is_true()


func test_capsule_stays_inside_rect() -> void:
	var rect := Rect2(0, 0, 200, 30)
	for p in Orn.capsule(rect):
		assert_bool(rect.grow(0.5).has_point(p)).is_true()


func test_plate_make_sets_variant_and_margins() -> void:
	var plate: StyleBox = Plate.make(Plate.Variant.RIGHT, 26, 8)
	assert_object(plate).is_not_null()
	assert_int(int(plate.get("variant"))).is_equal(Plate.Variant.RIGHT)
	assert_float(plate.get_margin(SIDE_LEFT)).is_equal(26.0)
	assert_float(plate.get_margin(SIDE_TOP)).is_equal(8.0)


func test_every_plate_variant_can_be_built() -> void:
	for v in Plate.Variant.values():
		assert_object(Plate.make(v)).is_not_null()
