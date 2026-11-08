# Story 1-2 : empreinte de contenu et lecture seule (CA-03, CA-05)
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const A := "user://test_game_data_a/"
const B := "user://test_game_data_b/"


func before_test() -> void:
	GameData.reset()
	for d in [A, B]:
		_clear(d)
		DirAccess.make_dir_recursive_absolute(d)


func after_test() -> void:
	for d in [A, B]:
		_clear(d)
	GameData.reset()


func test_identical_copies_have_same_hash() -> void:  # CA-03
	_make(A, 4)
	_make(B, 4)
	GameData.load_all(A)
	var h1 := GameData.content_hash
	GameData.load_all(B)
	assert_str(h1).is_not_empty()
	assert_str(GameData.content_hash).is_equal(h1)


func test_one_different_value_changes_hash() -> void:  # CA-03
	_make(A, 4)
	_make(B, 5)
	GameData.load_all(A)
	var h1 := GameData.content_hash
	GameData.load_all(B)
	assert_str(GameData.content_hash).is_not_equal(h1)


func test_line_endings_do_not_change_hash() -> void:
	_make(A, 4)
	_make(B, 4)
	_write(B + "progression.json", '{\r\n"schema_version": 1,\r\n"xp_base": 4\r\n}')
	_write(A + "progression.json", '{\n"schema_version": 1,\n"xp_base": 4\n}')
	GameData.load_all(A)
	var h1 := GameData.content_hash
	GameData.load_all(B)
	assert_str(GameData.content_hash).is_equal(h1)


func test_domain_is_read_only() -> void:  # CA-05
	_make(A, 4)
	GameData.load_all(A)
	var d := GameData.get_domain("progression")
	assert_bool(d.is_read_only()).is_true()


func test_nested_values_are_read_only() -> void:  # CA-05
	GameData.load_all()
	var specials: Dictionary = GameData.get_domain("arena_waves")["specials"]
	assert_bool(specials.is_read_only()).is_true()
	assert_bool((specials["horde"] as Dictionary).is_read_only()).is_true()


func _make(dir: String, xp: int) -> void:
	_write(dir + "data_manifest.json", JSON.stringify({
		"schema_version": 1, "data_version": 1,
		"files": {"progression": "progression.json"},
		"required": {"progression": {"xp_base": "number"}},
	}))
	_write(dir + "progression.json", JSON.stringify({"schema_version": 1, "xp_base": xp}))


func _write(path: String, text: String) -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


func _clear(dir: String) -> void:
	if DirAccess.dir_exists_absolute(dir):
		for f in DirAccess.get_files_at(dir):
			DirAccess.remove_absolute(dir + f)
