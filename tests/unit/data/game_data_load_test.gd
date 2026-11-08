# GdUnit generated
extends GdUnitTestSuite
## Couvre : GDD Données d'équilibrage — chargement des fichiers JSON de assets/data/.

const GameData := preload("res://src/core/game_data.gd")


func test_arena_waves_loads_with_budget_schema() -> void:
	var data := GameData.load_json("res://assets/data/arena_waves.json")
	assert_bool(data.is_empty()).is_false()
	assert_int(int(data.get("schema_version", 0))).is_equal(2)
	assert_float(float(data.get("budget_base", 0.0))).is_greater(0.0)


func test_loot_items_each_item_has_id_and_rarity() -> void:
	var data := GameData.load_json("res://assets/data/loot_items.json")
	var items: Array = data.get("items", [])
	assert_array(items).is_not_empty()
	for item: Dictionary in items:
		assert_str(str(item.get("id", ""))).is_not_empty()
		assert_str(str(item.get("rarity", ""))).is_not_empty()


func test_missing_file_returns_empty_dictionary() -> void:
	var data := GameData.load_json("res://assets/data/__absent__.json")
	assert_bool(data.is_empty()).is_true()
