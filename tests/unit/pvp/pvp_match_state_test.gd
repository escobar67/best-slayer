extends GdUnitTestSuite
## Compteurs du Débordement : Rancune, envois (refus et débits), palier de rattrapage, prime.

const GameData := preload("res://src/core/game_data.gd")
const State := preload("res://src/gameplay/pvp/pvp_match_state.gd")

var m: RefCounted


func before_test() -> void:
	m = State.new(GameData.get_domain("pvp")["modes"]["debordement"], GameData.get_domain("arena_waves"))


func test_kills_fill_the_team_pool() -> void:
	m.add_kill("rouge", 2.0, false, 0.0)
	assert_float(m.rancune["rouge"]).is_equal_approx(3.2, 0.001)
	assert_float(m.rancune["bleu"]).is_equal(0.0)


func test_send_is_locked_before_ninety_seconds() -> void:
	m.rancune["rouge"] = 100.0
	assert_str(m.try_send("rouge", "pack", 60.0, 1)["reason"]).is_equal("locked")


func test_send_needs_funds_then_debits_and_counts_units() -> void:
	assert_str(m.try_send("rouge", "pack", 100.0, 1)["reason"]).is_equal("funds")
	m.rancune["rouge"] = 20.0
	var r: Dictionary = m.try_send("rouge", "pack", 100.0, 1)
	assert_bool(r["ok"]).is_true()
	assert_float(m.rancune["rouge"]).is_equal(13.0)
	assert_int(m.sent_alive["bleu"]).is_equal(4)


func test_one_send_too_many_in_a_minute_is_refused() -> void:
	m.rancune["rouge"] = 1000.0
	var per_minute := int(m.cfg["troll_max_per_60s"])
	for i in per_minute:
		m.sent_alive["bleu"] = 0
		assert_bool(m.try_send("rouge", "pack", 100.0 + float(i), 1)["ok"]).is_true()
	m.sent_alive["bleu"] = 0
	assert_str(m.try_send("rouge", "pack", 100.0 + float(per_minute) + 1.0, 1)["reason"]).is_equal("cap")


func test_tiers_follow_the_lead_for_one_team_only() -> void:
	m.update_tiers(82.0, 55.0, 12.0, 11.0)
	assert_int(m.tier["rouge"]).is_equal(2)
	assert_int(m.tier["bleu"]).is_equal(0)


func test_bounty_goes_to_the_targeted_team_and_is_capped() -> void:
	m.add_kill("bleu", 100.0, false, 99.0)   # revenu propre de bleu : 100
	var paid: float = m.on_sent_killed("rouge", 1000.0, 2)
	assert_float(paid).is_equal_approx(30.0, 0.001)
	assert_float(m.rancune["bleu"]).is_equal_approx(130.0, 0.001)


func test_curses_and_gift_debit_rancune_without_counting_monsters() -> void:
	m.rancune["rouge"] = 500.0
	for kind: String in ["curse_fog", "curse_heavy", "gift"]:
		var r: Dictionary = m.try_send("rouge", kind, 400.0 + 20.0 * ["curse_fog", "curse_heavy", "gift"].find(kind), 1)
		assert_bool(bool(r["ok"])).is_true()
		assert_int(int(r["units"])).is_equal(0)
	assert_int(int(m.sent_alive["bleu"])).is_equal(0)
	# 15 + 15 + 5 à la vague 1
	assert_float(m.rancune["rouge"]).is_equal_approx(465.0, 0.001)


# Lot 1 (PVP-LOT1) : un envoyé sorti sans tueur libère sa place, sans prime, jamais sous zéro.
func test_release_sent_frees_one_place_without_bounty() -> void:
	m.rancune["rouge"] = 20.0
	m.try_send("rouge", "pack", 100.0, 1)
	var pool := float(m.rancune["bleu"])
	m.release_sent("rouge")
	assert_int(m.sent_alive["bleu"]).is_equal(3)
	assert_float(m.rancune["bleu"]).is_equal(pool)
	for i in 6:
		m.release_sent("rouge")
	assert_int(m.sent_alive["bleu"]).is_equal(0)
