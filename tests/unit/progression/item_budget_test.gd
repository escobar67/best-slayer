extends GdUnitTestSuite
## GDD Objets & raretés F3 (CA-05) et F4 (CA-06).

const Budget := preload("res://src/gameplay/items/item_budget.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")


func _loot() -> Dictionary:
	return GameData.get_domain("loot_items")


func test_point_rules() -> void:
	var b: Dictionary = _loot()["budget"]
	assert_float(Budget.points({"stats": {"damage_mult": 0.15}}, b)).is_equal_approx(1.0, 0.001)
	assert_float(Budget.points({"stats": {"dash_cooldown_mult": -0.2}}, b)).is_equal_approx(2.0, 0.001)
	# Cœur de Réacteur : ×1,5 dégâts (5 points) et −30 PV (malus à 50 % : −0,75)
	assert_float(Budget.points({"stats": {"damage_mult_x": 1.5, "max_health_add": -30}}, b)).is_equal_approx(4.25, 0.001)
	assert_float(Budget.points({"special": "last_breath"}, b)).is_equal(8.0)


func test_catalog_respects_budget() -> void:  # CA-05
	var b: Dictionary = _loot()["budget"]
	for item: Dictionary in _loot()["items"]:
		assert_bool(Budget.within_budget(item, b)) \
			.override_failure_message("%s : %.2f points pour %s" % [item["name"], Budget.points(item, b), item["rarity"]]).is_true()


func test_uniques_never_exceed_legendary() -> void:  # CA-06
	var b: Dictionary = _loot()["budget"]
	Rng.begin_match(77)
	for i in 300:
		var u := ItemDB.generate_unique()
		var p := Budget.points(u, b)
		assert_float(p).override_failure_message("%s : %.2f points" % [u, p]).is_less_equal(8.0 + 0.01)
		assert_float(p).is_greater_equal(5.5)
		# toutes les clés sont applicables au StatBlock
		var block := StatCatalog.create_block({})
		assert_int(StatCatalog.apply_item(block, u)).is_equal((u["stats"] as Dictionary).size())


func test_uniques_are_seeded() -> void:
	Rng.begin_match(5)
	var a := ItemDB.generate_unique()
	Rng.begin_match(5)
	var c := ItemDB.generate_unique()
	assert_dict(a["stats"]).is_equal(c["stats"])
	assert_str(a["special"]).is_equal(c["special"])


func test_offers_filter_hero_effects_and_keep_families_distinct() -> void:
	for hero in ["fantassin", "breche", "severe", "demain_9"]:
		Rng.begin_match(83)
		var has_exclusive := false
		for i in 40:
			var families := {}
			for item: Dictionary in ItemDB.roll_choices(3, {}, "loot:1", "", 0.6, hero):
				assert_str(str(item.get("hero", hero))).is_equal(hero)
				assert_bool(hero == "fantassin" or item.get("special") != "twin_boomerang").is_true()
				has_exclusive = has_exclusive or item.has("hero")
				if item.has("family"):
					assert_bool(families.has(item["family"])).is_false()
					families[item["family"]] = true
		assert_bool(has_exclusive).is_true()
		for i in 30:
			var unique := ItemDB.generate_unique("uniques:1", hero)
			assert_bool(hero == "fantassin" or unique["special"] != "twin_boomerang").is_true()


func test_mult_item_applies_as_factor() -> void:
	var block := StatCatalog.create_block({})
	StatCatalog.apply_item(block, {"id": "x", "stats": {"damage_mult_x": 1.5}})
	assert_float(block.get_stat(&"damage_mult")).is_equal_approx(1.5, 0.0001)
