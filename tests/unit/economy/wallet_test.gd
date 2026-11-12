extends GdUnitTestSuite
## Couvre : GDD Monnaies & matériaux (n° 20) règles 1, 4, 6, 8 ; CA-01, CA-02, CA-04.
## Story : production/epics/monnaies-et-materiaux/story-001-donnees-et-wallet.md

const Wallet := preload("res://src/gameplay/economy/wallet.gd")

const CONFIG := {
	"order": ["gold", "ferrite", "bones"],
	"resources": {
		"gold": {"short": "or", "cap": 100, "overflow_xp": 0.05},
		"ferrite": {"short": "ferrite", "cap": 5, "overflow_xp": 3},
		"bones": {"short": "os de rouille", "cap": 5, "overflow_xp": 8},
	},
	"start": {"gold": 40, "ferrite": 1},
}


func test_new_wallet_holds_the_starting_endowment() -> void:
	var wallet := Wallet.new(CONFIG)
	assert_array(wallet.ids()).is_equal(["gold", "ferrite", "bones"])
	assert_int(wallet.amount("gold")).is_equal(40)
	assert_int(wallet.amount("ferrite")).is_equal(1)
	assert_int(wallet.amount("bones")).is_equal(0)
	assert_int(wallet.earned("gold")).is_equal(0)


func test_earn_below_cap_credits_everything_and_returns_no_surplus() -> void:
	var wallet := Wallet.new(CONFIG)
	var surplus := wallet.earn({"gold": 13, "bones": 1})
	assert_dict(surplus).is_empty()
	assert_int(wallet.amount("gold")).is_equal(53)
	assert_int(wallet.amount("bones")).is_equal(1)
	assert_int(wallet.earned("gold")).is_equal(13)


func test_earn_above_cap_returns_surplus_converted_to_xp() -> void:  # CA-04
	var wallet := Wallet.new(CONFIG)
	var surplus := wallet.earn({"gold": 100, "ferrite": 6})
	assert_int(wallet.amount("gold")).is_equal(100)
	assert_int(wallet.amount("ferrite")).is_equal(5)
	assert_dict(surplus).is_equal({"gold": 40, "ferrite": 2})
	# 40 × 0,05 + 2 × 3 = 8 XP
	assert_int(wallet.overflow_xp(surplus)).is_equal(8)
	assert_int(wallet.overflow_xp({})).is_equal(0)
	assert_int(wallet.overflow_xp({"gold": 1})).is_equal(1)


func test_earn_ignores_unknown_resources_and_negative_amounts() -> void:
	var wallet := Wallet.new(CONFIG)
	assert_dict(wallet.earn({"gems": 5, "gold": -10})).is_empty()
	assert_int(wallet.amount("gold")).is_equal(40)
	assert_int(wallet.amount("gems")).is_equal(0)


func test_spend_above_balance_is_refused_with_a_reason() -> void:  # CA-02
	var wallet := Wallet.new(CONFIG)
	var answer := wallet.spend({"gold": 64, "ferrite": 2})
	assert_bool(answer["ok"]).is_false()
	assert_str(answer["reason"]).is_equal("Il manque 24 or et 1 ferrite")
	assert_int(wallet.amount("gold")).is_equal(40)
	assert_int(wallet.amount("ferrite")).is_equal(1)
	assert_bool(wallet.can_afford({"gold": 64})).is_false()


func test_spend_is_all_or_nothing_when_one_resource_is_missing() -> void:
	var wallet := Wallet.new(CONFIG)
	var answer := wallet.spend({"gold": 10, "bones": 1})
	assert_str(answer["reason"]).is_equal("Il manque 1 os de rouille")
	assert_int(wallet.amount("gold")).is_equal(40)


func test_spend_within_balance_debits_exactly() -> void:
	var wallet := Wallet.new(CONFIG)
	var answer := wallet.spend({"gold": 40, "ferrite": 1})
	assert_bool(answer["ok"]).is_true()
	assert_str(answer["reason"]).is_empty()
	assert_int(wallet.amount("gold")).is_equal(0)
	assert_int(wallet.amount("ferrite")).is_equal(0)
	assert_int(wallet.earned("gold")).is_equal(0)


func test_spend_refuses_unknown_resources_and_negative_costs() -> void:
	var wallet := Wallet.new(CONFIG)
	assert_str(wallet.spend({"gems": 1})["reason"]).is_equal("Ressource inconnue : gems")
	assert_str(wallet.spend({"gold": -5})["reason"]).is_equal("Coût invalide")
	assert_int(wallet.amount("gold")).is_equal(40)


func test_clear_empties_every_resource_at_match_end() -> void:  # CA-01
	var wallet := Wallet.new(CONFIG)
	wallet.earn({"gold": 20, "bones": 2})
	wallet.clear()
	for id: String in wallet.ids():
		assert_int(wallet.amount(id)).is_equal(0)
	assert_int(wallet.earned("gold")).is_equal(20)


func test_snapshot_restore_round_trip_keeps_amounts_and_earned_totals() -> void:
	var wallet := Wallet.new(CONFIG)
	wallet.earn({"gold": 7, "bones": 1})
	var saved := wallet.snapshot()
	var other := Wallet.new(CONFIG)
	other.restore(saved)
	assert_dict(other.amounts()).is_equal(wallet.amounts())
	assert_int(other.earned("gold")).is_equal(7)


func test_restore_clamps_values_and_drops_unknown_resources() -> void:
	var wallet := Wallet.new(CONFIG)
	wallet.restore({"amounts": {"gold": 99999, "ferrite": -3, "gems": 4}})
	assert_int(wallet.amount("gold")).is_equal(100)
	assert_int(wallet.amount("ferrite")).is_equal(0)
	assert_int(wallet.amount("gems")).is_equal(0)
