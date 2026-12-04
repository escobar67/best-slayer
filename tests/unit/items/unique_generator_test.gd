# Epic Objets & raretés, story 003 : générateur d'Uniques (GDD F4, R9, CA-06)
extends GdUnitTestSuite

const UniqueGenerator := preload("res://src/gameplay/items/unique_generator.gd")
const ItemBudget := preload("res://src/gameplay/items/item_budget.gd")
const PowerBudget := preload("res://src/gameplay/items/power_budget.gd")
const GameRngScript := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Rng := preload("res://src/core/rng.gd")

const SAMPLES := 500
const LEGENDARY_POINTS := 8.0


func before_test() -> void:
	GameData.reset()


func after_test() -> void:
	Rng.end_match()
	Rng.authority_override = -1


func _gen(rng: GameRngScript, n: int, used: Dictionary, blocked: Array = [], hero_id := "") -> Dictionary:
	var loot := GameData.get_domain("loot_items")
	var stats := GameData.get_domain("stats")
	return UniqueGenerator.generate(rng, loot["unique_generator"], loot["power_budget"], stats["item_stat_map"],
			stats["stats"], 1, n, used, blocked, hero_id)


func test_each_hero_unique_transforms_its_skill() -> void:
	var effects := {"fantassin": "unique_recall_blades", "breche": "unique_guard_burst",
		"severe": "unique_seal_burst", "demain_9": "unique_anchor_burst"}
	for hero_id: String in effects:
		var item := _gen(GameRngScript.new(73), 1, {}, [], hero_id)
		assert_bool(str(item["special"]) == str(effects[hero_id])).is_true()
		assert_float(_points(item)).is_less_equal(LEGENDARY_POINTS + 0.0001)


func _points(item: Dictionary) -> float:
	var stats := GameData.get_domain("stats")
	return PowerBudget.item_points(item, GameData.get_domain("loot_items")["power_budget"], stats["item_stat_map"],
			stats["stats"])


## CA-06 : sur 500 tirages, aucun Unique ne dépasse le budget d'un légendaire ; tous restent dans le budget Unique.
func test_unique_never_exceeds_legendary() -> void:
	var rng: GameRngScript = GameRngScript.new(2026)
	var used := {}
	for n in SAMPLES:
		var item := _gen(rng, n + 1, used)
		var pts := _points(item)
		assert_float(pts).is_less_equal(LEGENDARY_POINTS + 0.0001)
		assert_bool(PowerBudget.within_budget(pts, "unique", GameData.get_domain("loot_items")["power_budget"])).is_true()


func test_unique_budget_is_six_to_eight() -> void:
	var rng: GameRngScript = GameRngScript.new(11)
	var seen := {}
	for n in 200:
		seen[int(_gen(rng, n + 1, {})["budget"])] = true
	var keys := seen.keys()
	keys.sort()
	assert_array(keys).is_equal([6, 7, 8])


func test_unique_effect_excludes_legendary_effects() -> void:
	var rng: GameRngScript = GameRngScript.new(5)
	for n in 300:
		var effect := str(_gen(rng, n + 1, {})["special"])
		assert_array(["last_breath", "hourglass", "finisher_blast"]).not_contains([effect])


func test_unique_blocked_effect_never_drawn() -> void:
	var rng: GameRngScript = GameRngScript.new(8)
	for n in 200:
		assert_str(str(_gen(rng, n + 1, {}, ["twin_boomerang"])["special"])).is_not_equal("twin_boomerang")


## GDD F4 : dégâts ×1,20 – 1,50 ; recharge du dash ×0,67 – 0,87.
func test_unique_primary_factor_ranges() -> void:
	var rng: GameRngScript = GameRngScript.new(77)
	for n in SAMPLES:
		var item_stats: Dictionary = _gen(rng, n + 1, {})["stats"]
		if item_stats.has("damage_factor"):
			assert_float(float(item_stats["damage_factor"])).is_between(1.19, 1.5)
		if item_stats.has("dash_cooldown_factor"):
			assert_float(float(item_stats["dash_cooldown_factor"])).is_between(0.66, 0.87)


func test_unique_names_without_replacement_then_suffix() -> void:
	var rng: GameRngScript = GameRngScript.new(3)
	var used := {}
	var names := {}
	for n in 64:
		names[str(_gen(rng, n + 1, used)["name"])] = true
	assert_int(names.size()).is_equal(64)
	assert_str(str(_gen(rng, 65, used)["name"])).ends_with(" II")


func test_unique_same_seed_same_unique() -> void:
	var a := _gen(GameRngScript.new(42), 1, {})
	var b := _gen(GameRngScript.new(42), 1, {})
	assert_dict(a).is_equal(b)
	assert_str(str(a["id"])).is_equal("unique:1:1")


## Intégration ItemDB : l'Unique tiré en partie respecte le budget et se décrit sans clé brute.
func test_item_db_generate_unique_within_budget() -> void:
	Rng.authority_override = 1
	Rng.begin_match(9001)
	for n in 30:
		var item := ItemDB.generate_unique()
		assert_float(ItemBudget.points(item, GameData.get_domain("loot_items")["budget"])).is_less_equal(LEGENDARY_POINTS + 0.0001)
		assert_str(str(item["description"])).not_contains("_factor")


func test_item_db_gives_each_hero_its_skill_effect() -> void:
	Rng.authority_override = 1
	Rng.begin_match(9002)
	var effects := {"fantassin": "unique_recall_blades", "breche": "unique_guard_burst",
		"severe": "unique_seal_burst", "demain_9": "unique_anchor_burst"}
	for hero_id: String in effects:
		var item := ItemDB.generate_unique("uniques:1", hero_id)
		assert_str(str(item["special"])).is_equal(str(effects[hero_id]))


func test_unique_sequence_survives_suspension() -> void:
	Rng.begin_match(451)
	ItemDB.generate_unique()
	var saved := Rng.snapshot()
	var expected := ItemDB.generate_unique()
	Rng.restore(saved)
	assert_dict(ItemDB.generate_unique()).is_equal(expected)
	assert_str(expected["id"]).is_equal("unique:1:2")


func test_unique_names_and_identifiers_reset_each_match() -> void:
	Rng.begin_match(451)
	var expected := ItemDB.generate_unique()
	ItemDB.generate_unique()
	Rng.end_match()
	Rng.begin_match(451)
	assert_dict(ItemDB.generate_unique()).is_equal(expected)


func test_health_multiplier_stays_proportional() -> void:
	var units: Dictionary = GameData.get_domain("loot_items")["budget"]["unit"]
	var factor := ItemBudget.mult_for_points("max_health_x", 3.0, units)
	assert_float(factor).is_equal_approx(1.4, 0.001)
	assert_float(ItemBudget.stat_points("max_health_x", factor, units)).is_equal_approx(3.0, 0.001)


# Audit point 59 : élision française dans « <préfixe> de <propriétaire> ».
func test_compose_name_elides_de_before_vowel_or_mute_h() -> void:
	assert_str(UniqueGenerator.compose_name("Lame", "un dieu fatigué")).is_equal("Lame d'un dieu fatigué")
	assert_str(UniqueGenerator.compose_name("Lame", "Hélios")).is_equal("Lame d'Hélios")
	assert_str(UniqueGenerator.compose_name("Lame", "habitant")).is_equal("Lame d'habitant")


func test_compose_name_contracts_articles() -> void:
	assert_str(UniqueGenerator.compose_name("Lame", "le roi")).is_equal("Lame du roi")
	assert_str(UniqueGenerator.compose_name("Lame", "les anciens")).is_equal("Lame des anciens")
	assert_str(UniqueGenerator.compose_name("Lame", "la reine")).is_equal("Lame de la reine")
	assert_str(UniqueGenerator.compose_name("Lame", "Brise")).is_equal("Lame de Brise")
