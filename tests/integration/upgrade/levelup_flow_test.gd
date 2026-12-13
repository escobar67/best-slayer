# Intégration : écran d'amélioration ↔ MatchServer (GDD Écran d'amélioration CA-01, CA-04, CA-06 ; story ecran-d-amelioration-002).
extends GdUnitTestSuite

const Arena := preload("res://src/levels/arena/arena.tscn")
const Rng := preload("res://src/core/rng.gd")

var arena: Node
var server: Node
var ui: Node
var player: Node


func before_test() -> void:
	Settings.gameplay["offer_reserve"] = false   # ce test couvre l'ouverture immédiate du solo (la réserve est testée à part)
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")
	ui = arena.get_node("LevelUpUI")
	player = get_tree().get_first_node_in_group("player")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _unlock() -> void:
	ui.set("_is_unlocked", true)


func _items_owned() -> int:
	var total := 0
	for id: String in (player.get("inventory") as Dictionary):
		total += int(player.get("inventory")[id])
	return total


func test_level_up_in_solo_opens_and_pauses_then_resumes_after_choice() -> void:
	player.emit_signal("leveled_up", 2)
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(get_tree().paused).is_true()
	assert_bool(bool(server.get("offer_open"))).is_true()
	_unlock()
	ui.call("_pick", 0)
	assert_bool(bool(ui.get("_open"))).is_false()
	assert_bool(get_tree().paused).is_false()
	assert_int(_items_owned()).is_equal(1)


func test_two_level_ups_chain_with_counter_title() -> void:
	player.emit_signal("leveled_up", 2)
	player.emit_signal("leveled_up", 3)
	var title: Label = ui.get("_title")
	assert_str(title.text).is_equal("NIVEAU 2 !  (1/2)")
	_unlock()
	ui.call("_pick", 1)
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_str(title.text).is_equal("NIVEAU 3 !  (2/2)")
	assert_bool(get_tree().paused).is_true()
	_unlock()
	ui.call("_pick", 0)
	assert_bool(get_tree().paused).is_false()
	assert_int(_items_owned()).is_equal(2)


func test_choice_sent_twice_is_applied_once_by_the_server() -> void:
	player.emit_signal("leveled_up", 2)
	var model: RefCounted = ui.get("model")
	var offer_id := int(model.current["id"])
	_unlock()
	ui.call("_pick", 0)
	var again: Dictionary = server.call("request_offer_choice", 1, offer_id, 0)
	assert_bool(again["ok"]).is_false()
	assert_str(again["reason"]).is_equal("already_resolved")
	assert_int(_items_owned()).is_equal(1)


func test_last_reroll_pressed_twice_rerolls_once_and_disables_button() -> void:
	(server.get("rerolls") as RefCounted).call("set_remaining", 1, 1)
	var answers := []
	server.connect("offer_request_resolved", func(_s: int, _id: int, kind: String, ok: bool, _r: String) -> void:
		if kind == "reroll":
			answers.append(ok))
	player.emit_signal("leveled_up", 2)
	_unlock()
	ui.call("_reroll")
	ui.call("_reroll")
	assert_array(answers).is_equal([true, false])
	assert_int(int(server.call("rerolls_left"))).is_equal(0)
	await get_tree().process_frame
	assert_bool((ui.get("_reroll_button") as Button).disabled).is_true()


func test_offer_is_drawn_by_the_server_with_three_cards() -> void:
	player.emit_signal("leveled_up", 2)
	var first: Array = (ui.get("_choices") as Array).map(func(i: Dictionary) -> String: return str(i.get("name", "")))
	assert_int(first.size()).is_equal(3)


func test_match_end_during_offer_closes_without_choice() -> void:
	player.emit_signal("leveled_up", 2)
	server.call("lose", "test")
	assert_bool(bool(ui.get("_open"))).is_false()
	assert_bool(bool(server.get("offer_open"))).is_false()
	_unlock()
	ui.call("_pick", 0)
	assert_int(_items_owned()).is_equal(0)


func test_hud_reroll_counter_reads_server_state() -> void:
	var rerolls: RefCounted = server.get("rerolls")
	assert_int(int(rerolls.call("remaining", 1))).is_equal(int(server.call("rerolls_total")))
	server.set("rerolls_used", 2)
	assert_int(int(server.call("rerolls_left"))).is_equal(int(server.call("rerolls_total")) - 2)
	assert_dict(server.call("snapshot")).contains_key_value("rerolls_used", 2)
