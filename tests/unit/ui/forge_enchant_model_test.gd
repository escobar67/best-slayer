extends GdUnitTestSuite
## Section « Enchantements » de l'écran du Forgeron — logique d'affichage (GDD Artisanat d'objets, R3, R7).

const Model := preload("res://src/ui/forge_shop_model.gd")


func test_hint_says_none_open_or_done() -> void:
	assert_str(Model.enchant_hint([])).is_equal("forge.enchant_none")
	assert_str(Model.enchant_hint([{"id": "a", "enchant": "x"}, {"id": "b", "enchant": ""}])).is_equal("forge.enchant_open")
	assert_str(Model.enchant_hint([{"id": "a", "enchant": "x"}])).is_equal("forge.enchant_done")


func test_cursor_starts_on_the_first_item_not_yet_enchanted_and_stays_in_bounds() -> void:
	var items := [{"id": "a", "enchant": "x"}, {"id": "b", "enchant": ""}, {"id": "c", "enchant": ""}]
	assert_int(Model.enchant_cursor(items, -1)).is_equal(1)
	assert_int(Model.enchant_cursor(items, 2)).is_equal(2)
	assert_int(Model.enchant_cursor(items, 9)).is_equal(2)
	assert_int(Model.enchant_cursor([], -1)).is_equal(-1)
	assert_int(Model.enchant_cursor([{"id": "a", "enchant": "x"}], -1)).is_equal(0)


func test_sap_cost_is_listed_after_the_other_resources() -> void:
	assert_array(Model.cost_parts({"sap": 1, "gold": 30})).is_equal([[30, "gold"], [1, "sap"]])
