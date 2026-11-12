extends GdUnitTestSuite
## Difficulté choisie au lancement (GDD Gestion de partie R5b) et montée de fin de partie (Vagues F1b, F8).

const GameData := preload("res://src/core/game_data.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const WaveSchedule := preload("res://src/gameplay/waves/wave_schedule.gd")

var cfg: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("arena_waves")


func test_levels_are_listed_in_data_order() -> void:
	assert_array(DifficultyRules.ids(cfg)).contains_exactly(["normal", "difficile", "cauchemar"])


func test_normal_leaves_the_tuned_game_untouched() -> void:
	var normal := DifficultyRules.apply(cfg, "normal")
	assert_float(WaveComposer.budget(8, normal)).is_equal_approx(WaveComposer.budget(8, cfg), 0.0001)
	assert_int(WaveSchedule.max_alive(10.0, 1, 1.0, normal)).is_equal(WaveSchedule.max_alive(10.0, 1, 1.0, cfg))
	assert_int(int(normal["solo_respawns"])).is_equal(2)
	assert_float(WaveComposer.damage_multiplier(1, normal)).is_equal(1.0)


func test_nightmare_means_one_life_and_far_more_enemies_from_wave_one() -> void:
	var hard := DifficultyRules.apply(cfg, "cauchemar")
	var level := DifficultyRules.level(cfg, "cauchemar")
	assert_int(int(hard["solo_respawns"])).is_equal(0)
	assert_float(WaveComposer.budget(1, hard)).is_equal_approx(WaveComposer.budget(1, cfg) * float(level["budget_mult"]), 0.0001)
	assert_bool(WaveSchedule.max_alive(0.0, 1, 1.0, hard) > WaveSchedule.max_alive(0.0, 1, 1.0, cfg)).is_true()
	assert_float(WaveComposer.health_multiplier(1, hard)).is_equal_approx(float(level["enemy_health_mult"]), 0.0001)


func test_alive_cap_never_exceeds_the_performance_budget() -> void:
	var hard := DifficultyRules.apply(cfg, "cauchemar")
	assert_int(WaveSchedule.max_alive(30.0, 4, 1.5, hard)).is_less_equal(int(cfg["max_alive_cap"]))


func test_unknown_level_falls_back_to_default() -> void:
	assert_str(DifficultyRules.resolve(cfg, "inconnu")).is_equal("normal")
	assert_str(str(DifficultyRules.apply(cfg, "")["difficulty"])).is_equal("normal")


func test_harder_levels_only_grow() -> void:
	var previous := DifficultyRules.level(cfg, "normal")
	for id in ["difficile", "cauchemar"]:
		var level := DifficultyRules.level(cfg, id)
		for key in ["budget_mult", "alive_mult", "enemy_health_mult", "enemy_damage_mult"]:
			assert_float(float(level[key])).is_greater_equal(float(previous[key]))
		assert_int(int(level["respawns"])).is_less_equal(int(previous["respawns"]))
		previous = level


## F8 : les dégâts des ennemis montent avec les vagues ; F1b : PV et budget accélèrent après late_from_wave.
func test_late_waves_grow_faster_than_early_ones() -> void:
	assert_float(WaveComposer.damage_multiplier(1, cfg)).is_equal(1.0)
	assert_float(WaveComposer.damage_multiplier(20, cfg)).is_equal_approx(1.0 + 19.0 * float(cfg["damage_growth_per_wave"]), 0.0001)
	var early := WaveComposer.health_multiplier(6, cfg) - WaveComposer.health_multiplier(5, cfg)
	var late := WaveComposer.health_multiplier(20, cfg) - WaveComposer.health_multiplier(19, cfg)
	assert_bool(late > early).is_true()
	assert_float(WaveComposer.late_square(5, cfg)).is_equal(0.0)
