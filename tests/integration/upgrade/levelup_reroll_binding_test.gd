# Régression audit point 30 : en solo, la relance suit l'action d'entrée `offer_reroll` (remappable) et l'aide
# affiche les touches réellement liées, pas « R / Y » écrit dans la traduction.
extends GdUnitTestSuite

const Arena := preload("res://src/levels/arena/arena.tscn")
const Rng := preload("res://src/core/rng.gd")
const SettingsModel := preload("res://src/core/settings_model.gd")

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


func _label(slot: String) -> String:
	var settings := get_node_or_null(^"/root/Settings")
	if settings == null:
		return SettingsModel.label_of(SettingsModel.action_info("offer_reroll").get(slot, {}))
	return str(settings.call("binding_label", "offer_reroll", slot))


func _open_offer() -> void:
	player.emit_signal("leveled_up", 2)
	ui.set("_is_unlocked", true)


func test_offer_reroll_action_rerolls_in_solo() -> void:
	_open_offer()
	var before := int(server.call("rerolls_left"))
	var ev := InputEventAction.new()
	ev.action = &"offer_reroll"
	ev.pressed = true
	ui.call("_input", ev)
	assert_int(int(server.call("rerolls_left"))).is_equal(before - 1)


func test_gamepad_binding_of_offer_reroll_rerolls_in_solo() -> void:
	_open_offer()
	var before := int(server.call("rerolls_left"))
	var ev := InputEventJoypadButton.new()
	ev.button_index = JOY_BUTTON_DPAD_UP   # liaison manette par défaut de `offer_reroll` (settings_model.gd)
	ev.pressed = true
	ui.call("_input", ev)
	assert_int(int(server.call("rerolls_left"))).is_equal(before - 1)


func test_reroll_texts_show_bound_keys() -> void:
	_open_offer()
	var bound := "%s / %s" % [_label("kb"), _label("pad")]
	assert_str((ui.get("_reroll_button") as Button).text).contains(bound)
	await get_tree().process_frame
	assert_str((ui.get("_hint") as Label).text).contains(bound)
