extends GdUnitTestSuite
## Intégration : compteurs du HUD, fiche Tab et statistique « Or gagné » du profil.
## Couvre : GDD Monnaies & matériaux (n° 20) règle 6, « UI Requirements », « Game Feel ».
## Story : production/epics/monnaies-et-materiaux/story-004-hud-et-profil.md

const Arena := preload("res://src/levels/arena/arena.tscn")
const Rng := preload("res://src/core/rng.gd")

var arena: Node3D
var server: Node
var bar: Control


func before_test() -> void:
	var previous_mode := MatchSettings.mode
	MatchSettings.mode = "complete"
	arena = Arena.instantiate()
	add_child(arena)
	MatchSettings.mode = previous_mode
	server = arena.get_node("MatchServer")
	bar = arena.get_node("HUD/ForgeShop").find_child("WalletBar", true, false) as Control


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func test_bar_shows_starting_resources_and_hides_unheld_materials() -> void:
	assert_str(bar.call("count_label", "gold").text).is_equal("40")
	assert_str(bar.call("count_label", "ferrite").text).is_equal("1")
	assert_bool(bar.call("count_label", "bones").visible).is_true()
	assert_bool(bar.call("count_label", "ash").visible).is_false()
	assert_bool(bar.call("count_label", "rift_dust").visible).is_false()


func test_bar_follows_gains_and_spending_of_every_resource() -> void:
	server.grant(1, {"gold": 13, "ash": 2, "rift_dust": 1})
	assert_str(bar.call("count_label", "gold").text).is_equal("53")
	assert_str(bar.call("count_label", "ash").text).is_equal("2")
	assert_bool(bar.call("count_label", "ash").visible).is_true()
	assert_bool(bar.call("count_label", "rift_dust").visible).is_true()
	server.request_spend(1, {"gold": 50, "ash": 2})
	assert_str(bar.call("count_label", "gold").text).is_equal("3")
	assert_bool(bar.call("count_label", "ash").visible).is_false()


func test_rare_gain_pulses_its_counter_and_common_gain_does_not() -> void:
	server.grant(1, {"gold": 5})
	assert_float(bar.call("count_label", "gold").scale.x).is_equal(1.0)
	server.grant(1, {"rift_dust": 1})
	assert_float(bar.call("count_label", "rift_dust").scale.x).is_greater(1.0)


func test_gain_at_cap_shows_the_discreet_overflow_message() -> void:
	server.grant(1, {"ferrite": 99})
	server.grant(1, {"ferrite": 2})
	var notice := bar.get("_notice") as Label
	assert_bool(notice.visible).is_true()
	assert_str(notice.text).contains("XP")


func test_gold_earned_is_added_to_the_profile_at_match_end() -> void:  # règle 6
	var before := int((ProfileService.profile["stats"] as Dictionary).get("gold_earned", 0))
	server.grant(1, {"gold": 120, "ash": 3})
	server.request_spend(1, {"gold": 100})
	server.lose("test")
	var after := int((ProfileService.profile["stats"] as Dictionary).get("gold_earned", 0))
	assert_int(after - before).is_equal(120)
	assert_int(server.wallet(1).amount("gold")).is_equal(0)
