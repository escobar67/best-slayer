extends GdUnitTestSuite
## Story boss-001 — Télégraphes et rythme (GDD Boss scriptés R3, R5 ; CA-03).

const Rules := preload("res://src/gameplay/bosses/boss_rules.gd")
const Selector := preload("res://src/gameplay/bosses/boss_attack_selector.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")

const MIN_TICKS := 30


func test_500_attacks_of_each_boss_never_under_30_ticks() -> void:  # CA-03
	var all := GameData.get_domain("bosses")
	var min_s := float(all["min_telegraph"])
	var too_short: Array[String] = []
	for boss_id: String in ["contremaitre", "mere_crachat", "grand_recycleur"]:
		var sel: RefCounted = Selector.new((all[boss_id] as Dictionary)["attacks"], all["selection"])
		var rng := GameRng.new(31)
		var count := 0
		var i := 0
		while count < 500:
			var phase := 1 + (i / 50) % 3
			var id: String = sel.choose(rng, phase, float(i % 12))
			i += 1
			for t in 120:
				sel.tick()
			if id == "":
				continue
			count += 1
			var ticks := Rules.telegraph_ticks(float((sel.attacks[id] as Dictionary).get("windup", 0.0)), min_s)
			if ticks < MIN_TICKS:
				too_short.append("%s/%s : %d" % [boss_id, id, ticks])
	assert_array(too_short).is_empty()


func test_short_windup_is_raised_to_minimum() -> void:
	assert_int(Rules.telegraph_ticks(0.2, 0.5)).is_equal(30)
	assert_int(Rules.telegraph_ticks(0.8, 0.5)).is_equal(48)


func test_min_telegraph_data_is_half_a_second() -> void:
	assert_float(float(GameData.get_domain("bosses")["min_telegraph"])).is_equal(0.5)


func test_recovery_shortens_each_phase() -> void:
	assert_int(Rules.recover_ticks(1.0, 1, 0.8)).is_equal(60)
	assert_int(Rules.recover_ticks(1.0, 2, 0.8)).is_equal(48)
	assert_int(Rules.recover_ticks(1.0, 3, 0.8)).is_equal(38)
