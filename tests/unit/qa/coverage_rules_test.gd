extends GdUnitTestSuite
## Mesure de couverture des héros (feuille de route M1, critère des 50 %) : la silhouette se trouve en comparant des
## rendus, jamais à une couleur fixe (audit extérieur du 2026-12-08 : 0 px pour les 4 héros, masque devenu rose).

const Rules := preload("res://tools/qa/coverage_rules.gd")
const TOL := 0.3


func _image(fill: Color) -> Image:
	var img := Image.create(4, 4, false, Image.FORMAT_RGBA8)
	img.fill(fill)
	return img


## Le masque sort rose de l'étalonnage : 4 pixels de héros sur un fond gris, 1 couvert par un effet bleu.
func test_pink_mask_after_tonemap_still_gives_a_silhouette_and_its_coverage() -> void:
	# Arrange
	var ground := Color(0.3, 0.32, 0.35)
	var pink := Color(0.9, 0.5, 0.85)
	var h0 := _image(ground)
	var m0 := _image(ground)
	for p in [Vector2i(1, 1), Vector2i(2, 1), Vector2i(1, 2), Vector2i(2, 2)]:
		m0.set_pixelv(p, pink)
	var m1 := m0.duplicate() as Image
	m1.set_pixel(1, 1, Color(0.2, 0.8, 1.0))
	# Act
	var r := Rules.coverage(h0, m0, m1, TOL)
	# Assert
	assert_int(int(r["silhouette"])).is_equal(4)
	assert_int(int(r["covered"])).is_equal(1)
	assert_float(float(r["ratio"])).is_equal_approx(0.25, 0.0001)


## Le grain de film bouge un peu d'un rendu à l'autre : ni silhouette ni couverture fantôme.
func test_film_grain_between_renders_is_neither_silhouette_nor_coverage() -> void:
	# Arrange
	var h0 := _image(Color(0.30, 0.32, 0.35))
	var m0 := _image(Color(0.33, 0.30, 0.37))
	var m1 := _image(Color(0.31, 0.34, 0.33))
	# Act
	var r := Rules.coverage(h0, m0, m1, TOL)
	# Assert
	assert_int(int(r["silhouette"])).is_equal(0)
	assert_float(float(r["ratio"])).is_equal(0.0)


func test_view_marks_free_silhouette_cyan_and_covered_part_magenta() -> void:
	# Arrange
	var h0 := _image(Color.BLACK)
	var m0 := _image(Color.BLACK)
	m0.set_pixel(0, 0, Color.WHITE)
	m0.set_pixel(3, 3, Color.WHITE)
	var m1 := m0.duplicate() as Image
	m1.set_pixel(3, 3, Color.RED)
	var view := _image(Color.BLACK)
	# Act
	Rules.coverage(h0, m0, m1, TOL, 1, view)
	# Assert
	assert_float(view.get_pixel(0, 0).g).is_greater(0.9)
	assert_float(view.get_pixel(3, 3).r).is_greater(0.9)
	assert_float(view.get_pixel(3, 3).g).is_less(0.2)


## Le tremblement de l'anticrénelage hors du cadre du héros n'entre ni dans la silhouette ni dans la couverture.
func test_differences_outside_the_hero_region_are_ignored() -> void:
	# Arrange
	var h0 := _image(Color.BLACK)
	var m0 := _image(Color.BLACK)
	m0.set_pixel(0, 0, Color.WHITE)   # héros, dans la zone
	m0.set_pixel(3, 3, Color.WHITE)   # contour qui tremble, hors zone
	var m1 := m0.duplicate() as Image
	m1.set_pixel(3, 3, Color.RED)
	# Act
	var r := Rules.coverage(h0, m0, m1, TOL, 1, null, Rect2i(0, 0, 2, 2))
	# Assert
	assert_int(int(r["silhouette"])).is_equal(1)
	assert_int(int(r["covered"])).is_equal(0)


## Un ennemi dont le shader bouge au TIME change entre deux rendus en pause : hors de la silhouette sans ennemis, il ne
## compte pas comme héros.
func test_enemy_animated_between_renders_is_kept_out_of_the_silhouette() -> void:
	# Arrange
	var h0 := _image(Color.BLACK)
	var m0 := _image(Color.BLACK)
	m0.set_pixel(0, 0, Color.WHITE)            # héros
	m0.set_pixel(2, 2, Color(0.9, 0.4, 0.1))   # ennemi qui pulse
	var hf := _image(Color.BLACK)
	var mf := _image(Color.BLACK)
	mf.set_pixel(0, 0, Color.WHITE)
	# Act
	var r := Rules.coverage(h0, m0, m0, TOL, 1, null, Rect2i(), hf, mf)
	# Assert
	assert_int(int(r["silhouette"])).is_equal(1)


## Héros derrière un ennemi translucide dont le fondu bouge entre deux rendus : ces pixels ne sont ni silhouette ni
## couverture (audit AAA constat 16 : 50 à 62 % d'un passage à l'autre, Label3D seul 71 à 78 %).
func test_pixels_that_move_between_two_identical_renders_are_not_counted() -> void:
	# Arrange
	var h0 := _image(Color.BLACK)
	var m0 := _image(Color.BLACK)
	for p in [Vector2i(0, 0), Vector2i(1, 0), Vector2i(2, 0), Vector2i(3, 0)]:
		m0.set_pixelv(p, Color.WHITE)
	var m0b := m0.duplicate() as Image
	m0b.set_pixel(1, 0, Color(0.2, 0.2, 0.2))
	m0b.set_pixel(2, 0, Color(0.2, 0.2, 0.2))
	var m1 := m0.duplicate() as Image
	m1.set_pixel(1, 0, Color(0.5, 0.0, 0.0))
	m1.set_pixel(3, 0, Color(0.5, 0.0, 0.0))
	# Act
	var r := Rules.coverage(h0, m0, m1, TOL, 1, null, Rect2i(), null, null, m0b)
	# Assert
	assert_int(int(r["unstable"])).is_equal(2)
	assert_int(int(r["silhouette"])).is_equal(2)
	assert_int(int(r["covered"])).is_equal(1)


## Un effet qui change l'image avec les ennemis mais pas sans eux n'est pas peint sur le héros : il éclaire ou teinte un
## ennemi translucide devant lui.
func test_effect_seen_only_through_an_enemy_is_not_hero_coverage() -> void:
	# Arrange
	var h0 := _image(Color.BLACK)
	var m0 := _image(Color.BLACK)
	m0.set_pixel(0, 0, Color.WHITE)
	m0.set_pixel(1, 0, Color.WHITE)
	var m1 := m0.duplicate() as Image
	m1.set_pixel(0, 0, Color(0.0, 0.6, 0.0))
	m1.set_pixel(1, 0, Color(0.0, 0.6, 0.0))
	var mf := _image(Color.WHITE)
	var mf1 := mf.duplicate() as Image
	mf1.set_pixel(1, 0, Color(0.0, 0.6, 0.0))
	# Act
	var r := Rules.coverage(h0, m0, m1, TOL, 1, null, Rect2i(), null, null, null, mf1)
	var r2 := Rules.coverage(h0, m0, m1, TOL, 1, null, Rect2i(), null, mf, null, mf1)
	# Assert
	assert_int(int(r["covered"])).is_equal(2)
	assert_int(int(r2["silhouette"])).is_equal(2)
	assert_int(int(r2["covered"])).is_equal(1)
