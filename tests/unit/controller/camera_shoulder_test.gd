extends GdUnitTestSuite
## Vue à l'épaule (2026-11-23) : décalage voulu du bras de caméra, `player.gd > shoulder_target` (pur).

const Player := preload("res://src/gameplay/player/player.gd")
const OFFSET := 0.75
const MARGIN := 0.3


func test_full_offset_when_nothing_blocks() -> void:
	assert_float(Player.shoulder_target(OFFSET, 1.0, INF, MARGIN)).is_equal_approx(OFFSET, 0.0001)


func test_part_scales_the_offset_and_is_clamped() -> void:
	assert_float(Player.shoulder_target(OFFSET, 0.5, INF, MARGIN)).is_equal_approx(OFFSET * 0.5, 0.0001)
	assert_float(Player.shoulder_target(OFFSET, 0.0, INF, MARGIN)).is_equal(0.0)
	assert_float(Player.shoulder_target(OFFSET, 3.0, INF, MARGIN)).is_equal_approx(OFFSET, 0.0001)
	assert_float(Player.shoulder_target(OFFSET, -1.0, INF, MARGIN)).is_equal(0.0)


func test_wall_on_the_right_shrinks_the_offset_and_keeps_the_margin() -> void:
	# Mur à 0,6 m : on garde 0,3 m devant lui
	assert_float(Player.shoulder_target(OFFSET, 1.0, 0.6, MARGIN)).is_equal_approx(0.3, 0.0001)
	# Mur plus près que la marge : héros centré, jamais de décalage négatif
	assert_float(Player.shoulder_target(OFFSET, 1.0, 0.1, MARGIN)).is_equal(0.0)
	# Mur loin : sans effet
	assert_float(Player.shoulder_target(OFFSET, 1.0, 5.0, MARGIN)).is_equal_approx(OFFSET, 0.0001)


func test_no_offset_configured_means_centered_hero() -> void:
	assert_float(Player.shoulder_target(0.0, 1.0, INF, MARGIN)).is_equal(0.0)
