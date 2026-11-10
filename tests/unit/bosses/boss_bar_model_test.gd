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
