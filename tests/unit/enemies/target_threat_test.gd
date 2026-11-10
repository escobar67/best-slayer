extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-04 (F1) — cible par menace et hystérésis. Story ia-003.

const TargetSelector := preload("res://src/gameplay/enemies/target_selector.gd")
const GameData := preload("res://src/core/game_data.gd")

const A := 1
const B := 2


func _selector() -> RefCounted:
	var s := TargetSelector.new()
	s.configure(GameData.load_json("res://assets/data/enemies.json")["ai"]["targeting"])
	return s


func _cands(da: float, db: float) -> Array:
	return [{"key": A, "slot": 0, "distance": da, "targetable": true},
			{"key": B, "slot": 1, "distance": db, "targetable": true}]


func test_gdd_example_hitter_far_beats_near_idle_hero() -> void:
	# A à 5 m, B à 9 m qui a frappé il y a 1 s → s_A = 5, s_B = 3 → B
	var s := _selector()
	s.record_hit(B, 9.0)
	assert_int(s.pick(_cands(5.0, 9.0), 10.0)).is_equal(B)


func test_target_kept_until_switch_cooldown_elapsed() -> void:
	var s := _selector()
	s.record_hit(B, 9.0)
	s.pick(_cands(5.0, 9.0), 10.0)          # B choisi à t = 10
	s.record_hit(A, 11.0)                    # A frappe 1 s plus tard : s_A = −1, s_B = 3
	assert_int(s.pick(_cands(5.0, 9.0), 11.0)).is_equal(B)
	assert_int(s.pick(_cands(5.0, 9.0), 11.95)).is_equal(B)
	assert_int(s.pick(_cands(5.0, 9.0), 12.0)).is_equal(A)


func test_small_score_gap_does_not_switch() -> void:
	var s := _selector()
	assert_int(s.pick(_cands(5.0, 6.0), 0.0)).is_equal(A)
	# B passe à 3,5 m : s_B = 3,5 n'est pas < 5 − 2 → on garde A, même longtemps après
	assert_int(s.pick(_cands(5.0, 3.5), 10.0)).is_equal(A)
	assert_int(s.pick(_cands(5.0, 2.9), 10.0)).is_equal(B)


func test_threat_expires_after_window() -> void:
	var s := _selector()
	s.record_hit(B, 0.0)
	assert_float(s.score(B, 9.0, 3.0)).is_equal_approx(3.0, 0.0001)
	assert_float(s.score(B, 9.0, 3.01)).is_equal_approx(9.0, 0.0001)


func test_tie_goes_to_lowest_slot() -> void:
	var s := _selector()
	var c := [{"key": B, "slot": 1, "distance": 5.0, "targetable": true},
			{"key": A, "slot": 0, "distance": 5.0, "targetable": true}]
	assert_int(s.pick(c, 0.0)).is_equal(A)


func test_solo_hero_always_targeted() -> void:
	var s := _selector()
	assert_int(s.pick([{"key": A, "slot": 0, "distance": 40.0, "targetable": true}], 0.0)).is_equal(A)
