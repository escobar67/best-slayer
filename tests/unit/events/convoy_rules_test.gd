extends GdUnitTestSuite
## Règles pures du Convoi Écrasé (GDD Événements aléatoires, R2 : piller vite et risqué, ou escorter long et mieux
## payé ; CA-01 : même graine, même embuscade).

const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const CONVOY := {
	"loot_gold_base": 20, "loot_gold_per_wave": 4, "escort_gold_mult": 2.0,
	"escort_distance": 14.0, "escort_speed": 0.5, "escort_radius": 5.0,
	"ambush_base": 2, "ambush_per_waves": 3, "ambush_max": 6,
	"ambush_types": [{"id": "faucheur", "weight": 2}, {"id": "tireur", "weight": 1}],
}
const CFG := {
	"events": {
		"autel_pacte": {"kind": "altar", "weight": 10, "min_wave": 3},
		"convoi_ecrase": {"kind": "convoy", "weight": 8, "min_wave": 3, "solo_only": true},
	},
}


func test_loot_gold_grows_with_the_wave() -> void:
	assert_int(EventRules.convoy_loot_gold(3, CONVOY)).is_equal(32)
	assert_int(EventRules.convoy_loot_gold(12, CONVOY)).is_equal(68)


func test_escort_pays_more_than_looting() -> void:
	assert_int(EventRules.convoy_escort_gold(3, CONVOY)).is_equal(64)
	assert_int(EventRules.convoy_escort_gold(3, CONVOY)).is_greater(EventRules.convoy_loot_gold(3, CONVOY))


func test_ambush_size_grows_then_is_capped() -> void:
	assert_int(EventRules.convoy_ambush_count(3, CONVOY)).is_equal(3)
	assert_int(EventRules.convoy_ambush_count(9, CONVOY)).is_equal(5)
	assert_int(EventRules.convoy_ambush_count(18, CONVOY)).is_equal(6)


func test_convoy_advances_only_when_escorted_and_stops_at_the_end() -> void:
	assert_float(EventRules.convoy_advance(2.0, 1.0, false, CONVOY)).is_equal(2.0)
	assert_float(EventRules.convoy_advance(2.0, 1.0, true, CONVOY)).is_equal_approx(2.5, 0.0001)
	var near_end := EventRules.convoy_advance(13.9, 1.0, true, CONVOY)
	assert_float(near_end).is_equal(14.0)
	assert_bool(EventRules.convoy_arrived(near_end, CONVOY)).is_true()
	assert_bool(EventRules.convoy_arrived(13.0, CONVOY)).is_false()


func test_escort_needs_a_hero_within_the_radius() -> void:
	var convoy_pos := Vector3(10.0, 0.0, 0.0)
	assert_bool(EventRules.convoy_escorted(convoy_pos, [Vector3(13.0, 4.0, 3.0)], CONVOY)).is_true()   # hauteur ignorée
	assert_bool(EventRules.convoy_escorted(convoy_pos, [Vector3(16.0, 0.0, 0.0)], CONVOY)).is_false()
	assert_bool(EventRules.convoy_escorted(convoy_pos, [], CONVOY)).is_false()


## CA-01 : la composition de l'embuscade suit la graine.
func test_same_seed_gives_same_ambush() -> void:
	var a := EventRules.convoy_ambush_entries(5, CONVOY, GameRng.new(777))
	var b := EventRules.convoy_ambush_entries(5, CONVOY, GameRng.new(777))
	assert_int(a.size()).is_equal(5)
	assert_array(b).is_equal(a)
	for entry: Dictionary in a:
		assert_array(["faucheur", "tireur"]).contains([entry["type"]])
		assert_bool(bool(entry["elite"])).is_false()


## À plusieurs, le convoi (non répliqué) n'est jamais tiré ; en solo il fait partie du tirage.
func test_solo_only_event_is_skipped_online() -> void:
	var solo := EventRules.pool(CFG, 3, true).map(func(e: Dictionary) -> String: return e["id"])
	var online := EventRules.pool(CFG, 3, false).map(func(e: Dictionary) -> String: return e["id"])
	assert_array(solo).contains_exactly(["autel_pacte", "convoi_ecrase"])
	assert_array(online).contains_exactly(["autel_pacte"])
