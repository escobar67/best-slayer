# Story 1-1 : chargeur GameData (CA-01, CA-02, CA-04 du GDD Données d'équilibrage)
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const TMP := "user://test_game_data/"


func before_test() -> void:
	GameData.reset()
	_clear_tmp()
	DirAccess.make_dir_recursive_absolute(TMP)


func after_test() -> void:
	_clear_tmp()
	GameData.reset()


func test_real_data_loads_ready() -> void:
	GameData.load_all()
	assert_int(GameData.get_state()).is_equal(GameData.State.READY)
	assert_array(GameData.get_errors()).is_empty()
	assert_float(float(GameData.get_domain("arena_waves").get("budget_base", 0.0))).is_greater(0.0)


func test_modified_value_is_read_without_code_change() -> void:  # CA-01
	_write_valid({"xp_base": 4})
	GameData.load_all(TMP)
	assert_float(GameData.get_domain("progression")["xp_base"]).is_equal(4.0)
	_write_valid({"xp_base": 9})
	GameData.load_all(TMP)
	assert_float(GameData.get_domain("progression")["xp_base"]).is_equal(9.0)


func test_file_without_schema_version_is_degraded() -> void:  # CA-02
	_write_valid({"xp_base": 4})
	_write("progression.json", '{"xp_base": 4}')
	GameData.load_all(TMP)
	assert_int(GameData.get_state()).is_equal(GameData.State.DEGRADED)
	assert_bool(_errors_contain("schema_version")).is_true()


func test_file_missing_from_manifest_is_degraded() -> void:  # CA-02
	_write_valid({"xp_base": 4})
	_write("extra.json", '{"schema_version": 1}')
	GameData.load_all(TMP)
	assert_int(GameData.get_state()).is_equal(GameData.State.DEGRADED)
	assert_bool(_errors_contain("absent du manifeste")).is_true()


func test_invalid_json_is_refused_with_message() -> void:  # CA-04
	_write_valid({"xp_base": 4})
	_write("progression.json", '{"schema_version": 1, "xp_base": ')
	GameData.load_all(TMP)
	assert_int(GameData.get_state()).is_equal(GameData.State.DEGRADED)
	assert_bool(_errors_contain("JSON invalide")).is_true()


func test_value_outside_schema_is_refused() -> void:  # CA-04
	_write_valid({"xp_base": "beaucoup"})
	GameData.load_all(TMP)
	assert_int(GameData.get_state()).is_equal(GameData.State.DEGRADED)
	assert_bool(_errors_contain("xp_base")).is_true()


func test_missing_manifest_is_degraded() -> void:
	GameData.load_all(TMP)
	assert_int(GameData.get_state()).is_equal(GameData.State.DEGRADED)
	assert_bool(_errors_contain("Manifeste")).is_true()


# --- aides -----------------------------------------------------------------

func _write_valid(progression: Dictionary) -> void:
	_write("data_manifest.json", JSON.stringify({
		"schema_version": 1, "data_version": 3,
		"files": {"progression": "progression.json"},
		"required": {"progression": {"xp_base": "number"}},
	}))
	var data := {"schema_version": 1}
	data.merge(progression)
	_write("progression.json", JSON.stringify(data))


func _write(file_name: String, text: String) -> void:
	var f := FileAccess.open(TMP + file_name, FileAccess.WRITE)
	f.store_string(text)
	f.close()


func _clear_tmp() -> void:
	if DirAccess.dir_exists_absolute(TMP):
		for f in DirAccess.get_files_at(TMP):
			DirAccess.remove_absolute(TMP + f)


func _errors_contain(fragment: String) -> bool:
	for e in GameData.get_errors():
		if e.contains(fragment):
			return true
	return false


func test_get_domain_loads_lazily_with_default_directory() -> void:
	assert_int(GameData.get_state()).is_equal(GameData.State.NOT_LOADED)
	assert_float(GameData.get_domain("progression")["xp_base"]).is_equal(4.0)
	assert_int(GameData.get_state()).is_equal(GameData.State.READY)
