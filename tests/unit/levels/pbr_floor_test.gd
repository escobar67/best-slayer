extends GdUnitTestSuite
## Sol PBR des arènes (rendu AAA du 2026-12-07) : `PbrFloor.make` crée le matériau `pbr_floor.gdshader` depuis
## `arena_fonderie.json > floor` (textures CC0 de `assets/textures/pbr/`). Garde-fous de la bible : centre sec et sans
## plaque (lisibilité des télégraphes), décor désaturé, eau en bordure seulement, licences notées.

const PbrFloor := preload("res://src/levels/arena/pbr_floor.gd")
const GameData := preload("res://src/core/game_data.gd")
const LICENCES := "res://assets/textures/pbr/LICENCES.md"


func before() -> void:
	GameData.load_all()


func _cfg() -> Dictionary:
	return GameData.get_domain("arena_fonderie").get("floor", {})


func test_fonderie_floor_block_is_enabled_and_points_to_full_texture_sets() -> void:
	# Arrange
	var cfg := _cfg()
	# Act
	var stone := PbrFloor.maps_in(str(cfg["stone"]))
	var metal := PbrFloor.maps_in(str(cfg["metal"]))
	var grate := PbrFloor.maps_in(str(cfg["grate"]))
	# Assert
	assert_bool(bool(cfg.get("enabled", false))).is_true()
	for k: String in ["albedo", "normal", "rough", "ao", "height"]:
		assert_bool(stone.has(k)).override_failure_message("pierre sans " + k).is_true()
	for k: String in ["albedo", "normal", "rough", "metal"]:
		assert_bool(metal.has(k)).override_failure_message("métal sans " + k).is_true()
	for k: String in ["albedo", "normal", "rough", "metal", "mask"]:
		assert_bool(grate.has(k)).override_failure_message("grille sans " + k).is_true()


func test_make_binds_textures_and_settings() -> void:
	# Arrange
	var cfg := _cfg()
	# Act
	var mat := PbrFloor.make(cfg, 24.0)
	# Assert
	assert_object(mat).is_not_null()
	assert_object(mat.shader).is_same(PbrFloor.SHADER)
	assert_object(mat.get_shader_parameter("stone_albedo")).is_not_null()
	assert_object(mat.get_shader_parameter("grate_mask")).is_not_null()
	assert_object(mat.get_shader_parameter("macro_tex")).is_same(PbrFloor.NOISE)
	assert_float(float(mat.get_shader_parameter("stone_m"))).is_equal_approx(float(cfg["stone_m"]), 0.0001)
	assert_float(float(mat.get_shader_parameter("edge_half"))).is_equal_approx(24.0 + float(cfg["edge_offset"]), 0.0001)


func test_empty_or_disabled_block_keeps_the_procedural_floor() -> void:
	# Arrange
	var off := _cfg().duplicate()
	off["enabled"] = false
	# Act / Assert : null = l'appelant garde l'ancien sol
	assert_object(PbrFloor.make({})).is_null()
	assert_object(PbrFloor.make(off)).is_null()
	assert_object(PbrFloor.make({"stone": "res://nulle_part/"})).is_null()


func test_center_stays_dry_matte_and_clear() -> void:
	# Arrange
	var cfg := _cfg()
	# Act / Assert : bible §0 et §6, audit du 2026-12-04 point 15 (centre ≤ 0,15 d'humidité)
	assert_float(float(cfg["wet_center"])).is_less_equal(0.15)
	assert_float(float(cfg["wet_inner"])).is_greater_equal(10.0)
	assert_float(float(cfg["wet_outer"])).is_greater(float(cfg["wet_inner"]))
	assert_float(float(cfg["inlay_clear_half"])).is_greater_equal(10.0)
	assert_float(float(cfg["rough_min"])).is_greater_equal(0.5)   # pierre sèche mate, jamais un miroir
	assert_float(float(cfg["center_contrast"])).is_less(float(cfg["edge_contrast"]))


func test_floor_colours_stay_desaturated() -> void:
	# Arrange
	var cfg := _cfg()
	# Act / Assert : décor désaturé, aucune couleur de danger (bible §4)
	assert_float(float(cfg["saturation"])).is_less_equal(0.4)
	assert_float(float(cfg["metal_saturation"])).is_less_equal(0.5)
	for k: String in ["tint", "metal_tint", "pit_color"]:
		assert_float(Color(str(cfg[k])).s).override_failure_message(k + " trop saturé").is_less_equal(0.25)


func test_every_texture_folder_used_is_credited_in_the_licences() -> void:
	# Arrange
	var text := FileAccess.get_file_as_string(LICENCES)
	var cfg := _cfg()
	# Act / Assert
	assert_str(text).contains("CC0")
	for k: String in ["stone", "metal", "grate"]:
		var folder := str(cfg[k]).trim_suffix("/").get_file()
		assert_str(text).override_failure_message(folder + " absent de LICENCES.md").contains("`%s/`" % folder)


func test_weathering_settings_reach_the_shader() -> void:
	# Arrange : relief en parallaxe, crasse des joints, dalles inégales, sommets polis (2026-12-19)
	var cfg := _cfg()
	# Act
	var mat := PbrFloor.make(cfg, 24.0)
	# Assert
	for k: String in ["parallax_depth", "crevice_dark", "crevice_height", "tone_variation", "wear_polish"]:
		assert_bool(cfg.has(k)).override_failure_message("floor sans " + k).is_true()
		assert_float(float(mat.get_shader_parameter(k))).is_equal_approx(float(cfg[k]), 0.0001)
	assert_object(mat.get_shader_parameter("crevice_tint")).is_equal(Color(str(cfg["crevice_tint"])))


func test_weathering_is_off_by_default_for_other_floors() -> void:
	# Arrange : un sol qui ne règle rien garde l'ancien rendu (défauts du shader à 0)
	# (lu dans le code : le rendu factice des tests sans fenêtre ne donne pas les valeurs par défaut)
	var code := PbrFloor.SHADER.code
	# Act / Assert
	for k: String in ["parallax_depth", "crevice_dark", "tone_variation", "wear_polish"]:
		assert_bool(code.contains("uniform float %s = 0.0;" % k)).override_failure_message(k).is_true()


func test_parallax_stays_shallow() -> void:
	# Arrange : au-delà de quelques cm, la pierre « nage » sous la caméra rasante et les flaques décollent
	var depth := float(_cfg().get("parallax_depth", 0.0))
	# Assert
	assert_float(depth).is_between(0.0, 0.08)
