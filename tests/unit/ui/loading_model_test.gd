extends GdUnitTestSuite
## Logique de l'écran de chargement (GDD Menus & hub R11) : progression, fermeture, astuces, cartes de joueurs.

const M := preload("res://src/ui/loading_model.gd")


func test_config_overrides_and_defaults() -> void:
	var cfg := M.config({"loading_screen": {"min_show_s": 3.0}})
	assert_float(cfg["min_show_s"]).is_equal(3.0)
	assert_float(cfg["load_share"]).is_equal(M.defaults()["load_share"])
	assert_float(M.config({})["min_show_s"]).is_equal(M.defaults()["min_show_s"])


func test_shown_progress_is_monotonic_across_stages() -> void:
	var load_end := M.shown_progress(M.STAGE_LOAD, 1.0, 0.8)
	var build := M.shown_progress(M.STAGE_BUILD, 0.0, 0.8)
	assert_float(M.shown_progress(M.STAGE_LOAD, 0.5, 0.8)).is_equal_approx(0.4, 0.0001)
	assert_float(build).is_greater_equal(load_end)
	assert_float(build).is_less(1.0)
	assert_float(M.shown_progress(M.STAGE_WAIT, 0.0, 0.8)).is_equal(build)
	assert_float(M.shown_progress(M.STAGE_READY, 0.0, 0.8)).is_equal(1.0)


func test_shown_progress_clamps_raw() -> void:
	assert_float(M.shown_progress(M.STAGE_LOAD, -3.0, 0.8)).is_equal(0.0)
	assert_float(M.shown_progress(M.STAGE_LOAD, 9.0, 0.8)).is_equal_approx(0.8, 0.0001)


func test_stage_key_falls_back_to_load() -> void:
	assert_str(M.stage_key(M.STAGE_WAIT)).is_equal("loading.stage.wait")
	assert_str(M.stage_key("n_importe_quoi")).is_equal("loading.stage.load")


func test_can_close_needs_time_and_settled_frames() -> void:
	assert_bool(M.can_close(2.0, 1.6, 4, 4)).is_true()
	assert_bool(M.can_close(1.0, 1.6, 4, 4)).is_false()
	assert_bool(M.can_close(2.0, 1.6, 3, 4)).is_false()


func test_next_tip_cycles() -> void:
	assert_int(M.next_tip(0, 9, 3)).is_equal(3)
	assert_int(M.next_tip(9, 9)).is_equal(1)
	assert_int(M.next_tip(4, 9)).is_equal(5)
	assert_int(M.next_tip(0, 0)).is_equal(0)
	assert_int(M.next_tip(0, 9, 99)).is_equal(9)


func test_tip_keys_exist_in_fr_po() -> void:
	var po := FileAccess.get_file_as_string("res://assets/i18n/fr.po")
	var count := int(M.defaults()["tip_count"])
	for i in range(1, count + 1):
		var keys := M.tip_keys(i)
		assert_bool(po.contains('msgid "%s"' % keys["tip"])).override_failure_message("manque %s" % keys["tip"]).is_true()
		assert_bool(po.contains('msgid "%s"' % keys["quip"])).override_failure_message("manque %s" % keys["quip"]).is_true()
	for stage: String in M.STAGES:
		assert_bool(po.contains('msgid "%s"' % M.stage_key(stage))).override_failure_message(stage).is_true()


func test_cards_solo_has_one_hero() -> void:
	var cards := M.cards([], "fantassin", 0, {})
	assert_int(cards.size()).is_equal(1)
	assert_str(cards[0]["hero_id"]).is_equal("fantassin")
	assert_bool(cards[0]["me"]).is_false()


func test_cards_coop_sorted_and_marks_me() -> void:
	var cards := M.cards([{"slot": 3, "hero_id": "severe"}, {"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "breche"}], "", 3, {})
	assert_int(cards.size()).is_equal(3)
	assert_int(cards[0]["slot"]).is_equal(1)
	assert_int(cards[2]["slot"]).is_equal(3)
	assert_bool(cards[2]["me"]).is_true()
	assert_bool(cards[0]["me"]).is_false()
