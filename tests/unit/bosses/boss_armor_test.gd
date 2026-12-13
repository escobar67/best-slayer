extends GdUnitTestSuite
## Armure adaptative à palier du boss final (bosses.json > armor).

const BossArmor := preload("res://src/gameplay/bosses/boss_armor.gd")

const CFG := {"enabled": true, "window_ticks": 300, "threshold_share": 0.1, "max_tier": 2,
	"reduction_per_tier": 0.2, "calm_ticks": 100}


func test_disabled_armor_never_reduces_damage() -> void:
	var a := BossArmor.new({"enabled": false})
	a.record(5000.0, 1000.0)
	assert_float(a.damage_mult()).is_equal(1.0)


func test_burst_over_threshold_raises_one_tier() -> void:
	var a := BossArmor.new(CFG)
	a.record(60.0, 1000.0)
	assert_int(a.tier).is_equal(0)
	a.record(60.0, 1000.0)
	assert_int(a.tier).is_equal(1)
	assert_float(a.damage_mult()).is_equal_approx(0.8, 0.0001)


func test_tier_is_capped_at_max_tier() -> void:
	var a := BossArmor.new(CFG)
	for i in 10:
		a.record(500.0, 1000.0)
	assert_int(a.tier).is_equal(2)
	assert_float(a.damage_mult()).is_equal_approx(0.6, 0.0001)


func test_slow_damage_outside_window_does_not_raise_tier() -> void:
	var a := BossArmor.new(CFG)
	for i in 6:
		a.record(60.0, 1000.0)
		for t in 301:
			a.tick()
	assert_int(a.tier).is_equal(0)


func test_tier_falls_after_calm_period() -> void:
	var a := BossArmor.new(CFG)
	a.record(500.0, 1000.0)
	assert_int(a.tier).is_equal(1)
	for t in 100:
		a.tick()
	assert_int(a.tier).is_equal(0)
