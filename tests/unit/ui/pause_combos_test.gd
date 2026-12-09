extends GdUnitTestSuite
## Menu pause > « Combos » (demande de Juan David, 2026-12-07) : la liste des combos du héros se lit dans le menu.
## Données : `combo_help` de chaque fiche `assets/data/heroes/*.json` (name, input, effect).

const PauseMenu := preload("res://src/ui/pause_menu.gd")
const HEROES := ["fantassin", "severe", "breche", "demain_9"]


func _hero(id: String) -> Dictionary:
	var f := FileAccess.open("res://assets/data/heroes/%s.json" % id, FileAccess.READ)
	return JSON.parse_string(f.get_as_text())


func test_each_hero_lists_all_its_combos() -> void:
	for id in HEROES:
		var hero := _hero(id)
		var lines := PauseMenu.combo_lines(hero)
		assert_int(lines.size()).is_greater_equal(8)
		var names: Array = lines.map(func(e: Dictionary) -> String: return str(e["name"]))
		# Chaque coup nommé du bloc `combos` figure dans la liste (sauf les noms de charge secondaires).
		for key: String in hero["combos"]:
			var v: Variant = hero["combos"][key]
			if v is Dictionary and v.has("name") and key != "charge":
				assert_bool(names.has(v["name"])).override_failure_message("%s : « %s » absent" % [id, v["name"]]).is_true()
		for e in lines:
			assert_str(str(e["input"])).is_not_empty()
			assert_str(str(e["effect"])).is_not_empty()


func test_combo_lines_ignores_missing_or_bad_data() -> void:
	assert_int(PauseMenu.combo_lines({}).size()).is_equal(0)
	assert_int(PauseMenu.combo_lines({"combo_help": "x"}).size()).is_equal(0)
	assert_int(PauseMenu.combo_lines({"combo_help": [{"name": ""}, 3, {"name": "A"}]}).size()).is_equal(1)


func test_combos_button_opens_the_panel() -> void:
	var pause: CanvasLayer = auto_free(PauseMenu.new())
	add_child(pause)
	await get_tree().process_frame
	var btn: Button = pause.find_child("CombosButton", true, false)
	assert_object(btn).is_not_null()
	btn.pressed.emit()
	assert_bool((pause.get("_combos") as Control).visible).is_true()
	assert_bool((pause.get("_main") as Control).visible).is_false()
