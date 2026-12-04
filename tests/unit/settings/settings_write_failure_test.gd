extends GdUnitTestSuite
## Audit du 2026-12-04, point 32 (GDD Profil & sauvegarde R4) : settings.cfg s'écrit dans un `.tmp` puis est renommé ;
## si le renommage échoue (cible verrouillée, simulée par un dossier du même nom), l'échec est signalé
## (`save_failed`) au lieu d'être ignoré.

const ServiceScript := preload("res://src/core/settings_service.gd")

var svc: Node
var _dir := ""
var _failed := 0


func before_test() -> void:
	_dir = "user://test_settings_write_failure_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	svc = auto_free(ServiceScript.new())
	svc.call("load_settings", _dir.path_join("settings.cfg"))
	_failed = 0
	if svc.has_signal("save_failed"):
		svc.connect("save_failed", func(_reason: String) -> void: _failed += 1)


func after_test() -> void:
	for sub in DirAccess.get_directories_at(_dir):
		var sub_path := _dir.path_join(sub)
		for f in DirAccess.get_files_at(sub_path):
			DirAccess.remove_absolute(ProjectSettings.globalize_path(sub_path.path_join(f)))
		DirAccess.remove_absolute(ProjectSettings.globalize_path(sub_path))
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func test_save_with_locked_target_reports_failure() -> void:
	# Arrange : un dossier non vide occupe le nom settings.cfg
	var target := _dir.path_join("settings.cfg")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(target))
	var f := FileAccess.open(target.path_join("verrou.txt"), FileAccess.WRITE)
	f.store_string("verrou")
	f.close()
	# Act
	svc.call("save_settings")
	# Assert
	assert_int(_failed).is_equal(1)


func test_save_writes_through_tmp_and_leaves_no_tmp() -> void:
	# Act
	svc.call("set_audio", "music", 0.25)
	# Assert
	assert_int(_failed).is_equal(0)
	assert_bool(FileAccess.file_exists(_dir.path_join("settings.cfg"))).is_true()
	assert_bool(FileAccess.file_exists(_dir.path_join("settings.cfg.tmp"))).is_false()
	var cfg := ConfigFile.new()
	assert_int(cfg.load(_dir.path_join("settings.cfg"))).is_equal(OK)
	assert_float(float(cfg.get_value("audio", "music"))).is_equal_approx(0.25, 0.0001)
