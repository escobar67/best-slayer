extends GdUnitTestSuite
## Story boss-006 — Barre de boss, logique pure (GDD Boss scriptés, UI Requirements).

const BossBarModel := preload("res://src/ui/boss_bar_model.gd")


func test_mid_boss_has_one_marker_at_half() -> void:
	assert_array(BossBarModel.phase_marker_anchors([0.5])).is_equal([0.5])


func test_final_boss_markers_are_sorted_descending() -> void:
	assert_array(BossBarModel.phase_marker_anchors([0.33, 0.66])).is_equal([0.66, 0.33])


func test_out_of_range_thresholds_are_ignored() -> void:
	assert_array(BossBarModel.phase_marker_anchors([0.0, 1.0, 1.5, -0.2])).is_empty()


func test_stun_display_ends_only_when_gauge_back_to_zero() -> void:
	assert_bool(BossBarModel.stun_display_ends(true, 0.0)).is_true()
	assert_bool(BossBarModel.stun_display_ends(true, 100.0)).is_false()
	assert_bool(BossBarModel.stun_display_ends(false, 0.0)).is_false()


# --- Barre épique (2026-12-03) ----------------------------------------------------------------------------

func test_fill_ratio_rises_from_empty_to_full_over_the_fill_time() -> void:
	assert_float(BossBarModel.fill_ratio(0.0, 2.0)).is_equal(0.0)
	assert_float(BossBarModel.fill_ratio(1.0, 2.0)).is_equal_approx(0.875, 0.0001)
	assert_float(BossBarModel.fill_ratio(2.0, 2.0)).is_equal(1.0)
	assert_float(BossBarModel.fill_ratio(9.0, 2.0)).is_equal(1.0)


func test_fill_ratio_without_fill_time_is_full_at_once() -> void:
	assert_float(BossBarModel.fill_ratio(0.0, 0.0)).is_equal(1.0)


func test_damage_trail_holds_then_catches_up_without_going_below_health() -> void:
	var s := BossBarModel.trail_step(0.8, 0.6, 0.4, 0.25, 0.5)
	assert_float(float(s["trail"])).is_equal(0.8)   # attente
	assert_float(float(s["hold"])).is_equal_approx(0.15, 0.0001)
	s = BossBarModel.trail_step(0.8, 0.6, 0.0, 0.2, 0.5)
	assert_float(float(s["trail"])).is_equal_approx(0.7, 0.0001)   # rejoint à 0,5 / s
	s = BossBarModel.trail_step(0.62, 0.6, 0.0, 1.0, 0.5)
	assert_float(float(s["trail"])).is_equal(0.6)   # jamais sous la vie


func test_damage_trail_follows_health_back_up() -> void:
	var s := BossBarModel.trail_step(0.5, 0.7, 0.3, 0.1, 0.5)
	assert_float(float(s["trail"])).is_equal(0.7)


func test_markers_passed_counts_crossed_thresholds() -> void:
	assert_int(BossBarModel.markers_passed(1.0, [0.66, 0.33])).is_equal(0)
	assert_int(BossBarModel.markers_passed(0.66, [0.66, 0.33])).is_equal(1)
	assert_int(BossBarModel.markers_passed(0.1, [0.66, 0.33])).is_equal(2)


func test_roman_numerals_for_phases() -> void:
	assert_str(BossBarModel.roman(2)).is_equal("II")
	assert_str(BossBarModel.roman(3)).is_equal("III")
	assert_str(BossBarModel.roman(12)).is_equal("12")


func test_phase_line_reads_the_data_then_falls_back() -> void:
	var boss := {"phase_titles": {"2": "Heures supplémentaires."}}
	assert_str(BossBarModel.phase_line(boss, 2)).is_equal("Heures supplémentaires.")
	assert_str(BossBarModel.phase_line(boss, 3)).is_equal("Dernière ligne droite.")
	assert_str(BossBarModel.phase_line({}, 2)).is_equal("Il s'énerve.")
