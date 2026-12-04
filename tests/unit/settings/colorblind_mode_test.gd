extends GdUnitTestSuite
## Couvre : audit point 37 — le mode daltonien est un réglage de jeu sauvegardé dans settings.cfg et relu au
## chargement ; une valeur inconnue reprend « none ».
## Chaque test écrit dans son propre dossier user://test_cb_<uuid>/ (d'autres suites tournent en parallèle).

const ServiceScript := preload("res://src/core/settings_service.gd")
const Model := preload("res://src/core/settings_model.gd")

var _dir := ""


func before_test() -> void:
	_dir = "user://test_cb_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))


func after_test() -> void:
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func test_default_is_none() -> void:
	assert_str(str(Model.GAMEPLAY_DEFAULTS["colorblind_mode"])).is_equal("none")


func test_mode_saved_and_reloaded() -> void:
	var p := _dir.path_join("settings.cfg")
	var svc: Node = auto_free(ServiceScript.new())
	svc.call("load_settings", p)
	svc.set("save_path", p)
	(svc.get("gameplay") as Dictionary)["colorblind_mode"] = "deuteranopia"
	assert_bool(bool(svc.call("save_settings"))).is_true()
	var reloaded: Node = auto_free(ServiceScript.new())
	reloaded.call("load_settings", p)
	assert_str(str((reloaded.get("gameplay") as Dictionary)["colorblind_mode"])).is_equal("deuteranopia")


func test_unknown_mode_falls_back_to_none() -> void:
	var p := _dir.path_join("settings.cfg")
	var cfg := ConfigFile.new()
	cfg.set_value("gameplay", "colorblind_mode", "achromatopsie")
	cfg.set_value("gameplay", "screen_shake", 0.5)
	cfg.save(p)
	var svc: Node = auto_free(ServiceScript.new())
	svc.call("load_settings", p)
	var g: Dictionary = svc.get("gameplay")
	assert_str(str(g["colorblind_mode"])).is_equal("none")
	assert_float(float(g["screen_shake"])).is_equal(0.5)
