extends GdUnitTestSuite
## Réanimation par un allié (GDD Multijoueur PVE M3 à M5, F10, CA-10) — fonctions pures de revive_rules.gd.

const ReviveRules := preload("res://src/gameplay/match/revive_rules.gd")
const GameData := preload("res://src/core/game_data.gd")

## Durée de référence de CA-10 : 3 s = 180 ticks ; pause d'un coup : 0,5 s = 30 ticks.
const DURATION := 180
const PAUSE := 30


func _run(state: Dictionary, ticks: int, in_radius: Array) -> Dictionary:
	var st := state
	for i in ticks:
		st = ReviveRules.step(st, in_radius, {}, PAUSE, false)
	return st


## Ticks nécessaires pour relever, en appelant `hit_at` (tick → coups) à chaque tick.
func _ticks_to_revive(in_radius_at: Callable, hits_at: Callable, limit := 2000) -> int:
	var st := ReviveRules.new_state(DURATION)
	for t in limit:
		st = ReviveRules.step(st, in_radius_at.call(t), hits_at.call(t), PAUSE, false)
		if bool(st["done"]):
			return t + 1
	return -1


func test_duration_is_three_seconds_then_grows_and_caps_at_six() -> void:
	var rcfg := ReviveRules.config(GameData.get_domain("arena_waves"))
	assert_float(ReviveRules.duration_seconds(rcfg, 0)).is_equal_approx(3.0, 0.0001)
	assert_float(ReviveRules.duration_seconds(rcfg, 1)).is_equal_approx(4.5, 0.0001)
	assert_float(ReviveRules.duration_seconds(rcfg, 2)).is_equal_approx(6.0, 0.0001)   # 3e réanimation → 6 s
	assert_float(ReviveRules.duration_seconds(rcfg, 5)).is_equal_approx(6.0, 0.0001)   # plafond


func test_data_block_matches_gdd_tuning_knobs() -> void:
	var rcfg := ReviveRules.config(GameData.get_domain("arena_waves"))
	assert_float(float(rcfg["radius"])).is_equal_approx(2.5, 0.0001)
	assert_float(ReviveRules.health_ratio(rcfg)).is_equal_approx(0.5, 0.0001)
	assert_float(float(rcfg["invuln"])).is_equal_approx(2.0, 0.0001)
	assert_float(float(rcfg["hit_pause"])).is_equal_approx(0.5, 0.0001)


func test_one_rescuer_three_seconds_in_radius_revives() -> void:
	var ticks := _ticks_to_revive(func(_t: int) -> Array: return [2], func(_t: int) -> Dictionary: return {})
	assert_int(ticks).is_equal(DURATION)


func test_two_rescuers_are_not_faster() -> void:
	var ticks := _ticks_to_revive(func(_t: int) -> Array: return [2, 3], func(_t: int) -> Dictionary: return {})
	assert_int(ticks).is_equal(DURATION)


func test_hit_on_rescuer_at_two_seconds_pauses_half_a_second() -> void:
	# CA-10 : un coup reçu à 2 s → retour à 3,5 s
	var ticks := _ticks_to_revive(func(_t: int) -> Array: return [2],
		func(t: int) -> Dictionary: return {2: 1} if t == 120 else {})
	assert_int(ticks).is_equal(DURATION + PAUSE)


func test_each_hit_adds_its_own_pause() -> void:
	var ticks := _ticks_to_revive(func(_t: int) -> Array: return [2],
		func(t: int) -> Dictionary: return {2: 1} if t == 60 or t == 61 else {})
	assert_int(ticks).is_equal(DURATION + 2 * PAUSE)


func test_hit_on_someone_else_does_not_pause() -> void:
	var ticks := _ticks_to_revive(func(_t: int) -> Array: return [2],
		func(t: int) -> Dictionary: return {3: 1} if t == 60 else {})
	assert_int(ticks).is_equal(DURATION)


func test_leaving_radius_resets_counter_to_zero() -> void:
	# Arrange : 2 s dans le rayon
	var st := _run(ReviveRules.new_state(DURATION), 120, [2])
	assert_int(int(st["progress"])).is_equal(120)
	# Act : le sauveteur sort du rayon un tick
	st = ReviveRules.step(st, [], {}, PAUSE, false)
	# Assert : compteur à 0, puis 3 s pleines à nouveau
	assert_int(int(st["progress"])).is_equal(0)
	st = _run(st, DURATION - 1, [2])
	assert_bool(bool(st["done"])).is_false()
	st = _run(st, 1, [2])
	assert_bool(bool(st["done"])).is_true()


func test_rescuer_swap_restarts_from_zero() -> void:
	var st := _run(ReviveRules.new_state(DURATION), 120, [2, 3])
	assert_int(int(st["rescuer"])).is_equal(2)
	st = ReviveRules.step(st, [3], {}, PAUSE, false)   # le sauveteur compté part, l'autre reste
	assert_int(int(st["rescuer"])).is_equal(3)
	assert_int(int(st["progress"])).is_equal(1)   # repart de 0, et ce tick compte déjà pour le nouveau sauveteur


func test_boss_phase_lock_freezes_without_reset() -> void:
	var st := _run(ReviveRules.new_state(DURATION), 60, [2])
	for i in 90:
		st = ReviveRules.step(st, [2], {}, PAUSE, true)
	assert_int(int(st["progress"])).is_equal(60)


func test_in_range_is_measured_on_the_ground() -> void:
	assert_bool(ReviveRules.in_range(Vector3(2.4, 5.0, 0.0), Vector3.ZERO, 2.5)).is_true()
	assert_bool(ReviveRules.in_range(Vector3(2.6, 0.0, 0.0), Vector3.ZERO, 2.5)).is_false()
