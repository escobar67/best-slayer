# Intégration : offres en attente hors solo (GDD Écran d'amélioration R1, R6, CA-02 ; story ecran-d-amelioration-004).
extends GdUnitTestSuite

const Arena := preload("res://src/levels/arena/arena.tscn")
const LevelUpUI := preload("res://src/ui/levelup_ui.gd")

var arena: Node
var ui: Node
var player: Node


func before_test() -> void:
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	ui = arena.get_node("LevelUpUI")
	ui.set("force_multiplayer", true)
	player = get_tree().get_first_node_in_group("player")


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _press(action: StringName) -> void:
	var ev := InputEventAction.new()
	ev.action = action
	ev.pressed = true
	ui.call("_input", ev)


func test_level_up_waits_with_counter_and_no_pause() -> void:
	player.emit_signal("leveled_up", 2)
	assert_bool(bool(ui.get("_open"))).is_false()
	assert_int(int(ui.call("pending_count"))).is_equal(1)
	assert_bool(get_tree().paused).is_false()


func test_open_action_opens_without_pause_and_escape_shelves_same_cards() -> void:
	player.emit_signal("leveled_up", 2)
	_press(LevelUpUI.open_action())
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(get_tree().paused).is_false()
	var first: Array = (ui.get("_choices") as Array).duplicate()
	_press(&"ui_cancel")
	assert_bool(bool(ui.get("_open"))).is_false()
	assert_int(int(ui.call("pending_count"))).is_equal(1)
	_press(LevelUpUI.open_action())
	assert_array(ui.get("_choices")).is_equal(first)


func test_pending_offer_opens_by_itself_when_the_hero_dies() -> void:
	player.emit_signal("leveled_up", 2)
	player.set("_dead", true)
	var server: Node = arena.get_node("MatchServer")
	server.emit_signal("hero_died", player)
	await get_tree().process_frame
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(get_tree().paused).is_false()


func test_choice_in_multiplayer_closes_and_keeps_next_offer_waiting() -> void:
	player.emit_signal("leveled_up", 2)
	player.emit_signal("leveled_up", 3)
	_press(LevelUpUI.open_action())
	assert_str((ui.get("_queue_label") as Label).text).contains("Offres en attente : 1")
	ui.set("_is_unlocked", true)
	ui.call("_pick", 0)
	assert_bool(bool(ui.get("_open"))).is_false()
	assert_int(int(ui.call("pending_count"))).is_equal(1)
