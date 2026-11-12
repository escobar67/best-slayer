extends GdUnitTestSuite
## Couvre : menus-001 — avec une partie suspendue, « Reprendre la partie » est le premier bouton du titre et a le
## focus (CA-02) ; une reprise refusée au hub retire le bouton ; « Lancer » demande confirmation (Profil R12).

const GameData := preload("res://src/core/game_data.gd")


func before_test() -> void:
	ProfileService.save_suspend({"data_version": GameData.data_version, "content_hash": GameData.content_hash,
		"wave": 7, "elapsed": 754.0, "seed": 5, "hero": "fantassin", "mode": "complete"})


func after_test() -> void:
	if ProfileService.has_suspend():
		ProfileService.take_suspend(-1, "")
	get_tree().paused = false


func test_resume_is_first_button_and_has_focus() -> void:
	var menu: Control = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	var resume: Button = menu.get("_resume_button")
	assert_object(resume).is_not_null()
	assert_str(resume.text).contains("Fantassin · vague 7 · 12:34")
	var first_button: Button = null
	for c in (menu.get("_main_box") as Control).get_children():
		if c is Button:
			first_button = c
			break
	assert_object(first_button).is_same(resume)
	assert_bool(resume.has_focus()).is_true()


func test_hub_refused_resume_removes_button() -> void:
	# Fichier d'une autre version : la reprise est refusée et le bouton disparaît
	ProfileService.save_suspend({"data_version": -5, "content_hash": "autre", "wave": 3, "seed": 9, "hero": "fantassin"})
	var hub: Node = auto_free((load("res://src/levels/hub/hub.tscn") as PackedScene).instantiate())
	add_child(hub)
	await await_idle_frame()
	assert_object(hub.get("_resume_button")).is_not_null()
	hub.call("_resume")
	await await_idle_frame()
	assert_object(hub.get("_resume_button")).is_null()
	assert_str((hub.get("_seed_error") as Label).text).contains("abandon")
	assert_bool(ProfileService.has_suspend()).is_false()


func test_hub_launch_with_suspend_asks_confirmation() -> void:
	var hub: Node = auto_free((load("res://src/levels/hub/hub.tscn") as PackedScene).instantiate())
	add_child(hub)
	await await_idle_frame()
	hub.call("_launch", "complete")
	await await_idle_frame()
	# La partie suspendue n'est pas touchée tant que le joueur n'a pas confirmé
	assert_bool(ProfileService.has_suspend()).is_true()
	var dialogs := (hub.get("_ui") as Node).get_children().filter(func(c: Node) -> bool:
		return c.get_script() == preload("res://src/ui/confirm_dialog.gd"))
	assert_int(dialogs.size()).is_equal(1)
	dialogs[0].call("_cancel")
	assert_bool(ProfileService.has_suspend()).is_true()
