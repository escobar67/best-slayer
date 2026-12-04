extends GdUnitTestSuite
## Arrivée des boss (2026-12-04, src/vfx/boss_arrival.gd) : courbes pures de sortie de terre, grondement et bond.

const BossArrival := preload("res://src/vfx/boss_arrival.gd")

const CFG := {"rise_start": 0.2, "reveal_share": 0.5, "rumble_min": 0.1, "rumble_max": 0.3, "hop_s": 0.4}
const INTRO := 4.0


func test_reveal_time_is_a_share_of_the_intro() -> void:
	assert_float(BossArrival.reveal_time(INTRO, CFG)).is_equal_approx(2.0, 0.0001)
	assert_float(BossArrival.reveal_time(INTRO, {"reveal_share": 1.7})).is_equal_approx(4.0, 0.0001)


func test_boss_stays_buried_then_rises_faster_and_faster_until_impact() -> void:
	assert_float(BossArrival.rise(0.0, INTRO, CFG)).is_equal(0.0)
	assert_float(BossArrival.rise(0.8, INTRO, CFG)).is_equal(0.0)
	var a := BossArrival.rise(1.2, INTRO, CFG)
	var b := BossArrival.rise(1.6, INTRO, CFG)
	var c := BossArrival.rise(1.99, INTRO, CFG)
	assert_float(a).is_greater(0.0)
	assert_float(b - a).is_greater(a)   # la montée accélère
	assert_float(c).is_less(1.0)
	assert_float(BossArrival.rise(2.0, INTRO, CFG)).is_equal(1.0)
	assert_float(BossArrival.rise(3.5, INTRO, CFG)).is_equal(1.0)


func test_rumble_grows_until_impact_then_stops() -> void:
	var early := BossArrival.rumble(0.1, INTRO, CFG)
	var late := BossArrival.rumble(1.9, INTRO, CFG)
	assert_float(early).is_greater_equal(0.1)
	assert_float(late).is_greater(early)
	assert_float(late).is_less_equal(0.3)
	assert_float(BossArrival.rumble(2.0, INTRO, CFG)).is_equal(0.0)


func test_hop_only_right_after_impact() -> void:
	assert_float(BossArrival.hop(1.9, INTRO, CFG)).is_equal(0.0)
	assert_float(BossArrival.hop(2.2, INTRO, CFG)).is_equal_approx(1.0, 0.0001)
	assert_float(BossArrival.hop(2.5, INTRO, CFG)).is_equal(0.0)
