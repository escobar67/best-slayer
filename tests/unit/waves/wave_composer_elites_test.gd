extends GdUnitTestSuite
## Story vagues-002 — GDD Vagues & apparitions : F3 (nombre d'Élites), R5 (Élites en fin de file), R12 (PV).
## CA-04, CA-11.

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")

var cfg: Dictionary
var ecfg: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("arena_waves")
	ecfg = GameData.get_domain("enemies")


func _compose(w: int, special: String, seed: int) -> Array:
	return WaveComposer.compose(w, special, 1, cfg, ecfg, GameRng.new(seed), GameRng.new(seed * 31 + 1))


func test_elite_expectation_wave_10_solo_is_072() -> void:
	assert_float(WaveComposer.elite_expectation(10, 1, cfg)).is_equal_approx(0.72, 0.0001)
	assert_float(WaveComposer.elite_expectation(2, 1, cfg)).is_equal(0.0)


func test_10000_waves_10_average_072_elites() -> void:
	var total := 0
	for i in 10000:
		for e: Dictionary in _compose(10, "", i):
			if bool(e["elite"]):
				total += 1
	assert_float(float(total) / 10000.0).is_between(0.70, 0.74)


func test_waves_1_and_2_have_no_elite() -> void:
	for i in 500:
		for w in [1, 2]:
			for e: Dictionary in _compose(w, "", i):
				assert_bool(bool(e["elite"])).is_false()


func test_elites_sit_in_last_40_percent_of_queue() -> void:
	var checked := 0
	for i in 2000:
		var queue := _compose(14, "", i)
		var normals := 0
		for e: Dictionary in queue:
			if not bool(e["elite"]):
				normals += 1
		var before := 0
		for e: Dictionary in queue:
			if bool(e["elite"]):
				checked += 1
				assert_float(float(before)).is_greater_equal(0.6 * float(normals) - 0.0001)
			else:
				before += 1
	assert_int(checked).is_greater(1000)


func test_elite_hunt_opens_with_two_extra_elites() -> void:
	for i in 200:
		var queue := _compose(8, "chasse", i)
		assert_bool(bool(queue[0]["elite"])).is_true()
		assert_bool(bool(queue[1]["elite"])).is_true()


func test_elites_have_unlocked_type_and_affix() -> void:
	var affixes: Array = (ecfg["elite"]["affixes"] as Dictionary).keys()
	for i in 500:
		for e: Dictionary in _compose(4, "", i):
			if bool(e["elite"]):
				assert_array(affixes).contains([e["affix"]])
				assert_array(WaveComposer.unlocked_types(4, cfg, ecfg["types"])).contains([e["type"]])


func test_health_wave_11_gdd_value_gives_66_and_330() -> void:
	# Valeur du GDD (0,12) : cas limite où le nombre exact est le sujet du test (CA-11)
	var gdd_cfg := {"health_growth_per_wave": 0.12}
	var base := float(ecfg["types"]["faucheur"]["health"])
	var hp := base * WaveComposer.health_multiplier(11, gdd_cfg)
	assert_float(hp).is_equal_approx(66.0, 0.001)
	assert_float(hp * float(ecfg["elite"]["health_mult"])).is_equal_approx(330.0, 0.001)


func test_health_multiplier_follows_data_growth() -> void:
	var g := float(cfg["health_growth_per_wave"])
	assert_float(WaveComposer.health_multiplier(1, cfg)).is_equal(1.0)
	var late := float(cfg["health_growth_late"]) * pow(11.0 - float(cfg["late_from_wave"]), 2.0)
	assert_float(WaveComposer.health_multiplier(11, cfg)).is_equal_approx(1.0 + 10.0 * g + late, 0.0001)
