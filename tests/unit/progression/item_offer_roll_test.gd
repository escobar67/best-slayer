# GdUnit generated
extends GdUnitTestSuite
## Couvre : GDD Objets & raretés R4 — une offre contient des objets distincts.

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Rng := preload("res://src/core/rng.gd")


func before_test() -> void:
	Rng.begin_match(4242)


func test_roll_choices_returns_three_distinct_items() -> void:
	for i in 50:
		var offer: Array = ItemDB.roll_choices(3, {})
		assert_int(offer.size()).is_equal(3)
		var ids := {}
		for item: Dictionary in offer:
			var id := str(item.get("id", item.get("name", "")))
			assert_bool(ids.has(id)).is_false()
			ids[id] = true


func test_roll_choices_respects_max_stacks() -> void:
	# Les objets bornés (max_stacks) déjà au maximum ne sortent plus ; les autres restent cumulables (GDD Objets R4).
	var items: Array = ItemDB.data().get("items", [])
	var full := {}
	for item: Dictionary in items:
		if int(item.get("max_stacks", 0)) > 0:
			full[str(item["id"])] = int(item["max_stacks"])
	assert_bool(full.is_empty()).is_false()
	for i in 60:
		for item: Dictionary in ItemDB.roll_choices(3, full):
			assert_bool(full.has(str(item.get("id", "")))).is_false()


func test_luck_shifts_offers_toward_high_rarities() -> void:
	var rare_plus_low := 0
	var rare_plus_high := 0
	Rng.begin_match(99)
	for i in 400:
		for item: Dictionary in ItemDB.roll_choices(3, {}, "loot:1", "", 0.0):
			if ["epique", "legendaire", "unique"].has(str(item.get("rarity", ""))):
				rare_plus_low += 1
	Rng.begin_match(99)
	for i in 400:
		for item: Dictionary in ItemDB.roll_choices(3, {}, "loot:1", "", 1.0):
			if ["epique", "legendaire", "unique"].has(str(item.get("rarity", ""))):
				rare_plus_high += 1
	assert_int(rare_plus_high).is_greater(rare_plus_low * 2)


func test_boss_offer_is_epic_or_better() -> void:
	for i in 40:
		for item: Dictionary in ItemDB.roll_choices(3, {}, "loot:1", "epique"):
			assert_bool(["epique", "legendaire", "unique"].has(str(item.get("rarity", "")))).is_true()
