extends GdUnitTestSuite
## Audit 2026-11-15 : Échap dans le hub pour revenir au titre retire le hub de l'arbre pendant la touche ; le
## receveur d'Échap ne doit pas marquer la touche « traitée » sur une fenêtre qui n'existe plus (erreur de script).
## GDD : design/gdd/menus-et-hub.md

const Hub := preload("res://src/levels/hub/hub.gd")


func _escape() -> InputEventAction:
	var event := InputEventAction.new()
	event.action = "ui_cancel"
	event.pressed = true
	return event


func test_escape_that_removes_the_hub_from_the_tree_raises_no_error() -> void:
	var hub_stand_in: Node = auto_free(Node.new())
	add_child(hub_stand_in)
	var catcher: Node = Hub.EscapeCatcher.new()
	hub_stand_in.add_child(catcher)
	var calls := [0]
	catcher.set("on_cancel", func() -> bool:
		calls[0] += 1
		remove_child(hub_stand_in)   # comme change_scene_to_file : le hub quitte l'arbre tout de suite
		return true)
	catcher.call("_input", _escape())
	assert_int(calls[0]).is_equal(1)
	assert_bool(hub_stand_in.is_inside_tree()).is_false()

