extends GdUnitTestSuite
## Plan multijoueur E27 (Q7 A, décision 9 de design/multijoueur/technique.md ; ADR-0009 et ADR-0011, précisions du
## 2026-11-22) : en réseau, chaque poste garde les gains de méta de SON joueur. La progression est notée à chaque fin de
## vague ; elle est appliquée une seule fois à la fin, ou au lancement suivant si le jeu a été coupé ; un départ
## volontaire ne rapporte rien ; le solo n'est pas touché.

const ProfileScript := preload("res://src/core/profile_service.gd")

var svc: Node
var test_dir := ""


func before_test() -> void:
	test_dir = "user://test_profile_multi_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)
	svc.call("load_profile")
	# Objectifs actifs connus : vague 10 (20 PM) et 150 éliminations (20 PM)
	var meta: Dictionary = (svc.get("profile") as Dictionary).get("meta", {})
	meta["active"] = ["wave_10", "kills_150"]
	(svc.get("profile") as Dictionary)["meta"] = meta


func after_test() -> void:
	svc.call("release_lock")
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


func _pm() -> int:
	return int(((svc.get("profile") as Dictionary).get("meta", {}) as Dictionary).get("pm", 0))


func test_progress_noted_at_a_wave_end_is_kept_if_the_game_is_cut() -> void:
	# Arrange : partie en réseau, la vague 10 vient de finir (noté), puis le jeu est coupé
	svc.call("begin_multi", "77@2026-11-22T20:00:00")
	svc.call("note_multi_progress", {"wave": 10, "kills": 40, "hero": "breche", "level": 6})
	assert_bool(FileAccess.file_exists(test_dir.path_join("multi_run.json"))).is_true()
	var relaunched: Node = auto_free(ProfileScript.new())
	relaunched.set("dir", test_dir)
	relaunched.call("load_profile")
	(relaunched.get("profile") as Dictionary)["meta"] = (svc.get("profile") as Dictionary)["meta"]
	# Act : lancement suivant
	relaunched.call("_check_multi_leftover")
	# Assert : défaite, objectif « vague 10 » compté une seule fois, fichier effacé
	var meta: Dictionary = (relaunched.get("profile") as Dictionary)["meta"]
	assert_int(int(meta["pm"])).is_equal(20)
	assert_bool(FileAccess.file_exists(test_dir.path_join("multi_run.json"))).is_false()
	relaunched.call("_check_multi_leftover")
	assert_int(int(((relaunched.get("profile") as Dictionary)["meta"] as Dictionary)["pm"])).is_equal(20)
	relaunched.call("release_lock")


func test_end_of_match_applies_the_gains_once() -> void:
	# Arrange
	svc.call("begin_multi", "78@2026-11-22T20:00:00")
	svc.call("note_multi_progress", {"wave": 6, "kills": 90})
	# Act
	var report: Dictionary = svc.call("record_multi", "lost", {"wave": 11, "kills": 160})
	var again: Dictionary = svc.call("record_multi", "lost", {"wave": 11, "kills": 160})
	# Assert : vague 10 et 150 éliminations atteintes, une seule fois ; plus de progression en attente
	assert_int(int(report["pm_gained"])).is_equal(40)
	assert_dict(again).is_empty()
	assert_int(_pm()).is_equal(40)
	assert_bool(FileAccess.file_exists(test_dir.path_join("multi_run.json"))).is_false()
	assert_bool(bool(svc.call("multi_active"))).is_false()


func test_leaving_on_purpose_gives_nothing_and_solo_stats_are_untouched() -> void:
	# Arrange
	var played := int(((svc.get("profile") as Dictionary)["stats"] as Dictionary)["played"])
	svc.call("begin_multi", "79@2026-11-22T20:00:00")
	svc.call("note_multi_progress", {"wave": 12, "kills": 200})
	# Act
	svc.call("record_multi", "abandoned", {})
	# Assert
	assert_int(_pm()).is_equal(0)
	assert_int(int(((svc.get("profile") as Dictionary)["stats"] as Dictionary)["played"])).is_equal(played)
	assert_bool(FileAccess.file_exists(test_dir.path_join("multi_run.json"))).is_false()


func test_nothing_is_noted_outside_a_network_match() -> void:
	# Act
	svc.call("note_multi_progress", {"wave": 12})
	var report: Dictionary = svc.call("record_multi", "won", {"wave": 12})
	# Assert
	assert_bool(FileAccess.file_exists(test_dir.path_join("multi_run.json"))).is_false()
	assert_dict(report).is_empty()
	assert_int(_pm()).is_equal(0)


func test_run_values_from_the_network_are_cleaned() -> void:
	var run: Dictionary = ProfileScript.clean_run({"wave": 3, "hero": "breche", "x": Vector3.ONE, 7: 1,
		"long": "a".repeat(200)})
	assert_dict(run).is_equal({"wave": 3, "hero": "breche"})


# --- Retour après un redémarrage du jeu (billet de retour, 2026-11-22) ------------------------------------------------

const NOW := 1_763_800_000
const MATCH := "80@2026-11-22T21:00:00"


func _relaunch() -> Node:
	svc.call("release_lock")
	var relaunched: Node = auto_free(ProfileScript.new())
	relaunched.set("dir", test_dir)
	relaunched.call("load_profile")
	(relaunched.get("profile") as Dictionary)["meta"] = (svc.get("profile") as Dictionary)["meta"]
	return relaunched


func _meta_pm(p: Node) -> int:
	return int(((p.get("profile") as Dictionary)["meta"] as Dictionary).get("pm", 0))


func test_crashed_match_resumed_with_a_fresh_ticket_is_counted_once_at_the_end() -> void:
	# Arrange : vague 10 notée, puis plantage ; relance avec un billet de 10 s
	svc.call("begin_multi", MATCH)
	svc.call("note_multi_progress", {"wave": 10, "kills": 40})
	var p := _relaunch()
	# Act : lancement (rien n'est compté), retour dans la même partie, fin de partie (défaite à la vague 11)
	p.call("launch_leftover", {"alive": NOW - 10}, NOW, 80.0)
	var at_launch := _meta_pm(p)
	p.call("resume_multi", MATCH)
	var report: Dictionary = p.call("record_multi", "lost", {"wave": 11, "kills": 160})
	# Assert : vague 10 et 150 éliminations comptées une seule fois, à la fin
	assert_int(at_launch).is_equal(0)
	assert_int(int(report["pm_gained"])).is_equal(40)
	assert_int(_meta_pm(p)).is_equal(40)
	p.call("release_lock")


func test_stale_ticket_counts_the_match_at_launch_and_a_late_return_adds_nothing() -> void:
	# Arrange
	svc.call("begin_multi", MATCH)
	svc.call("note_multi_progress", {"wave": 10, "kills": 40})
	var p := _relaunch()
	# Act : billet périmé → défaite comptée au lancement ; un retour malgré tout ne recompte pas la même partie
	p.call("launch_leftover", {"alive": NOW - 500}, NOW, 80.0)
	var at_launch := _meta_pm(p)
	p.call("resume_multi", MATCH)
	var late: Dictionary = p.call("record_multi", "lost", {"wave": 11, "kills": 160})
	# Assert
	assert_int(at_launch).is_equal(20)
	assert_dict(late).is_empty()
	assert_int(_meta_pm(p)).is_equal(20)
	p.call("release_lock")


func test_refused_return_settles_the_noted_match_as_lost() -> void:
	# Arrange
	svc.call("begin_multi", MATCH)
	svc.call("note_multi_progress", {"wave": 10, "kills": 40})
	var p := _relaunch()
	p.call("launch_leftover", {"alive": NOW - 10}, NOW, 80.0)
	# Act : la place n'est plus gardée
	p.call("settle_multi_leftover")
	# Assert
	assert_int(_meta_pm(p)).is_equal(20)
	assert_bool(FileAccess.file_exists(test_dir.path_join("multi_run.json"))).is_false()
	p.call("release_lock")
