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
var _lock_holder_pid := -1


func before_test() -> void:
	test_dir = "user://test_profile_lock_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)


func after_test() -> void:
	if _lock_holder_pid > 0:
		OS.kill(_lock_holder_pid)
		_lock_holder_pid = -1
	svc.call("release_lock")
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


func _write_lock(pid: int) -> void:
	var f := FileAccess.open(test_dir.path_join("profile.lock"), FileAccess.WRITE)
	f.store_string(str(pid))
	f.close()


func _start_lock_holder() -> int:
	if OS.get_name() == "Windows":
		_lock_holder_pid = OS.create_process("powershell.exe", ["-NoProfile", "-NonInteractive", "-Command",
			"Start-Sleep -Seconds 30"])
	else:
		_lock_holder_pid = OS.create_process("/bin/sleep", ["30"])
	assert_int(_lock_holder_pid).is_greater(0)
	assert_bool(ProfileScript.pid_alive(_lock_holder_pid)).is_true()
	return _lock_holder_pid


func test_new_profile_id_is_uuid_v4_text() -> void:  # CA-01
	svc.call("load_profile")
	var id := str((svc.get("profile") as Dictionary)["profile_id"])
	var re := RegEx.create_from_string(UUID_PATTERN)
	assert_object(re.search(id)).is_not_null()


func test_uuid_v4_values_are_distinct() -> void:
	assert_str(ProfileScript.uuid_v4()).is_not_equal(ProfileScript.uuid_v4())


func test_lock_held_by_running_process_opens_read_only() -> void:
	_write_lock(_start_lock_holder())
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
	assert_str(FileAccess.get_file_as_string(test_dir.path_join("profile.lock")).strip_edges().split(" ")[0]) \
		.is_equal(str(OS.get_process_id()))


func test_old_lock_is_taken_over_even_if_its_process_number_exists() -> void:
	# Après un plantage, le numéro peut appartenir à un autre programme.
	var pid := _start_lock_holder()
	var f := FileAccess.open(test_dir.path_join("profile.lock"), FileAccess.WRITE)
	f.store_string("%d %d" % [pid, int(Time.get_unix_time_from_system() - ProfileScript.LOCK_STALE - 60.0)])
	f.close()
	svc.call("load_profile")
	assert_bool(bool(svc.get("read_only"))).is_false()
	var parts := FileAccess.get_file_as_string(test_dir.path_join("profile.lock")).strip_edges().split(" ")
	assert_str(parts[0]).is_equal(str(OS.get_process_id()))


func test_lock_taken_by_another_game_switches_this_one_to_read_only() -> void:
	# Ce jeu est resté figé (veille) ; un autre a repris le verrou : on cesse d'écrire le profil.
	svc.call("load_profile")
	assert_bool(bool(svc.get("read_only"))).is_false()
	var f := FileAccess.open(test_dir.path_join("profile.lock"), FileAccess.WRITE)
	f.store_string("1 %d" % int(Time.get_unix_time_from_system()))
	f.close()
	svc.call("_touch_lock")
	assert_bool(bool(svc.get("read_only"))).is_true()
	assert_str(FileAccess.get_file_as_string(test_dir.path_join("profile.lock")).strip_edges()).starts_with("1 ")


func test_heartbeat_rewrites_own_lock_with_current_time() -> void:
	svc.call("load_profile")
	var f := FileAccess.open(test_dir.path_join("profile.lock"), FileAccess.WRITE)
	f.store_string("%d 0" % OS.get_process_id())
	f.close()
	svc.call("_touch_lock")
	var parts := FileAccess.get_file_as_string(test_dir.path_join("profile.lock")).strip_edges().split(" ")
	assert_int(int(parts[1])).is_greater(0)


func test_recent_lock_with_time_of_a_running_process_stays_read_only() -> void:
	var pid := _start_lock_holder()
	var f := FileAccess.open(test_dir.path_join("profile.lock"), FileAccess.WRITE)
	f.store_string("%d %d" % [pid, int(Time.get_unix_time_from_system())])
	f.close()
	svc.call("load_profile")
	assert_bool(bool(svc.get("read_only"))).is_true()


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
