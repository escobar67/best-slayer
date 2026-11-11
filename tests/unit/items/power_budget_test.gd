# Epic Objets & raretés, story 003 : budget de puissance (GDD F3, CA-05)
extends GdUnitTestSuite

const PowerBudget := preload("res://src/gameplay/items/power_budget.gd")
const GameData := preload("res://src/core/game_data.gd")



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


## Le catalogue actuel est contrôlé avec ItemBudget dans progression/item_budget_test.gd.
## Le diagnostic historique doit conserver les identifiants et les cibles des seuls objets hors budget.
func test_power_budget_reports_only_out_of_budget_items() -> void:
	var items := [
		{"id": "juste", "rarity": "commun", "stats": {"damage_mult": 0.15}},
		{"id": "excessif", "rarity": "commun", "stats": {"damage_mult": 0.45}},
	]
	var result := PowerBudget.out_of_budget(items, _budget(), _map(), _stats())
	assert_int(result.size()).is_equal(1)
	assert_str(result[0]["id"]).is_equal("excessif")
	assert_float(float(result[0]["points"])).is_equal_approx(3.0, 0.001)
	assert_float(float(result[0]["target"])).is_equal(1.0)
