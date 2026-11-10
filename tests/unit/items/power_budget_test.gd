# Epic Objets & raretés, story 003 : budget de puissance (GDD F3, CA-05)
extends GdUnitTestSuite

const PowerBudget := preload("res://src/gameplay/items/power_budget.gd")
const GameData := preload("res://src/core/game_data.gd")

## Objets du catalogue actuel hors budget F3 : migration F5 du GDD non appliquée (question ouverte à Juan David).
## Si cette liste change, c'est qu'un objet a été rééquilibré : mettre à jour la liste en connaissance de cause.
const KNOWN_OUT_OF_BUDGET: Array[String] = ["coeur_reacteur_maudit", "frenesie", "oeil_chasseur", "plaques_blindage"]


func before_test() -> void:
	GameData.reset()


func _budget() -> Dictionary:
	return GameData.get_domain("loot_items")["power_budget"]


func _map() -> Dictionary:
	return GameData.get_domain("stats")["item_stat_map"]


func _stats() -> Dictionary:
	return GameData.get_domain("stats")["stats"]


func _points(item: Dictionary) -> float:
	return PowerBudget.item_points(item, _budget(), _map(), _stats())


func test_power_budget_rarity_targets_match_gdd() -> void:
	var expected := {"commun": 1.0, "rare": 2.0, "super_rare": 3.0, "epique": 5.0, "legendaire": 8.0, "unique": 8.0}
	for rarity: String in expected:
		assert_float(PowerBudget.target(rarity, _budget())).is_equal(expected[rarity])


func test_power_budget_one_point_per_unit() -> void:
	assert_float(_points({"stats": {"damage_mult": 0.15}})).is_equal_approx(1.0, 0.001)
	assert_float(_points({"stats": {"max_health_add": 20}})).is_equal_approx(1.0, 0.001)
	assert_float(_points({"stats": {"dash_cooldown_mult": -0.2}})).is_equal_approx(2.0, 0.001)
	assert_float(_points({"stats": {"armor": 10}})).is_equal_approx(0.5, 0.001)


## GDD F5 : Cœur de Réacteur Maudit (×1,5 dégâts, −30 PV) = 5 − 0,75 = 4,25 points.
func test_power_budget_mult_layer_and_malus() -> void:
	var item := {"stats": {"damage_factor": 1.5, "max_health_add": -30}}
	assert_float(_points(item)).is_equal_approx(4.25, 0.001)


func test_power_budget_cooldown_factor_below_one_is_a_bonus() -> void:
	assert_float(_points({"stats": {"dash_cooldown_factor": 0.8}})).is_greater(0.0)
	assert_float(_points({"stats": {"dash_cooldown_factor": 1.2}})).is_less(0.0)


func test_power_budget_effect_points() -> void:
	assert_float(_points({"special": "last_breath"})).is_equal(8.0)
	assert_float(_points({"special": "dash_echo"})).is_equal(1.0)


## CA-05 : tolérance ±25 %, bornes incluses.
func test_power_budget_tolerance_bounds() -> void:
	assert_bool(PowerBudget.within_budget(1.25, "commun", _budget())).is_true()
	assert_bool(PowerBudget.within_budget(0.75, "commun", _budget())).is_true()
	assert_bool(PowerBudget.within_budget(1.3, "commun", _budget())).is_false()
	assert_bool(PowerBudget.within_budget(10.0, "legendaire", _budget())).is_true()
	assert_bool(PowerBudget.within_budget(10.1, "legendaire", _budget())).is_false()


## CA-06 : un Unique ne dépasse jamais un légendaire (aucune tolérance au-dessus de 8).
func test_power_budget_unique_capped_at_legendary() -> void:
	assert_bool(PowerBudget.within_budget(8.0, "unique", _budget())).is_true()
	assert_bool(PowerBudget.within_budget(8.01, "unique", _budget())).is_false()
	assert_bool(PowerBudget.within_budget(6.0, "unique", _budget())).is_true()


## Observation sur le catalogue : seuls les objets connus (en attente de la migration F5) sont hors budget.
func test_power_budget_catalog_only_known_items_out_of_budget() -> void:
	var items: Array = GameData.get_domain("loot_items")["items"]
	var ids: Array = PowerBudget.out_of_budget(items, _budget(), _map(), _stats()).map(
			func(o: Dictionary) -> String: return str(o["id"]))
	ids.sort()
	assert_array(ids).is_equal(KNOWN_OUT_OF_BUDGET)
