extends GdUnitTestSuite
## Règles pures du Convoi Écrasé (GDD Événements aléatoires, R2 « piller vite/risqué ou escorter long/mieux payé »).

const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const CONVOY := {
	"ambush_base": 3, "ambush_per_waves": 4, "ambush_max": 8,
	"ambush_types": {"faucheur": 3, "petard": 1},
	"escort_seconds": 30.0, "escort_distance": 14.0, "abandon_seconds": 8.0,
}
const CFG := {
	"events": {
		"autel_pacte": {"kind": "altar", "weight": 10, "min_wave": 3},
		"convoi_ecrase": {"kind": "convoy", "weight": 8, "min_wave": 6, "solo_only": true},
	},
}


## Taille de l'embuscade : base + 1 toutes les 4 vagues, plafonnée.
func test_ambush_grows_with_the_wave_and_is_capped() -> void:
	assert_int(EventRules.convoy_ambush_types(CONVOY, 6, GameRng.new(1)).size()).is_equal(4)
	assert_int(EventRules.convoy_ambush_types(CONVOY, 12, GameRng.new(1)).size()).is_equal(6)
	assert_int(EventRules.convoy_ambush_types(CONVOY, 60, GameRng.new(1)).size()).is_equal(8)


## Types tirés parmi ceux des données, même graine ⇒ même embuscade (CA-01).
func test_ambush_types_come_from_data_and_are_deterministic() -> void:
	var a := EventRules.convoy_ambush_types(CONVOY, 18, GameRng.new(77))
	var b := EventRules.convoy_ambush_types(CONVOY, 18, GameRng.new(77))
	assert_array(a).is_equal(b)
	for t in a:
		assert_bool(t == "faucheur" or t == "petard").is_true()


## L'escorte n'avance que si un héros est à portée, et s'arrête à 1.
func test_escort_progress_only_when_escorted() -> void:
	assert_float(EventRules.convoy_step(0.5, 3.0, false, CONVOY)).is_equal(0.5)
	assert_float(EventRules.convoy_step(0.0, 3.0, true, CONVOY)).is_equal_approx(0.1, 0.0001)
	assert_float(EventRules.convoy_step(0.95, 3.0, true, CONVOY)).is_equal(1.0)


func test_convoy_is_lost_after_the_abandon_delay() -> void:
	assert_bool(EventRules.convoy_lost(7.9, CONVOY)).is_false()
	assert_bool(EventRules.convoy_lost(8.0, CONVOY)).is_true()


## Le convoi traverse l'arène vers le centre, sur la distance des données ; au centre, il part vers +X.
func test_destination_crosses_toward_the_center() -> void:
	var to := EventRules.convoy_destination(Vector3(10.0, 0.0, 0.0), CONVOY)
	assert_vector(to).is_equal_approx(Vector3(-4.0, 0.0, 0.0), Vector3(0.001, 0.001, 0.001))
	var from_center := EventRules.convoy_destination(Vector3.ZERO, CONVOY)
	assert_vector(from_center).is_equal_approx(Vector3(14.0, 0.0, 0.0), Vector3(0.001, 0.001, 0.001))


## Hors solo, un événement `solo_only` n'entre pas dans le tirage ; en solo, si.
func test_solo_only_events_are_left_out_of_coop_draws() -> void:
	var solo := EventRules.pool(CFG, 6).map(func(e: Dictionary) -> String: return e["id"])
	var coop := EventRules.pool(CFG, 6, false).map(func(e: Dictionary) -> String: return e["id"])
	assert_array(solo).contains_exactly(["autel_pacte", "convoi_ecrase"])
	assert_array(coop).contains_exactly(["autel_pacte"])
