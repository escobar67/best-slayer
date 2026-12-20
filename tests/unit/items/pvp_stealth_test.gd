extends GdUnitTestSuite
## Cape de fumée et règle P-Furtif (`pvp_stealth.gd`, audit objets-rancune 2026-12-13 n° 4) : règles pures.

const PvpStealth := preload("res://src/gameplay/items/pvp_stealth.gd")


func test_trigger_needs_item_dash_hard_hit_and_cooldown() -> void:
	assert_bool(PvpStealth.can_trigger(true, true, false, 100, 100)).is_true()
	assert_bool(PvpStealth.can_trigger(false, true, false, 100, 0)).is_false()   # sans la cape
	assert_bool(PvpStealth.can_trigger(true, false, false, 100, 0)).is_false()   # pas en dash
	assert_bool(PvpStealth.can_trigger(true, true, true, 100, 0)).is_false()     # zone douce
	assert_bool(PvpStealth.can_trigger(true, true, false, 99, 100)).is_false()   # recharge en cours


func test_hidden_only_from_far_enemies() -> void:
	assert_bool(PvpStealth.hidden(true, false, 9.0, 4.0)).is_true()
	assert_bool(PvpStealth.hidden(true, false, 3.0, 4.0)).is_false()   # à portée : pleinement visible
	assert_bool(PvpStealth.hidden(true, true, 9.0, 4.0)).is_false()    # allié
	assert_bool(PvpStealth.hidden(false, false, 9.0, 4.0)).is_false()


func test_view_alpha_is_never_fully_invisible() -> void:
	assert_float(PvpStealth.view_alpha(true, false, 9.0, 4.0, 0.15, 0.55)).is_equal(0.15)
	assert_float(PvpStealth.view_alpha(true, false, 3.0, 4.0, 0.15, 0.55)).is_equal(1.0)
	assert_float(PvpStealth.view_alpha(true, true, 9.0, 4.0, 0.15, 0.55)).is_equal(0.55)
	assert_float(PvpStealth.view_alpha(false, false, 9.0, 4.0, 0.15, 0.55)).is_equal(1.0)


func test_data_keeps_a_visible_silhouette() -> void:
	var p := PvpStealth.params()
	assert_float(float(p["stealth_visible_alpha"])).is_greater(0.0)
	assert_float(float(p["stealth_s"])).is_equal(1.0)
	assert_float(float(p["cooldown_s"])).is_equal(8.0)
