extends GdUnitTestSuite
## Couvre : GDD Méta-progression F1, F2, CA-02, Edge Cases (abandon = 0 PM) ; données meta.json déclarées.
## Story : production/epics/meta-progression/story-001-donnees-pm-et-rang.md

const GameData := preload("res://src/core/game_data.gd")
const M := preload("res://src/core/meta_model.gd")

## Configuration de test : mêmes formules que le GDD, valeurs lisibles.
const CFG := {"pm_max": 120, "victory_bonus": 30, "rank": {"base": 100, "exponent": 1.5, "max": 50}}


func test_meta_domain_is_declared_and_loads_clean() -> void:
	GameData.load_all()
	assert_int(GameData.get_state()).is_equal(GameData.State.READY)
	var cfg := GameData.get_domain("meta")
	assert_int(int(cfg["pm_max"])).is_equal(120)
	assert_int(int(cfg["rank"]["max"])).is_equal(50)
	assert_float(float(cfg["rank"]["exponent"])).is_equal(1.5)
	assert_int((cfg["objectives"] as Array).size()).is_greater_equal(12)
	assert_int(int(cfg["active_objectives"])).is_equal(3)


func test_objectives_have_unique_ids_positive_pm_and_known_shape() -> void:
	var cfg := GameData.get_domain("meta")
	var seen := {}
	for o: Dictionary in cfg["objectives"]:
		assert_bool(seen.has(o["id"])).is_false()
		seen[o["id"]] = true
		assert_int(int(o["pm"])).is_greater(0)
		assert_str(str(o["label"])).is_not_empty()
		assert_bool([">=", "<=", "=="].has(str(o["op"]))).is_true()


func test_pm_sum_of_objectives_plus_victory_bonus() -> void:  # F1
	var r := M.match_pm("won", 70, CFG)
	assert_int(int(r["gained"])).is_equal(100)
	assert_bool(bool(r["capped"])).is_false()


func test_pm_capped_at_pm_max() -> void:  # CA-02
	var r := M.match_pm("won", 200, CFG)
	assert_int(int(r["raw"])).is_equal(230)
	assert_int(int(r["gained"])).is_equal(120)
	assert_bool(bool(r["capped"])).is_true()
	assert_int(int(M.match_pm("won", 90, CFG)["gained"])).is_equal(120)   # exactement le plafond


func test_defeat_keeps_objectives_without_bonus() -> void:
	assert_int(int(M.match_pm("lost", 45, CFG)["gained"])).is_equal(45)


func test_abandon_gives_zero() -> void:  # Edge Cases
	assert_int(int(M.match_pm("abandoned", 100, CFG)["gained"])).is_equal(0)


func test_rank_thresholds_follow_f2() -> void:
	assert_int(M.rank_threshold(0, CFG)).is_equal(0)
	assert_int(M.rank_threshold(1, CFG)).is_equal(100)
	assert_int(M.rank_threshold(2, CFG)).is_equal(283)
	assert_int(M.rank_threshold(4, CFG)).is_equal(800)
	assert_int(M.rank_threshold(50, CFG)).is_equal(35355)


func test_rank_for_boundaries() -> void:
	assert_int(M.rank_for(0, CFG)).is_equal(0)
	assert_int(M.rank_for(99, CFG)).is_equal(0)
	assert_int(M.rank_for(100, CFG)).is_equal(1)
	assert_int(M.rank_for(282, CFG)).is_equal(1)
	assert_int(M.rank_for(283, CFG)).is_equal(2)


func test_rank_is_monotonic_and_capped() -> void:
	var last := 0
	for pm in range(0, 40000, 137):
		var r := M.rank_for(pm, CFG)
		assert_bool(r >= last).is_true()
		last = r
	assert_int(M.rank_for(10_000_000, CFG)).is_equal(50)


func test_rank_progress_ratio() -> void:
	var p := M.rank_progress(150, CFG)   # rang 1 : 100 → 283
	assert_int(int(p["rank"])).is_equal(1)
	assert_int(int(p["next"])).is_equal(283)
	assert_float(float(p["ratio"])).is_equal_approx(50.0 / 183.0, 0.001)
	assert_float(float(M.rank_progress(99999, CFG)["ratio"])).is_equal(1.0)
