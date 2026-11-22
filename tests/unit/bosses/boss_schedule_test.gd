extends GdUnitTestSuite
## Story boss-004 — Tirage des boss, coop et rage (GDD Boss scriptés R1, R8, R10, F4 ; CA-01, CA-11, CA-12).

const Rules := preload("res://src/gameplay/bosses/boss_rules.gd")
const Stagger := preload("res://src/gameplay/bosses/boss_stagger.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const Rng := preload("res://src/core/rng.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")

const SEEDS := 1000


func _complete_mode() -> Dictionary:
	return (GameData.get_domain("arena_waves")["modes"] as Dictionary)["complete"]


func test_1000_seeds_mid_bosses_never_repeat_and_split_evenly() -> void:  # CA-01
	# Arrange
	var pool: Array = _complete_mode()["mid_boss_pool"]
	var first_counts := {}
	var repeats := 0
	for s in SEEDS:
		var rng := GameRng.new(Rng.derive_stream_seed(s + 1, "boss"))
		# Act : boss de 10:00 puis de 20:00
		var a := Rules.pick_mid_boss(pool, [], rng)
		var b := Rules.pick_mid_boss(pool, [a], rng)
		if a == b:
			repeats += 1
		first_counts[a] = int(first_counts.get(a, 0)) + 1
	# Assert
	assert_int(repeats).is_equal(0)
	for id: String in pool:
		var share := float(first_counts.get(id, 0)) / float(SEEDS)
		assert_float(share).is_between(0.47, 0.53)


func test_pick_ignores_pool_order() -> void:
	var a := Rules.pick_mid_boss(["contremaitre", "mere_crachat"], [], GameRng.new(42))
	var b := Rules.pick_mid_boss(["mere_crachat", "contremaitre"], [], GameRng.new(42))
	assert_str(a).is_equal(b)


func test_pick_with_every_boss_used_falls_back_to_full_pool() -> void:
	var id := Rules.pick_mid_boss(["contremaitre"], ["contremaitre"], GameRng.new(1))
	assert_str(id).is_equal("contremaitre")


func test_rage_at_32_minutes_turns_30_into_36() -> void:  # CA-11
	var rage := MatchMath.enrage_multiplier(32.0 * 60.0)
	assert_float(rage).is_equal_approx(1.2, 0.0001)
	assert_float(Rules.scaled_damage(30.0, 1.0, 1.0, rage)).is_equal_approx(36.0, 0.0001)


func test_rage_at_45_minutes_is_capped_at_two() -> void:  # CA-11
	var cap := float(_complete_mode()["enrage_max"])
	var rage := minf(MatchMath.enrage_multiplier(45.0 * 60.0), cap)
	assert_float(rage).is_equal(2.0)


## GDD Multijoueur PVE CA-04 (B1, B2 ; k = s = 1,35 depuis le 2026-11-22, tant que B4 n'est pas codé) : à 2 héros,
## PV ×2,35 et seuil 235 ; à 4 héros, PV ×5,05.
func test_coop_two_heroes_scale_slot_health_and_have_235_stagger() -> void:  # CA-12
	# Arrange
	var coop: Dictionary = GameData.get_domain("bosses")["coop"]
	var slot_hp := float((_complete_mode()["mid_boss_health"] as Array)[0])
	# Act
	var hp := slot_hp * Rules.coop_health_mult(2, float(coop["health_per_extra_hero"]))
	var gauge: RefCounted = Stagger.new(GameData.get_domain("bosses")["stagger"], 2, float(coop["stagger_per_extra_hero"]))
	# Assert
	assert_float(hp).is_equal_approx(slot_hp * 2.35, 0.001)
	assert_float(gauge.threshold).is_equal_approx(235.0, 0.001)
	assert_float(Rules.coop_health_mult(4, float(coop["health_per_extra_hero"]))).is_equal_approx(5.05, 0.0001)
	assert_float(Rules.coop_health_mult(1, float(coop["health_per_extra_hero"]))).is_equal(1.0)


func test_slot_damage_multipliers_match_f1() -> void:
	assert_array(_complete_mode()["mid_boss_damage_mult"]).is_equal([1.0, 1.4])
	assert_float(float((GameData.get_domain("bosses")["grand_recycleur"] as Dictionary)["damage_mult"])).is_equal(1.6)
