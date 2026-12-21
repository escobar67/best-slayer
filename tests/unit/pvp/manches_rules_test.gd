extends GdUnitTestSuite
## Règles pures des Manches de la Faille (GDD multijoueur-pvp.md D7, F-M1 à F-M6) et choix des bots (F-B1).
## Réglages d'essai : fixture `CFG` ci-dessous (indépendante de pvp.json) ; un test vérifie aussi que pvp.json porte
## bien un bloc `modes.manches` complet.

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/manches_rules.gd")
const Pilot := preload("res://src/gameplay/pvp/manches_bot_pilot.gd")

const CFG := {
	"rounds_to_win": 4, "max_rounds": 7, "round_max_s": 75.0, "tie_share": 0.02, "spawn_x": 12.0, "spawn_gap": 3.5,
	"overtime": {"max_s": 25.0, "capture_s": 3.0, "decay_per_s": 0.0, "rift_extra_share_per_s": 0.1},
	"rift": {"start_radius_m": 18.0, "close_start_s": 30.0, "close_end_s": 65.0, "min_radius_m": 7.0,
		"damage_share_per_s": 0.07, "damage_ramp_per_s": 0.004, "warn_s": 5.0},
	"braise": {"ignite_s": 40.0, "radius_m": 3.5, "capture_s": 7.0, "second_hero_mult": 1.25, "decay_per_s": 0.15},
	"revive": {"per_round": 1, "lock_after_s": 60.0},
	"offers": {"first": 2, "winner": 1, "loser": 1, "draw": 1},
}
const BOTS := {"rift_margin_m": 2.5, "focus_low_hp": 1.5, "braise_weight": 1.2}


# --- F-M1 : la Faille ------------------------------------------------------------------------------------

func test_rift_holds_then_closes_linearly_to_its_minimum() -> void:
	var rift: Dictionary = CFG["rift"]
	assert_float(Rules.rift_radius(0.0, rift)).is_equal(18.0)
	assert_float(Rules.rift_radius(30.0, rift)).is_equal(18.0)
	assert_float(Rules.rift_radius(47.5, rift)).is_equal_approx(12.5, 0.0001)
	assert_float(Rules.rift_radius(65.0, rift)).is_equal_approx(7.0, 0.0001)
	assert_float(Rules.rift_radius(200.0, rift)).is_equal_approx(7.0, 0.0001)


func test_rift_warning_and_closing_windows() -> void:
	var rift: Dictionary = CFG["rift"]
	assert_bool(Rules.rift_warning(24.9, rift)).is_false()
	assert_bool(Rules.rift_warning(25.0, rift)).is_true()
	assert_bool(Rules.rift_warning(30.0, rift)).is_false()
	assert_bool(Rules.rift_closing(30.0, rift)).is_false()
	assert_bool(Rules.rift_closing(31.0, rift)).is_true()
	assert_bool(Rules.rift_closing(65.0, rift)).is_false()


func test_rift_damage_ramps_and_overtime_adds_its_share() -> void:
	assert_float(Rules.rift_damage_share(30.0, CFG["rift"])).is_equal_approx(0.07, 0.0001)
	assert_float(Rules.rift_damage_share(80.0, CFG["rift"])).is_equal_approx(0.27, 0.0001)
	assert_float(Rules.rift_share_now(74.0, CFG)).is_equal_approx(0.246, 0.0001)
	assert_float(Rules.rift_share_now(75.0, CFG)).is_equal_approx(0.07 + 0.004 * 45.0 + 0.1, 0.0001)


func test_outside_rift_reads_the_ground_plane_only() -> void:
	assert_bool(Rules.outside_rift(Vector3(7.0, 5.0, 0.0), 7.5)).is_false()
	assert_bool(Rules.outside_rift(Vector3(6.0, 0.0, 6.0), 7.5)).is_true()


# --- F-M2 : la Braise ------------------------------------------------------------------------------------

func test_braise_fills_for_a_lone_team_faster_with_two_heroes() -> void:
	var b: Dictionary = CFG["braise"]
	var one := Rules.braise_step({"team": "", "value": 0.0}, {"rouge": 1, "bleu": 0}, 1.0, b)
	assert_str(str(one["team"])).is_equal("rouge")
	assert_float(float(one["value"])).is_equal_approx(1.0 / 7.0, 0.0001)
	var two := Rules.braise_step({"team": "", "value": 0.0}, {"rouge": 0, "bleu": 2}, 1.0, b)
	assert_str(str(two["team"])).is_equal("bleu")
	assert_float(float(two["value"])).is_equal_approx(1.25 / 7.0, 0.0001)


func test_braise_is_frozen_when_contested_and_decays_when_empty() -> void:
	var b: Dictionary = CFG["braise"]
	var held := Rules.braise_step({"team": "rouge", "value": 0.5}, {"rouge": 1, "bleu": 1}, 1.0, b)
	assert_bool(bool(held["contested"])).is_true()
	assert_float(float(held["value"])).is_equal(0.5)
	var left := Rules.braise_step({"team": "rouge", "value": 0.5}, {}, 1.0, b)
	assert_float(float(left["value"])).is_equal_approx(0.35, 0.0001)
	var gone := Rules.braise_step({"team": "rouge", "value": 0.1}, {}, 1.0, b)
	assert_str(str(gone["team"])).is_equal("")


## Revue systèmes du 2026-12-20 : se tenir sur la Braise adverse ne la vide jamais moins vite que la laisser seule.
func test_standing_on_the_enemy_braise_drains_at_least_as_fast_as_decay() -> void:
	var slow := {"ignite_s": 40.0, "capture_s": 20.0, "decay_per_s": 0.15}
	var drained := Rules.braise_step({"team": "bleu", "value": 0.5}, {"rouge": 1}, 1.0, slow)
	assert_float(float(drained["value"])).is_equal_approx(0.35, 0.0001)
	assert_str(str(drained["team"])).is_equal("bleu")


func test_overtime_braise_is_quick_and_does_not_fall_back() -> void:
	var b := Rules.braise_now(80.0, CFG)
	assert_float(float(b["capture_s"])).is_equal(3.0)
	assert_float(float(b["decay_per_s"])).is_equal(0.0)
	assert_float(float(Rules.braise_now(10.0, CFG)["capture_s"])).is_equal(7.0)
	var kept := Rules.braise_step({"team": "rouge", "value": 0.4}, {}, 1.0, b)
	assert_float(float(kept["value"])).is_equal(0.4)


# --- F-M3 / F-M6 : verdict d'une manche, prolongation --------------------------------------------------

func test_round_verdict_order() -> void:
	var none := {"team": "", "value": 0.0}
	var even := {"rouge": 0.5, "bleu": 0.5}
	assert_str(str(Rules.round_verdict({"rouge": 0, "bleu": 0}, none, false, even, CFG)["reason"])).is_equal("wipe")
	var elim := Rules.round_verdict({"rouge": 1, "bleu": 0}, none, false, even, CFG)
	assert_str(str(elim["winner"])).is_equal("rouge")
	assert_str(str(elim["reason"])).is_equal("elimination")
	var braise := Rules.round_verdict({"rouge": 2, "bleu": 1}, {"team": "bleu", "value": 1.0}, false, even, CFG)
	assert_str(str(braise["winner"])).is_equal("bleu")
	assert_bool(bool(Rules.round_verdict({"rouge": 2, "bleu": 2}, none, false, even, CFG)["decided"])).is_false()


func test_expired_round_goes_to_the_healthier_team_or_draws_within_tie_share() -> void:
	var none := {"team": "", "value": 0.0}
	var out := Rules.round_verdict({"rouge": 1, "bleu": 1}, none, true, {"rouge": 0.6, "bleu": 0.3}, CFG)
	assert_str(str(out["winner"])).is_equal("rouge")
	assert_str(str(out["reason"])).is_equal("timeout")
	var tie := Rules.round_verdict({"rouge": 1, "bleu": 1}, none, true, {"rouge": 0.5, "bleu": 0.51}, CFG)
	assert_str(str(tie["winner"])).is_equal("")


func test_overtime_starts_at_round_max_and_expires_after_its_length() -> void:
	assert_bool(Rules.in_overtime(74.9, CFG)).is_false()
	assert_bool(Rules.in_overtime(75.0, CFG)).is_true()
	assert_bool(Rules.round_expired(99.9, CFG)).is_false()
	assert_bool(Rules.round_expired(100.0, CFG)).is_true()


func test_hp_share_counts_the_dead_as_zero() -> void:
	var rows := [{"health": 50.0, "max": 100.0}, {"health": 80.0, "max": 100.0, "dead": true}]
	assert_float(Rules.hp_share(rows)).is_equal_approx(0.25, 0.0001)
	assert_float(Rules.hp_share([])).is_equal(0.0)


# --- F-M4 : fin du match ---------------------------------------------------------------------------------

func test_first_to_four_wins_the_match() -> void:
	var v := Rules.match_verdict({"rouge": 4, "bleu": 2}, 6, CFG)
	assert_bool(bool(v["over"])).is_true()
	assert_str(str(v["winner"])).is_equal("rouge")
	assert_bool(bool(Rules.match_verdict({"rouge": 3, "bleu": 2}, 5, CFG)["over"])).is_false()


func test_after_max_rounds_the_leader_wins_and_a_tie_plays_on() -> void:
	var lead := Rules.match_verdict({"rouge": 2, "bleu": 3}, 7, CFG)
	assert_str(str(lead["winner"])).is_equal("bleu")
	assert_bool(bool(Rules.match_verdict({"rouge": 3, "bleu": 3}, 7, CFG)["over"])).is_false()
	assert_bool(bool(Rules.match_verdict({"rouge": 3, "bleu": 3}, 9, CFG)["over"])).is_false()


func test_match_point_is_one_round_from_victory() -> void:
	assert_bool(Rules.match_point({"rouge": 3}, "rouge", CFG)).is_true()
	assert_bool(Rules.match_point({"rouge": 2}, "rouge", CFG)).is_false()


# --- F-M5 / F-M6 : offres, relèvement ---------------------------------------------------------------------

func test_offers_are_equal_for_winner_and_loser() -> void:
	assert_int(Rules.offers_for("rouge", "", true, CFG)).is_equal(2)
	assert_int(Rules.offers_for("rouge", "rouge", false, CFG)).is_equal(1)
	assert_int(Rules.offers_for("bleu", "rouge", false, CFG)).is_equal(1)
	assert_int(Rules.offers_for("bleu", "", false, CFG)).is_equal(1)


func test_one_revive_per_team_and_none_late_in_the_round() -> void:
	var r: Dictionary = CFG["revive"]
	assert_bool(Rules.revive_allowed(0, 20.0, r)).is_true()
	assert_bool(Rules.revive_allowed(1, 20.0, r)).is_false()
	assert_bool(Rules.revive_allowed(0, 61.0, r)).is_false()


# --- Placement --------------------------------------------------------------------------------------------

func test_spawn_points_face_each_other_across_the_centre() -> void:
	var red := Rules.spawn_points("rouge", 2, CFG)
	var blue := Rules.spawn_points("bleu", 2, CFG)
	assert_vector(red[0]).is_equal(Vector3(-12.0, 0.1, -1.75))
	assert_vector(blue[1]).is_equal(Vector3(12.0, 0.1, 1.75))
	assert_float(Rules.facing_yaw("rouge")).is_equal(-PI / 2.0)


func test_gardien_spot_sits_inside_the_rift_away_from_both_spawns() -> void:
	for spot: Vector3 in Rules.monster_spots(18.0, 2, 0, 3.0):
		assert_float(Vector2(spot.x, spot.z).length()).is_equal_approx(15.0, 0.001)
		assert_float(absf(spot.x)).is_less(absf(spot.z))


# --- F-B1 : choix des bots --------------------------------------------------------------------------------

func _ctx(extra: Dictionary) -> Dictionary:
	var c := {"me": Vector3(-5.0, 0.0, 0.0), "rift_radius": 18.0, "lit": false, "overtime": false,
		"braise": {"team": "", "value": 0.0}, "team": "rouge", "enemies": [{"pos": Vector3(5.0, 0.0, 0.0), "hp": 1.0}],
		"down_ally": null, "gardien": null}
	c.merge(extra, true)
	return c


func test_bot_goes_back_inside_the_rift_first() -> void:
	assert_str(str(Pilot.choose(_ctx({"me": Vector3(17.5, 0.0, 0.0)}), BOTS)["goal"])).is_equal(Pilot.GOAL_RIFT)


func test_bot_revives_an_ally_when_no_enemy_is_close() -> void:
	var c := _ctx({"down_ally": Vector3(-8.0, 0.0, 2.0)})
	assert_str(str(Pilot.choose(c, BOTS)["goal"])).is_equal(Pilot.GOAL_REVIVE)
	c["enemies"] = [{"pos": Vector3(-3.0, 0.0, 0.0), "hp": 1.0}]
	assert_str(str(Pilot.choose(c, BOTS)["goal"])).is_equal(Pilot.GOAL_DUEL)


func test_bot_takes_the_braise_in_overtime_or_when_the_enemy_takes_it() -> void:
	assert_str(str(Pilot.choose(_ctx({"lit": true, "overtime": true}), BOTS)["goal"])).is_equal(Pilot.GOAL_BRAISE)
	var c := _ctx({"lit": true, "braise": {"team": "bleu", "value": 0.3}})
	assert_str(str(Pilot.choose(c, BOTS)["goal"])).is_equal(Pilot.GOAL_BRAISE)
	var close := _ctx({"lit": true, "enemies": [{"pos": Vector3(0.0, 0.0, 0.0), "hp": 1.0}]})
	assert_str(str(Pilot.choose(close, BOTS)["goal"])).is_equal(Pilot.GOAL_DUEL)


func test_bot_focuses_the_weaker_enemy() -> void:
	var c := _ctx({"enemies": [{"pos": Vector3(3.0, 0.0, 0.0), "hp": 1.0}, {"pos": Vector3(5.0, 0.0, 0.0), "hp": 0.2}]})
	assert_int(int(Pilot.choose(c, BOTS)["index"])).is_equal(1)


func test_bot_hits_the_gardien_only_with_no_enemy_nearby() -> void:
	var far := _ctx({"gardien": Vector3(0.0, 0.0, 15.0), "enemies": [{"pos": Vector3(14.0, 0.0, 0.0), "hp": 1.0}]})
	assert_str(str(Pilot.choose(far, BOTS)["goal"])).is_equal(Pilot.GOAL_GARDIEN)
	assert_str(str(Pilot.choose(_ctx({"gardien": Vector3(0.0, 0.0, 15.0)}), BOTS)["goal"])).is_equal(Pilot.GOAL_DUEL)


# --- Données ----------------------------------------------------------------------------------------------

func test_pvp_json_has_a_complete_manches_block() -> void:
	var m: Dictionary = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("manches", {})
	for key: String in ["rounds_to_win", "max_rounds", "round_max_s", "overtime", "rift", "braise", "revive", "gardien",
			"offers", "bots", "colors", "spawn_x"]:
		assert_bool(m.has(key)).override_failure_message("modes.manches sans « %s »" % key).is_true()
	# Les équipes partent dans la Faille, avec de la marge
	assert_float(float(m["spawn_x"])).is_less(float((m["rift"] as Dictionary)["start_radius_m"]) - 5.0)
	# Le cercle final laisse la place de se battre (revue systèmes : ≥ 7 m)
	assert_float(float((m["rift"] as Dictionary)["min_radius_m"])).is_greater_equal(7.0)


## Revue AAA du 2026-12-21 : un 2v2 se règle en 15 à 25 s, les objectifs doivent tomber pendant le combat.
func test_objectives_arrive_while_the_duel_is_still_on() -> void:
	var m: Dictionary = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("manches", {})
	assert_float(float((m["gardien"] as Dictionary)["at_s"])).is_less_equal(15.0)
	assert_float(float((m["rift"] as Dictionary)["close_start_s"])).is_less_equal(15.0)
	assert_float(float((m["braise"] as Dictionary)["ignite_s"])).is_less_equal(25.0)
	assert_float(float(m["round_max_s"])).is_less_equal(50.0)
	# le relèvement reste possible pendant la fenêtre où la manche se joue
	assert_float(float((m["revive"] as Dictionary)["lock_after_s"])).is_greater_equal(float((m["braise"] as Dictionary)["ignite_s"]))


# --- Analyse complète du 2026-12-21 : état « à terre », manche décisive --------------------------------------

const DOWNED := {"bleed_s": 8.0, "execute_s": 1.5}


func test_a_lone_foe_executes_a_downed_hero_in_execute_s() -> void:
	var e := {"t": 10.0, "exec": 0.0}
	var r := {}
	for i in 15:
		r = Rules.downed_step(e, 10.0 + 0.1 * i, 1, 0, 0.1, DOWNED)
		e["exec"] = r["exec"]
	assert_str(str(r["outcome"])).is_equal("executed")


func test_an_ally_beside_the_body_stops_the_execution() -> void:
	var r := Rules.downed_step({"t": 10.0, "exec": 1.4}, 11.0, 1, 1, 0.2, DOWNED)
	assert_str(str(r["outcome"])).is_equal("")
	assert_float(float(r["exec"])).is_equal(0.0)


func test_a_downed_hero_left_alone_bleeds_out() -> void:
	assert_str(str(Rules.downed_step({"t": 10.0, "exec": 0.0}, 17.9, 0, 0, 0.1, DOWNED)["outcome"])).is_equal("")
	assert_str(str(Rules.downed_step({"t": 10.0, "exec": 0.0}, 18.0, 0, 0, 0.1, DOWNED)["outcome"])).is_equal("bled")


func test_decisive_round_only_at_match_point_for_both_or_last_round() -> void:
	var c := {"rounds_to_win": 5, "max_rounds": 9}
	assert_bool(Rules.decisive_round({"rouge": 4, "bleu": 4}, 8, c)).is_true()
	assert_bool(Rules.decisive_round({"rouge": 4, "bleu": 3}, 7, c)).is_false()
	assert_bool(Rules.decisive_round({"rouge": 3, "bleu": 3}, 8, c)).is_true()
	assert_bool(Rules.decisive_round({"rouge": 1, "bleu": 0}, 1, c)).is_false()


func test_bot_executes_a_downed_foe_when_no_enemy_is_close() -> void:
	var ctx := _ctx({"down_foe": Vector3(3.0, 0.0, 0.0), "enemies": [{"pos": Vector3(12.0, 0.0, 0.0), "hp": 1.0}]})
	assert_str(str(Pilot.choose(ctx, BOTS)["goal"])).is_equal(Pilot.GOAL_EXECUTE)
