extends GdUnitTestSuite

const M := preload("res://src/core/music_model.gd")


func test_arena_layers_follow_enemy_count() -> void:
	var calm := M.targets("WAVE", 0)
	assert_array(calm["layers"]).is_equal([1.0, 0.0, 0.0])
	var busy := M.targets("WAVE", 40)
	assert_array(busy["layers"]).is_equal([1.0, 1.0, 1.0])
	assert_str(busy["theme"]).is_equal("arena")
	var mid := M.targets("WAVE", 5)
	assert_float(mid["layers"][1]).is_equal_approx(0.5, 0.001)
	assert_float(mid["layers"][2]).is_equal(0.0)


func test_each_boss_has_its_theme() -> void:
	for id in ["contremaitre", "grand_recycleur", "mere_crachat"]:
		var t := M.targets("BOSS", 3, id)
		assert_str(t["theme"]).is_equal("boss_" + id)
		assert_array(t["layers"]).is_equal([1.0, 1.0, 1.0])
	assert_str(M.targets("BOSS", 0, "inconnu")["theme"]).is_equal("arena")


func test_over_is_silent_and_dead_hero_drops_combat() -> void:
	assert_array(M.targets("OVER", 50)["layers"]).is_equal([0.0, 0.0, 0.0])
	var d := M.targets("WAVE", 40, "", true)
	assert_float(d["layers"][2]).is_equal(0.0)
	assert_float(d["layers"][1]).is_less_equal(0.4)


func test_step_volume_asymmetric() -> void:
	assert_float(M.step_volume(0.0, 1.0, 0.5)).is_equal_approx(0.4, 0.001)
	assert_float(M.step_volume(1.0, 0.0, 0.5)).is_equal_approx(0.75, 0.001)
	assert_float(M.step_volume(0.95, 1.0, 1.0)).is_equal(1.0)


func test_all_theme_files_exist() -> void:
	for theme in M.all_themes():
		for i in M.LAYER_COUNT:
			assert_bool(FileAccess.file_exists(M.layer_path(theme, i))).is_true()
