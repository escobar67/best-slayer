extends GdUnitTestSuite
## Lot 9 v2 : Puissance PvP, exécution, critique borné et jauge d'ultime entre héros (audit d'équilibrage du
## 2026-12-13, F-E1 à F-E3 et §4.4 ; scénarios T-01 à T-04, T-15). Règles pures de `pvp_combat_rules.gd`.

const Rules := preload("res://src/gameplay/pvp/pvp_combat_rules.gd")
const GameData := preload("res://src/core/game_data.gd")

## Réglages du document validé (table §5).
const DOC := {"power_soft_cap_k": 3.0, "power_floor": -0.75, "power_includes_cadence": true, "crit_chance_max": 0.5,
	"execution_bonus_max": 1.25, "read_dodge_damage_bonus": 0.25, "ult_damage_mult": 1.25}


func test_power_adds_every_bonus_then_one_diminishing_return() -> void:
	# T-01 : +1,0 (add) et un ×2 (mult) → B = 2 → ×2,20 (le PvE donnerait ×3,5)
	assert_float(Rules.power_factor(2.0, 0.0, DOC)).is_equal_approx(2.2, 0.0001)
	# T-03 : bornes
	assert_float(Rules.power_factor(1000.0, 0.0, DOC)).is_less(4.0)
	assert_float(Rules.power_factor(-2.0, 0.0, DOC)).is_equal_approx(0.25, 0.0001)


func test_cadence_is_inside_the_power_budget() -> void:
	# exemple « ×2 dégâts, ×2 cadence » sur un coup de combo : DPS ×2,2, chaque coup ×1,1
	assert_float(Rules.power_factor(1.0, 1.0, DOC)).is_equal_approx(1.1, 0.0001)
	# réglage coupé : la cadence sort du budget, le coup vaut power(1) = 1,75
	var off := DOC.duplicate()
	off["power_includes_cadence"] = false
	assert_float(Rules.power_factor(1.0, 1.0, off)).is_equal_approx(1.75, 0.0001)
	# une cadence sous la base ne gonfle pas le coup
	assert_float(Rules.power_factor(0.0, -0.5, DOC)).is_equal_approx(1.0, 0.0001)


func test_execution_bonus_is_small_and_bounded() -> void:
	assert_float(Rules.execution_factor(false, false, DOC)).is_equal(1.0)
	assert_float(Rules.execution_factor(true, false, DOC)).is_equal_approx(1.25, 0.0001)
	assert_float(Rules.execution_factor(true, true, DOC)).is_equal_approx(1.5625, 0.0001)
	var greedy := DOC.duplicate()
	greedy["read_dodge_damage_bonus"] = 0.5
	assert_float(Rules.execution_factor(true, false, greedy)).is_equal_approx(1.25, 0.0001)


func test_crit_chance_is_capped_by_dropping_extra_crits() -> void:
	# T-04 : chance 0,75 → 0,75 × 2/3 = 0,5
	assert_float(Rules.crit_keep_chance(0.75, DOC)).is_equal_approx(0.6667, 0.0001)
	assert_float(Rules.crit_keep_chance(0.5, DOC)).is_equal(1.0)
	assert_float(Rules.crit_keep_chance(0.15, DOC)).is_equal(1.0)
	assert_float(Rules.crit_keep_chance(0.0, DOC)).is_equal(1.0)


func test_ultimate_points_follow_the_share_of_health() -> void:
	# T-15 : 40 % des PV max → 10 points ; une vie → 25, à tout niveau de PV
	assert_float(Rules.ult_points(80.0, 200.0, 0.04)).is_equal_approx(10.0, 0.0001)
	assert_float(Rules.ult_points(900.0, 900.0, 0.04)).is_equal_approx(25.0, 0.0001)
	assert_float(Rules.ult_points(0.0, 200.0, 0.04)).is_equal(0.0)
	assert_float(Rules.ult_points(50.0, 200.0, 0.0)).is_equal(0.0)


func test_removed_keys_are_gone_from_live_config() -> void:
	var cfg: Dictionary = GameData.get_domain("pvp").get("combat", {})
	for key: String in ["i_frames_per_attacker", "dash_cooldown_floor_after_dash_s", "dash_cooldown_floor_min_s", "read_dodge_refill_respects_floor"]:
		assert_bool(cfg.has(key)).override_failure_message("clé retirée encore présente : %s" % key).is_false()
	for key: String in ["power_includes_cadence", "crit_chance_max", "ult_gain_per_hp_share_dealt", "ult_gain_per_hp_share_taken",
			"ult_monster_gain_mult", "heal_wound_mult", "heal_wound_time_s", "last_breath_per_life", "last_breath_recharge_s",
			"fractional_health", "guard_damage_mult", "dash_cooldown_floor_mult", "ult_keep_on_death", "capped_feedback"]:
		assert_bool(cfg.has(key)).override_failure_message("clé lue par le code absente : %s" % key).is_true()
