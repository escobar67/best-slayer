extends GdUnitTestSuite
## Couvre : menus-003 — le Vestiaire du hub liste les héros des données, l'état débloqué vient du profil,
## le héros choisi est retenu pour la prochaine partie et mémorisé dans le profil (GDD Menus & hub R4, CA-04).

const L := preload("res://src/core/launch_model.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

var _saved_hero := ""
var _saved_dir := ""
var _saved_profile := {}
var _dir := ""


## Le profil réel (user://, partagé par toutes les sessions) n'est jamais écrit : dossier de test injecté.
func before_test() -> void:
	_saved_hero = MatchSettings.hero
	_saved_dir = ProfileService.dir
	_saved_profile = ProfileService.profile
	_dir = "user://test_locker_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	ProfileService.dir = _dir
	ProfileService.profile = ProfileService.new_profile()


func after_test() -> void:
	MatchSettings.hero = _saved_hero
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))
	get_tree().paused = false


func _hub() -> Node:
	var hub: Node = auto_free((load("res://src/levels/hub/hub.tscn") as PackedScene).instantiate())
	add_child(hub)
	return hub


func test_locker_lists_every_roster_hero() -> void:
	var hub := _hub()
	await await_idle_frame()
	var entries: Array = hub.call("locker_entries")
	assert_int(entries.size()).is_equal(Roster.IDS.size())
	for e: Dictionary in entries:
		assert_bool(Roster.IDS.has(e["id"])).is_true()


func test_choosing_hero_is_kept_for_next_match_and_in_profile() -> void:
	var hub := _hub()
	await await_idle_frame()
	var target := "severe" if str(hub.get("player").get("hero_id")) != "severe" else "breche"
	assert_str(str(hub.call("choose_hero", target))).is_equal(target)
	assert_str(MatchSettings.hero).is_equal(target)
	assert_str(ProfileService.selected_hero()).is_equal(target)


func test_unknown_hero_is_refused() -> void:
	var hub := _hub()
	await await_idle_frame()
	var current := str(hub.get("player").get("hero_id"))
	assert_str(str(hub.call("choose_hero", "inconnu"))).is_equal(current)


func test_hero_with_unlock_condition_needs_profile_unlock() -> void:  # CA-04
	assert_bool(L.hero_available({"name": "Lame"}, false)).is_true()
	assert_bool(L.hero_available({"unlock_condition": "Gagner une partie"}, false)).is_false()
	assert_bool(L.hero_available({"unlock_condition": "Gagner une partie"}, true)).is_true()
