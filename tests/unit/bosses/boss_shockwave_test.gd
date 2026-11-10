extends GdUnitTestSuite
## Story boss-005 — Onde de choc en anneau, règle pure (GDD Boss scriptés, Coup de marteau ; CA-08 volet logique).

const Rules := preload("res://src/gameplay/bosses/boss_rules.gd")

const HALF_WIDTH := 0.5
const JUMP_HEIGHT := 0.6


func test_grounded_hero_in_ring_band_is_hit() -> void:
	assert_bool(Rules.ring_hits(6.0, 6.0, HALF_WIDTH, 0.0, JUMP_HEIGHT)).is_true()
	assert_bool(Rules.ring_hits(6.4, 6.0, HALF_WIDTH, 0.0, JUMP_HEIGHT)).is_true()


func test_jumping_hero_above_ring_is_not_hit() -> void:
	assert_bool(Rules.ring_hits(6.0, 6.0, HALF_WIDTH, JUMP_HEIGHT, JUMP_HEIGHT)).is_false()
	assert_bool(Rules.ring_hits(6.0, 6.0, HALF_WIDTH, 1.2, JUMP_HEIGHT)).is_false()


func test_hero_inside_or_outside_band_is_not_hit() -> void:
	assert_bool(Rules.ring_hits(4.0, 6.0, HALF_WIDTH, 0.0, JUMP_HEIGHT)).is_false()
	assert_bool(Rules.ring_hits(8.0, 6.0, HALF_WIDTH, 0.0, JUMP_HEIGHT)).is_false()
