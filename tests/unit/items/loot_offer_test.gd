# Epic Objets & raretés : F1 (Chance) et F2 (offres) — CA-01, CA-02, CA-04, CA-07
extends GdUnitTestSuite

const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const GameRngScript := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")


func before_test() -> void:
	GameData.reset()


func after_test() -> void:
	GameData.reset()


func _data() -> Dictionary:
	return GameData.get_domain("loot_items")


func test_weights_at_luck_zero_match_gdd() -> void:
	var w := LootOffer.rarity_weights(_data()["rarities"], 0.0)
	assert_int(w["commun"]).is_equal(510)
	assert_int(w["rare"]).is_equal(300)
	assert_int(w["unique"]).is_equal(10)


func test_weights_at_luck_one_shift_to_high_rarities() -> void:
	var w := LootOffer.rarity_weights(_data()["rarities"], 1.0)
	assert_int(w["commun"]).is_equal(510)
	assert_int(w["rare"]).is_equal(600)
	assert_int(w["epique"]).is_equal(200)
	assert_int(w["unique"]).is_equal(60)


func test_luck_is_capped() -> void:
	var a := LootOffer.rarity_weights(_data()["rarities"], 5.0)
	var b := LootOffer.rarity_weights(_data()["rarities"], 1.0)
	assert_dict(a).is_equal(b)


func test_rarity_frequencies_luck_zero() -> void:  # CA-01
	var rng: GameRngScript = GameRngScript.new(12345)
	var weights := LootOffer.rarity_weights(_data()["rarities"], 0.0)
	var entries: Array = []
	for k in LootOffer.RARITIES:
		entries.append({"id": k, "weight": weights[k]})
	var counts := {}
	for i in 100000:
		var r: Dictionary = rng.pick_weighted(entries)
		counts[r["id"]] = int(counts.get(r["id"], 0)) + 1
	assert_float(float(counts["commun"]) / 1000.0).is_equal_approx(50.5, 1.0)
	assert_float(float(counts["rare"]) / 1000.0).is_equal_approx(29.7, 1.0)
	assert_float(float(counts["epique"]) / 1000.0).is_equal_approx(4.9, 1.0)
	assert_float(float(counts["unique"]) / 1000.0).is_equal_approx(1.0, 0.3)


func test_offer_has_three_distinct_items() -> void:  # CA-02
	var rng: GameRngScript = GameRngScript.new(7)
	var d := _data()
	for n in 50:
		var offer := LootOffer.generate(rng, d["rarities"], d["items"], {}, 0.0)
		assert_int(offer.size()).is_equal(3)
		assert_int(offer.size()).is_equal(offer.duplicate().filter(func(x: String) -> bool: return offer.count(x) == 1).size())


func test_same_seed_same_offers() -> void:  # CA-04
	var d := _data()
	var a: GameRngScript = GameRngScript.new(99)
	var b: GameRngScript = GameRngScript.new(99)
	for n in 20:
		assert_array(LootOffer.generate(a, d["rarities"], d["items"], {}, 0.3)) \
			.is_equal(LootOffer.generate(b, d["rarities"], d["items"], {}, 0.3))


func test_maxed_item_never_offered() -> void:  # CA-07
	var rng: GameRngScript = GameRngScript.new(3)
	var d := _data()
	var owned := {"cape_dernier_souffle": 1, "coeur_reacteur_maudit": 1, "dague_phase": 3}
	for n in 200:
		var offer := LootOffer.generate(rng, d["rarities"], d["items"], owned, 1.0)
		assert_bool(offer.has("cape_dernier_souffle")).is_false()
		assert_bool(offer.has("coeur_reacteur_maudit")).is_false()
		assert_bool(offer.has("dague_phase")).is_false()


func test_fallback_when_pool_empty() -> void:
	var rng: GameRngScript = GameRngScript.new(1)
	var offer := LootOffer.generate(rng, _data()["rarities"], [], {}, 0.0, "soin_mineur")
	assert_array(offer).is_equal(["soin_mineur", "soin_mineur", "soin_mineur"])
