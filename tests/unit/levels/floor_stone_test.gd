extends GdUnitTestSuite
## Vrai matériau du sol de la Cour (DA 2026-12-14) : pierre scannée CC0 branchée sur arena_floor.gdshader.

const ArenaMaterials := preload("res://src/levels/arena/arena_materials.gd")
const GameData := preload("res://src/core/game_data.gd")
const DIR := "res://assets/textures/pbr/sol_dalles_cour/"


func _mat() -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = ArenaMaterials.FLOOR_SHADER
	return m


func test_floor_stone_binds_the_scanned_maps_and_settings() -> void:
	var m := _mat()
	assert_bool(ArenaMaterials.apply_floor_stone(m, {"dir": DIR, "tile_m": 5.5, "joint_level": 0.38})).is_true()
	for k: String in ["albedo_tex", "normal_tex", "rough_tex", "ao_tex", "height_tex"]:
		assert_object(m.get_shader_parameter(k)).is_not_null()
	assert_float(float(m.get_shader_parameter("tile_m"))).is_equal_approx(5.5, 0.0001)


func test_disabled_or_missing_stone_keeps_the_procedural_tiles() -> void:
	assert_bool(ArenaMaterials.apply_floor_stone(_mat(), {"dir": DIR, "enabled": false})).is_false()
	assert_bool(ArenaMaterials.apply_floor_stone(_mat(), {"dir": "res://nulle/part/"})).is_false()
	assert_bool(ArenaMaterials.apply_floor_stone(_mat(), {})).is_false()


func test_cour_data_uses_the_scanned_stone_and_stays_matte() -> void:
	var cfg: Dictionary = GameData.get_domain("arena_layout").get("floor_stone", {})
	assert_bool(bool(cfg.get("enabled", false))).is_true()
	assert_str(str(cfg.get("dir", ""))).is_equal(DIR)
	# DA § 4 : sol sombre au centre (albédo scanné assombri), joints plus rugueux que la pierre
	assert_float(float(cfg.get("stone_value", 1.0))).is_less(0.6)
	assert_float(float(cfg.get("joint_rough", 0.0))).is_greater_equal(0.8)
