extends GdUnitTestSuite
## Contour à la couleur du joueur (`src/core/player_outline.gd`, GDD Multijoueur PVE L5, CA-14) : contour par stencil
## posé sur les matériaux donnés, retiré à épaisseur 0 ; les autres matériaux sont ignorés.

const PlayerOutline := preload("res://src/core/player_outline.gd")


func test_apply_sets_a_stencil_outline_of_the_given_colour_and_thickness() -> void:
	# Arrange
	var a := StandardMaterial3D.new()
	var b := StandardMaterial3D.new()
	var mint := Color("#9fd8bf")
	# Act
	var n := PlayerOutline.apply([a, b], mint, 0.03)
	# Assert
	assert_int(n).is_equal(2)
	for m: StandardMaterial3D in [a, b]:
		assert_int(m.stencil_mode).is_equal(BaseMaterial3D.STENCIL_MODE_OUTLINE)
		assert_object(m.stencil_color).is_equal(mint)
		assert_float(m.stencil_outline_thickness).is_equal_approx(0.03, 0.0001)


func test_zero_thickness_removes_the_outline() -> void:
	var a := StandardMaterial3D.new()
	PlayerOutline.apply([a], Color.WHITE, 0.03)
	PlayerOutline.apply([a], Color.WHITE, 0.0)
	assert_int(a.stencil_mode).is_equal(BaseMaterial3D.STENCIL_MODE_DISABLED)


func test_non_base_materials_are_ignored() -> void:
	var shader := ShaderMaterial.new()
	assert_int(PlayerOutline.apply([shader, null, "x"], Color.WHITE, 0.03)).is_equal(0)
