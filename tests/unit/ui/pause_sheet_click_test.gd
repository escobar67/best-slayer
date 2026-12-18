extends GdUnitTestSuite
## Pause v3 (bug signalé par Juan David le 2026-12-15) : les entrées du menu, déplacées dans la colonne de gauche de la
## fiche (pause_sheet.gd), ne recevaient aucun clic. Le CenterContainer plein écran qui porte les sous-écrans (options,
## combos, confirmation) est dessiné AU-DESSUS de la fiche et gardait les clics (Container = MOUSE_FILTER_PASS : un
## clic remonte aux parents, jamais aux frères dessous).
## Sans écran (--headless), la souris simulée ne bouge pas (position toujours 0, 0) : le test refait donc la recherche
## du contrôle sous la souris comme Godot (`Viewport._gui_find_control_at_pos` : enfants du dernier au premier, enfant
## avant parent, premier contrôle visible non IGNORE qui contient le point) et vérifie que c'est bien le bouton.

const PauseMenu := preload("res://src/ui/pause_menu.gd")


## Contrôle qui reçoit un clic en `pos` (coordonnées du CanvasLayer) sous `node`, ou null.
func _control_at(node: Node, pos: Vector2) -> Control:
	var c := node as Control
	if c != null and not c.visible:
		return null
	for i in range(node.get_child_count() - 1, -1, -1):
		var hit := _control_at(node.get_child(i), pos)
		if hit != null:
			return hit
	if c == null or c.mouse_filter == Control.MOUSE_FILTER_IGNORE:
		return null
	var local := c.get_global_transform_with_canvas().affine_inverse() * pos
	return c if Rect2(Vector2.ZERO, c.size).has_point(local) else null


func test_every_pause_entry_is_the_control_under_the_mouse() -> void:
	# Arrange : menu de pause v3 affiché (sans partie)
	var pause: CanvasLayer = auto_free(PauseMenu.new())
	add_child(pause)
	await get_tree().process_frame
	assert_object(pause.get("sheet")).override_failure_message("pause v3 désactivée (hud.json > forged_hud)").is_not_null()
	(pause.get("_root") as Control).visible = true
	pause.call("_show", pause.get("_main"))
	await get_tree().process_frame
	await get_tree().process_frame
	var buttons: Array[Button] = []
	for c in (pause.get("_main") as Control).get_children():
		if c is Button and (c as Button).is_visible_in_tree():
			buttons.append(c)
	assert_int(buttons.size()).is_greater_equal(5)
	for b in buttons:
		# Act : contrôle sous le centre du bouton
		var hit := _control_at(pause, b.get_global_transform_with_canvas() * (b.size * 0.5))
		# Assert
		assert_object(hit).override_failure_message("« %s » : le clic va à %s" % [b.text,
				hit.get_path() if hit != null else "rien"]).is_same(b)


## Le « vieux rond » au centre de l'écran de pause (retour de Juan David du 2026-12-15) : la plaque du centre, vidée
## depuis que le menu vit dans la fiche, restait visible et dessinait son cadre au milieu de l'écran.
func test_main_pause_screen_hides_the_empty_centre_plate() -> void:
	# Arrange
	var pause: CanvasLayer = auto_free(PauseMenu.new())
	add_child(pause)
	await get_tree().process_frame
	(pause.get("_root") as Control).visible = true
	var plate := pause.get("_centre_plate") as Control
	# Act + Assert : écran principal -> plaque cachée ; sous-écran (options) -> plaque visible
	pause.call("_show", pause.get("_main"))
	assert_bool(plate.visible).override_failure_message("plaque vide visible sur l'écran principal").is_false()
	pause.call("_show", pause.get("_options"))
	assert_bool(plate.visible).is_true()
