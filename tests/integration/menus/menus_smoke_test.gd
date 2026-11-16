extends GdUnitTestSuite
## Couvre : menus-001/002/003 — le titre, le hub et la boîte de confirmation se construisent sans erreur et la
## confirmation « Annuler » ne change rien (Profil R12).

const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")
const GameData := preload("res://src/core/game_data.gd")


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


## Build alpha (2026-11-16) : le titre affiche la version (build + data_version) ; sans URL dans alpha.json,
## pas de bouton « Signaler un bug ».
func test_main_menu_shows_build_version_and_hides_bug_button_without_url() -> void:
	var menu: Node = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	var version := menu.find_child("VersionLabel", true, false) as Label
	assert_object(version).is_not_null()
	assert_str(version.text).contains("build")
	assert_str(version.text).contains("v%d" % GameData.data_version)
	# Régression 2026-11-16 : le libellé doit être dans l'écran (en bas à gauche), pas au-dessus du bord haut
	var rect := version.get_global_rect()
	var screen := menu.get_viewport().get_visible_rect()
	assert_bool(screen.encloses(rect)).is_true()
	assert_float(rect.position.y).is_greater(screen.size.y * 0.5)
	var info: Dictionary = preload("res://src/core/build_info.gd").load_info()
	var has_url := not str(info.get("bug_report_url", "")).strip_edges().is_empty()
	assert_bool(menu.find_child("BugReportButton", true, false) != null).is_equal(has_url)
