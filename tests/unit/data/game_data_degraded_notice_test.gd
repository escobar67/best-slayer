# Audit point 63 : données cassées signalées au joueur, loot_items.json lu une seule fois.
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const ItemDatabase := preload("res://src/gameplay/progression/item_database.gd")
const TMP := "user://test_game_data_point63/"
const TEMPLATE := "Données abîmées : %s"


func before_test() -> void:
	GameData.reset()
	_clear_tmp()
	DirAccess.make_dir_recursive_absolute(TMP)


func after_test() -> void:
	_clear_tmp()
	GameData.reset()


func test_broken_json_degrades_and_notice_names_the_file() -> void:
	# Arrange : un manifeste valide, un fichier de domaine au JSON tronqué
	_write("data_manifest.json", JSON.stringify({
		"schema_version": 1, "data_version": 3, "files": {"progression": "progression.json"}}))
	_write("progression.json", '{"schema_version": 1, "xp_base": ')
	# Act
	GameData.load_all(TMP)
	# Assert
	assert_int(GameData.get_state()).is_equal(GameData.State.DEGRADED)
	assert_array(GameData.get_degraded_files()).contains(["progression.json"])
	assert_str(GameData.degraded_notice(TEMPLATE)).contains("progression.json")


func test_ready_data_has_no_notice() -> void:
	GameData.load_all()
	assert_int(GameData.get_state()).is_equal(GameData.State.READY)
	assert_str(GameData.degraded_notice(TEMPLATE)).is_empty()


func test_loot_items_file_is_read_once() -> void:
	# Arrange
	GameData.load_all()
	# Act : l'usage habituel de la base d'objets après le chargement
	ItemDatabase.data()
	ItemDatabase.rarity_info("rare")
	ItemDatabase.describe({}, "")
	# Assert
	assert_int(GameData.read_count(ItemDatabase.ITEMS_PATH)).is_equal(1)


func test_item_database_keeps_item_order() -> void:
	# Le contenu et l'ordre des objets sont ceux du fichier (déterminisme des tirages)
	GameData.load_all()
	var parsed: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(ItemDatabase.ITEMS_PATH))
	var expected: Array = (parsed["items"] as Array).map(func(i: Dictionary) -> String: return str(i["id"]))
	var actual: Array = (ItemDatabase.data()["items"] as Array).map(func(i: Dictionary) -> String: return str(i["id"]))
	assert_array(actual).is_equal(expected)


func _write(file_name: String, text: String) -> void:
	var f := FileAccess.open(TMP + file_name, FileAccess.WRITE)
	f.store_string(text)
	f.close()


func _clear_tmp() -> void:
	if DirAccess.dir_exists_absolute(TMP):
		for f in DirAccess.get_files_at(TMP):
			DirAccess.remove_absolute(TMP + f)
