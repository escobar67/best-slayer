extends GdUnitTestSuite
## Couvre : GDD Monnaies & matériaux (n° 20) règle 2, F1, F2 ; CA-03 (même graine ⇒ mêmes drops).
## Story : production/epics/monnaies-et-materiaux/story-001-donnees-et-wallet.md

const DropTables := preload("res://src/gameplay/economy/drop_tables.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")

const SEED := 20261112
const CONFIG := {
	"gold_wave_growth": 0.04,
	"luck_factor": 0.01,
	"sources": {
		"normal": {"gold_base": 1, "chances": {"ferrite": 0.25, "ash": 0.25}},
		"elite": {"gold_base": 12, "guaranteed": {"ferrite": 1}, "by_affix": {"blinde": {"ash": 1}}},
		"boss": {"gold_flat": 60, "guaranteed": {"bones": 1}, "chances": {"sap": 1.0}},
		"short_wave": {"waves": [2, 4], "gold_flat": 60, "guaranteed": {"ferrite": 2}, "by_wave": {"4": {"bones": 1}}},
	},
}


func test_gold_formula_f1_matches_the_gdd_examples() -> void:
	# ceil(1 × (1 + 0,04 × 0)) = 1 ; ceil(12 × 1,04) = 13 ; ceil(12 × 1,4) = 17 ; ceil(1 × 1,4) = 2
	assert_int(DropTables.gold_for(1.0, 0, CONFIG)).is_equal(1)
	assert_int(DropTables.gold_for(12.0, 1, CONFIG)).is_equal(13)
	assert_int(DropTables.gold_for(12.0, 10, CONFIG)).is_equal(17)
	assert_int(DropTables.gold_for(1.0, 10, CONFIG)).is_equal(2)
	assert_int(DropTables.gold_for(0.0, 10, CONFIG)).is_equal(0)


func test_material_chance_f2_grows_with_luck_and_stays_a_probability() -> void:
	assert_float(DropTables.material_chance(0.04, 0.0, CONFIG)).is_equal_approx(0.04, 0.0001)
	assert_float(DropTables.material_chance(0.04, 50.0, CONFIG)).is_equal_approx(0.06, 0.0001)
	assert_float(DropTables.material_chance(0.9, 100.0, CONFIG)).is_equal(1.0)
	assert_float(DropTables.material_chance(0.04, -20.0, CONFIG)).is_equal_approx(0.04, 0.0001)


func test_elite_drops_gold_plus_guaranteed_material_for_its_affix() -> void:
	var gains := DropTables.roll(CONFIG, "elite", {"wave": 1, "affix": "blinde"}, GameRng.new(SEED))
	assert_dict(gains).is_equal({"gold": 13, "ferrite": 1, "ash": 1})
	var plain := DropTables.roll(CONFIG, "elite", {"wave": 1, "affix": "inconnu"}, GameRng.new(SEED))
	assert_dict(plain).is_equal({"gold": 13, "ferrite": 1})


func test_guaranteed_drops_consume_no_random_draw() -> void:
	var rng := GameRng.new(SEED)
	var before := rng.get_state()
	DropTables.roll(CONFIG, "elite", {"wave": 3, "affix": "blinde"}, rng)
	DropTables.roll(CONFIG, "boss", {}, rng)
	assert_int(rng.get_state()).is_equal(before)


func test_boss_and_short_wave_tables_follow_the_data() -> void:
	assert_dict(DropTables.roll(CONFIG, "boss", {}, null)).is_equal({"gold": 60, "bones": 1, "sap": 1})
	assert_dict(DropTables.roll(CONFIG, "short_wave", {"wave": 2}, null)).is_equal({"gold": 60, "ferrite": 2})
	assert_dict(DropTables.roll(CONFIG, "short_wave", {"wave": 4}, null)).is_equal({"gold": 60, "ferrite": 2, "bones": 1})
	assert_bool(DropTables.short_wave_rewarded(4, CONFIG)).is_true()
	assert_bool(DropTables.short_wave_rewarded(3, CONFIG)).is_false()
	assert_dict(DropTables.roll(CONFIG, "inconnue", {"wave": 2}, null)).is_empty()


func test_same_seed_gives_the_same_drops() -> void:  # CA-03
	var first := _sequence(SEED)
	var second := _sequence(SEED)
	assert_array(first).is_equal(second)
	assert_array(_sequence(SEED + 1)).is_not_equal(first)
	# Sur 200 ennemis à 25 %, les deux matériaux tombent au moins une fois et pas à chaque fois
	var ferrite := first.filter(func(g: Dictionary) -> bool: return g.has("ferrite")).size()
	assert_int(ferrite).is_between(20, 90)


func test_luck_only_adds_drops_for_the_same_seed() -> void:
	var lucky := 0
	var plain := 0
	var a := GameRng.new(SEED)
	var b := GameRng.new(SEED)
	for i in 200:
		plain += DropTables.roll(CONFIG, "normal", {"wave": 1}, a).size()
		lucky += DropTables.roll(CONFIG, "normal", {"wave": 1, "luck": 100.0}, b).size()
	assert_int(lucky).is_greater(plain)


func test_shipped_currencies_file_declares_six_resources_with_caps_and_tables() -> void:
	var cfg := GameData.get_domain("currencies")
	var resources: Dictionary = cfg["resources"]
	assert_array(cfg["order"]).is_equal(["gold", "ferrite", "ash", "sap", "bones", "rift_dust"])
	assert_int(int(resources["gold"]["cap"])).is_equal(9999)
	for id: String in resources:
		assert_str(str(resources[id]["label"])).is_not_empty()
		assert_str(str(resources[id]["usage"])).is_not_empty()
		assert_bool(Color.html_is_valid(str(resources[id]["color"]))).is_true()
		if id != "gold":
			assert_int(int(resources[id]["cap"])).is_equal(99)
	for source: String in ["normal", "elite", "boss", "short_wave", "chest"]:
		assert_bool((cfg["sources"] as Dictionary).has(source)).is_true()
	for table: Dictionary in (cfg["sources"] as Dictionary).values():
		for bag: String in ["guaranteed", "chances"]:
			for id: String in table.get(bag, {}):
				assert_bool(resources.has(id)).is_true()
	# Chaque affixe d'Élite connu a son matériau garanti
	var affixes: Dictionary = GameData.get_domain("enemies")["elite"]["affixes"]
	for affix: String in affixes:
		assert_bool((cfg["sources"]["elite"]["by_affix"] as Dictionary).has(affix)).is_true()


func _sequence(seed_value: int) -> Array:
	var rng := GameRng.new(seed_value)
	var out: Array = []
	for i in 200:
		out.append(DropTables.roll(CONFIG, "normal", {"wave": 1 + i % 5}, rng))
	return out
