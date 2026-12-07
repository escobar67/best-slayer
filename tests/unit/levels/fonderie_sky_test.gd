extends GdUnitTestSuite
## Ciel couvert nuageux de La Fonderie (rendu AAA du 2026-12-07) : `arena_fonderie.json > sky` remplace le dégradé uni.

const GameData := preload("res://src/core/game_data.gd")
const FonderieLook := preload("res://src/levels/fonderie/fonderie_look.gd")


func before_test() -> void:
	GameData.load_all()


func test_overcast_environment_uses_the_cloud_sky() -> void:
	# Arrange / Act
	var env := FonderieLook.overcast_environment()
	# Assert
	var mat := env.sky.sky_material as ShaderMaterial
	assert_object(mat).is_not_null()
	assert_str(mat.shader.resource_path).is_equal("res://assets/shaders/fonderie_ciel.gdshader")
	assert_int(env.sky.process_mode).is_equal(Sky.PROCESS_MODE_QUALITY)


func test_cloud_sky_takes_the_data_and_the_painted_sun() -> void:
	# Arrange
	var cfg: Dictionary = GameData.get_domain("arena_fonderie")["sky"]
	# Act
	var mat := FonderieLook.cloud_sky_material()
	# Assert : couverture des données, soleil au-dessus de l'horizon (vient de lighting_peint)
	assert_float(float(mat.get_shader_parameter("cover"))).is_equal_approx(float(cfg["cover"]), 0.001)
	assert_float((mat.get_shader_parameter("sun_dir") as Vector3).y).is_greater(0.2)
	assert_object(mat.get_shader_parameter("horizon")).is_equal(Color(str(cfg["horizon"])))


func test_sky_stays_desaturated() -> void:
	# Arrange / Act / Assert : bible d'art §4, aucune couleur réservée dans le décor
	for k: String in ["zenith", "horizon", "cloud_lit", "cloud_dark", "ground", "sun_glow"]:
		assert_float(Color(str(GameData.get_domain("arena_fonderie")["sky"][k])).s).is_less(0.3)
