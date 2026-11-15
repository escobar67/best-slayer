extends GdUnitTestSuite
## La Faille — règles pures (GDD Événements aléatoires, « La Faille » : R-F1, R-F2, R-F3 ; CA-F1, CA-F2, CA-F3).

const RiftRules := preload("res://src/gameplay/events/rift_rules.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const CFG := {
	"modes": ["complete", "tranche"], "from_wave": 2, "chance": 0.35, "pity": 3, "max_per_match": 2,
	"decision_time": 12.0, "budget_mult": 1.4, "health_mult": 1.25, "damage_mult": 1.15, "elite_bonus": 0.2,
}


func test_not_before_from_wave_nor_before_a_boss_nor_when_busy() -> void:
	var st := RiftRules.new_state()
	assert_bool(RiftRules.eligible(CFG, "complete", 1, false, false, st)).is_false()
	assert_bool(RiftRules.eligible(CFG, "complete", 2, true, false, st)).is_false()
	assert_bool(RiftRules.eligible(CFG, "complete", 2, false, true, st)).is_false()
	assert_bool(RiftRules.eligible(CFG, "entrainement", 2, false, false, st)).is_false()
	assert_bool(RiftRules.eligible(CFG, "complete", 2, false, false, st)).is_true()


func test_never_two_breaks_in_a_row_and_capped_per_match() -> void:
	var st := {"opened": 1, "dry": 0, "last_wave": 4}
	assert_bool(RiftRules.eligible(CFG, "complete", 5, false, false, st)).is_false()
	assert_bool(RiftRules.eligible(CFG, "complete", 6, false, false, st)).is_true()
	st["opened"] = 2
	assert_bool(RiftRules.eligible(CFG, "complete", 8, false, false, st)).is_false()


func test_pity_forces_a_rift_after_dry_breaks() -> void:
	var never := CFG.duplicate()
	never["chance"] = 0.0
	var st := RiftRules.new_state()
	var rng := GameRng.new(1)
	var opened_at := -1
	for w in range(2, 10):
		if RiftRules.should_open(never, "complete", w, false, false, st, rng):
			opened_at = w
			break
	assert_int(opened_at).is_equal(5)   # pauses 2, 3, 4 sans Faille → garantie à la 4e pause éligible
	assert_int(int(st["opened"])).is_equal(1)
	assert_int(int(st["dry"])).is_equal(0)


func test_same_seed_same_rifts() -> void:
	var runs: Array = []
	for r in 2:
		var st := RiftRules.new_state()
		var rng := GameRng.new(99)
		var waves: Array = []
		for w in range(1, 20):
			if RiftRules.should_open(CFG, "complete", w, false, false, st, rng):
				waves.append(w)
		runs.append(waves)
	assert_array(runs[0]).is_equal(runs[1])
	assert_bool((runs[0] as Array).is_empty()).is_false()


func test_rift_wave_cfg_raises_budget_and_elites_only_in_the_copy() -> void:
	var waves := {"budget_base": 12.0, "budget_growth": 1.3, "budget_growth_late": 0.05, "elite_base": 0.45}
	var out := RiftRules.wave_cfg(waves, CFG)
	assert_float(float(out["budget_base"])).is_equal_approx(16.8, 0.0001)
	assert_float(float(out["budget_growth"])).is_equal_approx(1.82, 0.0001)
	assert_float(float(out["budget_growth_late"])).is_equal_approx(0.07, 0.0001)
	assert_float(float(out["elite_base"])).is_equal_approx(0.65, 0.0001)
	assert_float(float(waves["budget_base"])).is_equal(12.0)


func test_break_is_longer_only_while_a_portal_waits() -> void:
	assert_float(RiftRules.break_time(6.0, CFG, true)).is_equal(12.0)
	assert_float(RiftRules.break_time(6.0, CFG, false)).is_equal(6.0)
