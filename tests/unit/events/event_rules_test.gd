extends GdUnitTestSuite
## Règles pures des événements aléatoires (GDD Événements aléatoires : R1, F2, CA-01, CA-05).

const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const ALTAR := {"sacrifice_base": 0.10, "sacrifice_max": 0.30, "health_floor": 0.5}
const CFG := {
	"modes": ["complete", "tranche"],
	"windows_after_waves": [3, 6, 9],
	"events": {
		"autel_pacte": {"kind": "altar", "weight": 10, "min_wave": 3},
		"anomalie_rage": {"kind": "anomaly", "weight": 6, "min_wave": 6},
		"jamais": {"kind": "anomaly", "weight": 0, "min_wave": 0},
	},
}


func test_windows_open_only_after_listed_waves_and_in_listed_modes() -> void:
	assert_bool(EventRules.is_window(3, CFG, "complete")).is_true()
	assert_bool(EventRules.is_window(6, CFG, "tranche")).is_true()
	assert_bool(EventRules.is_window(4, CFG, "complete")).is_false()
	assert_bool(EventRules.is_window(3, CFG, "entrainement")).is_false()


func test_pool_respects_min_wave_and_skips_zero_weight() -> void:
	var at_3 := EventRules.pool(CFG, 3).map(func(e: Dictionary) -> String: return e["id"])
	var at_6 := EventRules.pool(CFG, 6).map(func(e: Dictionary) -> String: return e["id"])
	assert_array(at_3).contains_exactly(["autel_pacte"])
	assert_array(at_6).contains_exactly(["anomalie_rage", "autel_pacte"])


## CA-01 : même graine ⇒ même suite d'événements.
func test_same_seed_draws_same_events() -> void:
	var a := GameRng.new(424242)
	var b := GameRng.new(424242)
	for i in 12:
		assert_str(EventRules.draw(CFG, 9, b)).is_equal(EventRules.draw(CFG, 9, a))


func test_draw_returns_empty_when_nothing_is_unlocked() -> void:
	assert_str(EventRules.draw(CFG, 1, GameRng.new(1))).is_empty()


## F2 : 10 % × (1 + pactes déjà faits), plafonné à 30 %.
func test_pact_cost_grows_and_is_capped() -> void:
	assert_float(EventRules.pact_cost(0, ALTAR)).is_equal_approx(0.10, 0.0001)
	assert_float(EventRules.pact_cost(1, ALTAR)).is_equal_approx(0.20, 0.0001)
	assert_float(EventRules.pact_cost(2, ALTAR)).is_equal_approx(0.30, 0.0001)
	assert_float(EventRules.pact_cost(5, ALTAR)).is_equal_approx(0.30, 0.0001)


## CA-05 : refus sous le plancher de 50 % des PV max (0,9 × 0,8 × 0,7 = 0,504 passe ; le 4e pacte non).
func test_pact_refused_under_health_floor() -> void:
	assert_bool(EventRules.pact_allowed(EventRules.kept_after(0, ALTAR), EventRules.pact_cost(0, ALTAR), ALTAR)).is_true()
	assert_bool(EventRules.pact_allowed(EventRules.kept_after(2, ALTAR), EventRules.pact_cost(2, ALTAR), ALTAR)).is_true()
	assert_bool(EventRules.pact_allowed(EventRules.kept_after(3, ALTAR), EventRules.pact_cost(3, ALTAR), ALTAR)).is_false()
	assert_float(EventRules.kept_after(3, ALTAR)).is_equal_approx(0.504, 0.0001)


func test_sources_are_namespaced_per_event_and_per_pact() -> void:
	assert_str(EventRules.source("anomalie_rage")).is_equal("event:anomalie_rage")
	assert_str(EventRules.source("autel_pacte", 2)).is_equal("event:autel_pacte:2")
