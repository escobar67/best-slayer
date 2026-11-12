extends GdUnitTestSuite
## Couvre : menus-003 — le Vestiaire du hub liste les héros des données, l'état débloqué vient du profil,
## le héros choisi est retenu pour la prochaine partie et mémorisé dans le profil (GDD Menus & hub R4, CA-04).

const L := preload("res://src/core/launch_model.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

var _saved_hero := ""
var _saved_selected: Variant = null


func before_test() -> void:
	_saved_hero = MatchSettings.hero
	_saved_selected = ProfileService.profile.get("selected_hero")


func after_test() -> void:
	MatchSettings.hero = _saved_hero
	if _saved_selected == null:
		ProfileService.profile.erase("selected_hero")
	else:
		ProfileService.profile["selected_hero"] = _saved_selected
	ProfileService.save("test_restore")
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
