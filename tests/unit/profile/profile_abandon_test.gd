extends GdUnitTestSuite
## Couvre : GDD Profil & sauvegarde R9, CA-07 — un marqueur « partie en cours » sans suspend.json VALIDE au
## lancement = une défaite (abandon) ; avec une suspension valide, la partie n'est pas comptée. F3 : dégâts cumulés.
## Story : production/epics/profil-et-sauvegarde/story-002-statistiques-historique-abandon.md

const ProfileScript := preload("res://src/core/profile_service.gd")

var svc: Node
var test_dir := ""


func before_test() -> void:
	test_dir = "user://test_profile_abandon_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)
	svc.call("load_profile")


func after_test() -> void:
	svc.call("release_lock")
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


func _write_marker(seed_value: int) -> void:
	var f := FileAccess.open(test_dir.path_join("match_in_progress.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify({"seed": seed_value, "mode": "arena_solo_complete", "hero": "lame",
		"match_id": "%d@2026-11-12T01:00:00" % seed_value}))
	f.close()


func _stats() -> Dictionary:
	return (svc.get("profile") as Dictionary)["stats"]


func test_marker_without_suspend_records_one_abandon_with_seed() -> void:  # CA-07
	_write_marker(4242)
	svc.call("_check_abandon")
	svc.call("_check_abandon")
	assert_int(int(_stats()["abandoned"])).is_equal(1)
	var h: Dictionary = ((svc.get("profile") as Dictionary)["history"] as Array)[0]
	assert_int(int(h["seed"])).is_equal(4242)
	assert_str(str(h["hero"])).is_equal("lame")
	assert_bool(FileAccess.file_exists(test_dir.path_join("match_in_progress.json"))).is_false()


func test_marker_with_valid_suspend_is_not_an_abandon() -> void:  # R9
	svc.call("save_suspend", {"data_version": 2, "content_hash": "abc", "wave": 6, "seed": 9, "hero": "lame"})
	_write_marker(9)   # arrêt brutal entre l'écriture de suspend.json et l'effacement du marqueur
	svc.call("_check_abandon")
	assert_int(int(_stats()["abandoned"])).is_equal(0)
	assert_bool(FileAccess.file_exists(test_dir.path_join("match_in_progress.json"))).is_false()
	assert_bool(bool(svc.call("has_suspend"))).is_true()


func test_marker_with_corrupt_suspend_counts_as_abandon() -> void:
	var f := FileAccess.open(test_dir.path_join("suspend.json"), FileAccess.WRITE)
	f.store_string("{\"wave\": 6, \"seed\": 9, \"checksum\": \"faux\"}")
	f.close()
	_write_marker(9)
	svc.call("_check_abandon")
	assert_int(int(_stats()["abandoned"])).is_equal(1)


func test_damage_dealt_accumulates_across_matches() -> void:  # F3
	svc.call("record_match", "lost", 30.0, 3, 2, 1, "fantassin", 120)
	svc.call("record_match", "won", 900.0, 50, 12, 2, "fantassin", 3000)
	assert_int(int(_stats()["damage_dealt"])).is_equal(3120)
	assert_float(float(_stats()["best_time"])).is_equal(900.0)


func test_hero_stats_are_kept_per_hero() -> void:  # menus-002 : records par héros
	svc.call("record_match", "won", 700.0, 40, 15, 1, "lame", 0)
	svc.call("record_match", "lost", 100.0, 4, 3, 2, "lame", 0)
	svc.call("record_match", "lost", 50.0, 2, 2, 3, "fantassin", 0)
	var hs: Dictionary = (svc.get("profile") as Dictionary)["hero_stats"]
	assert_int(int(hs["lame"]["played"])).is_equal(2)
	assert_int(int(hs["lame"]["won"])).is_equal(1)
	assert_float(float(hs["lame"]["best_time"])).is_equal(700.0)
	assert_int(int(hs["fantassin"]["played"])).is_equal(1)


func test_64_bit_seed_survives_save_and_reload() -> void:  # F3 : graine exacte dans l'historique
	var big := 8593334250505234209
	svc.call("record_match", "lost", 30.0, 3, 2, big, "lame")
	var other: Node = auto_free(ProfileScript.new())
	svc.call("release_lock")
	other.set("dir", test_dir)
	other.call("load_profile")
	var h: Dictionary = ((other.get("profile") as Dictionary)["history"] as Array)[0]
	assert_int(int(h["seed"])).is_equal(big)
	other.call("release_lock")


func test_64_bit_rng_state_survives_suspend() -> void:  # CA-09 : états de flux exacts
	var state := -7213412345678901234
	svc.call("save_suspend", {"data_version": 2, "content_hash": "abc", "seed": 9,
		"rng": {"master": 9, "streams": {"waves": state}}})
	var data: Dictionary = svc.call("take_suspend", 2, "abc")
	assert_int(int(data["rng"]["streams"]["waves"])).is_equal(state)


func test_big_int_codec_round_trip_keeps_small_numbers() -> void:
	var huge := 1152921504606846976
	var src := {"a": 12, "b": [huge, "texte"], "c": {"d": -huge}}
	var enc: Variant = ProfileScript.encode_big_ints(src)
	assert_int(int(enc["a"])).is_equal(12)
	assert_str(str(enc["b"][0])).starts_with(ProfileScript.BIG_INT_PREFIX)
	var back: Dictionary = ProfileScript.decode_big_ints(JSON.parse_string(JSON.stringify(enc)))
	assert_int(int(back["c"]["d"])).is_equal(-huge)
