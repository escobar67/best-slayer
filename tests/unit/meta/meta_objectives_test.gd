extends GdUnitTestSuite
## Couvre : GDD Méta-progression Core Rules 3 à 6, Edge Cases (objectif accompli remplacé), CA-05 ;
## rotation déterministe sans hasard. Story : production/epics/meta-progression/story-002.

const GameData := preload("res://src/core/game_data.gd")
const M := preload("res://src/core/meta_model.gd")
const RunStats := preload("res://src/gameplay/match/match_run_stats.gd")


## Petite configuration de test (5 objectifs, 3 actifs).
func _cfg(all_heroes := false) -> Dictionary:
	return {
		"pm_max": 120, "victory_bonus": 30, "rank": {"base": 100, "exponent": 1.5, "max": 50},
		"active_objectives": 3, "rotation_every_matches": 2, "recent_unlocks_size": 2, "unlock_all_heroes": all_heroes,
		"objectives": [
			{"id": "a", "label": "A", "metric": "won", "op": ">=", "value": 1, "pm": 30},
			{"id": "b", "label": "B", "metric": "wave", "op": ">=", "value": 10, "pm": 20},
			{"id": "c", "label": "C", "metric": "max_streak", "op": ">=", "value": 30, "pm": 25},
			{"id": "d", "label": "D", "metric": "best_boss_time", "op": "<=", "value": 60, "pm": 30},
			{"id": "e", "label": "E", "metric": "won", "op": ">=", "value": 1, "hero": "breche", "pm": 40},
		],
		"unlocks": [
			{"id": "fantassin", "kind": "hero", "name": "Fantassin", "default": true},
			{"id": "breche", "kind": "hero", "name": "Brèche", "label": "Terminer une partie",
				"challenges": [{"metric": "completed", "op": ">=", "value": 1}]},
			{"id": "demain_9", "kind": "hero", "name": "Demain-9", "label": "Vague 5 ou rang 2",
				"challenges": [{"metric": "wave", "op": ">=", "value": 5}], "rank": 2},
			{"id": "title_recrue", "kind": "title", "name": "Recrue", "rank": 1},
		],
	}


func _run(result := "lost", extra := {}) -> Dictionary:
	var run := {"result": result, "hero": "fantassin", "duration": 300.0, "kills": 10, "level": 3, "wave": 2,
		"max_streak": 4, "bosses_killed": 0, "best_boss_time": 0.0, "respawns_used": 1}
	run.merge(extra, true)
	return run


func _profile() -> Dictionary:
	return {"profile_id": "p", "unlocks": ["fantassin"], "titles": [],
		"meta": {"pm": 0, "active": ["a", "b", "c"], "completed": [], "cursor": 3, "since_rotation": 0, "recent": [], "title": ""}}


func test_condition_operators_hero_and_result() -> void:
	assert_bool(M.condition_met({"metric": "wave", "op": ">=", "value": 5}, _run("lost", {"wave": 5}))).is_true()
	assert_bool(M.condition_met({"metric": "wave", "op": ">=", "value": 5}, _run("lost", {"wave": 4}))).is_false()
	assert_bool(M.condition_met({"metric": "respawns_used", "op": "<=", "value": 0, "result": "won"}, _run("lost", {"respawns_used": 0}))).is_false()
	assert_bool(M.condition_met({"metric": "respawns_used", "op": "<=", "value": 0, "result": "won"}, _run("won", {"respawns_used": 0}))).is_true()
	assert_bool(M.condition_met({"metric": "won", "op": ">=", "value": 1, "hero": "breche"}, _run("won"))).is_false()
	assert_bool(M.condition_met({"metric": "won", "op": ">=", "value": 1, "hero": "breche"}, _run("won", {"hero": "breche"}))).is_true()


func test_boss_time_needs_a_killed_boss_and_unknown_metric_fails() -> void:
	var cond := {"metric": "best_boss_time", "op": "<=", "value": 60}
	assert_bool(M.condition_met(cond, _run("won"))).is_false()   # 0 = aucun boss vaincu
	assert_bool(M.condition_met(cond, _run("won", {"best_boss_time": 48.5}))).is_true()
	assert_bool(M.condition_met({"metric": "esquives_parfaites", "op": ">=", "value": 1}, _run("won"))).is_false()


func test_abandoned_run_meets_nothing() -> void:
	assert_bool(M.condition_met({"metric": "wave", "op": ">=", "value": 1}, _run("abandoned", {"wave": 9}))).is_false()


func test_every_real_objective_uses_a_recorded_metric() -> void:
	# Aucune métrique inventée : chaque objectif de meta.json est mesurable avec ce que la partie enregistre.
	var best := _run("won", {"wave": 99, "level": 99, "kills": 9999, "max_streak": 999, "bosses_killed": 9,
		"best_boss_time": 1.0, "respawns_used": 0})
	var cfg := GameData.get_domain("meta")
	for o: Dictionary in cfg["objectives"]:
		var run := best.duplicate()
		if o.has("hero"):
			run["hero"] = o["hero"]
		assert_bool(M.condition_met(o, run)).override_failure_message("objectif non mesurable : %s" % o["id"]).is_true()


func test_refill_is_deterministic_and_skips_completed() -> void:
	var cfg := _cfg()
	var r1 := M.refill([], ["b"], 0, cfg)
	var r2 := M.refill([], ["b"], 0, cfg)
	assert_array(r1["active"]).is_equal(["a", "c", "d"])
	assert_array(r2["active"]).is_equal(r1["active"])
	assert_int(int(r1["cursor"])).is_equal(4)


func test_refill_restarts_cycle_when_everything_is_done() -> void:
	var r := M.refill(["a"], ["b", "c", "d", "e"], 1, _cfg())
	assert_int((r["active"] as Array).size()).is_equal(3)
	assert_bool((r["active"] as Array).has("a")).is_true()
	assert_array(r["completed"]).is_empty()


func test_start_cursor_depends_on_profile_id_only() -> void:
	var cfg := _cfg()
	assert_int(M.start_cursor("abc", cfg)).is_equal(M.start_cursor("abc", cfg))
	assert_int(M.start_cursor("abc", cfg)).is_equal((97 + 98 + 99) % 5)
	assert_int((M.new_block("abc", cfg)["active"] as Array).size()).is_equal(3)


func test_apply_match_awards_active_objectives_and_replaces_them() -> void:  # Edge Cases
	var p := _profile()
	var report := M.apply_match(p, _run("won", {"wave": 12}), _cfg())
	assert_int(int(report["pm_gained"])).is_equal(80)   # a 30 + b 20 + victoire 30
	assert_array((report["accomplished"] as Array).map(func(o: Dictionary) -> String: return o["id"])).is_equal(["a", "b"])
	assert_array(p["meta"]["active"]).is_equal(["c", "d", "e"])
	assert_array(p["meta"]["completed"]).is_equal(["a", "b"])
	assert_int(int(p["meta"]["pm"])).is_equal(80)


func test_inactive_objective_gives_no_pm() -> void:
	var p := _profile()
	var report := M.apply_match(p, _run("lost", {"best_boss_time": 10.0, "bosses_killed": 1}), _cfg())   # « d » n'est pas actif
	assert_int(int(report["pm_gained"])).is_equal(0)


func test_slow_rotation_after_matches_without_completion() -> void:
	var p := _profile()
	var cfg := _cfg()
	M.apply_match(p, _run("lost"), cfg)
	assert_array(p["meta"]["active"]).is_equal(["a", "b", "c"])
	M.apply_match(p, _run("lost"), cfg)   # 2e partie sans objectif : rotation
	assert_array(p["meta"]["active"]).is_equal(["d", "e", "a"])


func test_abandon_changes_nothing() -> void:
	var p := _profile()
	var report := M.apply_match(p, _run("abandoned", {"wave": 12}), _cfg())
	assert_int(int(report["pm_gained"])).is_equal(0)
	assert_array(p["meta"]["active"]).is_equal(["a", "b", "c"])
	assert_array(p["unlocks"]).is_equal(["fantassin"])
	assert_array(report["unlocked"]).is_empty()


func test_hero_unlocks_by_single_challenge() -> void:  # CA-05
	var p := _profile()
	var report := M.apply_match(p, _run("lost"), _cfg())
	assert_array(p["unlocks"]).is_equal(["fantassin", "breche"])
	assert_array(report["unlocked"]).is_equal([{"id": "breche", "kind": "hero", "name": "Brèche"}])
	# Défi unique : déjà débloqué, pas annoncé une seconde fois, jamais retiré
	var again := M.apply_match(p, _run("lost"), _cfg())
	assert_array(again["unlocked"]).is_empty()
	assert_array(p["unlocks"]).is_equal(["fantassin", "breche"])


func test_hero_unlocks_by_challenge_or_by_rank() -> void:
	var by_wave := _profile()
	M.apply_match(by_wave, _run("lost", {"wave": 5}), _cfg())
	assert_bool((by_wave["unlocks"] as Array).has("demain_9")).is_true()
	var by_rank := _profile()
	by_rank["meta"]["pm"] = 280   # rang 1 ; +30 (objectif a) +30 (victoire) → 340 = rang 2
	var report := M.apply_match(by_rank, _run("won"), _cfg())
	assert_int(int(report["rank_after"])).is_equal(2)
	assert_bool((by_rank["unlocks"] as Array).has("demain_9")).is_true()
	assert_bool((by_rank["titles"] as Array).has("title_recrue")).is_true()


func test_recent_unlocks_are_bounded_most_recent_first() -> void:
	var p := _profile()
	p["meta"]["pm"] = 280
	M.apply_match(p, _run("won", {"wave": 5}), _cfg())   # breche, demain_9, title_recrue
	assert_int((p["meta"]["recent"] as Array).size()).is_equal(2)
	assert_str(str(p["meta"]["recent"][0]["id"])).is_equal("title_recrue")


func test_hero_lock_follows_unlock_all_key() -> void:
	assert_bool(M.hero_locked("breche", ["fantassin"], _cfg(true))).is_false()
	assert_bool(M.hero_locked("breche", ["fantassin"], _cfg(false))).is_true()
	assert_bool(M.hero_locked("breche", ["fantassin", "breche"], _cfg(false))).is_false()
	assert_bool(M.hero_locked("fantassin", [], _cfg(false))).is_false()      # acquis d'office
	assert_bool(M.hero_locked("inconnu", [], _cfg(false))).is_false()        # héros sans entrée : jamais verrouillé
	assert_str(M.hero_challenge_label("breche", _cfg())).is_equal("Terminer une partie")


func test_title_cycle() -> void:
	var cfg := _cfg()
	assert_str(M.next_title("", ["title_recrue"], cfg)).is_equal("title_recrue")
	assert_str(M.next_title("title_recrue", ["title_recrue"], cfg)).is_equal("")
	assert_str(M.next_title("", [], cfg)).is_equal("")


func test_migration_keeps_all_heroes_for_a_profile_that_played() -> void:
	var cfg := _cfg()
	var played := M.migrate_profile({"profile_id": "x", "unlocks": ["fantassin"], "stats": {"played": 3}}, cfg)
	assert_array(played["unlocks"]).is_equal(["fantassin", "breche", "demain_9"])
	var fresh := M.migrate_profile({"profile_id": "x", "unlocks": ["fantassin"], "stats": {"played": 0}}, cfg)
	assert_array(fresh["unlocks"]).is_equal(["fantassin"])
	assert_int((fresh["meta"]["active"] as Array).size()).is_equal(3)


func test_run_stats_track_wave_streak_and_boss_time() -> void:
	var s := RunStats.new()
	s.note_wave(3)
	s.note_wave(2)
	s.note_streak(12)
	s.note_streak(5)
	s.note_boss_spawn(600.0)
	s.note_boss_kill(648.5)
	s.note_boss_spawn(1200.0)
	s.note_boss_kill(1290.0)
	assert_int(s.wave).is_equal(3)
	assert_int(s.max_streak).is_equal(12)
	assert_int(s.bosses_killed).is_equal(2)
	assert_float(s.best_boss_time).is_equal_approx(48.5, 0.001)
	var copy := RunStats.new()
	copy.from_dict(s.to_dict())
	assert_float(copy.best_boss_time).is_equal_approx(48.5, 0.001)
	assert_int(copy.bosses_killed).is_equal(2)
