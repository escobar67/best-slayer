# Audit point 53 : une seule table de budget de puissance (loot_items.json > budget), plus de clé de secours
# dans bosses.json > stagger (GDD Objets & raretés F3 ; jauge de rupture des boss).
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const BOSSES_PATH := "res://assets/data/bosses.json"
const FALLBACK_STAGGER_KEYS: Array[String] = ["gain_blade_rear", "gain_giant_reflect"]


func before_test() -> void:
	GameData.reset()


func test_loot_items_has_a_single_budget_table() -> void:
	var loot := GameData.get_domain("loot_items")
	assert_bool(loot.has("budget")).is_true()
	assert_bool(loot.has("power_budget")).is_false()
	assert_bool(FileAccess.file_exists("res://src/gameplay/items/power_budget.gd")).is_false()


func test_bosses_stagger_has_no_fallback_keys() -> void:
	var stagger: Dictionary = GameData.get_domain("bosses")["stagger"]
	for key in FALLBACK_STAGGER_KEYS:
		assert_bool(stagger.has(key)).override_failure_message("clé de secours %s" % key).is_false()
	assert_bool(stagger.has("gain_blade_back")).is_true()
	assert_bool(stagger.has("gain_reflect_giant")).is_true()


## Le parseur JSON garde silencieusement la dernière occurrence : on contrôle le texte brut du bloc.
func test_bosses_stagger_has_no_duplicate_keys() -> void:
	var text := FileAccess.get_file_as_string(BOSSES_PATH)
	var start := text.find("\"stagger\"")
	var block := text.substr(start, text.find("}", start) - start)
	var seen := {}
	var regex := RegEx.create_from_string("\"([a-z_]+)\"\\s*:")
	for m in regex.search_all(block):
		var key := m.get_string(1)
		assert_bool(seen.has(key)).override_failure_message("clé en double %s" % key).is_false()
		seen[key] = true
