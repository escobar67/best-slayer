extends GdUnitTestSuite
## Couvre : ADR-0008 — le catalogue de stats couvre tous les objets ; armure en points ; critique configurable.

const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_every_item_stat_key_has_a_target() -> void:
	var items: Dictionary = GameData.get_domain("loot_items")
	for item: Dictionary in items["items"]:
		for key: String in item.get("stats", {}):
			assert_bool(not StatCatalog.item_target(key).is_empty()).override_failure_message("clé inconnue : %s (%s)" % [key, item["id"]]).is_true()
	for key: String in (items["unique_generator"]["stat_pool"] as Dictionary):
		assert_bool(not StatCatalog.item_target(key).is_empty()).override_failure_message("clé Unique inconnue : %s" % key).is_true()


func test_every_target_stat_exists_in_catalog() -> void:
	var data: Dictionary = GameData.get_domain("stats")
	for key: String in data["item_stat_map"]:
		assert_bool((data["stats"] as Dictionary).has(data["item_stat_map"][key]["stat"])).is_true()


func test_armor_item_gives_points() -> void:
	var block := StatCatalog.create_block()
	StatCatalog.apply_item(block, {"id": "plaques_blindage", "stats": {"armor": 10}})
	StatCatalog.apply_item(block, {"id": "plaques_blindage", "stats": {"armor": 10}})
	assert_float(block.get_stat(&"armor")).is_equal(20.0)


## Les bonus de dégâts s'additionnent dans la couche add, puis les rendements décroissants (GDD Multijoueur PVE F12,
## K = 3 dans stats.json) : +0,15 +0,15 → S = 0,3 → 0,3 / (1 + 0,3 / 3) = 0,2727.
func test_damage_items_add_up_then_soft_cap() -> void:
	var block := StatCatalog.create_block()
	StatCatalog.apply_item(block, {"id": "a", "stats": {"damage_mult": 0.15}})
	StatCatalog.apply_item(block, {"id": "b", "stats": {"damage_mult": 0.15}})
	assert_float(block.get_stat(&"damage_mult")).is_equal_approx(1.0 + 0.3 / 1.1, 0.0001)


## Recharges en hâte (F12) : 10 × −0,2 → R = 2 → × 1/3 ; 20 × −0,2 → 1/5, ramené au plancher 0,3.
func test_cooldown_items_reduce_with_haste_and_floor() -> void:
	var block := StatCatalog.create_block()
	for i in 10:
		StatCatalog.apply_item(block, {"id": "r%d" % i, "stats": {"dash_cooldown_mult": -0.2}})
	assert_float(block.get_stat(&"dash_cooldown_mult")).is_equal_approx(1.0 / 3.0, 0.0001)
	for i in range(10, 20):
		StatCatalog.apply_item(block, {"id": "r%d" % i, "stats": {"dash_cooldown_mult": -0.2}})
	assert_float(block.get_stat(&"dash_cooldown_mult")).is_equal_approx(0.3, 0.0001)


func test_crit_chance_flat_is_capped() -> void:
	var block := StatCatalog.create_block()
	for i in 20:
		StatCatalog.apply_item(block, {"id": "c%d" % i, "stats": {"crit_chance": 0.1}})
	assert_float(block.get_stat(&"crit_chance")).is_equal(0.75)
	assert_float(block.get_stat(&"crit_damage")).is_equal(2.0)


func test_negative_max_health_never_kills_floor() -> void:
	var block := StatCatalog.create_block({"max_health": 100.0})
	StatCatalog.apply_item(block, {"id": "reactor", "stats": {"max_health_add": -30}})
	assert_float(block.get_stat(&"max_health")).is_equal(70.0)


func test_unknown_item_stat_is_an_error_not_a_crash() -> void:
	var block := StatCatalog.create_block()
	assert_int(StatCatalog.apply_item(block, {"id": "x", "stats": {"nope": 1}})).is_equal(0)
