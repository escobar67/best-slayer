extends GdUnitTestSuite
## Économie de la Rancune et des envois du Débordement (audit d'équilibrage du 2026-12-13, section 3).

const GameData := preload("res://src/core/game_data.gd")
const Eco := preload("res://src/gameplay/pvp/pvp_economy.gd")

var cfg: Dictionary
var waves: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("pvp").get("modes", {}).get("debordement", {})
	waves = GameData.get_domain("arena_waves")


func test_scale_matches_the_audit_table() -> void:
	assert_float(Eco.scale(1, waves)).is_equal(1.0)
	assert_float(Eco.scale(5, waves)).is_equal_approx(1.43, 0.02)
	assert_float(Eco.scale(17, waves)).is_equal_approx(3.24, 0.03)


func test_send_prices_follow_the_scale() -> void:
	assert_int(Eco.send_price("pack", 1, cfg, waves)).is_equal(7)
	assert_int(Eco.send_price("pack", 5, cfg, waves)).is_equal(10)
	assert_int(Eco.send_price("pack", 17, cfg, waves)).is_equal(23)
	assert_int(Eco.send_price("miniboss", 9, cfg, waves)).is_equal(76)


func test_pack_size_grows_with_the_square_root() -> void:
	assert_int(Eco.send_units("pack", 1, cfg, waves)).is_equal(4)
	assert_int(Eco.send_units("pack", 17, cfg, waves)).is_equal(7)


func test_fresh_kills_pay_more_and_elites_are_worth_eight() -> void:
	assert_float(Eco.kill_rancune(2.0, false, 0.0, cfg)).is_equal_approx(3.2, 0.001)
	assert_float(Eco.kill_rancune(2.0, false, 6.0, cfg)).is_equal_approx(2.0, 0.001)
	assert_float(Eco.kill_rancune(2.0, true, 12.0, cfg)).is_equal_approx(16.0, 0.001)


func test_clean_wave_bonus_only_inside_the_window() -> void:
	assert_float(Eco.clean_wave_bonus(100.0, 20.0, cfg)).is_equal_approx(30.0, 0.001)
	assert_float(Eco.clean_wave_bonus(100.0, 26.0, cfg)).is_equal(0.0)


func test_sends_unlock_over_time() -> void:
	assert_bool(Eco.send_unlocked("pack", 89.0, cfg)).is_false()
	assert_bool(Eco.send_unlocked("pack", 90.0, cfg)).is_true()
	assert_bool(Eco.send_unlocked("champion", 179.0, cfg)).is_false()
	assert_bool(Eco.send_unlocked("miniboss", 360.0, cfg)).is_true()


func test_send_caps() -> void:
	# règle, sur des réglages d'essai : 5 envois par minute glissante, 12 envoyés vivants
	var caps := {"troll_max_per_60s": 5, "max_sent_alive": 12}
	assert_bool(Eco.send_allowed([1.0, 10.0, 20.0, 30.0, 40.0], 50.0, 4, caps)).is_false()
	assert_bool(Eco.send_allowed([1.0, 10.0, 20.0, 30.0, 40.0], 62.0, 4, caps)).is_true()
	assert_bool(Eco.send_allowed([], 100.0, 13, caps)).is_false()
	assert_bool(Eco.send_allowed([], 100.0, 12, caps)).is_true()
	# réglages livrés : le plafond d'envoyés vivants reste sous le plafond de vivants d'une moitié (30)
	assert_bool(Eco.send_allowed([], 100.0, int(cfg["max_sent_alive"]), cfg)).is_true()
	assert_bool(Eco.send_allowed([], 100.0, int(cfg["max_sent_alive"]) + 1, cfg)).is_false()
	assert_int(int(cfg["max_sent_alive"])).is_less(30)


func test_lead_tier_has_hysteresis() -> void:
	assert_int(Eco.lead_tier(12.0, 0, cfg)).is_equal(1)
	assert_int(Eco.lead_tier(8.0, 1, cfg)).is_equal(1)
	assert_int(Eco.lead_tier(5.0, 1, cfg)).is_equal(0)
	assert_int(Eco.lead_tier(30.0, 0, cfg)).is_equal(2)
	assert_int(Eco.lead_tier(22.0, 2, cfg)).is_equal(2)
	assert_int(Eco.lead_tier(19.0, 2, cfg)).is_equal(1)
	assert_float(Eco.lead_index(82.0, 70.0, 12.0, 11.0, cfg)).is_equal(16.0)


func test_bounty_is_capped_by_own_income() -> void:
	assert_float(Eco.bounty(1, 20.0, 0.0, 100.0, cfg)).is_equal_approx(10.0, 0.001)
	assert_float(Eco.bounty(2, 100.0, 0.0, 100.0, cfg)).is_equal_approx(30.0, 0.001)
	assert_float(Eco.bounty(2, 100.0, 28.0, 100.0, cfg)).is_equal_approx(2.0, 0.001)
	assert_float(Eco.bounty(0, 50.0, 0.0, 100.0, cfg)).is_equal(0.0)
