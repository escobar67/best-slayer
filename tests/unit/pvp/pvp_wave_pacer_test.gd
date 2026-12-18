extends GdUnitTestSuite
## Débordement au rythme des équipes (choix de Juan David du 2026-12-18) : quand une moitié reçoit sa vague suivante.

const Pacer := preload("res://src/gameplay/pvp/pvp_wave_pacer.gd")
const GameData := preload("res://src/core/game_data.gd")

## Pause après le ménage et durée maximale d'une vague (valeurs d'essai, celles des données sont vérifiées à part).
const EARLY := 6.0
const MAX := 71.0


func test_a_half_still_fighting_waits_for_the_clock() -> void:
	assert_bool(Pacer.next_due(30.0, -1.0, EARLY, MAX)).is_false()
	assert_bool(Pacer.next_due(MAX, -1.0, EARLY, MAX)).is_true()


func test_a_cleared_half_gets_its_next_wave_after_the_short_break() -> void:
	assert_bool(Pacer.next_due(12.0, 0.0, EARLY, MAX)).is_false()
	assert_bool(Pacer.next_due(12.0, EARLY - 0.1, EARLY, MAX)).is_false()
	assert_bool(Pacer.next_due(18.0, EARLY, EARLY, MAX)).is_true()


func test_debordement_data_turns_team_pacing_on_with_a_short_break() -> void:
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var mode: Dictionary = waves["modes"]["debordement"]
	assert_bool(Pacer.enabled(mode)).is_true()
	assert_float(float(mode["early_break_s"])).is_between(3.0, 10.0)
	assert_float(float(mode["early_break_s"])).is_less(float(waves["wave_duration"]) + float(waves["break_time"]))


func test_solo_modes_keep_the_shared_clock() -> void:
	var modes: Dictionary = GameData.get_domain("arena_waves")["modes"]
	for id: String in modes:
		if id.begins_with("_") or id == "debordement":
			continue
		assert_bool(Pacer.enabled(modes[id])).override_failure_message(id).is_false()
