extends GdUnitTestSuite
## Solo avec réserve (option « Niveaux en réserve ») : un niveau gagné ne ouvre pas l'offre et ne met pas en pause ; la touche
## d'offre l'ouvre ensuite.

const Arena := preload("res://src/levels/arena/arena.tscn")

var arena: Node
var ui: Node


func before_test() -> void:
	Settings.gameplay["offer_reserve"] = true
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	ui = arena.get_node("LevelUpUI")


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_level_up_waits_in_reserve_without_pausing() -> void:
	# Act
	ui.call("_on_leveled_up", 2)
	await get_tree().process_frame
	# Assert
	assert_bool(bool(ui.call("is_offer_open"))).is_false()
	assert_bool(get_tree().paused).is_false()
	assert_int(int(ui.call("pending_count"))).is_equal(1)
