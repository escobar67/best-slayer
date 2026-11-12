extends GdUnitTestSuite
## Couvre : GDD Profil & sauvegarde R4 — settings.cfg écrit à la fermeture du menu d'options, pas à chaque mouvement
## de curseur ; API ADR-0009 `get_setting` / `set_setting` / `apply` (clés « section/nom »).
## Story : production/epics/profil-et-sauvegarde/story-004-settings-et-icone-de-sauvegarde.md

const ServiceScript := preload("res://src/core/settings_service.gd")

var svc: Node
var _dir := ""


func before_test() -> void:
	_dir = "user://test_settings_close_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	svc = auto_free(ServiceScript.new())
	svc.call("load_settings", _dir.path_join("settings.cfg"))


func after_test() -> void:
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func test_slider_moves_while_editing_write_once_on_close() -> void:
	svc.call("begin_edit")
	for i in 10:
		svc.call("set_audio", "music", 0.1 * i)
	assert_int(int(svc.get("write_count"))).is_equal(0)
	assert_bool(FileAccess.file_exists(_dir.path_join("settings.cfg"))).is_false()
	svc.call("end_edit")
	assert_int(int(svc.get("write_count"))).is_equal(1)
	var cfg := ConfigFile.new()
	cfg.load(_dir.path_join("settings.cfg"))
	assert_float(float(cfg.get_value("audio", "music"))).is_equal_approx(0.9, 0.0001)


func test_closing_without_change_writes_nothing() -> void:
	svc.call("begin_edit")
	svc.call("end_edit")
	assert_int(int(svc.get("write_count"))).is_equal(0)


func test_change_outside_menu_writes_immediately() -> void:
	svc.call("set_audio", "sfx", 0.4)
	assert_int(int(svc.get("write_count"))).is_equal(1)


func test_get_and_set_setting_with_section_keys() -> void:
	assert_bool(bool(svc.call("set_setting", "audio/master", 0.3))).is_true()
	assert_float(float(svc.call("get_setting", "audio/master"))).is_equal_approx(0.3, 0.0001)
	assert_bool(bool(svc.call("set_setting", "video/vsync", false))).is_true()
	assert_bool(bool(svc.call("get_setting", "video/vsync"))).is_false()


func test_unknown_setting_key_is_refused() -> void:
	assert_bool(bool(svc.call("set_setting", "audio/inexistant", 1.0))).is_false()
	assert_bool(bool(svc.call("set_setting", "sans_section", 1.0))).is_false()
	assert_str(str(svc.call("get_setting", "video/inexistant", "défaut"))).is_equal("défaut")
	assert_int(int(svc.get("write_count"))).is_equal(0)
