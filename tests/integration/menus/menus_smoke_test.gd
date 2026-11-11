extends GdUnitTestSuite
## Couvre : menus-001/002/003 — le titre, le hub et la boîte de confirmation se construisent sans erreur et la
## confirmation « Annuler » ne change rien (Profil R12).

const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")


func test_confirm_dialog_cancel_emits_cancelled_and_not_confirmed() -> void:
	var host: Control = auto_free(Control.new())
	add_child(host)
	var d: Control = ConfirmDialog.ask(host, "Test ?", "Oui", "Non")
	var state := {"confirmed": false, "cancelled": false}
	d.connect("confirmed", func() -> void: state["confirmed"] = true)
	d.connect("cancelled", func() -> void: state["cancelled"] = true)
	d.call("_cancel")
	assert_bool(state["cancelled"]).is_true()
	assert_bool(state["confirmed"]).is_false()


func test_hub_builds_with_locker_and_records_panels() -> void:
	var hub: Node = auto_free((load("res://src/levels/hub/hub.tscn") as PackedScene).instantiate())
	add_child(hub)
	await await_idle_frame()
	var panels: Dictionary = hub.get("_panels")
	assert_bool(panels.has("wardrobe")).is_true()
	assert_bool(panels.has("records")).is_true()
	assert_bool(panels.has("arena_door")).is_true()


func test_main_menu_builds() -> void:
	var menu: Node = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	assert_object(menu).is_not_null()
