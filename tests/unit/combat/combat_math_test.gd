# Epic Combat : calculs purs (CA-01, 02, 03, 04, 06, 07, 08, 10 du GDD Combat & dégâts)
extends GdUnitTestSuite

const C := preload("res://src/gameplay/combat/combat_math.gd")


func test_plain_hit() -> void:  # CA-01
	assert_int(C.resolve_damage(10, 1.0, false, 2.0, 0.0, 0.0, true)).is_equal(10)


func test_zero_base_emits_nothing() -> void:  # CA-01
	assert_int(C.resolve_damage(0, 1.0, false, 2.0, 0.0, 0.0, true)).is_equal(0)


func test_rounding_to_zero_gives_one() -> void:  # CA-01
	assert_int(C.resolve_damage(1, 0.1, false, 2.0, 0.0, 0.0, true)).is_equal(1)


func test_crit_uses_crit_damage_stat() -> void:  # CA-09 Stats
	assert_int(C.resolve_damage(10, 1.0, true, 2.5, 0.0, 0.0, true)).is_equal(25)


func test_rouillard_physical_resistance() -> void:  # CA-03
	assert_int(C.resolve_damage(20, 1.0, false, 2.0, 0.15, 0.0, true)).is_equal(17)


func test_armor_only_for_physical_and_capped() -> void:  # CA-03
	assert_int(C.resolve_damage(100, 1.0, false, 2.0, 0.0, 100.0, true)).is_equal(50)
	assert_int(C.resolve_damage(100, 1.0, false, 2.0, 0.0, 100.0, false)).is_equal(100)
	assert_int(C.resolve_damage(100, 1.0, false, 2.0, 0.0, 9999.0, true)).is_equal(40)


func test_weakness_increases_damage() -> void:
	assert_int(C.resolve_damage(20, 1.0, false, 2.0, -0.25, 0.0, false)).is_equal(25)


func test_invulnerable_dead_or_allied_targets_ignore_hits() -> void:  # CA-02, CA-09
	assert_bool(C.can_be_hit(true, false, false)).is_false()
	assert_bool(C.can_be_hit(false, true, false)).is_false()
	assert_bool(C.can_be_hit(false, false, true)).is_false()
	assert_bool(C.can_be_hit(false, false, false)).is_true()


func test_attack_phases_at_normal_speed() -> void:  # CA-04
	assert_array(C.attack_phases(false, 1.0)).contains_exactly([3, 3, 8])
	assert_array(C.attack_phases(true, 1.0)).contains_exactly([22, 4, 14])


func test_attack_speed_scales_phases_with_minimum_of_one_tick() -> void:  # CA-04
	assert_array(C.attack_phases(false, 2.0)).contains_exactly([2, 2, 4])
	assert_int(C.phase_ticks(1, 3.0)).is_equal(1)
	assert_int(C.phase_ticks(3, 0.0)).is_equal(10)  # vitesse plancher 0,3


func test_knockback_distance_of_finisher() -> void:
	assert_float(C.knockback_distance(12.0, 0.0)).is_equal_approx(2.4, 0.0001)


func test_interruption_rule() -> void:  # CA-06
	assert_bool(C.interrupts(12.0, 0.0, false)).is_true()
	assert_bool(C.interrupts(12.0, 0.16, false)).is_true()
	assert_bool(C.interrupts(12.0, 0.2, false)).is_false()
	assert_bool(C.interrupts(12.0, 0.0, true)).is_false()


func test_hero_invulnerability_counts_from_impact() -> void:  # CA-07
	assert_int(C.hero_invulnerable_until(100)).is_equal(136)
	assert_int(C.STUN_TICKS).is_equal(15)


func test_reflected_projectile_damage() -> void:  # CA-08
	assert_float(C.reflected_damage(8.0, 1.5)).is_equal_approx(24.0, 0.0001)


func test_hitstop_never_shortens() -> void:  # CA-10
	assert_int(C.hitstop_end(120, 100, 3)).is_equal(120)
	assert_int(C.hitstop_end(100, 100, 5)).is_equal(105)
