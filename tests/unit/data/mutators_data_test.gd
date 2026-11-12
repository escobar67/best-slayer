extends GdUnitTestSuite
## Story mutateurs-de-partie/story-001 — le catalogue des mutateurs est déclaré, chargé et cohérent (ADR-0001).

const GameData := preload("res://src/core/game_data.gd")
const MutatorDraw := preload("res://src/gameplay/mutators/mutator_draw.gd")

const EXPECTED: Array[String] = ["gravite_lunaire", "sang_chaud", "nuit_neon", "cadence_folle", "double_boss"]


func before_test() -> void:
	GameData.reset()
	GameData.load_all()


func test_data_loads_without_error() -> void:
	assert_int(GameData.get_state()).is_equal(GameData.State.READY)
	assert_array(GameData.get_errors()).is_empty()


func test_catalog_holds_the_five_gdd_mutators() -> void:
	var catalog: Dictionary = GameData.get_domain("mutators")["mutators"]
	for id in EXPECTED:
		assert_bool(catalog.has(id)).is_true()


func test_catalog_is_consistent() -> void:
	var stats: Array = (GameData.get_domain("stats")["stats"] as Dictionary).keys()
	assert_array(MutatorDraw.validate(GameData.get_domain("mutators"), stats)).is_empty()


func test_every_arena_mode_has_a_mutator_count() -> void:
	var counts: Dictionary = GameData.get_domain("mutators")["count_by_mode"]
	for mode: String in (GameData.get_domain("arena_waves")["modes"] as Dictionary):
		assert_bool(counts.has(mode)).is_true()


func test_validate_reports_bad_entries() -> void:
	var bad := {"threat_min": -2, "threat_max": 2, "mutators": {"x": {"label": "X", "desc": "", "weight": 1,
		"threat": 3, "incompatible": ["absent"], "scope": "tous", "hooks": {},
		"modifiers": [{"stat": "inconnue", "layer": "plat", "value": 1.0}]}}}
	assert_int(MutatorDraw.validate(bad, ["max_health"]).size()).is_equal(5)
