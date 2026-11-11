extends GdUnitTestSuite
## Story vagues-004 — GDD Vagues & apparitions F5 (plafond), F7 (coop), R15 (plafond global). CA-06, CA-12.

const GameData := preload("res://src/core/game_data.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const WaveSchedule := preload("res://src/gameplay/waves/wave_schedule.gd")

var cfg: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("arena_waves")


func test_solo_cap_at_0_10_20_minutes_is_6_18_30() -> void:
	assert_int(WaveSchedule.max_alive(0.0, 1, 1.0, cfg)).is_equal(6)
	assert_int(WaveSchedule.max_alive(10.0, 1, 1.0, cfg)).is_equal(18)
	assert_int(WaveSchedule.max_alive(20.0, 1, 1.0, cfg)).is_equal(30)
	assert_int(WaveSchedule.max_alive(35.0, 1, 1.0, cfg)).is_equal(30)


func test_four_heroes_at_20_minutes_hits_global_cap_60() -> void:
	assert_int(WaveSchedule.max_alive(20.0, 4, 1.0, cfg)).is_equal(60)


func test_horde_multiplies_cap_but_never_above_60() -> void:
	assert_int(WaveSchedule.max_alive(20.0, 1, 1.5, cfg)).is_equal(45)
	assert_int(WaveSchedule.max_alive(20.0, 2, 1.5, cfg)).is_equal(60)


func test_three_heroes_wave_1_budget_264_cap_13_gem_scale() -> void:
	assert_float(WaveComposer.budget(1, cfg) * WaveComposer.coop_scale(3, cfg)).is_equal_approx(26.4, 0.001)
	assert_int(WaveSchedule.max_alive(0.0, 3, 1.0, cfg)).is_equal(13)
	assert_float(WaveSchedule.xp_scale(1.0, 3, cfg)).is_equal_approx(1.0 / 2.2, 0.0001)


func test_spawn_room_counts_alive_and_announced_never_negative() -> void:
	assert_int(WaveSchedule.spawn_room(18, 10, 3)).is_equal(5)
	assert_int(WaveSchedule.spawn_room(6, 5, 3)).is_equal(0)


func test_cap_never_exceeded_over_a_simulated_minute() -> void:
	# Simulation : un groupe de 4 max toutes les 0,7 s, aucun ennemi ne meurt
	var alive := 0
	var announced := 0
	for step in 90:
		var cap := WaveSchedule.max_alive(float(step) * 0.7 / 60.0, 1, 1.0, cfg)
		var group := mini(4, WaveSchedule.spawn_room(cap, alive, announced))
		announced += group
		alive += announced  # les annonces se résolvent au pas suivant
		announced = 0
		assert_int(alive).is_less_equal(cap)
