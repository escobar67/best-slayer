extends GdUnitTestSuite
## Couvre : GDD Profil & sauvegarde CA-01 (UUID v4), verrou profile.lock (deux instances), réglages
## backup_count / history_size lus dans assets/data/progression.json (ADR-0009).
## Story : production/epics/profil-et-sauvegarde/story-001-profil-atomique-et-migrations.md
## Chaque test écrit dans son propre dossier user://test_profile_lock_<uuid>/.

const ProfileScript := preload("res://src/core/profile_service.gd")
const GameData := preload("res://src/core/game_data.gd")
const UUID_PATTERN := "^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$"

var svc: Node
var test_dir := ""


func before_test() -> void:
	test_dir = "user://test_profile_lock_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)


func after_test() -> void:
	svc.call("release_lock")
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


func _write_lock(pid: int) -> void:
	var f := FileAccess.open(test_dir.path_join("profile.lock"), FileAccess.WRITE)
	f.store_string(str(pid))
	f.close()


func test_new_profile_id_is_uuid_v4_text() -> void:  # CA-01
	svc.call("load_profile")
	var id := str((svc.get("profile") as Dictionary)["profile_id"])
	var re := RegEx.create_from_string(UUID_PATTERN)
	assert_object(re.search(id)).is_not_null()


func test_uuid_v4_values_are_distinct() -> void:
	assert_str(ProfileScript.uuid_v4()).is_not_equal(ProfileScript.uuid_v4())


func test_lock_held_by_running_process_opens_read_only() -> void:
	# Le PID 1 (init) tourne toujours sous Linux : il joue la « seconde instance » déjà ouverte.
	_write_lock(1)
	var notices: Array = []
	svc.connect("load_notice", func(m: String) -> void: notices.append(m))
	svc.call("load_profile")
	assert_bool(bool(svc.get("read_only"))).is_true()
	assert_int(notices.size()).is_greater_equal(1)
	assert_bool(bool(svc.call("save", "test"))).is_false()
	assert_bool(FileAccess.file_exists(test_dir.path_join("profile.json"))).is_false()


func test_stale_lock_of_dead_process_is_taken_over() -> void:
	_write_lock(999999)   # aucun processus
	svc.call("load_profile")
	assert_bool(bool(svc.get("read_only"))).is_false()
	assert_str(FileAccess.get_file_as_string(test_dir.path_join("profile.lock")).strip_edges()) \
		.is_equal(str(OS.get_process_id()))


func test_release_lock_removes_lock_file() -> void:
	svc.call("load_profile")
	assert_bool(FileAccess.file_exists(test_dir.path_join("profile.lock"))).is_true()
	svc.call("release_lock")
	assert_bool(FileAccess.file_exists(test_dir.path_join("profile.lock"))).is_false()


func test_backup_and_history_sizes_come_from_progression_data() -> void:
	var cfg: Dictionary = (GameData.get_domain("progression") as Dictionary).get("profile", {})
	svc.set("backup_count", 1)
	svc.set("history_size", 1)
	svc.call("_read_config")
	assert_int(int(svc.get("backup_count"))).is_equal(int(cfg.get("backup_count", 3)))
	assert_int(int(svc.get("history_size"))).is_equal(int(cfg.get("history_size", 20)))


func test_history_size_knob_caps_history() -> void:
	svc.call("load_profile")
	svc.set("history_size", 5)
	for i in 8:
		svc.call("record_match", "lost", 10.0, 1, 1, i, "fantassin")
	assert_int(((svc.get("profile") as Dictionary)["history"] as Array).size()).is_equal(5)
