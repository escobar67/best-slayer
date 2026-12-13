extends GdUnitTestSuite
## Catalogue spécial PvP (assets/data/pvp_items.json) : 19 objets, répartition et bornes de l'audit du 2026-12-13.

const GameData := preload("res://src/core/game_data.gd")

func _items() -> Dictionary:
	return (GameData.get_domain("pvp_items").get("items", {}) as Dictionary)


func test_catalog_holds_the_19_chosen_items() -> void:
	assert_int(_items().size()).is_equal(19)


func test_rarity_split_is_8_common_10_rare_1_super_rare() -> void:
	var count := {"commun": 0, "rare": 0, "super_rare": 0}
	for id: String in _items():
		count[str(_items()[id]["rarity"])] += 1
	assert_dict(count).is_equal({"commun": 8, "rare": 10, "super_rare": 1})


func test_item_cost_matches_its_rarity_budget() -> void:
	var max_pts := {"commun": 1.0, "rare": 2.5, "super_rare": 3.0}
	for id: String in _items():
		var it: Dictionary = _items()[id]
		assert_float(float(it["points"])).is_less_equal(float(max_pts[str(it["rarity"])]))
		assert_int(int(it["copies"])).is_between(1, 2)
		assert_bool((it["params"] as Dictionary).is_empty()).is_false()


func test_hero_modifiers_are_never_stronger_than_monster_ones() -> void:
	var p: Dictionary = _items()["pas_fossoyeur"]["params"]
	assert_float(float(p["slow_hero"])).is_less(float(p["slow_monster"]))
	var rules: Dictionary = GameData.get_domain("pvp_items")["rules"]
	assert_float(float(p["slow_hero"])).is_less_equal(float(rules["p_ralenti"]["cap"]))
