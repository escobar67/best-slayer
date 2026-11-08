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
	var items: Array = ItemDB.data().get("items", [])
	var full := {}
	for item: Dictionary in items:
		full[str(item["id"])] = int(item.get("max_stacks", 99))
	# Tout est au maximum : seules des Uniques (générées) peuvent sortir
	for i in 20:
		for item: Dictionary in ItemDB.roll_choices(3, full):
			assert_str(str(item.get("rarity", ""))).is_equal("unique")
