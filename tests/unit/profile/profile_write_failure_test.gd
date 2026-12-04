extends GdUnitTestSuite
## Audit du 2026-12-04, point 32 (GDD Profil & sauvegarde R5, R9 ; ADR-0009 écriture atomique) : quand le renommage
## final du `.tmp` échoue (cible verrouillée, simulée ici par un dossier du même nom que le fichier cible), aucun
## succès n'est annoncé : `save_failed` est émis, `saved` ne l'est pas, et la fonction renvoie false.

const ProfileScript := preload("res://src/core/profile_service.gd")

var svc: Node
var test_dir := ""
var _failed: Array[String] = []
var _saved := 0


func before_test() -> void:
	test_dir = "user://test_profile_write_failure_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)
	svc.call("load_profile")
	_failed.clear()
	_saved = 0
	svc.connect("save_failed", func(reason: String) -> void: _failed.append(reason))
	svc.connect("saved", func(_reason: String) -> void: _saved += 1)


func after_test() -> void:
	svc.call("release_lock")
	for sub in DirAccess.get_directories_at(test_dir):
		var sub_path := test_dir.path_join(sub)
		for f in DirAccess.get_files_at(sub_path):
			DirAccess.remove_absolute(ProjectSettings.globalize_path(sub_path.path_join(f)))
		DirAccess.remove_absolute(ProjectSettings.globalize_path(sub_path))
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


## Verrouille `file` : un dossier non vide du même nom empêche tout renommage vers lui.
func _lock_target(file: String) -> void:
	var p := test_dir.path_join(file)
	if FileAccess.file_exists(p):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(p))
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(p))
	var f := FileAccess.open(p.path_join("verrou.txt"), FileAccess.WRITE)
	f.store_string("verrou")
	f.close()


func test_save_with_locked_target_reports_failure_not_success() -> void:
	# Arrange
	_lock_target("profile.json")
	# Act
	var ok: bool = svc.call("save", "test")
	# Assert
	assert_bool(ok).is_false()
	assert_int(_saved).is_equal(0)
	assert_int(_failed.size()).is_equal(1)


func test_save_suspend_with_locked_target_reports_failure() -> void:
	# Arrange
	_lock_target("suspend.json")
	# Act
	var ok: bool = svc.call("save_suspend", {"wave": 3})
	# Assert
	assert_bool(ok).is_false()
	assert_int(_failed.size()).is_equal(1)


func test_network_progress_with_locked_target_reports_failure() -> void:
	# Arrange
	svc.set("_multi_id", "net-1")
	_lock_target(str(ProfileScript.MULTI_RUN_FILE))
	# Act
	svc.call("note_multi_progress", {"kills": 4})
	# Assert
	assert_int(_failed.size()).is_equal(1)


func test_save_still_succeeds_when_nothing_is_locked() -> void:
	# Act
	var ok: bool = svc.call("save", "test")
	# Assert
	assert_bool(ok).is_true()
	assert_int(_saved).is_equal(1)
	assert_int(_failed.size()).is_equal(0)
	assert_bool(FileAccess.file_exists(test_dir.path_join("profile.json"))).is_true()
	assert_bool(FileAccess.file_exists(test_dir.path_join("profile.json.tmp"))).is_false()
