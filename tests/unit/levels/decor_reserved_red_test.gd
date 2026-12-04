extends GdUnitTestSuite
## Audit du 2026-12-04, point 26 : les tentures de la Cour (rouge sombre saturé) concurrençaient les télégraphes rouges
## (bible artistique : rouge = danger corps à corps, couleur réservée ; décor désaturé). Leur teinte vient des données
## (`arena_layout.json > decor_colors > cloth`) et reste sous un plafond de saturation.

const ArenaMaterials := preload("res://src/levels/arena/arena_materials.gd")
const GameData := preload("res://src/core/game_data.gd")

## Plafond de saturation (HSV) d'une grande surface de décor dans les teintes rouges
const MAX_DECOR_SAT := 0.4


func before() -> void:
	GameData.load_all()


func test_cour_cloth_comes_from_data_and_is_desaturated() -> void:
	# Arrange
	var colors := GameData.get_domain("arena_layout").get("decor_colors", {}) as Dictionary
	# Act
	var cloth: Color = ArenaMaterials.new().cloth.get_shader_parameter("albedo")
	# Assert
	assert_bool(colors.has("cloth")).is_true()
	assert_bool(cloth.is_equal_approx(Color(str(colors.get("cloth", "#000000"))))).is_true()
	assert_float(cloth.s).override_failure_message("saturation des tentures %.2f" % cloth.s).is_less_equal(MAX_DECOR_SAT)
