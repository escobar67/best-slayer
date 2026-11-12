extends GdUnitTestSuite
## Couvre : GDD Méta-progression CA-03 (un déblocage persiste après rechargement, somme de contrôle valide),
## CA-04 (profil altéré ignoré avec avertissement, jeu jouable), Edge Cases (abandon = 0 PM) ; migration v2 → v3
## (ADR-0009). Story : production/epics/meta-progression/story-003-profil-v3-et-fin-de-partie.md
## Chaque test écrit dans son propre dossier user://test_meta_<uuid>/.

const ProfileScript := preload("res://src/core/profile_service.gd")
const M := preload("res://src/core/meta_model.gd")
const GameData := preload("res://src/core/game_data.gd")

const ALL_HEROES := ["fantassin", "breche", "severe", "demain_9"]
## Partie perdue à la vague 6 avec un boss vaincu : débloque Brèche, Sévère et Demain-9.
const RUN_EXTRA := {"wave": 6, "max_streak": 12, "bosses_killed": 1, "best_boss_time": 80.0, "respawns_used": 2,
	"cle_inconnue_d_un_autre_systeme": 1}

var svc: Node
var test_dir := ""


func before_test() -> void:
	test_dir = "user://test_meta_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = _service()


func after_test() -> void:
	svc.call("release_lock")
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


func _service() -> Node:
	var s: Node = auto_free(ProfileScript.new())
	s.set("dir", test_dir)
	return s


func _write_json(name: String, data: Dictionary) -> void:
	var out := data.duplicate(true)
	out["checksum"] = ProfileScript.checksum(JSON.parse_string(JSON.stringify(data)))
	var f := FileAccess.open(test_dir.path_join(name), FileAccess.WRITE)
	f.store_string(JSON.stringify(out))
	f.close()


func _v2(played: int) -> Dictionary:
	return {"schema_version": 2, "profile_id": "abc", "created_at": "", "saved_at": "", "unlocks": ["fantassin"],
		"cosmetics": [], "titles": [], "stats": {"played": played, "won": 0, "lost": played, "abandoned": 0, "kills": 0,
		"time_played": 0.0, "best_time": 0.0, "best_level": 0, "damage_dealt": 0}, "history": [],
		"last_match_id": "", "save_count": 4}


func _play(result: String, extra: Dictionary = RUN_EXTRA, seed := 7) -> void:
	svc.call("begin_match", seed, "arena_solo_complete", "fantassin")
	svc.call("record_match", result, 300.0, 40, 5, seed, "fantassin", 1000, extra)


func test_new_profile_has_meta_block_and_only_default_hero() -> void:
	svc.call("load_profile")
	var p: Dictionary = svc.get("profile")
	assert_int(int(p["schema_version"])).is_equal(3)
	assert_array(p["unlocks"]).is_equal(["fantassin"])
	assert_int(int(p["meta"]["pm"])).is_equal(0)
	assert_int((p["meta"]["active"] as Array).size()).is_equal(int(GameData.get_domain("meta")["active_objectives"]))


func test_v2_profile_that_played_keeps_all_heroes() -> void:
	_write_json("profile.json", _v2(5))
	svc.call("load_profile")
	var p: Dictionary = svc.get("profile")
	assert_int(int(p["schema_version"])).is_equal(3)
	for id: String in ALL_HEROES:
		assert_bool(svc.call("is_unlocked", id)).override_failure_message("héros perdu à la migration : " + id).is_true()
	assert_int(int(p["stats"]["played"])).is_equal(5)
	assert_str(str(p["profile_id"])).is_equal("abc")
	# La migration est écrite : le fichier relu est en v3 avec une somme de contrôle valide
	var again := _service()
	svc.call("release_lock")
	again.call("load_profile")
	assert_int(int(again.get("profile")["schema_version"])).is_equal(3)
	assert_bool(again.call("is_unlocked", "demain_9")).is_true()
	again.call("release_lock")


func test_v2_profile_without_match_gets_only_default_hero() -> void:
	_write_json("profile.json", _v2(0))
	svc.call("load_profile")
	assert_array(svc.get("profile")["unlocks"]).is_equal(["fantassin"])


func test_unlock_persists_after_reload() -> void:  # CA-03
	svc.call("load_profile")
	_play("lost")
	var report: Dictionary = svc.get("last_meta_report")
	var unlocked_ids: Array = (report["unlocked"] as Array).map(func(u: Dictionary) -> String: return u["id"])
	assert_array(unlocked_ids).contains(["breche", "severe", "demain_9"])
	var pm := int(svc.get("profile")["meta"]["pm"])
	svc.call("release_lock")
	var again := _service()
	var notices: Array = []
	again.connect("load_notice", func(m: String) -> void: notices.append(m))
	again.call("load_profile")
	assert_array(notices).is_empty()   # somme de contrôle valide : aucun avertissement
	for id: String in ALL_HEROES:
		assert_bool(again.call("is_unlocked", id)).is_true()
	assert_int(int(again.get("profile")["meta"]["pm"])).is_equal(pm)
	assert_int((again.get("profile")["meta"]["recent"] as Array).size()).is_greater(0)
	again.call("release_lock")


func test_tampered_meta_is_ignored_with_notice_and_backup_restored() -> void:  # CA-04
	svc.call("load_profile")
	_play("lost")
	svc.call("release_lock")
	# Triche : on gonfle les PM à la main sans recalculer la somme de contrôle
	var path := test_dir.path_join("profile.json")
	var raw: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
	raw["meta"]["pm"] = 999999
	(raw["titles"] as Array).append("title_astre_mort")
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(JSON.stringify(raw))
	f.close()
	var again := _service()
	var notices: Array = []
	again.connect("load_notice", func(m: String) -> void: notices.append(m))
	again.call("load_profile")
	assert_int(notices.size()).is_equal(1)
	var p: Dictionary = again.get("profile")
	assert_int(int(p["meta"]["pm"])).is_less(999999)
	assert_bool((p["titles"] as Array).has("title_astre_mort")).is_false()
	assert_bool(again.call("is_unlocked", "fantassin")).is_true()   # le jeu reste jouable
	again.call("release_lock")


func test_tampered_profile_without_backup_falls_back_to_new_profile() -> void:  # CA-04
	var bad := _v2(5)
	bad["schema_version"] = 3
	bad["meta"] = {"pm": 999999}
	var f := FileAccess.open(test_dir.path_join("profile.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(bad))   # pas de somme de contrôle
	f.close()
	var notices: Array = []
	svc.connect("load_notice", func(m: String) -> void: notices.append(m))
	svc.call("load_profile")
	assert_int(notices.size()).is_equal(1)
	assert_int(int(svc.get("profile")["meta"]["pm"])).is_equal(0)
	assert_bool(svc.call("is_unlocked", "fantassin")).is_true()


func test_abandon_gives_no_pm_and_no_unlock() -> void:  # Edge Cases
	svc.call("load_profile")
	_play("abandoned")
	assert_int(int(svc.get("last_meta_report")["pm_gained"])).is_equal(0)
	assert_array(svc.get("profile")["unlocks"]).is_equal(["fantassin"])
	assert_int(int(svc.get("profile")["history"][0]["pm"])).is_equal(0)


func test_victory_report_and_history_carry_pm_within_cap() -> void:
	svc.call("load_profile")
	_play("won", {"wave": 20, "max_streak": 80, "bosses_killed": 3, "best_boss_time": 30.0, "respawns_used": 0})
	var report: Dictionary = svc.get("last_meta_report")
	var cfg := GameData.get_domain("meta")
	assert_int(int(report["pm_gained"])).is_greater_equal(int(cfg["victory_bonus"]))
	assert_int(int(report["pm_gained"])).is_less_equal(int(cfg["pm_max"]))
	assert_int(int(svc.get("profile")["history"][0]["pm"])).is_equal(int(report["pm_gained"]))
	assert_bool((svc.get("profile")["titles"] as Array).has("title_sans_filet")).is_true()


func test_report_is_cleared_when_a_new_match_begins_and_extra_is_optional() -> void:
	svc.call("load_profile")
	_play("lost")
	assert_bool((svc.get("last_meta_report") as Dictionary).is_empty()).is_false()
	svc.call("begin_match", 8, "arena_solo_complete", "fantassin")
	assert_bool((svc.get("last_meta_report") as Dictionary).is_empty()).is_true()
	svc.call("record_match", "lost", 100.0, 1, 1, 8, "fantassin")   # ancien appel sans `extra`
	assert_int(int(svc.get("last_meta_report")["pm_gained"])).is_equal(0)
