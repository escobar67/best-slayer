extends GdUnitTestSuite
## Couvre : GDD Profil & sauvegarde CA-02 – CA-07, CA-11, CA-13, migrations (ADR-0009).
## Stories : production/epics/profil-et-sauvegarde/story-001, story-002, story-003.
## Chaque test écrit dans son propre dossier user://test_profile2_<uuid>/.

const ProfileScript := preload("res://src/core/profile_service.gd")

var svc: Node
var test_dir := ""


func before_test() -> void:
	test_dir = "user://test_profile2_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)


func after_test() -> void:
	svc.call("release_lock")
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


func _write_json(name: String, data: Dictionary) -> void:
	var out := data.duplicate(true)
	out["checksum"] = ProfileScript.checksum(JSON.parse_string(JSON.stringify(data)))
	var f := FileAccess.open(test_dir.path_join(name), FileAccess.WRITE)
	f.store_string(JSON.stringify(out))
	f.close()


func test_new_profile_is_current_schema_with_damage_stat() -> void:
	svc.call("load_profile")
	var p: Dictionary = svc.get("profile")
	assert_int(int(p["schema_version"])).is_equal(ProfileScript.SCHEMA_VERSION)
	assert_int(int(p["stats"]["damage_dealt"])).is_equal(0)
	assert_str(str(p["profile_id"])).is_not_empty()


func test_bak3_is_oldest_after_four_writes() -> void:  # CA-02
	svc.call("load_profile")   # écriture n°1 (profil neuf)
	for i in 3:
		svc.call("save")
	var bak3: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(test_dir.path_join("profile.json.bak3")))
	var main: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(test_dir.path_join("profile.json")))
	assert_int(int(bak3["save_count"])).is_equal(1)
	assert_int(int(main["save_count"])).is_equal(4)


func test_all_corrupt_creates_new_profile_and_notice() -> void:  # CA-03
	var f := FileAccess.open(test_dir.path_join("profile.json"), FileAccess.WRITE)
	f.store_string("{ cassé")
	f.close()
	var notices: Array = []
	svc.connect("load_notice", func(m: String) -> void: notices.append(m))
	svc.call("load_profile")
	assert_int(notices.size()).is_equal(1)
	assert_bool(str(notices[0]).contains("JSON")).is_false()
	var corrupt := Array(DirAccess.get_files_at(test_dir)).filter(func(n: String) -> bool: return n.begins_with("profile.corrupt-"))
	assert_int(corrupt.size()).is_equal(1)


func test_backup_restore_emits_notice() -> void:
	svc.call("load_profile")
	svc.call("save")
	var f := FileAccess.open(test_dir.path_join("profile.json"), FileAccess.WRITE)
	f.store_string("tronqué")
	f.close()
	var notices: Array = []
	svc.connect("load_notice", func(m: String) -> void: notices.append(m))
	svc.call("load_profile")
	assert_int(notices.size()).is_equal(1)


func test_v1_profile_migrates_to_v2() -> void:  # CA-04
	var v1 := {"schema_version": 1, "profile_id": "abc", "created_at": "", "saved_at": "", "unlocks": ["fantassin"],
		"cosmetics": [], "titles": [], "stats": {"played": 3, "won": 1, "lost": 2, "abandoned": 0, "kills": 40,
		"time_played": 900.0, "best_time": 800.0, "best_level": 12},
		"history": [{"seed": 1, "hero": "fantassin", "result": "won", "duration": 800.0, "kills": 20, "level": 12, "date": ""}]}
	_write_json("profile.json", v1)
	svc.call("load_profile")
	var p: Dictionary = svc.get("profile")
	assert_int(int(p["schema_version"])).is_equal(ProfileScript.SCHEMA_VERSION)   # chaîne v1 → v2 → v3
	assert_int(int(p["stats"]["played"])).is_equal(3)
	assert_int(int(p["stats"]["damage_dealt"])).is_equal(0)
	assert_str(str(p["history"][0]["mode"])).is_equal("arena_solo")
	assert_str(str(p["profile_id"])).is_equal("abc")


func test_newer_schema_is_read_only_and_never_rewritten() -> void:  # CA-04
	_write_json("profile.json", {"schema_version": 99, "stats": {"played": 1}, "history": []})
	var before := FileAccess.get_file_as_bytes(test_dir.path_join("profile.json"))
	svc.call("load_profile")
	assert_bool(bool(svc.get("read_only"))).is_true()
	assert_bool(bool(svc.call("save"))).is_false()
	assert_array(Array(FileAccess.get_file_as_bytes(test_dir.path_join("profile.json")))).is_equal(Array(before))


func test_same_match_recorded_once() -> void:  # CA-05
	svc.call("load_profile")
	svc.call("begin_match", 7, "arena_solo_normal", "fantassin")
	svc.call("record_match", "won", 1450.0, 80, 18, 7, "fantassin")
	svc.call("record_match", "won", 1450.0, 80, 18, 7, "fantassin")
	var p: Dictionary = svc.get("profile")
	assert_int(int(p["stats"]["played"])).is_equal(1)
	assert_float(float(p["stats"]["best_time"])).is_equal(1450.0)
	assert_int((p["history"] as Array).size()).is_equal(1)


func test_multiplayer_match_writes_nothing() -> void:
	svc.call("load_profile")
	svc.call("begin_match", 9, "coop_arena", "fantassin")
	assert_bool(FileAccess.file_exists(test_dir.path_join("match_in_progress.json"))).is_false()
	svc.call("record_match", "lost", 100.0, 3, 2, 9, "fantassin")
	assert_int(int((svc.get("profile") as Dictionary)["stats"]["played"])).is_equal(0)


func test_history_entry_has_mode_and_damage() -> void:  # F3
	svc.call("load_profile")
	svc.call("begin_match", 5, "arena_solo_normal", "fantassin")
	svc.call("record_match", "lost", 300.0, 20, 6, 5, "fantassin", 1234)
	var p: Dictionary = svc.get("profile")
	var h: Dictionary = p["history"][0]
	assert_str(str(h["mode"])).is_equal("arena_solo_normal")
	assert_int(int(h["damage_dealt"])).is_equal(1234)
	assert_int(int(p["stats"]["damage_dealt"])).is_equal(1234)
	assert_bool(h.has("data_version")).is_true()


func test_tampered_suspend_records_defeat_with_file_seed() -> void:  # CA-11
	svc.call("load_profile")
	svc.call("save_suspend", {"data_version": 2, "content_hash": "abc", "wave": 6, "seed": 555, "hero": "fantassin"})
	var raw := FileAccess.get_file_as_string(test_dir.path_join("suspend.json")).replace("\"wave\":6", "\"wave\":60")
	var f := FileAccess.open(test_dir.path_join("suspend.json"), FileAccess.WRITE)
	f.store_string(raw)
	f.close()
	var data: Dictionary = svc.call("take_suspend", 2, "abc")
	assert_dict(data).is_empty()
	var p: Dictionary = svc.get("profile")
	assert_int(int(p["stats"]["abandoned"])).is_equal(1)
	assert_int(int(p["history"][0]["seed"])).is_equal(555)
	assert_bool(FileAccess.file_exists(test_dir.path_join("suspend.json"))).is_false()


func test_resumed_match_is_in_progress_again() -> void:  # CA-10
	svc.call("load_profile")
	svc.call("save_suspend", {"data_version": 2, "content_hash": "abc", "wave": 6, "seed": 5, "hero": "fantassin",
		"mode": "arena_solo_normal"})
	var data: Dictionary = svc.call("take_suspend", 2, "abc")
	assert_int(int(data["wave"])).is_equal(6)
	assert_bool(FileAccess.file_exists(test_dir.path_join("match_in_progress.json"))).is_true()
	assert_bool(FileAccess.file_exists(test_dir.path_join("suspend.json.tmp"))).is_false()


func test_unlock_and_is_unlocked() -> void:
	svc.call("load_profile")
	assert_bool(bool(svc.call("is_unlocked", "fantassin"))).is_true()
	assert_bool(bool(svc.call("is_unlocked", "lame"))).is_false()
	svc.call("unlock", "lame")
	assert_bool(bool(svc.call("is_unlocked", "lame"))).is_true()


func test_saved_signal_on_success() -> void:
	svc.call("load_profile")
	var reasons: Array = []
	svc.connect("saved", func(r: String) -> void: reasons.append(r))
	svc.call("save", "test")
	assert_array(reasons).contains(["test"])


func test_failed_write_keeps_old_profile() -> void:  # CA-13
	svc.call("load_profile")
	var errors: Array = []
	svc.connect("save_failed", func(r: String) -> void: errors.append(r))
	svc.set("dir", "user://dossier_inexistant_%s/x" % Crypto.new().generate_random_bytes(4).hex_encode())
	assert_bool(bool(svc.call("save"))).is_false()
	assert_int(errors.size()).is_equal(1)
	svc.set("dir", test_dir)
	assert_bool(FileAccess.file_exists(test_dir.path_join("profile.json"))).is_true()


func test_profile_has_no_power_keys() -> void:
	svc.call("load_profile")
	var p: Dictionary = svc.get("profile")
	for k in ["items", "level", "bonus", "stats_block"]:
		assert_bool(p.has(k)).is_false()


func test_save_under_50ms() -> void:  # CA-14
	svc.call("load_profile")
	for i in 20:
		svc.call("record_match", "lost", 10.0, 1, 1, i, "fantassin")
	var t := Time.get_ticks_usec()
	svc.call("save")
	assert_int(Time.get_ticks_usec() - t).is_less(50000)
