extends GdUnitTestSuite
## Rendu peint et cartes PBR (audit visuel 2026-12-03, lot 7 : « le boss a un aspect plastique ») : un matériau qui
## porte des cartes rugosité/métal cuites les garde telles quelles ; les autres restent plafonnés (rendu peint).

const PaintedLook := preload("res://src/core/painted_look.gd")


func _map() -> ImageTexture:
	return ImageTexture.create_from_image(Image.create(4, 4, false, Image.FORMAT_RGB8))


func test_material_without_maps_is_not_pbr() -> void:
	assert_bool(PaintedLook.is_pbr(StandardMaterial3D.new())).is_false()


func test_material_with_roughness_map_is_pbr() -> void:
	var mat := StandardMaterial3D.new()
	mat.roughness_texture = _map()
	assert_bool(PaintedLook.is_pbr(mat)).is_true()


func test_stylize_keeps_baked_roughness_and_metal_of_pbr_material() -> void:
	# Arrange : import glTF type (facteurs à 1, les cartes portent les valeurs)
	var mat := StandardMaterial3D.new()
	mat.roughness_texture = _map()
	mat.metallic_texture = _map()
	mat.roughness = 1.0
	mat.metallic = 1.0
	# Act
	PaintedLook.stylize_material(mat)
	# Assert : ni plafond de métal ni plancher de rugosité, reflet physique
	assert_float(mat.metallic).is_equal(1.0)
	assert_float(mat.roughness).is_equal(1.0)
	assert_float(mat.metallic_specular).is_equal_approx(PaintedLook.PBR_SPECULAR, 0.0001)


func test_stylize_still_caps_painted_material_without_maps() -> void:
	# Arrange
	var mat := StandardMaterial3D.new()
	mat.roughness = 0.2
	mat.metallic = 0.9
	# Act
	PaintedLook.stylize_material(mat)
	# Assert
	assert_float(mat.roughness).is_equal_approx(PaintedLook.ROUGHNESS_MIN, 0.0001)
	assert_float(mat.metallic).is_equal_approx(PaintedLook.METALLIC_MAX, 0.0001)
