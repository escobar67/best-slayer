# Intégration : offres en attente hors solo (GDD Écran d'amélioration R1, R6, CA-02 ; story ecran-d-amelioration-004).
# Depuis le plan multijoueur E05 (2026-11-21), la partie est une vraie coop à 2 héros (MatchServer.team_mode « coop ») :
# l'ancien drapeau d'interface `force_multiplayer` n'existe plus, la réserve est tenue par le serveur, et après un choix
# l'offre suivante s'affiche aussitôt (GDD Multijoueur PVE, Améliorations, règle 8, AM-07 ; avant : l'écran se fermait).
extends GdUnitTestSuite

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const LevelUpUI := preload("res://src/ui/levelup_ui.gd")

var fixture: RefCounted
var arena: Node
var server: Node
var ui: Node
var player: Node


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", Fixture.party(1, 1, false), "coop")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)
	ui = arena.get_node("LevelUpUI")
	player = arena.get_node("Player")


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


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
	server.emit_signal("hero_died", player)
	await get_tree().process_frame
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(get_tree().paused).is_false()


func test_choice_in_multiplayer_shows_next_offer_at_once() -> void:
	player.emit_signal("leveled_up", 2)
	player.emit_signal("leveled_up", 3)
	_press(LevelUpUI.open_action())
	assert_str((ui.get("_queue_label") as Label).text).contains("1")
	ui.set("_is_unlocked", true)
	ui.call("_pick", 0)
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_str((ui.get("_title") as Label).text).contains("(2/2)")
	assert_int(int(server.call("pending_offers", 1))).is_equal(1)
