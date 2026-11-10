# Epic Objets & raretés, story 002 : relances (GDD R5, CA-03)
extends GdUnitTestSuite

const RerollState := preload("res://src/gameplay/items/reroll_state.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

const RULE_REROLLS := 3  # GDD R5 : 3 relances par joueur et par partie
const SEED := 424242


func after_test() -> void:
	Rng.end_match()
	Rng.authority_override = -1


func test_reroll_state_new_match_has_three_rerolls() -> void:
	var state := RerollState.new(RULE_REROLLS)
	assert_int(state.remaining(1)).is_equal(3)
	assert_int(state.remaining(2)).is_equal(3)


func test_reroll_state_data_value_is_three() -> void:
	assert_int(int(GameData.get_domain("progression")["rerolls_per_game"])).is_equal(RULE_REROLLS)


func test_reroll_state_at_zero_refuses_and_stays_zero() -> void:
	var state := RerollState.new(RULE_REROLLS)
	for i in RULE_REROLLS:
		assert_bool(state.consume(1)).is_true()
	assert_bool(state.consume(1)).is_false()
	assert_int(state.remaining(1)).is_equal(0)
	assert_bool(state.can_reroll(1)).is_false()


func test_reroll_state_counters_are_per_player() -> void:
	var state := RerollState.new(RULE_REROLLS)
	state.consume(1)
	state.consume(1)
	assert_int(state.remaining(1)).is_equal(1)
	assert_int(state.remaining(2)).is_equal(3)


func test_reroll_state_reset_restores_all() -> void:
	var state := RerollState.new(RULE_REROLLS)
	state.consume(1)
	state.reset(RULE_REROLLS)
	assert_int(state.remaining(1)).is_equal(3)


func test_reroll_state_snapshot_roundtrip() -> void:
	var state := RerollState.new(RULE_REROLLS)
	state.consume(2)
	var copy := RerollState.new(0)
	copy.restore(state.snapshot())
	assert_int(copy.remaining(2)).is_equal(2)
	assert_int(copy.remaining(1)).is_equal(3)


func test_reroll_state_set_remaining_is_clamped() -> void:
	var state := RerollState.new(RULE_REROLLS)
	state.set_remaining(1, 99)
	assert_int(state.remaining(1)).is_equal(3)
	state.set_remaining(1, -4)
	assert_int(state.remaining(1)).is_equal(0)


func test_reroll_state_stream_key_is_slotted() -> void:
	assert_str(RerollState.stream_key(1)).is_equal("loot_reroll:1")
	assert_str(RerollState.stream_key(4)).is_equal("loot_reroll:4")


func _ids(choices: Array) -> Array:
	# Les Uniques sont générés dans le flux `uniques:<slot>` : on compare seulement leur présence.
	return choices.map(func(it: Dictionary) -> String:
		return "unique" if str(it.get("rarity", "")) == "unique" else str(it.get("id", "")))


## CA-03 : une relance tire dans son propre flux ; l'offre suivante est identique avec ou sans relance.
func test_reroll_does_not_change_next_offers() -> void:
	Rng.authority_override = 1
	Rng.begin_match(SEED)
	var first_a := _ids(ItemDB.roll_choices(3, {}, "loot:1"))
	var second_a := _ids(ItemDB.roll_choices(3, {}, "loot:1"))
	Rng.begin_match(SEED)
	var first_b := _ids(ItemDB.roll_choices(3, {}, "loot:1"))
	var rerolled := _ids(ItemDB.roll_choices(3, {}, RerollState.stream_key(1)))
	var second_b := _ids(ItemDB.roll_choices(3, {}, "loot:1"))
	assert_array(first_b).is_equal(first_a)
	assert_array(second_b).is_equal(second_a)
	assert_int(rerolled.size()).is_equal(3)
