extends GdUnitTestSuite
## Intégration : toutes les transactions de ressources passent par MatchServer.
## Couvre : GDD Monnaies & matériaux (n° 20) règles 6 et 7 ; CA-01, CA-03, CA-04, CA-05.
## Story : production/epics/monnaies-et-materiaux/story-002-drops-et-autorite-serveur.md

const Arena := preload("res://src/levels/arena/arena.tscn")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

const SEED := 20261112

var arena: Node3D
var server: Node
var hero: Node3D


func before_test() -> void:
	_start_arena()


func _start_arena(seed_value := SEED) -> void:
	var previous_mode := MatchSettings.mode
	var previous_seed: int = MatchSettings.seed
	MatchSettings.mode = "complete"
	MatchSettings.seed = seed_value
	arena = Arena.instantiate()
	add_child(arena)
	MatchSettings.mode = previous_mode
	MatchSettings.seed = previous_seed
	server = arena.get_node("MatchServer")
	hero = arena.get_node("Player")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func test_wallet_starts_with_the_endowment_from_data() -> void:
	var start: Dictionary = GameData.get_domain("currencies")["start"]
	assert_int(server.wallet(1).amount("gold")).is_equal(int(start["gold"]))
	assert_int(server.wallet(1).amount("ferrite")).is_equal(int(start["ferrite"]))
	assert_int(server.wallet(1).amount("rift_dust")).is_equal(0)
	assert_int(server.forge_state()["gold"]).is_equal(server.wallet(1).amount("gold"))


func test_request_spend_debits_and_refuses_with_a_reason() -> void:  # CA-02
	var changes: Array = []
	server.wallet_changed.connect(func(slot: int) -> void: changes.append(slot))
	var ok: Dictionary = server.request_spend(1, {"gold": 30})
	assert_bool(ok["ok"]).is_true()
	assert_int(server.wallet(1).amount("gold")).is_equal(10)
	var refused: Dictionary = server.request_spend(1, {"gold": 30, "ash": 2})
	assert_bool(refused["ok"]).is_false()
	assert_str(refused["reason"]).is_equal("Il manque 20 or et 2 cendre")
	assert_int(server.wallet(1).amount("gold")).is_equal(10)
	assert_array(changes).is_equal([1])


func test_client_cannot_spend_or_grant_without_the_server() -> void:  # CA-05
	Rng.authority_override = 0
	var spend: Dictionary = server.request_spend(1, {"gold": 10})
	var gain: Dictionary = server.grant(1, {"gold": 500, "rift_dust": 3})
	assert_bool(spend["ok"]).is_false()
	assert_str(spend["reason"]).is_not_empty()
	assert_bool(gain["ok"]).is_false()
	assert_int(server.wallet(1).amount("gold")).is_equal(40)
	assert_int(server.wallet(1).amount("rift_dust")).is_equal(0)
	assert_dict(server.roll_drops("boss", 5)).is_empty()


func test_grant_credits_new_materials_and_reports_the_gain() -> void:
	var seen: Array = []
	server.resource_gained.connect(func(slot: int, gains: Dictionary, xp: int) -> void: seen.append([slot, gains, xp]))
	var answer: Dictionary = server.grant(1, {"ash": 2, "sap": 1, "rift_dust": 1})
	assert_bool(answer["ok"]).is_true()
	assert_int(server.wallet(1).amount("ash")).is_equal(2)
	assert_int(server.wallet(1).amount("sap")).is_equal(1)
	assert_int(server.wallet(1).amount("rift_dust")).is_equal(1)
	assert_array(seen).is_equal([[1, {"ash": 2, "sap": 1, "rift_dust": 1}, 0]])


func test_gain_above_cap_is_converted_to_xp() -> void:  # CA-04
	var cfg: Dictionary = GameData.get_domain("currencies")["resources"]["rift_dust"]
	var cap := int(cfg["cap"])
	server.grant(1, {"rift_dust": cap})
	var xp_before := int(hero.get("xp")) + _xp_of_levels()
	var answer: Dictionary = server.grant(1, {"rift_dust": 2})
	assert_int(server.wallet(1).amount("rift_dust")).is_equal(cap)
	assert_dict(answer["surplus"]).is_equal({"rift_dust": 2})
	assert_int(answer["xp"]).is_equal(ceili(2 * float(cfg["overflow_xp"])))
	assert_int(int(hero.get("xp")) + _xp_of_levels()).is_greater(xp_before)


func test_same_seed_gives_the_same_drops_and_leaves_item_offers_untouched() -> void:  # CA-03
	var first := _drop_sequence()
	var offer_after_drops: Array = server.open_offer(1)["items"]
	arena.queue_free()
	await get_tree().process_frame
	_start_arena()
	var offer_without_drops: Array = server.open_offer(1)["items"]
	var second := _drop_sequence()
	assert_array(second).is_equal(first)
	assert_array(_ids(offer_after_drops)).is_equal(_ids(offer_without_drops))
	arena.queue_free()
	await get_tree().process_frame
	_start_arena(SEED + 7)
	assert_array(_drop_sequence()).is_not_equal(first)


func test_elite_and_boss_drop_the_new_materials() -> void:
	var elite: Dictionary = server.roll_drops("elite", 3, "incendiaire")
	assert_int(int(elite["gold"])).is_equal(14)
	assert_int(int(elite["ferrite"])).is_equal(1)
	assert_int(int(elite["ash"])).is_equal(1)
	assert_int(int(server.roll_drops("elite", 3, "instable")["sap"])).is_equal(1)
	var boss: Dictionary = server.roll_drops("boss", 10)
	assert_int(int(boss["rift_dust"])).is_equal(1)
	assert_int(int(boss["bones"])).is_equal(1)


func test_wallet_survives_a_server_snapshot_and_restore() -> void:
	server.grant(1, {"gold": 25, "sap": 3, "rift_dust": 1})
	var saved: Dictionary = server.snapshot()
	server.request_spend(1, {"gold": 60, "sap": 3})
	server.restore(saved)
	assert_int(server.wallet(1).amount("gold")).is_equal(65)
	assert_int(server.wallet(1).amount("sap")).is_equal(3)
	assert_int(server.wallet(1).amount("rift_dust")).is_equal(1)
	assert_int(server.wallet(1).earned("gold")).is_equal(25)


func test_resources_expire_at_match_end_and_transactions_close() -> void:  # CA-01
	server.grant(1, {"gold": 200, "ash": 4, "rift_dust": 2})
	server.lose("test")
	for id: String in server.wallet(1).ids():
		assert_int(server.wallet(1).amount(id)).is_equal(0)
	assert_bool(server.grant(1, {"gold": 10})["ok"]).is_false()
	assert_bool(server.request_spend(1, {})["ok"]).is_false()
	assert_int(server.wallet(1).amount("gold")).is_equal(0)


func test_new_match_starts_again_from_the_endowment() -> void:  # CA-01, pilier 6
	server.grant(1, {"gold": 500, "bones": 3})
	arena.queue_free()
	await get_tree().process_frame
	_start_arena()
	assert_int(server.wallet(1).amount("gold")).is_equal(40)
	assert_int(server.wallet(1).amount("bones")).is_equal(0)


func _drop_sequence() -> Array:
	var out: Array = []
	for i in 150:
		out.append(server.roll_drops("normal", 1 + i % 6))
	out.append(server.roll_drops("boss", 10))
	return out


func _ids(items: Array) -> Array:
	return items.map(func(item: Dictionary) -> String: return str(item.get("id", "")))


func _xp_of_levels() -> int:
	return int(hero.get("level")) * 100000
