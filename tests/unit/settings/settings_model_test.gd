extends GdUnitTestSuite

const M := preload("res://src/core/settings_model.gd")


func test_defaults_cover_all_actions() -> void:
	var b := M.default_bindings()
	assert_int(b.size()).is_equal(M.ACTIONS.size())
	assert_bool(b.has("sheet")).is_true()
	assert_array(M.missing_keyboard_actions(b)).is_empty()


func test_event_roundtrip() -> void:
	for d in [{"t": "key", "c": KEY_Q}, {"t": "mouse", "c": MOUSE_BUTTON_RIGHT}, {"t": "pad", "c": JOY_BUTTON_X}, {"t": "axis", "c": JOY_AXIS_LEFT_X, "v": -1}]:
		var ev := M.dict_to_event(d)
		assert_object(ev).is_not_null()
		assert_dict(M.event_to_dict(ev)).is_equal(d)


func test_assign_swaps_on_conflict() -> void:
	var b := M.default_bindings()
	var swapped := M.assign(b, "jump", {"t": "key", "c": KEY_E})  # E = ultime
	assert_str(swapped).is_equal("ultimate")
	assert_int(int(b["jump"]["kb"]["c"])).is_equal(KEY_E)
	assert_int(int(b["ultimate"]["kb"]["c"])).is_equal(KEY_SPACE)


func test_assign_without_conflict() -> void:
	var b := M.default_bindings()
	assert_str(M.assign(b, "dash", {"t": "key", "c": KEY_G})).is_empty()
	assert_int(int(b["dash"]["kb"]["c"])).is_equal(KEY_G)


func test_pad_and_keyboard_slots_independent() -> void:
	var b := M.default_bindings()
	assert_str(M.find_conflict(b, "dash", {"t": "pad", "c": JOY_BUTTON_A})).is_equal("jump")
	assert_str(M.find_conflict(b, "dash", {"t": "key", "c": KEY_G})).is_empty()


func test_capture_rules() -> void:
	var esc := InputEventKey.new()
	esc.physical_keycode = KEY_ESCAPE
	esc.pressed = true
	assert_bool(M.is_capturable(esc)).is_false()
	var k := InputEventKey.new()
	k.physical_keycode = KEY_G
	k.pressed = true
	assert_bool(M.is_capturable(k)).is_true()
	var weak := InputEventJoypadMotion.new()
	weak.axis_value = 0.3
	assert_bool(M.is_capturable(weak)).is_false()


func test_merge_ignores_garbage_and_duplicates() -> void:
	var saved := {"jump": {"kb": {"t": "key", "c": KEY_W}}, "dash": "oops", "nope": {}}
	var b := M.merge_bindings(saved)
	assert_int(b.size()).is_equal(M.ACTIONS.size())
	assert_str(M.find_conflict(b, "jump", b["jump"]["kb"])).is_empty()


func test_clamp_video() -> void:
	var v := M.clamp_video({"fov": 500.0, "scale_3d": 0.1, "msaa_3d": 9, "fps_cap": -3, "vsync": "x"})
	assert_float(v["fov"]).is_equal(110.0)
	assert_float(v["scale_3d"]).is_equal(0.5)
	assert_int(v["msaa_3d"]).is_equal(3)
	assert_int(v["fps_cap"]).is_equal(0)
	assert_bool(v["vsync"]).is_true()
