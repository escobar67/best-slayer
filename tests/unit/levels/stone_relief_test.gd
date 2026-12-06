extends GdUnitTestSuite
## Relief de la pierre de la Fonderie (rendu AAA du 2026-12-06) : `StoneRelief.apply` pose les réglages
## `relief_*` lus dans `arena_fonderie.json > relief` ; sans bloc, le matériau reste plat (défauts neutres du shader).

const StoneRelief := preload("res://src/levels/arena/stone_relief.gd")
const GameData := preload("res://src/core/game_data.gd")
const FLOOR := preload("res://assets/shaders/fonderie_floor.gdshader")
const STONE := preload("res://assets/shaders/fonderie_stone.gdshader")


func before() -> void:
	GameData.load_all()


func _mat(shader: Shader) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = shader
	return m


func test_fonderie_data_gives_floor_and_stone_a_bevel() -> void:
	var relief: Dictionary = GameData.get_domain("arena_fonderie").get("relief", {})
	for part: String in ["floor", "stone"]:
		var cfg: Dictionary = relief.get(part, {})
		assert_float(float(cfg.get("bevel_strength", 0.0))).is_greater(0.0)
		assert_float(float(cfg.get("bevel_m", 0.0))).is_between(0.01, 0.2)   # biseau de quelques cm, pas un chanfrein


func test_apply_sets_every_key_and_the_noise_texture() -> void:
	var m := _mat(FLOOR)
	var cfg := {"bevel_m": 0.07, "bevel_strength": 0.9, "warp": 0.04, "grain_m": 0.8, "grain_strength": 0.45,
		"stain_m": 6.0, "stain_dark": 0.3, "edge_wear": 0.22}
	assert_int(StoneRelief.apply(m, cfg)).is_equal(cfg.size())
	assert_float(float(m.get_shader_parameter("relief_bevel_strength"))).is_equal_approx(0.9, 0.0001)
	assert_float(float(m.get_shader_parameter("relief_edge_wear"))).is_equal_approx(0.22, 0.0001)
	assert_object(m.get_shader_parameter("relief_noise")).is_same(StoneRelief.NOISE)


func test_empty_block_leaves_the_material_flat() -> void:
	var m := _mat(STONE)
	assert_int(StoneRelief.apply(m, {})).is_equal(0)
	assert_object(m.get_shader_parameter("relief_noise")).is_null()
	assert_int(StoneRelief.apply(null, {"bevel_m": 0.1})).is_equal(0)

