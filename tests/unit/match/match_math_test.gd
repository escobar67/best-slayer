# Epic Gestion de partie : règles pures (CA-02, 04, 05, 08, 09, 10, 11, 12, 13)
extends GdUnitTestSuite

const M := preload("res://src/gameplay/match/match_math.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_wave_ends_on_clear_or_timeout() -> void:  # CA-02
	assert_bool(M.wave_should_end(40.0, 0)).is_true()
	assert_bool(M.wave_should_end(40.0, 5)).is_false()
	assert_bool(M.wave_should_end(65.0, 5)).is_true()


func test_boss_times() -> void:  # CA-03
	assert_bool(M.boss_due(599.0, 0)).is_false()
	assert_bool(M.boss_due(600.0, 0)).is_true()
	assert_bool(M.boss_due(1200.0, 1)).is_true()
	assert_bool(M.boss_due(9999.0, 2)).is_false()


func test_solo_lives() -> void:  # CA-04
	assert_bool(M.can_respawn_solo(0)).is_true()
	assert_bool(M.can_respawn_solo(1)).is_true()
	assert_bool(M.can_respawn_solo(2)).is_false()


func test_spawn_invulnerability_window() -> void:  # CA-05
	assert_bool(M.spawn_invulnerable(1000, 1119)).is_true()
	assert_bool(M.spawn_invulnerable(1000, 1120)).is_false()


func test_respawn_timer_frozen_by_offer() -> void:  # CA-07
	assert_int(M.advance_respawn(180, true)).is_equal(180)
	assert_int(M.advance_respawn(180, false)).is_equal(179)
	assert_int(M.advance_respawn(0, false)).is_equal(0)


func test_coop_respawn_formula() -> void:  # CA-08
	assert_float(M.coop_respawn_seconds(5.0)).is_equal_approx(7.5, 0.001)
	assert_float(M.coop_respawn_seconds(15.0)).is_equal_approx(12.5, 0.001)
	assert_float(M.coop_respawn_seconds(30.0)).is_equal_approx(20.0, 0.001)
	assert_float(M.coop_respawn_seconds(40.0)).is_equal_approx(20.0, 0.001)


func test_coop_respawn_formula_reads_data_block() -> void:  # CA-08, CA-17 (plan multijoueur E04b)
	# Arrange : valeurs de arena_waves.json > coop_respawn
	var c: Dictionary = GameData.get_domain("arena_waves").get("coop_respawn", {})
	var b := float(c.get("base", -1.0))
	var k := float(c.get("per_minute", -1.0))
	var cap := float(c.get("max", -1.0))
	# Act / Assert : 5 s à t = 0, 12,5 s à 15 min, 20 s au plafond
	assert_float(M.coop_respawn_seconds(0.0, b, k, cap)).is_equal_approx(5.0, 0.001)
	assert_float(M.coop_respawn_seconds(15.0, b, k, cap)).is_equal_approx(12.5, 0.001)
	assert_float(M.coop_respawn_seconds(60.0, b, k, cap)).is_equal_approx(20.0, 0.001)


func test_team_wipe_ignores_disconnected_heroes() -> void:  # M2
	assert_bool(M.team_wiped(["dead", "disconnected", "dead"])).is_true()
	assert_bool(M.team_wiped(["alive", "dead", "dead", "dead"])).is_false()


func test_pvp_respawn_formula() -> void:  # CA-10
	assert_float(M.pvp_respawn_seconds(8, 5.0)).is_equal_approx(12.3, 0.001)
	assert_float(M.pvp_respawn_seconds(16, 15.0)).is_equal_approx(20.1, 0.001)
	assert_float(M.pvp_respawn_seconds(30, 30.0)).is_equal_approx(30.0, 0.001)


func test_team_wipe() -> void:  # CA-09
	assert_bool(M.team_wiped(["dead", "dead", "respawning"])).is_false()
	assert_bool(M.team_wiped(["dead", "dead", "dead"])).is_true()
	assert_bool(M.team_wiped(["dead", "disconnected", "alive"])).is_false()
	assert_bool(M.team_wiped(["disconnected"])).is_false()


func test_victory_checked_before_defeat() -> void:  # CA-12
	assert_int(M.resolve_tick(true, true, 100.0)).is_equal(M.Outcome.VICTORY)
	assert_int(M.resolve_tick(false, true, 100.0)).is_equal(M.Outcome.DEFEAT)
	assert_int(M.resolve_tick(false, false, 100.0)).is_equal(M.Outcome.NONE)


func test_hard_cap_and_enrage() -> void:  # CA-13
	assert_float(M.enrage_multiplier(1800.0)).is_equal_approx(1.0, 0.001)
	assert_float(M.enrage_multiplier(1980.0)).is_equal_approx(1.3, 0.001)
	assert_int(M.resolve_tick(false, false, 2400.0)).is_equal(M.Outcome.DEFEAT)


func test_streak() -> void:  # F5
	assert_int(M.next_streak(0, 0.0, 10.0)).is_equal(1)
	assert_int(M.next_streak(5, 10.0, 14.0)).is_equal(6)
	assert_int(M.next_streak(5, 10.0, 14.5)).is_equal(1)
	assert_float(M.streak_damage_bonus(9)).is_equal(0.0)
	assert_float(M.streak_damage_bonus(12)).is_equal_approx(0.01, 0.0001)
	assert_float(M.streak_damage_bonus(500)).is_equal_approx(0.10, 0.0001)


func test_safe_point_filters_enemies_and_hazards() -> void:  # CA-11
	var cands := [
		{"index": 0, "pos": Vector3(8, 0, 0)},
		{"index": 1, "pos": Vector3(11, 0, 0)},
		{"index": 2, "pos": Vector3(0, 0, 11)},
	]
	var enemies := [Vector3.ZERO]
	assert_int(M.choose_safe_point(cands, enemies, [], [], Vector3.ZERO)).is_equal(1)
	assert_int(M.choose_safe_point(cands, enemies, [Vector3(11, 0, 1)], [], Vector3.ZERO)).is_equal(2)
	assert_int(M.choose_safe_point(cands, enemies, [], [Vector3(0, 0, 14)], Vector3.ZERO)).is_equal(2)


func test_safe_point_fallback_farthest_then_lowest_index() -> void:
	var cands := [{"index": 3, "pos": Vector3(5, 0, 0)}, {"index": 1, "pos": Vector3(0, 0, 5)}]
	assert_int(M.choose_safe_point(cands, [Vector3.ZERO], [], [], Vector3.ZERO)).is_equal(1)
