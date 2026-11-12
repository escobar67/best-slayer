extends GdUnitTestSuite
## Intégration : MatchServer transmet les mesures de la partie (vague, série, boss, réapparitions) au profil en
## fin de partie, et le profil applique la méta-progression (GDD Méta-progression, Gestion de partie : événements
## de fin de partie). Story : production/epics/meta-progression/story-003-profil-v3-et-fin-de-partie.md

const Arena := preload("res://src/levels/arena/arena.tscn")
const Rng := preload("res://src/core/rng.gd")

var arena: Node3D
var server: Node
var _saved_dir := ""
var _saved_profile := {}
var _dir := ""


## Le profil réel n'est jamais écrit : dossier de test injecté dans l'autoload.
func before_test() -> void:
	_saved_dir = ProfileService.dir
	_saved_profile = ProfileService.profile
	_dir = "user://test_meta_srv_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	ProfileService.dir = _dir
	ProfileService.profile = ProfileService.new_profile()
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func test_defeat_sends_run_stats_and_unlocks_heroes() -> void:
	server.run_stats.note_wave(6)
	server.run_stats.note_boss_spawn(10.0)
	server.run_stats.note_boss_kill(55.0)
	server.lose("no_lives")
	var report: Dictionary = ProfileService.last_meta_report
	assert_bool(report.is_empty()).is_false()
	var ids: Array = (report["unlocked"] as Array).map(func(u: Dictionary) -> String: return u["id"])
	assert_array(ids).contains(["breche", "severe", "demain_9"])
	assert_bool(ProfileService.is_unlocked("severe")).is_true()
	assert_bool((ProfileService.profile["history"][0] as Dictionary).has("pm")).is_true()


func test_abandon_gives_nothing() -> void:
	server.run_stats.note_wave(9)
	server.abandon()
	assert_int(int(ProfileService.last_meta_report["pm_gained"])).is_equal(0)
	assert_array(ProfileService.profile["unlocks"]).is_equal(["fantassin"])


func test_kill_streak_feeds_max_streak() -> void:
	for i in 3:
		server.register_kill()
	assert_int(server.run_stats.max_streak).is_equal(3)


func test_run_stats_survive_snapshot_and_restore() -> void:
	server.run_stats.note_wave(4)
	server.run_stats.note_boss_spawn(1.0)
	server.run_stats.note_boss_kill(31.0)
	var snap: Dictionary = server.snapshot()
	server.run_stats.from_dict({"wave": 0, "bosses_killed": 0, "best_boss_time": 0.0})
	server.restore(snap)
	assert_int(server.run_stats.wave).is_equal(4)
	assert_int(server.run_stats.bosses_killed).is_equal(1)
	assert_float(server.run_stats.best_boss_time).is_equal_approx(30.0, 0.001)
