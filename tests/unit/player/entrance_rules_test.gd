extends GdUnitTestSuite
## Séquences d'arrivée, de mort, de réapparition et de relève (refonte squelettique du 2026-11-25) — lecture des données
## et courbes pures de entrance_rules.gd. Le corps n'est plus jamais mis à l'échelle.

const Rules := preload("res://src/gameplay/player/entrance_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const HEROES := ["fantassin", "severe", "breche", "demain_9"]


func _entrance(hero: String) -> Dictionary:
	var f := FileAccess.open("res://assets/data/heroes/%s.json" % hero, FileAccess.READ)
	return (JSON.parse_string(f.get_as_text()) as Dictionary)["entrance"]


func test_every_hero_has_four_phases_with_ordered_keys_and_short_lock() -> void:
	var prep := float(GameData.get_domain("arena_waves").get("prep_time", 5.0))
	for h: String in HEROES:
		var e := _entrance(h)
		for phase: String in Rules.PHASES:
			var p := Rules.resolve(e, phase)
			var keys: Array = p.get("keys", [])
			assert_bool(keys.size() >= 2).override_failure_message("%s %s : clés" % [h, phase]).is_true()
			assert_bool(Rules.keys_ordered(keys)).override_failure_message("%s %s : ordre" % [h, phase]).is_true()
		var arrival := Rules.resolve(e, "arrival")
		assert_float(float(arrival["lock_s"])).is_less(prep)
		assert_float(float(arrival["lock_s"])).is_less_equal(Rules.duration(arrival))
		assert_float(Rules.duration(arrival)).is_between(1.6, 3.0)


func test_no_scale_anywhere_in_entrance_data() -> void:
	# Retour de Juan David (2026-11-25) : plus d'aplatissement ni de rebond d'échelle du corps
	for h: String in HEROES:
		var text := JSON.stringify(_entrance(h))
		for word: String in ["\"scale\"", "squash", "LYING", "start_scale", "overshoot", "wobble"]:
			assert_bool(text.contains(word)).override_failure_message("%s : %s" % [h, word]).is_false()


func test_body_offset_returns_to_zero_and_death_never_moves_the_body() -> void:
	for h: String in HEROES:
		var e := _entrance(h)
		for phase: String in ["arrival", "respawn", "revive"]:
			var p := Rules.resolve(e, phase)
			var end := Rules.duration(p)
			assert_float(Rules.track(p.get("offset", []), end, "up", 0.0)).is_equal_approx(0.0, 0.001)
			assert_float(Rules.track(p.get("offset", []), end, "back", 0.0)).is_equal_approx(0.0, 0.001)
		assert_bool((Rules.resolve(e, "death").get("offset", []) as Array).is_empty()).is_true()


func test_death_ends_on_last_frame_of_a_clip_and_standing_phases_end_idle() -> void:
	for h: String in HEROES:
		var e := _entrance(h)
		var death: Array = Rules.resolve(e, "death")["keys"]
		var last: Dictionary = death.back()
		# Corps à terre : la dernière image d'un clip de mort, ou une pose couchée fabriquée (Sévère), jamais debout
		if last.has("clip"):
			assert_float(float(last.get("to", 1.0))).is_equal(1.0)
		else:
			assert_str(str(last.get("pose", "idle"))).override_failure_message(h).is_not_equal("idle")
		for phase: String in ["arrival", "respawn", "revive"]:
			var keys: Array = Rules.resolve(e, phase)["keys"]
			assert_str(str((keys.back() as Dictionary).get("pose", ""))).override_failure_message("%s %s" % [h, phase]).is_equal("idle")


func test_respawn_is_a_shorter_arrival() -> void:
	for h: String in HEROES:
		var e := _entrance(h)
		var a := Rules.resolve(e, "arrival")
		var r := Rules.resolve(e, "respawn")
		assert_float(Rules.duration(r)).is_less(Rules.duration(a))
		assert_float(absf(Rules.track(r.get("offset", []), 0.0, "up", 0.0))).is_less_equal(absf(Rules.track(a.get("offset", []), 0.0, "up", 0.0)))


func test_arrivals_start_displaced_where_the_style_needs_it() -> void:
	assert_float(Rules.track(Rules.resolve(_entrance("fantassin"), "arrival")["offset"], 0.0, "up", 0.0)).is_greater(4.0)
	assert_float(Rules.track(Rules.resolve(_entrance("severe"), "arrival")["offset"], 0.0, "up", 0.0)).is_greater(3.0)
	assert_float(Rules.track(Rules.resolve(_entrance("breche"), "arrival")["offset"], 0.0, "up", 0.0)).is_less(-1.0)
	assert_float(Rules.track(Rules.resolve(_entrance("demain_9"), "arrival")["offset"], 0.0, "back", 0.0)).is_greater(3.0)


func test_curves_start_at_zero_end_at_one_and_shape_as_named() -> void:
	for c: String in Rules.EASES:
		assert_float(Rules.curve(c, 0.0)).is_equal_approx(0.0, 0.0001)
		assert_float(Rules.curve(c, 1.0)).is_equal_approx(1.0, 0.0001)
	assert_float(Rules.curve("in", 0.5)).is_less(0.5)
	assert_float(Rules.curve("out", 0.5)).is_greater(0.5)
	assert_float(Rules.curve("snap", 0.25)).is_greater(Rules.curve("out", 0.25))


func test_track_interpolates_between_keys_and_holds_outside() -> void:
	var keys := [{"t": 1.0, "up": 4.0}, {"t": 3.0, "up": 0.0, "ease": "linear"}]
	assert_float(Rules.track(keys, 0.0, "up", 9.0)).is_equal(4.0)
	assert_float(Rules.track(keys, 2.0, "up", 9.0)).is_equal_approx(2.0, 0.0001)
	assert_float(Rules.track(keys, 5.0, "up", 9.0)).is_equal(0.0)
	assert_float(Rules.track([], 1.0, "up", 9.0)).is_equal(9.0)
	assert_float(Rules.track(keys, 2.0, "back", 7.0)).is_equal(7.0)


func test_resolve_from_scales_time_and_offset() -> void:
	var e := {"arrival": {"blend_in": 0.0, "keys": [{"t": 0.0, "pose": "a"}, {"t": 2.0, "pose": "idle"}], "offset": [{"t": 0.0, "up": 10.0}, {"t": 1.0, "up": 0.0}]},
		"respawn": {"from": "arrival", "time_scale": 0.5, "offset_factor": 0.4}}
	var r := Rules.resolve(e, "respawn")
	assert_float(Rules.duration(r)).is_equal_approx(1.0, 0.0001)
	assert_float(Rules.track(r["offset"], 0.0, "up", 0.0)).is_equal_approx(4.0, 0.0001)
	# Même entrée sans fondu que l'arrivée : sinon une image montrait le corps couché en haut de la chute
	assert_float(float(r["blend_in"])).is_equal(0.0)
	# La phase source n'est pas modifiée
	assert_float(float((e["arrival"]["keys"] as Array)[1]["t"])).is_equal(2.0)


func test_segment_is_deterministic() -> void:
	var keys: Array = Rules.resolve(_entrance("severe"), "arrival")["keys"]
	assert_dict(Rules.segment(keys, 0.37)).is_equal(Rules.segment(keys, 0.37))
