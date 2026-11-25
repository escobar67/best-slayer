extends GdUnitTestSuite
## Logique de l'écran de sélection coop : une ligne par place, états, héros pris.

const M := preload("res://src/ui/lobby_screen_model.gd")


func test_slots_pad_to_max_players_with_empty_places() -> void:
	var rows := M.slots([{"slot": 1, "hero_id": "fantassin"}], 4, [], 1, {})
	assert_int(rows.size()).is_equal(4)
	assert_str(rows[0]["state"]).is_equal(M.STATE_HOST)
	for i in range(1, 4):
		assert_str(rows[i]["state"]).is_equal(M.STATE_EMPTY)
		assert_str(rows[i]["hero_id"]).is_equal("")
	assert_bool(rows[0]["me"]).is_true()


func test_slots_states_locked_and_choosing() -> void:
	var rows := M.slots([{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "breche"}, {"slot": 3, "hero_id": "severe"}], 4, [2], 3, {})
	assert_str(rows[1]["state"]).is_equal(M.STATE_LOCKED)
	assert_str(rows[2]["state"]).is_equal(M.STATE_CHOOSING)
	assert_bool(rows[2]["me"]).is_true()


func test_slots_fill_the_gap_in_numbering() -> void:
	var rows := M.slots([{"slot": 1, "hero_id": "fantassin"}, {"slot": 3, "hero_id": "severe"}], 4, [], 1, {})
	assert_array(rows.map(func(r: Dictionary) -> int: return int(r["slot"]))).is_equal([1, 2, 3, 4])
	assert_str(rows[1]["state"]).is_equal(M.STATE_EMPTY)


func test_slots_ignore_bad_entries() -> void:
	var rows := M.slots(["x", 5, {"slot": 1, "hero_id": "fantassin"}], 2, [], 1, {})
	assert_int(rows.size()).is_equal(2)


func test_picks_groups_slots_by_hero() -> void:
	var picks := M.picks([{"slot": 3, "hero_id": "breche"}, {"slot": 1, "hero_id": "breche"}, {"slot": 2, "hero_id": "severe"}, {"slot": 4, "hero_id": ""}])
	assert_array(picks["breche"]).is_equal([1, 3])
	assert_array(picks["severe"]).is_equal([2])
	assert_bool(picks.has("")).is_false()


func test_state_keys_exist_in_fr_po() -> void:
	var po := FileAccess.get_file_as_string("res://assets/i18n/fr.po")
	for state: String in [M.STATE_HOST, M.STATE_LOCKED, M.STATE_CHOOSING, M.STATE_EMPTY]:
		assert_bool(po.contains('msgid "%s"' % M.state_key(state))).override_failure_message(state).is_true()
