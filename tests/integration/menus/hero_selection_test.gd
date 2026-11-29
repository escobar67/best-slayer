extends GdUnitTestSuite
## Couvre : écran de lancement refait (2026-11-15) — choisir un héros montre son modèle 3D en grand et remplit sa
## fiche (nom, rôle, style, présentation, stats, kit) ; « Lancer » reprend son nom. Présentation seulement.
## GDD : design/gdd/menus-et-hub.md (écran de lancement)

const Roster := preload("res://src/gameplay/player/hero_roster.gd")


func _open_menu() -> Control:
	var menu: Control = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	menu.call("_open_launch")
	await await_idle_frame()
	return menu


func test_selecting_each_hero_fills_its_sheet_and_model() -> void:
	var menu := await _open_menu()
	var previous_hero: String = MatchSettings.hero
	for id: String in Roster.IDS:
		menu.call("_select_hero", id)
		await await_idle_frame()
		var view: PanelContainer = menu.get("_sheet_view")
		var data := Roster.data(id)
		assert_str(view.get("name_label").text).is_equal(str(data["name"]))
		assert_str(view.get("role_label").text).is_equal(str(data["role"]).to_upper())
		assert_str(view.get("style_label").text).is_not_empty()
		var medals: Dictionary = view.get("medallions")
		for piece: String in ["attack", "skill", "passive", "ultimate"]:
			assert_bool(medals.has(piece)).is_true()
			view.call("_aim", piece)   # la capacité visée s'affiche : nom et description
			assert_str(view.get("caption_name").text).is_equal(str(data[piece]["name"]))
			assert_str(view.get("caption_desc").text).is_equal(tr("hero.%s.%s" % [id, piece]))
		assert_bool(is_instance_valid(menu.get("_preview_model"))).is_true()
		assert_str((menu.get("_launch_button") as Button).text).contains(str(data["name"]))
	menu.call("_select_hero", previous_hero)


func test_dragging_on_the_hero_turns_it() -> void:
	var menu := await _open_menu()
	var press := InputEventMouseButton.new()
	press.button_index = MOUSE_BUTTON_LEFT
	press.pressed = true
	menu.call("_on_stage_input", press)
	var move := InputEventMouseMotion.new()
	move.relative = Vector2(100, 0)
	menu.call("_on_stage_input", move)
	assert_float(float(menu.get("_drag_yaw"))).is_greater(0.5)
	var release := InputEventMouseButton.new()
	release.button_index = MOUSE_BUTTON_LEFT
	release.pressed = false
	menu.call("_on_stage_input", release)
	assert_bool(bool(menu.get("_dragging"))).is_false()


func test_seed_error_clears_when_editing_or_reentering_settings() -> void:
	var menu := await _open_menu()
	menu.call("_enter_settings")
	var field: LineEdit = menu.get("_seed_edit")
	var error: Label = menu.get("_seed_error")
	field.text = "BS-000"
	menu.call("_play", "tranche")
	assert_bool(error.visible).is_true()

	field.text = "BSoleil"
	field.text_changed.emit(field.text)
	assert_bool(error.visible).is_false()

	field.text = "BS-000"
	menu.call("_play", "tranche")
	assert_bool(error.visible).is_true()
	menu.call("_enter_hero")
	menu.call("_enter_settings")
	assert_bool(error.visible).is_false()
