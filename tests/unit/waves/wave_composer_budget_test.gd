extends GdUnitTestSuite
## Story vagues-001 — GDD Vagues & apparitions : F1 (budget), F2 (achat), R3 (déblocages), R4 (parts max),
## compositions des vagues spéciales. CA-01, CA-02, CA-03.

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")

var cfg: Dictionary
var ecfg: Dictionary
var types: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("arena_waves")
	ecfg = GameData.get_domain("enemies")
	types = ecfg["types"]


func _compose(w: int, special: String, seed: int, heroes := 1) -> Array:
	return WaveComposer.compose(w, special, heroes, cfg, ecfg, GameRng.new(seed), GameRng.new(seed + 7919))


## Points dépensés par type (Élites exclues : elles sont en plus du budget).
func _spent(queue: Array) -> Dictionary:
	var by_type := {}
	for e: Dictionary in queue:
		if not bool(e["elite"]):
			by_type[e["type"]] = float(by_type.get(e["type"], 0.0)) + WaveComposer.cost_of(str(e["type"]), types)
	return by_type


func _sum(d: Dictionary) -> float:
	var t := 0.0
	for k in d:
		t += float(d[k])
	return t


## F1 + F1b : 12 + 1,3 × (w − 1) + 0,05 × max(w − 6, 0)².
func test_budget_waves_1_8_20_solo_matches_f1() -> void:
	assert_float(WaveComposer.budget(1, cfg)).is_equal_approx(12.0, 0.001)
	assert_float(WaveComposer.budget(6, cfg)).is_equal_approx(18.5, 0.001)
	assert_float(WaveComposer.budget(8, cfg)).is_equal_approx(21.3, 0.001)
	assert_float(WaveComposer.budget(20, cfg)).is_equal_approx(46.5, 0.001)


func test_compose_1000_waves_10_spends_budget_within_shares() -> void:
	var b := WaveComposer.budget(10, cfg)
	var seen := {}
	var violations := 0
	for i in 1000:
		var spent := _spent(_compose(10, "", 1000 + i))
		var total := _sum(spent)
		if total > b + 0.001 or total <= b - 1.0:
			violations += 1
		for t: String in cfg["type_max_share"]:
			if float(spent.get(t, 0.0)) > float(cfg["type_max_share"][t]) * b + 0.001:
				violations += 1
		for t in spent:
			seen[t] = true
	assert_int(violations).is_equal(0)
	for t in WaveComposer.unlocked_types(10, cfg, types):
		assert_bool(seen.has(t)).override_failure_message("type jamais tiré : %s" % t).is_true()


func test_compose_early_waves_respects_unlock_waves() -> void:
	for i in 200:
		for e: Dictionary in _compose(1, "", i):
			assert_str(str(e["type"])).is_equal("faucheur")
		for e: Dictionary in _compose(3, "", i):
			assert_str(str(e["type"])).is_not_equal("petard")
			assert_str(str(e["type"])).is_not_equal("tank")
		for e: Dictionary in _compose(5, "", i):
			assert_str(str(e["type"])).is_not_equal("tank")


func test_horde_only_faucheurs_and_petards_with_bigger_budget() -> void:
	var b := WaveComposer.budget(8, cfg) * 1.3
	for i in 200:
		var spent := _spent(_compose(8, "horde", i))
		for t in spent:
			assert_array(["faucheur", "petard"]).contains([t])
		assert_float(_sum(spent)).is_between(b - 1.0 + 0.001, b + 0.001)


func test_fireworks_puts_sixty_percent_in_petards_rest_faucheurs() -> void:
	var b := WaveComposer.budget(8, cfg)
	for i in 100:
		var spent := _spent(_compose(8, "feu_artifice", i))
		assert_float(float(spent.get("petard", 0.0))).is_between(0.6 * b - 1.0, 0.6 * b + 0.001)
		assert_float(float(spent.get("faucheur", 0.0)) + float(spent.get("petard", 0.0))).is_greater(b - 1.0)
		assert_int(spent.size()).is_less_equal(2)


func test_guard_half_tanks_rest_tireurs_budget_09() -> void:
	var b := WaveComposer.budget(10, cfg) * 0.9
	for i in 100:
		var spent := _spent(_compose(10, "garde", i))
		assert_float(float(spent.get("tank", 0.0))).is_between(0.5 * b - 3.0, 0.5 * b + 0.001)
		assert_float(float(spent.get("tireur", 0.0))).is_greater(0.0)
		for t in spent:
			assert_array(["tank", "tireur"]).contains([t])
		assert_float(_sum(spent)).is_between(b - 1.5, b + 0.001)


func test_hunt_halves_budget() -> void:
	var b := WaveComposer.budget(10, cfg) * 0.5
	for i in 50:
		assert_float(_sum(_spent(_compose(10, "chasse", i)))).is_between(b - 1.0 + 0.001, b + 0.001)


func test_compose_same_seed_same_queue() -> void:
	assert_array(_compose(12, "", 99)).is_equal(_compose(12, "", 99))
