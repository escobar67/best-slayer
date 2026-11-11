extends GdUnitTestSuite
## Story combat-et-degats/003 : AttackRunner (GDD Combat F3, F4 ; CA-04, CA-05 partie logique).

const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")
const CombatMath := preload("res://src/gameplay/combat/combat_math.gd")


func _phases(a: int, b: int, c: int) -> Array[int]:
	var out: Array[int] = [a, b, c]
	return out


func _timeline(r: RefCounted, ticks: int) -> Array:
	var out := []
	for i in ticks:
		out.append(r.step())
	return out


func test_combo_hit_plays_windup_active_recovery_in_ticks() -> void:  # CA-04 : coups 1 et 2 = 3/3/8
	var r := AttackRunner.new()
	r.start(_phases(3, 3, 8), 140.0)
	var W := AttackRunner.Phase.WINDUP
	var A := AttackRunner.Phase.ACTIVE
	var R := AttackRunner.Phase.RECOVERY
	var expected := [W, W, W, A, A, A, R, R, R, R, R, R, R, R, AttackRunner.Phase.IDLE]
	assert_array(_timeline(r, 15)).is_equal(expected)


func test_finisher_lasts_twenty_ticks() -> void:  # CA-04 : finisher 6/4/10
	var r := AttackRunner.new()
	r.start(CombatMath.attack_phases(true, 1.0), 140.0)
	var busy := 0
	for i in 40:
		r.step()
		if r.is_busy():
			busy += 1
	assert_int(busy).is_equal(20)


func test_attack_speed_scales_phases() -> void:  # F3 : max(1, arrondi(base / attack_speed))
	var p := CombatMath.attack_phases(false, 2.0)
	assert_array(p).is_equal([2, 2, 4])  # 1,5 → 2 (arrondi), 1,5 → 2, 4
	var slow := CombatMath.attack_phases(false, 0.1)  # plancher 0,3
	assert_array(slow).is_equal([10, 10, 27])


func test_sweep_sectors_cover_140_degrees_right_to_left() -> void:  # F4
	assert_vector(AttackRunner.sector(1, 3, 140.0)).is_equal_approx(Vector2(-70, -70 + 140.0 / 3.0), Vector2(0.001, 0.001))
	assert_vector(AttackRunner.sector(3, 3, 140.0)).is_equal_approx(Vector2(70 - 140.0 / 3.0, 70), Vector2(0.001, 0.001))


func test_second_hit_sweeps_the_other_way() -> void:  # F4 : inversé pour le coup 2
	assert_vector(AttackRunner.sector(1, 3, 140.0, true)).is_equal_approx(Vector2(70, 70 - 140.0 / 3.0), Vector2(0.001, 0.001))


func test_active_index_counts_active_ticks() -> void:
	var r := AttackRunner.new()
	r.start(_phases(2, 3, 1), 140.0)
	var idx := []
	for i in 6:
		r.step()
		idx.append(r.active_index())
	assert_array(idx).is_equal([0, 0, 1, 2, 3, 0])


func test_registry_hits_a_target_once_per_attack_and_resets_on_start() -> void:  # CA-05 : une touche par cible
	var r := AttackRunner.new()
	var target := RefCounted.new()
	r.start(_phases(1, 3, 1), 140.0)
	assert_bool(r.registry.try_register(target)).is_true()
	assert_bool(r.registry.try_register(target)).is_false()
	r.start(_phases(1, 3, 1), 140.0)
	assert_bool(r.registry.try_register(target)).is_true()


func test_cancel_returns_to_idle() -> void:  # annulation par dash
	var r := AttackRunner.new()
	r.start(_phases(3, 3, 8), 140.0)
	r.step()
	r.cancel()
	assert_bool(r.is_busy()).is_false()
	assert_int(r.step()).is_equal(AttackRunner.Phase.IDLE)
