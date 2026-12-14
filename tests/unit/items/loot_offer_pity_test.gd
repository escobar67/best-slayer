extends GdUnitTestSuite
## Protection contre la malchance : rare ou mieux garanti après `threshold` offres sans (loot_offer.gd > apply_pity).

const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const ITEMS: Array = [
	{"id": "c1", "rarity": "commun"}, {"id": "c2", "rarity": "commun"}, {"id": "c3", "rarity": "commun"},
	{"id": "r1", "rarity": "rare"}, {"id": "s1", "rarity": "super_rare"},
]


func test_pity_turns_a_bad_offer_into_one_with_a_rare_card() -> void:
	var offer: Array[String] = ["c1", "c2", "c3"]
	var out := LootOffer.apply_pity(GameRng.new(7), offer, ITEMS, {}, 3, 3)
	var by_id := {}
	for it: Dictionary in ITEMS:
		by_id[it["id"]] = it
	assert_bool(LootOffer.has_good_card(out, by_id)).is_true()
	assert_int(out.size()).is_equal(3)


func test_pity_does_nothing_below_threshold_and_consumes_no_random() -> void:
	var rng := GameRng.new(7)
	var state := rng.get_state()
	var offer: Array[String] = ["c1", "c2", "c3"]
	assert_array(LootOffer.apply_pity(rng, offer, ITEMS, {}, 2, 3)).is_equal(["c1", "c2", "c3"])
	assert_int(rng.get_state()).is_equal(state)


func test_pity_keeps_an_offer_that_already_has_a_good_card() -> void:
	var offer: Array[String] = ["c1", "r1", "c3"]
	assert_array(LootOffer.apply_pity(GameRng.new(7), offer, ITEMS, {}, 9, 3)).is_equal(["c1", "r1", "c3"])


func test_pity_is_disabled_with_a_zero_threshold() -> void:
	var offer: Array[String] = ["c1", "c2", "c3"]
	assert_array(LootOffer.apply_pity(GameRng.new(7), offer, ITEMS, {}, 9, 0)).is_equal(["c1", "c2", "c3"])
