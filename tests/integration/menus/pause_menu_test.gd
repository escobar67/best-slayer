extends GdUnitTestSuite
## Couvre : GDD Menus & hub R7, CA-06 — solo en pleine vague : la pause fige le jeu, « Suspendre » est grisé avec
## « Disponible à la fin de la vague », « Abandonner » et « Retour au hub » demandent confirmation.

const Arena := preload("res://src/levels/arena/arena.tscn")
const PauseMenu := preload("res://src/ui/pause_menu.gd")
const Rng := preload("res://src/core/rng.gd")

var arena: Node3D
var director: Node3D
var server: Node
var pause: CanvasLayer


func before_test() -> void:
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	director = arena.get_node("WaveManager")
	server = arena.get_node("MatchServer")
	pause = arena.find_children("*", "CanvasLayer", true, false).filter(func(n: Node) -> bool:
		return n.get_script() == PauseMenu)[0]


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func _button(root: Node, text_part: String) -> Button:
	for b: Node in root.find_children("*", "Button", true, false):
		if (b as Button).text.contains(text_part) and (b as Button).is_visible_in_tree():
			return b as Button
	return null


func test_pause_mid_wave_freezes_and_greys_suspend() -> void:
	director.current_wave = 1
	director._enter(director.Phase.WAVE)
	pause.open()
	assert_bool(get_tree().paused).is_true()
	var suspend: Button = pause.get("_suspend_button")
	assert_bool(suspend.disabled).is_true()
	assert_str(suspend.text).contains("Disponible à la fin de la vague")
	var t: int = server.tick
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_int(server.tick).is_equal(t)


func test_abandon_asks_confirmation_first() -> void:
	pause.open()
	_button(pause, "Abandonner la partie").pressed.emit()
	assert_str(server.result).is_empty()
	assert_bool((pause.get("_confirm") as Control).visible).is_true()
	_button(pause, "Non, continuer").pressed.emit()
	assert_str(server.result).is_empty()


func test_back_to_hub_asks_confirmation_first() -> void:
	pause.open()
	_button(pause, "Retour au hub").pressed.emit()
	await get_tree().process_frame
	assert_str(server.result).is_empty()
	var cancel := _button(pause, "Non, continuer")
	assert_object(cancel).is_not_null()
	cancel.pressed.emit()
	assert_str(server.result).is_empty()


func test_suspend_enabled_between_waves() -> void:
	director._enter(director.Phase.BREAK)
	pause.open()
	assert_bool((pause.get("_suspend_button") as Button).disabled).is_false()
	assert_str((pause.get("_suspend_button") as Button).text).is_equal("Suspendre et quitter")
