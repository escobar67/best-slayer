extends GdUnitTestSuite
## Couvre : écran de crédits ouvert depuis l'accueil (mission du 2026-12-02) — bouton « Crédits » dans la ligne
## secondaire, ouverture et fermeture (Retour, Échap / B) avec retour du focus, mentions exigées affichées mot pour mot,
## licences complètes du moteur dépliées à la demande.

const Model := preload("res://src/ui/credits_model.gd")


func _menu() -> Node:
	var menu: Node = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	return menu


func _labels_text(root: Node) -> String:
	var parts := PackedStringArray()
	for l: Node in root.find_children("*", "Label", true, false):
		parts.append((l as Label).text)
	return "\n".join(parts)


func test_credits_button_sits_in_secondary_row() -> void:
	var menu := await _menu()
	var row := menu.find_child("ExtraRow", true, false)
	var button := menu.find_child("CreditsButton", true, false) as Button
	assert_object(button).is_not_null()
	assert_object(button.get_parent()).is_same(row)
	assert_str(button.text).is_equal("Crédits")


func test_credits_open_and_back_returns_focus_to_button() -> void:
	var menu := await _menu()
	var button := menu.find_child("CreditsButton", true, false) as Button
	var credits := menu.find_child("CreditsScreen", true, false) as Control
	assert_bool(credits.visible).is_false()
	button.pressed.emit()
	await await_idle_frame()
	assert_bool(credits.visible).is_true()
	assert_bool((menu.get("_main_box") as Control).visible).is_false()
	var back := credits.find_child("BackButton", true, false) as Button
	assert_bool(back.has_focus()).is_true()
	back.pressed.emit()
	await await_idle_frame()
	assert_bool(credits.visible).is_false()
	assert_bool((menu.get("_main_box") as Control).visible).is_true()
	assert_bool(button.has_focus()).is_true()


func test_cancel_action_closes_credits() -> void:
	var menu := await _menu()
	(menu.find_child("CreditsButton", true, false) as Button).pressed.emit()
	await await_idle_frame()
	var credits := menu.find_child("CreditsScreen", true, false) as Control
	var ev := InputEventAction.new()
	ev.action = &"ui_cancel"
	ev.pressed = true
	credits.call("_unhandled_input", ev)
	await await_idle_frame()
	assert_bool(credits.visible).is_false()


func test_every_required_notice_is_displayed_verbatim() -> void:
	var menu := await _menu()
	var credits := menu.find_child("CreditsScreen", true, false) as Control
	var shown := _labels_text(credits)
	for notice: String in Model.required_notices(Model.load_data()):
		assert_str(shown).override_failure_message("Mention non affichée : " + notice).contains(notice)


func test_engine_licenses_unfold_with_full_mit_text() -> void:
	var menu := await _menu()
	(menu.find_child("CreditsButton", true, false) as Button).pressed.emit()
	await await_idle_frame()
	var credits := menu.find_child("CreditsScreen", true, false) as Control
	var box := credits.find_child("EngineLicenses", true, false) as Control
	assert_int(box.get_child_count()).is_equal(0)   # construit seulement à la demande
	(credits.find_child("EngineLicensesButton", true, false) as Button).pressed.emit()
	await await_idle_frame()
	await await_idle_frame()
	assert_bool(bool(credits.call("engine_licenses_shown"))).is_true()
	var text := _labels_text(box)
	assert_str(text).contains("SIL OPEN FONT LICENSE Version 1.1")
	assert_str(text).contains("Copyright (c) 2012, Brian J. Bonislawsky")
	assert_str(text).contains("Copyright 2017 The Barlow Project Authors")
	assert_str(text).contains("Copyright 2020 The Inter Project Authors")
	assert_str(text).contains("Permission is hereby granted")
	assert_str(text).contains("The FreeType Project")
	assert_str(text).contains("Jolt Physics")


## La mention FreeType reprend l'année du FreeType réellement embarqué (Engine.get_copyright_info) : une mise à jour
## du moteur qui change l'année fait échouer ce test au lieu de laisser une mention périmée.
func test_freetype_notice_year_matches_engine() -> void:
	var year := ""
	for c: Dictionary in Engine.get_copyright_info():
		if str(c["name"]) == "The FreeType Project":
			year = str((c["parts"][0]["copyright"] as Array)[0]).get_slice(",", 0).get_slice("-", 1)
	assert_str(year).is_not_empty()
	var notices := "\n".join(Model.required_notices(Model.load_data()))
	assert_str(notices).contains("copyright © %s The FreeType Project" % year)
