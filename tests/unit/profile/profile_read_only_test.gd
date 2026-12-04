extends GdUnitTestSuite
## Audit du 2026-12-04, point 31 (GDD Profil & sauvegarde R9, verrou du profil) : une instance en lecture seule (une
## autre fenêtre du jeu tient le verrou, cas des tests de coop sur un seul PC) ne doit pas effacer les marqueurs de
## l'instance qui joue : `match_in_progress.json` et `multi_run.json` restent tant que la partie n'est pas comptée
## sur le disque.

const ProfileScript := preload("res://src/core/profile_service.gd")

var svc: Node
var test_dir := ""


func before_test() -> void:
	test_dir = "user://test_profile_read_only_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)
	svc.call("load_profile")


func after_test() -> void:
	svc.call("release_lock")
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


func _write(file: String, data: Dictionary) -> void:
	var f := FileAccess.open(test_dir.path_join(file), FileAccess.WRITE)
	f.store_string(JSON.stringify(data))
	f.close()


func test_read_only_instance_keeps_the_match_marker() -> void:
	# Arrange : partie en cours notée par l'autre instance
	_write("match_in_progress.json", {"seed": 7, "mode": "arena_solo_complete", "hero": "fantassin",
		"match_id": "7@2026-12-04T10:00:00"})
	svc.set("read_only", true)
	# Act
	svc.call("_check_abandon")
	# Assert
	assert_bool(FileAccess.file_exists(test_dir.path_join("match_in_progress.json"))).is_true()


func test_read_only_instance_keeps_the_network_progress() -> void:
	# Arrange : progression d'une partie en réseau notée par l'autre instance
	_write(str(ProfileScript.MULTI_RUN_FILE), {"match_id": "net-1", "run": {"kills": 12, "wave": 3}})
	svc.set("read_only", true)
	# Act
	svc.call("_check_multi_leftover")
	# Assert
	assert_bool(FileAccess.file_exists(test_dir.path_join(str(ProfileScript.MULTI_RUN_FILE)))).is_true()


func test_writable_instance_still_counts_and_clears_the_marker() -> void:
	# Arrange
	_write("match_in_progress.json", {"seed": 8, "mode": "arena_solo_complete", "hero": "fantassin",
		"match_id": "8@2026-12-04T10:00:00"})
	# Act
	svc.call("_check_abandon")
	# Assert
	assert_int(int(((svc.get("profile") as Dictionary)["stats"] as Dictionary)["abandoned"])).is_equal(1)
	assert_bool(FileAccess.file_exists(test_dir.path_join("match_in_progress.json"))).is_false()
