# GdUnit generated
extends GdUnitTestSuite
## Couvre : GDD Vagues & apparitions F1 (budget), F2 (achat, parts max), F3 (Élites), R3 (déblocages), F7 (coop).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const WaveScript := preload("res://src/gameplay/waves/wave_manager.gd")

var director: Node3D


func before_test() -> void:
	director = auto_free(WaveScript.new())
	director.set("cfg", GameData.get_domain("arena_waves"))
	director.set("enemy_cfg", GameData.get_domain("enemies"))
	Rng.begin_match(2026)


func _cost(entry: Dictionary) -> float:
	var types: Dictionary = (director.get("enemy_cfg") as Dictionary)["types"]
	return float((types[entry["type"]] as Dictionary)["cost"])


func test_budget_formula() -> void:
	assert_float(director.call("budget", 1)).is_equal_approx(12.0, 0.001)
	assert_float(director.call("budget", 8)).is_equal_approx(21.3, 0.001)   # F1b dès la vague 6
	assert_float(director.call("budget", 20)).is_equal_approx(46.5, 0.001)


func test_composition_spends_budget_and_respects_shares() -> void:
	for i in 200:
		var queue: Array = director.call("compose_wave", 10, "", 1)
		var total := 0.0
		var by_type := {}
		for e: Dictionary in queue:
			if bool(e["elite"]):
				continue
			total += _cost(e)
			by_type[e["type"]] = float(by_type.get(e["type"], 0.0)) + _cost(e)
		var b: float = director.call("budget", 10)
		assert_float(total).is_less_equal(b + 0.001)
		assert_float(total).is_greater(b - 1.5)
		assert_float(float(by_type.get("tireur", 0.0))).is_less_equal(0.35 * b + 0.001)
		assert_float(float(by_type.get("tank", 0.0))).is_less_equal(0.25 * b + 0.001)
		assert_float(float(by_type.get("petard", 0.0))).is_less_equal(0.25 * b + 0.001)


func test_type_unlocks() -> void:
	for i in 100:
		for e: Dictionary in director.call("compose_wave", 1, "", 1):
			assert_str(str(e["type"])).is_equal("faucheur")
		for e: Dictionary in director.call("compose_wave", 5, "", 1):
			assert_str(str(e["type"])).is_not_equal("tank")


func test_no_elites_before_wave_3() -> void:
	for i in 100:
		for w in [1, 2]:
			for e: Dictionary in director.call("compose_wave", w, "", 1):
				assert_bool(bool(e["elite"])).is_false()


func test_elites_have_an_affix() -> void:
	var found := 0
	for i in 200:
		for e: Dictionary in director.call("compose_wave", 10, "", 1):
			if bool(e["elite"]):
				found += 1
				assert_str(str(e["affix"])).is_not_empty()
	assert_int(found).is_greater(100)


func test_coop_scale() -> void:
	assert_float(director.call("coop_scale", 1)).is_equal_approx(1.0, 0.0001)
	assert_float(director.call("coop_scale", 3)).is_equal_approx(2.2, 0.0001)
