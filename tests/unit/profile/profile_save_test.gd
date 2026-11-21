# GdUnit generated
extends GdUnitTestSuite
## Couvre : GDD Profil & sauvegarde R5, R6, R9, F1 – F3 (CA-02, CA-03, CA-05, CA-06, CA-07).

const ProfileScript := preload("res://src/core/profile_service.gd")

var svc: Node
var test_dir := "user://test_profile"


func before_test() -> void:
	test_dir = "user://test_profile_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)
	svc.call("load_profile")


func after_test() -> void:
	svc.call("release_lock")
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


func test_new_profile_has_zero_stats() -> void:
	var p: Dictionary = svc.get("profile")
	assert_int(int(p["stats"]["played"])).is_equal(0)
	assert_bool(FileAccess.file_exists(test_dir.path_join("profile.json"))).is_true()


func test_backups_rotate() -> void:
	for i in 4:
		svc.call("save")
	for k in [1, 2, 3]:
		assert_bool(FileAccess.file_exists(test_dir.path_join("profile.json.bak%d" % k))).is_true()


func test_corrupted_main_file_falls_back_to_backup() -> void:
	svc.call("record_match", "won", 600.0, 50, 9, 1, "fantassin")
	svc.call("save")
	var f := FileAccess.open(test_dir.path_join("profile.json"), FileAccess.WRITE)
	f.store_string("{ cassé")
	f.close()
	svc.call("load_profile")
	assert_int(int(svc.get("profile")["stats"]["won"])).is_equal(1)


func test_record_match_updates_stats_and_history() -> void:
	svc.call("record_match", "won", 1450.0, 80, 18, 7, "fantassin")
	svc.call("record_match", "lost", 300.0, 20, 6, 8, "fantassin")
	var st: Dictionary = svc.get("profile")["stats"]
	assert_int(int(st["played"])).is_equal(2)
	assert_float(float(st["best_time"])).is_equal(1450.0)
	assert_int(int(st["best_level"])).is_equal(18)
	assert_int((svc.get("profile")["history"] as Array).size()).is_equal(2)


func test_history_keeps_20() -> void:
	for i in 25:
		svc.call("record_match", "lost", 10.0, 1, 1, i, "fantassin")
	var h: Array = svc.get("profile")["history"]
	assert_int(h.size()).is_equal(20)
	assert_int(int(h[0]["seed"])).is_equal(24)


func test_abandon_marker_counts_as_defeat_once() -> void:
	svc.call("begin_match", 77, "arena_solo", "fantassin")
	svc.call("_check_abandon")
	svc.call("_check_abandon")
	var st: Dictionary = svc.get("profile")["stats"]
	assert_int(int(st["abandoned"])).is_equal(1)
	assert_int(int(st["lost"])).is_equal(1)


func test_suspend_is_taken_once_and_deleted() -> void:  # CA-09, CA-10
	svc.call("save_suspend", {"data_version": 2, "content_hash": "abc", "wave": 6, "seed": 5})
	assert_bool(svc.call("has_suspend")).is_true()
	var data: Dictionary = svc.call("take_suspend", 2, "abc")
	assert_int(int(data["wave"])).is_equal(6)
	assert_bool(svc.call("has_suspend")).is_false()


func test_suspend_from_other_data_is_refused_as_abandon() -> void:  # CA-11
	svc.call("save_suspend", {"data_version": 1, "content_hash": "old", "wave": 3, "seed": 9})
	var data: Dictionary = svc.call("take_suspend", 2, "new")
	assert_bool(data.is_empty()).is_true()
	assert_int(int(svc.get("profile")["stats"]["abandoned"])).is_equal(1)


func test_empty_dir_never_writes_in_the_working_directory() -> void:
	# Arrange : réglage de test mal rendu (dossier vide) : avant le correctif, « profile.json » relatif au dossier courant
	svc.set("dir", "")
	# Act
	var p := str(svc.call("path", "profile.json"))
	# Assert
	assert_str(p).is_equal("user://profile.json")
	svc.set("dir", test_dir)
