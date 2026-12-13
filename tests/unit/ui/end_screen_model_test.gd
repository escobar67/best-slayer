extends GdUnitTestSuite
## Écran de fin refait (2026-12-10, maquette validée par Juan David) : modèle pur `end_screen_model.gd`.

const M := preload("res://src/ui/end_screen_model.gd")


func test_kicker_names_the_final_boss_only_on_victory() -> void:
	assert_str(M.kicker(true, "Le Contremaître")).contains("LE CONTREMAÎTRE")
	assert_str(M.kicker(false, "Le Contremaître")).is_empty()
	assert_str(M.kicker(true, "  ")).is_empty()


func test_subtitle_skips_missing_parts() -> void:
	var full := M.subtitle("Fantassin", "La Fonderie", 20, 20, 21)
	for part in ["Fantassin", "La Fonderie", "20 / 20", "21"]:
		assert_str(full).contains(part)
	assert_str(M.subtitle("", "", 0, 0, 0)).is_empty()


func test_group_digits_inserts_thin_spaces_by_thousands() -> void:
	assert_str(M.group_digits(294271)).is_equal("294 271")
	assert_str(M.group_digits(999)).is_equal("999")
	assert_str(M.group_digits(1000000)).is_equal("1 000 000")


func test_tiles_put_damage_first_and_big_and_keep_the_clock() -> void:
	# Act
	var tiles := M.tiles(true, 744.0, 495, 294271, 2, {})
	# Assert
	assert_str(str(tiles[0]["id"])).is_equal("damage")
	assert_bool(bool(tiles[0]["big"])).is_true()
	assert_array(tiles.map(func(t: Dictionary) -> String: return str(t["id"]))).is_equal(["damage", "time", "kills", "bosses"])
	assert_str(M.tile_text("clock", 744.0)).is_equal("12:24")


func test_tiles_without_damage_or_bosses_drop_those_tiles() -> void:
	var tiles := M.tiles(false, 60.0, 3, -1, -1, {})
	assert_array(tiles.map(func(t: Dictionary) -> String: return str(t["id"]))).is_equal(["time", "kills"])


func test_mastery_bar_starts_where_the_rank_was_before_the_match() -> void:
	# Arrange : rang 5 de 1 000 à 1 470 PM, 1 395 PM après un gain de 60
	var report := {"pm_gained": 60, "pm_total": 1395, "rank_before": 5, "rank_after": 5, "victory_bonus": 30,
		"accomplished": [{"label": "Vaincre 2 boss dans la même partie", "pm": 30}],
		"progress": {"floor": 1000, "next": 1470, "ratio": 395.0 / 470.0}}
	# Act
	var v := M.mastery(report)
	# Assert
	assert_float(float(v["ratio_before"])).is_equal_approx(335.0 / 470.0, 0.0001)
	assert_float(float(v["ratio_after"])).is_equal_approx(395.0 / 470.0, 0.0001)
	assert_int((v["objectives"] as Array).size()).is_equal(2)
	assert_str(str(v["next_text"])).contains("75")


func test_mastery_after_a_rank_up_fills_the_new_rank_from_zero() -> void:
	var v := M.mastery({"pm_gained": 100, "pm_total": 1020, "rank_before": 5, "rank_after": 6,
		"progress": {"floor": 1000, "next": 1500, "ratio": 0.04}})
	assert_float(float(v["ratio_before"])).is_equal(0.0)
	assert_bool(bool(v["rank_up"])).is_true()


func test_mastery_is_hidden_without_report() -> void:
	assert_bool(bool(M.mastery({})["visible"])).is_false()


func test_compact_sources_groups_the_small_ones() -> void:
	var rows := [{"label": "a", "share": 0.7}, {"label": "b", "share": 0.09}, {"label": "c", "share": 0.07},
		{"label": "d", "share": 0.05}, {"label": "e", "share": 0.04}, {"label": "f", "share": 0.05}]
	var out := M.compact_sources(rows, 3)
	assert_int(out.size()).is_equal(4)
	assert_str(str(out[3]["kind"])).is_equal("other")
	assert_float(float(out[3]["share"])).is_equal_approx(0.14, 0.0001)
	# Une seule source de trop : gardée telle quelle (pas de ligne « 1 autre source »)
	assert_int(M.compact_sources(rows.slice(0, 4), 3).size()).is_equal(4)


func test_intro_curves_start_at_zero_and_settle() -> void:
	assert_float(M.step(0.0, 0.5, 1.0)).is_equal(0.0)
	assert_float(M.step(2.0, 0.5, 1.0)).is_equal(1.0)
	assert_float(M.count(495.0, INF, 0.0, 1.0)).is_equal(495.0)
	assert_float(M.slam_scale(0.0, 0.0, 0.45, 1.6)).is_equal(1.6)
	assert_float(M.slam_scale(1.0, 0.0, 0.45, 1.6)).is_equal(1.0)
	assert_float(M.flash(0.12, 0.12, 0.7)).is_equal(1.0)
	assert_float(M.flash(1.0, 0.12, 0.7)).is_equal(0.0)
