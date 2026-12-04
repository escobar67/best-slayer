extends GdUnitTestSuite
## Audit point 71 : en partie en réseau, les mesures de méta reçues de l'hôte (un hôte modifié peut envoyer n'importe
## quoi) sont bornées par `meta.json > run_limits` et les règles de jeu ; une valeur négative, non numérique ou non
## entière est écartée. Une partie normale passe intacte.

const ProfileScript := preload("res://src/core/profile_service.gd")
const GameData := preload("res://src/core/game_data.gd")

var svc: Node
var test_dir := ""


func before_test() -> void:
	test_dir = "user://test_profile_guest_bounds_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)
	svc.call("load_profile")


func after_test() -> void:
	svc.call("release_lock")
	for f in DirAccess.get_files_at(test_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))


func _set_active(ids: Array) -> void:
	var meta: Dictionary = (svc.get("profile") as Dictionary).get("meta", {})
	meta["active"] = ids
	# Curseur fixe : le complément jusqu'à active_objectives part de « level_15 », hors d'atteinte ici (sinon le curseur,
	# dérivé de l'identifiant de profil aléatoire, pouvait ajouter « streak_30 » et rendre le test instable).
	meta["cursor"] = 13
	(svc.get("profile") as Dictionary)["meta"] = meta


func _pm() -> int:
	return int(((svc.get("profile") as Dictionary).get("meta", {}) as Dictionary).get("pm", 0))


func _noted_run() -> Dictionary:
	var data: Variant = JSON.parse_string(FileAccess.get_file_as_string(test_dir.path_join("multi_run.json")))
	return ((data as Dictionary).get("run", {}) as Dictionary) if data is Dictionary else {}


func test_huge_negative_text_and_fractional_measures_from_the_host_are_bounded_or_dropped() -> void:
	# Arrange
	var limits: Dictionary = GameData.get_domain("meta").get("run_limits", {})
	svc.call("begin_multi", "71@2026-12-04T10:00:00")
	# Act : progression notée avec des mesures d'un hôte modifié
	svc.call("note_multi_progress", {"wave": 1000000000000, "kills": -40, "level": "30", "max_streak": 12.5,
		"damage_dealt": 99999999999, "hero": "breche"})
	# Assert
	var run := _noted_run()
	assert_int(int(run.get("wave", -1))).is_equal(int(limits["wave"]))
	assert_int(int(run.get("damage_dealt", -1))).is_equal(int(limits["damage_dealt"]))
	assert_bool(run.has("kills")).is_false()
	assert_bool(run.has("level")).is_false()
	assert_bool(run.has("max_streak")).is_false()
	assert_str(str(run.get("hero", ""))).is_equal("breche")


func test_negative_or_fractional_measures_do_not_earn_objectives() -> void:
	# Arrange : objectifs « gagner sans réapparition » (50 PM) et « 150 éliminations » (20 PM)
	_set_active(["no_respawn_win", "kills_150"])
	svc.call("begin_multi", "72@2026-12-04T10:00:00")
	# Act : réapparitions négatives et éliminations non entières
	var report: Dictionary = svc.call("record_multi", "won", {"respawns_used": -1, "kills": 150.5})
	# Assert : seul le bonus de victoire
	var bonus := int(GameData.get_domain("meta").get("victory_bonus", 0))
	assert_int(int(report.get("pm_gained", -1))).is_equal(bonus)
	assert_int(_pm()).is_equal(bonus)


func test_a_normal_run_passes_intact() -> void:
	# Arrange : objectifs « vague 10 » (20 PM) et « 150 éliminations » (20 PM)
	_set_active(["wave_10", "kills_150"])
	var run := {"wave": 12, "kills": 160, "level": 8, "max_streak": 31, "damage_dealt": 54000, "respawns_used": 1,
		"bosses_killed": 1, "duration": 900.5, "best_boss_time": 45.25, "hero": "severe"}
	# Act
	svc.call("begin_multi", "73@2026-12-04T10:00:00")
	svc.call("note_multi_progress", run)
	var noted := _noted_run()
	var report: Dictionary = svc.call("record_multi", "won", run)
	# Assert : chaque mesure notée telle quelle
	assert_int(noted.size()).is_equal(run.size())
	for k: String in run:
		if run[k] is String:
			assert_str(str(noted.get(k, ""))).is_equal(run[k])
		else:
			assert_float(float(noted.get(k, -1.0))).is_equal(float(run[k]))
	var bonus := int(GameData.get_domain("meta").get("victory_bonus", 0))
	assert_int(int(report.get("pm_gained", -1))).is_equal(40 + bonus)
