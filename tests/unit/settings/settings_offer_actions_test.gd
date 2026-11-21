extends GdUnitTestSuite
## Plan multijoueur E05b ; ADR-0010 ; GDD Multijoueur PVE, Améliorations, « Touche proposée » : actions remappables
## `open_offer` (C + Souris 4 / LB), `offer_prev` / `offer_next` (molette, ←/→, stick droit, croix ←/→) et
## `offer_reroll` (R / croix ↑), sans conflit avec les commandes existantes.

const M := preload("res://src/core/settings_model.gd")


func test_offer_actions_have_the_decided_default_bindings() -> void:
	var b := M.default_bindings()
	assert_dict(b["open_offer"]["kb"]).is_equal({"t": "key", "c": KEY_C})
	assert_dict(b["open_offer"]["pad"]).is_equal({"t": "pad", "c": JOY_BUTTON_LEFT_SHOULDER})
	assert_dict(b["offer_next"]["kb"]).is_equal({"t": "mouse", "c": MOUSE_BUTTON_WHEEL_DOWN})
	assert_dict(b["offer_reroll"]["kb"]).is_equal({"t": "key", "c": KEY_R})
	assert_dict(b["offer_reroll"]["pad"]).is_equal({"t": "pad", "c": JOY_BUTTON_DPAD_UP})
	assert_array(M.effective_extras(b, "open_offer")).is_equal([{"t": "mouse", "c": MOUSE_BUTTON_XBUTTON1}])


func test_default_bindings_have_no_conflict() -> void:
	var b := M.default_bindings()
	for id: String in b:
		for slot in [M.SLOT_KB, M.SLOT_PAD]:
			var d: Dictionary = (b[id] as Dictionary).get(slot, {})
			if not d.is_empty():
				assert_str(M.find_conflict(b, id, d)).override_failure_message("%s/%s" % [id, slot]).is_empty()
		# Les liaisons fixes ne doublent aucune commande remappable
		assert_int(M.effective_extras(b, id).size()).is_equal((M.action_info(id).get("extra", []) as Array).size())


func test_only_suspended_camera_may_share_the_right_stick() -> void:
	assert_bool(M.can_share("offer_next", "look_right")).is_true()
	assert_bool(M.can_share("look_left", "offer_prev")).is_true()
	assert_bool(M.can_share("offer_next", "dash")).is_false()
	assert_bool(M.can_share("open_offer", "look_right")).is_false()   # open_offer agit aussi en combat
	var b := M.default_bindings()
	assert_str(M.find_conflict(b, "offer_reroll", {"t": "key", "c": KEY_E})).is_equal("ultimate")


func test_merge_keeps_shared_stick_bindings() -> void:
	var b := M.merge_bindings({})
	assert_dict(b["look_right"]["pad"]).is_equal({"t": "axis", "c": JOY_AXIS_RIGHT_X, "v": 1})
	assert_dict(b["offer_next"]["pad"]).is_equal({"t": "axis", "c": JOY_AXIS_RIGHT_X, "v": 1})


func test_player_choice_on_mouse_four_removes_the_fixed_extra() -> void:
	var b := M.default_bindings()
	M.assign(b, "dash", {"t": "mouse", "c": MOUSE_BUTTON_XBUTTON1})
	assert_array(M.effective_extras(b, "open_offer")).is_empty()


func test_labels_name_pad_buttons_and_mouse_side_buttons() -> void:
	assert_str(M.label_of({"t": "pad", "c": JOY_BUTTON_LEFT_SHOULDER})).is_equal("LB")
	assert_str(M.label_of({"t": "mouse", "c": MOUSE_BUTTON_XBUTTON1})).is_equal("Souris 4")
	assert_str(M.label_of({"t": "axis", "c": JOY_AXIS_RIGHT_X, "v": 1})).is_equal("Stick D →")
	assert_str(M.label_of({"t": "key", "c": KEY_C})).is_equal("C")
