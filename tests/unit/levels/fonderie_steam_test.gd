extends GdUnitTestSuite
## Vapeur de la Fonderie (rendu AAA du 2026-12-06, écart 2) : des volutes douces au lieu de boules rondes et nettes.

const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")


func test_wisp_fades_to_nothing_at_the_border_and_is_dense_in_the_middle() -> void:
	var img := FonderieDecor.steam_wisp_image(64)
	for p: Vector2i in [Vector2i(0, 0), Vector2i(63, 0), Vector2i(0, 63), Vector2i(63, 63), Vector2i(0, 32), Vector2i(32, 0)]:
		assert_float(img.get_pixelv(p).a).is_less(0.02)   # aucun bord visible : pas de disque découpé
	assert_float(img.get_pixel(32, 32).a).is_greater(0.3)


func test_wisp_is_irregular_not_a_plain_radial_disc() -> void:
	var img := FonderieDecor.steam_wisp_image(64)
	# Sur un même cercle autour du centre, un disque radial donnerait partout la même opacité ; la volute non.
	var lo := 1.0
	var hi := 0.0
	for k in 24:
		var ang := TAU * k / 24.0
		var a := img.get_pixel(int(32 + cos(ang) * 14.0), int(32 + sin(ang) * 14.0)).a
		lo = minf(lo, a)
		hi = maxf(hi, a)
	assert_float(hi - lo).is_greater(0.08)


func test_wisp_is_the_same_every_match() -> void:
	var a := FonderieDecor.steam_wisp_image(32)
	var b := FonderieDecor.steam_wisp_image(32)
	assert_bool(a.get_data() == b.get_data()).is_true()   # graine fixe : rendu déterministe


func test_steam_is_lit_by_the_scene() -> void:
	# Arrange / Act : vapeur non éclairée = volutes gris clair dans le noir (« coton », 2026-12-18)
	var m := FonderieDecor._steam_material()
	# Assert
	assert_int(m.shading_mode).is_not_equal(BaseMaterial3D.SHADING_MODE_UNSHADED)
	assert_int(m.transparency).is_equal(BaseMaterial3D.TRANSPARENCY_ALPHA)
