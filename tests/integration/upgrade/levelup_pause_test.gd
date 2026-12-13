# Régression audit point 29 : en solo, le menu pause s'ouvre par-dessus l'écran d'amélioration, et le fermer ne
# relance pas le jeu tant que l'écran d'amélioration reste ouvert.
extends GdUnitTestSuite

const Arena := preload("res://src/levels/arena/arena.tscn")
const PauseMenu := preload("res://src/ui/pause_menu.gd")
const Rng := preload("res://src/core/rng.gd")

var arena: Node
var ui: Node
var pause: CanvasLayer
var player: Node


func before_test() -> void:
	Settings.gameplay["offer_reserve"] = false   # ce test couvre l'ouverture immédiate du solo (la réserve est testée à part)
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	ui = arena.get_node("LevelUpUI")
	player = get_tree().get_first_node_in_group("player")
	pause = arena.find_children("*", "CanvasLayer", true, false).filter(func(n: Node) -> bool:
		return n.get_script() == PauseMenu)[0]


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _cancel() -> InputEventAction:
	var ev := InputEventAction.new()
	ev.action = &"ui_cancel"
	ev.pressed = true
	return ev


func _key(code: Key) -> InputEventKey:
	var ev := InputEventKey.new()
	ev.physical_keycode = code
	ev.pressed = true
	return ev


func test_escape_on_solo_offer_opens_pause_menu() -> void:
	player.emit_signal("leveled_up", 2)
	pause.call("_input", _cancel())
	assert_bool(bool(pause.get("_open"))).is_true()
	assert_bool(get_tree().paused).is_true()


func test_closing_pause_over_offer_keeps_game_paused_until_choice() -> void:
	player.emit_signal("leveled_up", 2)
	pause.call("_input", _cancel())
	assert_bool(bool(pause.get("_open"))).is_true()
	pause.call("_input", _cancel())
	assert_bool(bool(pause.get("_open"))).is_false()
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(get_tree().paused).is_true()
	ui.set("_is_unlocked", true)
	ui.call("_pick", 0)
	assert_bool(get_tree().paused).is_false()


func test_offer_ignores_choice_keys_while_pause_menu_is_open() -> void:
	player.emit_signal("leveled_up", 2)
	ui.set("_is_unlocked", true)
	pause.call("_input", _cancel())
	ui.call("_input", _key(KEY_1))
	assert_bool(bool(ui.get("_open"))).is_true()
